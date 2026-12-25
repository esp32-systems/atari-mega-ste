// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      acia_module.h
//      Purpose :   MC6850 : a serial port, for the keyboard or MIDI.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int frame;                                                                      // Cycles that a byte takes. The machine sets it
    void (*sent)(uint8_t d,int64_t now);                                            // and this
    uint8_t control,received;
    bool full,overrun,empty;                                                        // One has come, was lost, and it can send
    uint8_t sending;
    int64_t emptyAt,idleAt;                                                         // When it can, and when the line is free
} ACIA;

void ACIAReset(ACIA *a);
uint8_t ACIARead(ACIA *a,int reg,int64_t now);                                      // 0 status, 1 data
void ACIAWrite(ACIA *a,int reg,uint8_t d,int64_t now);
void ACIAReceive(ACIA *a,uint8_t d);                                                // A byte has come in
int64_t ACIANext(const ACIA *a);
void ACIARun(ACIA *a,int64_t now);
bool ACIAInterrupt(const ACIA *a);
