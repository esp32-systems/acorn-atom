// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_keyboard.c
//      Purpose :   The Atom's keyboard, from a USB one, joysticks, and typing by itself.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The keys are ten rows of six. SHIFT, CTRL and REPT are on their own. A USB key gives what is on the PC's key. And :
//
//          Caps Lock  LOCK         End   COPY         Backspace, Delete  DELETE
//          Right Ctrl REPT         F12   BREAK        Up and left arrow, which are one key each with the others, and SHIFT
//
//      The Atom has no joystick port. Games are played with keys, so a joystick is a set of those, of the user's choice.
//

#include <string.h>
#include "common_module.h"
#include "atom_machine.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define ROWS            (10)
#define AT(row,bit)     ((row) << 3 | (bit))
#define SHIFTED         (0x80)                                                      // Of a code : with SHIFT
#define NONE            (0xFF)

#define ONLY_SHIFT      (AT(15,0) | SHIFTED)                                        // (There is no row 15.)
#define CODE_UP         AT(2,0)
#define CODE_RIGHT      AT(3,0)
#define CODE_LOCK       AT(4,0)
#define CODE_DELETE     AT(4,1)
#define CODE_COPY       AT(5,1)
#define CODE_RETURN     AT(6,1)
#define CODE_ESCAPE     AT(0,5)

static const struct { uint8_t key,code,shifted; } keyMap[] = {                      // shifted NONE : the same key, with SHIFT
    { KEY_A,AT(6,3),NONE },{ KEY_B,AT(5,3),NONE },{ KEY_C,AT(4,3),NONE },{ KEY_D,AT(3,3),NONE },{ KEY_E,AT(2,3),NONE },{ KEY_F,AT(1,3),NONE },
    { KEY_G,AT(0,3),NONE },{ KEY_H,AT(9,4),NONE },{ KEY_I,AT(8,4),NONE },{ KEY_J,AT(7,4),NONE },{ KEY_K,AT(6,4),NONE },{ KEY_L,AT(5,4),NONE },
    { KEY_M,AT(4,4),NONE },{ KEY_N,AT(3,4),NONE },{ KEY_O,AT(2,4),NONE },{ KEY_P,AT(1,4),NONE },{ KEY_Q,AT(0,4),NONE },{ KEY_R,AT(9,5),NONE },
    { KEY_S,AT(8,5),NONE },{ KEY_T,AT(7,5),NONE },{ KEY_U,AT(6,5),NONE },{ KEY_V,AT(5,5),NONE },{ KEY_W,AT(4,5),NONE },{ KEY_X,AT(3,5),NONE },
    { KEY_Y,AT(2,5),NONE },{ KEY_Z,AT(1,5),NONE },
    { KEY_0,AT(3,1),AT(4,2) | SHIFTED },{ KEY_1,AT(2,1),NONE },{ KEY_2,AT(1,1),NONE },{ KEY_3,AT(0,1),NONE },{ KEY_4,AT(9,2),NONE },
    { KEY_5,AT(8,2),NONE },{ KEY_6,AT(7,2),AT(5,0) },{ KEY_7,AT(6,2),AT(7,2) | SHIFTED },{ KEY_8,AT(5,2),AT(3,2) | SHIFTED },{ KEY_9,AT(4,2),AT(5,2) | SHIFTED },
    { KEY_MINUS,AT(0,2),AT(0,2) },{ KEY_EQUAL,AT(0,2) | SHIFTED,AT(2,2) | SHIFTED },{ KEY_LEFTBRACE,AT(8,0),NONE },{ KEY_RIGHTBRACE,AT(6,0),NONE },
    { KEY_SEMICOLON,AT(2,2),AT(3,2) },{ KEY_APOSTROPHE,AT(6,2) | SHIFTED,AT(7,3) },{ KEY_BACKSLASH,AT(7,0),NONE },{ KEY_HASHTILDE,AT(0,1) | SHIFTED,NONE },
    { KEY_COMMA,AT(1,2),NONE },{ KEY_DOT,AT(9,3),NONE },{ KEY_SLASH,AT(8,3),NONE },{ KEY_SPACE,AT(9,0),NONE },{ KEY_ENTER,CODE_RETURN,NONE },
    { KEY_KPENTER,CODE_RETURN,NONE },{ KEY_ESC,CODE_ESCAPE,NONE },{ KEY_BACKSPACE,CODE_DELETE,NONE },{ KEY_DELETE,CODE_DELETE,NONE },
    { KEY_CAPSLOCK,CODE_LOCK,NONE },{ KEY_END,CODE_COPY,NONE },{ KEY_UP,CODE_UP,NONE },{ KEY_DOWN,CODE_UP | SHIFTED,CODE_UP | SHIFTED },
    { KEY_RIGHT,CODE_RIGHT,NONE },{ KEY_LEFT,CODE_RIGHT | SHIFTED,CODE_RIGHT | SHIFTED }
};
#define KEYS            ((int)(sizeof(keyMap) / sizeof(keyMap[0])))

static uint8_t rows[16];                                                            // A bit for each key that is down
static bool isShift = false,isControl = false,isRepeat = false;

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

//
//      What each key gives, and with SHIFT, by row and bit. A space is one that has nothing (or is the space bar).
//
static const char typed[ROWS][7] = { " 3-GQ\x1B"," 2,FPZ"," 1;EOY"," 0:DNX","  9CMW","^ 8BLV","]\n7AKU","\\ 6@JT","[ 5/IS","  4.HR" };
static const char shiftTyped[ROWS][7] = { " #=gq "," \"<fpz"," !+eoy","  *dnx","  )cmw","  (blv","  'aku","  & jt","  %?is","  $>hr" };

static int _CodeOf(char c) {
    if (c == ' ') return AT(9,0);
    for (int r = 0;r < ROWS;r++) for (int b = 0;b < 6;b++) {
        if (typed[r][b] == c) return AT(r,b);
        if (shiftTyped[r][b] == c) return AT(r,b) | SHIFTED;
    }
    return -1;
}

#define DOWN_FRAMES     (3)                                                         // The ROM wants a key up for six before the next
#define KEY_FRAMES      (12)
#define LINE_FRAMES     (20)
#define HOLD_FRAMES     (8)                                                         // A key stays down this long, waiting for it to look again.
#define OWN_FRAMES      (25)                                                        // If the ROM hasn't looked for this long, the program does it itself.

static char typing[512];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing
static bool isIgnored = false;                                                      // The keys themselves, while it starts a program. (The menu's RETURN may be down.)
static bool isAsked = false;                                                        // Only when the ROM looks at the keyboard
static bool wasScanned = false;
static int unasked = 0;                                                             // Frames since it last did

void KEYScanned(void) { wasScanned = true; }

static void _Type(const char *text,bool whenAsked) {
    strncpy(typing,text,sizeof(typing) - 1);
    typeAt = typeFrame = 0;isAsked = whenAsked;wasScanned = false;
}
void KEYType(const char *text) { _Type(text,false); }
void KEYTypeWhenAsked(const char *text) { _Type(text,true);isIgnored = true; }
bool KEYIsTyping(void) { return typeAt >= 0; }
bool KEYIsStarting(void) { return typeAt >= 0 && isAsked; }

/**
 * @return     The code of what is being typed in this frame, or -1.
 */
static int _Typed(void) {
    if (typeAt < 0) return -1;
    const char c = typing[typeAt];
    if (wasScanned) unasked = 0;
    else {
        unasked++;
        const bool isHeld = typeFrame > 0 && typeFrame < DOWN_FRAMES && unasked < HOLD_FRAMES; // (Some programs look only now and then.)
        if (isAsked || TAPIsTurning() || FDCIsBusy(&atm.fdc) || unasked < OWN_FRAMES) return isHeld ? _CodeOf(c) : -1;
    }
    wasScanned = false;
    if (c == '\0') { typeAt = -1;return -1; }
    const int code = (typeFrame < DOWN_FRAMES) ? _CodeOf(c) : -1;
    if (++typeFrame >= ((c == '\n') ? LINE_FRAMES : KEY_FRAMES)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                                         Joysticks
//
// *******************************************************************************************

static const struct { const char *name;uint8_t keys[5]; } layouts[] = {             // Up, down, left, right, fire
    { "Z X ; . RETURN",{ AT(2,2),AT(9,3),AT(1,5),AT(3,5),CODE_RETURN } },
    { "Z X ; . SHIFT",{ AT(2,2),AT(9,3),AT(1,5),AT(3,5),ONLY_SHIFT } },
    { "A Z , . space",{ AT(6,3),AT(1,5),AT(1,2),AT(9,3),AT(9,0) } },
    { "Q A O P space",{ AT(0,4),AT(6,3),AT(2,4),AT(1,4),AT(9,0) } },
    { "Arrows, space",{ CODE_UP,CODE_UP | SHIFTED,CODE_RIGHT | SHIFTED,CODE_RIGHT,AT(9,0) } }
};
#define LAYOUTS         ((int)(sizeof(layouts) / sizeof(layouts[0])))

static int layout = 0;
static uint8_t sticks[2],held[2];

void KEYSetStick(int n,int bits) { sticks[n] = bits; }
void KEYHoldStick(int n,int bits) { held[n] = bits; }
void KEYSetLayout(int l) { if (l >= 0 && l < LAYOUTS) layout = l; }
int KEYGetLayout(void) { return layout; }
int KEYLayouts(void) { return LAYOUTS; }
const char *KEYLayoutName(int l) { return layouts[l].name; }

// *******************************************************************************************
//
//                                      What is down
//
// *******************************************************************************************

uint8_t KEEPINRAM(KEYRow)(int row) { return 0x3F & ~rows[row]; }                    // (There is nothing on rows 10-15.)
bool KEEPINRAM(KEYIsShift)(void) { return isShift; }
bool KEEPINRAM(KEYIsControl)(void) { return isControl; }
bool KEEPINRAM(KEYIsRepeat)(void) { return isRepeat; }

static void _Press(int code) { rows[(code >> 3) & 15] |= 1 << (code & 7);if (code & SHIFTED) isShift = true; }

void KEYUpdate(void) {
    static bool wasBreak = false;
    const bool shift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    isShift = shift;
    memset(rows,0,sizeof(rows));
    bool any = false;
    for (int i = 0;i < KEYS;i++) {
        if (!KBDIsUSBKeyDown(keyMap[i].key)) continue;
        any = true;
        if (isIgnored) continue;
        const bool other = shift && keyMap[i].shifted != NONE;
        const uint8_t code = other ? keyMap[i].shifted : keyMap[i].code;
        if (other && !(code & SHIFTED)) isShift = false;
        _Press(code);
    }
    if (!any && !KEYIsStarting()) isIgnored = false;
    for (int n = 0;n < 2 && !isIgnored;n++) for (int i = 0;i < 5;i++) if (((sticks[n] | held[n]) >> i) & 1) _Press(layouts[layout].keys[i]);
    const int code = _Typed();
    if (code >= 0) { isShift = false;_Press(code); }
    isControl = KBDIsUSBKeyDown(KEY_LEFTCTRL);isRepeat = KBDIsUSBKeyDown(KEY_RIGHTCTRL);
    const bool isBreak = KBDIsUSBKeyDown(KEY_F12) && !isControl && !isRepeat; // (Ctrl-F12 is turbo.)
    if (isBreak && !wasBreak) ATMPressBreak();
    wasBreak = isBreak;
}
