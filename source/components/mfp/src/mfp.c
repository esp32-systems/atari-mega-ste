// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mfp.c
//      Purpose :   MC68901 : the timers, and the interrupts.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It has its own crystal, 2.4576MHz, and times are given in the CPU's cycles, of 8.021248MHz. 31333 units
//      are a tick of its clock, and 9600 are a cycle, so nothing is rounded and no timer drifts.
//
//      A timer isn't counted : it has the time that it will next get to 0. One whose interrupt is off
//      isn't an event (the ROM has timer D run 300,000 times a second, for the serial port), and catches up when
//      it is looked at.
//
//      The serial port only says that it is ready : nothing is connected to it. A timer measuring a pulse's
//      width runs as if the pulse never ended.
//

#include <string.h>
#include "common_module.h"
#include "mfp_module.h"

#define TICK            (31333)                                                     // Units
#define CYCLE           (9600)
#define NEVER           (INT64_MAX / 2)

static const int dividers[8] = { 0,4,10,16,50,64,100,200 };
static const uint8_t timerInterrupt[4] = { MFP_TIMER_A,MFP_TIMER_B,MFP_TIMER_C,MFP_TIMER_D };
static const uint8_t pinInterrupt[8] = { MFP_BUSY,MFP_DCD,MFP_CTS,MFP_BLITTER,MFP_ACIA,MFP_DISK,MFP_RING,MFP_MONO };

void MFPReset(MFP *m) {
    const uint8_t input = m->input;
    memset(m,0,sizeof(*m));
    m->input = input;m->next = m->due = NEVER;
}

static inline int _Divider(const MFPTIMER *t) { return (t->control == 8) ? 0 : dividers[t->control & 7]; }
static inline int _Reload(const MFPTIMER *t) { return (t->reload == 0) ? 256 : t->reload; }

static inline void _Interrupt(MFP *m,int n) { if (m->enabled & (1 << n)) m->pending |= 1 << n; }

/**
 * @brief      A timer has changed : work out when the next is due. It is kept, as it takes a division and the machine
 *             asks several times in each line. The timers have been brought up to now, and the longest is less than
 *             2^31 units, so that the division needn't be of 64 bits.
 */
static int64_t _Cycle(int64_t end,int64_t now) { return now + ((uint32_t)(end - now * CYCLE) + CYCLE - 1) / CYCLE; }

static void _FindNext(MFP *m,int64_t now) {
    int64_t next = NEVER,due = NEVER;
    for (int i = 0;i < 4;i++) {
        const MFPTIMER *t = &m->timer[i];
        if (_Divider(t) == 0) continue;
        if (t->end < due) due = t->end;
        if ((m->enabled & (1 << timerInterrupt[i])) && t->end < next) next = t->end;
    }
    m->due = (due == NEVER) ? NEVER : _Cycle(due,now);
    m->next = (next == NEVER) ? NEVER : (next == due) ? m->due : _Cycle(next,now);
}

/**
 * @brief      Bring the timers up to a time.
 */
void MFPRun(MFP *m,int64_t now) {
    if (now < m->due) return;
    const int64_t units = now * CYCLE;
    for (int i = 0;i < 4;i++) {
        MFPTIMER *t = &m->timer[i];
        const int divider = _Divider(t);
        if (divider == 0 || t->end > units) continue;
        const int64_t period = (int64_t)divider * _Reload(t) * TICK;
        t->end += (units - t->end < period) ? period : ((units - t->end) / period + 1) * period;
        _Interrupt(m,timerInterrupt[i]);
    }
    _FindNext(m,now);
}

static int _Count(const MFPTIMER *t,int64_t now) {
    const int divider = _Divider(t);
    if (divider == 0) return t->count;
    const int32_t tick = divider * TICK;
    const int left = ((int32_t)(t->end - now * CYCLE) + tick - 1) / tick;
    return (left < 1) ? 1 : left;
}

static void _SetControl(MFPTIMER *t,int control,int64_t now) {
    if (control == t->control) return;
    t->count = _Count(t,now);
    t->control = control;
    if (_Divider(t) != 0) t->end = now * CYCLE + (int64_t)_Divider(t) * t->count * TICK;
}

/**
 * @brief      A pin, or which way it interrupts, may have changed. It interrupts when the two become different :
 *             changing the edge does it as well.
 */
static void _Pins(MFP *m,uint8_t input,uint8_t edge) {
    const uint8_t before = m->input ^ m->edge,after = input ^ edge;
    const uint8_t active = before & ~after;                                         // (Edge 0 is falling, 1 rising)
    m->input = input;m->edge = edge;
    for (int i = 0;i < 8;i++) if (active & (1 << i)) _Interrupt(m,pinInterrupt[i]);
}

void MFPSetInput(MFP *m,int pin,bool high) {
    _Pins(m,high ? m->input | (1 << pin) : m->input & ~(1 << pin),m->edge);
}

void MFPPulse(MFP *m,int timer) {
    MFPTIMER *t = &m->timer[timer];
    if (t->control != 8 || --t->count > 0) return;
    t->count = _Reload(t);
    _Interrupt(m,timerInterrupt[timer]);
}

bool MFPInterrupt(const MFP *m) {
    const uint32_t wanted = m->pending & m->mask;
    return wanted != 0 && wanted > m->service;                                      // The highest wanted is above any being served.
}

int MFPAcknowledge(MFP *m) {
    const uint32_t wanted = m->pending & m->mask;
    if (wanted == 0) return 24;                                                     // It has gone : spurious
    const int n = 31 - __builtin_clz(wanted);
    m->pending &= ~(1 << n);
    if (m->vector & 8) m->service |= 1 << n;
    return (m->vector & 0xF0) | n;
}

/**
 * @brief      Bring it up to a time, as a register is used. One that isn't about the timers only needs those that
 *             interrupt : TOS has another running all the time, for the serial port, that gets to 0 every 200 cycles.
 */
static void _BringUp(MFP *m,int reg,int64_t now) {
    if (now >= m->next || reg == 3 || reg == 4 || reg >= 12) MFPRun(m,now);
}

uint8_t MFPRead(MFP *m,int reg,int64_t now) {
    _BringUp(m,reg,now);
    switch (reg) {
        case 0:     return (m->input & ~m->direction) | (m->output & m->direction);
        case 1:     return m->edge;
        case 2:     return m->direction;
        case 3:     return m->enabled >> 8;
        case 4:     return m->enabled;
        case 5:     return m->pending >> 8;
        case 6:     return m->pending;
        case 7:     return m->service >> 8;
        case 8:     return m->service;
        case 9:     return m->mask >> 8;
        case 10:    return m->mask;
        case 11:    return m->vector;
        case 12:    return m->timer[0].control;
        case 13:    return m->timer[1].control;
        case 14:    return (m->timer[2].control << 4) | m->timer[3].control;
        case 15: case 16: case 17: case 18: return _Count(&m->timer[reg - 15],now);
        case 22:    return m->serial[3] | 0x80;                                     // Ready to send
        case 19: case 20: case 21: case 23: return m->serial[reg - 19];
    }
    return 0xFF;
}

void MFPWrite(MFP *m,int reg,uint8_t d,int64_t now) {
    _BringUp(m,reg,now);
    switch (reg) {
        case 0:     m->output = d;break;
        case 1:     _Pins(m,m->input,d);break;
        case 2:     m->direction = d;break;
        case 3:     m->enabled = (m->enabled & 0xFF) | (d << 8);m->pending &= m->enabled;break;
        case 4:     m->enabled = (m->enabled & 0xFF00) | d;m->pending &= m->enabled;break;
        case 5:     m->pending &= (d << 8) | 0xFF;break;                            // Only a 0 does anything, for these four.
        case 6:     m->pending &= 0xFF00 | d;break;
        case 7:     m->service &= (d << 8) | 0xFF;break;
        case 8:     m->service &= 0xFF00 | d;break;
        case 9:     m->mask = (m->mask & 0xFF) | (d << 8);break;
        case 10:    m->mask = (m->mask & 0xFF00) | d;break;
        case 11:    m->vector = d;if (!(d & 8)) m->service = 0;break;
        case 12: case 13: _SetControl(&m->timer[reg - 12],d & 15,now);break;
        case 14:    _SetControl(&m->timer[2],(d >> 4) & 7,now);_SetControl(&m->timer[3],d & 7,now);break;
        case 15: case 16: case 17: case 18: {
            MFPTIMER *t = &m->timer[reg - 15];
            t->reload = d;
            if (t->control == 0) t->count = _Reload(t);
            break;
        }
        case 23:    m->serial[4] = d;_Interrupt(m,MFP_SEND_EMPTY);break;            // It goes nowhere, at once.
        case 19: case 20: case 21: case 22: m->serial[reg - 19] = d;break;
    }
    if (reg == 3 || reg == 4 || (reg >= 12 && reg <= 14)) _FindNext(m,now);
}
