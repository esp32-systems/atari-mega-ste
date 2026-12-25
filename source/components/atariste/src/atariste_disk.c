// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_disk.c
//      Purpose :   What is in the floppy drives : images, and directories.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      An image is all in memory while it is in a drive, and is written back a little after the machine stops
//      writing to it.
//
//          .ST         The sectors, in order
//          .MSA        The same, each track packed. Its header is 5 words : $0E0F, sectors a track, sides - 1,
//                      first and last track. A track is its length, then its data : $E5, a byte, and a word is
//                      that many of the byte
//
//      A directory is made into a disk, as big as it needs to be up to 946K. It can't be written to.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "common_module.h"
#include "storage_module.h"
#include "atariste_machine.h"
#include "atariste_disk.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define SECTOR          (512)
#define MOST_SECTORS    (FDC_MAX_TRACK * 2 * 11)
#define MOST_BYTES      (MOST_SECTORS * SECTOR)
#define MSA_ID          (0x0E0F)
#define MSA_REPEAT      (0xE5)
#define SAVE_AFTER      (STE_CLOCK * 2)                                             // Cycles since it was last written to

typedef struct {
    char where[FS_MAXFILENAMESIZE + 1];
    bool isMSA;
    int64_t savedAt;                                                                // When it was last seen being written
} DRIVE;

static DRIVE drives[DSK_DRIVES];

static uint8_t *_Allocate(uint32_t size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static int _Word(const uint8_t *p) { return (p[0] << 8) | p[1]; }
static int _Little(const uint8_t *p) { return p[0] | (p[1] << 8); }
static void _SetLittle(uint8_t *p,int n) { p[0] = n;p[1] = n >> 8; }
static void _SetWord(uint8_t *p,int n) { p[0] = n >> 8;p[1] = n; }

// *******************************************************************************************
//
//                                          Images
//
// *******************************************************************************************

/**
 * @brief      Work out an .ST's tracks, sides and sectors. Its first sector says, but not always correctly.
 */
static bool _Geometry(FDCDISK *d,uint32_t size) {
    const int total = size / SECTOR,sectors = _Little(d->data + 0x18),sides = _Little(d->data + 0x1A);
    if (total == 0 || size % SECTOR != 0) return false;
    if (sectors >= 8 && sectors <= 11 && (sides == 1 || sides == 2) && total % (sectors * sides) == 0 && total / (sectors * sides) <= FDC_MAX_TRACK) {
        *d = (FDCDISK){ .data = d->data,.sectors = sectors,.sides = sides,.tracks = total / (sectors * sides) };
        return true;
    }
    for (int s = 2;s >= 1;s--) for (int n = 9;n <= 12;n++) {
        const int count = (n == 12) ? 8 : n;
        if (total % (count * s) != 0) continue;
        const int tracks = total / (count * s);
        if (tracks < ((s == 2) ? 78 : 40) || tracks > FDC_MAX_TRACK) continue;
        *d = (FDCDISK){ .data = d->data,.sectors = count,.sides = s,.tracks = tracks };
        return true;
    }
    return false;
}

static bool _Unpack(FDCDISK *d,const uint8_t *p,uint32_t size) {
    if (size < 10) return false;
    const uint8_t *end = p + size;
    const int sectors = _Word(p + 2),sides = _Word(p + 4) + 1,first = _Word(p + 6),last = _Word(p + 8),bytes = sectors * SECTOR;
    if (sectors < 1 || sectors > 11 || sides > 2 || last < first || last >= FDC_MAX_TRACK) return false;
    d->sectors = sectors;d->sides = sides;d->tracks = last + 1;
    p += 10;
    for (int t = first * sides;t < (last + 1) * sides;t++) {
        if (p + 2 > end) return false;
        const int length = _Word(p);
        p += 2;
        if (p + length > end) return false;
        uint8_t *to = d->data + t * bytes,*toEnd = to + bytes;
        const uint8_t *stop = p + length;
        if (length == bytes) { memcpy(to,p,bytes);p = stop;continue; }
        while (p < stop && to < toEnd) {
            if (*p != MSA_REPEAT) { *to++ = *p++;continue; }
            if (p + 4 > stop) return false;
            const int count = _Word(p + 2);
            if (count > toEnd - to) return false;
            memset(to,p[1],count);
            to += count;p += 4;
        }
        if (to != toEnd) return false;
        p = stop;
    }
    return true;
}

/**
 * @return     How big it is, packed into to.
 */
static uint32_t _Pack(const FDCDISK *d,uint8_t *to) {
    uint8_t *start = to;
    const int bytes = d->sectors * SECTOR;
    _SetWord(to,MSA_ID);_SetWord(to + 2,d->sectors);_SetWord(to + 4,d->sides - 1);_SetWord(to + 6,0);_SetWord(to + 8,d->tracks - 1);
    to += 10;
    for (int t = 0;t < d->tracks * d->sides;t++) {
        const uint8_t *p = d->data + t * bytes,*end = p + bytes;
        uint8_t *length = to,*most = to + 2 + bytes;
        to += 2;
        while (p < end && to < most) {
            int count = 1;
            while (p + count < end && p[count] == *p) count++;
            if (count < 4 && *p != MSA_REPEAT) { *to++ = *p++;continue; }
            if (to + 4 >= most) { to = most;break; }
            to[0] = MSA_REPEAT;to[1] = *p;_SetWord(to + 2,count);
            to += 4;p += count;
        }
        if (to >= most) { memcpy(length + 2,d->data + t * bytes,bytes);to = most; } // It is no smaller.
        _SetWord(length,(int)(to - length) - 2);
    }
    return (uint32_t)(to - start);
}

// *******************************************************************************************
//
//                                  A directory, as a disk
//
// *******************************************************************************************

#define FATS            (2)
#define FAT_SECTORS     (5)
#define ROOT_ENTRIES    (112)
#define CLUSTER         (2 * SECTOR)
#define FIRST_DATA      (1 + FATS * FAT_SECTORS + ROOT_ENTRIES * 32 / SECTOR)       // The sector
#define DEEPEST         (6)

typedef struct {
    uint8_t *data;
    int next,most;                                                                  // Clusters
    int missed;                                                                     // Files that there wasn't room for
} MAKING;

static uint8_t *_Cluster(MAKING *m,int n) { return m->data + FIRST_DATA * SECTOR + (n - 2) * CLUSTER; }

static void _SetFAT(MAKING *m,int n,int value) {
    uint8_t *p = m->data + SECTOR + n * 3 / 2;
    if (n & 1) { p[0] = (p[0] & 0x0F) | (value << 4);p[1] = value >> 4; }
    else { p[0] = value;p[1] = (p[1] & 0xF0) | ((value >> 8) & 15); }
}

/**
 * @brief      Take some clusters, all together.
 *
 * @return     The first, or 0 if there aren't enough.
 */
static int _Take(MAKING *m,int count) {
    if (count == 0 || m->next + count > m->most) return 0;
    const int first = m->next;
    for (int i = 0;i < count;i++) _SetFAT(m,first + i,(i == count - 1) ? 0xFFF : first + i + 1);
    m->next += count;
    return first;
}

/**
 * @brief      Make an 8.3 name, padded, that isn't in the directory already.
 */
void DSKShortName(const char *name,char *to,const uint8_t *entries,int count) {
    static const char allowed[] = "!#$%&'()-@^_`{}~";
    memset(to,' ',11);
    const char *dot = strrchr(name,'.');
    if (dot == name) dot = NULL;
    int n = 0;
    for (const char *p = name;*p != '\0' && p != dot && n < 8;p++) if (isalnum((uint8_t)*p) || strchr(allowed,*p)) to[n++] = toupper((uint8_t)*p);
    if (n == 0) to[n++] = '_';
    int e = 0;
    if (dot != NULL) for (const char *p = dot + 1;*p != '\0' && e < 3;p++) if (isalnum((uint8_t)*p) || strchr(allowed,*p)) to[8 + e++] = toupper((uint8_t)*p);
    for (int again = 1;again < 100;again++) {
        bool found = false;
        for (int i = 0;i < count && !found;i++) found = memcmp(entries + i * 32,to,11) == 0;
        if (!found) return;
        char end[4];
        const int length = snprintf(end,sizeof(end),"~%d",again % 100),at = (n > 8 - length) ? 8 - length : n;
        memcpy(to + at,end,length);
    }
}

void DSKEntry(uint8_t *e,const char *name,int attributes,const FSOBJECTINFO *info,int cluster,uint32_t size) {
    memcpy(e,name,11);
    e[11] = attributes;
    if (info != NULL) { _SetLittle(e + 22,info->time);_SetLittle(e + 24,info->date); }
    _SetLittle(e + 26,cluster);
    _SetLittle(e + 28,size);_SetLittle(e + 30,size >> 16);
}

/**
 * @brief      Put what is in a directory into one on the disk.
 *
 * @param      entries  Where it goes, with room for most
 * @param[in]  count    How many are there
 */
static void _AddDirectory(MAKING *m,const char *path,uint8_t *entries,int count,int most,int cluster,int depth) {
    FSOBJECTINFO info;
    int32_t h = FSOpenDirectory((char *)path),error;
    if (h < 0) return;
    while ((error = FSReadDirectory(h,&info)) == 0 || error == FSERR_BADNAME) {
        if (error != 0 || info.name[0] == '.' || info.isHidden) continue;
        char full[FS_MAXFILENAMESIZE + 1],name[11];
        if (snprintf(full,sizeof(full),"%s%s%s",path,(path[1] == '\0') ? "" : "/",info.name) >= (int)sizeof(full)) continue;
        if (count >= most) { m->missed++;continue; }
        DSKShortName(info.name,name,entries,count);
        if (info.isDirectory) {
            FSOBJECTINFO inside;                                                    // How many are in it, for how big to make it
            int files = 2;
            int32_t h2 = (depth < DEEPEST) ? FSOpenDirectory(full) : -1;
            if (h2 < 0) continue;
            while (FSReadDirectory(h2,&inside) == 0) files++;
            FSCloseDirectory(h2);
            const int clusters = (files * 32 + CLUSTER - 1) / CLUSTER,first = _Take(m,clusters);
            if (first == 0) { m->missed++;continue; }
            DSKEntry(entries + count++ * 32,name,0x10,&info,first,0);
            DSKEntry(_Cluster(m,first),".          ",0x10,&info,first,0);
            DSKEntry(_Cluster(m,first) + 32,"..         ",0x10,&info,cluster,0);
            _AddDirectory(m,full,_Cluster(m,first),2,clusters * CLUSTER / 32,first,depth + 1);
        } else {
            const int first = _Take(m,(info.size + CLUSTER - 1) / CLUSTER);
            if (first == 0 && info.size != 0) { m->missed++;continue; }
            int32_t f = FSOpenMode(full,FSMODE_READ);
            const bool ok = f >= 0 && (info.size == 0 || FSRead(f,_Cluster(m,first),info.size) == (int32_t)info.size);
            if (f >= 0) FSClose(f);
            if (ok) DSKEntry(entries + count++ * 32,name,0,&info,first,info.size); else m->missed++;
        }
    }
    FSCloseDirectory(h);
}

/**
 * @brief      Start a disk, with nothing on it.
 */
static void _Format(MAKING *m,FDCDISK *d) {
    m->data = d->data;m->next = 2;m->missed = 0;
    m->most = (MOST_SECTORS - FIRST_DATA) / 2 + 2;
}

/**
 * @brief      It has all that will be on it : make it the size that it needs to be.
 */
static void _Finish(MAKING *m,FDCDISK *d) {
    static uint32_t serial = 0x535445;                                              // The ROM sees by this that it is another disk.
    const int used = FIRST_DATA + (m->next - 2) * 2;
    d->sides = 2;d->tracks = 80;d->sectors = 9;
    if (used > 80 * 2 * 9) d->sectors = 10;
    if (used > 80 * 2 * 10) d->sectors = 11;
    if (used > 80 * 2 * 11) d->tracks = FDC_MAX_TRACK;
    uint8_t *b = d->data;
    serial += (uint32_t)COMClock() | 1;
    b[8] = serial;b[9] = serial >> 8;b[10] = serial >> 16;
    _SetLittle(b + 0x0B,SECTOR);b[0x0D] = 2;_SetLittle(b + 0x0E,1);b[0x10] = FATS;_SetLittle(b + 0x11,ROOT_ENTRIES);
    _SetLittle(b + 0x13,d->tracks * d->sides * d->sectors);b[0x15] = 0xF9;_SetLittle(b + 0x16,FAT_SECTORS);
    _SetLittle(b + 0x18,d->sectors);_SetLittle(b + 0x1A,d->sides);
    b[SECTOR] = 0xF9;b[SECTOR + 1] = b[SECTOR + 2] = 0xFF;
    memcpy(b + SECTOR * (1 + FAT_SECTORS),b + SECTOR,SECTOR * FAT_SECTORS);
    d->isProtected = true;
    if (m->missed != 0) LOG("There wasn't room on the disk for %d files",m->missed);
}

static uint8_t *_Root(FDCDISK *d) { return d->data + SECTOR * (1 + FATS * FAT_SECTORS); }

// *******************************************************************************************
//
//                                          The drives
//
// *******************************************************************************************

static void _Save(int n) {
    FDCDISK *d = &ste.fdc.disk[n];
    if (!d->changed || d->data == NULL) return;
    d->changed = false;
    uint32_t size = d->tracks * d->sides * d->sectors * SECTOR;
    uint8_t *data = d->data;
    if (drives[n].isMSA) {
        data = _Allocate(MOST_BYTES + 10 + FDC_MAX_TRACK * 4);
        if (data == NULL) { LOG("There is no memory to save %s",drives[n].where);return; }
        size = _Pack(d,data);
    }
    const int32_t f = FSOpenMode(drives[n].where,FSMODE_WRITE | FSMODE_CREATE);
    const bool ok = f >= 0 && FSWrite(f,data,size) == (int32_t)size;
    if (f < 0 || FSClose(f) < 0 || !ok) LOG("%s couldn't be saved",drives[n].where);
    if (data != d->data) free(data);
}

/**
 * @brief      Save any disk that has been written to, once it isn't being. Call it once a frame.
 */
void DSKUpdate(void) {
    HDDUpdate();
    for (int i = 0;i < DSK_DRIVES;i++) {
        if (!ste.fdc.disk[i].changed) { drives[i].savedAt = ste.clock;continue; }
        if (FDCIsBusy(&ste.fdc) || ste.fdc.motor) drives[i].savedAt = ste.clock;
        if (ste.clock - drives[i].savedAt > SAVE_AFTER) _Save(i);
    }
}
void DSKSaveAll(void) { HDDSave();for (int i = 0;i < DSK_DRIVES;i++) _Save(i); }

const char *DSKWhere(int n) { return (n == DSK_HARD) ? HDDWhere() : drives[n].where; }

/**
 * @brief      Change what is in a drive : what was there has been saved.
 */
static void _Use(int n,FDCDISK *d,const char *where,bool isMSA) {
    free(ste.fdc.disk[n].data);
    d->changed = false;d->inserted = ste.clock;
    ste.fdc.disk[n] = *d;
    snprintf(drives[n].where,sizeof(drives[n].where),"%s",where);
    drives[n].isMSA = isMSA;
}

/**
 * @return     false if it can't be used, and the drive has what it had.
 */
bool DSKInsert(int n,const char *path) {
    if (n == DSK_HARD) return HDDInsert(path);
    if (n < 0 || n >= DSK_DRIVES) return false;
    _Save(n);
    FDCDISK d = { .data = NULL };
    if (path[0] == '\0') { _Use(n,&d,"",false);return true; }
    if (strlen(path) > FS_MAXFILENAMESIZE) return false;
    FSOBJECTINFO info;
    memset(&info,0,sizeof(info));
    if (strcmp(path,"/") == 0) info.isDirectory = true; else if (FSStatus((char *)path,&info) < 0) return false;
    if (!info.isDirectory && (info.size > MOST_BYTES + 10 + FDC_MAX_TRACK * 4 || info.size < SECTOR)) return false;
    d.data = _Allocate(MOST_BYTES + 10 + FDC_MAX_TRACK * 4);
    if (d.data == NULL) return false;
    bool ok = true,isMSA = false;
    if (info.isDirectory) {
        MAKING m;
        _Format(&m,&d);
        _AddDirectory(&m,path,_Root(&d),0,ROOT_ENTRIES,0,0);
        _Finish(&m,&d);
    } else {
        const int32_t f = FSOpenMode((char *)path,FSMODE_READ);
        ok = f >= 0 && FSRead(f,d.data,info.size) == (int32_t)info.size;
        if (f >= 0) FSClose(f);
        if (ok && _Word(d.data) == MSA_ID) {
            uint8_t *packed = d.data;
            isMSA = true;
            d.data = _Allocate(MOST_BYTES);
            ok = d.data != NULL && _Unpack(&d,packed,info.size);
            free(packed);
        } else if (ok) ok = _Geometry(&d,info.size);
        d.isProtected = info.isProtected;
    }
    if (!ok) { free(d.data);return false; }
    _Use(n,&d,path,isMSA);
    return true;
}

/**
 * @brief      Put a disk in drive A : that runs a program as it starts, from its AUTO folder.
 */
bool DSKMakeProgram(const char *hostPath) {
    FILE *f = fopen(hostPath,"rb");
    if (f == NULL) return false;
    FDCDISK d = { .data = _Allocate(MOST_BYTES) };
    uint8_t *data = _Allocate(MOST_BYTES);
    const uint32_t size = (data == NULL) ? 0 : (uint32_t)fread(data,1,MOST_BYTES,f);
    fclose(f);
    MAKING m;
    bool ok = d.data != NULL && size != 0;
    if (ok) {
        _Format(&m,&d);
        const int folder = _Take(&m,1),first = _Take(&m,(size + CLUSTER - 1) / CLUSTER);
        ok = first != 0;
        if (ok) {
            DSKEntry(_Root(&d),"AUTO       ",0x10,NULL,folder,0);
            DSKEntry(_Cluster(&m,folder),".          ",0x10,NULL,folder,0);
            DSKEntry(_Cluster(&m,folder) + 32,"..         ",0x10,NULL,0,0);
            DSKEntry(_Cluster(&m,folder) + 64,"PROGRAM PRG",0,NULL,first,size);
            memcpy(_Cluster(&m,first),data,size);
            _Finish(&m,&d);
        }
    }
    free(data);
    if (!ok) { free(d.data);return false; }
    _Save(0);
    _Use(0,&d,"",false);
    return true;
}
