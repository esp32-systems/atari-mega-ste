// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      blitter_module.h
//      Purpose :   The blitter : it copies and combines blocks of memory.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint16_t halftone[16],mask[3];
    int16_t sourceX,sourceY,targetX,targetY;                                        // How far addresses move
    uint32_t source,target;
    uint16_t width,widthLeft,height;                                                // Words, and lines
    uint8_t hop,op,control,skew;                                                    // Bit 7 of control : it is busy
    uint32_t buffer;                                                                // The last two words read
    uint16_t bus;                                                                   // The last word read or written
    bool lineStarted,noRead;                                                        // In this line : the extra read is done, the last isn't
    uint16_t (*read)(uint32_t address);                                             // The machine sets these.
    void (*write)(uint32_t address,uint16_t d);
} BLITTER;

void BLTReset(BLITTER *b);
uint8_t BLTRead(const BLITTER *b,int reg);                                          // 0 to 0x3D, from $FF8A00
void BLTWrite(BLITTER *b,int reg,uint8_t d);
bool BLTIsBusy(const BLITTER *b);
bool BLTIsHog(const BLITTER *b);                                                    // The CPU has to wait for all of it.
int BLTRun(BLITTER *b,int most);                                                    // Do some : how many times it used the bus
