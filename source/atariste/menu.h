// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      menu.h
//      Purpose :   The menu, its settings, and the ROMs.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

bool MENKey(uint8_t code);                                                          // One has gone down : true if it is the menu's
bool MENUpdate(void);                                                               // Call it all the time : true if it is open

//      settings.c
void SETLoad(void);                                                                 // Before the command line's options
bool SETSave(void);
void SETReadDisplay(void);                                                          // The board's display, 50Hz or 60Hz
int SETGetDisplay(void);
bool SETIsTrying(void);
void SETKeepDisplay(void);
bool SETTryDisplay(void);
int SETGetVolume(void);
void SETSetVolume(int percent);

//      roms.c
#define ROM_NAME        (64)
bool TOSStart(void);                                                                // Wait for there to be one. false : there is no hope
bool TOSUse(void);                                                                  // The one for this model, for a reset
void TOSSetWanted(int model,const char *name);                                      // "" the best there is
const char *TOSGetWanted(int model);
const char *TOSGetName(void);                                                       // What is being used
void TOSNextWanted(int model,int direction);                                        // The next that there is
