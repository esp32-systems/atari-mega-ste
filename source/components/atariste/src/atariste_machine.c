// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_machine.c
//      Purpose :   The STE : its chips' addresses, interrupts, and one frame.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Time is in the 8MHz clock's cycles, since the start. The CPU is run until the next thing that any chip will
//      do. When it uses a chip, the chip is told the cycle that it did, and the CPU stops after that instruction
//      in case what comes next has changed.
//
//      Turbo gives the CPU more instructions in the same time, and changes nothing else. How many times
//      quicker it is, is in sixteenths, and is changed after each frame to fill what time there is.
//
//      The chips are joined here : the disk controller's data goes through the DMA chip into memory, and
//      their interrupts are pins of the MFP.
//
//          Pin 3   Low when the blitter has finished       Pin 5   Low if the disk controller has
//          Pin 4   Low if an ACIA wants something          Pin 7   Low for a mono monitor (turned over while the
//                                                                  STE's samples play)
//

#include <string.h>
#include "common_module.h"
#include "atariste_machine.h"
#include "cpu_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define PIN_BLITTER     (3)
#define PIN_ACIA        (4)
#define PIN_DISK        (5)
#define TOS_CLOCK       (0x4BA)                                                     // The ROM's, 200 a second since it started
#define DISK_WAIT       (2000)                                                      // Until when it waits for a hard disk
#define ROM_CODE        (0xE00000)
#define PIN_MONO        (7)
#define KEY_FRAME       (10240)                                                     // A byte, at 7812.5 bits a second
#define MIDI_FRAME      (2560)
#define KEY_LOOK        (2048)                                                      // How often there might be one
#define BLITTER_SHARE   (64)                                                        // Uses of the bus, before the CPU has as many
#define CHIP_WAIT       (4)                                                         // The CPU waits for these
#define ACIA_WAIT       (6)                                                         // and these, then for the E clock too
#define E_CLOCK         (10)
#define MFP_VECTOR      (12)                                                        // An interrupt's vector takes this long,
#define AUTO_VECTOR     (10)                                                        // or this, after the E clock
#define BEFORE_VECTOR   (12)
#define USUAL_TIMES     (16)                                                        // That is, 1
#define MOST_TIMES      (16 * 64)
#define DMA_SECTOR      (512)
#define MEGA_SWITCHES   (0xBF)                                                      // $FF9200 : it has a 1.4MB drive

STEMACHINE ste;
static SHFLINE *lineNow;
static STEMODEL wantedModel = MODEL_STE;
static bool isSTE = true,isMega = false,wantsMono = false,isTurbo = false;
static int times = USUAL_TIMES,usualTimes = USUAL_TIMES;                              // usualTimes : twice for a Mega STE at 16MHz
static bool isRunning = false;                                                      // The CPU is : a chip's use is by it, not the blitter

STEMODEL STEGetModel(void) { return wantedModel; }
void STESetModel(STEMODEL model) { wantedModel = model; }
bool KEEPINRAM(STEIsSTE)(void) { return isSTE; }
int STEGetMono(void) { return wantsMono; }
void STESetMono(int on) { wantsMono = on != 0; }
int STEGetFastDisk(void) { return ste.fdc.isFast; }
void STESetFastDisk(int on) { ste.fdc.isFast = on != 0; }
int STEGetTurbo(void) { return isTurbo; }
void STESetTurbo(int on) { isTurbo = on != 0;times = usualTimes; }
int STEGetTimes(void) { return times; }

/**
 * @brief      Turbo : make a frame take as long as it can.
 *
 * @param[in]  taken  Microseconds that the last did
 * @param[in]  most   That it may
 */
void STEAdjustTurbo(int taken,int most) {
    if (!isTurbo) return;
    if (taken < 1) taken = 1;
    int64_t wanted = (int64_t)times * most / taken;
    if (wanted > times * 5 / 4 + 1) wanted = times * 5 / 4 + 1;                     // A little at a time, up
    times = (wanted < usualTimes) ? usualTimes : (wanted > MOST_TIMES) ? MOST_TIMES : (int)wanted;
}

// *******************************************************************************************
//
//                                          Interrupts
//
// *******************************************************************************************

static void KEEPINRAM(_SetLevel)(void) {
    if (isMega) { CPUSetIRQ(MSTLevel(&ste.mega,MFPInterrupt(&ste.mfp),ste.frameWaiting,ste.lineWaiting));return; }
    CPUSetIRQ(MFPInterrupt(&ste.mfp) ? 6 : ste.frameWaiting ? 4 : ste.lineWaiting ? 2 : 0);
}

static void KEEPINRAM(_Pin)(int pin,bool high) {
    if (((ste.mfp.input >> pin) & 1) != high) MFPSetInput(&ste.mfp,pin,high);
}

/**
 * @brief      A chip may have changed : its pin, and what the CPU sees.
 */
static void KEEPINRAM(_Interrupts)(void) {
    _Pin(PIN_ACIA,!(ACIAInterrupt(&ste.keyboard) || ACIAInterrupt(&ste.midi)));
    _Pin(PIN_DISK,!ste.fdc.interrupt);
    _SetLevel();
}

/**
 * @return     How long until the 68000's E clock, a tenth of its own, comes round.
 */
static int KEEPINRAM(_WaitForE)(int64_t now) {
    const uint32_t low = (uint32_t)now,high = (uint32_t)(now >> 32);                // The remainder without a 64 bit division,
    const int at = (low % E_CLOCK + high % E_CLOCK * 6) % E_CLOCK;                  // as 2^32 is 6 more than a multiple of 10
    return (at == 0) ? 0 : E_CLOCK - at;
}

static int64_t KEEPINRAM(_ClockNow)(void) {
    const int cycles = MEMCyclesNow();
    return ste.clock + ((times == USUAL_TIMES) ? cycles : cycles * USUAL_TIMES / times);
}

static void KEEPINRAM(_AddWait)(int cycles) {                                       // Of the 8MHz clock
    MEMAddCycles((usualTimes == USUAL_TIMES) ? cycles : cycles * usualTimes / USUAL_TIMES);
}

/**
 * @brief      A Mega STE can be at 16MHz. Turbo is on top of that.
 */
static void KEEPINRAM(_SetSpeed)(void) {
    const int wanted = isMega ? MSTSpeed(&ste.mega) * USUAL_TIMES / 16 : USUAL_TIMES;
    if (wanted == usualTimes) return;
    usualTimes = wanted;
    if (!isTurbo || times < wanted) times = wanted;
}

/**
 * @brief      The YM2149 makes the CPU wait once in each instruction, but once in every four for a
 *             MOVEM, which is the only one that can use it more often.
 */
static void _WaitForYM(void) {
    static int64_t last = -1;
    static int uses;
    const int64_t now = _ClockNow();                                                // The same for all of an instruction,
    if (now != last) uses = 0;                                                      // but for the waits added here
    if ((uses++ & 3) == 0) _AddWait(CHIP_WAIT);
    last = _ClockNow();
}

int KEEPINRAM(STEAcknowledge)(int level) {
    int vector = 24 + level;
    if (level == 6) { vector = MFPAcknowledge(&ste.mfp);_AddWait(MFP_VECTOR); }
    else _AddWait(_WaitForE(_ClockNow() + BEFORE_VECTOR) + AUTO_VECTOR);
    if (level == 4) ste.frameWaiting = false;
    if (level == 2) ste.lineWaiting = false;
    _SetLevel();
    return vector;
}

// *******************************************************************************************
//
//                                  What the chips do to the rest
//
// *******************************************************************************************

static void KEEPINRAM(_LineEnded)(int64_t at) {
    ste.lineWaiting = true;
    VIDLine(ste.shifter.now);
}
static void _FrameEnded(int64_t at) { ste.frameWaiting = true; }
static void KEEPINRAM(_DisplayEnded)(void) { MFPPulse(&ste.mfp,1); }                // Timer B

static void _KeyboardSent(uint8_t d,int64_t now) { IKBDCommand(&ste.ikbd,d,now); }

/**
 * @brief      The STE's samples start or stop. Timer A counts them, and it is mixed with the monitor's pin.
 */
static void _SoundActive(bool on) {
    _Pin(PIN_MONO,!ste.shifter.isMono != on);
    if (!on) MFPPulse(&ste.mfp,0);
}

static uint16_t _BlitterRead(uint32_t a) { return (a >= 0xFF8000) ? STEReadIOWord(a) : MEMReadDMA(a); }
static void _BlitterWrite(uint32_t a,uint16_t d) { if (a >= 0xFF8000) STEWriteIOWord(a,d); else MEMWriteDMA(a,d); }

/**
 * @brief      The disk controller's bytes go through the DMA chip, which has 16 before it uses memory. It stops when
 *             it has done as many sectors as it was told.
 */
static bool _DiskTransfer(uint8_t *data,int count,bool toDisk) {
    for (int i = 0;i < count;i++) {
        if (toDisk) {
            if (ste.dmaCount == 0) {
                if (ste.dmaSectors == 0) { ste.dmaError = true;return true; }       // (See below)
                for (int n = 0;n < 16;n += 2) {
                    const uint16_t w = MEMReadDMA(ste.dmaAddress + n);
                    ste.dmaBuffer[n] = w >> 8;ste.dmaBuffer[n + 1] = w;
                }
            }
            data[i] = ste.dmaBuffer[ste.dmaCount++];
        } else {
            if (ste.dmaSectors == 0) { ste.dmaError = true;return true; }           // It answers, so the FDC never says lost data.
            ste.dmaBuffer[ste.dmaCount++] = data[i];
        }
        if (ste.dmaCount < 16) continue;
        ste.dmaCount = 0;
        if (!toDisk) for (int n = 0;n < 16;n += 2) MEMWriteDMA(ste.dmaAddress + n,(ste.dmaBuffer[n] << 8) | ste.dmaBuffer[n + 1]);
        ste.dmaAddress = (ste.dmaAddress + 16) & 0x3FFFFE;
        ste.dmaBytes += 16;
        if (ste.dmaBytes >= DMA_SECTOR) { ste.dmaBytes = 0;ste.dmaSectors--; }
    }
    return true;
}

// *******************************************************************************************
//
//                                      The chips' registers
//
// *******************************************************************************************

/**
 * @return     The cycle that the CPU is at, using a chip.
 */
static int64_t KEEPINRAM(_Now)(bool isWrite) {
    if (!isRunning) return ste.clock;
    const int cycles = MEMAccessCycles(isWrite);
    return ste.clock + ((times == USUAL_TIMES) ? cycles : cycles * USUAL_TIMES / times);
}

static bool othersChanged = true;                                                   // othersNext has to be worked out again.
static int64_t othersNext = 0;                                                      // When a chip other than the display and timers is due
static bool skipsDiskWait = false;                                                  // It has just been reset.

static uint16_t _ReadDisk(int reg,int64_t now) {
    othersChanged = true;
    if (reg == 6) return (ste.dmaError ? 0 : 1) | (ste.dmaSectors != 0 ? 2 : 0);
    if (ste.dmaMode & 0x10) return ste.dmaSectors;
    if (ste.dmaMode & 0x08) return 0xFF;                                            // No hard disk
    const uint8_t d = FDCRead(&ste.fdc,(ste.dmaMode >> 1) & 3,now);
    _Interrupts();
    return d;
}

/**
 * @brief      The STE's ROMs wait for a hard disk to be up to speed, until 10 seconds after they started. There isn't one,
 *             so the first time that they look for it, their clock is moved on to then. Only the ROM's first look does this.
 */
static void _SkipDiskWait(void) {
    skipsDiskWait = false;
    if (MEMOpcodeAddress() < ROM_CODE) return;
    uint32_t ticks = 0;
    for (int i = 0;i < 4;i++) ticks = (ticks << 8) | MEMPeek(TOS_CLOCK + i);
    if (ticks >= DISK_WAIT) return;
    for (int i = 0;i < 4;i++) MEMPoke(TOS_CLOCK + i,DISK_WAIT >> (24 - i * 8));
}

static void _WriteDisk(int reg,uint16_t d,int64_t now) {
    othersChanged = true;
    if (reg == 6) {
        if (skipsDiskWait && (d & 0x18) == 0x08) _SkipDiskWait();
        if ((d ^ ste.dmaMode) & 0x100) { ste.dmaCount = ste.dmaBytes = 0;ste.dmaSectors = 0;ste.dmaError = false; }
        ste.dmaMode = d;
        return;
    }
    if (ste.dmaMode & 0x10) { ste.dmaSectors = d;ste.dmaBytes = 0;return; }
    if (ste.dmaMode & 0x08) return;
    FDCWrite(&ste.fdc,(ste.dmaMode >> 1) & 3,d,now);
}

static void _WriteYM(uint8_t d,int64_t now) {
    if (ste.ymSelected > 15) return;
    ste.ym.reg[ste.ymSelected] = d & YMMask(ste.ymSelected);
    if (ste.ymSelected < 14) AUDWriteYM(ste.ymSelected,d,now);
    if (ste.ymSelected == 14) FDCSelect(&ste.fdc,!(d & 2) ? 0 : !(d & 4) ? 1 : -1,(d & 1) ? 0 : 1);
}

static bool _HasWord(int page,int reg) {                                            // It is used a word at a time
    return (page == 0x82 && reg >= 0x40 && reg < 0x60) || (page == 0x86 && reg >= 4 && reg < 8);
}

/**
 * @return     A register that only a Mega STE has, and that is only kept. NULL if it isn't one.
 */
static uint8_t *_MegaRegister(int page,int reg) {
    MEGASTE *m = &ste.mega;
    if (page == 0x86 && reg >= 14 && reg < 16) return &m->density[reg & 1];
    if (page != 0x8E) return NULL;
    switch (reg) {
        case 0x01:  return &m->systemMask;
        case 0x05:  return &m->system;
        case 0x07:  return &m->bus;
        case 0x09:  return &m->general[0];
        case 0x0B:  return &m->general[1];
        case 0x0D:  return &m->busMask;
        case 0x21:  return &m->control;
    }
    return NULL;
}

static int _ReadMega(int page,int reg,bool isWord) {
    if (page == 0x8C && reg >= 0x80 && reg < 0x88) return (reg & 1) ? MSTReadSerial(&ste.mega,(reg - 0x80) >> 1) : 0xFF;
    const uint8_t *at = _MegaRegister(page,reg);
    if (at != NULL) {
        const uint8_t d = *at;
        if (page == 0x8E && reg == 1) { ste.frameWaiting = ste.lineWaiting = false;_SetLevel(); } // Using the mask forgets them.
        return d;
    }
    if (page != 0x8E) return -1;
    if (reg == 0x03) return (ste.frameWaiting ? 0x10 : 0) | (ste.lineWaiting ? 4 : 0) | ((ste.mega.system & 1) ? 2 : 0);
    if (reg == 0x0F) return MFPInterrupt(&ste.mfp) ? 0x40 : 0;
    return ((reg >= 0x20 && reg < 0x24) || (reg < 0x10 && isWord)) ? 0xFF : -1;
}

static bool _WriteMega(int page,int reg,uint8_t d,bool isWord) {
    if (page == 0x8C && reg >= 0x80 && reg < 0x88) { if (reg & 1) MSTWriteSerial(&ste.mega,(reg - 0x80) >> 1,d);return true; }
    uint8_t *at = _MegaRegister(page,reg);
    if (at != NULL) {
        if (at == &ste.mega.control) MSTSetControl(&ste.mega,d); else *at = d;
        if (page == 0x8E && reg == 1) ste.frameWaiting = ste.lineWaiting = false;
        return true;                                                                // (The speed changes after this instruction.)
    }
    return page == 0x8E && ((reg >= 0x20 && reg < 0x24) || (reg < 0x10 && ((reg & 1) || isWord)));
}

/**
 * @brief      Read a byte. isWord is true if it is half of a word, which is never a bus error if the other isn't.
 */
static uint8_t _ReadIO(uint32_t a,bool isWord,int64_t now) {
    const int page = (a >> 8) & 0xFF,reg = a & 0xFF;
    othersChanged = true;
    switch (page) {
        case 0x80:  if (reg < 16) return (reg == 1) ? steMemory.config : 0xFF;
                    break;
        case 0x82:  if (reg < 0x80 && (isSTE || reg < 0x10 || reg >= 0x40)) return SHFRead(&ste.shifter,reg,now);
                    break;
        case 0x86:
            if (reg >= 4 && reg < 8) return _ReadDisk(reg & 6,now) >> ((reg & 1) ? 0 : 8);
            if (reg == 9) return ste.dmaAddress >> 16;
            if (reg == 11) return ste.dmaAddress >> 8;
            if (reg == 13) return ste.dmaAddress;
            if (reg >= 4 && reg < (isMega ? 14 : 16)) return 0xFF;
            break;
        case 0x88:
            _WaitForYM();
            return ((reg & 3) == 0 && ste.ymSelected < 16) ? ste.ym.reg[ste.ymSelected] : 0xFF;
        case 0x89:
            if (isSTE && reg < 0x40) {
                const uint8_t d = STSRead(&ste.sound,reg,now);
                _Interrupts();
                return d;
            }
            break;
        case 0x8A:  if (isSTE && reg < 0x40) return BLTRead(&ste.blitter,reg);
                    break;
        case 0x90:  if (isSTE && reg < 2) return 0xFF;
                    break;
        case 0x92:
            if (isSTE && reg == 0 && !isWord) break;                                // (Only as a word)
            if (isMega && reg == 0) return MEGA_SWITCHES;
            if (isSTE && reg < 4) return KEYReadPad(ste.padSelect,reg < 2) >> ((reg & 1) ? 0 : 8);
            if (isSTE && reg >= 0x10 && reg < 0x24) return 0;                       // No paddles or light pen
            break;
        case 0xFA:
            if (reg < 0x40 && ((reg & 1) || isWord)) {
                if (!(reg & 1)) return 0xFF;
                _AddWait(CHIP_WAIT);
                const uint8_t d = MFPRead(&ste.mfp,reg >> 1,now);
                _SetLevel();
                return d;
            }
            break;
        case 0xFC:
            if (reg < 8) {
                if (reg & 1) return 0xFF;
                _AddWait(ACIA_WAIT + _WaitForE(now));
                const uint8_t d = ACIARead((reg < 4) ? &ste.keyboard : &ste.midi,(reg >> 1) & 1,now);
                _Interrupts();
                return d;
            }
            if (isMega && reg >= 0x20 && reg < 0x40 && (reg & 1)) return MSTReadClock(&ste.mega,(reg - 0x20) >> 1);
            return 0xFF;                                                            // (A Mega ST's clock isn't there, but no bus error)
        case 0xFD:  return 0xFF;
    }
    if (isMega) { const int d = _ReadMega(page,reg,isWord);if (d >= 0) return d; }
    if (isRunning) CPUBusError(a,true);
    return 0xFF;
}

uint8_t STEReadIO(uint32_t a) { return _ReadIO(a,false,_Now(false)); }

uint16_t STEReadIOWord(uint32_t a) {
    const int64_t now = _Now(false);
    const int page = (a >> 8) & 0xFF,reg = a & 0xFF;
    if (page == 0x86 && (reg == 4 || reg == 6)) return _ReadDisk(reg,now);          // (Reading it changes it.)
    const uint8_t high = _ReadIO(a,true,now);
    return (high << 8) | _ReadIO(a + 1,true,now);
}

static void _WriteIO(uint32_t a,uint8_t d,bool isWord,int64_t now) {
    const int page = (a >> 8) & 0xFF,reg = a & 0xFF;
    othersChanged = true;
    switch (page) {
        case 0x80:  if (reg < 16) { if (reg == 1) MEMSetConfig(d);return; }
                    break;
        case 0x82:  if (reg < 0x80 && (isSTE || reg < 0x10 || reg >= 0x40)) { SHFWrite(&ste.shifter,reg,d,now);return; }
                    break;
        case 0x86:
            if (reg == 9) { ste.dmaAddress = (ste.dmaAddress & 0x00FFFF) | ((d & 0x3F) << 16);return; }
            if (reg == 11) { ste.dmaAddress = (ste.dmaAddress & 0xFF00FF) | (d << 8);return; }
            if (reg == 13) { ste.dmaAddress = (ste.dmaAddress & 0xFFFF00) | (d & 0xFE);return; }
            if (reg >= 4 && reg < 8) { if (reg & 1) _WriteDisk(reg & 6,d,now);return; }
            if (reg >= 4 && reg < (isMega ? 14 : 16)) return;
            break;
        case 0x88:
            if (reg & 1) { if (isWord) return; }                                    // (Only the top byte is connected, but a byte
            _WaitForYM();                                                           // written is on both.)
            if (reg & 2) _WriteYM(d,now); else ste.ymSelected = d;
            return;
        case 0x89:  if (isSTE && reg < 0x40) { STSWrite(&ste.sound,reg,d,now);return; }
                    break;
        case 0x8A:
            if (!isSTE || reg >= 0x40) break;
            BLTWrite(&ste.blitter,reg,d);
            if (reg == 0x3C && BLTIsBusy(&ste.blitter)) {
                _Pin(PIN_BLITTER,true);
                ste.blitterNext = now;
            }
            return;
        case 0x90:  if (isSTE && reg < 2) return;
                    break;
        case 0x92:
            if (!isSTE || reg >= 0x24) break;
            if (reg == 2) ste.padSelect = (ste.padSelect & 0xFF) | (d << 8);
            if (reg == 3) ste.padSelect = (ste.padSelect & 0xFF00) | d;
            return;
        case 0xFA:
            if (reg >= 0x40 || (!(reg & 1) && !isWord)) break;
            if (reg & 1) { _AddWait(CHIP_WAIT);MFPWrite(&ste.mfp,reg >> 1,d,now); }
            return;
        case 0xFC:
            if (reg < 8) {
                if (reg & 1) return;
                _AddWait(ACIA_WAIT + _WaitForE(now));
                ACIAWrite((reg < 4) ? &ste.keyboard : &ste.midi,(reg >> 1) & 1,d,now);
                return;
            }
            if (isMega && reg >= 0x20 && reg < 0x40 && (reg & 1)) MSTWriteClock(&ste.mega,(reg - 0x20) >> 1,d);
            return;
        case 0xFD:  return;
    }
    if (isMega && _WriteMega(page,reg,d,isWord)) return;
    if (isRunning) CPUBusError(a,false);
}

void STEWriteIO(uint32_t a,uint8_t d) {
    _WriteIO(a,d,false,_Now(true));
    _Interrupts();CPUStopExecution();
}

void KEEPINRAM(STEWriteIOWord)(uint32_t a,uint16_t d) {
    const int64_t now = _Now(true);
    const int page = (a >> 8) & 0xFF,reg = a & 0xFF;
    if (page == 0x82 && reg >= 0x40 && reg < 0x60) {                                // A colour : some programs write thousands a
        SHFWriteColour(&ste.shifter,(reg - 0x40) >> 1,d,now);                       // frame. It changes no interrupt and nothing
        return;                                                                     // that is due, so the CPU carries on.
    }
    if (_HasWord(page,reg)) {
        _WriteDisk(reg,d,now);
    } else if (page == 0x8A) { _WriteIO(a + 1,d,true,now);_WriteIO(a,d >> 8,true,now); } // (The top one can start it.)
    else { _WriteIO(a,d >> 8,true,now);_WriteIO(a + 1,d,true,now); }
    _Interrupts();CPUStopExecution();
}

// *******************************************************************************************
//
//                                      Starting, and a frame
//
// *******************************************************************************************

bool STEInitialise(void) {
    if (!MEMInitialise() || !FDCInitialise(&ste.fdc) || !VIDInitialise()) return false;
    #ifdef RUNTIME
    static SHFLINE line;
    #else
    static DRAM_ATTR SHFLINE line;
    #endif
    lineNow = &line;
    ste.shifter.now = lineNow;ste.shifter.ram = steMemory.ram;ste.shifter.ramMask = 512 * 1024 - 1;
    ste.shifter.lineEnded = _LineEnded;ste.shifter.frameEnded = _FrameEnded;ste.shifter.displayEnded = _DisplayEnded;
    ste.keyboard.frame = KEY_FRAME;ste.keyboard.sent = _KeyboardSent;
    ste.midi.frame = MIDI_FRAME;
    ste.fdc.transfer = _DiskTransfer;
    ste.sound.fetch = MEMReadDMA;ste.sound.play = AUDPlay;ste.sound.active = _SoundActive;ste.sound.toneChanged = AUDTone;
    ste.blitter.read = _BlitterRead;ste.blitter.write = _BlitterWrite;
    return true;
}

/**
 * @brief      All the chips, but not the CPU, or the keyboard (which has its own). The RESET instruction does it.
 */
void STEResetDevices(void) {
    othersChanged = true;
    MFPReset(&ste.mfp);
    ACIAReset(&ste.keyboard);ACIAReset(&ste.midi);
    FDCReset(&ste.fdc);HDDResetDevice();
    YMReset(&ste.ym);ste.ymSelected = 0;
    FDCSelect(&ste.fdc,0,0);
    STSReset(&ste.sound);BLTReset(&ste.blitter);
    AUDReset(ste.clock);AUDTone(ste.clock);
    ste.shifter.sync = 0;ste.shifter.resolution = ste.shifter.isMono ? SHF_HIGH : SHF_LOW;
    ste.dmaMode = 0;ste.dmaSectors = 0;ste.dmaCount = ste.dmaBytes = 0;ste.dmaError = false;
    ste.frameWaiting = ste.lineWaiting = false;
    ste.blitterNext = STE_NEVER;ste.padSelect = 0;
    for (int i = 0;i < 7;i++) _Pin(i,i != PIN_BLITTER || !isSTE);
    _Pin(PIN_MONO,!ste.shifter.isMono);
    ste.mfp.pending = 0;
    _Interrupts();
}

static void _PokeLong(uint32_t a,uint32_t d) { for (int i = 0;i < 4;i++) MEMPoke(a + i,d >> (24 - i * 8)); }

/**
 * @brief      From 2.05 on, TOS tests the memory when it is turned on, then waits for a hard disk to start, until its
 *             200Hz count is 80 seconds. It does neither if that has gone by, as after a warm reset. So it is told that
 *             it has, and how much memory there is, or it would clear the count.
 */
static void _SkipMemoryTest(void) {
    const uint8_t *rom = steMemory.rom;
    if (MEM_WORD(rom,2) < 0x0205 || (MEM_WORD(rom,0x2C) == 0x4554 && MEM_WORD(rom,0x2E) == 0x4F53)) return; // "ETOS" doesn't
    const int k = steMemory.ramSize / 1024;
    MEMPoke(0x424,(k == 512) ? 4 : (k == 1024) ? 5 : (k == 2048) ? 8 : 10);         // What $FF8001 should be
    _PokeLong(0x42E,steMemory.ramSize);
    _PokeLong(0x4BA,80 * 200);
    _PokeLong(0x420,0x752019F3);_PokeLong(0x43A,0x237698AA);_PokeLong(0x51A,0x5555AAAA); // These say that it knows.
}

/**
 * @brief      Restart, with what was asked for since the last time.
 *
 * @param[in]  isCold  As if it had been turned off
 */
void STEReset(bool isCold) {
    isMega = wantedModel == MODEL_MEGA;isSTE = wantedModel != MODEL_ST;
    MSTReset(&ste.mega,isCold);_SetSpeed();
    if (isCold) memset(steMemory.ram,0,4 * 1024 * 1024);
    MEMReset();
    ste.shifter.isSTE = isSTE;ste.shifter.isMono = wantsMono;
    ste.shifter.ramMask = steMemory.ramSize - 1;
    SHFReset(&ste.shifter,ste.clock);
    STEResetDevices();
    IKBDReset(&ste.ikbd,ste.clock);ste.keyNext = ste.clock;
    skipsDiskWait = true;
    if (isCold) _SkipMemoryTest();
    HDDReset();
    CPUReset();
    VIDRedraw();
    #ifdef CPU_DEBUGGER
    DBGAfterReset();
    #endif
}

static int64_t KEEPINRAM(_OthersNext)(void) {
    int64_t next = FDCNext(&ste.fdc),n;
    if ((n = ACIANext(&ste.keyboard)) < next) next = n;
    if ((n = ACIANext(&ste.midi)) < next) next = n;
    if ((n = STSNext(&ste.sound)) < next) next = n;
    if (ste.keyNext < next) next = ste.keyNext;
    if (ste.blitterNext < next) next = ste.blitterNext;
    return next;
}

//
//      The display and timers do something in every line. The others seldom do, so when the first of them is due is kept,
//      until something uses a register or one of them has run.
//
static int64_t KEEPINRAM(_Next)(void) {
    int64_t next = SHFNext(&ste.shifter),n;
    if ((n = MFPNext(&ste.mfp)) < next) next = n;
    if (othersChanged) { othersNext = _OthersNext();othersChanged = false; }
    return (othersNext < next) ? othersNext : next;
}

/**
 * @brief      Do whatever is due.
 */
static void KEEPINRAM(_Service)(void) {
    const int64_t now = ste.clock;
    SHFRun(&ste.shifter,now);
    if (now >= MFPNext(&ste.mfp)) MFPRun(&ste.mfp,now);                             // (One that doesn't interrupt waits until it is read.)
    if (now >= ste.sound.next) STSRun(&ste.sound,now);                              // (Each line, as a program may write just behind it.)
    if (now < othersNext && !othersChanged) { _Interrupts();return; }
    othersChanged = true;
    if (now >= FDCNext(&ste.fdc)) FDCRun(&ste.fdc,now);
    ACIARun(&ste.keyboard,now);ACIARun(&ste.midi,now);
    if (now >= ste.keyNext) {
        const int d = IKBDTake(&ste.ikbd,now);
        if (d >= 0) ACIAReceive(&ste.keyboard,d);
        ste.keyNext = now + ((d >= 0) ? KEY_FRAME : KEY_LOOK);
    }
    if (now >= ste.blitterNext) {
        ste.clock += BLTRun(&ste.blitter,BLITTER_SHARE) * 4;
        if (!BLTIsBusy(&ste.blitter)) { ste.blitterNext = STE_NEVER;_Pin(PIN_BLITTER,false); }
        else ste.blitterNext = ste.clock + (BLTIsHog(&ste.blitter) ? 0 : BLITTER_SHARE * 4);
    }
    _Interrupts();
}

static inline int _Execute(int cycles) {
    const int late = MEMLateWrites();
    isRunning = true;
    const int done = CPUExecute(late ? 1 : cycles);                                 // (With the debugger, that is DBGExecute().)
    isRunning = false;
    if (late) MEMDoLateWrites(late);
    return done;
}

/**
 * @brief      Run until the next vertical blank.
 */
void KEEPINRAM(STERunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    static int part = 0;                                                            // Of a cycle, in turbo
    const uint32_t frame = ste.shifter.frames;
    othersChanged = true;                                                           // (A disk may have been changed, or a reset.)
    KEYUpdate();
    VIDStartFrame(draw);
    while (ste.shifter.frames == frame && COMAppRunning()) {
        const int64_t next = _Next();
        if (next > ste.clock) {
            int cycles = (int)(next - ste.clock);
            if (times != USUAL_TIMES) cycles = cycles * times / USUAL_TIMES + 1;
            const int done = _Execute(cycles);
            STEGetStatistics()->cycles += done;
            if (times == USUAL_TIMES) ste.clock += done;
            else { part += done * USUAL_TIMES;ste.clock += part / times;part %= times; }
            if (isMega) _SetSpeed();                                                // (It may have changed it.)
        }
        _Service();
    }
    AUDAdvance(ste.clock);
}
