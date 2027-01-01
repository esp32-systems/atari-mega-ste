// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tos.c
//      Purpose :   Which TOS is used.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each model has a list of ROMs, best first, and the first that is there is used, unless the menu
//      says another. EmuTOS, which is free, is the last. A ROM's own header says where in memory it goes, so any that
//      is 192K or 256K can be used, if its version is for that machine :
//
//          192K, at $FC0000        ST only : 1.00, 1.02, 1.04, and EmuTOS's 192K
//          256K, at $E00000        1.06 and 1.62 are for the STE only. 2.06, and EmuTOS's 256K, are for either
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include "menu.h"
#include "atariste_machine.h"
#include "roms_module.h"
#include "control_module.h"

static const char *best[STE_MODELS][6] = {
    { "tos102uk.img","tos104uk.img","tos100uk.img","tos100us.img","etos192uk.img",NULL },
    { "tos162uk.img","tos106uk.img","tos206uk.img","etos256uk.img",NULL },
    { "tos206uk.img","etos256uk.img",NULL }
};

static char wanted[STE_MODELS][ROM_NAME],used[ROM_NAME] = "";

const char *TOSGetName(void) { return used; }
const char *TOSGetWanted(int model) { return wanted[model]; }
void TOSSetWanted(int model,const char *name) { snprintf(wanted[model],ROM_NAME,"%s",(strcasecmp(name,"auto") == 0) ? "" : name); }

static bool _Use(ROMFILE *rom) {
    const bool ok = MEMSetROM(rom->data,rom->size);
    if (ok) snprintf(used,sizeof(used),"%s",rom->name);
    ROMFree(rom);
    return ok;
}

static bool _Load(const char *name) {
    static const uint32_t sizes[] = { 192 * 1024,256 * 1024 };
    for (int i = 0;i < 2 && name[0] != '\0';i++) {
        ROMFILE rom = { name,sizes[i] };
        if (ROMTryAgain("atari-mega-ste",&rom)) return _Use(&rom);
    }
    return false;
}

/**
 * @brief      Get the model's ROM ready for a reset.
 *
 * @return     false if there is none : the one there was is still there.
 */
bool TOSUse(void) {
    const int model = STEGetModel();
    if (_Load(wanted[model])) return true;
    if (wanted[model][0] != '\0') LOG("%s can't be used",wanted[model]);
    for (int i = 0;best[model][i] != NULL;i++) if (_Load(best[model][i])) return true;
    return false;
}

/**
 * @brief      The first time : if there are none, wait for the free one to be put there.
 */
bool TOSStart(void) {
    if (!TOSUse()) {
        ROMFILE roms[STE_MODELS][2] = { { { "etos192uk.img",192 * 1024 } },{ { "etos256uk.img",256 * 1024 } },
                                           { { "etos256uk.img",256 * 1024 } } };
        ROMFILE *tos = roms[STEGetModel()];
        CTLSetWaiting(true);
        if (!ROMLoad("atari-mega-ste",tos,CTLUpdate) || !_Use(&tos[0])) return false;
        CTLSetWaiting(false);
    }
    LOG("Using %s",used);
    return true;
}

/**
 * @brief      The next in the model's list that is there, for the menu. After the last is "", the best there is.
 */
void TOSNextWanted(int model,int direction) {
    int count = 0,at = -1;
    while (best[model][count] != NULL) { if (strcmp(best[model][count],wanted[model]) == 0) at = count;count++; }
    for (int i = 0;i <= count;i++) {
        at += direction;
        if (at >= count) at = -1;
        if (at < -1) at = count - 1;
        if (at < 0) { wanted[model][0] = '\0';return; }
        ROMFILE rom = { best[model][at],(model == MODEL_ST) ? 192 * 1024 : 256 * 1024 }; // (All of each list are.)
        if (ROMTryAgain("atari-mega-ste",&rom)) { ROMFree(&rom);TOSSetWanted(model,best[model][at]);return; }
    }
}
