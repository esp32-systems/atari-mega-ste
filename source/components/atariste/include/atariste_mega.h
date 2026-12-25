// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_mega.h
//      Purpose :   What a Mega STE has that an STE hasn't.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define MEGA_CACHE      (1)                                                         // Bits of $FF8E21
#define MEGA_16MHZ      (2)

typedef struct {
    uint8_t control;                                                                // $FF8E21 : the cache, and the speed
    uint8_t systemMask,busMask;                                                     // $FF8E01, $FF8E0D : interrupt levels let through
    uint8_t system,bus;                                                             // $FF8E05, $FF8E07 : bit 0 of the first interrupts
    uint8_t general[2];                                                             // $FF8E09, $FF8E0B
    uint8_t density[2];                                                             // $FF860E
    uint8_t clock[2][16];                                                           // The clock chip, two banks of 4 bit registers
    uint8_t serial[2][16],serialAt[2];                                              // The serial chip's registers, and which is next
} MEGASTE;

void MSTReset(MEGASTE *m,bool isCold);
int MSTLevel(const MEGASTE *m,bool mfp,bool frame,bool line);                       // The interrupt level that the CPU sees
void MSTSetControl(MEGASTE *m,uint8_t d);                                           // $FF8E21
int MSTSpeed(const MEGASTE *m);                                                     // Of the CPU : 16 is an STE's
uint8_t MSTReadClock(MEGASTE *m,int reg);
void MSTWriteClock(MEGASTE *m,int reg,uint8_t d);
uint8_t MSTReadSerial(MEGASTE *m,int reg);
void MSTWriteSerial(MEGASTE *m,int reg,uint8_t d);
