// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      acia.c
//      Purpose :   MC6850 : a serial port, for the keyboard or MIDI.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A byte written goes to a shift register if it is free, so there is soon room for another. Otherwise it
//      waits for the one before. It is given to whatever it is connected to when it goes to the shift register.
//

#include "common_module.h"
#include "acia_module.h"

#define NEVER           (INT64_MAX / 2)

void ACIAReset(ACIA *a) {
    a->control = a->received = 0;
    a->full = a->overrun = false;a->empty = true;
    a->emptyAt = NEVER;a->idleAt = 0;
}

bool ACIAInterrupt(const ACIA *a) {
    if ((a->control & 3) == 3) return false;
    return ((a->control & 0x80) && (a->full || a->overrun)) || ((a->control & 0x60) == 0x20 && a->empty);
}

int64_t ACIANext(const ACIA *a) { return a->emptyAt; }

void ACIARun(ACIA *a,int64_t now) {
    if (now < a->emptyAt) return;
    a->emptyAt = NEVER;a->empty = true;
    if (a->sent != NULL) a->sent(a->sending,now);
}

uint8_t ACIARead(ACIA *a,int reg,int64_t now) {
    ACIARun(a,now);
    if (reg == 0) return (a->full ? 1 : 0) | (a->empty ? 2 : 0) | (a->overrun ? 0x20 : 0) | (ACIAInterrupt(a) ? 0x80 : 0);
    a->full = a->overrun = false;
    return a->received;
}

void ACIAWrite(ACIA *a,int reg,uint8_t d,int64_t now) {
    ACIARun(a,now);
    if (reg == 0) {
        a->control = d;
        if ((d & 3) == 3) ACIAReset(a),a->control = d;                              // Master reset
        return;
    }
    a->sending = d;a->empty = false;
    const int64_t start = (a->idleAt > now) ? a->idleAt : now;
    a->emptyAt = start + a->frame / 10;                                             // A bit
    a->idleAt = start + a->frame;
}

void ACIAReceive(ACIA *a,uint8_t d) {
    if ((a->control & 3) == 3) return;
    if (a->full) { a->overrun = true;return; }                                      // The new one is lost.
    a->received = d;a->full = true;
}
