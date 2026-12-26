// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   Keys that aren't the ST's, the mouse, and the joysticks.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // Call it all the time
void INPRestart(bool isCold);                                                       // With the model's ROM, and what the menu says
int INPGetSTEPads(void);                                                            // The gamepads are STE joypads, not joysticks
void INPSetSTEPads(int on);
int INPGetFirstPort(void);                                                          // The first joystick's : 0 or 1 (games use 1), 2 both
void INPSetFirstPort(int n);
int INPGetMouseSpeed(void);                                                         // A percentage
void INPSetMouseSpeed(int n);
