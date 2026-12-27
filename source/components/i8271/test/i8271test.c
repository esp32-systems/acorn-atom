// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      i8271test.c
//      Purpose :   Tests the 8271.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "i8271_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

#define SECTORS         (10)
#define TRACKS          (40)

static uint8_t disk[TRACKS][SECTORS][FDC_SECTOR];
static bool isProtected = false;
static bool _IsReady(int d) { return d == 0; }
static bool _IsProtected(int d) { return isProtected; }
static bool _Read(int d,int t,int s,uint8_t *data) { if (t >= TRACKS || s >= SECTORS) return false;memcpy(data,disk[t][s],FDC_SECTOR);return true; }
static bool _Write(int d,int t,int s,const uint8_t *data) { if (t >= TRACKS || s >= SECTORS) return false;memcpy(disk[t][s],data,FDC_SECTOR);return true; }
static const FDCDISKS disks = { _IsReady,_IsProtected,_Read,_Write,SECTORS };

static FDC f;
static int64_t now = 0;
static uint8_t moved[8 * FDC_SECTOR];                                               // What came, or what is to go
static int count;                                                                   // How many
static int64_t least;                                                               // The shortest time between two

/**
 * @brief      Do a command as a program does : move a byte at each interrupt, until there is a result.
 */
static int _Do(int command,int n,int p0,int p1,int p2,int p3,int p4) {
    const int p[5] = { p0,p1,p2,p3,p4 };
    FDCWrite(&f,FDC_COMMAND,command,now);
    for (int i = 0;i < n;i++) FDCWrite(&f,FDC_PARAMETER,p[i],now);
    const bool isOut = (command & 0x3F) == 0x0B || (command & 0x3F) == 0x23;
    int64_t last = -1;
    count = 0;least = FDC_NEVER;
    for (int64_t end = now + 5000000;now < end;now = (FDCNext(&f) < end) ? FDCNext(&f) : end) {
        const uint8_t s = FDCRead(&f,FDC_COMMAND,now);
        if (s & FDC_REQUEST) {
            if (last >= 0 && now - last < least) least = now - last;
            last = now;
            if (isOut) FDCWrite(&f,FDC_DATA,moved[count++],now); else moved[count++] = FDCRead(&f,FDC_DATA,now);
        } else if (s & FDC_RESULT_FULL) return FDCRead(&f,FDC_PARAMETER,now);
    }
    return -1;
}

int main(void) {
    for (int t = 0;t < TRACKS;t++) for (int s = 0;s < SECTORS;s++) for (int i = 0;i < FDC_SECTOR;i++) disk[t][s][i] = t * 7 + s * 31 + i;
    f.disks = &disks;FDCReset(&f);
    _Check("After a reset it does nothing",FDCRead(&f,FDC_COMMAND,now) == 0 && FDCNext(&f) == FDC_NEVER);
    _Check("It reads two sectors",_Do(0x53,3,3,4,0x22,0,0) == 0 && count == 512 && memcmp(moved,disk[3][4],512) == 0);
    _Check("A byte comes each 64us",least == 64);
    _Check("There is no interrupt once the result is read",!FDCInterrupt(&f) && !FDCIsBusy(&f));
    int64_t from = now;
    _Do(0x53,3,3,4,0x21,0,0);from = now;_Do(0x53,3,3,4,0x21,0,0);
    _Check("The same sector is a turn later, 200ms",now - from > 199000 && now - from < 201000);
    from = now;
    _Check("It seeks",_Do(0x69,1,13,0,0,0,0) == 0);
    _Check("10 tracks take 10 steps of 12ms, and to settle",now - from > 135000 && now - from < 145000);
    for (int i = 0;i < 256;i++) moved[i] = 255 - i;
    _Check("It writes a sector",_Do(0x4B,3,20,9,0x21,0,0) == 0 && count == 256 && disk[20][9][0] == 255 && disk[20][9][255] == 0);
    _Check("There is no sector 10",_Do(0x53,3,20,10,0x21,0,0) == 0x18);
    _Check("Nor a disk in drive 1",_Do(0x93,3,0,0,0x21,0,0) == 0x10);
    isProtected = true;
    _Check("A protected disk isn't written",_Do(0x4B,3,20,9,0x21,0,0) == 0x12 && disk[20][9][0] == 255);
    isProtected = false;
    for (int s = 0;s < SECTORS;s++) { moved[s * 4] = 5;moved[s * 4 + 1] = 0;moved[s * 4 + 2] = s;moved[s * 4 + 3] = 1; }
    _Check("It formats a track",_Do(0x63,5,5,21,0x2A,0,16) == 0 && count == 40 && disk[5][0][0] == 0xE5 && disk[5][9][255] == 0xE5 && disk[6][0][0] != 0xE5);
    _Check("It verifies, with no bytes to move",_Do(0x5F,3,7,0,0x2A,0,0) == 0 && count == 0);
    f.isFast = true;from = now;
    _Do(0x53,3,39,0,0x21,0,0);
    _Check("Fast, a sector on another track takes under 20ms",now - from < 20000 && count == 256);
    printf("%d wrong\n",failed);
    return failed != 0;
}
