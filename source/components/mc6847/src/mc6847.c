// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mc6847.c
//      Purpose :   The MC6847 : text, blocks, and eight graphics modes.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A line is in two halves, so that the second can be done on the other core : what it reads and where, by its counters, and
//      making pixels of that. The counters are the chip's own, as nothing else gives it addresses.
//
//      Of a byte in text, bit 6 is on both A/S and INT/EXT, so it is blocks of 2 x 3, and bit 7 is on INV. That is how the Atom
//      has it. In the blocks bits 7 and 6 are the colour, and so only two of the four can be had.
//
//      The characters were drawn for the CoCo's emulator, as the chip's own ROM can't be read. (From coco-dragon's coco_vdg.c.)
//

#include <string.h>
#include "common_module.h"
#include "mc6847_module.h"

#define BLOCKS          (0x40)
#define INVERSE         (0x80)
#define TEXT_LINES      (12)                                                        // In a character
#define FONT_FIRST      (3)                                                         // The first with something in it
#define FONT_ROWS       (7)

//
//      5 x 7, in the chip's order : @ A-Z [ \ ] up left, then space to ?
//
static const uint8_t font[64][FONT_ROWS] = {
    {14,17,1,13,21,21,14},{4,10,17,17,31,17,17},{30,9,9,14,9,9,30},{14,17,16,16,16,17,14},{30,9,9,9,9,9,30},{31,16,16,30,16,16,31},
    {31,16,16,30,16,16,16},{15,16,16,19,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{1,1,1,1,17,17,14},{17,18,20,24,20,18,17},
    {16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},
    {30,17,17,30,20,18,17},{14,17,8,4,2,17,14},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,10,10,4,4},{17,17,17,21,21,27,17},
    {17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},{14,8,8,8,8,8,14},{16,16,8,4,2,1,1},{14,2,2,2,2,2,14},
    {4,14,21,4,4,4,4},{0,4,8,31,8,4,0},
    {0,0,0,0,0,0,0},{4,4,4,4,4,0,4},{10,10,10,0,0,0,0},{10,10,31,10,31,10,10},{4,15,16,14,1,30,4},{25,25,2,4,8,19,19},
    {8,20,20,8,21,18,13},{4,4,4,0,0,0,0},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},{0,4,21,14,21,4,0},{0,4,4,31,4,4,0},
    {0,0,0,12,12,4,8},{0,0,0,31,0,0,0},{0,0,0,0,0,12,12},{1,1,2,4,8,16,16},{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
    {14,17,1,14,16,16,31},{14,17,1,6,1,17,14},{2,6,10,31,2,2,2},{31,16,30,1,1,17,14},{14,16,16,30,17,17,14},{31,1,2,4,8,16,16},
    {14,17,17,14,17,17,14},{14,17,17,15,1,1,14},{0,12,12,0,12,12,0},{12,12,0,12,12,4,8},{2,4,8,16,8,4,2},{0,0,31,0,31,0,0},
    {8,4,2,1,2,4,8},{14,17,1,2,4,0,4}
};

//
//      The eight graphics modes, by GM2-0 : 64 x 64 in four colours, 128 x 64 in two, 128 x 64, 128 x 96, 128 x 96, 128 x 192,
//      128 x 192, and 256 x 192. The odd ones have two.
//
static const uint8_t modeBytes[8] = { 16,16,32,16,32,16,32,32 },modeLines[8] = { 3,3,3,2,2,1,1,1 };
#define MODE(pins)      (((pins) >> 1) & 7)

void VDGStart(VDG *v) { v->address = 0;v->row = 0; }

int KEEPINRAM(VDGBytes)(uint8_t pins) { return (pins & VDG_GRAPHICS) ? modeBytes[MODE(pins)] : 32; }

void KEEPINRAM(VDGNextLine)(VDG *v,uint8_t pins) {
    if (++v->row < ((pins & VDG_GRAPHICS) ? modeLines[MODE(pins)] : TEXT_LINES)) return;
    v->row = 0;v->address += VDGBytes(pins);
}

VDGCOLOUR VDGBorder(uint8_t pins) {
    if (!(pins & VDG_GRAPHICS)) return VDG_BLACK;
    return (pins & VDG_CSS) ? VDG_BUFF : VDG_GREEN;
}

//
//      Four pixels at a time : each bit of a nibble, as a byte of a word (the first pixel is the lowest).
//
static const uint32_t masks[16] = {
    0x00000000,0xFF000000,0x00FF0000,0xFFFF0000,0x0000FF00,0xFF00FF00,0x00FFFF00,0xFFFFFF00,
    0x000000FF,0xFF0000FF,0x00FF00FF,0xFFFF00FF,0x0000FFFF,0xFF00FFFF,0x00FFFFFF,0xFFFFFFFF
};
#define FOUR(c)         ((c) * 0x01010101u)
#define NIBBLE(n,on,off) ((off) ^ (masks[n] & ((on) ^ (off))))

static void KEEPINRAM(_Text)(uint8_t pins,int row,const uint8_t *data,uint32_t *to) {
    const bool isOther = (pins & VDG_CSS) != 0;
    const uint32_t ink = FOUR(isOther ? VDG_TEXT_ORANGE : VDG_GREEN),paper = FOUR(isOther ? VDG_DARK_ORANGE : VDG_DARK_GREEN),black = FOUR(VDG_BLACK);
    const int shift = (2 - row / 4) * 2,line = row - FONT_FIRST;
    for (int i = 0;i < 32;i++,to += 2) {
        const uint8_t d = data[i];
        if (d & BLOCKS) {
            const uint32_t on = FOUR((isOther ? VDG_BUFF : VDG_GREEN) + (d >> 6));
            to[0] = ((d >> shift) & 2) ? on : black;to[1] = ((d >> shift) & 1) ? on : black;
        } else {
            const uint8_t shape = (line >= 0 && line < FONT_ROWS) ? font[d & 0x3F][line] << 1 : 0,bits = (d & INVERSE) ? shape ^ 0xFF : shape;
            to[0] = NIBBLE(bits >> 4,ink,paper);to[1] = NIBBLE(bits & 15,ink,paper);
        }
    }
}

void KEEPINRAM(VDGDraw)(uint8_t pins,int row,const uint8_t *data,uint8_t *pixels) {
    uint32_t *to = (uint32_t *)pixels;
    if (!(pins & VDG_GRAPHICS)) { _Text(pins,row,data,to);return; }
    const int mode = MODE(pins),bytes = modeBytes[mode];
    const uint32_t base = (pins & VDG_CSS) ? VDG_BUFF : VDG_GREEN,on = FOUR(base),off = FOUR(VDG_BLACK);
    for (int i = 0;i < bytes;i++) {
        const uint8_t d = data[i];
        if (mode == 7) {                                                            // 256 across
            *to++ = NIBBLE(d >> 4,on,off);*to++ = NIBBLE(d & 15,on,off);
        } else if (mode & 1) {                                                      // 128 : each bit twice
            for (int s = 6;s >= 0;s -= 2) { const int two = (d >> s) & 3;*to++ = NIBBLE((two & 2) * 6 | (two & 1) * 3,on,off); }
        } else if (bytes == 16) {                                                   // 64, of four colours
            for (int s = 6;s >= 0;s -= 2) *to++ = FOUR(base + ((d >> s) & 3));
        } else {                                                                    // 128
            for (int s = 4;s >= 0;s -= 4) *to++ = (base + ((d >> (s + 2)) & 3)) * 0x0101u | (base + ((d >> s) & 3)) * 0x01010000u;
        }
    }
}

//
//      The colours are MAME's, which were measured, but for the three darkest. The data sheet gives those black's brightness, so they
//      are black, and what green's and orange's colour leaves when it is added to that. The greys are the voltages of the chip's Y output that Motorola's data sheet
//      gives : 0.72 is black and 0.42 white, and it has only two between, 0.65 and 0.54.
//
uint32_t VDGColour(VDGCOLOUR c,bool isColour) {
    static const uint32_t colours[VDG_COLOURS] = {
        0x30D200,0xC1E500,0x4C3AB4,0x9A3236,0xBFC8AD,0x41AF71,0xC84EF0,0xD47F00,0x000000,0x004A00,0x481800,0xFFB700
    };
    #define DIM         (0x3C3C3C)
    #define MIDDLE      (0x999999)
    #define WHITE       (0xFFFFFF)
    static const uint32_t greys[VDG_COLOURS] = { MIDDLE,WHITE,DIM,DIM,WHITE,MIDDLE,MIDDLE,MIDDLE,0x000000,0x000000,0x000000,MIDDLE };
    return isColour ? colours[c] : greys[c];
}
