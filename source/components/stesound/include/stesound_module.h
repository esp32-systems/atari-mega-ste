// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      stesound_module.h
//      Purpose :   The STE's sound : samples from memory, and its volume and tone.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int master,left,right;                                                          // 0 to 40, 0 to 20 : 2dB each
    int bass,treble;                                                                // 0 to 12, 6 is flat
    int mix;                                                                        // 1 the YM2149 as well, 2 not
} STETONE;

typedef struct {
    uint8_t control,mode;
    uint32_t start,end,now;                                                         // Addresses
    uint32_t nextStart,nextEnd;                                                     // What was written, for when it starts again
    int64_t next;                                                                   // When the next sample is
    int half;                                                                       // Mono : a byte still to play, or -1
    uint16_t wireData,wireMask;                                                     // The Microwire link
    int64_t wireAt;                                                                 // When it was sent
    STETONE tone;
    uint16_t (*fetch)(uint32_t address);                                            // The machine sets these.
    void (*play)(int left,int right,int64_t at);                                    // -128 to 127
    void (*active)(bool on);                                                        // It is playing : off, then on, as it repeats
    void (*toneChanged)(int64_t at);
} STESOUND;

void STSReset(STESOUND *s);
uint8_t STSRead(STESOUND *s,int reg,int64_t now);                                   // 0 to 0x3F, from $FF8900
void STSWrite(STESOUND *s,int reg,uint8_t d,int64_t now);
int64_t STSNext(const STESOUND *s);                                                 // When it gets to the end
void STSRun(STESOUND *s,int64_t now);
