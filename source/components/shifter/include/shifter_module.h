// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      shifter_module.h
//      Purpose :   The GLUE and SHIFTER : when lines and frames are, and the picture.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define SHF_BYTES       (264)                                                       // The most that a line can fetch
#define SHF_CHANGES     (100)                                                       // and changes in one

#define SHF_LOW         (0)
#define SHF_MEDIUM      (1)
#define SHF_HIGH        (2)
#define SHF_MODE        (16)                                                        // A change of resolution, not of a colour

#define SHF_START       (56)                                                        // Where a 50Hz line's picture starts, in cycles

//
//      All that is needed to draw a line, so that it can be drawn later, on the other core.
//
typedef struct {
    uint16_t cycle;                                                                 // When, in the line
    uint16_t colour;                                                                // or SHF_MODE's resolution
    uint8_t index;                                                                  // 0-15, or SHF_MODE
} SHFCHANGE;

typedef struct {
    int16_t line;                                                                   // From the vertical blank
    int16_t start,bytes;                                                            // The cycle it starts at. No bytes : it is all border
    uint8_t mode,scroll;                                                            // The resolution as it starts. Pixels to miss
    int16_t width;                                                                  // Cycles of picture : less than its data, when it scrolls
    uint8_t height;                                                                 // 0 a colour monitor, 1 a mono one
    int16_t changes;
    uint16_t colour[16];                                                            // The palette as the line starts
    SHFCHANGE change[SHF_CHANGES];
    uint16_t data[SHF_BYTES / 2];
} SHFLINE;

typedef struct {
    const uint8_t *ram;                                                             // Words, as this processor has them
    uint32_t ramMask;
    bool isSTE,isMono;                                                              // isMono : what monitor there is
    uint8_t sync,resolution;                                                        // $FF820A and $FF8260
    uint16_t palette[16];
    uint32_t base,address;                                                          // The next frame's, and where it has got to
    uint8_t offset,scroll,noPrefetch;                                               // The STE's
    bool isWide;                                                                    // STE : every line has 16 more pixels, on its left
    int64_t scrolledAt;                                                             // When $FF8265 was last given a scroll
    int line,length,stage;                                                          // In the frame, cycles in it, and where in that
    int64_t lineStart;
    int start,end;                                                                  // Of what is fetched, in cycles. -1 not yet
    bool isOn;                                                                      // It is a line with a picture
    int pulseAt;                                                                    // For timer B, or -1
    uint32_t frames;                                                                // Ever
    int lines;                                                                      // In the last one
    int inFrame;                                                                    // How many this one will have, decided as it starts
    SHFLINE *now;                                                                   // The machine sets these.
    void (*lineEnded)(int64_t at);                                                  // The horizontal blank. now is complete
    void (*frameEnded)(int64_t at);                                                 // The vertical blank
    void (*displayEnded)(void);                                                     // For timer B
} SHIFTER;

void SHFReset(SHIFTER *s,int64_t now);
void SHFRun(SHIFTER *s,int64_t now);
int64_t SHFNext(const SHIFTER *s);
uint8_t SHFRead(SHIFTER *s,int reg,int64_t now);                                    // 0 to 0x7F, from $FF8200
void SHFWrite(SHIFTER *s,int reg,uint8_t d,int64_t now);
void SHFWriteColour(SHIFTER *s,int n,uint16_t colour,int64_t now);
int SHFLineCycle(const SHIFTER *s,int64_t now);
int SHFFrequency(const SHIFTER *s);                                                 // 50, 60, or 71

int SHFLineSize(const SHFLINE *l);                                                  // Of all but the data, which is SHFLINE.bytes
void SHFDraw(const SHFLINE *l,uint32_t *to,int from,int cycles,bool isSTE);         // Two pixels a cycle, $RRGGBB
