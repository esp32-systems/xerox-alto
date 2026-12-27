// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_video.c
//      Purpose :   The picture, on the display
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The picture is 606 x 808, and there are two ways to see it. On a display of 1152 x 864 it is in the middle, a dot for
//      each dot. On one of 1280 x 720 it is smaller, 540 x 720, with greys. The board can't change its display without starting
//      again.
//
//      alto_display.c marks what has changed, and only that is drawn. On the board the other core does it, and the processor goes
//      on.
//

#include <string.h>
#include "common_module.h"
#include "display_module.h"
#include "alto_module.h"

#define PART                (128)                                                   // Dots that are drawn together, as DSPRowOutput() likes it
#define PART_WORDS          (PART / 16)
#define EVERY_PART          (0x1F)
#define TALL_WIDTH          (1152)
#define TALL_HEIGHT         (864)
#define USUAL_WIDTH         (1280)
#define USUAL_HEIGHT        (720)
#define SMALL_WIDTH         (540)
#define FROM                (101)                                                   // This many of its dots, or lines,
#define TO                  (90)                                                    // are this many smaller ones
#define LEVELS              (FROM + 1)                                              // From white to black, with greys

static int shown = SHOWN_EXACT,colours = COLOURS_REAL;
static uint32_t nibbles[16][3];                                                     // Four dots, as 12 bytes
static uint8_t levels[LEVELS][3];
static volatile bool isWanted = false,redraw = true,hasWorker = false;

static const struct { uint32_t black,white; } inks[COLOURS] = { { 0x000000,0xFFFFFF },{ 0x20242C,0xF4F0E4 },{ 0x586E75,0xFDF6E3 },{ 0x002800,0x40FF60 } };

static void _MakeColours(void) {
    const uint32_t black = inks[colours].black,white = inks[colours].white;
    for (int n = 0;n < 16;n++) for (int i = 0;i < 12;i++) ((uint8_t *)nibbles[n])[i] = (((n << (i / 3)) & 8) ? black : white) >> (i % 3 * 8);
    for (int l = 0;l < LEVELS;l++) for (int i = 0;i < 3;i++) {
        const int b = (black >> (i * 8)) & 0xFF,w = (white >> (i * 8)) & 0xFF;
        levels[l][i] = w + (b - w) * l / (LEVELS - 1);
    }
}

//
//      A line, dot for dot. DSPRowOutput() likes whole PARTs of the display, and the picture's edge isn't at one, so what is drawn
//      starts at one before it.
//
static void _DrawExact(int y,uint32_t parts) {
    const uint16_t *line = disPicture + y * DIS_WORDS;
    const int left = (DSP_WIDTH - DIS_WIDTH) / 2,right = left + DIS_WIDTH;
    const int first = __builtin_ctz(parts) * PART,last = (32 - __builtin_clz(parts)) * PART;
    const int start = (left + first) & ~(PART - 1);
    int end = (left + last + PART - 1) & ~(PART - 1);
    if (end > DSP_WIDTH) end = DSP_WIDTH;
    uint8_t *row = DSPRowBuffer();
    uint32_t *p = (uint32_t *)(row + start * DSP_BYTES_PER_PIXEL);
    for (int x = start - left;x < end - left;x += 4) {
        uint32_t bits = 0;
        const int n = x >> 4,shift = x & 15;
        if (n >= 0 && n < DIS_WORDS) bits = (uint32_t)line[n] << 16;
        if (n + 1 >= 0 && n + 1 < DIS_WORDS) bits |= line[n + 1];
        const uint32_t *four = nibbles[(bits >> (28 - shift)) & 15];
        *p++ = four[0];*p++ = four[1];*p++ = four[2];
    }
    if (start < left) memset(row + start * DSP_BYTES_PER_PIXEL,0,(left - start) * DSP_BYTES_PER_PIXEL);
    if (end > right) memset(row + right * DSP_BYTES_PER_PIXEL,0,(end - right) * DSP_BYTES_PER_PIXEL);
    DSPRowOutput(row,start * DSP_BYTES_PER_PIXEL,(end - start) * DSP_BYTES_PER_PIXEL,(DSP_HEIGHT - DIS_HEIGHT) / 2 + y,1);
}

/**
 * @brief      How much of each dot, or line, is in one that is FROM / TO of the size.
 *
 * @return     The first of the two or three
 */
static int _Weights(int n,int *w) {
    const int start = n * FROM,first = start / TO;
    int left = FROM;
    w[0] = TO - start % TO;left -= w[0];
    w[1] = (left < TO) ? left : TO;w[2] = left - w[1];
    return first;
}

static inline int _Dot(const uint16_t *line,int x) { return (line[x >> 4] >> (15 - (x & 15))) & 1; }

static void _DrawWhole(int to) {
    int wy[3],wx[3];
    const int y = _Weights(to,wy);
    static uint8_t columns[DIS_WIDTH + 2];
    memset(columns,0,sizeof(columns));
    for (int i = 0;i < 3;i++) {
        if (wy[i] == 0 || y + i >= DIS_HEIGHT) continue;
        const uint16_t *line = disPicture + (y + i) * DIS_WORDS;
        for (int n = 0;n < DIS_WORDS;n++) if (line[n] != 0) for (int x = n * 16;x < n * 16 + 16 && x < DIS_WIDTH;x++) columns[x] += _Dot(line,x) * wy[i];
    }
    uint8_t *row = DSPRowBuffer(),*p = row;
    const int left = (DSP_WIDTH - SMALL_WIDTH) / 2;
    memset(row,0,DSP_STRIDE);
    p += left * DSP_BYTES_PER_PIXEL;
    for (int x = 0;x < SMALL_WIDTH;x++) {
        const int n = _Weights(x,wx);
        const uint8_t *c = levels[(columns[n] * wx[0] + columns[n + 1] * wx[1] + columns[n + 2] * wx[2]) / FROM];
        *p++ = c[0];*p++ = c[1];*p++ = c[2];
    }
    DSPRowOutput(row,0,DSP_STRIDE,to,1);
}

static void _Clear(void) {
    for (int y = 0;y < DSP_HEIGHT;y++) { uint8_t *row = DSPRowBuffer();memset(row,0,DSP_STRIDE);DSPRowOutput(row,0,DSP_STRIDE,y,1); }
}

static void _DrawAll(void) {
    static uint8_t changed[DIS_HEIGHT + 3];
    const bool all = redraw;
    redraw = false;
    if (all) { _MakeColours();_Clear(); }
    for (int y = 0;y < DIS_HEIGHT;y++) {
        changed[y] = disChanged[y] ? __atomic_exchange_n(&disChanged[y],0,__ATOMIC_ACQ_REL) : 0;
        if (all) changed[y] = EVERY_PART;
    }
    if (DSP_HEIGHT > DIS_HEIGHT) {
        for (int y = 0;y < DIS_HEIGHT;y++) if (changed[y] != 0) _DrawExact(y,changed[y]);
        return;
    }
    for (int i = 0;i < USUAL_HEIGHT;i++) { const int y = i * FROM / TO;if (changed[y] | changed[y + 1] | changed[y + 2]) _DrawWhole(i); }
}

static void _Work(void) {                                                           // The other core's, for this and the disks
    if (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) { _DrawAll();__atomic_store_n(&isWanted,false,__ATOMIC_RELEASE); }
    PCKWork();
}

bool VIDInitialise(void) {
    hasWorker = COMStartWorker(_Work);
    #ifndef RUNTIME
    DSPSetWait(VIDFlush);
    #endif
    return true;
}
bool VIDHasWorker(void) { return hasWorker; }
void VIDWake(void) { COMWakeWorker(); }
bool VIDReady(void) { return !isWanted; }
void VIDFlush(void) { while (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) COMWait(1); }

void VIDFrame(void) {
    __atomic_store_n(&isWanted,true,__ATOMIC_RELEASE);
    if (hasWorker) COMWakeWorker(); else _Work();
}

void VIDRedraw(void) { redraw = true; }

int VIDGetShown(void) { return shown; }
void VIDSetShown(int which) { shown = which;redraw = true; }

bool VIDDisplayIsRight(void) { return DSP_HEIGHT == ((shown == SHOWN_EXACT) ? TALL_HEIGHT : USUAL_HEIGHT); }
bool VIDChooseDisplay(void) {
    if (VIDDisplayIsRight()) return true;
    VIDFlush();
    redraw = true;
    return (shown == SHOWN_EXACT) ? DSPSetMode(TALL_WIDTH,TALL_HEIGHT) : DSPSetMode(USUAL_WIDTH,USUAL_HEIGHT);
}

int VIDGetColours(void) { return colours; }
void VIDSetColours(int which) { colours = which;redraw = true; }

void VIDToMachine(int *x,int *y) {
    if (DSP_HEIGHT < DIS_HEIGHT) { *x = (*x - (DSP_WIDTH - SMALL_WIDTH) / 2) * FROM / TO;*y = *y * FROM / TO;return; }
    *x -= (DSP_WIDTH - DIS_WIDTH) / 2;*y -= (DSP_HEIGHT - DIS_HEIGHT) / 2;
}

bool VIDPixel(int x,int y) {
    if (x < 0 || y < 0 || x >= DIS_WIDTH || y >= DIS_HEIGHT) return false;
    return _Dot(disPicture + y * DIS_WORDS,x) != 0;
}
