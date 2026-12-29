// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      wd1772.c
//      Purpose :   WD1772 : the disk controller, with two drives.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A disk turns 5 times a second, and has 6250 bytes on each track. So there is a byte each 32us, which is
//      256 of the CPU's cycles. Where the disk has turned to is worked out from the time, and each stage of a
//      command says when the next is : stepping, finding a sector, then each 16 bytes of it, as that is what the
//      ST's DMA moves at once.
//
//      A disk is only its sectors, so what is between them is made up : they are as the ROM formats them. Copy
//      protection that needs a track to be odd doesn't work.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "wd1772_module.h"

#define NEVER           (INT64_MAX / 2)
#define EMPTY_WAIT      (10 * MS)                                                   // Before an empty drive gives up
#define BYTE            (256)                                                       // Cycles
#define TRACK_BYTES     (6250)
#define TURN            (TRACK_BYTES * BYTE)
#define MS              (8021)
#define FAST            (32)                                                        // How much quicker, then
#define BLOCK           (16)                                                        // Bytes moved at once
#define FIRST_SECTOR    (60)                                                        // Bytes after the index
#define SECTOR_BYTES    (614)                                                       // One, with its gaps, if there is room
#define ID_AT           (15)                                                        // From its start : its ID's mark
#define DATA_AT         (60)                                                        // and its data
#define MOTOR_TURNS     (10)                                                        // It stops after these
#define CHANGE_CYCLES   (4000000)                                                   // A new disk covers the notch as it goes in.

enum { BUSY = 1,INDEX = 2,DATA_REQUEST = 2,TRACK_0 = 4,LOST = 4,BAD_CRC = 8,NOT_FOUND = 16,SPUN_UP = 32,PROTECTED = 64,MOTOR = 128 };
enum { IDLE,START,STEP,VERIFY,FIND,MOVE,FAIL };

bool FDCInitialise(FDC *f) {
    f->buffer = malloc(TRACK_BYTES + 64);
    return f->buffer != NULL;
}

/**
 * @brief      The track and data registers aren't changed, only by turning it on. F29 Retaliator uses the RESET instruction,
 *             and then seeks track 0 from where the head was.
 */
void FDCReset(FDC *f) {
    f->status = f->command = 0;f->sector = 1;
    f->interrupt = f->motor = false;
    f->stage = IDLE;f->direction = 1;f->next = f->motorOff = f->indexAt = NEVER;
}

void FDCSelect(FDC *f,int drive,int side) { f->drive = drive;f->side = side; }
bool FDCIsBusy(const FDC *f) { return f->stage != IDLE; }

static FDCDISK *_Disk(FDC *f) { return (f->drive < 0 || f->disk[f->drive].data == NULL) ? NULL : &f->disk[f->drive]; }
static int _Head(const FDC *f) { return (f->drive < 0) ? 0 : f->head[f->drive]; }

static void _Wait(FDC *f,int stage,int64_t cycles,int64_t now) {
    f->stage = stage;
    f->next = now + (f->isFast ? cycles / FAST + 64 : cycles);
}

static void _Finish(FDC *f,int64_t now) {
    f->stage = IDLE;f->next = NEVER;f->status &= ~BUSY;
    f->interrupt = true;
    f->motorOff = now + MOTOR_TURNS * (int64_t)TURN;
}

// *******************************************************************************************
//
//                                          The track
//
// *******************************************************************************************

static int _Spacing(const FDCDISK *d) {
    const int room = (TRACK_BYTES - FIRST_SECTOR) / d->sectors;
    return (room < SECTOR_BYTES) ? room : SECTOR_BYTES;
}

/**
 * @return     Cycles until the disk has turned to a byte of its track.
 */
static int _Until(int byte,int64_t now) {
    int wait = byte * BYTE - (int)(now % TURN);
    return (wait < 0) ? wait + TURN : wait;
}

static bool _HasTrack(const FDC *f,const FDCDISK *d) { return d != NULL && _Head(f) < d->tracks && f->side < d->sides; }

static uint8_t *_Sector(const FDC *f,const FDCDISK *d,int sector) {
    if (!_HasTrack(f,d) || sector < 1 || sector > d->sectors) return NULL;
    return d->data + ((_Head(f) * d->sides + f->side) * d->sectors + sector - 1) * FDC_SECTOR;
}

static int _CRC(const uint8_t *p,int count) {
    int crc = 0xFFFF;
    while (count-- > 0) {
        crc ^= *p++ << 8;
        for (int i = 0;i < 8;i++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
        crc &= 0xFFFF;
    }
    return crc;
}

static void _MakeID(const FDC *f,uint8_t *to,int sector) {                          // 3 marks, FE, 4 bytes, the CRC
    memset(to,0xA1,3);
    to[3] = 0xFE;to[4] = _Head(f);to[5] = f->side;to[6] = sector;to[7] = 2;
    const int crc = _CRC(to,8);
    to[8] = crc >> 8;to[9] = crc;
}

static void _MakeTrack(const FDC *f,const FDCDISK *d) {
    uint8_t *b = f->buffer;
    memset(b,0x4E,TRACK_BYTES);
    if (!_HasTrack(f,d)) return;
    for (int s = 1;s <= d->sectors;s++) {
        uint8_t *p = b + FIRST_SECTOR + (s - 1) * _Spacing(d);
        memset(p,0,ID_AT - 3);
        _MakeID(f,p + ID_AT - 3,s);
        memset(p + DATA_AT - 16,0,12);memset(p + DATA_AT - 4,0xA1,3);
        p[DATA_AT - 1] = 0xFB;
        memcpy(p + DATA_AT,_Sector(f,d,s),FDC_SECTOR);
        const int crc = _CRC(p + DATA_AT - 4,FDC_SECTOR + 4);
        p[DATA_AT + FDC_SECTOR] = crc >> 8;p[DATA_AT + FDC_SECTOR + 1] = crc;
    }
}

/**
 * @brief      A track has been written : find the sectors in it. The disk stays the shape that it was.
 */
static void _UseTrack(FDC *f,FDCDISK *d) {
    uint8_t *p = f->buffer,*end = p + TRACK_BYTES;
    int sector = 0;
    for (;p < end - 4;p++) {
        if (*p == 0xFE && p[-(p > f->buffer)] == 0xF5) sector = p[3];
        if ((*p == 0xFB || *p == 0xF8) && p[-(p > f->buffer)] == 0xF5 && p + 1 + FDC_SECTOR <= end) {
            uint8_t *to = _Sector(f,d,sector);
            if (to != NULL) { memcpy(to,p + 1,FDC_SECTOR);d->changed = true; }
            p += FDC_SECTOR;
        }
    }
}

// *******************************************************************************************
//
//                                         Commands
//
// *******************************************************************************************

/**
 * @brief      There is no disk. A real one waits for ever, as no index comes, and the ROMs give it half a minute as they
 *             start. This gives up at once, whatever speed the disks are.
 */
static void _NoDisk(FDC *f,int64_t now) { f->stage = FAIL;f->next = now + EMPTY_WAIT; }

/**
 * @brief      Look for a sector (or for any, if it is 0), and wait until it comes round.
 */
static void _Find(FDC *f,int sector,int64_t now) {
    FDCDISK *d = _Disk(f);
    if (d == NULL) { _NoDisk(f,now);return; }
    if (sector == 0 && _HasTrack(f,d)) {
        int best = TURN;
        for (int s = 1;s <= d->sectors;s++) {
            const int wait = _Until(FIRST_SECTOR + (s - 1) * _Spacing(d) + ID_AT + 7,now);
            if (wait < best) { best = wait;f->count = s; }
        }
        _Wait(f,FIND,best,now);
        return;
    }
    if (_Sector(f,d,sector) == NULL || f->track != _Head(f)) { _Wait(f,FAIL,5 * (int64_t)TURN,now);return; }
    _Wait(f,FIND,_Until(FIRST_SECTOR + (sector - 1) * _Spacing(d) + DATA_AT,now),now);
}

static void _StartMoving(FDC *f,uint8_t *from,int count,int64_t now) {
    f->from = from;f->left = count;
    _Wait(f,MOVE,((count < BLOCK) ? count : BLOCK) * BYTE,now);
}

static void _Begin(FDC *f,int64_t now) {
    static const int steps[4] = { 6,12,2,3 };                                       // Milliseconds
    const uint8_t c = f->command;
    FDCDISK *d = _Disk(f);
    f->count = steps[c & 3] * MS;
    switch (c >> 4) {
        case 0:     f->track = 0xFF;f->data = 0;_Wait(f,STEP,0,now);return;         // Restore
        case 1:     _Wait(f,STEP,0,now);return;                                     // Seek
        case 2: case 3: _Wait(f,STEP,0,now);return;                                 // Step, as it did before
        case 4: case 5: f->direction = 1;_Wait(f,STEP,0,now);return;
        case 6: case 7: f->direction = -1;_Wait(f,STEP,0,now);return;
        case 8: case 9: _Find(f,f->sector,now);return;                              // Read
        case 10: case 11:                                                           // Write
            if (d != NULL && d->isProtected) { f->status |= PROTECTED;_Finish(f,now);return; }
            _Find(f,f->sector,now);return;
        case 12:    _Find(f,0,now);return;                                          // Read an ID
        case 14: case 15:                                                           // Read or write a track
            if (d == NULL) { _NoDisk(f,now);return; }
            if ((c & 0x10) && d->isProtected) { f->status |= PROTECTED;_Finish(f,now);return; }
            _Wait(f,FIND,_Until(0,now),now);return;
    }
}

/**
 * @brief      Move the head, once or until it is there.
 */
static void _Step(FDC *f,int64_t now) {
    const int type = f->command >> 4;
    const bool isSeek = type < 2;
    const bool isDone = isSeek ? f->track == f->data : f->at != 0;
    if (type == 0 && _Head(f) == 0) f->track = f->data = 0;                         // Restoring, and it is there
    else if (!isDone) {
        if (isSeek) f->direction = (f->data > f->track) ? 1 : -1;
        if (isSeek || (type & 1)) f->track += f->direction;
        if (f->drive >= 0) {
            int *head = &f->head[f->drive];
            *head += f->direction;
            if (*head < 0) *head = 0;
            if (*head > FDC_MAX_TRACK) *head = FDC_MAX_TRACK;
        }
        f->at = 1;
        _Wait(f,STEP,f->count,now);
        return;
    }
    if (!(f->command & 4)) { _Finish(f,now);return; }                               // It isn't to be checked.
    FDCDISK *d = _Disk(f);
    if (d == NULL) _NoDisk(f,now);
    else if (!_HasTrack(f,d) || f->track != _Head(f)) _Wait(f,FAIL,5 * (int64_t)TURN,now);
    else _Wait(f,VERIFY,15 * MS + _Spacing(d) * BYTE,now);
}

/**
 * @brief      Move the next 16 bytes. After the last, there may be another sector.
 */
static void _Move(FDC *f,int64_t now) {
    const int type = f->command >> 4;
    const bool toDisk = type == 10 || type == 11 || type == 15;
    const int size = (f->left < BLOCK) ? f->left : BLOCK;
    if (!f->transfer(f->from,size,toDisk)) f->status |= LOST;
    f->from += size;f->left -= size;
    if (f->left > 0) { _Wait(f,MOVE,((f->left < BLOCK) ? f->left : BLOCK) * BYTE,now);return; }
    FDCDISK *d = _Disk(f);
    if (type == 15 && d != NULL) _UseTrack(f,d);
    if ((type == 10 || type == 11) && d != NULL) d->changed = true;
    if (type == 9 || type == 11) { f->sector++;_Find(f,f->sector,now);return; }     // Until one isn't found, or it is stopped
    _Finish(f,now);
}

static void _Found(FDC *f,int64_t now) {
    const int type = f->command >> 4;
    FDCDISK *d = _Disk(f);
    if (type == 12) {
        _MakeID(f,f->buffer,f->count);
        f->sector = f->buffer[4];                                                   // (It is the track.)
        _StartMoving(f,f->buffer + 4,6,now);
    } else if (type >= 14) {
        if (type == 14) _MakeTrack(f,d);
        _StartMoving(f,f->buffer,TRACK_BYTES,now);
    } else {
        uint8_t *sector = _Sector(f,d,f->sector);
        if (sector == NULL) { f->status |= NOT_FOUND;_Finish(f,now);return; }       // (The disk was taken out.)
        _StartMoving(f,sector,FDC_SECTOR,now);
    }
}

int64_t FDCNext(const FDC *f) {
    const int64_t next = (f->next < f->motorOff) ? f->next : f->motorOff;
    return (f->indexAt < next) ? f->indexAt : next;
}

/**
 * @brief      Interrupt when the index next comes round, which it only does if there is a disk, turning.
 */
static void _WaitForIndex(FDC *f,int64_t now) {
    const int wait = _Until(0,now);
    f->indexAt = now + ((wait == 0) ? TURN : wait);
}

void FDCRun(FDC *f,int64_t now) {
    while (now >= f->next) {
        const int64_t at = f->next;
        f->next = NEVER;
        switch (f->stage) {
            case START:     f->status |= (f->command < 0x80) ? SPUN_UP : 0;_Begin(f,at);break;
            case STEP:      _Step(f,at);break;
            case FIND:      _Found(f,at);break;
            case MOVE:      _Move(f,at);break;
            case FAIL:      f->status |= NOT_FOUND;_Finish(f,at);break;
            default:        _Finish(f,at);break;
        }
    }
    while (now >= f->indexAt) {
        if (f->motor && _Disk(f) != NULL) f->interrupt = true;
        _WaitForIndex(f,f->indexAt);
    }
    if (now >= f->motorOff) { f->motor = false;f->motorOff = NEVER; }
}

uint8_t FDCRead(FDC *f,int reg,int64_t now) {
    FDCRun(f,now);
    switch (reg) {
        case 1:     return f->track;
        case 2:     return f->sector;
        case 3:     return f->data;
    }
    f->interrupt = false;
    uint8_t s = f->status | (f->motor ? MOTOR : 0);
    if (f->command < 0x80 || (f->command & 0xF0) == 0xD0) {                         // After a step, or stopping one
        const FDCDISK *d = _Disk(f);
        s &= ~(INDEX | TRACK_0 | PROTECTED);
        if (_Head(f) == 0 && f->drive >= 0) s |= TRACK_0;
        if (d != NULL && f->motor && now % TURN < 4 * MS) s |= INDEX;
        if (d != NULL && (d->isProtected || now - d->inserted < CHANGE_CYCLES)) s |= PROTECTED;
    }
    return s;
}

void FDCWrite(FDC *f,int reg,uint8_t d,int64_t now) {
    FDCRun(f,now);
    if (reg == 1) { f->track = d;return; }
    if (reg == 2) { f->sector = d;return; }
    if (reg == 3) { f->data = d;return; }
    if ((d & 0xF0) == 0xD0) {                                                       // Stop
        const bool wasBusy = f->stage != IDLE;
        if (!wasBusy) f->command = d;                                               // (Then the status is as after a step.)
        f->stage = IDLE;f->next = NEVER;f->status &= ~BUSY;
        f->interrupt = (d & 8) != 0;
        f->indexAt = NEVER;
        if (d & 4) _WaitForIndex(f,now);                                            // At each index, until another command
        if (f->motor) f->motorOff = now + MOTOR_TURNS * (int64_t)TURN;
        return;
    }
    if (f->stage != IDLE) return;
    f->command = d;f->interrupt = false;f->at = 0;f->indexAt = NEVER;
    f->status = BUSY;
    const bool spinUp = !f->motor && !(d & 8);
    if (f->motor && d < 0x80) f->status |= SPUN_UP;
    f->motor = true;f->motorOff = NEVER;
    _Wait(f,START,spinUp ? 6 * (int64_t)TURN : 100,now);
}
