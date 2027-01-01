// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_machine.h
//      Purpose :   The Atom : its chips, clock, and running it.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "i8255_module.h"
#include "i8271_module.h"
#include "mc6847_module.h"
#include "via_module.h"
#include "roms_module.h"

#define ATM_NAME        "acorn-atom"                                                // The directories on the card : /software/acorn-atom and /systems/roms/acorn-atom
#define ATM_CLOCK       (1000000)
#define ATM_LINES       (262)
#define ATM_FRAME       (ATM_LINES * 572 / 9)                                       // Cycles : a line is 227.5 of the 6847's, at 3.579545MHz. 60.05 frames a second
#define ATM_SHOWN       (240)                                                       // Lines of the display, with the border
#define ATM_MAX_SPEED   (16)
#define ATM_DRIVES      (FDC_DRIVES)
#define ATM_TAPE        (ATM_DRIVES)                                                // The menu's, and control.py's, number for the tape
#define ATM_SCREEN      (0x8000)

typedef enum { RAM_2K,RAM_12K,RAM_40K,ATM_RAMS } ATMRAM;
typedef enum { ROM_BASIC,ROM_FLOAT,ROM_DISK,ROM_UTILITY,ATM_ROMS } ATMROM;          // In the order that ATMSetROMs() has them

typedef struct {
    PPI ppi;
    VIA via;
    FDC fdc;
    VDG vdg;
    int line;                                                                       // Of the frame. 0 is the first that the 6847 shows
} ATM;
extern ATM atm;

typedef struct { uint8_t line,pins,row,isColour,data[VDG_MOST_BYTES]; } ATMLINE;    // All that is needed to draw one
typedef struct { uint64_t cycles,busy;uint32_t frames,drawn; } ATMSTATISTICS;

//      atom_machine.c
bool ATMInitialise(void);
void ATMSetROMs(const ROMFILE *roms);
void ATMReset(void);                                                                // Turn it off, and on
void ATMPressBreak(void);                                                           // The BREAK key : its memory stays
void ATMRunFrame(bool draw);
int64_t ATMClock(void);                                                             // Cycles since it began, which are microseconds
void ATMSetColour(bool on);                                                         // With the colour board
bool ATMGetColour(void);
void ATMSetTurbo(bool on);                                                          // The CPU as fast as it will go, and nothing else faster
bool ATMGetTurbo(void);
void ATMAdjustTurbo(int taken,int most);
uint8_t ATMReadChip(uint16_t a,uint16_t pc);                                        // pc : after the instruction that is looking
void ATMWriteChip(uint16_t a,uint8_t d);
//      atom_memory.c
extern uint8_t *memRAM;                                                             // 64K, whatever is fitted
extern const uint8_t *memRead[256];                                                 // Where each page is. NULL : a chip
extern uint8_t *memWrite[256];
extern const uint8_t *memFetch[256];                                                // The same, but never NULL
bool MEMInitialise(void);
void MEMReset(void);                                                                // Set what is fitted, and put rubbish in the RAM
void MEMSetROM(ATMROM which,const uint8_t *data,int size);                          // It is copied
bool MEMSetUtility(const char *name);                                               // A ROM for $A000, on the storage : 4K at most. "" for none
const char *MEMGetUtility(void);
void MEMSetSize(int size);                                                          // ATMRAM. From the next reset, as is
int MEMGetSize(void);
void MEMSetDisks(bool on);                                                          // the disk pack, with its ROM and RAM
bool MEMGetDisks(void);
bool MEMHasDisks(void);                                                             // It is there now
void MEMLeaveOutDisks(bool on);                                                     // For a tape, which may want its memory
uint8_t MEMPeek(uint16_t a);                                                        // The chips give $FF
void MEMPoke(uint16_t a,uint8_t d);
//      atom_cpu.c
#define TRAP            (0x02)                                                      // An opcode that stops a 6502, put in the ROM's tape routines
int CPUSliceDone(void);                                                             // Cycles, before the instruction that is running, that aren't in m6502.totalCycles yet
void CPURun(int cycles);
//      atom_run.c
bool ATMUpdate(void);                                                               // Run a frame, if it is time for one
void ATMSetSpeed(int times);                                                        // 0 is flat out
int ATMGetSpeed(void);
bool ATMIsFlatOut(void);                                                            // It is now, perhaps as a tape is loading
void ATMPause(bool on);
bool ATMIsPaused(void);
void ATMRunFrames(uint32_t frames);                                                 // then pause
uint32_t ATMFramesLeft(void);
void ATMDrawNextFrame(void);                                                        // All of it, whatever else is going on
ATMSTATISTICS *ATMGetStatistics(void);
//      atom_video.c
bool VIDInitialise(void);
bool VIDReady(void);
void VIDFlush(void);
void VIDFrame(void);                                                                // One has ended
void VIDRedraw(void);
void VIDLine(const ATMLINE *l);                                                     // line is the display's, 0-239. The first and last 24 are border
//      atom_sound.c
bool AUDInitialise(int sampleRate);
void AUDSpeaker(int level,int64_t now);
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
void AUDSetTap(void (*tap)(int16_t sample));                                        // Tests : given each sample
//      atom_keyboard.c
void KEYUpdate(void);                                                               // Once a frame
uint8_t KEYRow(int row);                                                            // Bits 0-5 : 0 for a key that is down
bool KEYIsShift(void);
bool KEYIsControl(void);
bool KEYIsRepeat(void);
void KEYScanned(void);                                                              // The ROM has looked for a key
void KEYType(const char *text);                                                     // \n is RETURN
void KEYTypeWhenAsked(const char *text);                                            // Only when the ROM is waiting for a key
bool KEYIsTyping(void);
bool KEYIsStarting(void);                                                           // KEYTypeWhenAsked()'s
void KEYSetStick(int n,int bits);                                                   // 1 up, 2 down, 4 left, 8 right, 16 fire
void KEYHoldStick(int n,int bits);                                                  // as well as the real one
void KEYSetLayout(int layout);                                                      // Which keys a joystick is
int KEYGetLayout(void);
int KEYLayouts(void);
const char *KEYLayoutName(int layout);
//      atom_disk.c
extern const FDCDISKS dskDisks;
bool DSKInsert(int drive,const char *name);                                         // .dsk on the storage, or "" for none
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read. It is saved there, if it is written to
bool DSKCreate(const char *name);                                                   // Make an empty one's file
const char *DSKWhere(int drive);
const char *DSKCommand(void);                                                       // What to type to start what is in drive 0
void DSKUpdate(void);                                                               // Save what was written, when it is quiet. Call it each frame
void DSKFlush(void);                                                                // Save it now
//      atom_tape.c
bool TAPInsert(const char *name);                                                   // .uef, .csw or .tap on the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);                  // Or one that has been read
bool TAPCreate(const char *name);                                                   // Make an empty one's file, .uef
bool TAPIsTape(const char *name);                                                   // By how its name ends
const char *TAPWhere(void);
const char *TAPCommand(void);                                                       // What to type to start it
int TAPPercent(void);                                                               // How far through it is
void TAPRewind(void);
bool TAPLevel(int64_t now);                                                         // What is on it now. It moves only while this is asked
bool TAPToBlock(int64_t now);                                                       // Fast : to the next bytes that have enough tone before them
int TAPTakeByte(int64_t now);                                                       // Fast : the next, or -1 if there are no more
void TAPRecord(uint8_t d,int64_t now);                                              // A byte is being saved
bool TAPIsTurning(void);                                                            // It has been used just now
bool TAPIsIn(void);
bool TAPIsFast(void);
void TAPSetFast(bool on);
void TAPUpdate(void);                                                               // Save what was recorded. Call it each frame
void TAPFlush(void);                                                                // Save it now
//      atom_printer.c
void PRNStrobe(uint8_t d);                                                          // A character for it
void PRNUpdate(void);                                                               // Write them to /software/acorn-atom/printer.txt. Call it each frame
void PRNFlush(void);
