// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ikbd.c
//      Purpose :   The keyboard's processor : keys, mouse, joysticks and a clock.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In an ST this is a 6301, with a program in its ROM. That isn't run : this does what its commands do,
//      so a program that puts its own code in the 6301 won't work (a few demos do).
//
//      The two joysticks have the mouse's port, 0, and the other, 1. The mouse's buttons are the ports' fire
//      buttons : the left is port 0's, the right is port 1's.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "ikbd_module.h"

#define RESET_CYCLES    (500000)
#define RESET_DONE      (0xF1)
//
//      From when a command's last byte starts to be sent to when the answer's first has come : the rest of the
//      command (9 bits of 1024 cycles), what the keyboard takes to do it, and the answer (10 bits). Some games
//      have only a moment to get ready for it.
//
#define ANSWER_CYCLES   (9216 + 8000 + 10240)

static void _Send(IKBD *k,uint8_t d) {
    if (k->in - k->out < IKBD_QUEUE) k->queue[k->in++ % IKBD_QUEUE] = d;
}

static bool _HasRoom(const IKBD *k,int bytes) { return k->in - k->out + bytes <= IKBD_QUEUE; }

int IKBDTake(IKBD *k,int64_t now) {
    if (k->in == k->out || k->paused || now < k->readyAt) return -1;
    return k->queue[k->out++ % IKBD_QUEUE];
}

void IKBDReset(IKBD *k,int64_t now) {
    k->in = k->out = 0;k->length = k->wanted = k->skip = 0;
    k->mouse = IKBD_RELATIVE;k->joysticks = IKBD_EVENTS;
    k->mouseOn = k->joysticksOn = true;k->paused = k->upwards = false;
    k->moveX = k->moveY = 0;k->x = k->y = 0;k->maxX = 319;k->maxY = 199;
    k->scaleX = k->scaleY = k->thresholdX = k->thresholdY = k->stepX = k->stepY = 1;
    k->buttons = k->lastButtons = k->ownButtons = k->buttonAction = k->edges = 0;
    k->lastStick[0] = k->lastStick[1] = 0;
    _Send(k,RESET_DONE);
    k->readyAt = now + RESET_CYCLES;
}

// *******************************************************************************************
//
//                                          The clock
//
// *******************************************************************************************

void IKBDSetClock(IKBD *k,const uint8_t *bcd,int second,int64_t now) {
    memcpy(k->clock,bcd,6);k->second = second;k->clockAt = now;
}

static int _FromBCD(uint8_t d) { return (d >> 4) * 10 + (d & 15); }

/**
 * @brief      Bring it up to date.
 */
static void _RunClock(IKBD *k,int64_t now) {
    static const uint8_t days[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
    if (k->second == 0) return;
    int64_t seconds = (now - k->clockAt) / k->second;
    if (seconds <= 0) return;
    k->clockAt += seconds * k->second;
    int t[6];
    for (int i = 0;i < 6;i++) t[i] = _FromBCD(k->clock[i]);
    for (;seconds > 0;seconds--) {
        if (++t[5] < 60) continue;
        t[5] = 0;if (++t[4] < 60) continue;
        t[4] = 0;if (++t[3] < 24) continue;
        const int month = (t[1] < 1 || t[1] > 12) ? 1 : t[1];
        t[3] = 0;if (++t[2] <= days[month - 1] + (month == 2 && t[0] % 4 == 0)) continue;
        t[2] = 1;if (++t[1] <= 12) continue;
        t[1] = 1;t[0] = (t[0] + 1) % 100;
    }
    for (int i = 0;i < 6;i++) k->clock[i] = ((t[i] / 10) << 4) | (t[i] % 10);
}

// *******************************************************************************************
//
//                                          Commands
//
// *******************************************************************************************

/**
 * @return     How many bytes follow a command, or -1 if it isn't one.
 */
static int _Length(uint8_t c) {
    static const int8_t lengths[0x23] = { -1,-1,-1,-1,-1,-1,-1,1,0,4,2,2,2,0,5,0,0,0,0,0,0,0,0,1,0,6,0,6,0,-1,-1,-1,3,2,2 };
    if (c == 0x80) return 1;
    if (c > 0x86 && c <= 0x9A) return 0;                                            // What it is set to
    return (c < 0x23) ? lengths[c] : -1;
}

static void _SendPosition(IKBD *k) {
    _Send(k,0xF7);_Send(k,k->edges);
    _Send(k,k->x >> 8);_Send(k,k->x);_Send(k,k->y >> 8);_Send(k,k->y);
    k->edges = 0;
}

/**
 * @brief      What something is set to, as the command that would set it : 8 bytes.
 */
static void _SendStatus(IKBD *k,uint8_t c) {
    uint8_t s[7] = { c & 0x7F };
    switch (c) {
        case 0x87:  s[1] = k->buttonAction;break;
        case 0x88: case 0x89: case 0x8A:
            s[0] = 8 + k->mouse;
            if (k->mouse == IKBD_ABSOLUTE) { s[1] = k->maxX >> 8;s[2] = k->maxX;s[3] = k->maxY >> 8;s[4] = k->maxY; }
            if (k->mouse == IKBD_CURSOR) { s[1] = k->stepX;s[2] = k->stepY; }
            break;
        case 0x8B:  s[1] = k->thresholdX;s[2] = k->thresholdY;break;
        case 0x8C:  s[1] = k->scaleX;s[2] = k->scaleY;break;
        case 0x8F: case 0x90: s[0] = k->upwards ? 0x0F : 0x10;break;
        case 0x92:  s[0] = k->mouseOn ? 0 : 0x12;break;
        case 0x94: case 0x95: case 0x99: s[0] = (k->joysticks == IKBD_EVENTS) ? 0x14 : (k->joysticks == IKBD_ASKED) ? 0x15 : 0x19;break;
        case 0x9A:  s[0] = k->joysticksOn ? 0 : 0x1A;break;
        default:    return;
    }
    _Send(k,0xF6);
    for (int i = 0;i < 7;i++) _Send(k,s[i]);
}

static void _Do(IKBD *k,int64_t now) {
    const uint8_t *c = k->command;
    k->paused = false;                                                              // Any does that, but pausing
    switch (c[0]) {
        case 0x80:  if (c[1] == 1) IKBDReset(k,now);break;
        case 0x07:  k->buttonAction = c[1];break;
        case 0x08:  k->mouse = IKBD_RELATIVE;k->mouseOn = true;break;
        case 0x09:  k->mouse = IKBD_ABSOLUTE;k->mouseOn = true;k->edges = 0;
                    k->maxX = (c[1] << 8) | c[2];k->maxY = (c[3] << 8) | c[4];k->x = k->y = 0;break;
        case 0x0A:  k->mouse = IKBD_CURSOR;k->mouseOn = true;k->stepX = c[1] ? c[1] : 1;k->stepY = c[2] ? c[2] : 1;break;
        case 0x0B:  k->thresholdX = c[1] ? c[1] : 1;k->thresholdY = c[2] ? c[2] : 1;break;
        case 0x0C:  k->scaleX = c[1] ? c[1] : 1;k->scaleY = c[2] ? c[2] : 1;break;
        case 0x0D:  _SendPosition(k);break;
        case 0x0E:  k->x = (c[2] << 8) | c[3];k->y = (c[4] << 8) | c[5];break;
        case 0x0F:  k->upwards = true;break;
        case 0x10:  k->upwards = false;break;
        case 0x12:  k->mouseOn = false;break;
        case 0x13:  k->paused = true;break;
        case 0x14:  k->joysticks = IKBD_EVENTS;k->joysticksOn = true;k->mouseOn = false;
                    k->lastStick[0] = k->lastStick[1] = 0;break;
        case 0x15:  k->joysticks = IKBD_ASKED;k->joysticksOn = true;k->mouseOn = false;break;
        case 0x16:  _Send(k,0xFD);_Send(k,k->stick[0]);_Send(k,k->stick[1]);break;
        case 0x17:  k->joysticks = IKBD_MONITOR;k->joysticksOn = true;k->mouseOn = false;break;
        case 0x19:  k->joysticks = IKBD_KEYS;k->joysticksOn = true;k->mouseOn = false;break;
        case 0x1A:  k->joysticksOn = false;break;
        case 0x1B:  _RunClock(k,now);k->clockAt = now;
                    for (int i = 0;i < 6;i++) if ((c[i + 1] & 15) < 10 && c[i + 1] < 0xA0) k->clock[i] = c[i + 1];
                    break;
        case 0x1C:  _RunClock(k,now);_Send(k,0xFC);for (int i = 0;i < 6;i++) _Send(k,k->clock[i]);break;
        case 0x20:  k->skip = c[3];break;                                           // Its own code : not run
        case 0x21:  _Send(k,0xF6);_Send(k,0x20);for (int i = 0;i < 6;i++) _Send(k,0);break;
        default:    if (c[0] & 0x80) _SendStatus(k,c[0]);break;
    }
}

void IKBDCommand(IKBD *k,uint8_t d,int64_t now) {
    if (k->skip > 0) { k->skip--;return; }
    if (k->length == 0) {
        k->wanted = _Length(d);
        if (k->wanted < 0) return;
    }
    k->command[k->length++] = d;
    if (k->length <= k->wanted) return;
    const bool wasEmpty = k->in == k->out;
    k->length = 0;_Do(k,now);
    if (wasEmpty && k->in != k->out && k->readyAt < now + ANSWER_CYCLES) k->readyAt = now + ANSWER_CYCLES;
}

// *******************************************************************************************
//
//                                  Keys, mouse and joysticks
//
// *******************************************************************************************

void IKBDKey(IKBD *k,int scanCode,bool isDown) { if (_HasRoom(k,1)) _Send(k,scanCode | (isDown ? 0 : 0x80)); }

static int _Limit(int n,int low,int high) { return (n < low) ? low : (n > high) ? high : n; }

static void _Relative(IKBD *k) {
    while (abs(k->moveX) >= k->thresholdX || abs(k->moveY) >= k->thresholdY || k->buttons != k->lastButtons) {
        if (!_HasRoom(k,16)) return;                                                // They aren't being taken : it waits.
        const int x = _Limit(k->moveX,-127,127),y = _Limit(k->moveY,-127,127);
        _Send(k,0xF8 | k->buttons);_Send(k,x);_Send(k,k->upwards ? -y : y);
        k->moveX -= x;k->moveY -= y;k->lastButtons = k->buttons;
    }
}

/**
 * @brief      Absolute : it is only told when asked, or when a button changes if that was wanted.
 */
static void _Absolute(IKBD *k) {
    const int x = k->moveX / k->scaleX,y = k->moveY / k->scaleY;
    k->moveX -= x * k->scaleX;k->moveY -= y * k->scaleY;
    k->x = _Limit(k->x + x,0,k->maxX);k->y = _Limit(k->y + (k->upwards ? -y : y),0,k->maxY);
    const int down = k->buttons & ~k->lastButtons,up = k->lastButtons & ~k->buttons;
    k->edges |= ((down & 1) ? 1 : 0) | ((up & 1) ? 2 : 0) | ((down & 2) ? 4 : 0) | ((up & 2) ? 8 : 0);
    k->lastButtons = k->buttons;
    if ((down && (k->buttonAction & 1)) || (up && (k->buttonAction & 2))) _SendPosition(k);
}

static void _Cursor(IKBD *k) {
    static const uint8_t keys[4] = { 0x4B,0x4D,0x48,0x50 };                         // Left, right, up, down
    while (abs(k->moveX) >= k->stepX && _HasRoom(k,16)) {
        const int c = keys[k->moveX > 0];
        _Send(k,c);_Send(k,c | 0x80);k->moveX -= (k->moveX > 0) ? k->stepX : -k->stepX;
    }
    while (abs(k->moveY) >= k->stepY && _HasRoom(k,16)) {
        const int c = keys[2 + (k->moveY > 0)];
        _Send(k,c);_Send(k,c | 0x80);k->moveY -= (k->moveY > 0) ? k->stepY : -k->stepY;
    }
    const int changed = k->buttons ^ k->lastButtons;
    if (changed & 2) _Send(k,0x74 | ((k->buttons & 2) ? 0 : 0x80));
    if (changed & 1) _Send(k,0x75 | ((k->buttons & 1) ? 0 : 0x80));
    k->lastButtons = k->buttons;
}

//
//      The mouse's left button and port 0's fire are one wire, and so are its right button and port 1's. They are
//      the mouse's if it is on, and otherwise the joysticks'.
//
void IKBDMouse(IKBD *k,int x,int y,int buttons) {
    k->ownButtons = buttons;
    if (k->mouseOn) buttons |= ((k->stick[0] & 0x80) ? 2 : 0) | ((k->stick[1] & 0x80) ? 1 : 0);
    if (!k->mouseOn) { k->moveX = k->moveY = 0;k->buttons = k->lastButtons = buttons;return; }
    k->moveX += x;k->moveY += y;k->buttons = buttons;
    if (k->mouse == IKBD_ABSOLUTE || !(k->buttonAction & 4)) { }
    else if (buttons != k->lastButtons && _HasRoom(k,2)) {                          // The buttons are keys.
        const int changed = buttons ^ k->lastButtons;
        if (changed & 2) _Send(k,0x74 | ((buttons & 2) ? 0 : 0x80));
        if (changed & 1) _Send(k,0x75 | ((buttons & 1) ? 0 : 0x80));
        k->lastButtons = buttons;
    }
    if (k->mouse == IKBD_RELATIVE) _Relative(k); else if (k->mouse == IKBD_ABSOLUTE) _Absolute(k); else _Cursor(k);
}

void IKBDJoystick(IKBD *k,int n,uint8_t state) {
    if (!k->mouseOn && (k->ownButtons & (n ? 1 : 2))) state |= 0x80;
    k->stick[n] = state;
    if (!k->joysticksOn || k->joysticks != IKBD_EVENTS || state == k->lastStick[n] || !_HasRoom(k,2)) return;
    if (k->mouseOn && n == 0) return;                                               // The mouse is in it.
    if (k->mouseOn && ((state ^ k->lastStick[n]) & 0x7F) == 0) { k->lastStick[n] = state;return; } // Its fire is a mouse button.
    k->lastStick[n] = state;
    _Send(k,0xFE | n);_Send(k,k->mouseOn ? state & 0x7F : state);
}
