// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Atari STE.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In the runtime, options can be given : help.txt lists them.
//

#include "atariste.h"
#include "atariste_machine.h"
#include "control_module.h"
#include "input.h"
#include "menu.h"
#include <string.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define FLAT_OUT_US     (14000)
#define READY_FRAMES    (500)                                                       // The desktop is there, by then

static int speed = -1;
static const char *disks[DSK_HARD + 1];
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL,*typeText = NULL,*loadFile = NULL;

/**
 * @brief      The command line. The model has to be first, as -tos is for it.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        if (strcmp(COMArgument(i),"-st") == 0) STESetModel(MODEL_ST);
        if (strcmp(COMArgument(i),"-ste") == 0) STESetModel(MODEL_STE);
        if (strcmp(COMArgument(i),"-megaste") == 0) STESetModel(MODEL_MEGA);
    }
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-512k") == 0) MEMSetSize(512);
        if (strcmp(option,"-1m") == 0) MEMSetSize(1024);
        if (strcmp(option,"-2m") == 0) MEMSetSize(2048);
        if (strcmp(option,"-4m") == 0) MEMSetSize(4096);
        if (strcmp(option,"-mono") == 0) STESetMono(true);
        if (strcmp(option,"-colour") == 0) STESetMono(false);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-fastdisk") == 0) STESetFastDisk(true);
        if (strcmp(option,"-turbo") == 0) STESetTurbo(true);
        if (strcmp(option,"-borders") == 0) VIDSetBorders(true);
        if (strcmp(option,"-keystick") == 0) KEYSetKeysAreStick(true);
        if (value == NULL) continue;
        if (strcmp(option,"-a") == 0) disks[0] = value;
        if (strcmp(option,"-b") == 0) disks[1] = value;
        if (strcmp(option,"-c") == 0) disks[DSK_HARD] = value;
        if (strcmp(option,"-tos") == 0) TOSSetWanted(STEGetModel(),value);
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
    }
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();STERunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (uint32_t a = 0;a < steMemory.ramSize;a++) fputc(MEMPeek(a),f);
    return fclose(f) == 0;
}

#ifdef CPU_DEBUGGER
/**
 * @brief      The machine's own part of the debugger's screen.
 */
static void _Information(int item,const char **name,char *value) {
    static const char *names[] = { "LIN","CYC","HZ","VID","IPR","IMR" };
    const SHIFTER *s = &ste.shifter;
    *name = names[item];
    switch (item) {
        case 0:     sprintf(value,"%d",s->line);break;
        case 1:     sprintf(value,"%d",SHFLineCycle(s,ste.clock));break;
        case 2:     sprintf(value,"%d/%d",SHFFrequency(s),s->resolution);break;
        case 3:     sprintf(value,"%06X",(unsigned)s->address);break;
        case 4:     sprintf(value,"%04X",ste.mfp.pending);break;
        case 5:     sprintf(value,"%04X",ste.mfp.mask);break;
    }
}
static void _DebuggerReset(void) { INPRestart(false); }
#endif

static void _Type(void) {
    char *text = strdup(typeText),*to = text;
    for (const char *p = typeText;*p != '\0';p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    *to = '\0';
    KEYType(text);
    free(text);typeText = NULL;
}

int MAINPROGRAM(void) {
    STGInitialise();SETReadDisplay();                                               // (It says what the display is.)
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!STEInitialise()) { LOG("Not enough memory");return 1; }
    if (AUDInitialise(SNDGetSampleFrequency())) SNDSetSource(AUDFill);
    INPInitialise();
    CTLSetReset(INPRestart);
    SETSetVolume(SETGetVolume());
    SETLoad();
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MEMPeek,_Information,_DebuggerReset);
    DBGSetIdle(CTLUpdate);                                                          // Commands work in it too.
    #endif
    _Options();
    if (!TOSStart()) return 1;
    for (int i = 0;i <= DSK_HARD;i++) if (disks[i] != NULL && !DSKInsert(i,disks[i])) LOG("%s can't be used as a disk",disks[i]);
    if (loadFile != NULL && !DSKMakeProgram(loadFile)) { fprintf(stderr,"%s can't be loaded\n",loadFile);exit(1); }
    STEReset(true);
    if (speed >= 0) STESetSpeed(speed);
    #ifndef RUNTIME
    LOG("Internal memory : %d free, %d of it for DMA",(int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        (int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    #endif
    LOG("Atari STE started");
    STESTATISTICS *s = STEGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (STEUpdate()) {
            DSKUpdate();
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (typeText != NULL && s->frames >= READY_FRAMES) _Type();
            if (s->frames % 500 == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of 500 drawn, %dus out of step",(int)((s->busy - last.busy) / (500 * 200)),(int)(s->drawn - last.drawn),s->outOfStep);
                last = *s;
            }
            if (enough || STEGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    DSKSaveAll();
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
