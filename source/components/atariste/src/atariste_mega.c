// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_mega.c
//      Purpose :   What a Mega STE has that an STE hasn't : the interrupt masks, a clock chip (RP5C15) and
//                  a second serial chip (Z85C30).
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <string.h>
#include <time.h>
#include "common_module.h"
#include "atariste_mega.h"

#define CLOCK_MODE      (13)                                                        // Its registers
#define CLOCK_24HOUR    (10)                                                        // In bank 1
#define FIRST_YEAR      (80)

void MSTReset(MEGASTE *m,bool isCold) {
    uint8_t clock[2][16];
    memcpy(clock,m->clock,sizeof(clock));                                           // (It has a battery.)
    const uint8_t second = isCold ? 0 : m->general[1];
    memset(m,0,sizeof(*m));
    memcpy(m->clock,clock,sizeof(clock));
    m->clock[1][CLOCK_24HOUR] = 1;m->clock[0][CLOCK_MODE] = 8;
    m->general[0] = 1;m->general[1] = second;                                       // TOS 2 crashes without that 1.
}

/**
 * @brief      Each level has a mask. The MFP's is in the VME bus's, though it isn't on it.
 */
int KEEPINRAM(MSTLevel)(const MEGASTE *m,bool mfp,bool frame,bool line) {
    if (mfp && (m->busMask & 0x40)) return 6;
    if (frame && (m->systemMask & 0x10)) return 4;
    if (line && (m->systemMask & 0x04)) return 2;
    return (m->system & (m->systemMask >> 1) & 1) ? 1 : 0;
}

void MSTSetControl(MEGASTE *m,uint8_t d) { m->control = (d & MEGA_16MHZ) ? d : d & ~MEGA_CACHE; } // The cache is only for 16MHz.

/**
 * @return     How quick the CPU is, in 16ths. At 16MHz without the cache it still waits for the memory, which is at
 *             8MHz, so what it gains depends on the program. This is about the middle.
 */
int MSTSpeed(const MEGASTE *m) {
    if (!(m->control & MEGA_16MHZ)) return 16;
    return (m->control & MEGA_CACHE) ? 32 : 20;
}

// *******************************************************************************************
//
//                                          The clock
//
// *******************************************************************************************

/**
 * @return     A register. The time is this computer's. Only 4 bits are connected.
 */
uint8_t MSTReadClock(MEGASTE *m,int reg) {
    const int bank = m->clock[0][CLOCK_MODE] & 1;
    if (reg >= CLOCK_MODE || bank == 1) return 0xF0 | m->clock[reg >= CLOCK_MODE ? 0 : 1][reg];
    const time_t now = time(NULL);
    const struct tm t = *localtime(&now);                                           // (Windows has no localtime_r.)
    const int year = (t.tm_year < FIRST_YEAR) ? 0 : t.tm_year - FIRST_YEAR;
    const int fields[] = { t.tm_sec,t.tm_min,t.tm_hour,0,t.tm_mday,t.tm_mon + 1,year };
    if (reg == 6) return 0xF0 | t.tm_wday;                                          // Then the others are out by one.
    const int n = (reg > 6) ? reg + 1 : reg;
    return 0xF0 | ((n & 1) ? fields[n / 2] / 10 % 10 : fields[n / 2] % 10);
}

void MSTWriteClock(MEGASTE *m,int reg,uint8_t d) {
    const int bank = (reg >= CLOCK_MODE) ? 0 : m->clock[0][CLOCK_MODE] & 1;
    if (bank == 1 || reg >= CLOCK_MODE) m->clock[bank][reg] = d & 15;               // (The time can't be changed.)
}

// *******************************************************************************************
//
//                              The second serial chip : nothing is plugged in
//
// *******************************************************************************************

/**
 * @param[in]  reg   0 and 2 are the two ports' control registers, 1 and 3 their data
 */
uint8_t MSTReadSerial(MEGASTE *m,int reg) {
    const int port = reg >> 1,at = m->serialAt[port];
    if (reg & 1) return 0;                                                          // Nothing comes.
    m->serialAt[port] = 0;
    switch (at) {
        case 0: case 4:     return 0x44;                                            // It can send, and has sent all.
        case 1: case 5:     return 0x07;
        case 2: case 6:     return m->serial[0][2];                                 // The vector, which both share
        case 12: case 13: case 15: return m->serial[port][at];
    }
    return 0;
}

void MSTWriteSerial(MEGASTE *m,int reg,uint8_t d) {
    const int port = reg >> 1,at = m->serialAt[port];
    if (reg & 1) return;                                                            // It is sent to nowhere.
    m->serialAt[port] = 0;
    if (at == 0) m->serialAt[port] = (d & 7) | (((d >> 3) & 7) == 1 ? 8 : 0);       // The next one's register
    else m->serial[(at == 2) ? 0 : port][at] = d;
}
