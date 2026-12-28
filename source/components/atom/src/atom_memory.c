// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_memory.c
//      Purpose :   The Atom's memory : RAM, ROMs, and where they are.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In pages of 256 bytes, each with a pointer to read by and one to write by. NULL is a chip. Where there is nothing, $FF is read.
//
//          0000-03FF   RAM, always there           8000-83FF   the screen, always there
//          2800-3BFF   with 12K                    8400-97FF   with 12K
//          0400-7FFF   with 40K                    9800-9FFF   with 40K
//          2000-27FF and 3C00-3FFF, and the DOS at E000        the disk pack
//          0A00-0A7F   the 8271                    A000-AFFF   the utility ROM
//          B000-B3FF   the 8255                    B800-BBFF   the 6522
//          C000-CFFF   BASIC                       D000-DFFF   floating point      F000-FFFF   the system
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "atom_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGE            (256)
#define PAGES           (256)
#define ROM_SIZE        (0x1000)

uint8_t *memRAM = NULL;
const uint8_t *memRead[PAGES],*memFetch[PAGES];
uint8_t *memWrite[PAGES];
static uint8_t *system4K,*basic,*others[ATM_ROMS];                                  // 4K each
static bool isThere[ATM_ROMS];
static uint8_t nothing[PAGE],sink[PAGE];                                            // Read, and written, where there is no memory
static int size = RAM_40K;
static bool disks = true,isLeftOut = false,hasDisks = true;
static char utility[FS_MAXFILENAMESIZE+1] = "";

static void *_Allocate(int bytes) {
    #ifdef RUNTIME
    return calloc(1,bytes);
    #else
    void *p = heap_caps_calloc(1,bytes,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    return (p != NULL) ? p : heap_caps_calloc(1,bytes,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

bool MEMInitialise(void) {
    memRAM = _Allocate(0x10000);
    uint8_t *roms = _Allocate(ROM_SIZE * 5);
    if (memRAM == NULL || roms == NULL) return false;
    basic = roms;system4K = roms + ROM_SIZE;
    for (int i = ROM_FLOAT;i <= ROM_UTILITY;i++) others[i] = roms + ROM_SIZE * (i + 1);
    memset(nothing,0xFF,sizeof(nothing));
    return true;
}

/**
 * @brief      The tape routines are stopped at four places, for tapes that load at once. atom_cpu.c has them.
 */
static const struct { uint16_t address;uint8_t was; } traps[] = { { 0xFBEE,0x86 },{ 0xFC7C,0x86 },{ 0xFC76,0x20 },{ 0xFB95,0xA0 } };
#define TRAPS           ((int)(sizeof(traps) / sizeof(traps[0])))

static void _SetTraps(void) {
    for (int i = 0;i < TRAPS;i++) {
        uint8_t *p = system4K + (traps[i].address & 0xFFF);
        if (*p == traps[i].was) *p = TRAP; else LOG("It isn't the usual system ROM, so tapes aren't fast");
    }
}

void MEMSetROM(ATMROM which,const uint8_t *data,int bytes) {
    if (which == ROM_BASIC) { memcpy(basic,data,ROM_SIZE);memcpy(system4K,data + ROM_SIZE,ROM_SIZE);_SetTraps(); }
    else { memset(others[which],0xFF,ROM_SIZE);memcpy(others[which],data,(bytes < ROM_SIZE) ? bytes : ROM_SIZE); }
    isThere[which] = true;
}

static void _MapRAM(int from,int to) { for (int i = from >> 8;i <= to >> 8;i++) { memRead[i] = memFetch[i] = memRAM + i * PAGE;memWrite[i] = memRAM + i * PAGE; } }
static void _MapROM(int from,const uint8_t *rom) { for (int i = 0;i < ROM_SIZE / PAGE;i++) memRead[(from >> 8) + i] = memFetch[(from >> 8) + i] = rom + i * PAGE; }
static void _MapChip(int from,int to) { for (int i = from >> 8;i <= to >> 8;i++) { memRead[i] = NULL;memWrite[i] = NULL;memFetch[i] = nothing; } }

static void _Map(void) {
    hasDisks = disks && !isLeftOut && isThere[ROM_DISK];
    for (int i = 0;i < PAGES;i++) { memRead[i] = memFetch[i] = nothing;memWrite[i] = sink; }
    _MapRAM(0x0000,0x03FF);_MapRAM(0x8000,0x83FF);
    if (size == RAM_12K) { _MapRAM(0x2800,0x3BFF);_MapRAM(0x8000,0x97FF); }
    if (size == RAM_40K) _MapRAM(0x0000,0x9FFF);
    if (hasDisks) { _MapRAM(0x2000,0x27FF);_MapRAM(0x3C00,0x3FFF);_MapChip(0x0A00,0x0AFF);_MapROM(0xE000,others[ROM_DISK]); }
    if (isThere[ROM_UTILITY]) _MapROM(0xA000,others[ROM_UTILITY]);
    _MapChip(0xB000,0xB3FF);_MapChip(0xB800,0xBBFF);
    _MapROM(0xC000,basic);_MapROM(0xF000,system4K);
    if (isThere[ROM_FLOAT]) _MapROM(0xD000,others[ROM_FLOAT]);
}

/**
 * @brief      It has just been turned on. BASIC's random numbers start with what is in the RAM, and are all 0 if that is.
 */
void MEMReset(void) {
    uint32_t r = 0x1234567;
    for (int i = 0;i < 0x10000;i++) { r ^= r << 13;r ^= r >> 17;r ^= r << 5;memRAM[i] = r; }
    _Map();
}

bool MEMSetUtility(const char *name) {
    static uint8_t data[ROM_SIZE + 1];
    if (name[0] == '\0') { isThere[ROM_UTILITY] = false;utility[0] = '\0';_Map();return true; }
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t bytes = FSRead(h,data,sizeof(data));
    FSClose(h);
    if (bytes <= 0 || bytes > ROM_SIZE) return false;
    MEMSetROM(ROM_UTILITY,data,bytes);
    snprintf(utility,sizeof(utility),"%s",name);
    _Map();
    return true;
}
const char *MEMGetUtility(void) { return utility; }

void MEMSetSize(int n) { if (n >= 0 && n < ATM_RAMS) size = n; }
int MEMGetSize(void) { return size; }
void MEMSetDisks(bool on) { disks = on; }
bool MEMGetDisks(void) { return disks; }
bool MEMHasDisks(void) { return hasDisks; }
void MEMLeaveOutDisks(bool on) { isLeftOut = on; }

uint8_t MEMPeek(uint16_t a) {
    if (memRead[a >> 8] == NULL) return 0xFF;
    const uint8_t d = memRead[a >> 8][a & 0xFF];
    for (int i = 0;i < TRAPS && d == TRAP;i++) if (a == traps[i].address) return traps[i].was;
    return d;
}
void MEMPoke(uint16_t a,uint8_t d) { if (memWrite[a >> 8] != NULL) memWrite[a >> 8][a & 0xFF] = d; }
