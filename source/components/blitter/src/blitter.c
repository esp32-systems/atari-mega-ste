// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      blitter.c
//      Purpose :   The blitter : it copies and combines blocks of memory.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      For each word : read the source, shift it with the one before, combine it with a halftone line (HOP) and
//      with the target (OP), and write it through a mask. Each use of the bus is 4 cycles, which is the
//      machine's to count.
//
//      Where the source isn't needed it isn't read, nor the target, so filling is quicker than copying. FXSR
//      reads an extra word as each line starts, and NFSR doesn't read the last.
//

#include <string.h>
#include "common_module.h"
#include "blitter_module.h"

#define BUSY            (0x80)
#define HOG             (0x40)
#define SMUDGE          (0x20)
#define FXSR            (0x80)
#define NFSR            (0x40)

void BLTReset(BLITTER *b) { b->control = 0;b->lineStarted = b->noRead = false;b->widthLeft = b->width; }
bool BLTIsBusy(const BLITTER *b) { return (b->control & BUSY) != 0; }
bool BLTIsHog(const BLITTER *b) { return (b->control & HOG) != 0; }

static uint16_t _Combine(int op,uint16_t s,uint16_t d) {
    switch (op) {
        case 0:     return 0;
        case 1:     return s & d;
        case 2:     return s & ~d;
        case 3:     return s;
        case 4:     return ~s & d;
        case 5:     return d;
        case 6:     return s ^ d;
        case 7:     return s | d;
        case 8:     return ~s & ~d;
        case 9:     return ~s ^ d;
        case 10:    return ~d;
        case 11:    return s | ~d;
        case 12:    return ~s;
        case 13:    return ~s | d;
        case 14:    return ~s | ~d;
    }
    return 0xFFFF;
}

static uint16_t _Read(BLITTER *b,uint32_t a) { return b->bus = b->read(a); }

static void _Shift(BLITTER *b,uint32_t w) {                                         // The words come in from the side it is
    if (b->sourceX >= 0) b->buffer = (b->buffer << 16) | w; else b->buffer = (b->buffer >> 16) | (w << 16); // coming from.
}

int BLTRun(BLITTER *b,int most) {
    const int op = b->op & 15,skew = b->skew & 15;
    const bool usesOp = op != 0 && op != 5 && op != 10 && op != 15;
    const bool usesSource = usesOp && ((b->hop & 2) || ((b->hop & 1) && (b->control & SMUDGE)));
    const bool opUsesTarget = op != 0 && op != 3 && op != 12 && op != 15;
    int uses = 0;
    while (BLTIsBusy(b) && uses < most) {
        const bool isFirst = b->widthLeft == b->width,isLast = b->widthLeft == 1;
        if (isFirst && !b->lineStarted) {
            b->lineStarted = true;b->noRead = false;
            if ((b->skew & FXSR) && usesSource) { _Shift(b,_Read(b,b->source));uses++;b->source = (b->source + b->sourceX) & 0xFFFFFE; }
        }
        if (b->widthLeft == 2 && (b->skew & NFSR)) b->noRead = true;                // From the next
        uint16_t s = 0xFFFF;
        if (usesSource && !(isLast && b->noRead)) {
            _Shift(b,_Read(b,b->source));uses++;
            b->source = (b->source + ((isLast || b->noRead) ? b->sourceY : b->sourceX)) & 0xFFFFFE;
        }
        const uint16_t mask = b->mask[isFirst ? 0 : isLast ? 2 : 1];
        uint16_t d = 0;
        if (opUsesTarget || mask != 0xFFFF) { d = _Read(b,b->target);uses++; }
        const bool shiftsBus = isLast && (b->skew & NFSR);                          // It doesn't read the last word, but does shift
        if (shiftsBus) _Shift(b,b->bus);                                            // in whatever is on the bus, now and afterwards.
        const uint16_t shifted = b->buffer >> skew;
        const uint16_t halftone = b->halftone[(b->control & SMUDGE) ? shifted & 15 : b->control & 15];
        if (b->hop & 1) s = halftone;
        if (b->hop & 2) s = (b->hop & 1) ? s & shifted : shifted;
        b->bus = (_Combine(op,s,d) & mask) | (d & ~mask);
        b->write(b->target,b->bus);uses++;
        if (shiftsBus) _Shift(b,b->bus);
        b->target = (b->target + (isLast ? b->targetY : b->targetX)) & 0xFFFFFE;
        if (--b->widthLeft != 0) continue;
        b->widthLeft = b->width;b->lineStarted = false;                             // The next line
        b->control = (b->control & 0xF0) | ((b->control + ((b->targetY >= 0) ? 1 : -1)) & 15);
        if (--b->height == 0) b->control &= ~(BUSY | HOG);
    }
    return uses;
}

// *******************************************************************************************
//
//                                         Registers
//
// *******************************************************************************************

static uint16_t _Word(const BLITTER *b,int reg) {
    if (reg < 0x20) return b->halftone[reg >> 1];
    switch (reg) {
        case 0x20:  return b->sourceX;
        case 0x22:  return b->sourceY;
        case 0x24:  return b->source >> 16;
        case 0x26:  return b->source;
        case 0x28: case 0x2A: case 0x2C: return b->mask[(reg - 0x28) >> 1];
        case 0x2E:  return b->targetX;
        case 0x30:  return b->targetY;
        case 0x32:  return b->target >> 16;
        case 0x34:  return b->target;
        case 0x36:  return b->widthLeft;
        case 0x38:  return b->height;
        case 0x3A:  return (b->hop << 8) | b->op;
        case 0x3C:  return (b->control << 8) | b->skew;
    }
    return 0;
}

uint8_t BLTRead(const BLITTER *b,int reg) {
    const uint16_t w = _Word(b,reg & ~1);
    return (reg & 1) ? w : w >> 8;
}

void BLTWrite(BLITTER *b,int reg,uint8_t d) {
    if (reg == 0x3C) {
        b->control = d & 0xEF;
        if (b->height == 0) b->control &= ~BUSY;
        return;
    }
    if (reg == 0x3D) { b->skew = d & 0xCF;return; }
    const uint16_t w = (reg & 1) ? (_Word(b,reg & ~1) & 0xFF00) | d : (_Word(b,reg) & 0xFF) | (d << 8);
    if (reg < 0x20) { b->halftone[reg >> 1] = w;return; }
    switch (reg & ~1) {
        case 0x20:  b->sourceX = w & ~1;break;
        case 0x22:  b->sourceY = w & ~1;break;
        case 0x24:  b->source = (b->source & 0xFFFF) | ((w & 0xFF) << 16);break;
        case 0x26:  b->source = (b->source & 0xFF0000) | (w & ~1);break;
        case 0x28: case 0x2A: case 0x2C: b->mask[((reg & ~1) - 0x28) >> 1] = w;break;
        case 0x2E:  b->targetX = w & ~1;break;
        case 0x30:  b->targetY = w & ~1;break;
        case 0x32:  b->target = (b->target & 0xFFFF) | ((w & 0xFF) << 16);break;
        case 0x34:  b->target = (b->target & 0xFF0000) | (w & ~1);break;
        case 0x36:  b->width = b->widthLeft = w;b->lineStarted = false;break;
        case 0x38:  b->height = w;break;
        case 0x3A:  b->hop = (w >> 8) & 3;b->op = w & 15;break;
    }
}
