// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      i8255test.c
//      Purpose :   Tests the 8255.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <stdbool.h>
#include "i8255_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

static uint8_t outside[3];
static uint8_t _Input(int port) { return outside[port]; }

int main(void) {
    PPI p = { .input = _Input };
    PPIReset(&p);
    PPIWrite(&p,PPI_A,0x55);outside[0] = 0x3C;
    _Check("After a reset port A is an input",PPIRead(&p,PPI_A) == 0x3C && PPIPins(&p,PPI_A) == 0xFF);
    PPIWrite(&p,PPI_CONTROL,0x8A);
    _Check("Setting the mode clears the outputs",PPIPins(&p,PPI_A) == 0);
    PPIWrite(&p,PPI_A,0x55);PPIWrite(&p,PPI_B,0x55);PPIWrite(&p,PPI_C,0x55);
    outside[1] = 0xC3;outside[2] = 0xA0;
    _Check("$8A : A is an output, and reads what was written",PPIRead(&p,PPI_A) == 0x55 && PPIPins(&p,PPI_A) == 0x55);
    _Check("B is an input",PPIRead(&p,PPI_B) == 0xC3);
    _Check("C is half and half",PPIRead(&p,PPI_C) == 0xA5 && (PPIPins(&p,PPI_C) & 0x0F) == 0x05);
    PPIWrite(&p,PPI_CONTROL,0x07);
    _Check("Bit 3 of C can be set",PPIRead(&p,PPI_C) == 0xAD);
    PPIWrite(&p,PPI_CONTROL,0x04);
    _Check("and bit 2 cleared, with nothing else changed",PPIRead(&p,PPI_C) == 0xA9 && PPIPins(&p,PPI_A) == 0x55);
    PPIWrite(&p,PPI_CONTROL,0x80);PPIWrite(&p,PPI_B,0x12);
    _Check("$80 : they are all outputs",PPIPins(&p,PPI_B) == 0x12 && PPIRead(&p,PPI_B) == 0x12 && PPIPins(&p,PPI_C) == 0);
    printf("%d wrong\n",failed);
    return failed != 0;
}
