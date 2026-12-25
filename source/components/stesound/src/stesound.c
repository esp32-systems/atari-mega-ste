// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      stesound.c
//      Purpose :   The STE's sound : samples from memory, and its volume and tone.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      50066 samples a second are 160 of the CPU's cycles each, and the slower rates are 2, 4 and 8 times that.
//      A stereo sample is a word, the left first. The machine calls STSRun() at each line, as the real one
//      fetches between them, and it plays all that is due.
//
//      The LMC1992 has the volume and tone. It is at the end of a serial link : a word is written, with a
//      mask that says which bits are for it, and both turn round as they are sent.
//

#include <string.h>
#include "common_module.h"
#include "stesound_module.h"

#define NEVER           (INT64_MAX / 2)
#define SAMPLE          (160)                                                       // Cycles, at the fastest
#define WIRE_BIT        (8)                                                         // Cycles for each bit

void STSReset(STESOUND *s) {
    s->control = s->mode = 0;
    s->start = s->end = s->now = s->nextStart = s->nextEnd = 0;
    s->next = NEVER;s->half = -1;
    s->wireData = s->wireMask = 0;s->wireAt = -1000;
    s->tone = (STETONE){ 40,20,20,6,6,1 };
}

static int _Period(const STESOUND *s) { return SAMPLE << (3 - (s->mode & 3)); }
static bool _IsMono(const STESOUND *s) { return (s->mode & 0x80) != 0; }

int64_t STSNext(const STESOUND *s) {
    if (s->next == NEVER) return NEVER;
    const int64_t samples = ((int64_t)s->end - s->now) / 2 * (_IsMono(s) ? 2 : 1) + (s->half >= 0 ? 1 : 0);
    return s->next + samples * _Period(s);
}

static void _Start(STESOUND *s,int64_t at) {
    s->start = s->now = s->nextStart;s->end = s->nextEnd;
    s->next = at;s->half = -1;
    s->active(true);
}

/**
 * @brief      Play all the samples up to a time.
 */
void STSRun(STESOUND *s,int64_t now) {
    while (s->next <= now) {
        int left,right;
        if (s->half >= 0) { left = right = (int8_t)s->half;s->half = -1; }
        else {
            if (s->now == s->end) {                                                 // It has got to the end.
                const int64_t at = s->next;
                s->active(false);
                if (!(s->control & 2) || s->nextStart == s->nextEnd) { s->control &= ~1;s->next = NEVER;s->play(0,0,at);return; }
                _Start(s,at);
            }
            const uint16_t w = s->fetch(s->now);
            s->now = (s->now + 2) & 0xFFFFFE;
            left = (int8_t)(w >> 8);right = (int8_t)w;
            if (_IsMono(s)) { s->half = w & 0xFF;right = left; }
        }
        s->play(left,right,s->next);
        s->next += _Period(s);
    }
}

// *******************************************************************************************
//
//                                      The Microwire link
//
// *******************************************************************************************

static uint16_t _Turned(const STESOUND *s,uint16_t d,int64_t now) {
    const int64_t bits = (now - s->wireAt) / WIRE_BIT;
    return (bits >= 16 || bits <= 0) ? d : (uint16_t)((d << bits) | (d >> (16 - bits)));
}

static int _Most(int n,int most) { return (n > most) ? most : n; }

/**
 * @brief      It has been sent : 2 bits of address, 3 which command, then 6 of data.
 */
static void _Command(STESOUND *s,int64_t now) {
    int bits = 0,count = 0;
    for (int i = 15;i >= 0;i--) if (s->wireMask & (1 << i)) { bits = (bits << 1) | ((s->wireData >> i) & 1);count++; }
    if (count < 11 || ((bits >> 9) & 3) != 2) return;
    const int data = bits & 63;
    switch ((bits >> 6) & 7) {
        case 0:     s->tone.mix = data & 3;break;
        case 1:     s->tone.bass = _Most(data & 15,12);break;
        case 2:     s->tone.treble = _Most(data & 15,12);break;
        case 3:     s->tone.master = _Most(data,40);break;
        case 4:     s->tone.right = _Most(data & 31,20);break;
        case 5:     s->tone.left = _Most(data & 31,20);break;
    }
    s->toneChanged(now);
}

// *******************************************************************************************
//
//                                         Registers
//
// *******************************************************************************************

static uint32_t _SetByte(uint32_t a,int n,uint8_t d) {                              // n is 0 for the top one
    const int shift = 16 - n * 8;
    return ((a & ~(0xFFu << shift)) | ((uint32_t)d << shift)) & 0xFFFFFE;
}

uint8_t STSRead(STESOUND *s,int reg,int64_t now) {
    STSRun(s,now);
    switch (reg) {
        case 0x01:  return s->control;
        case 0x03: case 0x05: case 0x07: return s->nextStart >> (16 - (reg - 3) * 4);
        case 0x09: case 0x0B: case 0x0D: return s->now >> (16 - (reg - 9) * 4);
        case 0x0F: case 0x11: case 0x13: return s->nextEnd >> (16 - (reg - 15) * 4);
        case 0x21:  return s->mode;
        case 0x22:  return (now - s->wireAt >= 16 * WIRE_BIT) ? 0 : _Turned(s,s->wireData,now) >> 8;
        case 0x23:  return (now - s->wireAt >= 16 * WIRE_BIT) ? 0 : _Turned(s,s->wireData,now);
        case 0x24:  return _Turned(s,s->wireMask,now) >> 8;
        case 0x25:  return _Turned(s,s->wireMask,now);
    }
    return 0;
}

void STSWrite(STESOUND *s,int reg,uint8_t d,int64_t now) {
    STSRun(s,now);
    switch (reg) {
        case 0x01: {
            const bool was = (s->control & 1) != 0;
            s->control = d & 3;
            if ((d & 1) && !was) { if (s->nextStart != s->nextEnd) _Start(s,now); else s->control &= ~1; }
            if (!(d & 1) && was) { s->next = NEVER;s->active(false);s->play(0,0,now); }
            break;
        }
        case 0x03: case 0x05: case 0x07: s->nextStart = _SetByte(s->nextStart,(reg - 3) / 2,d);break;
        case 0x0F: case 0x11: case 0x13: s->nextEnd = _SetByte(s->nextEnd,(reg - 15) / 2,d);break;
        case 0x21:  s->mode = d & 0x83;break;
        case 0x22:  s->wireData = (s->wireData & 0xFF) | (d << 8);break;
        case 0x23:  s->wireData = (s->wireData & 0xFF00) | d;s->wireAt = now;_Command(s,now);break;
        case 0x24:  s->wireMask = (s->wireMask & 0xFF) | (d << 8);break;
        case 0x25:  s->wireMask = (s->wireMask & 0xFF00) | d;break;
    }
}
