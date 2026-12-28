// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_cpu.c
//      Purpose :   The Atom's 6502, on its memory, and fast tapes.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Four places in the system ROM have an opcode that stops a 6502. This looks at where it stopped, does what is wanted,
//      and lets it go on :
//
//          FBEE    A byte is wanted from the tape. If tapes are fast it is given at once, and if not the ROM reads the waves
//          FC7C    One is being saved. It is put on the tape. If they are fast the ROM doesn't make the waves too
//          FC76    PLAY TAPE has been printed. If they are fast, and there is one, no key need be pressed
//          FB95    It counts 4096 half waves of a tone before each block. If they are fast the tape goes straight to the block
//

#include "common_module.h"
#include "atom_machine.h"
#include "cpu6502.h"

static uint32_t sliceDone = 0;
static const uint32_t pc = 0;                                                       // (For vectors. In M6502Execute() there is another.)

#define BUS_READ(a)         ({ const uint32_t _a = (a);const uint8_t *_p = memRead[_a >> 8];uint8_t _v;              \
                               if (__builtin_expect(_p != NULL,1)) _v = _p[_a & 0xFF];                              \
                               else { _v = ATMReadChip(_a,pc);M6502_RELOAD_LINES(); }                               \
                               _v; })
#define BUS_WRITE(a,d)      { const uint32_t _a = (a);uint8_t *_p = memWrite[_a >> 8];                               \
                              if (__builtin_expect(_p != NULL,1)) _p[_a & 0xFF] = (d);                              \
                              else { ATMWriteChip(_a,(d));M6502_RELOAD_LINES(); } }
#define M6502_READ(a)       BUS_READ(a)
#define M6502_WRITE(a,d)    BUS_WRITE(a,d)
#define M6502_FETCH(a)      (memFetch[(a) >> 8][(a) & 0xFF])
#define M6502_READ_ZP(a)    (memRAM[a])
#define M6502_WRITE_ZP(a,d) { memRAM[a] = (d); }
#define M6502_READ_STACK(a) (memRAM[a])
#define M6502_WRITE_STACK(a,d) { memRAM[a] = (d); }
#define M6502_INSTRUCTION_START(done)  { sliceDone = (done); }
#define M6502_LOCAL_LINES
#define M6502_THREADED
#include "m6502_execute.h"

int KEEPINRAM(CPUSliceDone)(void) { return sliceDone; }

#define SAVED_X         (0xEC)                                                      // Where the ROM keeps things
#define SAVED_Y         (0xC3)
#define BYTE            (0xC0)
#define CHECKSUM        (0xDC)
#define GIVE_BYTE       (0xFC23)                                                    // Adds it to the checksum, and returns
#define RETURN          (0xFCBC)
#define READ_KEY        (0xFFE3)
#define HEARD_TONE      (0xFBB4)                                                    // After the tone. V is set, or CTRL was pressed
#define FAST_CYCLES     (60)                                                        // What a byte takes, about

/**
 * @brief      Is it one of those places ? Then do it.
 */
static bool _Trapped(void) {
    const bool isFast = TAPIsFast() && TAPIsIn();
    const int64_t now = ATMClock();
    int cycles = 3;
    switch (m6502.pc) {
        case 0xFBEE + 1: {
            const int d = isFast ? TAPTakeByte(now) : -1;
            memRAM[SAVED_X] = m6502.x;
            if (d < 0) { m6502.pc++;break; }                                        // (That was STX.)
            memRAM[SAVED_Y] = m6502.y;memRAM[BYTE] = m6502.a = d;
            m6502.pc = GIVE_BYTE;cycles = FAST_CYCLES;
            break;
        }
        case 0xFC7C + 1:
            TAPRecord(m6502.a,now);
            memRAM[SAVED_X] = m6502.x;
            if (!isFast) { m6502.pc++;break; }
            memRAM[SAVED_Y] = m6502.y;memRAM[CHECKSUM] += m6502.a;
            m6502.pc = RETURN;cycles = FAST_CYCLES;
            break;
        case 0xFC76 + 1:
            if (isFast) { m6502.pc += 2;break; }
            memRAM[0x100 | m6502.s] = (m6502.pc + 1) >> 8;m6502.s--;                // (And that was JSR.)
            memRAM[0x100 | m6502.s] = m6502.pc + 1;m6502.s--;
            m6502.pc = READ_KEY;cycles = 6;
            break;
        case 0xFB95 + 1:
            if (isFast && TAPToBlock(now)) { m6502.p |= M6502_P_V;m6502.pc = HEARD_TONE;cycles = FAST_CYCLES;break; }
            m6502.y = 0;m6502.p = (m6502.p & ~M6502_P_N) | M6502_P_Z;                // (And that was LDY #0.)
            m6502.pc++;cycles = 2;
            break;
        default: return false;
    }
    m6502.totalCycles += cycles;
    return true;
}

void KEEPINRAM(CPURun)(int cycles) {
    const uint64_t end = m6502.totalCycles + cycles;
    bool isAgain = true;
    while (isAgain && m6502.totalCycles < end) {
        const uint64_t start = m6502.totalCycles;
        const bool wasJammed = m6502.jammed;
        M6502Execute((int)(end - start));
        isAgain = false;
        if (m6502.jammed && !wasJammed) {                                           // It says that the time is used up : put it back.
            const uint64_t all = m6502.totalCycles;
            m6502.totalCycles = start + sliceDone;sliceDone = 0;
            isAgain = _Trapped();
            if (isAgain) m6502.jammed = false; else m6502.totalCycles = all;
        }
    }
    sliceDone = 0;
}
