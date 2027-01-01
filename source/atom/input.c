// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   The keys that are the emulator's, and typing.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Print Screen    The menu
//      Ctrl-Escape     Restart
//      Ctrl-F12        Turbo, on or off
//

#include <stdlib.h>
#include <string.h>
#include "atom.h"
#include "atom_machine.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define READY_FRAMES    (150)                                                       // It is at the prompt by now.

static volatile bool turboWanted = false,resetWanted = false;
static char *toType = NULL;
static int waitFrames = 0;

/**
 * @brief      A key has gone down or up. (This is in the keyboard's task.)
 */
static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    #endif
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    waitFrames = 0;
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

static void _Restart(bool hasDisks) { free(toType);toType = NULL;KEYType("");MEMLeaveOutDisks(!hasDisks);ATMReset(); }
void INPRestart(void) { _Restart(true); }
void INPStartDisk(void) { INPRestart();KEYTypeWhenAsked(DSKCommand()); }

//
//      It is started without the disk pack, whose memory some programs on tape use.
//
void INPStartTape(void) {
    _Restart(false);TAPRewind();
    KEYTypeWhenAsked(TAPCommand());
}

void INPFrame(void) {
    if (toType == NULL || KEYIsStarting() || ++waitFrames < READY_FRAMES) return;
    KEYType(toType);
    free(toType);toType = NULL;
}

void INPUpdate(void) {
    for (int i = 0;i < 2;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        const bool isIn = p != NULL && p->connected;
        KEYSetStick(i,!isIn ? 0 : (p->dy < 0) | (p->dy > 0) << 1 | (p->dx < 0) << 2 | (p->dx > 0) << 3 | (p->a || p->b || p->x || p->y) << 4);
    }
    if (turboWanted) { turboWanted = false;ATMSetTurbo(!ATMGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
