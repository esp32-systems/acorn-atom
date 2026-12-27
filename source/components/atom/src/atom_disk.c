// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_disk.c
//      Purpose :   The Atom's disks : .dsk
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .dsk is the sectors in order, 256 bytes each, ten to a track, with 40 tracks (or 80). It is kept in memory. What is written
//      goes back to the file once it has been quiet for a second. One that came from outside is written to the storage then.
//

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "atom_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define SECTORS         (10)
#define USUAL_SIZE      (40 * SECTORS * FDC_SECTOR)
#define MOST_SIZE       (80 * SECTORS * FDC_SECTOR)
#define SAVE_AFTER      (ATM_CLOCK)
#define FILES           (31)                                                        // The most a disk has

static struct {
    uint8_t *data;
    int size;
    char where[FS_MAXFILENAMESIZE+1];
    bool isChanged,isProtected;
    int64_t changedAt;
} drives[ATM_DRIVES];

static void *_Allocate(int bytes) {
    #ifdef RUNTIME
    return calloc(1,bytes);
    #else
    return heap_caps_calloc(1,bytes,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static bool _IsReady(int d) { return drives[d].data != NULL; }
static bool _IsProtected(int d) { return drives[d].isProtected; }

static uint8_t *_Sector(int d,int track,int sector) {
    const int at = (track * SECTORS + sector) * FDC_SECTOR;
    return (drives[d].data != NULL && sector < SECTORS && at + FDC_SECTOR <= drives[d].size) ? drives[d].data + at : NULL;
}

static bool _Read(int d,int track,int sector,uint8_t *data) {
    const uint8_t *p = _Sector(d,track,sector);
    if (p != NULL) memcpy(data,p,FDC_SECTOR);
    return p != NULL;
}

static bool _Write(int d,int track,int sector,const uint8_t *data) {
    uint8_t *p = _Sector(d,track,sector);
    if (p == NULL) return false;
    memcpy(p,data,FDC_SECTOR);
    drives[d].isChanged = true;drives[d].changedAt = ATMClock();
    return true;
}

const FDCDISKS dskDisks = { _IsReady,_IsProtected,_Read,_Write,SECTORS };

static bool _WriteFile(const char *name,const uint8_t *data,int size) {
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    if (h < 0) return false;
    const bool ok = FSWrite(h,(uint8_t *)data,size) == size;
    return FSClose(h) >= 0 && ok;
}

static void _Save(int d) {
    if (!drives[d].isChanged) return;
    drives[d].isChanged = false;
    if (!_WriteFile(drives[d].where,drives[d].data,drives[d].size)) { LOG("Can't write to %s",drives[d].where);drives[d].isProtected = true; }
}

void DSKUpdate(void) { for (int d = 0;d < ATM_DRIVES;d++) if (drives[d].isChanged && ATMClock() - drives[d].changedAt > SAVE_AFTER) _Save(d); }
void DSKFlush(void) { for (int d = 0;d < ATM_DRIVES;d++) _Save(d); }
const char *DSKWhere(int d) { return drives[d].where; }

bool DSKInsertData(int d,const char *name,const uint8_t *data,int size) {
    uint8_t *new = NULL;
    if (name[0] != '\0') {
        if (size < SECTORS * FDC_SECTOR || size > MOST_SIZE || (new = _Allocate((size > USUAL_SIZE) ? MOST_SIZE : USUAL_SIZE)) == NULL) return false;
        memcpy(new,data,size);
    }
    _Save(d);
    free(drives[d].data);
    drives[d].data = new;drives[d].size = (size > USUAL_SIZE) ? MOST_SIZE : USUAL_SIZE;
    drives[d].isProtected = false;
    snprintf(drives[d].where,sizeof(drives[d].where),"%s",name);
    return true;
}

bool DSKInsert(int d,const char *name) {
    if (name[0] == '\0') return DSKInsertData(d,"",NULL,0);
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_SIZE) ? _Allocate(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    const bool isIn = ok && DSKInsertData(d,name,data,size);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) drives[d].isProtected = true;
    return isIn;
}

/**
 * @brief      An empty one : a catalogue with nothing in it. Sector 1 has the size, in sectors, at 6 and 7.
 */
bool DSKCreate(const char *name) {
    uint8_t *data = _Allocate(USUAL_SIZE);
    if (data == NULL) return false;
    memset(data,' ',8);memset(data + FDC_SECTOR,' ',4);
    data[FDC_SECTOR + 6] = (USUAL_SIZE / FDC_SECTOR) >> 8;data[FDC_SECTOR + 7] = (USUAL_SIZE / FDC_SECTOR) & 0xFF;
    const bool ok = _WriteFile(name,data,USUAL_SIZE);
    free(data);
    return ok;
}

/**
 * @brief      What to type to start the disk in drive 0. Nothing on a disk says which file it is, so it is the one that is most like
 *             it : BASIC (it runs from the ROM's address), and with a likely name. If two are as good, it is the one saved first.
 */
const char *DSKCommand(void) {
    static char text[48];
    const uint8_t *names = _Sector(0,0,0),*facts = _Sector(0,0,1);
    snprintf(text,sizeof(text),"*DOS\n*CAT\n");
    if (names == NULL || facts == NULL) return text;
    const int count = (facts[5] >> 3 < FILES) ? facts[5] >> 3 : FILES;
    int best = -1;
    for (int i = 1;i <= count;i++) {
        char name[8];
        int n = 0;
        for (;n < 7 && (names[i * 8 + n] & 0x7F) > ' ';n++) name[n] = names[i * 8 + n] & 0x7F;
        name[n] = '\0';
        const bool isBasic = facts[i * 8 + 3] >= 0xC0;
        int score = isBasic ? 10 : 0;
        if (strcasecmp(name,"runme") == 0) score += 40;
        else if (n > 3 && strcasecmp(name + n - 3,"run") == 0) score += 30;
        else if (strcasecmp(name,"loader") == 0) score += 20;
        if (n == 0 || score < best) continue;
        best = score;
        if (isBasic) snprintf(text,sizeof(text),"*DOS\nLOAD\"%s\"\nRUN\n",name); else snprintf(text,sizeof(text),"*DOS\n*RUN\"%s\"\n",name);
    }
    return text;
}
