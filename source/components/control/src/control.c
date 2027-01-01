// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of the STE from the PC, over the serial link.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between the STE's frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK STECONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames left to run> <frame count>
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      ZERO <file> <offset> <n>    Write zeros, as WRITE
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      REGS                        OK then D0-D7, A0-A7, PC, SR, USP and SSP
//      SETREG <reg> <value>        One of them
//      PEEK <address> <n>          OK <data> : up to 4096 bytes, but not the chips
//      POKE <address> <data>       (RAM)
//      IO <address> [<data>]       OK <data> : a chip's register, read (which can change it), or written
//      RESET [<cold>]              1 as if it had been off
//      MODEL [<n>]                 OK <n> : 0 an ST, 1 an STE. From the next reset, as are these
//      MEMORY [<n>]                OK <n> : 512, 1024, 2048 or 4096K (in hex, as all numbers)
//      MONO [<n>]                  OK <n> : 1 a mono monitor
//      TURBO [<n>]                 OK <n> <times x 16>
//      FASTDISK [<n>]              OK <n>
//      BORDERS [<n>]               OK <n> : 1 all of them
//      TYPE <text>                 Type it, as a UK ST has its keys
//      DISK <drive> [<name>]       OK <name> : what is in drive 0 or 1 : an image, or a directory
//      MOUSE <x> <y> [<buttons>]   Move it. JOYSTICK <0 or 1> <bits> holds one : 1 up, 2 down, 4 left, 8 right, 80 fire
//      PAD <0 or 1> <bits>         Hold an STE joypad's : PAD_ bits. 0 lets go
//      VIDEO                       OK <line> <cycle> <frequency> <resolution> <address> <base>
//      PAUSE, RESUME               Stop and start the STE
//      RUN <frames>                Run that many frames, then pause
//      SPEED [n]                   OK <n> : times real speed, 0 flat out
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      NETWORK [<in>]              OK <state> <address> : 0 off, 1 broken, 2 no cable, 3 no address,
//                                  4 ready. <in> 0 pretends that the cable is out, 1 in
//      REPORT <type> <id> <data>   Pretend that a USB device sent this : D (its descriptor), G
//                                  (a pad), U (unplugged) or M (mouse). id is its VID and PID
//      STATS                       OK <us> <cycles> <us busy> <frames> <drawn> <free memory>
//      SOUND                       OK <data> : the last 10ms played, 16 bit samples, left, right
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <ctype.h>
#include "control_module.h"
#include "hid_module.h"
#include "hid_module_local.h"
#include "atariste_machine.h"
#include "cpu_module.h"
#include "network_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define MAX_REPORT      (512)                                                       // and a USB report
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static char *command = NULL;                                                        // The line coming in
static int commandLength = 0;
static char *reply;                                                                 // The line going out
static uint8_t *data;                                                               // (These are malloced : in PSRAM on the board.)
static bool connected = false;
static uint32_t lastCommand;
static void (*restart)(bool isCold) = NULL;

void CTLSetReset(void (*reset)(bool isCold)) { restart = reset; }

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

static char *arguments[4];
static int argumentCount;

static bool waiting = false;                                                        // For the ROMs : there is no machine
#include "control_shared.h"

// *******************************************************************************************
//
//                                      STE commands
//
// *******************************************************************************************

static void _Registers(void) {
    _Reply("OK");
    for (int i = 0;i < 16;i++) _AddText(" %08X",cpu68k.r[i]);
    _AddText(" %06X",cpu68k.pc);_AddText(" %04X",CPUGetSR());_AddText(" %08X",CPUGetUSP());_AddText(" %08X",CPUGetSSP());
}

static void _SetRegister(void) {
    uint32_t value;
    if (argumentCount < 3 || !_Number(2,&value)) { _Error("arguments",0);return; }
    const char *r = arguments[1];
    const int kind = toupper(r[0]),n = r[1] - '0';
    if ((kind == 'D' || kind == 'A') && n >= 0 && n < 8 && r[2] == '\0') cpu68k.r[(kind == 'A' ? 8 : 0) + n] = value;
    else if (strcasecmp(r,"PC") == 0) { cpu68k.pc = value & 0xFFFFFE;cpu68k.stopped = false; }
    else if (strcasecmp(r,"SR") == 0) CPUSetSR(value);
    else { _Error("register",0);return; }
    _Reply("OK");
}

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) data[i] = MEMPeek(address + i);
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) MEMPoke(address + i,data[i]);
    _Reply("OK");
}

static void _IO(void) {
    uint32_t address,value;
    if (!_Number(1,&address)) { _Error("arguments",0);return; }
    if (argumentCount > 2) {
        if (!_Number(2,&value)) { _Error("arguments",0);return; }
        STEWriteIO(address,value);_Reply("OK");
    } else { _Reply("OK");_AddText(" %02X",STEReadIO(address)); }
}

/**
 * @brief      A setting : change it, if there is an argument, and say what it is.
 */
static void _Setting(int (*get)(void),void (*set)(int value)) {
    uint32_t n;
    if (_Number(1,&n)) set(n);
    _Reply("OK");_AddText(" %X",get());
}

static int _GetModel(void) { return STEGetModel(); }
static void _SetModel(int n) { if (n < STE_MODELS) STESetModel((STEMODEL)n); }

static void _Video(void) {
    const SHIFTER *s = &ste.shifter;
    _Reply("OK");
    _AddText(" %X",s->line);_AddText(" %X",SHFLineCycle(s,ste.clock));_AddText(" %X",SHFFrequency(s));_AddText(" %X",s->resolution);
    _AddText(" %06X",s->address);_AddText(" %06X",s->base);
}

/**
 * @brief      MOUSE dx dy buttons : as if it had moved. dx and dy are 16 bits, signed.
 */
static void _Mouse(void) {
    uint32_t x = 0,y = 0,b = 0;
    if (!_Number(1,&x) || !_Number(2,&y)) { _Error("arguments",0);return; }
    _Number(3,&b);
    uint8_t report[9] = { x,x >> 8,y,y >> 8,0,0,b & 1,(b >> 1) & 1,(b >> 2) & 1 };
    USBREPORT r = { .type = 'M',.data = report,.length = sizeof(report) };
    HIDProcessMouseReport(&r);
    _Reply("OK");
}

/**
 * @brief      JOYSTICK port bits : hold a joystick, 0 or 1. 0 lets go.
 */
static void _Joystick(void) {
    uint32_t port,bits;
    if (!_Number(1,&port) || !_Number(2,&bits) || port > 1 || bits > 0x8F) { _Error("arguments",0);return; }
    KEYHoldJoystick(port,bits);
    _Reply("OK");
}

static void _Pad(void) {
    uint32_t n,bits;
    if (!_Number(1,&n) || !_Number(2,&bits) || n > 1 || bits > 0x1FFFFF) { _Error("arguments",0);return; }
    KEYHoldPad(n,bits);
    _Reply("OK");
}

static void _Type(void) {
    int count = _Bytes(1,data,MAX_DATA - 1);
    if (count < 0) { _Error("arguments",0);return; }
    data[count] = '\0';
    KEYType((char *)data);
    _Reply("OK");
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > STE_MAX_SPEED) { _Error("arguments",0);return; }
        STESetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",STEGetSpeed());
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    STERunFrames(frames);
    STEDrawNextFrame();                                                            // (So a picture is of now.)
    _Reply("OK");
}

static void _Reset(void) {
    uint32_t cold = 0;
    _Number(1,&cold);
    if (restart != NULL) restart(cold != 0); else STEReset(cold != 0);
    _Reply("OK");
}

static void _Disk(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t drive;
    if (!_Number(1,&drive) || drive > DSK_HARD) { _Error("drive",0);return; }
    if (argumentCount > 2 && (!_Name(2,name) || !DSKInsert(drive,(strcmp(name,"-") == 0) ? "" : name))) { _Error("open",0);return; }
    _Reply("OK ");
    _AddHex((const uint8_t *)DSKWhere(drive),strlen(DSKWhere(drive)));
}

static void _Statistics(void) {
    const STESTATISTICS *s = STEGetStatistics();
    snprintf(reply,LINE_SIZE,"OK %llX %llX %llX %X %X %X",(unsigned long long)COMClockMicroseconds(),
             (unsigned long long)s->cycles,(unsigned long long)s->busy,(unsigned)s->frames,(unsigned)s->drawn,
             (unsigned)COMGetFreeSystemMemory());
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < 4) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK STECONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (waiting && strcmp(word,"STATUS") == 0) { _Reply("OK 1 0 0");         // Paused
    } else if (waiting && !_IsForFiles(word)) { _Error("it is waiting for its ROMs",0);
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) { _Reply("OK");_AddText(" %d",STEIsPaused());_AddText(" %X",STEFramesLeft());_AddText(" %X",STEGetStatistics()->frames); }
    else if (strcmp(word,"REGS") == 0) _Registers();
    else if (strcmp(word,"SETREG") == 0) _SetRegister();
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"IO") == 0) _IO();
    else if (strcmp(word,"MODEL") == 0) _Setting(_GetModel,_SetModel);
    else if (strcmp(word,"MEMORY") == 0) _Setting(MEMGetSize,MEMSetSize);
    else if (strcmp(word,"MONO") == 0) _Setting(STEGetMono,STESetMono);
    else if (strcmp(word,"TURBO") == 0) { _Setting(STEGetTurbo,STESetTurbo);_AddText(" %X",STEGetTimes()); }
    else if (strcmp(word,"FASTDISK") == 0) _Setting(STEGetFastDisk,STESetFastDisk);
    else if (strcmp(word,"BORDERS") == 0) _Setting(VIDGetBorders,VIDSetBorders);
    else if (strcmp(word,"VIDEO") == 0) _Video();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"MOUSE") == 0) _Mouse();
    else if (strcmp(word,"JOYSTICK") == 0) _Joystick();
    else if (strcmp(word,"PAD") == 0) _Pad();
    else if (strcmp(word,"RESET") == 0) _Reset();
    else if (strcmp(word,"DISK") == 0) _Disk();
    else if (strcmp(word,"PAUSE") == 0) { STEPause(true);STEDrawNextFrame();_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { STEPause(false);_Reply("OK"); }
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (_SharedCommand(word)) { }
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    if (command == NULL) {
        char *lines = malloc(LINE_SIZE * 2 + MAX_DATA);
        if (lines == NULL) return;
        command = lines;reply = lines + LINE_SIZE;data = (uint8_t *)(lines + LINE_SIZE * 2);
    }
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}
