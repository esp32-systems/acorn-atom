// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mc6847_module.h
//      Purpose :   The MC6847 : text, blocks, and eight graphics modes.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define VDG_WIDTH       (256)
#define VDG_LINES       (192)
#define VDG_MOST_BYTES  (32)                                                        // In a line

//
//      Its pins that say the mode, as bits.
//
#define VDG_GRAPHICS    (0x01)                                                      // A/G
#define VDG_GM0         (0x02)
#define VDG_GM1         (0x04)
#define VDG_GM2         (0x08)
#define VDG_CSS         (0x10)                                                      // The other colours

typedef enum { VDG_GREEN,VDG_YELLOW,VDG_BLUE,VDG_RED,VDG_BUFF,VDG_CYAN,VDG_MAGENTA,VDG_ORANGE,VDG_BLACK,VDG_DARK_GREEN,VDG_DARK_ORANGE,
               VDG_TEXT_ORANGE,VDG_COLOURS } VDGCOLOUR;

typedef struct { uint16_t address;uint8_t row; } VDG;                               // Its counters : where this row is, and the line in it

void VDGStart(VDG *v);                                                              // The first line of a picture is next
int VDGBytes(uint8_t pins);                                                         // How many it reads for a line, from v->address
void VDGNextLine(VDG *v,uint8_t pins);                                              // One has been shown
void VDGDraw(uint8_t pins,int row,const uint8_t *data,uint8_t *to);                 // A line's 256 pixels, each a VDGCOLOUR. to must be on a word
VDGCOLOUR VDGBorder(uint8_t pins);
uint32_t VDGColour(VDGCOLOUR c,bool isColour);                                      // As $RRGGBB, or the grey that a monochrome one gives
