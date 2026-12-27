// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atom_video.c
//      Purpose :   The Atom's picture, on the display.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues what the 6847 reads for each line. Core 1 makes that pixels, and then the display's. The PC does it at once.
//      A line the same as it was in the last frame isn't drawn.
//
//      It is 256 x 192, with a border of 32 and 24, shown 3 x 3, so 960 x 720 of the display's 1280 x 720.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "atom_machine.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define SCALE           (3)
#define BORDER          (32)                                                        // Pixels each side
#define TOP             (24)                                                        // Lines
#define WIDTH           ((VDG_WIDTH + 2 * BORDER) * SCALE)
#define LEFT            ((DSP_WIDTH - WIDTH) / 2 * DSP_BYTES_PER_PIXEL)

static volatile bool redraw = true;                                                 // The next frame, all of it
static ATMLINE seen[ATM_SHOWN];                                                     // What is there

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

/**
 * @brief      Is it to be drawn ? Not if it is what is there already.
 */
static bool KEEPINRAM(_IsWanted)(const ATMLINE *l) {
    if (redraw) { redraw = false;memset(seen,0xFF,sizeof(seen)); }
    if (memcmp(&seen[l->line],l,sizeof(*l)) == 0) return false;
    seen[l->line] = *l;
    return true;
}

/**
 * @brief      Draw a line. Four of the Atom's pixels are nine words.
 */
static void KEEPINRAM(_Do)(const ATMLINE *l) {
    static uint32_t colours[2][VDG_COLOURS];
    static bool isMade = false;
    if (!isMade) { isMade = true;for (int i = 0;i < VDG_COLOURS;i++) { colours[0][i] = VDGColour(i,false);colours[1][i] = VDGColour(i,true); } }
    uint8_t pixels[VDG_WIDTH + 2 * BORDER] __attribute__((aligned(4)));
    const bool isPicture = l->line >= TOP && l->line < TOP + VDG_LINES;
    memset(pixels,VDGBorder(l->pins),sizeof(pixels));
    if (isPicture) VDGDraw(l->pins,l->row,l->data,pixels + BORDER);
    uint8_t *buffer = DSPRowBuffer();
    uint32_t *to = (uint32_t *)(buffer + LEFT);
    const uint32_t *of = colours[l->isColour];
    for (int x = 0;x < VDG_WIDTH + 2 * BORDER;x += 4,to += 9) {
        const uint32_t a = of[pixels[x]],b = of[pixels[x+1]],c = of[pixels[x+2]],d = of[pixels[x+3]];
        to[0] = a | (a << 24);to[1] = (a >> 8) | (a << 16);to[2] = (a >> 16) | (b << 8);
        to[3] = b | (b << 24);to[4] = (b >> 8) | (c << 16);to[5] = (c >> 16) | (c << 8);
        to[6] = c | (d << 24);to[7] = (d >> 8) | (d << 16);to[8] = (d >> 16) | (d << 8);
    }
    DSPRowOutput(buffer,LEFT,WIDTH * DSP_BYTES_PER_PIXEL,l->line * SCALE,SCALE);
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
void VIDLine(const ATMLINE *l) { if (_IsWanted(l)) _Do(l); }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }
void VIDFrame(void) { }

#else

#define JOBS            (256)                                                       // More than a frame, and a power of 2
#define MOST_LEFT       (64)                                                        // Of the last frame, for another to be drawn
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static ATMLINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

void KEEPINRAM(VIDLine)(const ATMLINE *l) {
    if (!_IsWanted(l)) return;
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    jobs[added % JOBS] = *l;
    SET(added,added + 1);
    if (added - GET(taken) >= WAKE_AT) _Wake();
}

/**
 * @brief      The end of a frame : draw what is left. One that is cut short has no last line to wake the task.
 */
void KEEPINRAM(VIDFrame)(void) { if (GET(taken) != added) _Wake(); }

/**
 * @return     true if another frame can be drawn, as nearly all of the last one is.
 */
bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT; }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(ATMLINE),true);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) { return _QueueInitialise(); }


void VIDRedraw(void) { redraw = true; }
