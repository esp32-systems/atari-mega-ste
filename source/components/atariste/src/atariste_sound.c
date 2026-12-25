// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_sound.c
//      Purpose :   The YM2149 and the STE's samples, made on core 1.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues each write to the YM2149, and each sample that the STE's DMA plays, with the cycle that it
//      was at. Core 1 makes the sound a little behind the machine, so each is done at its own time. That is what
//      makes digis, played with the volume registers, work.
//
//      The sound's clock and the machine's are not quite the same, so the cycles in each sample are changed by
//      up to 1 in 200 to stay the same time behind.
//

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "atariste_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (16384)                                                     // A power of 2
#define PLAY_BEHIND     (STE_CLOCK / 1000 * 36)                                     // Cycles. More than a frame and a block
#define PLAY_MOST       (STE_CLOCK / 1000 * 120)                                    // Any more, and miss some out
#define STEP_CYCLES     (YM_STEP_CLOCKS * 4)                                        // Its clock is a quarter of the CPU's.
#define YM_LEVEL        (15000.0f)
#define SAMPLE_LEVEL    (10000.0f / 128.0f)
#define BASS_HZ         (118.3f)                                                    // The turnovers, with the 8.2nF that
#define TREBLE_HZ       (8439.0f)                                                   // the STE has on the LMC1992

enum { EVENT_YM,EVENT_SAMPLE,EVENT_TONE,EVENT_TONE_ALONE,EVENT_RESET };             // (Alone : without the YM2149)
typedef struct { uint32_t time;uint8_t kind,a,b,c; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static bool lost = false;                                                           // The queue was full
static uint32_t machineTime = 0;                                                    // Which core 1 looks at

static YM2149 ym;                                                                   // Core 1's
static uint32_t cyclesPerSample,playTime = 0,playPart = 0,stepPart = 0;             // cyclesPerSample is x 65536
static float steady = 0.0f,sampleLeft = 0.0f,sampleRight = 0.0f;
static float gainLeft = 1.0f,gainRight = 1.0f,ymGain = 1.0f;

//
//      The bass and treble are each a filter of the first order : (as + b) / (cs + d), where s is 1 at the turnover. A
//      boost of g is (s + g) / (s + 1) for the bass, and (gs + 1) / (s + 1) for the treble. A cut is a boost of 1/g
//      upside down.
//
typedef struct { float now,before,out,lastIn[2],lastOut[2]; } SHELF;
static SHELF bass = { .now = 1.0f },treble = { .now = 1.0f };
static float bassAt,trebleAt;                                                       // Where s is 1, as the samples have it

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    cyclesPerSample = (uint32_t)(65536.0 * STE_CLOCK / sampleRate + 0.5);
    bassAt = tanf(3.14159f * BASS_HZ / sampleRate);trebleAt = tanf(3.14159f * TREBLE_HZ / sampleRate);
    YMReset(&ym);
    return events != NULL;
}

static void KEEPINRAM(_Put)(int kind,int a,int b,int c,int64_t now) {
    if (events == NULL) return;
    if (in - GET(out) >= EVENTS) { SET(lost,true);return; }
    events[in % EVENTS] = (EVENT){ (uint32_t)now,kind,a,b,c };
    SET(in,in + 1);
}

void AUDReset(int64_t now) { _Put(EVENT_RESET,0,0,0,now);SET(machineTime,(uint32_t)now); }
void AUDWriteYM(int reg,uint8_t d,int64_t now) { _Put(EVENT_YM,reg,d,0,now); }
void AUDPlay(int left,int right,int64_t at) { _Put(EVENT_SAMPLE,(uint8_t)left,(uint8_t)right,0,at); }
void AUDTone(int64_t at) {
    const STETONE *t = &ste.sound.tone;
    _Put((t->mix == 1) ? EVENT_TONE : EVENT_TONE_ALONE,t->master,t->left,t->right,at);
    _Put(EVENT_TONE,255,t->bass,t->treble,at);
}
void AUDAdvance(int64_t now) { SET(machineTime,(uint32_t)now); }

// *******************************************************************************************
//
//                                      Core 1 : the sound
//
// *******************************************************************************************

static float _Decibels(int n) { return powf(10.0f,(float)n * 0.05f); }

static void _SetShelf(SHELF *f,float at,float a,float b,float c,float d) {
    b *= at;d *= at;
    f->now = (a + b) / (c + d);f->before = (b - a) / (c + d);f->out = (d - c) / (c + d);
}

static inline float _Shelf(SHELF *f,float x,int side) {
    const float y = x * f->now + f->lastIn[side] * f->before - f->lastOut[side] * f->out;
    f->lastIn[side] = x;f->lastOut[side] = y;
    return y;
}

static void _SetTone(int kind,int a,int b,int c) {
    if (a == 255) {                                                                 // Bass and treble : 2dB each, 6 is flat
        const float g = _Decibels(abs(b - 6) * 2),h = _Decibels(abs(c - 6) * 2);
        if (b >= 6) _SetShelf(&bass,bassAt,1,g,1,1); else _SetShelf(&bass,bassAt,1,1,1,g);
        if (c >= 6) _SetShelf(&treble,trebleAt,h,1,1,1); else _SetShelf(&treble,trebleAt,1,1,h,1);
        return;
    }
    gainLeft = _Decibels((a - 40 + b - 20) * 2);gainRight = _Decibels((a - 40 + c - 20) * 2);
    ymGain = (kind == EVENT_TONE) ? 1.0f : 0.0f;
}

static void _Apply(const EVENT *e) {
    switch (e->kind) {
        case EVENT_YM:      YMWrite(&ym,e->a,e->b);break;
        case EVENT_SAMPLE:  sampleLeft = (int8_t)e->a * SAMPLE_LEVEL;sampleRight = (int8_t)e->b * SAMPLE_LEVEL;break;
        case EVENT_RESET:   YMReset(&ym);sampleLeft = sampleRight = 0.0f;break;
        default:            _SetTone(e->kind,e->a,e->b,e->c);break;
    }
}

/**
 * @brief      Do the events up to a time.
 */
static inline void _Events(uint32_t until) {
    while (out != GET(in) && (int32_t)(events[out % EVENTS].time - until) <= 0) {
        _Apply(&events[out % EVENTS]);
        SET(out,out + 1);
    }
}

static inline int16_t _Tone(float x,int side) {
    x = _Shelf(&treble,_Shelf(&bass,x,side),side);
    return (x > 32767.0f) ? 32767 : (x < -32768.0f) ? -32768 : (int16_t)x;
}

static void _Make(int16_t *stereo,int frames,uint32_t step,uint32_t until) {
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t cycles = playPart >> 16;
        playPart &= 0xFFFF;
        if ((int32_t)(until - playTime) > (int32_t)cycles) playTime += cycles;      // (Stopped : the same sound goes on.)
        _Events(playTime);
        stepPart += cycles;
        const float y = YMRun(&ym,stepPart / STEP_CYCLES) * YM_LEVEL * ymGain;
        stepPart %= STEP_CYCLES;
        steady += (y - steady) * 0.0005f;                                           // Nothing below about 4Hz
        *stereo++ = _Tone((y - steady + sampleLeft) * gainLeft,0);
        *stereo++ = _Tone((y - steady + sampleRight) * gainRight,1);
    }
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = PLAY_BEHIND;
    const uint32_t now = GET(machineTime);
    int32_t behind = (int32_t)(now - playTime);
    if (GET(lost)) {                                                                // Start again, from what was written.
        SET(lost,false);
        SET(out,GET(in));
        for (int r = 0;r < 13;r++) YMWrite(&ym,r,ste.ym.reg[r]);                    // (13 would start its envelope again.)
        const STETONE t = ste.sound.tone;
        _SetTone((t.mix == 1) ? EVENT_TONE : EVENT_TONE_ALONE,t.master,t.left,t.right);
        _SetTone(EVENT_TONE,255,t.bass,t.treble);
    }
    if (behind > PLAY_MOST || behind < 0) {                                         // Faster than real, or restarted
        playTime = now - PLAY_BEHIND;
        _Events(playTime);
        behind = PLAY_BEHIND;average = PLAY_BEHIND;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - PLAY_BEHIND) * (0.005f / (PLAY_BEHIND / 2));
    change = (change > 0.005f) ? 0.005f : (change < -0.005f) ? -0.005f : change;
    _Make(stereo,frames,(uint32_t)((float)cyclesPerSample * (1.0f + change)),now);
}
