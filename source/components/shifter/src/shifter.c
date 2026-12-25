// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      shifter.c
//      Purpose :   The GLUE and SHIFTER : when lines and frames are, and the picture.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A line is 512 cycles at 50Hz, 508 at 60Hz, and 224 on a mono monitor. The GLUE looks at the frequency and
//      resolution only at certain cycles in it, and turns the picture on or off if they are right then. So a
//      program that changes them just as it looks makes it miss, and the border goes. Those cycles are the
//      stages here : each is done when the time gets past it, with the registers as they are then. Nothing is
//      done specially for any kind of border.
//
//          STAGE_HIGH_ON       A mono line starts (so 26 more bytes in colour, if it is left again)
//          STAGE_60_ON         60Hz's starts. Then its length is decided
//          STAGE_50_ON         50Hz's
//          STAGE_HIGH_OFF      A mono line ends
//          STAGE_60_OFF        60Hz's
//          STAGE_50_OFF        50Hz's
//          STAGE_ALL_OFF       Any line's, if it was missed (44 more bytes)
//          STAGE_VERTICAL      Is the next line the first with a picture, or the first without ?
//          STAGE_END           The horizontal blank
//
//      The words that a line shows are copied when it stops fetching, and each change of colour is kept
//      with its cycle.
//

#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "common_module.h"
#include "shifter_module.h"

#define NEVER           (10000)                                                     // In cycles of a line

enum { STAGE_HIGH_ON,STAGE_60_ON,STAGE_LENGTH,STAGE_50_ON,STAGE_FRAME,STAGE_HIGH_OFF,STAGE_60_OFF,STAGE_50_OFF,STAGE_ALL_OFF,
       STAGE_VERTICAL,STAGE_END };

static const int16_t stagesST[] =  { 4,52,54,56,64,164,372,376,460 };
static const int16_t stagesSTE[] = { 4,36,37,40,68,164,372,376,460 };               // It starts fetching sooner, in case it scrolls.

#define PULSE_AFTER     (24)                                                        // Timer B's, after the end
#define COUNTER_BEHIND  (8)                                                         // The address read is what it was then
#define WIDE_WITHIN     (40)                                                        // From a scroll in $FF8265 to 0 in $FF8264
#define FETCH_AGAIN     (3)                                                         // Lines before the end that the address is set

static bool _Is50(const SHIFTER *s) { return (s->sync & 2) != 0; }
static bool _IsHigh(const SHIFTER *s) { return (s->resolution & 2) != 0; }
int SHFFrequency(const SHIFTER *s) { return _IsHigh(s) ? 71 : _Is50(s) ? 50 : 60; }

/**
 * @return     The cycle in the line that a stage is at.
 */
static inline __attribute__((always_inline)) int _StageAt(const SHIFTER *s,int stage) {
    if (stage == STAGE_END) return s->length;
    if (stage == STAGE_VERTICAL) return s->length - (s->isSTE ? 12 : 10);
    return s->isSTE ? stagesSTE[stage] : stagesST[stage];
}

static void _StartLine(SHIFTER *s) {
    SHFLINE *l = s->now;
    s->stage = STAGE_HIGH_ON;s->start = s->end = -1;s->pulseAt = -1;
    s->length = _IsHigh(s) ? 224 : _Is50(s) ? 512 : 508;
    l->line = s->line;l->start = SHF_START;l->bytes = 0;l->changes = 0;l->width = 0;
    l->mode = s->resolution;l->scroll = 0;l->height = s->isMono;
    memcpy(l->colour,s->palette,sizeof(l->colour));
}

static uint32_t spread[256][2];                                                     // A byte of a plane : 1 in each pixel that it has
static uint8_t level[2][16];                                                        // Of a colour's three : the ST's, the STE's

static void _MakeTables(void);

void SHFReset(SHIFTER *s,int64_t now) {
    if (level[1][15] == 0) _MakeTables();
    s->sync = 0;s->resolution = s->isMono ? SHF_HIGH : SHF_LOW;
    s->base = s->address = 0;s->offset = s->scroll = s->noPrefetch = 0;s->isWide = false;s->scrolledAt = now - WIDE_WITHIN - 1;
    s->line = 0;s->lineStart = now;s->isOn = false;
    s->lines = s->inFrame = s->isMono ? 501 : 263;
    memset(s->palette,0,sizeof(s->palette));
    _StartLine(s);
}

int SHFLineCycle(const SHIFTER *s,int64_t now) { return (int)(now - s->lineStart); }

/**
 * @brief      The line has stopped fetching : copy what it had, and work out where the next starts.
 */
static void KEEPINRAM(_Fetched)(SHIFTER *s,int cycle) {
    s->end = cycle;
    s->pulseAt = cycle + PULSE_AFTER;
    SHFLINE *l = s->now;
    int bytes = (cycle - s->start) / 2;
    l->start = s->start;l->width = cycle - s->start;
    l->scroll = s->isSTE ? s->scroll : 0;
    if (s->isWide) { l->start -= 16;l->width += 16; }
    if ((l->scroll != 0 && !s->noPrefetch) || s->isWide) bytes += (s->resolution == SHF_LOW) ? 8 : (s->resolution == SHF_MEDIUM) ? 4 : 2;
    if (l->scroll != 0 && s->noPrefetch) { l->start += 16;l->width -= 16; }         // (It shows nothing until it has some.)
    bytes &= ~1;
    if (bytes > SHF_BYTES) bytes = SHF_BYTES;
    l->bytes = bytes;
    const uint32_t from = s->address & s->ramMask & ~1;
    if (from + bytes <= s->ramMask) memcpy(l->data,s->ram + from,bytes);
    else for (int i = 0;i < bytes;i += 2) l->data[i / 2] = *(const uint16_t *)(s->ram + ((from + i) & s->ramMask));
    s->address = (s->address + bytes + (s->isSTE ? s->offset * 2 : 0)) & 0xFFFFFE;
}

static void KEEPINRAM(_Stage)(SHIFTER *s,int at) {
    const bool isShowing = s->start >= 0 && s->end < 0;
    switch (s->stage++) {
        case STAGE_HIGH_ON:
            if (s->isOn && _IsHigh(s)) s->start = at;
            break;
        case STAGE_60_ON:
            if (s->isOn && s->start < 0 && !_IsHigh(s) && !_Is50(s)) s->start = 52;
            break;
        case STAGE_LENGTH:
            s->length = _IsHigh(s) ? 224 : _Is50(s) ? 512 : 508;
            break;
        case STAGE_50_ON:
            if (s->isOn && s->start < 0 && !_IsHigh(s) && _Is50(s)) s->start = SHF_START;
            break;
        case STAGE_FRAME:
            if (s->line == 0) {
                s->inFrame = _IsHigh(s) ? 501 : _Is50(s) ? 313 : 263;               // (Not at its end : a program may have the
                s->frames++;                                                        // other frequency then, for the border.)
                s->frameEnded(s->lineStart + at);
            }
            break;
        case STAGE_HIGH_OFF:
            if (isShowing && _IsHigh(s)) _Fetched(s,at);
            if (s->length == 224) s->stage = STAGE_VERTICAL;
            break;
        case STAGE_60_OFF:
            if (isShowing && !_IsHigh(s) && !_Is50(s)) _Fetched(s,at);
            break;
        case STAGE_50_OFF:
            if (isShowing && !_IsHigh(s) && _Is50(s)) _Fetched(s,at);
            break;
        case STAGE_ALL_OFF:
            if (isShowing) _Fetched(s,at + 4);
            break;
        case STAGE_VERTICAL: {
            const bool is50 = !_IsHigh(s) && _Is50(s);
            const int first = is50 ? 63 : 34,last = _IsHigh(s) ? 434 : is50 ? 263 : 234;
            if (s->line + 1 == first) s->isOn = true;
            if (s->line + 1 == last) s->isOn = false;
            if (s->line + 1 == (is50 ? 310 : _IsHigh(s) ? 501 : 260)) s->isOn = false; // It never goes on into the blank.
            break;
        }
        case STAGE_END: {
            s->lineStart += s->length;
            s->lineEnded(s->lineStart);
            if (++s->line >= s->inFrame) { s->lines = s->line;s->line = 0;s->isOn = false; }
            if (s->line == s->inFrame - FETCH_AGAIN) s->address = s->base;
            _StartLine(s);
            break;
        }
    }
}

void KEEPINRAM(SHFRun)(SHIFTER *s,int64_t now) {
    while (true) {
        int at = _StageAt(s,s->stage);
        const bool isPulse = s->pulseAt >= 0 && s->pulseAt <= at;
        if (isPulse) at = s->pulseAt;
        if (s->lineStart + at >= now) return;
        if (isPulse) { s->pulseAt = -1;s->displayEnded(); } else _Stage(s,at);
    }
}

/**
 * @brief      When it will next do something that the rest of the machine sees.
 */
int64_t KEEPINRAM(SHFNext)(const SHIFTER *s) {
    int next = s->length;
    if (s->line == 0 && s->stage <= STAGE_FRAME) next = _StageAt(s,STAGE_FRAME);
    if (s->pulseAt >= 0) next = s->pulseAt;
    else if (s->isOn && s->end < 0 && s->stage < STAGE_VERTICAL) {                  // It has to be there when the line is fetched.
        const int off = _StageAt(s,_IsHigh(s) ? STAGE_HIGH_OFF : _Is50(s) ? STAGE_50_OFF : STAGE_60_OFF);
        const int now = _StageAt(s,s->stage);
        if (off >= now) next = off; else if (_StageAt(s,STAGE_ALL_OFF) >= now) next = _StageAt(s,STAGE_ALL_OFF);
    }
    return s->lineStart + next + 1;
}

// *******************************************************************************************
//
//                                         Registers
//
// *******************************************************************************************

static void _Change(SHIFTER *s,int index,uint16_t value,int64_t now) {
    SHFLINE *l = s->now;
    if (l->changes < SHF_CHANGES) l->change[l->changes++] = (SHFCHANGE){ .cycle = SHFLineCycle(s,now),.colour = value,.index = index };
}

/**
 * @return     Where it is fetching from now.
 */
static uint32_t _Address(const SHIFTER *s,int64_t now) {
    if (s->start < 0 || s->end >= 0) return s->address;
    int cycles = SHFLineCycle(s,now) - s->start - COUNTER_BEHIND;
    if (s->isSTE && ((s->scroll != 0 && !s->noPrefetch) || s->isWide)) cycles += 16;                 // It started sooner.
    return (cycles <= 0) ? s->address : s->address + ((cycles / 2) & ~1);
}

uint8_t SHFRead(SHIFTER *s,int reg,int64_t now) {
    SHFRun(s,now);
    if (reg >= 0x40 && reg < 0x60) {
        const uint16_t c = s->palette[(reg - 0x40) >> 1];
        return (reg & 1) ? c : c >> 8;
    }
    switch (reg) {
        case 0x01:  return s->base >> 16;
        case 0x03:  return s->base >> 8;
        case 0x05:  return _Address(s,now) >> 16;
        case 0x07:  return _Address(s,now) >> 8;
        case 0x09:  return _Address(s,now);
        case 0x0A:  return s->sync | 0xFC;
        case 0x0D:  return s->isSTE ? s->base : 0;
        case 0x0F:  return s->isSTE ? s->offset : 0;
        case 0x60:  return s->resolution | (s->isSTE ? 0 : 0xFC);
        case 0x64: case 0x65: return s->isSTE ? s->scroll : 0;
    }
    return s->isSTE ? 0 : 0xFF;
}

void KEEPINRAM(SHFWriteColour)(SHIFTER *s,int n,uint16_t colour,int64_t now) {
    SHFRun(s,now);
    colour &= s->isSTE ? 0xFFF : 0x777;
    if (s->palette[n] == colour) return;
    s->palette[n] = colour;
    _Change(s,n,colour,now);
}

void SHFWrite(SHIFTER *s,int reg,uint8_t d,int64_t now) {
    SHFRun(s,now);
    if (reg >= 0x40 && reg < 0x60) { SHFWriteColour(s,(reg - 0x40) >> 1,d | (d << 8),now);return; } // (A byte goes to both halves.)
    switch (reg) {
        case 0x01:  s->base = (s->base & 0x00FFFF) | ((d & 0x3F) << 16);if (s->isSTE) s->base &= 0xFFFF00;break;
        case 0x03:  s->base = (s->base & 0xFF00FF) | (d << 8);if (s->isSTE) s->base &= 0xFFFF00;break;
        case 0x0D:  if (s->isSTE) s->base = (s->base & 0xFFFF00) | (d & 0xFE);break;
        case 0x05: case 0x07: case 0x09: {
            if (!s->isSTE) break;
            const int shift = 16 - (reg - 5) * 4;
            const uint32_t at = _Address(s,now),wanted = ((at & ~(0xFFu << shift)) | (d << shift)) & 0x3FFFFE;
            s->address = (s->address + wanted - at) & 0xFFFFFE;
            break;
        }
        case 0x0A:  s->sync = d & 3;break;
        case 0x0F:  if (s->isSTE) s->offset = d;break;
        case 0x60:
            d &= 3;if (d == 3) d = 2;
            if (d == s->resolution) break;
            s->resolution = d;
            _Change(s,SHF_MODE,d,now);
            break;
        case 0x64: case 0x65:
            if (!s->isSTE) break;
            s->scroll = d & 15;s->noPrefetch = reg == 0x64;
            s->isWide = reg == 0x64 && s->scroll == 0 && now - s->scrolledAt <= WIDE_WITHIN; // It goes on starting sooner.
            if (reg == 0x65) s->scrolledAt = (s->scroll != 0) ? now : now - WIDE_WITHIN - 1;
            break;
    }
}

// *******************************************************************************************
//
//                                          Drawing
//
// *******************************************************************************************

int SHFLineSize(const SHFLINE *l) { return offsetof(SHFLINE,change) + l->changes * sizeof(l->change[0]); }

static void _MakeTables(void) {
    for (int n = 0;n < 256;n++) for (int x = 0;x < 8;x++) if (n & (0x80 >> x)) spread[n][x / 4] |= 1u << (x % 4 * 8);
    for (int n = 0;n < 16;n++) {
        level[0][n] = ((n & 7) * 255 + 3) / 7;
        level[1][n] = (((n << 1) & 14) | (n >> 3)) * 17;                            // The STE's lowest bit is the top one of its four.
    }
}

/**
 * @brief      A colour, as $RRGGBB.
 */
static inline uint32_t _RGB(uint16_t c,bool isSTE) {
    const uint8_t *l = level[isSTE];
    return ((uint32_t)l[(c >> 8) & 15] << 16) | (l[(c >> 4) & 15] << 8) | l[c & 15];
}

/**
 * @brief      Turn the planes into a byte for each pixel.
 */
static int KEEPINRAM(_Unpack)(const SHFLINE *l,int mode,uint32_t *to) {
    const uint16_t *w = l->data;
    const int words = l->bytes / 2,planes = (mode == SHF_LOW) ? 4 : (mode == SHF_MEDIUM) ? 2 : 1;
    int count = 0;
    for (int i = 0;i + planes <= words;i += planes,w += planes,to += 4,count += 16) {
        uint32_t a = 0,b = 0,c = 0,d = 0;                                           // Four pixels each
        for (int p = planes - 1;p >= 0;p--) {
            const uint32_t *high = spread[w[p] >> 8],*low = spread[w[p] & 0xFF];
            a = (a << 1) | high[0];b = (b << 1) | high[1];c = (c << 1) | low[0];d = (d << 1) | low[1];
        }
        to[0] = a;to[1] = b;to[2] = c;to[3] = d;
    }
    return count;
}

#define COLOUR_DELAY    (-24)                                                       // From a colour being written to it being seen, as
                                                                                    // the pixels are drawn 28 cycles sooner than they were

/**
 * @brief      Draw a line, or part of it.
 *
 * @param[in]  l       The line
 * @param      to      The pixels, two for each cycle : a low resolution one is both
 * @param[in]  from    The cycle to start from
 * @param[in]  cycles  How many
 * @param[in]  isSTE   Whose colours
 */
void KEEPINRAM(SHFDraw)(const SHFLINE *l,uint32_t *to,int from,int cycles,bool isSTE) {
    static uint32_t unpacked[(SHF_BYTES * 8 + 64) / 4];
    const uint8_t *pixels = (const uint8_t *)unpacked;
    uint32_t rgb[16];
    int mode = l->mode;
    for (int i = 0;i < l->changes;i++) if (l->change[i].index == SHF_MODE && l->change[i].cycle <= SHF_START + 16) mode = l->change[i].colour;
    if (l->height) {                                                                // Mono : colour 0 says which way round it is.
        const uint32_t ink = (l->colour[0] & 1) ? 0 : 0xFFFFFF;
        const int count = (l->bytes > 0) ? _Unpack(l,SHF_HIGH,unpacked) : 0;
        const int first = (l->start - from) * 4;                                    // (Four pixels a cycle.)
        for (int x = 0;x < cycles * 4;x++) {
            const int n = x - first + l->scroll;
            to[x] = (x < first || n >= count || n < 0) ? 0 : pixels[n] ? ink : ink ^ 0xFFFFFF;
        }
        return;
    }
    for (int i = 0;i < 16;i++) rgb[i] = _RGB(l->colour[i],isSTE);
    const int count = (l->bytes > 0) ? _Unpack(l,mode,unpacked) : 0;
    const int scale = (mode == SHF_LOW) ? 1 : 2;                                    // Pixels a cycle
    const int start = l->start,after = l->start + l->width;
    int change = 0,cycle = from;
    const int end = from + cycles;
    while (cycle < end) {
        while (change < l->changes && l->change[change].cycle + COLOUR_DELAY <= cycle) {
            const SHFCHANGE *c = &l->change[change++];
            if (c->index != SHF_MODE) rgb[c->index] = _RGB(c->colour,isSTE);
        }
        int stop = end;
        if (change < l->changes && l->change[change].cycle + COLOUR_DELAY < stop) stop = l->change[change].cycle + COLOUR_DELAY;
        int last = start + (count - l->scroll) / scale;
        if (last > after) last = after;
        for (;cycle < stop && cycle < start;cycle++) { *to++ = rgb[0];*to++ = rgb[0]; }
        if (scale == 1) {
            const uint8_t *p = pixels + (cycle - start) + l->scroll;
            for (;cycle < stop && cycle < last;cycle++) { const uint32_t c = rgb[*p++];*to++ = c;*to++ = c; }
        } else {
            const uint8_t *p = pixels + (cycle - start) * 2 + l->scroll;
            for (;cycle < stop && cycle < last;cycle++) { *to++ = rgb[*p++];*to++ = rgb[*p++]; }
        }
        for (;cycle < stop;cycle++) { *to++ = rgb[0];*to++ = rgb[0]; }
    }
}
