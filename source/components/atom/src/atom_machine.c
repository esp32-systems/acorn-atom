// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_machine.c
//      Purpose :   The Atom : its chips' addresses, interrupts, reset, and a frame.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Time is in cycles of 1MHz, so in microseconds. The 6847 has a crystal of its own : a line is 63 5/9 cycles, and there are 262.
//      In a line the CPU is run up to the next time that the 6522 or 8271 could interrupt.
//
//      The 6847's lines are 0 to 191 the picture, then the border, then 192 to 223 field sync, which is on bit 7 of the 8255's port C.
//      What a line shows is read at its start, not as it is drawn.
//

#include <string.h>
#include <stdio.h>
#include "common_module.h"
#include "atom_machine.h"
#include "cpu6502.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define BORDER          (24)                                                        // Lines, shown above and below
#define SYNC_LINES      (32)
#define TURBO_MOST      (32)
#define ACCESS          (3)                                                         // Cycles from the start of an instruction to when it uses a chip, usually
#define TONE_HALF       (208)                                                       // Of the 2404Hz that the ROM makes tapes with

#define SPEAKER         (0x04)                                                      // The 8255's port C, out
#define OTHER_COLOURS   (0x08)
#define TONE            (0x10)                                                      // and in
#define TAPE            (0x20)
#define REPEAT          (0x40)
#define NOT_SYNC        (0x80)
#define CONTROL         (0x40)                                                      // Port B
#define SHIFT           (0x80)

#define SCAN_PC         (0xFE7B)                                                    // After the ROM looks at the keyboard
#define PRINTER_BUSY    (0x80)                                                      // The 6522's port A

ATM atm;
static int64_t now = 0;                                                             // When this slice began,
static uint64_t sliceStart = 0;                                                     // and what the 6502 had done by then
static bool running = false;
static int64_t lines = 0;                                                           // Ever
static int64_t frameStart = 0;
static bool isColour = true;
static bool isTurbo = false;
static int turboRate = 1,rate = 1;                                                  // The CPU's cycles in each of the machine's

static inline int64_t _LineStart(int64_t n) { return n * 572 / 9; }

/**
 * @return     The time, to the cycle, even while the CPU is running.
 */
int64_t KEEPINRAM(ATMClock)(void) {
    return running ? now + (int64_t)(m6502.totalCycles - sliceStart + CPUSliceDone() + ACCESS) / rate : now;
}

// *******************************************************************************************
//
//                                          The chips
//
// *******************************************************************************************

/**
 * @return     The 8255's pins.
 */
static uint8_t KEEPINRAM(_Input)(int port) {
    if (port == PPI_B) return KEYRow(PPIPins(&atm.ppi,PPI_A) & 15) | (KEYIsControl() ? 0 : CONTROL) | (KEYIsShift() ? 0 : SHIFT);
    if (port != PPI_C) return 0xFF;
    const int64_t t = ATMClock();
    const int64_t line = (t - frameStart) * 9 / 572;
    return 0x0F | (((t / TONE_HALF) & 1) ? TONE : 0) | (KEYIsRepeat() ? 0 : REPEAT) | ((line >= VDG_LINES && line < VDG_LINES + SYNC_LINES) ? 0 : NOT_SYNC);
}

static bool isAsserted = false;

/**
 * @brief      While an interrupt is on, the CPU is run without looking for the next. So when it goes off, look again.
 */
static void KEEPINRAM(_CheckInterrupt)(int64_t t) {
    const bool is = VIAInterrupt(&atm.via,t);
    if (isAsserted && !is) M6502StopExecution();
    isAsserted = is;
    M6502SetIRQ(is);
}

static void KEEPINRAM(_CheckNMI)(void) {
    static bool was = false;
    const bool is = FDCInterrupt(&atm.fdc);
    if (is && !was) M6502NMI();
    was = is;
}

//
//      The 8271 : its registers are at 0-2, and 4 is the data.
//
#define IS_DISK(a)      ((a) < 0x0A80)
static inline FDCREGISTER _DiskRegister(uint16_t a) { return (a & 4) ? FDC_DATA : (a & 3) == 3 ? FDC_RESET : (FDCREGISTER)(a & 3); }

uint8_t KEEPINRAM(ATMReadChip)(uint16_t a,uint16_t pc) {
    const int64_t t = ATMClock();
    if (a < 0x0B00) {
        if (!IS_DISK(a)) return memRAM[a];
        const uint8_t d = FDCRead(&atm.fdc,_DiskRegister(a),t);
        _CheckNMI();
        return d;
    }
    if (a < 0xB400) {
        const int reg = a & 3;
        if (reg == PPI_B && pc == SCAN_PC) KEYScanned();
        uint8_t d = PPIRead(&atm.ppi,reg);
        //
        //      The tape goes only while the ROM's tape routines are looking at it.
        //
        if (reg == PPI_C) d = (d & ~TAPE) | ((pc > 0xFBEE && pc < 0xFCD8 && TAPLevel(t)) ? TAPE : 0);
        return d;
    }
    const uint8_t d = VIARead(&atm.via,a & 15,t);
    _CheckInterrupt(t);
    return d;
}

#define WHEN_CHANGES    (0x6FF0)                                                    // The 6522's registers that do : timers, shifter, ACR, IFR, IER

void KEEPINRAM(ATMWriteChip)(uint16_t a,uint8_t d) {
    const int64_t t = ATMClock();
    if (a < 0x0B00) {
        if (!IS_DISK(a)) { memRAM[a] = d;return; }
        FDCWrite(&atm.fdc,_DiskRegister(a),d,t);
        _CheckNMI();M6502StopExecution();
    } else if (a < 0xB400) {
        PPIWrite(&atm.ppi,a & 3,d);
        if ((a & 3) >= PPI_C) AUDSpeaker((PPIPins(&atm.ppi,PPI_C) & SPEAKER) != 0,t);
    } else {
        const bool was = VIAGetControlLine(&atm.via,VIA_CA2,t);
        VIAWrite(&atm.via,a & 15,d,t);
        if (was && !VIAGetControlLine(&atm.via,VIA_CA2,t)) PRNStrobe(VIAGetPortOutputs(&atm.via,VIA_PORT_A,t) & ~PRINTER_BUSY);
        _CheckInterrupt(t);
        if ((WHEN_CHANGES >> (a & 15)) & 1) M6502StopExecution();                   // When it next interrupts may have changed.
    }
}

// *******************************************************************************************
//
//                                          Running
//
// *******************************************************************************************

/**
 * @brief      Run the CPU until a time, by the 6502's own count, for the debugger.
 */
static void KEEPINRAM(_RunCPU)(uint64_t until) { if (m6502.totalCycles < until) CPURun((int)(until - m6502.totalCycles)); }

static void KEEPINRAM(_RunTo)(int64_t end) {
    while (now < end && COMAppRunning()) {
        FDCRun(&atm.fdc,now);_CheckNMI();
        _CheckInterrupt(now);
        int64_t next = end;
        if (FDCNext(&atm.fdc) < next) next = FDCNext(&atm.fdc);
        if (!isAsserted) {
            const int64_t first = now + VIACyclesToInterrupt(&atm.via,now);
            if (first < next) next = first;
        }
        if (next <= now) next = now + 1;
        sliceStart = m6502.totalCycles;running = true;
        #ifdef CPU_DEBUGGER
        DBGExecute(sliceStart + (next - now) * rate);
        #else
        _RunCPU(sliceStart + (next - now) * rate);
        #endif
        running = false;
        const int done = (m6502.totalCycles > sliceStart) ? (int)(m6502.totalCycles - sliceStart) : 1; // (The debugger may have reset it.)
        static int over = 0;                                                        // Less than a cycle of the machine's, with turbo
        over += done;
        now += over / rate;over %= rate;
        ATMGetStatistics()->cycles += done;
    }
}

/**
 * @brief      What the 6847 shows for a line, or its border.
 */
static void KEEPINRAM(_Line)(int line,bool draw) {
    const uint8_t pins = (PPIPins(&atm.ppi,PPI_A) >> 4) | ((PPIPins(&atm.ppi,PPI_C) & OTHER_COLOURS) ? VDG_CSS : 0);
    if (line == 0) VDGStart(&atm.vdg);
    ATMLINE l;
    memset(&l,0,sizeof(l));
    l.pins = pins;l.isColour = isColour;
    if (line < VDG_LINES) {
        l.line = line + BORDER;l.row = atm.vdg.row;
        if (draw) {
            const int bytes = VDGBytes(pins);
            for (int i = 0;i < bytes;i++) l.data[i] = memRAM[ATM_SCREEN + ((atm.vdg.address + i) & 0x1FFF)];
        }
        VDGNextLine(&atm.vdg,pins);
    } else if (line < VDG_LINES + BORDER) l.line = line + BORDER;
    else if (line >= ATM_LINES - BORDER) l.line = line - (ATM_LINES - BORDER);
    else return;
    if (draw) VIDLine(&l);
}

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(ATMRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    KEYUpdate();DSKUpdate();TAPUpdate();PRNUpdate();
    rate = isTurbo ? turboRate : 1;
    atm.fdc.isFast = TAPIsFast();
    frameStart = _LineStart(lines);
    for (atm.line = 0;atm.line < ATM_LINES;atm.line++) {
        #ifdef CPU_DEBUGGER
        if (DBGIsShowing()) draw = false;
        #endif
        _Line(atm.line,draw);
        _RunTo(_LineStart(++lines));
    }
    AUDAdvance(now);VIDFrame();
}

void ATMPressBreak(void) {
    PPIReset(&atm.ppi);atm.ppi.input = _Input;
    VIAReset(&atm.via,now);
    VIASetPortInputs(&atm.via,VIA_PORT_A,(uint8_t)~PRINTER_BUSY,now);
    FDCReset(&atm.fdc);
    isAsserted = false;
    M6502Reset();
}

void ATMReset(void) {
    DSKFlush();
    MEMReset();
    atm.fdc.disks = &dskDisks;
    ATMPressBreak();
    VIDRedraw();
}

void ATMSetROMs(const ROMFILE *roms) {
    for (int i = 0;i < ATM_ROMS;i++) if (roms[i].name != NULL && roms[i].data != NULL) MEMSetROM(i,roms[i].data,roms[i].size);
}

void ATMSetColour(bool on) { isColour = on;VIDRedraw(); }
bool ATMGetColour(void) { return isColour; }

void ATMSetTurbo(bool on) { isTurbo = on;turboRate = 1; }
bool ATMGetTurbo(void) { return isTurbo; }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  What it took, in microseconds
 * @param[in]  most   What it should
 */
void ATMAdjustTurbo(int taken,int most) {
    if (!isTurbo || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < 1) ? 1 : (better > TURBO_MOST) ? TURBO_MOST : better;
}

#ifdef CPU_DEBUGGER
static void _Step(void) { CPURun(1); }

static void _DebugInfo(int item,const char **name,char *value) {
    static const char *names[6] = { "LIN","PPI","IFR","IER","FDC","VDG" };
    *name = names[item];
    switch (item) {
        case 0: sprintf(value,"%d",atm.line);break;
        case 1: sprintf(value,"%02X %02X",PPIPins(&atm.ppi,PPI_A),PPIPins(&atm.ppi,PPI_C));break;
        case 2: sprintf(value,"%02X",atm.via.ifr);break;
        case 3: sprintf(value,"%02X",atm.via.ier);break;
        case 4: sprintf(value,"%02X %02X",atm.fdc.command,atm.fdc.status);break;
        case 5: sprintf(value,"%04X",ATM_SCREEN + atm.vdg.address);break;
    }
}
#endif

bool ATMInitialise(void) {
    #ifdef CPU_DEBUGGER
    static const DBGMACHINE machine = { MEMPeek,_RunCPU,_Step,ATMPressBreak,_DebugInfo };
    DBGSetMachine(&machine);
    #endif
    return MEMInitialise() && VIDInitialise();
}
