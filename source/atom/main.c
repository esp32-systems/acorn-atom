// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Acorn Atom emulator, on the board and on the PC.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In the runtime, these options can be given (help.txt has them too) :
//
//          -load <file>        A tape (.uef, .csw, .tap) or disk (.dsk) from the PC, and start it
//          -a -b <path>        A disk on the storage, in drive 0 or 1
//          -tape <path>        A tape on the storage
//          -rom <path>         A ROM on the storage for the socket at $A000
//          -ram <n>            2, 12 or 40 : K of RAM
//          -mono               Without the colour board
//          -realtape           Tapes and disks at their real speed
//          -turbo              The CPU as fast as it will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the 64K that the CPU sees when it closes
//          -samples <file>     Save the sound : 16 bit samples, one channel
//          -type <text>        Type this once it is ready. \n is RETURN
//

#include "atom.h"
#include "atom_machine.h"
#include "control_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define MOST_LOADED     (4 * 1024 * 1024)

static ROMFILE roms[ATM_ROMS + 1] = {                                               // In ATMROM's order. (The last socket's is chosen in the menu.)
    { "abasic.ic20",0x2000 },{ "afloat.ic21",0x1000,true },{ "dosrom.ic15",0x1000,true },{ NULL }
};

static bool _SavePicture(const char *name) {
    FILE *f = fopen(name,"wb");
    if (f == NULL) { LOG("Can't write %s",name);return false; }
    VIDRedraw();ATMRunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static FILE *samples = NULL;
static void _SaveSample(int16_t s) { if (samples != NULL) fwrite(&s,sizeof(s),1,samples); }

#define LATE_MS         (20000)
#define LOOK_MS         (1000)

/**
 * @brief      If it had to wait for its ROMs they are being copied now, and the first is enough to start with. So for a while look for
 *             the others, and restart when one comes.
 */
static void _LateROMs(uint32_t since) {
    static uint32_t last = 0;
    if (COMClock() - since > LATE_MS || COMClock() - last < LOOK_MS) return;
    last = COMClock();
    bool found = false;
    for (int i = 0;roms[i].name != NULL;i++) if (roms[i].data == NULL && ROMTryAgain(ATM_NAME,&roms[i])) found = true;
    if (found) { ATMSetROMs(roms);INPRestart(); }
}

static void _Restart(int how) { if (how == 2) INPStartTape(); else if (how == 1) INPStartDisk(); else INPRestart(); }

static bool _Load(const char *file,bool *isTape) {
    FILE *f = fopen(file,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    const char *name = strrchr(file,'/');
    char where[FS_MAXFILENAMESIZE+1];
    snprintf(where,sizeof(where),"/%s",(name == NULL) ? file : name + 1);
    *isTape = TAPIsTape(where);
    const bool ok = size > 0 && (*isTape ? TAPInsertData(where,data,size) : DSKInsertData(0,where,data,size));
    free(data);
    return ok;
}

static void _SetRAM(const char *size) {
    static const char *names[ATM_RAMS] = { "2","12","40" };
    for (int i = 0;i < ATM_RAMS;i++) if (strcmp(size,names[i]) == 0) { MEMSetSize(i);return; }
    LOG("It can have 2, 12 or 40K of RAM");
}

static void _Dump(const char *name) {
    FILE *f = fopen(name,"wb");
    for (int a = 0;f != NULL && a < 0x10000;a++) fputc(MEMPeek(a),f);
    if (f != NULL) fclose(f);
}

int MAINPROGRAM(void) {
    uint32_t wanted = 0;
    const char *picture = NULL,*dump = NULL,*text = NULL;
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!ATMInitialise()) { LOG("Not enough memory");return 1; }
    const uint32_t asked = COMClock();
    if (!ROMLoad(ATM_NAME,roms,CTLUpdate)) return 1;
    const uint32_t loaded = COMClock();
    const bool hadToWait = loaded - asked > LOOK_MS;
    ATMSetROMs(roms);
    if (AUDInitialise(SNDGetSampleFrequency())) SNDSetSource(AUDFill);
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);
    #endif
    SETSetVolume(SETGetVolume());CTLSetRestart(_Restart);
    SETLoad();
    bool startsDisk = false,startsTape = false;
    for (int i = 0;i < COMArgumentCount();i++) {
        if (strcmp(COMArgument(i),"-turbo") == 0) ATMSetTurbo(true);
        if (strcmp(COMArgument(i),"-mono") == 0) ATMSetColour(false);
        if (strcmp(COMArgument(i),"-realtape") == 0) TAPSetFast(false);
    }
    for (int i = 0;i + 1 < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-ram") == 0) _SetRAM(value);
        if (strcmp(option,"-rom") == 0 && !MEMSetUtility(value)) LOG("%s can't be used as a ROM",value);
        if (strcmp(option,"-speed") == 0) ATMSetSpeed(atoi(value));
        if (strcmp(option,"-frames") == 0) wanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) picture = value;
        if (strcmp(option,"-dump") == 0) dump = value;
        if (strcmp(option,"-type") == 0) text = value;
        if ((strcmp(option,"-a") == 0 || strcmp(option,"-b") == 0) && !DSKInsert(option[1] - 'a',value)) LOG("%s can't be used as a disk",value);
        if (strcmp(option,"-load") == 0) { if (!_Load(value,&startsTape)) { LOG("%s can't be loaded",value);return 1; }startsDisk = !startsTape; }
        if (strcmp(option,"-tape") == 0 && !TAPInsert(value)) LOG("%s can't be used as a tape",value);
        if (strcmp(option,"-samples") == 0) { samples = fopen(value,"wb");AUDSetTap(_SaveSample); }
    }
    if (startsDisk) INPStartDisk(); else if (startsTape) INPStartTape(); else INPRestart();
    if (text != NULL) INPTypeWhenReady(text);
    const ATMSTATISTICS *s = ATMGetStatistics();
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        CTLUpdate();
        if (hadToWait) _LateROMs(loaded);
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (ATMUpdate()) {
            INPFrame();
            if (wanted != 0 && s->frames >= wanted) goto done;
            if (ATMGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        COMUpdate();
    }
done:
    TAPFlush();
    DSKFlush();PRNFlush();
    if (samples != NULL) fclose(samples);
    if (dump != NULL) _Dump(dump);
    return (picture == NULL || _SavePicture(picture)) ? 0 : 1;
}
