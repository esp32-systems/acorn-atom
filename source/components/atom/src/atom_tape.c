// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_tape.c
//      Purpose :   The Atom's tapes : .uef, .csw and .tap
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The Atom has no hardware for tapes but one bit in and one out. At 300 baud a 0 is four waves of 1200Hz and a 1 is eight of
//      2400Hz. A byte is a 0, its bits from the lowest, and a 1. The ROM does all of it, by counting.
//
//      Here a tape is always a .uef, in memory : chunks of bytes, tones and silence. A .tap (Wouter Ras's) is files with a header of 22
//      bytes, and becomes the blocks that the ROM would have saved. A .csw is the lengths of half waves, and is listened to, just as the
//      ROM does it, to find the bytes in it.
//
//      Nothing tells the tape to stop, as the Atom has no motor control. So it goes only while the ROM is looking at it (as if somebody
//      had a finger on PAUSE), and a program can take as long as it likes between two files.
//
//      Fast, the ROM is given each byte as it asks (atom_cpu.c), and the tones before blocks are skipped.
//

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "atom_machine.h"
#include "atom_inflate.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define MOST_TAPE       (4 * 1024 * 1024)
#define SPARE           (32 * 1024)                                                 // Room to record in
#define HEADER          (12)
#define CHUNK           (6)                                                         // Before what is in each : its kind, and how long
#define SAVE_AFTER      (3 * ATM_CLOCK)
#define LOOKING         (5000)                                                      // The ROM looks at least this often while it reads.
#define USED            (100000)                                                    // It is in use until this long after it was last looked at,
#define SAVING          (3000000)                                                   // or recorded on : there are two seconds between blocks.
#define BITS            (10)                                                        // In a byte, with its start and stop
#define BYTE_TIME       (BITS * ATM_CLOCK / 300)
#define TONE_HZ         (2400)
#define ENOUGH_TONE     (4096 * (int64_t)ATM_CLOCK / (TONE_HZ * 2))                 // What the ROM counts before a block
#define NEVER           (-10 * (int64_t)ATM_CLOCK)

#define KIND_BYTES      (0x100)                                                     // A .uef's chunks
#define KIND_OTHER_BYTES (0x104)
#define KIND_TONE       (0x110)
#define KIND_TONE_BYTE  (0x111)
#define KIND_SILENCE    (0x112)
#define KIND_WAVES      (0x114)
#define KIND_SECONDS    (0x116)

typedef enum { ITEM_NONE,ITEM_BYTE,ITEM_TONE,ITEM_SILENCE } KIND;

static uint8_t *tape = NULL;
static int size = 0,space = 0;
static char where[FS_MAXFILENAMESIZE+1] = "";
static bool isChanged = false,isProtected = false,isFast = true;
static int64_t looked = NEVER,recorded = NEVER,recordEnds = NEVER;

typedef struct {
    int next,at,left;                                                               // Where it is in the file, and the bytes left in this chunk
    KIND kind;                                                                      // What is under the head,
    uint8_t value;
    int64_t length,done;                                                            // how long it is, and how much of it has gone by
} HEAD;
static HEAD head;

static void *_Allocate(int bytes) {
    #ifdef RUNTIME
    return malloc(bytes);
    #else
    return heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static inline int _Word(const uint8_t *p) { return p[0] | (p[1] << 8); }
static inline int _Long(const uint8_t *p) { return (_Word(p) | (_Word(p + 2) << 16)) & 0x7FFFFFFF; }

/**
 * @return     A .uef's floating point : 23 bits, their sign, and an exponent.
 */
static double _Float(const uint8_t *p) {
    const int exponent = ((p[3] & 0x7F) << 1) | (p[2] >> 7);
    double v = (_Word(p) | ((p[2] & 0x7F) << 16) | 0x800000) / 8388608.0;
    for (int i = 127;i < exponent;i++) v *= 2;
    for (int i = exponent;i < 127;i++) v /= 2;
    return (p[3] & 0x80) ? 0 : v;
}

// *******************************************************************************************
//
//                                       What is on the tape
//
// *******************************************************************************************

static void _Rewind(HEAD *h) { memset(h,0,sizeof(*h));h->next = HEADER; }

static void _Is(HEAD *h,KIND kind,double seconds) {
    h->kind = kind;h->done = 0;
    h->length = (seconds > 3600) ? (int64_t)3600 * ATM_CLOCK : (int64_t)(seconds * ATM_CLOCK) + 1;
}

/**
 * @brief      The next thing on the tape. Its speed isn't looked at : the ROM only has one.
 */
static void _Next(HEAD *h) {
    while (true) {
        if (h->left > 0) {                                                          // More of this chunk's bytes
            h->left--;h->value = tape[h->at++];
            h->kind = ITEM_BYTE;h->done = 0;h->length = BYTE_TIME;
            return;
        }
        const uint8_t *p = tape + h->next;
        if (tape == NULL || h->next + CHUNK > size || _Long(p + 2) > size - h->next - CHUNK) { h->kind = ITEM_NONE;return; }
        const int length = _Long(p + 2),at = h->next + CHUNK;
        const uint8_t *d = p + CHUNK;
        h->next = at + length;
        switch (_Word(p)) {
            case KIND_BYTES: h->at = at;h->left = length;break;
            case KIND_OTHER_BYTES: if (length > 3) { h->at = at + 3;h->left = length - 3; }break;
            case KIND_TONE: if (length >= 2) { _Is(h,ITEM_TONE,_Word(d) / (double)TONE_HZ);return; }break;
            case KIND_TONE_BYTE: if (length >= 4) { _Is(h,ITEM_TONE,(_Word(d) + _Word(d + 2)) / (double)TONE_HZ);return; }break;
            case KIND_WAVES: if (length >= 3) { _Is(h,ITEM_SILENCE,(_Word(d) | (d[2] << 16)) / (double)TONE_HZ);return; }break;
            case KIND_SILENCE: if (length >= 2) { _Is(h,ITEM_SILENCE,_Word(d) / (double)TONE_HZ);return; }break;
            case KIND_SECONDS: if (length >= 4) { _Is(h,ITEM_SILENCE,_Float(d));return; }break;
        }
    }
}

/**
 * @brief      The tape has moved.
 */
static void KEEPINRAM(_Move)(HEAD *h,int64_t by) {
    if (h->kind == ITEM_NONE) _Next(h);
    h->done += by;
    while (h->kind != ITEM_NONE && h->done >= h->length) {
        const int64_t over = h->done - h->length;
        _Next(h);
        h->done = over;
    }
}

bool KEEPINRAM(TAPLevel)(int64_t now) {
    if (tape == NULL) return false;
    const int64_t by = now - looked;
    looked = now;
    _Move(&head,(by > 0 && by < LOOKING) ? by : 0);
    if (isFast) while (head.kind == ITEM_BYTE) _Next(&head);                        // It is looking for the next tone.
    if (head.kind == ITEM_TONE) return (head.done * (TONE_HZ * 2) / ATM_CLOCK) & 1;
    if (head.kind != ITEM_BYTE) return false;
    const int thirds = (int)head.done * 3,bit = thirds / 10000,part = thirds % 10000;
    const bool is1 = bit == 0 ? false : (bit > 8) ? true : (head.value >> (bit - 1)) & 1;
    return (part * (is1 ? 16 : 8) / 10000) & 1;
}

bool TAPToBlock(int64_t now) {
    looked = now;
    if (tape == NULL) return false;
    int64_t tone = 0;
    if (head.kind == ITEM_BYTE || head.kind == ITEM_NONE) _Next(&head);             // These bytes had no tone.
    for (;head.kind != ITEM_NONE;_Next(&head)) {
        if (head.kind == ITEM_BYTE && tone >= ENOUGH_TONE) return true;
        tone = (head.kind == ITEM_TONE) ? tone + head.length - head.done : 0;
    }
    return false;
}

int TAPTakeByte(int64_t now) {
    looked = now;
    if (tape == NULL) return -1;
    while (head.kind != ITEM_BYTE || head.done > BYTE_TIME / BITS) {                // (The one there has begun already.)
        _Next(&head);
        if (head.kind == ITEM_NONE) return -1;
    }
    const uint8_t value = head.value;
    _Next(&head);
    return value;
}

bool TAPIsTurning(void) {
    const int64_t now = ATMClock();
    return tape != NULL && ((now - looked < USED && head.kind != ITEM_NONE) || now - recorded < SAVING);
}

// *******************************************************************************************
//
//                                           Making them
//
// *******************************************************************************************

static bool _Room(int bytes) {
    if (size + bytes <= space) return true;
    if (size + bytes + SPARE > MOST_TAPE) return false;
    uint8_t *bigger = _Allocate(size + bytes + SPARE);
    if (bigger == NULL) return false;
    if (tape != NULL) memcpy(bigger,tape,size);
    free(tape);
    tape = bigger;space = size + bytes + SPARE;
    return true;
}

static int lastBytes = -1;                                                          // Where the chunk of bytes at the end is, or -1

static void _Put(int value,int bytes) { for (;bytes > 0;bytes--,value >>= 8) tape[size++] = value; }
static void _PutChunk(int kind,int value) { if (_Room(CHUNK + 2)) { _Put(kind,2);_Put(2,4);_Put(value,2); }lastBytes = -1; }

static void _PutByte(uint8_t d) {
    if (!_Room(CHUNK + 1)) return;
    if (lastBytes < 0) { lastBytes = size;_Put(KIND_BYTES,2);_Put(0,4); }
    _Put(d,1);
    const int length = size - lastBytes - CHUNK;
    for (int i = 0;i < 4;i++) tape[lastBytes + 2 + i] = length >> (i * 8);
}

static void _PutTone(double seconds) {
    for (int64_t waves = seconds * TONE_HZ;waves > 0;waves -= 0xFFFF) _PutChunk(KIND_TONE,(waves > 0xFFFF) ? 0xFFFF : (int)waves);
}

static bool _Start(void) {
    static const uint8_t start[HEADER] = { 'U','E','F',' ','F','i','l','e','!',0,10,0 };
    tape = NULL;size = space = 0;lastBytes = -1;
    if (!_Room(HEADER)) return false;
    memcpy(tape,start,HEADER);size = HEADER;
    return true;
}

/**
 * @brief      A byte is being saved. It goes at the end of the tape, after as much tone as there was time since the last.
 */
void TAPRecord(uint8_t d,int64_t now) {
    if (tape == NULL || isProtected) return;
    const double since = (now - recordEnds) / (double)ATM_CLOCK;
    if (since > 0.02) { if (since > 10) _PutChunk(KIND_SILENCE,TONE_HZ);_PutTone((since > 5) ? 5 : since); }
    _PutByte(d);
    recorded = now;recordEnds = now + (isFast ? 0 : BYTE_TIME);
    isChanged = true;
    head.next = size;head.left = 0;head.kind = ITEM_NONE;                           // The tape is after it.
}

#define BLOCK           (256)
#define LEADER          (2.0)                                                       // Seconds of tone before each block, and
#define SECOND_TONE     (0.5)                                                       // between its header and what is in it
#define FLAG_MORE       (0x80)                                                      // There is another block after it
#define FLAG_DATA       (0x40)                                                      // It has something in it
#define FLAG_NOT_FIRST  (0x20)
#define TAP_NAME        (16)
#define TAP_HEADER      (TAP_NAME + 6)

static uint8_t sum;
static void _Summed(int d) { _PutByte(d);sum += d; }

/**
 * @brief      A file, as the ROM saves it.
 */
static void _PutFile(const char *name,int load,int start,const uint8_t *data,int bytes) {
    for (int n = 0,at = 0;at < bytes || n == 0;n++,at += BLOCK) {
        const int count = (bytes - at < BLOCK) ? bytes - at : BLOCK;
        _PutTone(LEADER);
        sum = 0;
        for (int i = 0;i < 4;i++) _Summed('*');
        for (const char *p = name;*p != '\0';p++) _Summed(*p);
        _Summed('\r');
        _Summed((at + BLOCK < bytes ? FLAG_MORE : 0) | (count > 0 ? FLAG_DATA : 0) | (n > 0 ? FLAG_NOT_FIRST : 0));
        _Summed(n >> 8);_Summed(n & 0xFF);_Summed((count - 1) & 0xFF);              // High bytes are first here.
        _Summed(start >> 8);_Summed(start & 0xFF);_Summed((load + at) >> 8);_Summed((load + at) & 0xFF);
        _PutTone(SECOND_TONE);
        for (int i = 0;i < count;i++) _Summed(data[at + i]);
        _PutByte(sum);
    }
}

static bool _FromTAP(const uint8_t *data,int bytes) {
    int files = 0;
    while (bytes >= TAP_HEADER) {
        char name[TAP_NAME + 1];
        memcpy(name,data,TAP_NAME);name[TAP_NAME] = '\0';
        const int length = _Word(data + TAP_NAME + 4);
        if (name[0] <= ' ' || length > bytes - TAP_HEADER) break;
        name[13] = '\0';                                                            // The ROM has room for 13.
        _PutFile(name,_Word(data + TAP_NAME),_Word(data + TAP_NAME + 2),data + TAP_HEADER,length);
        data += TAP_HEADER + length;bytes -= TAP_HEADER + length;files++;
    }
    _PutTone(LEADER);
    return files > 0;
}

// *******************************************************************************************
//
//                                       Listening to a .csw
//
// *******************************************************************************************

#define LONG_HALF       (312)                                                       // Microseconds. A 0's half waves are 417, and a 1's 208
#define START_HALVES    (8)
#define BIT_TIME        (3341)                                                      // What the ROM listens for
#define LEAST_FOR_1     (12)                                                        // Changes in that time
#define LONGEST_HALF    (5000)                                                      // Any more is silence

static struct { int isLong,shorts,bit,changes;double left;uint8_t value; } ear;     // bit : -1 while it waits for one to start

static void _HeardGap(void) {                                                       // Before a byte, or a silence
    if (ear.shorts > 48) _PutTone(ear.shorts / 2.0 / TONE_HZ);                      // (The 1 that ends each byte is 16.)
    ear.shorts = 0;
}

/**
 * @brief      The level stayed the same for a time, and then changed.
 */
static void _Hear(double us) {
    if (us > LONGEST_HALF) {
        if (ear.bit >= 0) ear.bit = -1;
        _HeardGap();
        for (double s = us / ATM_CLOCK;s > 0;s -= 20) _PutChunk(KIND_SILENCE,(int)((s > 20 ? 20 : s) * TONE_HZ));
        ear.isLong = 0;
        return;
    }
    if (ear.bit < 0) {
        if (us < LONG_HALF) { ear.isLong = 0;ear.shorts++;return; }
        if (++ear.isLong < START_HALVES) return;
        _HeardGap();
        ear.isLong = 0;ear.bit = 0;ear.changes = 0;ear.left = BIT_TIME;ear.value = 0;
        return;
    }
    while (us >= ear.left) {
        us -= ear.left;
        ear.value = (ear.value >> 1) | (ear.changes >= LEAST_FOR_1 ? 0x80 : 0);
        ear.changes = 0;ear.left = BIT_TIME;
        if (++ear.bit == 8) { _PutByte(ear.value);ear.bit = -1;return; }
    }
    ear.left -= us;ear.changes++;
}

/**
 * @brief      A .csw, of version 1, or 2 which is usually packed as zlib does it. A length is a byte, or 0 and then four.
 */
static bool _FromCSW(const uint8_t *data,int bytes) {
    if (bytes < 0x34 || memcmp(data,"Compressed Square Wave\x1A",23) != 0) return false;
    const bool isTwo = data[0x17] == 2;
    const uint8_t *from = data + 0x20;
    int count = bytes - 0x20,rate = _Word(data + 0x19);
    uint8_t *unpacked = NULL;
    if (isTwo) {
        rate = _Long(data + 0x19);
        const int halves = _Long(data + 0x1D),start = 0x34 + data[0x23];
        if (start + 2 >= bytes) return false;
        from = data + start;count = bytes - start;
        if (data[0x21] == 2) {
            const int most = halves + 64 * 1024;                                    // The long ones are five bytes each.
            if (halves <= 0 || most > 4 * MOST_TAPE || (unpacked = _Allocate(most)) == NULL) return false;
            count = ARCInflate(from + 2,count - 2,unpacked,most);from = unpacked;
        }
    }
    if (rate < 4000 || count <= 0) { free(unpacked);return false; }
    memset(&ear,0,sizeof(ear));ear.bit = -1;
    for (int i = 0;i < count;) {
        int length = from[i++];
        if (length == 0) { if (i + 4 > count) break;length = _Long(from + i);i += 4; }
        _Hear(length * (double)ATM_CLOCK / rate);
    }
    _Hear(LONGEST_HALF + 1);
    free(unpacked);
    return true;
}

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

const char *TAPWhere(void) { return where; }
int TAPPercent(void) { return (tape == NULL || size <= HEADER) ? 0 : (int)((int64_t)((head.left > 0) ? head.at : head.next) * 100 / size); }
bool TAPIsIn(void) { return tape != NULL; }
bool TAPIsFast(void) { return isFast; }
void TAPSetFast(bool on) { isFast = on; }
void TAPRewind(void) { _Rewind(&head); }

static const char *_Type(const char *name) { const char *t = strrchr(name,'.');return (t == NULL) ? "" : t; }

bool TAPIsTape(const char *name) {
    return strcasecmp(_Type(name),".uef") == 0 || strcasecmp(_Type(name),".csw") == 0 || strcasecmp(_Type(name),".tap") == 0;
}

void TAPFlush(void) {
    if (!isChanged) return;
    isChanged = false;
    _PutTone(LEADER);
    int32_t h = STGIsAvailable() ? FSOpenMode(where,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0 && FSWrite(h,tape,size) == size;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    if (!ok) { LOG("Can't write to %s",where);isProtected = true; }
}

void TAPUpdate(void) { if (isChanged && ATMClock() - recorded > SAVE_AFTER) TAPFlush(); }

// *******************************************************************************************
//
//                                    What to type to start it
//
// *******************************************************************************************

#define BASIC_START     (0x0D)                                                      // The first byte of a program in BASIC
#define TEXT            (0x2900)                                                    // Where it is
#define SCREEN          (0x8000)
#define ROM_PROMPT      (0xC2B2)                                                    // Where SAVE says that one starts. (Others use RUN's, $CE86.)

typedef struct { char name[16];int number,count,load,start,first,second; } TAPEBLOCK;

static int _Following(HEAD *h) {
    do { _Next(h); } while (h->kind != ITEM_BYTE && h->kind != ITEM_NONE);
    return (h->kind == ITEM_NONE) ? -1 : h->value;
}

/**
 * @brief      Find the next block, and leave the head after it.
 */
static bool _NextBlock(HEAD *h,TAPEBLOCK *b) {
    int stars = 0,n = 0,d;
    memset(b,0,sizeof(*b));
    while ((d = _Following(h)) >= 0) {
        if (stars < 4) { stars = (d == '*') ? stars + 1 : 0;continue; }
        if (d != '\r') { b->name[n++] = d;if (n >= 14) stars = n = 0;continue; }
        uint8_t facts[8];                                                           // Its flag, number, length - 1, start and load address
        for (int i = 0;i < 8;i++) facts[i] = _Following(h);
        b->name[n] = '\0';
        b->number = (facts[1] << 8) | facts[2];b->count = (facts[0] & FLAG_DATA) ? facts[3] + 1 : 0;
        b->start = (facts[4] << 8) | facts[5];b->load = (facts[6] << 8) | facts[7];
        for (int i = 0;i < b->count;i++) { d = _Following(h);if (i == 0) b->first = d;if (i == 1) b->second = d; }
        return h->kind != ITEM_NONE;
    }
    return false;
}

/**
 * @return     What to type. It is LOAD and RUN for BASIC, *RUN for what isn't (or says that it starts at the ROM's RUN), and *LOAD and RUN for BASIC that has its variables' memory
 *             saved with it, from $2800. (One, The Africa Diamond, has a first line that looks like the end, so that RUN won't.) If the first file is only a list of what is on the tape, that is shown, unless there is one program.
 */
const char *TAPCommand(void) {
    static char text[64];
    HEAD h;
    TAPEBLOCK b,first;
    int programs = 0,files = 0;
    bool isBasic = false,isWhole = false,isIndex = false,isLocked = false;
    memset(&first,0,sizeof(first));
    _Rewind(&h);
    while (_NextBlock(&h,&b)) {
        if (b.number == 1 && strcmp(b.name,first.name) == 0 && b.load == TEXT && b.first == BASIC_START) isWhole = true;
        if (b.number != 0) continue;
        if (files == 0) isIndex = b.load == SCREEN && b.start == SCREEN;
        else if (b.load <= TEXT || b.load == SCREEN + 0x200 || b.load == SCREEN + 0x1E0) programs++;
        if (files == 0 || (isIndex && files == 1)) { first = b;isWhole = false;isBasic = b.first == BASIC_START && (b.start == b.load || b.start == ROM_PROMPT); }
        files++;
    }
    const char *key = isFast ? "" : " ";                                            // For PLAY TAPE
    if (!isIndex || programs < 2) isLocked = first.first == BASIC_START && first.load == TEXT && first.second >= 0x80;
    if (isIndex && programs > 1) snprintf(text,sizeof(text),"*LOAD\"INDEX\"\n%s",key);
    else if (isLocked) snprintf(text,sizeof(text),"*LOAD\"%s\"\n%s?#2901=0\nRUN\n",first.name,key);
    else if (isWhole) snprintf(text,sizeof(text),"*LOAD\"%s\"\n%sRUN\n",first.name,key);
    else if (isBasic || files == 0) snprintf(text,sizeof(text),"LOAD\"%s\"\n%sRUN\n",first.name,key);
    else snprintf(text,sizeof(text),"*RUN\"%s\"\n%s",first.name,key);
    return text;
}

bool TAPInsertData(const char *name,const uint8_t *data,int bytes) {
    TAPFlush();
    uint8_t *old = tape;
    const int oldSize = size,oldSpace = space;
    bool ok = true;
    tape = NULL;size = space = 0;
    if (name[0] != '\0') {
        if (strcasecmp(_Type(name),".uef") == 0) {
            uint32_t whole = bytes;
            if (bytes > 18 && data[0] == 0x1F && data[1] == 0x8B) tape = ARCUnzip(data,bytes,&whole);
            else if (bytes <= MOST_TAPE && (tape = _Allocate(bytes)) != NULL) memcpy(tape,data,bytes);
            size = space = whole;
            ok = tape != NULL && size >= HEADER && size <= MOST_TAPE && memcmp(tape,"UEF File!",10) == 0;
        } else ok = _Start() && ((strcasecmp(_Type(name),".csw") == 0) ? _FromCSW(data,bytes) : _FromTAP(data,bytes));
        if (!ok) { free(tape);tape = old;size = oldSize;space = oldSpace;return false; }
    }
    free(old);
    lastBytes = -1;
    isProtected = strcasecmp(_Type(name),".uef") != 0;                              // The others aren't written.
    snprintf(where,sizeof(where),"%s",name);
    looked = recorded = recordEnds = NEVER;
    TAPRewind();
    return true;
}

bool TAPInsert(const char *name) {
    if (name[0] == '\0') return TAPInsertData("",NULL,0);
    if (!TAPIsTape(name)) return false;
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t bytes = FSSize(h);
    uint8_t *data = (bytes > 0 && bytes <= MOST_TAPE) ? _Allocate(bytes) : NULL;
    const bool ok = data != NULL && FSRead(h,data,bytes) == bytes;
    FSClose(h);
    const bool isIn = ok && TAPInsertData(name,data,bytes);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) isProtected = true;
    return isIn;
}

bool TAPCreate(const char *name) {
    static const uint8_t start[HEADER] = { 'U','E','F',' ','F','i','l','e','!',0,10,0 };
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    if (h < 0) return false;
    const bool ok = FSWrite(h,(uint8_t *)start,HEADER) == HEADER;
    return FSClose(h) >= 0 && ok;
}
