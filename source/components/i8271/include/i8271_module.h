// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      i8271_module.h
//      Purpose :   The 8271 : a floppy disk controller, single density.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define FDC_DRIVES      (2)
#define FDC_SECTOR      (256)                                                       // Bytes. The only size there is here
#define FDC_NEVER       (INT64_MAX / 2)

//
//      Its registers. (On an Atom, $0A00-$0A02 and $0A04.)
//
typedef enum { FDC_COMMAND,FDC_PARAMETER,FDC_RESET,FDC_DATA } FDCREGISTER;          // Read : the status, the result, -, and data

#define FDC_BUSY        (0x80)                                                      // The status
#define FDC_PARAMETER_FULL (0x20)
#define FDC_RESULT_FULL (0x10)
#define FDC_INTERRUPT   (0x08)
#define FDC_REQUEST     (0x04)                                                      // A byte is wanted, or is there

//
//      The drives, by whatever has the disks. read and write give false if there is no such sector.
//
typedef struct {
    bool (*isReady)(int drive);
    bool (*isProtected)(int drive);
    bool (*read)(int drive,int track,int sector,uint8_t *data);
    bool (*write)(int drive,int track,int sector,const uint8_t *data);
    int sectors;                                                                    // On a track
} FDCDISKS;

typedef struct {
    const FDCDISKS *disks;
    uint8_t status,result,data;
    uint8_t command,parameters[5];
    int wanted,given;                                                               // Of them
    int drive;                                                                      // The one that was last chosen
    uint8_t special[64];                                                            // Special registers
    uint8_t track[FDC_DRIVES];                                                      // Where each head is
    int stepTime;                                                                   // Cycles from a track to the next
    bool isFast;                                                                    // Disks don't take time to turn or move
    int kind;                                                                       // What it is doing
    int64_t next;                                                                   // When it next does something
    int sector,left,at;                                                             // The sector, how many to go, and the byte in it
    int size;                                                                       // Of what is being moved
    uint8_t buffer[FDC_SECTOR];
} FDC;

void FDCReset(FDC *f);                                                              // (disks and isFast are kept)
uint8_t FDCRead(FDC *f,FDCREGISTER reg,int64_t now);                                // now is in microseconds
void FDCWrite(FDC *f,FDCREGISTER reg,uint8_t d,int64_t now);
void FDCRun(FDC *f,int64_t now);                                                    // Bring it up to date
int64_t FDCNext(const FDC *f);                                                      // When something next happens, or FDC_NEVER
bool FDCInterrupt(const FDC *f);                                                    // Its INT pin
bool FDCIsBusy(const FDC *f);
