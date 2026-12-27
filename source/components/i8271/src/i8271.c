// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      i8271.c
//      Purpose :   The 8271 : a floppy disk controller, single density.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Written from Intel's data sheet. A command is written, then its parameters, and it starts when it has them all. While it is
//      reading or writing, each byte is asked for by the interrupt pin and bit 2 of the status, 64us apart, as at 125,000 bits a
//      second. At the end the interrupt pin says that there is a result. Reading the result, or moving the byte, puts it down.
//
//      Where the disk has turned to is worked out from the time : five turns a second, with sector 0 at the start of one. isFast
//      leaves that out, and the time that the head takes, but not the time between bytes, as a program has to keep up with those.
//
//      Not here : scanning, DMA, sectors that aren't 256 bytes, deleted data, and more than one side.
//

#include <string.h>
#include "common_module.h"
#include "i8271_module.h"

#define BYTE_US         (64)
#define TURN_US         (200000)
#define FAST_US         (200)                                                       // Instead of turning, or moving the head
#define END_US          (150)                                                       // From the last byte to the result
#define SETTLE_US       (20000)
#define USUAL_STEP      (12000)
#define STEP_UNIT       (2000)                                                      // Of a 5" drive

#define OP_WRITE        (0x0A)                                                      // Bits 5-0 of a command. With bit 0, of 1 to 31 sectors.
#define OP_WRITE_DELETED (0x0E)
#define OP_READ         (0x12)
#define OP_READ_ALL     (0x16)
#define OP_READ_IDS     (0x1B)
#define OP_VERIFY       (0x1E)
#define OP_FORMAT       (0x23)
#define OP_SEEK         (0x29)
#define OP_DRIVE_STATUS (0x2C)
#define OP_SPECIFY      (0x35)
#define OP_WRITE_SPECIAL (0x3A)
#define OP_READ_SPECIAL (0x3D)

#define SPECIAL_TRACK_0 (0x12)                                                      // Which track drive 0 is on, and
#define SPECIAL_TRACK_1 (0x1A)                                                      // drive 1
#define SPECIAL_OUTPUT  (0x23)                                                      // The pins to the drives

#define RESULT_OK       (0x00)
#define RESULT_NOT_READY (0x10)
#define RESULT_PROTECTED (0x12)
#define RESULT_NO_TRACK_0 (0x14)
#define RESULT_NOT_FOUND (0x18)

enum { IDLE,STARTING,READING,WRITING,FORMATTING,IDENTIFYING,ENDING };

static uint8_t *_Track(FDC *f,int drive) { return &f->track[drive]; }

void FDCReset(FDC *f) {
    const FDCDISKS *disks = f->disks;
    const bool isFast = f->isFast;
    memset(f,0,sizeof(*f));
    f->disks = disks;f->isFast = isFast;
    f->stepTime = USUAL_STEP;f->next = FDC_NEVER;
}

bool KEEPINRAM(FDCInterrupt)(const FDC *f) { return (f->status & FDC_INTERRUPT) != 0; }
int64_t KEEPINRAM(FDCNext)(const FDC *f) { return f->next; }
bool FDCIsBusy(const FDC *f) { return (f->status & FDC_BUSY) != 0; }

// *******************************************************************************************
//
//                                        Its commands
//
// *******************************************************************************************

static int _HowMany(int op) {                                                       // Parameters
    switch (op) {
        case OP_SEEK: case OP_READ_SPECIAL: return 1;
        case OP_DRIVE_STATUS: return 0;
        case OP_WRITE_SPECIAL: return 2;
        case OP_SPECIFY: return 4;
        case OP_FORMAT: return 5;
        case OP_READ_IDS: return 3;
        case 0x00: case 0x04: return 5;                                             // Scanning
    }
    return (op & 1) ? 3 : 2;
}

static void _End(FDC *f,uint8_t result,int64_t when) { f->kind = ENDING;f->result = result;f->next = when; }

/**
 * @brief      At once, and with no interrupt.
 */
static void _Answer(FDC *f,uint8_t result) { f->result = result;f->status = FDC_RESULT_FULL;f->kind = IDLE; }

static uint8_t _DriveStatus(FDC *f) {
    uint8_t s = 0x80;
    if (f->disks->isReady(0)) s |= 0x04;
    if (f->disks->isReady(1)) s |= 0x40;
    if (*_Track(f,f->drive) == 0) s |= 0x02;
    if (f->disks->isProtected(f->drive)) s |= 0x08;
    return s;
}

/**
 * @brief      When a sector comes round, if the head is there from a time.
 */
static int64_t _Arrives(const FDC *f,int sector,int64_t from) {
    if (f->isFast) return from + FAST_US;
    const int64_t place = (int64_t)(sector % f->disks->sectors) * TURN_US / f->disks->sectors + 1;
    const int64_t wait = (place - from % TURN_US + TURN_US) % TURN_US;
    return from + wait;
}

/**
 * @brief      Move the head.
 *
 * @return     When it is there.
 */
static int64_t _Seek(FDC *f,int track,int64_t now) {
    uint8_t *at = _Track(f,f->drive);
    const int steps = (track > *at) ? track - *at : *at - track;
    *at = track;
    return (f->isFast || steps == 0) ? now + FAST_US : now + (int64_t)steps * f->stepTime + SETTLE_US;
}

/**
 * @brief      The next sector, or the end.
 */
static void _StartSector(FDC *f,int64_t now) {
    const int op = f->command & 0x3F & ~1;
    if (f->left == 0) { _End(f,RESULT_OK,now + END_US);return; }
    const int track = *_Track(f,f->drive);
    if (op == OP_WRITE || op == OP_WRITE_DELETED) {
        if (f->sector >= f->disks->sectors) { _End(f,RESULT_NOT_FOUND,now + (f->isFast ? FAST_US : TURN_US * 2));return; }
        f->kind = WRITING;f->status |= FDC_REQUEST | FDC_INTERRUPT;f->next = now + BYTE_US;
    } else {
        if (!f->disks->read(f->drive,track,f->sector,f->buffer)) { _End(f,RESULT_NOT_FOUND,now + (f->isFast ? FAST_US : TURN_US * 2));return; }
        if (op == OP_VERIFY) { f->left--;f->sector++;f->kind = STARTING;f->next = f->isFast ? now + FAST_US : now + TURN_US / f->disks->sectors;return; }
        f->kind = READING;f->next = now + BYTE_US;
    }
    f->at = 0;f->size = FDC_SECTOR;
}

static void _Execute(FDC *f,int64_t now) {
    const int op = f->command & 0x3F;
    const uint8_t *p = f->parameters;
    if (f->command & 0xC0) f->drive = (f->command & 0x40) ? 0 : 1;
    f->status &= ~FDC_PARAMETER_FULL;
    switch (op) {
        case OP_SPECIFY:
            if (p[0] == 0x0D) f->stepTime = (p[1] == 0) ? USUAL_STEP : p[1] * STEP_UNIT;
            f->status = 0;f->kind = IDLE;
            return;
        case OP_WRITE_SPECIAL:
            f->special[p[0] & 63] = p[1];
            if (p[0] == SPECIAL_TRACK_0) f->track[0] = p[1];
            if (p[0] == SPECIAL_TRACK_1) f->track[1] = p[1];
            f->status = 0;f->kind = IDLE;
            return;
        case OP_READ_SPECIAL:
            _Answer(f,(p[0] == SPECIAL_TRACK_0) ? f->track[0] : (p[0] == SPECIAL_TRACK_1) ? f->track[1] : f->special[p[0] & 63]);
            return;
        case OP_DRIVE_STATUS:
            _Answer(f,_DriveStatus(f));
            return;
    }
    if (!f->disks->isReady(f->drive)) { _End(f,RESULT_NOT_READY,now + END_US);return; }
    f->special[SPECIAL_OUTPUT] |= 0x08;                                             // The head is down
    if (op == OP_SEEK) { _End(f,RESULT_OK,_Seek(f,p[0],now));return; }
    const bool isWriting = (op & ~1) == OP_WRITE || (op & ~1) == OP_WRITE_DELETED || op == OP_FORMAT;
    if (isWriting && f->disks->isProtected(f->drive)) { _End(f,RESULT_PROTECTED,now + END_US);return; }
    const int64_t there = _Seek(f,p[0],now);
    f->sector = p[1];f->left = (op & 1) ? p[2] & 31 : 1;f->at = 0;
    f->kind = STARTING;
    switch (op & ~1) {
        case OP_READ: case OP_READ_ALL: case OP_VERIFY: case OP_WRITE: case OP_WRITE_DELETED:
            f->next = _Arrives(f,f->sector,there);
            return;
    }
    if (op == OP_READ_IDS || op == OP_FORMAT) {
        f->sector = 0;f->left = (op == OP_FORMAT) ? p[2] & 31 : p[2];
        f->next = _Arrives(f,0,there);
        return;
    }
    LOG("The 8271 was given %02X, which isn't here",f->command);
    _End(f,RESULT_NOT_FOUND,now + END_US);
}

// *******************************************************************************************
//
//                                      As time passes
//
// *******************************************************************************************

/**
 * @brief      What starts when the disk has turned far enough.
 */
static void _Start(FDC *f,int64_t now) {
    const int op = f->command & 0x3F;
    if (op != OP_FORMAT && op != OP_READ_IDS) { _StartSector(f,now);return; }
    if (f->left == 0) { _End(f,RESULT_OK,now + END_US);return; }
    f->at = 0;f->size = 4;
    if (op == OP_FORMAT) { f->kind = FORMATTING;f->status |= FDC_REQUEST | FDC_INTERRUPT;f->next = now + BYTE_US;return; }
    const uint8_t id[4] = { *_Track(f,f->drive),0,f->sector % f->disks->sectors,1 };
    memcpy(f->buffer,id,4);
    f->kind = IDENTIFYING;f->next = now + BYTE_US;
}

/**
 * @brief      One of an ID or a sector has been moved : go on to the next.
 */
static void _Another(FDC *f,int64_t now) {
    f->left--;f->sector++;
    f->kind = STARTING;
    f->next = (f->left == 0) ? now : _Arrives(f,f->sector,now);
}

static void _Step(FDC *f,int64_t now) {
    switch (f->kind) {
        case STARTING: _Start(f,now);break;
        case READING: case IDENTIFYING:
            if (f->at == f->size) { _Another(f,now);break; }
            f->data = f->buffer[f->at++];
            f->status |= FDC_REQUEST | FDC_INTERRUPT;
            f->next = now + BYTE_US;
            break;
        case WRITING: case FORMATTING:
            f->buffer[f->at++] = f->data;
            if (f->at < f->size) { f->status |= FDC_REQUEST | FDC_INTERRUPT;f->next = now + BYTE_US;break; }
            if (f->kind == FORMATTING) {                                            // Its ID : the third is the sector's number
                const int sector = f->buffer[2];
                memset(f->buffer,0xE5,FDC_SECTOR);
                f->disks->write(f->drive,f->parameters[0],sector,f->buffer);
            } else if (!f->disks->write(f->drive,*_Track(f,f->drive),f->sector,f->buffer)) { _End(f,RESULT_NOT_FOUND,now + END_US);break; }
            _Another(f,now);
            break;
        case ENDING:
            f->kind = IDLE;f->next = FDC_NEVER;
            f->status = FDC_RESULT_FULL | FDC_INTERRUPT;
            break;
        default: f->next = FDC_NEVER;
    }
}

void KEEPINRAM(FDCRun)(FDC *f,int64_t now) { while (f->next <= now) _Step(f,f->next); }

uint8_t FDCRead(FDC *f,FDCREGISTER reg,int64_t now) {
    FDCRun(f,now);
    switch (reg) {
        case FDC_COMMAND: return f->status;
        case FDC_PARAMETER: f->status &= ~(FDC_RESULT_FULL | FDC_INTERRUPT);return f->result;
        case FDC_DATA: f->status &= ~(FDC_REQUEST | FDC_INTERRUPT);return f->data;
        default: return 0xFF;
    }
}

void FDCWrite(FDC *f,FDCREGISTER reg,uint8_t d,int64_t now) {
    FDCRun(f,now);
    switch (reg) {
        case FDC_COMMAND:
            if (f->status & FDC_BUSY) return;
            f->command = d;f->given = 0;f->wanted = _HowMany(d & 0x3F);
            f->status = FDC_BUSY;
            if (f->wanted == 0) _Execute(f,now);
            break;
        case FDC_PARAMETER:
            if (!(f->status & FDC_BUSY) || f->given >= f->wanted) return;
            f->parameters[f->given++] = d;
            if (f->given == f->wanted) _Execute(f,now);
            break;
        case FDC_RESET: if (d & 1) FDCReset(f);break;
        case FDC_DATA: f->data = d;f->status &= ~(FDC_REQUEST | FDC_INTERRUPT);break;
    }
}
