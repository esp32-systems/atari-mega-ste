// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      mfp_module.h
//      Purpose :   MC68901 : the timers, and the interrupts.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

//
//      The interrupts, lowest first.
//
enum { MFP_BUSY,MFP_DCD,MFP_CTS,MFP_BLITTER,MFP_TIMER_D,MFP_TIMER_C,MFP_ACIA,MFP_DISK,MFP_TIMER_B,
       MFP_SEND_ERROR,MFP_SEND_EMPTY,MFP_RECEIVE_ERROR,MFP_RECEIVE_FULL,MFP_TIMER_A,MFP_RING,MFP_MONO };

typedef struct {
    uint8_t control,reload;                                                         // 0 stopped, 1-7 a divider, 8 counts pulses
    int count;                                                                      // When it isn't on a divider
    int64_t end;                                                                    // When it next gets to 0, in units (mfp.c)
} MFPTIMER;

typedef struct {
    uint8_t output,edge,direction,input;                                            // The 8 pins
    uint16_t enabled,pending,service,mask;                                          // A bit for each interrupt
    uint8_t vector;
    int64_t next,due;                                                               // When a timer will interrupt, and when any gets to 0, in cycles
    MFPTIMER timer[4];                                                              // A to D
    uint8_t serial[5];                                                              // SCR, UCR, RSR, TSR, UDR
} MFP;

void MFPReset(MFP *m);
uint8_t MFPRead(MFP *m,int reg,int64_t now);                                        // Registers 0 to 23
void MFPWrite(MFP *m,int reg,uint8_t d,int64_t now);
static inline int64_t MFPNext(const MFP *m) { return m->next; }                     // When a timer will next interrupt, in cycles
void MFPRun(MFP *m,int64_t now);
void MFPSetInput(MFP *m,int pin,bool high);
void MFPPulse(MFP *m,int timer);                                                    // For one that counts them : 0 A, 1 B
bool MFPInterrupt(const MFP *m);                                                    // It is asking for one
int MFPAcknowledge(MFP *m);                                                         // The CPU has taken it : the vector
