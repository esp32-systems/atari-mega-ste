#pragma once
#include "storage_module.h"

//
//      Making directories on a disk, for floppies and the hard disk (atariste_disk.c).
//
void DSKShortName(const char *name,char *to,const uint8_t *entries,int count);      // An 8.3 name, that isn't there already
void DSKEntry(uint8_t *e,const char *name,int attributes,const FSOBJECTINFO *info,int cluster,uint32_t size);
