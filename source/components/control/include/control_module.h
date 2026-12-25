// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control_module.h
//      Purpose :   Control of the Atari STE from the PC, over the serial link, interface.
//      Date :      11th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "common_module.h"

void CTLUpdate(void);                                                               // Do any commands that have come.
void CTLSetWaiting(bool on);                                                        // There is no machine yet : only files, and pictures
void CTLSetReset(void (*reset)(bool isCold));                                        // What RESET does, if not STEReset()
