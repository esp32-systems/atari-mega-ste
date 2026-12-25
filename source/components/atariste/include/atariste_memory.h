// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_memory.h
//      Purpose :   The STE's memory : RAM, ROM, and where they are.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

//
//      Memory is kept as words, as this processor has them, so a word is read as it is. A byte is at its
//      address with the lowest bit changed, and a long word has its halves the other way round.
//
#define MEM_BYTE(p,a)   ((p)[(a) ^ 1])
#define MEM_WORD(p,a)   (*(uint16_t *)((p) + (a)))

typedef struct {
    uint8_t *ram,*rom;
    uint32_t ramSize,romSize,romBase;                                               // Bytes
    uint8_t config;                                                                 // $FF8001 : how much the MMU thinks there is
    bool isPlain;                                                                   // It is right, so RAM is just where it seems
} STEMEMORY;
extern STEMEMORY steMemory;

bool MEMInitialise(void);                                                           // Early : it is the most there can be
void MEMSetSize(int k);                                                             // 512, 1024, 2048 or 4096, from the next reset
int MEMGetSize(void);
bool MEMSetROM(const uint8_t *data,uint32_t size);                                  // As in the file. false : it can't be one
void MEMReset(void);
void MEMSetConfig(uint8_t config);
uint8_t MEMPeek(uint32_t address);                                                  // For the debugger : not the chips
void MEMPoke(uint32_t address,uint8_t d);
uint16_t MEMReadDMA(uint32_t address);                                              // What a chip reads, and writes
void MEMWriteDMA(uint32_t address,uint16_t d);
int MEMAccessCycles(bool isWrite);                                                  // In a chip : the CPU's cycles until it is done with it
int MEMLateWrites(void);                                                            // To what the CPU had already fetched
void MEMDoLateWrites(int count);
void MEMAddCycles(int cycles);                                                      // It has to wait.
int MEMCyclesNow(void);                                                             // Since CPUExecute() started
uint32_t MEMOpcodeAddress(void);
