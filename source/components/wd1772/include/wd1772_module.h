// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      wd1772_module.h
//      Purpose :   WD1772 : the disk controller, with two drives.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define FDC_DRIVES      (2)
#define FDC_SECTOR      (512)
#define FDC_MAX_TRACK   (86)

typedef struct {                                                                    // A disk : NULL data for none
    uint8_t *data;                                                                  // Its sectors, in order : track, side, sector
    int tracks,sides,sectors;
    bool isProtected;
    bool changed;                                                                   // It has been written to
    int64_t inserted;                                                               // When : the ROM has to see it change
} FDCDISK;

typedef struct {
    FDCDISK disk[FDC_DRIVES];
    int drive,side;                                                                 // Which is selected. -1 no drive
    int head[FDC_DRIVES];                                                           // The track each is at
    uint8_t status,command,track,sector,data;
    bool interrupt,isFast;                                                          // Fast : it hardly waits for the disk
    int stage,direction,left,at,count;                                              // Where the command has got to
    uint8_t *from;                                                                  // The bytes it is moving
    uint8_t *buffer;                                                                // A whole track
    int64_t next,motorOff;                                                          // When the next stage is
    int64_t indexAt;                                                                // When the index is next to interrupt, if it is
    bool motor;
    bool (*transfer)(uint8_t *data,int count,bool toDisk);                          // DMA. false if it wasn't ready
} FDC;

bool FDCInitialise(FDC *f);                                                         // false if there is no memory
void FDCReset(FDC *f);
uint8_t FDCRead(FDC *f,int reg,int64_t now);                                        // 0 status, 1 track, 2 sector, 3 data
void FDCWrite(FDC *f,int reg,uint8_t d,int64_t now);
void FDCSelect(FDC *f,int drive,int side);
int64_t FDCNext(const FDC *f);
void FDCRun(FDC *f,int64_t now);
bool FDCIsBusy(const FDC *f);
