// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      i8255.c
//      Purpose :   The 8255 : three ports of eight pins.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Mode 0 only, where each port, and each half of port C, is an input or an output. The others have a handshake, on some
//      of port C, and nothing is known to use them on an Atom.
//

#include "i8255_module.h"
#include "common_module.h"

#define SET_MODE        (0x80)                                                      // Of the control register. If not, it changes a bit of port C
#define A_IN            (0x10)
#define B_IN            (0x02)
#define C_HIGH_IN       (0x08)
#define C_LOW_IN        (0x01)

/**
 * @return     Which of a port's pins are inputs.
 */
static inline uint8_t _Inputs(const PPI *p,int port) {
    if (port == PPI_A) return (p->control & A_IN) ? 0xFF : 0;
    if (port == PPI_B) return (p->control & B_IN) ? 0xFF : 0;
    return ((p->control & C_HIGH_IN) ? 0xF0 : 0) | ((p->control & C_LOW_IN) ? 0x0F : 0);
}

void PPIReset(PPI *p) {
    p->control = SET_MODE | A_IN | B_IN | C_HIGH_IN | C_LOW_IN;
    p->out[0] = p->out[1] = p->out[2] = 0;
}

uint8_t KEEPINRAM(PPIPins)(const PPI *p,int port) { return p->out[port] | _Inputs(p,port); }

uint8_t KEEPINRAM(PPIRead)(const PPI *p,int reg) {
    if (reg == PPI_CONTROL) return 0xFF;
    const uint8_t in = _Inputs(p,reg);
    return (in == 0) ? p->out[reg] : (p->out[reg] & ~in) | (p->input(reg) & in);
}

void KEEPINRAM(PPIWrite)(PPI *p,int reg,uint8_t d) {
    if (reg != PPI_CONTROL) { p->out[reg] = d;return; }
    if (d & SET_MODE) { p->control = d;p->out[0] = p->out[1] = p->out[2] = 0;return; }  // (This clears them.)
    const uint8_t bit = 1 << ((d >> 1) & 7);
    p->out[PPI_C] = (d & 1) ? p->out[PPI_C] | bit : p->out[PPI_C] & ~bit;
}
