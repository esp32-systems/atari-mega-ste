// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_video.c
//      Purpose :   Showing the picture, on core 1.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues a copy of each line's SHFLINE as it ends, and core 1 draws it. The PC draws it at once.
//      A line the same as it was in the last frame isn't drawn.
//
//          Low resolution      3 x 3, so 960 x 600, and as much border as there is room for
//          Medium              2 x 3, so 1280 x 600, without the sides' borders. But if there is some low
//                              resolution as well, it is 1.5 x 3, so that they are the same width
//          High (mono)         1.5 x 1.5, so 960 x 600. Each two lines are 3, the middle one half way between
//          All the borders     2 x 2
//

#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include "common_module.h"
#include "display_module.h"
#include "atariste_machine.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define USUAL_LINES     (240)
#define USUAL_FROM      (4)                                                         // The first cycle seen, and how many
#define USUAL_CYCLES    (424)
#define TOP_50          (43)                                                        // The first line seen
#define TOP_60          (14)
#define ALL_LINES       (290)
#define ALL_CYCLES      (480)
#define ALL_TOP         (20)
#define MONO_LINES      (400)
#define MONO_TOP        (34)
#define MONO_FROM       (4)
#define MONO_WIDTH      (640)
#define MOST_LINES      (400)

typedef struct { int16_t top,lines; } LAYOUT;

static bool drawing = false,allBorders = false;
static volatile bool redraw = true;                                                 // The next frame, all of it
static SHFLINE *seen;                                                               // The last frame's

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

static inline uint32_t _Between(uint32_t a,uint32_t b) { return (a & b) + (((a ^ b) & 0xFEFEFE) >> 1); }

static inline __attribute__((always_inline)) uint32_t *_Four(uint32_t *to,uint32_t a,uint32_t b,uint32_t c,uint32_t d) {
    to[0] = a | (b << 24);to[1] = (b >> 8) | (c << 16);to[2] = (c >> 16) | (d << 8);  // 4 pixels are 3 words.
    return to + 3;
}

/**
 * @brief      Make pixels half as wide again : each two are 3. count is a multiple of 8.
 */
static uint32_t *KEEPINRAM(_Wider)(uint32_t *to,const uint32_t *p,int count) {
    for (;count > 0;count -= 8,p += 8) {
        to = _Four(to,p[0],_Between(p[0],p[1]),p[1],p[2]);
        to = _Four(to,_Between(p[2],p[3]),p[3],p[4],_Between(p[4],p[5]));
        to = _Four(to,p[5],p[6],_Between(p[6],p[7]),p[7]);
    }
    return to;
}

/**
 * @brief      Remember a line. true if it isn't what is there already.
 */
static bool KEEPINRAM(_IsNew)(const SHFLINE *l) {
    SHFLINE *s = &seen[l->line];
    const int size = SHFLineSize(l);
    if (memcmp(s,l,size) == 0 && memcmp(s->data,l->data,l->bytes) == 0) return false;
    memcpy(s,l,size);memcpy(s->data,l->data,l->bytes);
    return true;
}

static void _Output(const uint32_t *row,const uint32_t *end,int y,int rows) {
    const int bytes = (int)((const uint8_t *)end - (const uint8_t *)row),x = (DSP_STRIDE - bytes) / 2 / 12 * 12;
    DSPRowOutput((uint8_t *)row - x,x,bytes,y,rows);
}

static inline uint32_t *_Row(int bytes) { return (uint32_t *)(DSPRowBuffer() + (DSP_STRIDE - bytes) / 2 / 12 * 12); }

static void KEEPINRAM(_DoMono)(const SHFLINE *l,bool all) {
    static uint32_t a[MONO_WIDTH],b[MONO_WIDTH];
    static bool first = false;
    const bool isNew = _IsNew(l);
    if (!(l->line & 1)) { first = isNew;return; }
    if (!isNew && !first && !all) return;
    SHFDraw(&seen[l->line - 1],a,MONO_FROM,MONO_WIDTH / 4,false);SHFDraw(l,b,MONO_FROM,MONO_WIDTH / 4,false);
    const int y = (DSP_HEIGHT - MONO_LINES * 3 / 2) / 2 + l->line / 2 * 3;
    for (int row = 0;row < 3;row++) {
        if (row == 1) for (int x = 0;x < MONO_WIDTH;x++) a[x] = _Between(a[x],b[x]);
        uint32_t *to = _Row(MONO_WIDTH * 3 / 2 * 3);
        _Output(to,_Wider(to,(row == 2) ? b : a,MONO_WIDTH),y + row,1);
    }
}

/**
 * @brief      Draw a line, if it isn't what is there already.
 */
static void KEEPINRAM(_DoJob)(const SHFLINE *l) {
    static bool all = false,isWide = false;                                         // isWide : all medium
    static int low = 0,medium = 0;
    static uint32_t pixels[ALL_CYCLES * 2];
    const int y = l->line;
    if (y == 0) {
        const bool wide = medium > 100 && low == 0 && !allBorders;
        all = redraw || wide != isWide;
        redraw = false;isWide = wide;low = medium = 0;
        if (all && DSPGetFrameBuffer() != NULL) { DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0);DSPFlush(0,DSP_HEIGHT); }
    }
    if (l->height) { _DoMono(l,all);return; }
    if (l->bytes > 0) {
        int mode = l->mode;
        for (int i = 0;i < l->changes;i++) if (l->change[i].index == SHF_MODE && l->change[i].cycle < SHF_START) mode = l->change[i].colour;
        if (mode == SHF_LOW) low++; else medium++;
    }
    if (!_IsNew(l) && !all) return;
    const bool isSTE = ste.shifter.isSTE;
    const uint32_t *p = pixels;
    if (allBorders) {
        SHFDraw(l,pixels,0,ALL_CYCLES,isSTE);
        uint32_t *row = _Row(ALL_CYCLES * 2 * 3),*to = row;
        for (int i = 0;i < ALL_CYCLES / 2;i++,p += 4) to = _Four(to,p[0],p[1],p[2],p[3]);
        _Output(row,to,(DSP_HEIGHT - ALL_LINES * 2) / 2 + y * 2,2);
    } else if (isWide) {
        SHFDraw(l,pixels,(l->start < SHF_START) ? 52 : SHF_START,DSP_WIDTH / 4,isSTE);
        uint32_t *row = _Row(DSP_STRIDE),*to = row;
        for (int i = 0;i < DSP_WIDTH / 4;i++,p += 2) to = _Four(to,p[0],p[0],p[1],p[1]);
        _Output(row,to,y * 3,3);
    } else {
        SHFDraw(l,pixels,USUAL_FROM,USUAL_CYCLES,isSTE);
        uint32_t *row = _Row(USUAL_CYCLES * 3 * 3);
        _Output(row,_Wider(row,pixels,USUAL_CYCLES * 2),y * 3,3);
    }
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
static void _Queue(const SHFLINE *l,bool isLast) { _DoJob(l); }
bool VIDReady(void) { return true; }
bool VIDHasRoom(void) { return true; }
void VIDFlush(void) { }

#else

#define QUEUE_MOST      (65536)                                                     // Bytes, powers of 2
#define QUEUE_LEAST     (16384)
#define LEAVE_FREE      (24 * 1024)                                                 // Of what DMA can use, for the SD card and so on
#define WAKE_AT         (1600)                                                      // About 8 lines : waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

//
//      Each line in it is its two sizes, then all of it but the data, then the data. A line has room for far more
//      changes than most have, so they are packed : a whole frame of the usual ones fits.
//
typedef struct { uint16_t line,data; } SIZES;

static uint8_t *queue;
static int queueSize = QUEUE_MOST;
static uint32_t added = 0,taken = 0;                                                // Bytes, ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

#define ROUND(n)    (((n) + 3) & ~3)

static uint32_t KEEPINRAM(_Put)(uint32_t at,const void *from,int size) {
    const int start = at & (queueSize - 1),first = (size < queueSize - start) ? size : queueSize - start;
    memcpy(queue + start,from,first);
    if (first < size) memcpy(queue,(const uint8_t *)from + first,size - first);
    return at + ROUND(size);
}

static uint32_t KEEPINRAM(_Get)(uint32_t at,void *to,int size) {
    const int start = at & (queueSize - 1),first = (size < queueSize - start) ? size : queueSize - start;
    memcpy(to,queue + start,first);
    if (first < size) memcpy((uint8_t *)to + first,queue,size - first);
    return at + ROUND(size);
}

static void KEEPINRAM(_Task)(void *arg) {
    static SHFLINE line;
    SIZES sizes;
    while (true) {
        while (taken != GET(added)) {
            uint32_t at = _Get(taken,&sizes,sizeof(sizes));
            at = _Get(at,&line,sizes.line);at = _Get(at,line.data,sizes.data);
            _DoJob(&line);
            SET(taken,at);                                                          // (Not before, as VIDReady() is that it is drawn.)
        }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

static void KEEPINRAM(_Queue)(const SHFLINE *l,bool isLast) {
    const SIZES sizes = { .line = SHFLineSize(l),.data = l->bytes };
    const int size = sizeof(sizes) + ROUND(sizes.line) + ROUND(sizes.data);
    if (added - GET(taken) + size > queueSize) { _Wake();while (added - GET(taken) + size > queueSize) { } }
    uint32_t at = _Put(added,&sizes,sizeof(sizes));
    at = _Put(at,l,sizes.line);
    SET(added,_Put(at,l->data,sizes.data));
    if (isLast || added - GET(taken) >= WAKE_AT) _Wake();
}

bool KEEPINRAM(VIDReady)(void) { return GET(taken) == GET(added); }

/**
 * @return     Whether another frame can be drawn. The end of the last may still be waiting, as it is drawn as this one is
 *             made, but not so much that the machine would have to wait.
 */
bool VIDHasRoom(void) { return added - GET(taken) <= queueSize / 4; }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (!VIDReady()) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    const int together = heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    const int spare = heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL) - LEAVE_FREE;
    const int space = (together < spare) ? together : spare;
    while (queueSize > QUEUE_LEAST && queueSize > space) queueSize /= 2;
    queue = _Allocate(queueSize,true);
    const bool internal = queue != NULL;
    if (!internal) { queueSize = QUEUE_MOST;queue = _Allocate(queueSize,false); }
    LOG("The video queue is %dK, in %s memory. %d is free for DMA",queueSize / 1024,internal ? "internal" : "external",
        (int)heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (queue == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

// *******************************************************************************************
//
//                                      What the machine calls
//
// *******************************************************************************************

bool VIDInitialise(void) {
    seen = _Allocate(MOST_LINES * sizeof(SHFLINE),false);
    return seen != NULL && _QueueInitialise();
}

void VIDRedraw(void) { redraw = true; }
int VIDGetBorders(void) { return allBorders; }
void VIDSetBorders(int all) {
    if (allBorders == (all != 0)) return;
    VIDFlush();allBorders = all != 0;redraw = true;
}

static LAYOUT layout;

void VIDStartFrame(bool draw) {
    const LAYOUT was = layout;
    if (ste.shifter.isMono) layout = (LAYOUT){ MONO_TOP,MONO_LINES };
    else if (allBorders) layout = (LAYOUT){ (ste.shifter.lines > 290) ? ALL_TOP : 0,(ste.shifter.lines > 290) ? ALL_LINES : 260 };
    else layout = (LAYOUT){ (ste.shifter.lines > 290) ? TOP_50 : TOP_60,USUAL_LINES };
    if (was.top != layout.top) redraw = true;
    drawing = draw;
}

/**
 * @brief      A line has ended. Its number is changed to where it is on the display.
 */
void KEEPINRAM(VIDLine)(SHFLINE *l) {
    const int y = l->line - layout.top;
    if (!drawing || y < 0 || y >= layout.lines) return;
    l->line = y;
    _Queue(l,y == layout.lines - 1);
}
