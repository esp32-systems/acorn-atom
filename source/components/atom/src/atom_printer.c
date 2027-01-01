// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_printer.c
//      Purpose :   The Atom's printer, to a file.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is on the 6522 : seven bits on port A, a strobe on CA2, and busy on bit 7, which it never is. What is printed (CTRL-B starts
//      it, and CTRL-C stops it) goes on the end of /software/acorn-atom/printer.txt when it has been quiet for a second.
//

#include "common_module.h"
#include "storage_module.h"
#include "atom_machine.h"

#define FILE_NAME       "/software/" ATM_NAME "/printer.txt"
#define SAVE_AFTER      (ATM_CLOCK)

static uint8_t text[1024];
static int count = 0;
static int64_t last = 0;

void PRNFlush(void) {
    if (count == 0) return;
    FSOBJECTINFO info;
    if (STGIsAvailable()) {
        FSCreateDirectory("/software");FSCreateDirectory("/software/" ATM_NAME);
        const bool isThere = FSStatus(FILE_NAME,&info) == 0;
        const int32_t h = FSOpenMode(FILE_NAME,isThere ? FSMODE_READ | FSMODE_WRITE : FSMODE_CREATE | FSMODE_WRITE);
        if (h >= 0) { if (isThere) FSSeek(h,FSSize(h));FSWrite(h,text,count);FSClose(h); } else LOG("Can't write to " FILE_NAME);
    }
    count = 0;
}

void PRNStrobe(uint8_t d) {
    last = ATMClock();
    if (d == '\n') return;                                                          // A new line is only CR : the ROM leaves out what is in $FE.
    if (count < (int)sizeof(text)) text[count++] = (d == '\r') ? '\n' : d;
}

void PRNUpdate(void) { if (count > (int)sizeof(text) / 2 || (count != 0 && ATMClock() - last > SAVE_AFTER)) PRNFlush(); }
