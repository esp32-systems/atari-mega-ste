// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ikbd_module.h
//      Purpose :   The keyboard's processor : keys, mouse, joysticks and a clock.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define IKBD_QUEUE      (256)                                                       // Bytes, a power of 2

enum { IKBD_RELATIVE,IKBD_ABSOLUTE,IKBD_CURSOR };                                   // How the mouse is reported
enum { IKBD_EVENTS,IKBD_ASKED,IKBD_MONITOR,IKBD_KEYS };                             // and the joysticks

typedef struct {
    uint8_t queue[IKBD_QUEUE];
    uint32_t in,out;
    int64_t readyAt;                                                                // After a reset, or a question
    uint8_t command[8];                                                             // Coming in
    int length,wanted,skip;                                                         // How much, and to ignore
    int mouse,joysticks;                                                            // What they do
    bool mouseOn,joysticksOn,paused,upwards;                                        // (upwards : y is 0 at the bottom)
    int moveX,moveY;                                                                // Not yet reported
    int x,y,maxX,maxY,scaleX,scaleY,thresholdX,thresholdY,stepX,stepY;
    int buttons,lastButtons,buttonAction,edges;                                     // 1 right, 2 left. Edges are since asked
    int ownButtons;                                                                 // The mouse's own, without the joysticks' fire
    uint8_t stick[2],lastStick[2];                                                  // 1 up, 2 down, 4 left, 8 right, 80 fire
    uint8_t clock[6];                                                               // Year to second, in BCD
    int64_t clockAt;
    int second;                                                                     // Cycles
} IKBD;

void IKBDReset(IKBD *k,int64_t now);
void IKBDSetClock(IKBD *k,const uint8_t *bcd,int second,int64_t now);               // Cycles in a second
void IKBDCommand(IKBD *k,uint8_t d,int64_t now);                                    // A byte from the ST
int IKBDTake(IKBD *k,int64_t now);                                                  // The next for it, or -1
void IKBDKey(IKBD *k,int scanCode,bool isDown);
void IKBDMouse(IKBD *k,int x,int y,int buttons);                                    // How far it moved. 1 right, 2 left
void IKBDJoystick(IKBD *k,int n,uint8_t state);                                     // As stick[]
