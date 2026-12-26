// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_memory.c
//      Purpose :   The STE's memory, and its CPU.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The 68000's core is included here, so that reading memory is compiled into it. There is a pointer for
//      each 64K of the address space. 0 means "look closely" :
//
//          $000000             The first 64K, as only the supervisor can use the first 2K, and the first 8 bytes
//                              are the ROM's
//          $000000-$3FFFFF     RAM, when the MMU has been told the wrong size. The ROM does that, to find how
//                              much there is : it looks for what it wrote appearing somewhere else
//          $E00000 or $FC0000  ROM : it can't be written
//          $FA0000-$FBFFFF     A cartridge : there isn't one
//          $FF8000-$FFFFFF     The chips
//          Anything else       A bus error
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "atariste_machine.h"
#include "cpu_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define MAX_RAM         (4 * 1024 * 1024)
#define MAX_ROM         (256 * 1024)
#define PAGES           (256)
#define IO_BASE         (0xFF8000)
#define NOTHING         (0xFF)                                                      // What isn't there reads as

STEMEMORY steMemory;
static uint8_t *readPage[PAGES],*writePage[PAGES];                                 // Each 64K : a pointer to where address 0 would
                                                                                    // be, so the whole address is added. NULL : look
static int wantedSize = 1024;                                                       // K
static uint32_t bank[2];                                                            // What is fitted

static uint32_t _SlowRead(uint32_t a,bool isWord);
static void _SlowWrite(uint32_t a,uint32_t d,bool isWord);
static bool _WriteLate(uint32_t a,uint32_t d,bool isWord);

#define ROM_BYTES       (8)                                                         // At the start of memory : they can't be written.
#define PREFETCHED      (4)                                                         // Bytes that the 68000 has read, after an instruction

static inline __attribute__((always_inline)) uint32_t _Read8(uint32_t a) {
    const uint8_t *p = readPage[a >> 16];
    return (p != NULL) ? MEM_BYTE(p,a) : _SlowRead(a,false);
}
static inline __attribute__((always_inline)) uint32_t _Read16(uint32_t a) {
    uint8_t *p = readPage[a >> 16];
    return (p != NULL) ? MEM_WORD(p,a) : _SlowRead(a,true);
}
static inline __attribute__((always_inline)) void _Write8(uint32_t a,uint32_t d,uint32_t pc) {
    uint8_t *p = writePage[a >> 16];
    if (__builtin_expect(a - pc < PREFETCHED,0) && _WriteLate(a,d,false)) return;
    if (p != NULL && a >= ROM_BYTES) MEM_BYTE(p,a) = d; else _SlowWrite(a,d,false);
}
static inline __attribute__((always_inline)) void _Write16(uint32_t a,uint32_t d,uint32_t pc) {
    uint8_t *p = writePage[a >> 16];
    if (__builtin_expect(a - pc < PREFETCHED,0) && _WriteLate(a,d,true)) return;
    if (p != NULL && a >= ROM_BYTES) MEM_WORD(p,a) = d; else _SlowWrite(a,d,true);
}

//
//      A long is in one page, but for one at its very end : so it is looked up once.
//
static uint32_t __attribute__((noinline)) KEEPINRAM(_SlowRead32)(uint32_t a) {
    const uint32_t high = _Read16(a);
    return (high << 16) | _Read16((a + 2) & 0xFFFFFF);
}
static void __attribute__((noinline)) KEEPINRAM(_SlowWrite32)(uint32_t a,uint32_t d) {
    _Write16(a,d >> 16,cpu68k.pc);_Write16((a + 2) & 0xFFFFFF,d & 0xFFFF,cpu68k.pc);
}
static inline __attribute__((always_inline)) uint32_t _Read32(uint32_t a) {
    const uint8_t *p = readPage[a >> 16];
    if (__builtin_expect(p == NULL || (a & 0xFFFF) == 0xFFFE,0)) return _SlowRead32(a);
    return ((uint32_t)MEM_WORD(p,a) << 16) | MEM_WORD(p,a + 2);
}
static inline __attribute__((always_inline)) void _Write32(uint32_t a,uint32_t d,uint32_t pc) {
    uint8_t *p = writePage[a >> 16];
    if (__builtin_expect(p == NULL || a < ROM_BYTES || (a & 0xFFFF) == 0xFFFE || a + 2 - pc < PREFETCHED + 2,0)) { _SlowWrite32(a,d);return; }
    MEM_WORD(p,a) = d >> 16;MEM_WORD(p,a + 2) = d;
}

#define CPU_READ32(a)           _Read32(a)
#define CPU_WRITE32(a,d)        _Write32(a,d,cpu68k.pc)
#define CPU_READ8(a)            _Read8(a)
#define CPU_READ16(a)           _Read16(a)
#define CPU_WRITE8(a,d)         _Write8(a,d,cpu68k.pc)
#define CPU_WRITE16(a,d)        _Write16(a,d,cpu68k.pc)
#define CPU_PEEK8(a)            MEMPeek(a)
#define CPU_RESET_DEVICES()     STEResetDevices()
#define CPU_ACKNOWLEDGE(l)      STEAcknowledge(l)
#define CPU_INTERRUPT_CYCLES    (44)                                                // STEAcknowledge() adds the wait for the vector.
#define CPU_BUS_CYCLES          (4)
#include "cpu_execute.h"

// *******************************************************************************************
//
//                                      Looking closely
//
// *******************************************************************************************

/**
 * @brief      Where an address is in RAM, when the MMU has been told a different size. The ST sends half of the
 *             address and then the other half, each as wide as it thinks the chips want. The STE mixes them,
 *             so that only the top is lost.
 *
 * @return     -1 if there is nothing there.
 */
static int32_t _Translate(uint32_t a) {
    static const uint32_t sizes[4] = { 128 * 1024,512 * 1024,2048 * 1024,0 };
    const uint32_t first = sizes[(steMemory.config >> 2) & 3],second = sizes[steMemory.config & 3];
    const int n = (a < first) ? 0 : 1;
    if (n == 1) a -= first;
    const uint32_t told = n ? second : first,size = bank[n];
    if (a >= told || size == 0) return -1;
    if (!STEIsSTE() && told != size) {
        const int toldBits = (31 - __builtin_clz(told)) / 2,bits = (31 - __builtin_clz(size)) / 2;
        const uint32_t mask = (1 << bits) - 1,row = (a >> 1) & ((1 << toldBits) - 1),column = a >> (1 + toldBits);
        a = ((column & mask) << (1 + bits)) | ((row & mask) << 1) | (a & 1);
    }
    return (a & (size - 1)) + (n ? bank[0] : 0);
}

static uint32_t KEEPINRAM(_SlowRead)(uint32_t a,bool isWord) {
    if (a < 0x10000 && steMemory.isPlain) {
        if (a < 0x800 && !cpu68k.s) CPUBusError(a,true);
        return isWord ? MEM_WORD(steMemory.ram,a) : MEM_BYTE(steMemory.ram,a);
    }
    if (a < 0x400000) {
        if (a < 0x800 && !cpu68k.s) CPUBusError(a,true);
        if (a < 8) return isWord ? MEM_WORD(steMemory.rom,a) : MEM_BYTE(steMemory.rom,a);
        const int32_t at = steMemory.isPlain ? (a < steMemory.ramSize ? (int32_t)a : -1) : _Translate(a);
        if (at < 0) return isWord ? 0xFFFF : NOTHING;
        return isWord ? MEM_WORD(steMemory.ram,at) : MEM_BYTE(steMemory.ram,at);
    }
    if (a >= IO_BASE && cpu68k.s) return isWord ? STEReadIOWord(a) : STEReadIO(a);
    if (a >= 0xFA0000 && a < 0xFC0000) { const uint16_t d = HDDReadCartridge(a,isWord);return (isWord) ? d : (a & 1) ? d & 0xFF : d >> 8; }
    CPUBusError(a,true);
}

static void KEEPINRAM(_SlowWrite)(uint32_t a,uint32_t d,bool isWord) {
    if (a < 0x10000 && a >= (cpu68k.s ? 8 : 0x800) && steMemory.isPlain) {
        if (isWord) MEM_WORD(steMemory.ram,a) = d; else MEM_BYTE(steMemory.ram,a) = d;
        return;
    }
    if (a < 0x400000) {
        if (a < 8 || (a < 0x800 && !cpu68k.s)) CPUBusError(a,false);
        const int32_t at = steMemory.isPlain ? (a < steMemory.ramSize ? (int32_t)a : -1) : _Translate(a);
        if (at < 0) return;
        if (isWord) MEM_WORD(steMemory.ram,at) = d; else MEM_BYTE(steMemory.ram,at) = d;
        return;
    }
    if (a < IO_BASE || !cpu68k.s) CPUBusError(a,false);
    if (isWord) STEWriteIOWord(a,d); else STEWriteIO(a,d);
}

// *******************************************************************************************
//
//                          Writing over what the CPU has already fetched
//
// *******************************************************************************************

//
//      The 68000 has the next two words by the time that most instructions write, and does what they were, not what
//      they are now. Some copy protection is written to need that. The words aren't kept here, as that would slow
//      every instruction : the write is kept instead, until what had been fetched is done.
//
#define MOST_LATE       (4)
static struct { uint32_t at;uint16_t d; } late[MOST_LATE];
static int lateCount = 0;

/**
 * @brief      A write to the next two words.
 *
 * @return     true if it is kept for later. false if it is to be done now.
 */
static bool KEEPINRAM(_WriteLate)(uint32_t a,uint32_t d,bool isWord) {
    const uint32_t op = cpu68k.ir,line = op >> 12,at = a & ~1;
    if (((line >= 1 && line <= 3 && ((op >> 6) & 7) != 4) || (op & 0xFB80) == 0x4880) && at != cpu68k.pc) return false;
    if (!steMemory.isPlain || a >= steMemory.ramSize || a < 0x800 || lateCount == MOST_LATE) return false; // (MOVE and MOVEM write first)
    const uint16_t was = MEM_WORD(steMemory.ram,at);
    const uint16_t is = isWord ? d : (a & 1) ? (was & 0xFF00) | (d & 0xFF) : (was & 0xFF) | (d << 8);
    if (is == was) return false;
    late[lateCount].at = at;late[lateCount++].d = is;
    CPUStopExecution();
    return true;
}

int KEEPINRAM(MEMLateWrites)(void) { return lateCount; }

/**
 * @brief      Another instruction has been done : do the writes that were waiting for it.
 *
 * @param[in]  count  How many were, before it. (It may have added some.)
 */
void MEMDoLateWrites(int count) {
    int kept = 0;
    for (int i = 0;i < lateCount;i++) {
        if (i >= count || late[i].at == cpu68k.pc) late[kept++] = late[i];          // The second word is the next one.
        else MEM_WORD(steMemory.ram,late[i].at) = late[i].d;
    }
    lateCount = kept;
}

// *******************************************************************************************
//
//                              When the CPU uses a chip, in an instruction
//
// *******************************************************************************************

//
//      The core adds an instruction's cycles when it has finished, so where it has got to is worked out here, and
//      only when a chip is used. Each word of the instruction is 4 cycles, and each read or write before this
//      one. MOVE writes, then fetches the next instruction. Everything else that writes to memory reads it first,
//      and does its fetch before the write.
//
int KEEPINRAM(MEMAccessCycles)(bool isWrite) {
    static int64_t lastAt = -1;
    static bool lastWrite = false;
    static int count = 0;
    const int64_t at = (int64_t)cpu68k.totalCycles + _cpuCycles;
    if (at == lastAt && _cpuOpcodeAt != 0 && isWrite == lastWrite) count++; else count = 0; // The next word of it, or byte
    lastAt = at;lastWrite = isWrite;
    const uint32_t op = cpu68k.ir;
    int cycles = (int)(((cpu68k.pc - _cpuOpcodeAt - 2) & 0xFFFFFF) * 2) + count * 4;
    if (cycles > 100) cycles = 0;                                                   // (The PC has already gone somewhere else.)
    if (isWrite) {
        const int line = op >> 12,mode = (op >> 3) & 7;
        if (line >= 1 && line <= 3) {
            if (mode >= 2 && (op & 0x3F) != 0x3C) cycles += (line == 2) ? 8 : 4;
            if (mode == 4 || mode == 6) cycles += 4;
        } else if ((op & 0xFB80) != 0x4880 && (op & 0xF138) != 0x0108) cycles += ((op & 0xC0) == 0x80) ? 12 : 8; // (Not MOVEM, MOVEP)
    }
    return _cpuCycles + cycles + 4;
}

void KEEPINRAM(MEMAddCycles)(int cycles) { _cpuCycles += cycles; }
int KEEPINRAM(MEMCyclesNow)(void) { return _cpuCycles; }
uint32_t MEMOpcodeAddress(void) { return _cpuOpcodeAt; }

// *******************************************************************************************
//
//                                          Setting up
//
// *******************************************************************************************

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

bool MEMInitialise(void) {
    steMemory.ram = _Allocate(MAX_RAM,false);steMemory.rom = _Allocate(MAX_ROM,false);
    return steMemory.ram != NULL && steMemory.rom != NULL;
}

void MEMSetSize(int k) { if (k == 512 || k == 1024 || k == 2048 || k == 4096) wantedSize = k; }
int MEMGetSize(void) { return wantedSize; }

/**
 * @brief      Use a ROM. Its header says where it goes.
 */
bool MEMSetROM(const uint8_t *data,uint32_t size) {
    if (size != 192 * 1024 && size != 256 * 1024) return false;
    const uint32_t base = (data[8] << 24) | (data[9] << 16) | (data[10] << 8) | data[11];
    if (base != 0xFC0000 && base != 0xE00000) return false;
    for (uint32_t i = 0;i < size;i++) MEM_BYTE(steMemory.rom,i) = data[i];
    steMemory.romSize = size;steMemory.romBase = base;
    return true;
}

static void _MakePages(void) {
    for (int i = 0;i < PAGES;i++) {
        const uint32_t a = i << 16;
        readPage[i] = writePage[i] = NULL;
        if (a - steMemory.romBase < steMemory.romSize) readPage[i] = steMemory.rom - steMemory.romBase;
        if (i != 0 && steMemory.isPlain && a < steMemory.ramSize) readPage[i] = writePage[i] = steMemory.ram;
    }
}

/**
 * @brief      TOS keeps its variables in the first 64K, so the supervisor reads them as quickly as the rest. A program
 *             can't use the first 2K of it, so for that each has to be looked at.
 */
static void KEEPINRAM(_ModeChanged)(void) { readPage[0] = writePage[0] = (cpu68k.s && steMemory.isPlain) ? steMemory.ram : NULL; }

void MEMSetConfig(uint8_t config) {
    static const uint8_t right[4] = { 0x4,0x5,0x8,0xA };                            // For 512K, 1, 2 and 4MB
    steMemory.config = config;
    const uint8_t c = config & 15,wanted = right[31 - __builtin_clz(steMemory.ramSize >> 19)];
    steMemory.isPlain = c == wanted || (bank[1] == 0 && (c & 12) == (wanted & 12)); // (An empty bank can be said to be anything.)
    _MakePages();
    CPUModeChanged = _ModeChanged;_ModeChanged();
}

void MEMReset(void) {
    steMemory.ramSize = wantedSize * 1024;
    lateCount = 0;
    bank[0] = (wantedSize >= 2048) ? 2048 * 1024 : 512 * 1024;
    bank[1] = steMemory.ramSize - bank[0];
    MEMSetConfig(0);
    memcpy(steMemory.ram,steMemory.rom,8);                                          // The ROM is there, whatever is written.
}

uint8_t MEMPeek(uint32_t a) {
    a &= 0xFFFFFF;
    if (readPage[a >> 16] != NULL) return MEM_BYTE(readPage[a >> 16],a);
    return (a < steMemory.ramSize) ? MEM_BYTE(steMemory.ram,a) : NOTHING;
}
void MEMPoke(uint32_t a,uint8_t d) { a &= 0xFFFFFF;if (a >= 8 && a < steMemory.ramSize) MEM_BYTE(steMemory.ram,a) = d; }

uint16_t KEEPINRAM(MEMReadDMA)(uint32_t a) {
    a &= 0xFFFFFE;
    const uint8_t *p = readPage[a >> 16];
    if (p != NULL) return MEM_WORD((uint8_t *)p,a);
    return (a < steMemory.ramSize) ? MEM_WORD(steMemory.ram,a) : 0xFFFF;
}
void KEEPINRAM(MEMWriteDMA)(uint32_t a,uint16_t d) {
    a &= 0xFFFFFE;
    if (a >= 8 && a < steMemory.ramSize) MEM_WORD(steMemory.ram,a) = d;
}
