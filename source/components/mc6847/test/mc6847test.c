// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mc6847test.c
//      Purpose :   Tests the 6847.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "mc6847_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

#define G(n)    (VDG_GRAPHICS | (n) << 1)

static uint8_t to[VDG_WIDTH] __attribute__((aligned(4)));

static bool _Is(uint8_t pins,int row,uint8_t d,const uint8_t *pixels,int count) {   // A line that is all one byte
    uint8_t data[VDG_MOST_BYTES];
    memset(data,d,sizeof(data));
    VDGDraw(pins,row,data,to);
    for (int i = 0;i < VDG_WIDTH;i++) if (to[i] != pixels[i % count]) return false;
    return true;
}

/**
 * @return     The bytes in a picture : 64 times the lines of a row, and so on.
 */
static int _Size(uint8_t pins) { VDG v;VDGStart(&v);for (int i = 0;i < VDG_LINES;i++) VDGNextLine(&v,pins);return v.address; }

int main(void) {
    static const int sizes[8] = { 1024,1024,2048,1536,3072,3072,6144,6144 };
    static const char *names[8] = { "1a","1","2a","2","3a","3","4a","4" };
    char name[80];
    _Check("Text is 32 bytes a line, and 512 in all",VDGBytes(0) == 32 && _Size(0) == 512);
    for (int i = 0;i < 8;i++) {
        sprintf(name,"Mode %s is %d bytes",names[i],sizes[i]);
        _Check(name,_Size(G(i)) == sizes[i]);
    }
    uint8_t p[16];
    for (int i = 0;i < 16;i++) p[i] = i < 4 ? VDG_GREEN : i < 8 ? VDG_YELLOW : i < 12 ? VDG_BLUE : VDG_RED;
    _Check("Mode 1a : 64 pixels, of green, yellow, blue and red",_Is(G(0),0,0x1B,p,16));
    for (int i = 0;i < 16;i++) p[i] = i < 4 ? VDG_BUFF : i < 8 ? VDG_CYAN : i < 12 ? VDG_MAGENTA : VDG_ORANGE;
    _Check("and with CSS buff, cyan, magenta and orange",_Is(G(0) | VDG_CSS,0,0x1B,p,16));
    for (int i = 0;i < 8;i++) p[i] = i < 2 ? VDG_GREEN : i < 4 ? VDG_YELLOW : i < 6 ? VDG_BLUE : VDG_RED;
    _Check("Mode 4a : 128 pixels",_Is(G(6),0,0x1B,p,8));
    for (int i = 0;i < 8;i++) p[i] = (0xA6 >> (7 - i)) & 1 ? VDG_GREEN : VDG_BLACK;
    _Check("Mode 4 : 256 pixels, of green and black",_Is(G(7),0,0xA6,p,8));
    for (int i = 0;i < 8;i++) p[i] = (0xA6 >> (7 - i)) & 1 ? VDG_BUFF : VDG_BLACK;
    _Check("and with CSS buff and black",_Is(G(7) | VDG_CSS,0,0xA6,p,8));
    for (int i = 0;i < 8;i++) p[i] = VDG_DARK_GREEN;
    _Check("A space is dark green",_Is(0,5,0x20,p,8));
    for (int i = 0;i < 8;i++) p[i] = VDG_GREEN;
    _Check("Bit 7 inverts it",_Is(0,5,0xA0,p,8));
    for (int i = 0;i < 8;i++) p[i] = i < 4 ? VDG_BLACK : VDG_YELLOW;
    _Check("Bit 6 is graphics, six blocks : the lowest is the bottom right, yellow",_Is(0,11,0x41,p,8) && _Is(0,0,0x41,(uint8_t[]){ VDG_BLACK },1));
    for (int i = 0;i < 8;i++) p[i] = i < 4 ? VDG_RED : VDG_BLACK;
    _Check("and the highest is the top left. With bit 7 it is red",_Is(0,0,0xE0,p,8));
    _Check("The border is black for text, and green or buff for graphics",
           VDGBorder(0) == VDG_BLACK && VDGBorder(G(7)) == VDG_GREEN && VDGBorder(G(7) | VDG_CSS) == VDG_BUFF);
    const uint32_t grey = VDGColour(VDG_YELLOW,false);
    _Check("Without the colour board they are greys",(grey & 0xFF) == ((grey >> 8) & 0xFF) && (grey & 0xFF) == (grey >> 16));
    printf("%d wrong\n",failed);
    return failed != 0;
}
