// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_run.c
//      Purpose :   Running the STE in real time, or faster.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include "storage_module.h"
#include "common_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "atariste_machine.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on
#define LATE_US         (40000)                                                     // and when late, this often

static int speed = 1;
static bool paused = false,drawNext = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0;                                                      // The next is due when real time since this
static int64_t startClock = 0;                                                      // is the machine's since this. (Frames differ.)
static STESTATISTICS statistics;

/**
 * @brief      Keep in step with the display, if its frames are as long as the STE's (or nearly) : each is begun a
 *             little before the display gets to it. Drawing is quicker than that is shown, and later than the one
 *             before, so a picture is never seen half drawn.
 */
#define BEFORE_US       (1800)                                                      // Before the display's sync
#define NEARLY_US       (100)                                                       // How different they can be
#define NUDGE_US        (100)                                                       // The most a frame is moved

static void _KeepInStep(uint64_t due,uint32_t frameTime) {
    uint64_t sync;
    uint32_t period;
    statistics.outOfStep = -1;
    if (speed != 1 || !DSPGetSync(&sync,&period) || abs((int)period - (int)frameTime) > NEARLY_US) return;
    int late = (int)((int64_t)(due - sync) % (int)period) + BEFORE_US;              // How long after the ideal time
    late %= (int)period;
    if (late > (int)period / 2) late -= period;
    if (late < -(int)period / 2) late += period;
    statistics.outOfStep = abs(late);
    int move = -late / 8;
    if (move > NUDGE_US) move = NUDGE_US;
    if (move < -NUDGE_US) move = -NUDGE_US;
    if (move == 0) move = -late;
    startTime += move;
}

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = ste.clock; }

void STESetSpeed(int times) {
    speed = (times < 0) ? 0 : (times > STE_MAX_SPEED) ? STE_MAX_SPEED : times;
    _StartAgain();
}
int STEGetSpeed(void) { return speed; }

void STEPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool STEIsPaused(void) { return paused; }
void STERunFrames(uint32_t frames) { STEPause(true);framesLeft = frames; }
uint32_t STEFramesLeft(void) { return framesLeft; }
void STEDrawNextFrame(void) { drawNext = true;VIDRedraw(); }
STESTATISTICS *KEEPINRAM(STEGetStatistics)(void) { return &statistics; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool STEUpdate(void) {
    static uint64_t lastDrawn = 0,frameTime = 20000;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    bool draw = true;
    if (speed != 0) {
        uint64_t due = startTime + (uint64_t)(ste.clock - startClock) * 1000000ULL / STE_CLOCK / speed;
        if (now < due) return false;
        if (now - due > frameTime * 10) { _StartAgain();due = now; }                // Far too late : start again from here.
        _KeepInStep(due,frameTime);
        draw = now - due < frameTime || now - lastDrawn >= LATE_US;
    }
    if (speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDHasRoom()) draw = false;                                                // The machine never waits for the picture.
    if (drawNext) { drawNext = false;draw = true; }
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    const int64_t before = ste.clock;
    STERunFrame(draw);
    if (FDCIsBusy(&ste.fdc)) STGLoading();                                          // Flash the LED
    frameTime = (uint64_t)(ste.clock - before) * 1000000ULL / STE_CLOCK;
    statistics.frames++;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (speed != 0) STEAdjustTurbo(taken,(int)frameTime / speed * TURBO_PERCENT / 100);
    if (framesLeft != 0) framesLeft--;
    return true;
}
