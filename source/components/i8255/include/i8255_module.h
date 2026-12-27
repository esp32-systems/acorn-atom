// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      i8255_module.h
//      Purpose :   The 8255 : three ports of eight pins.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>

#define PPI_A           (0)
#define PPI_B           (1)
#define PPI_C           (2)
#define PPI_CONTROL     (3)                                                         // Only written

typedef struct {
    uint8_t out[3];                                                                 // What was last written to each
    uint8_t control;
    uint8_t (*input)(int port);                                                     // What its pins are, from outside
} PPI;

void PPIReset(PPI *p);                                                              // All its pins are inputs. (input is kept.)
uint8_t PPIRead(const PPI *p,int reg);
void PPIWrite(PPI *p,int reg,uint8_t d);
uint8_t PPIPins(const PPI *p,int port);                                             // What is on a port's pins : 1s for those that are inputs
