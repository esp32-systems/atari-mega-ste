// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_harddisk.c
//      Purpose :   The hard disk, C: onwards : an image, or a directory.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There is no hard disk controller. TOS has three vectors for using drives, and a small driver in the
//      cartridge port (cartridge/harddisk.s) puts its own there. It reads a word at one of the addresses below,
//      and that calls a function here, which looks at the 68000's stack for what is wanted. So any TOS can use
//      it, with nothing else to load.
//
//      An image has partitions as an Atari's has (GEM, BGM and XGM), or as a PC's (FAT16), or is only one. Each
//      is a drive. It is read and written as it is used.
//
//      A directory is made to look like a FAT16 partition, which can't be written to. Only its directories are
//      kept in memory. The FAT is worked out, as each file is in one piece, and files are read when wanted.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "atariste_machine.h"
#include "atariste_disk.h"
#include "cpu_module.h"
#include "harddisk_rom.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define SECTOR          (512)
#define MOST_DRIVES     (14)                                                        // C to P
#define MOST_RECORD     (8192)                                                      // The largest that TOS's sectors can be
#define CALLS           (0x800)                                                     // In the cartridge : reading them does something
#define BEFORE          (0x900)
#define BPBS            (0xA00)
#define BPB_SIZE        (32)
#define SYNC_AFTER      (STE_CLOCK)                                                 // Cycles since it was last written to

#define VECTORS         (0x472)                                                     // TOS's : hdv_bpb, hdv_rw, and hdv_mediach
#define BOOT_DRIVE      (0x446)
#define BUFFERS         (0x4B2)
#define DRIVES          (0x4C2)

#define BAD_SECTOR      (0xFFFFFFF8)                                                // TOS's errors
#define READ_ERROR      (0xFFFFFFF5)
#define WRITE_ERROR     (0xFFFFFFF6)
#define IS_PROTECTED    (0xFFFFFFF3)

typedef struct { uint32_t start,sectors;int record; } PARTITION;                    // In 512s, but record is bytes in one of TOS's

static char wanted[FS_MAXFILENAMESIZE + 1] = "",used[FS_MAXFILENAMESIZE + 1] = "";
static int32_t file = -1;                                                           // The image
static bool isProtected,isDirectory;
static int partitionCount = 0;
static PARTITION partitions[MOST_DRIVES];
static uint16_t bpbs[MOST_DRIVES][BPB_SIZE / 2];                                    // As TOS wants them
static uint32_t before[3];                                                          // TOS's own vectors
static uint8_t buffer[MOST_RECORD] __attribute__((aligned(64)));
static bool isInstalled;                                                            // Its driver is in, so it can be hidden
static bool written = false;
static int64_t writtenAt;

static void *_Allocate(void *old,uint32_t size) {
    #ifdef RUNTIME
    return realloc(old,size);
    #else
    return heap_caps_realloc(old,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static int _Little(const uint8_t *p) { return p[0] | (p[1] << 8); }
static void _SetLittle(uint8_t *p,int n) { p[0] = n;p[1] = n >> 8; }
static uint32_t _Long(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static uint32_t _LittleLong(const uint8_t *p) { return _Little(p) | ((uint32_t)_Little(p + 2) << 16); }

// *******************************************************************************************
//
//                                      A directory, as a disk
//
// *******************************************************************************************

#define CLUSTER         (2 * SECTOR)
#define ROOT_ENTRIES    (512)
#define ROOT_SECTORS    (ROOT_ENTRIES * 32 / SECTOR)
#define LEAST_CLUSTERS  (5000)                                                      // Any fewer would be FAT12 to a PC
#define MOST_CLUSTERS   (32500)                                                     // 32MB
#define DEEPEST         (8)

typedef struct { int first,count;uint32_t size;uint8_t *data;char *path; } PIECE;   // A file, or a directory if it has data

static PIECE *pieces = NULL;
static int pieceCount,pieceRoom,nextCluster,clusters,fatSectors,missed;
static uint8_t *root = NULL;
static int openPiece = -1;                                                          // The file that is open
static int32_t openFile = -1;

static void _Forget(void) {
    if (openFile >= 0) FSClose(openFile);
    openFile = openPiece = -1;
    for (int i = 0;i < pieceCount;i++) { free(pieces[i].data);free(pieces[i].path); }
    free(pieces);free(root);
    pieces = NULL;root = NULL;pieceCount = pieceRoom = 0;
}

/**
 * @brief      Give some clusters to a file or directory.
 *
 * @return     The piece, or -1 if there is no room.
 */
static int _Take(uint32_t size,const char *path) {
    const int count = (size + CLUSTER - 1) / CLUSTER;
    if (size > MOST_CLUSTERS * CLUSTER || nextCluster + count > MOST_CLUSTERS + 2) return -1;
    if (pieceCount == pieceRoom) {
        PIECE *more = _Allocate(pieces,(pieceRoom + 256) * sizeof(PIECE));
        if (more == NULL) return -1;
        pieces = more;pieceRoom += 256;
    }
    PIECE p = { .first = nextCluster,.count = count,.size = size };
    if (path != NULL) {
        if ((p.path = _Allocate(NULL,strlen(path) + 1)) == NULL) return -1;
        strcpy(p.path,path);
    } else {
        if ((p.data = _Allocate(NULL,count * CLUSTER)) == NULL) return -1;
        memset(p.data,0,count * CLUSTER);
    }
    pieces[pieceCount] = p;
    nextCluster += count;
    return pieceCount++;
}

static void _AddDirectory(const char *path,uint8_t *entries,int count,int most,int cluster,int depth) {
    FSOBJECTINFO info;
    int32_t h = FSOpenDirectory((char *)path),error;
    if (h < 0) return;
    while ((error = FSReadDirectory(h,&info)) == 0 || error == FSERR_BADNAME) {
        if (error != 0 || info.name[0] == '.' || info.isHidden) continue;
        char full[FS_MAXFILENAMESIZE + 1],name[11];
        if (snprintf(full,sizeof(full),"%s%s%s",path,(path[1] == '\0') ? "" : "/",info.name) >= (int)sizeof(full) || count >= most) { missed++;continue; }
        DSKShortName(info.name,name,entries,count);
        if (!info.isDirectory) {
            const int n = (info.size == 0) ? 0 : _Take(info.size,full);
            if (n < 0) { missed++;continue; }
            DSKEntry(entries + count++ * 32,name,1,&info,(info.size == 0) ? 0 : pieces[n].first,info.size); // (1 : read only)
            continue;
        }
        FSOBJECTINFO inside;                                                        // How many are in it, for how big to make it
        int files = 2;
        int32_t h2 = (depth < DEEPEST) ? FSOpenDirectory(full) : -1;
        if (h2 < 0) { missed++;continue; }
        while (FSReadDirectory(h2,&inside) == 0) files++;
        FSCloseDirectory(h2);
        const int n = _Take(files * 32,NULL);
        if (n < 0) { missed++;continue; }
        uint8_t *data = pieces[n].data;                                             // (pieces may move.)
        const int first = pieces[n].first,room = pieces[n].count * CLUSTER / 32;
        DSKEntry(entries + count++ * 32,name,0x10,&info,first,0);
        DSKEntry(data,".          ",0x10,&info,first,0);
        DSKEntry(data + 32,"..         ",0x10,&info,cluster,0);
        _AddDirectory(full,data,2,room,first,depth + 1);
    }
    FSCloseDirectory(h);
}

static bool _UseDirectory(const char *path) {
    root = _Allocate(NULL,ROOT_SECTORS * SECTOR);
    if (root == NULL) return false;
    memset(root,0,ROOT_SECTORS * SECTOR);
    nextCluster = 2;missed = 0;
    _AddDirectory(path,root,0,ROOT_ENTRIES,0,0);
    if (missed != 0) LOG("%d files wouldn't fit on the hard disk",missed);
    clusters = nextCluster - 2;
    if (clusters < LEAST_CLUSTERS) clusters = LEAST_CLUSTERS;
    fatSectors = ((clusters + 2) * 2 + SECTOR - 1) / SECTOR;
    partitions[0] = (PARTITION){ 0,1 + fatSectors * 2 + ROOT_SECTORS + clusters * 2,SECTOR };
    partitionCount = 1;isDirectory = isProtected = true;
    return true;
}

/**
 * @return     The piece that has a cluster, or -1.
 */
static int _Piece(int cluster) {
    int low = 0,high = pieceCount - 1;
    while (low <= high) {
        const int n = (low + high) / 2;
        if (cluster < pieces[n].first) high = n - 1;
        else if (cluster >= pieces[n].first + pieces[n].count) low = n + 1;
        else return n;
    }
    return -1;
}

static bool _ReadPiece(int n,uint32_t at,uint8_t *to) {
    PIECE *p = &pieces[n];
    if (p->data != NULL) { memcpy(to,p->data + at,SECTOR);return true; }
    if (at >= p->size) return true;
    if (openPiece != n) {
        if (openFile >= 0) FSClose(openFile);
        openFile = FSOpenMode(p->path,FSMODE_READ);
        openPiece = (openFile >= 0) ? n : -1;
        if (openFile < 0) return false;
    }
    const uint32_t size = (p->size - at < SECTOR) ? p->size - at : SECTOR;
    if (FSTell(openFile) != (int32_t)at && FSSeek(openFile,at) < 0) return false;
    return FSRead(openFile,to,size) == (int32_t)size;
}

/**
 * @brief      Make a sector of a directory's disk.
 */
static bool _MakeSector(uint32_t sector,uint8_t *to) {
    memset(to,0,SECTOR);
    if (sector == 0) {
        _SetLittle(to + 0x0B,SECTOR);to[0x0D] = 2;_SetLittle(to + 0x0E,1);to[0x10] = 2;_SetLittle(to + 0x11,ROOT_ENTRIES);
        _SetLittle(to + 0x13,partitions[0].sectors);to[0x15] = 0xF8;_SetLittle(to + 0x16,fatSectors);
        return true;
    }
    sector -= 1;
    if (sector < (uint32_t)fatSectors * 2) {
        const int from = (sector % fatSectors) * (SECTOR / 2);
        for (int i = 0;i < SECTOR / 2;i++) {
            const int c = from + i,n = (c < 2) ? -1 : _Piece(c);
            _SetLittle(to + i * 2,(c == 0) ? 0xFFF8 : (c == 1) ? 0xFFFF : (n < 0) ? 0 : (c == pieces[n].first + pieces[n].count - 1) ? 0xFFFF : c + 1);
        }
        return true;
    }
    sector -= fatSectors * 2;
    if (sector < ROOT_SECTORS) { memcpy(to,root + sector * SECTOR,SECTOR);return true; }
    sector -= ROOT_SECTORS;
    const int n = _Piece(2 + sector / 2);
    return n < 0 || _ReadPiece(n,sector * SECTOR - (pieces[n].first - 2) * CLUSTER,to);
}

// *******************************************************************************************
//
//                                            Images
//
// *******************************************************************************************

/**
 * @brief      Read some 512s, from the start of the image or directory.
 */
static bool _Read(uint32_t sector,int count,uint8_t *to) {
    if (isDirectory) {
        for (int i = 0;i < count;i++) if (!_MakeSector(sector + i,to + i * SECTOR)) return false;
        return true;
    }
    return FSSeek(file,sector * SECTOR) >= 0 && FSRead(file,to,count * SECTOR) == count * SECTOR;
}

/**
 * @brief      Is there a FAT16 partition here that TOS can use ? If so, it is another drive.
 */
static void _AddPartition(uint32_t start,uint32_t size) {
    static uint8_t b[SECTOR] __attribute__((aligned(64)));
    if (partitionCount >= MOST_DRIVES || size < 16 || !_Read(start,1,b)) return;
    const int record = _Little(b + 0x0B),perCluster = b[0x0D],reserved = _Little(b + 0x0E),fats = b[0x10];
    const int entries = _Little(b + 0x11),fat = _Little(b + 0x16);
    uint32_t sectors = _Little(b + 0x13);
    if (sectors == 0) sectors = _LittleLong(b + 0x20);
    const bool isRight = record >= SECTOR && record <= MOST_RECORD && (record & (record - 1)) == 0 && perCluster != 0 && reserved != 0 && fat != 0;
    if (!isRight || fats != 2) { LOG("Partition %d on the hard disk isn't one that TOS can read",partitionCount + 1);return; }
    if ((uint64_t)sectors * (record / SECTOR) > size) sectors = size / (record / SECTOR);
    const int root_ = entries * 32 / record,fat2 = reserved + fat,data = fat2 + fat + root_;
    if (sectors <= (uint32_t)data) return;
    uint32_t count = (sectors - data) / perCluster;
    if (count > 0xFFF0) count = 0xFFF0;
    const uint16_t bpb[9] = { record,perCluster,record * perCluster,root_,fat,fat2,data,count,1 }; // (1 : FAT16)
    memcpy(bpbs[partitionCount],bpb,sizeof(bpb));
    partitions[partitionCount++] = (PARTITION){ start,sectors * (record / SECTOR),record };
}

static bool _IsKind(const uint8_t *entry,const char *kind) { return (entry[0] & 1) && memcmp(entry + 1,kind,3) == 0; }

/**
 * @brief      Look for the partitions in an image.
 */
static void _FindPartitions(uint32_t size) {
    static uint8_t b[SECTOR] __attribute__((aligned(64)));
    if (!_Read(0,1,b)) return;
    bool isAtari = false;
    for (int i = 0;i < 4;i++) {                                                     // An Atari's
        const uint8_t *e = b + 0x1C6 + i * 12;
        if (!_IsKind(e,"GEM") && !_IsKind(e,"BGM") && !_IsKind(e,"XGM")) continue;
        const uint32_t start = _Long(e + 4),sectors = _Long(e + 8);
        if (start == 0 || start >= size) continue;
        isAtari = true;
        if (!_IsKind(e,"XGM")) { _AddPartition(start,(sectors > size - start) ? size - start : sectors);continue; }
        uint32_t next = start;                                                      // More of them, in a chain
        for (int n = 0;n < MOST_DRIVES && next < size;n++) {
            static uint8_t x[SECTOR] __attribute__((aligned(64)));
            if (!_Read(next,1,x)) break;
            uint32_t after = 0;
            const uint32_t here = next;
            for (int j = 0;j < 4;j++) {
                const uint8_t *f = x + 0x1C6 + j * 12;
                if (_IsKind(f,"GEM") || _IsKind(f,"BGM")) _AddPartition(here + _Long(f + 4),_Long(f + 8));
                if (_IsKind(f,"XGM")) after = start + _Long(f + 4);
            }
            if (after == 0) break;
            next = after;
        }
    }
    if (isAtari) return;
    if (b[510] == 0x55 && b[511] == 0xAA) {                                         // A PC's
        bool isPC = false;
        for (int i = 0;i < 4;i++) {
            const uint8_t *e = b + 0x1BE + i * 16;
            const uint32_t start = _LittleLong(e + 8),sectors = _LittleLong(e + 12);
            if ((e[0] & 0x7F) != 0 || (e[4] != 4 && e[4] != 6 && e[4] != 14) || start == 0 || start >= size) continue;
            isPC = true;
            _AddPartition(start,(sectors > size - start) ? size - start : sectors);
        }
        if (isPC) return;
    }
    _AddPartition(0,size);                                                          // It may be only one, with no table.
}

static void _Close(void) {
    if (file >= 0) FSClose(file);
    file = -1;written = false;
    _Forget();
    partitionCount = 0;isDirectory = isProtected = false;
    used[0] = '\0';
}

// *******************************************************************************************
//
//                                 What the rest of the emulator uses
//
// *******************************************************************************************

bool HDDInsert(const char *path) {
    FSOBJECTINFO info;
    if (strlen(path) > FS_MAXFILENAMESIZE) return false;
    if (path[0] != '\0' && strcmp(path,"/") != 0) {
        if (FSStatus((char *)path,&info) < 0 || (!info.isDirectory && info.size < 32 * SECTOR)) return false;
    }
    strcpy(wanted,path);
    return true;
}

const char *HDDWhere(void) { return wanted; }

/**
 * @brief      Use what is wanted. A directory is read again, as it may have changed.
 */
void HDDReset(void) {
    const bool isSame = strcmp(wanted,used) == 0 && !isDirectory;
    if (isSame) { HDDSave();return; }
    _Close();
    if (wanted[0] == '\0') return;
    FSOBJECTINFO info;
    memset(&info,0,sizeof(info));
    if (strcmp(wanted,"/") == 0) info.isDirectory = true; else if (FSStatus(wanted,&info) < 0) { LOG("There is no %s",wanted);return; }
    if (info.isDirectory) {
        if (_UseDirectory(wanted)) { partitionCount = 0;_AddPartition(0,partitions[0].sectors); }
    } else {
        file = FSOpenMode(wanted,FSMODE_READ | FSMODE_WRITE);
        if (file < 0) { file = FSOpenMode(wanted,FSMODE_READ);isProtected = true; }
        if (file < 0) { LOG("%s can't be opened",wanted);return; }
        FSFastSeek(file);
        _FindPartitions(info.size / SECTOR);
    }
    strcpy(used,wanted);
    LOG("The hard disk has %d drive%s",partitionCount,(partitionCount == 1) ? "" : "s");
}

/**
 * @brief      The 68000's RESET, which TOS does as it starts, so the driver is wanted again.
 */
void HDDResetDevice(void) { isInstalled = false; }

void HDDSave(void) {
    if (written && file >= 0 && FSSync(file) < 0) LOG("The hard disk couldn't be saved");
    written = false;
}

void HDDUpdate(void) { if (written && ste.clock - writtenAt > SYNC_AFTER) HDDSave(); }

// *******************************************************************************************
//
//                                  The cartridge, and its calls
//
// *******************************************************************************************

static uint32_t _Peek(uint32_t a,int bytes) {
    uint32_t n = 0;
    while (bytes-- > 0) n = (n << 8) | MEMPeek(a++);
    return n;
}
static void _Poke(uint32_t a,uint32_t n,int bytes) { while (bytes-- > 0) MEMPoke(a++,n >> (bytes * 8)); }

static int _MostRecord(void) {
    int most = SECTOR;
    for (int i = 0;i < partitionCount;i++) if (partitions[i].record > most) most = partitions[i].record;
    return most;
}

#define BUFFER_HEAD     (20)
#define BUFFER_COUNT    (4)                                                         // Two for FATs, and two for the rest

/**
 * @brief      TOS's own buffers are for 512 bytes. A large partition needs more, so these replace them.
 *
 *             Each starts with : the next (long), its drive or -1, three words of what it has, a long, and where the
 *             data is (long).
 */
static void _MakeBuffers(uint32_t at) {
    const int record = _MostRecord();
    for (int i = 0;i < BUFFER_COUNT;i++) {
        const uint32_t head = at + i * BUFFER_HEAD;
        _Poke(head,(i & 1) ? 0 : head + BUFFER_HEAD,4);
        _Poke(head + 4,0xFFFF,2);_Poke(head + 6,0,4);_Poke(head + 10,0,2);_Poke(head + 12,0,4);
        _Poke(head + 16,at + BUFFER_COUNT * BUFFER_HEAD + i * record,4);
    }
    _Poke(BUFFERS,at,4);_Poke(BUFFERS + 4,at + 2 * BUFFER_HEAD,4);
}

static void _Install(void) {
    const uint32_t at = cpu68k.r[0];
    cpu68k.r[0] = 0;
    if (_MostRecord() > SECTOR) {
        if (at == 0 || (int32_t)at < 0) { LOG("There is no memory for the hard disk's buffers");return; }
        _MakeBuffers(at);
    }
    for (int i = 0;i < 3;i++) {
        const uint32_t vector = VECTORS + ((i == 2) ? 12 : i * 4);                  // (hdv_boot is between them.)
        before[i] = _Peek(vector,4);
        _Poke(vector,(harddiskROM[HARDDISK_TABLE / 2 + i * 2] << 16) | harddiskROM[HARDDISK_TABLE / 2 + i * 2 + 1],4);
    }
    _Poke(DRIVES,_Peek(DRIVES,4) | (((1u << partitionCount) - 1) << 2),4);
    const int drive = (ste.fdc.disk[0].data == NULL) ? 2 : 0;                       // AUTO and the desktop's settings are on C:
    _Poke(BOOT_DRIVE,drive,2);
    cpu68k.r[0] = drive;isInstalled = true;
}

/**
 * @brief      Read or write for TOS. The stack has : the return address, 1 to write, where, how many, the first, the
 *             drive, and the first as a long if the word is -1.
 */
static uint32_t _Transfer(uint32_t stack,const PARTITION *p) {
    const bool toDisk = _Peek(stack + 4,2) & 1;
    uint32_t at = _Peek(stack + 6,4) & 0xFFFFFF,first = _Peek(stack + 12,2);
    const int count = _Peek(stack + 10,2),each = p->record / SECTOR;
    if (first == 0xFFFF) first = _Peek(stack + 16,4);
    if (at == 0) return 0;                                                          // It is saying that a disk was changed.
    if (((uint64_t)first + count) * each > p->sectors) return BAD_SECTOR;
    if (toDisk && isProtected) return IS_PROTECTED;
    const int most = MOST_RECORD / p->record;                                       // As many at once as there is room for
    for (int i = 0,some;i < count;i += some,at += some * p->record) {
        some = (count - i < most) ? count - i : most;
        const uint32_t sector = p->start + (first + i) * each;
        const int size = some * p->record;
        if (toDisk) {
            for (int n = 0;n < size;n++) buffer[n] = MEMPeek(at + n);
            if (FSSeek(file,sector * SECTOR) < 0 || FSWrite(file,buffer,size) != size) return WRITE_ERROR;
            written = true;writtenAt = ste.clock;
        } else {
            if (!_Read(sector,some * each,buffer)) return READ_ERROR;
            for (int n = 0;n < size;n++) MEMPoke(at + n,buffer[n]);
        }
    }
    return 0;
}

/**
 * @return     0 if it was for the hard disk, and D0 has the answer.
 */
static int _Call(int n) {
    const uint32_t stack = cpu68k.r[15];
    if (n == 0) { cpu68k.r[0] = (_MostRecord() > SECTOR) ? BUFFER_COUNT * (BUFFER_HEAD + _MostRecord()) : 0;return 0; }
    if (n == 1) { _Install();return 0; }
    if (n > 4) return 0xFFFF;
    const int drive = (int)_Peek(stack + ((n == 3) ? 14 : 4),2) - 2;
    if (drive < 0 || drive >= partitionCount) return 0xFFFF;
    cpu68k.r[0] = (n == 2) ? 0xFA0000 + BPBS + drive * BPB_SIZE : (n == 3) ? _Transfer(stack,&partitions[drive]) : 0;
    return 0;
}

/**
 * @brief      Read the cartridge port. With no hard disk there is nothing in it.
 */
uint16_t HDDReadCartridge(uint32_t a,bool isWord) {
    a &= 0x1FFFE;
    if (partitionCount == 0 || (isInstalled && a < 4)) return 0xFFFF;                // (Or the desktop has an icon for it.)
    if (a < sizeof(harddiskROM)) return harddiskROM[a / 2];
    if (a >= CALLS && a < CALLS + 16) return isWord ? _Call((a - CALLS) / 2) : 0xFFFF;
    if (a >= BEFORE && a < BEFORE + 12) return before[(a - BEFORE) / 4] >> ((a & 2) ? 0 : 16);
    if (a >= BPBS && a < BPBS + sizeof(bpbs)) return bpbs[(a - BPBS) / BPB_SIZE][((a - BPBS) % BPB_SIZE) / 2];
    return 0xFFFF;
}
