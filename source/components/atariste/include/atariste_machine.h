// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_machine.h
//      Purpose :   The STE : its chips, its clock, and running it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "atariste_memory.h"
#include "roms_module.h"
#include "mfp_module.h"
#include "acia_module.h"
#include "ikbd_module.h"
#include "wd1772_module.h"
#include "ym2149_module.h"
#include "stesound_module.h"
#include "blitter_module.h"
#include "shifter_module.h"
#include "atariste_mega.h"

#define STE_CLOCK       (8021248)                                                   // Cycles a second
#define STE_MAX_SPEED   (16)
#define STE_NEVER       (INT64_MAX / 2)

typedef enum { MODEL_ST,MODEL_STE,MODEL_MEGA,STE_MODELS } STEMODEL;

typedef struct {
    MFP mfp;
    ACIA keyboard,midi;
    IKBD ikbd;
    FDC fdc;
    YM2149 ym;                                                                      // Only its registers. Its sound is in atariste_sound.c
    uint8_t ymSelected;
    STESOUND sound;
    BLITTER blitter;
    SHIFTER shifter;
    MEGASTE mega;                                                                   // If it is one
    uint16_t dmaMode;                                                               // $FF8606
    uint8_t dmaSectors;
    uint32_t dmaAddress;
    uint8_t dmaBuffer[16];
    int dmaCount,dmaBytes;                                                          // In that, and moved in this sector
    bool dmaError;
    bool frameWaiting,lineWaiting;                                                  // Interrupts : vertical blank, and horizontal
    uint16_t padSelect;                                                             // The STE's own joypads
    int64_t clock;                                                                  // Cycles, ever
    int64_t blitterNext,keyNext;
} STEMACHINE;
extern STEMACHINE ste;

typedef struct {
    uint64_t cycles,busy;                                                           // The CPU's, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} STESTATISTICS;

//      atariste_machine.c
bool STEInitialise(void);                                                           // Early, for its memory. false if there isn't enough
void STESetModel(STEMODEL model);                                                   // From the next reset, as are these
STEMODEL STEGetModel(void);
bool STEIsSTE(void);                                                                // The one that is running
void STESetMono(int on);
int STEGetMono(void);
void STEReset(bool isCold);
void STERunFrame(bool draw);
void STESetFastDisk(int on);
int STEGetFastDisk(void);
void STESetTurbo(int on);                                                           // The CPU as fast as it will go
int STEGetTurbo(void);
void STEAdjustTurbo(int taken,int most);
int STEGetTimes(void);                                                              // How much quicker it is now, x 16
uint8_t STEReadIO(uint32_t a);                                                       // $FF8000 up. From the CPU
void STEWriteIO(uint32_t a,uint8_t d);
void STEWriteIOWord(uint32_t a,uint16_t d);
uint16_t STEReadIOWord(uint32_t a);
int STEAcknowledge(int level);
void STEResetDevices(void);

//      atariste_run.c
bool STEUpdate(void);                                                               // Run a frame, if it is time. true if it did
void STESetSpeed(int times);                                                        // Times real speed, 0 for flat out
int STEGetSpeed(void);
void STEPause(bool on);
bool STEIsPaused(void);
void STERunFrames(uint32_t frames);                                                 // Run some, then pause
uint32_t STEFramesLeft(void);
void STEDrawNextFrame(void);
STESTATISTICS *STEGetStatistics(void);

//      atariste_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // All that was queued is drawn
bool VIDHasRoom(void);                                                              // Another frame can be drawn
void VIDFlush(void);                                                                // Wait for that
void VIDRedraw(void);                                                               // Draw lines that haven't changed too
void VIDStartFrame(bool draw);
void VIDLine(SHFLINE *l);                                                           // (It changes its number.)
void VIDSetBorders(int all);                                                        // 0 the picture large, 1 all of the borders
int VIDGetBorders(void);

//      atariste_sound.c
bool AUDInitialise(int sampleRate);
void AUDReset(int64_t now);
void AUDWriteYM(int reg,uint8_t d,int64_t now);
void AUDPlay(int left,int right,int64_t at);                                        // The STE's samples
void AUDTone(int64_t at);
void AUDAdvance(int64_t now);                                                       // The machine has got to here. Once a frame
void AUDFill(int16_t *stereo,int frames);                                           // (Core 1)

//      atariste_keyboard.c
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
void KEYSetJoystick(int port,uint8_t bits);                                         // 1 up, 2 down, 4 left, 8 right, 80 fire
void KEYHoldJoystick(int port,uint8_t bits);                                        // As well as those
void KEYSetMouse(int x,int y,int buttons);                                          // How far it has moved. 1 right, 2 left
int KEYGetKeysAreStick(void);                                                       // The cursor keys and Right Ctrl are joystick 1
void KEYSetKeysAreStick(int on);
//
//      The STE's joypads : a row of 4 bits for each that $FF9202 can choose, then the buttons.
//
enum {
    PAD_UP = 0x0001,PAD_DOWN = 0x0002,PAD_LEFT = 0x0004,PAD_RIGHT = 0x0008,
    PAD_STAR = 0x0010,PAD_7 = 0x0020,PAD_4 = 0x0040,PAD_1 = 0x0080,
    PAD_0 = 0x0100,PAD_8 = 0x0200,PAD_5 = 0x0400,PAD_2 = 0x0800,
    PAD_HASH = 0x1000,PAD_9 = 0x2000,PAD_6 = 0x4000,PAD_3 = 0x8000,
    PAD_PAUSE = 0x10000,PAD_A = 0x20000,PAD_B = 0x40000,PAD_C = 0x80000,PAD_OPTION = 0x100000
};
void KEYSetPad(int n,uint32_t bits);                                                // 0 or 1
void KEYHoldPad(int n,uint32_t bits);                                               // As well as those
uint16_t KEYReadPad(uint16_t select,bool buttons);                                  // $FF9202, or $FF9200

//      atariste_disk.c
#define DSK_DRIVES      (2)
#define DSK_HARD        (2)                                                         // DSKInsert() and DSKWhere() : the hard disk
bool DSKInsert(int drive,const char *path);                                         // An image, or a directory. "" for none
const char *DSKWhere(int drive);
void DSKUpdate(void);                                                               // Save what has been written. Now and then
void DSKSaveAll(void);
bool HDDInsert(const char *path);                                                   // The hard disk, from the next reset
const char *HDDWhere(void);
void HDDReset(void);
void HDDResetDevice(void);
void HDDUpdate(void);
void HDDSave(void);
uint16_t HDDReadCartridge(uint32_t a,bool isWord);                                  // Its driver, which TOS runs
bool DSKMakeProgram(const char *hostPath);                                          // Drive A : has this program (the PC's), to run by itself
