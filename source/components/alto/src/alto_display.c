// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_display.c
//      Purpose :   The display's hardware : its timing, and the words that its tasks give it
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There are 875 lines of 224 cycles in two fields, and 808 of them are seen. At the start of each the display starts its
//      tasks : the word task fetches a line from memory into a 16 word buffer, which is emptied a word each 5 cycles ; when that
//      has all its words the horizontal task gets ready for the next line ; and the cursor's and the refresh task get the cursor.
//
//      The buffer isn't kept. A word goes straight to where it will be in the line : after the last one, or later if that part of
//      the line has already been shown. How full the buffer is, is how far that is ahead of the beam.
//

#include <string.h>
#include "common_module.h"
#include "alto_module.h"

#define LINE_CLOCKS     (DIS_LINE_CLOCKS)
#define BLANK_CLOCKS    (36)                                                        // At its start
#define BUFFER_FULL     (15)                                                        // It stops asking with this many
#define BLANK_LINES     (33)                                                        // Before the even field, and another before the odd

uint16_t *disPicture = NULL;
uint8_t disChanged[DIS_HEIGHT];
static uint8_t shownBy[LINE_CLOCKS],lineOf[DIS_WORDS + 1];                          // How many words have gone by a cycle, and when each goes
static uint32_t roomAt[DIS_WORDS + 1];                                              // The same with turbo's clocks, and when to look for it
static uint16_t doubled[256];                                                       // Each bit twice

static uint32_t lineClocks = LINE_CLOCKS,scale = 1 << 16;                           // With turbo there are more, and the scale is what each is worth
static uint32_t lineAt = 0;                                                         // When this one started
static int line = 0,blankLines = 0;
static _Alignas(4) uint16_t words[DIS_WORDS];                                                 // It, so far
static int place = 0;                                                               // Where the next word goes
static bool isEven = false,isWordBlocked = true,isLineBlocked = true;
static bool isHalf = false,isInverse = false,isNextHalf = false,isNextInverse = false;
typedef struct { uint16_t x,bits; } CURSOR;
static CURSOR cursor,nextCursor;                                                    // The next is for the next line, if it came too late for this one
static uint32_t fields = 0,late = 0;
typedef uint32_t __attribute__((may_alias)) PAIR;
_Static_assert((DIS_WORDS & 1) == 0,"A line is a number of pairs");

bool DISInitialise(void) {
    for (int i = 0;i < LINE_CLOCKS;i++) {
        const int n = (i < BLANK_CLOCKS) ? 0 : (i - BLANK_CLOCKS) * DIS_WORDS / (LINE_CLOCKS - BLANK_CLOCKS) + 1;
        shownBy[i] = (n > DIS_WORDS) ? DIS_WORDS : n;
    }
    for (int i = LINE_CLOCKS - 1;i >= 0;i--) lineOf[shownBy[i]] = i;
    DISSetClocks(lineClocks);
    for (int i = 0;i < 256;i++) for (int b = 0;b < 8;b++) if ((i >> b) & 1) doubled[i] |= 3 << (b * 2);
    disPicture = MEMAllocate(DIS_HEIGHT * DIS_WORDS * 2,true);
    return disPicture != NULL;
}

void DISReset(void) {
    line = DIS_HEIGHT;blankLines = 0;place = 0;
    isEven = false;isWordBlocked = isLineBlocked = true;
    isHalf = isInverse = isNextHalf = isNextInverse = false;
    memset(&cursor,0,sizeof(cursor));cursor.x = nextCursor.x = 0xFFFF;nextCursor.bits = 0;
    lineAt = alto.now;
    EVTSet(EVENT_LINE,lineAt + lineClocks);
}

static inline void _Wake(uint32_t task) { alto.wake |= 1u << task; }

static inline int _Shown(void) {                                                    // Of this line
    const uint32_t clock = ((alto.now - lineAt) * scale) >> 16;
    const int n = (clock < LINE_CLOCKS) ? shownBy[clock] : DIS_WORDS;
    return isHalf ? (n + 1) / 2 : n;
}

/**
 * @brief      Should the word task be running ?
 */
static inline void _CheckRoom(int shown) {                                          // How many of this line's have been
    const uint32_t bit = 1u << TASK_WORD;
    if (isWordBlocked || isLineBlocked) { alto.wake &= ~bit;return; }
    const int room = place - BUFFER_FULL + 1;                                       // Enough when this many are shown
    if (shown >= room) { alto.wake |= bit;return; }
    alto.wake &= ~bit;
    const int slot = isHalf ? room * 2 - 1 : room;
    if (slot <= DIS_WORDS) EVTSet(EVENT_FIFO,lineAt + roomAt[slot]);
}

void KEEPINRAM(DISRoom)(uint32_t at) { _CheckRoom(_Shown()); }

/**
 * @brief      The line is over : put it in the picture, if it isn't what was there.
 */
static void KEEPINRAM(_Finish)(void) {
    if (isHalf) for (int i = DIS_WORDS / 2 - 1;i >= 0;i--) { const uint16_t d = words[i];words[i * 2] = doubled[d >> 8];words[i * 2 + 1] = doubled[d & 0xFF]; }
    const uint32_t flip = isInverse ? 0xFFFFFFFF : 0;
    if (cursor.bits != 0 && cursor.x < DIS_WIDTH) {
        const int n = cursor.x >> 4,shift = cursor.x & 15;
        words[n] ^= cursor.bits >> shift;
        if (shift != 0 && n + 1 < DIS_WORDS) words[n + 1] ^= cursor.bits << (16 - shift);
    }
    PAIR *to = (PAIR *)(disPicture + line * DIS_WORDS),*from = (PAIR *)words;       // (Two words at a time)
    uint32_t changed = 0;
    for (int i = 0;i < DIS_WORDS / 2;i++) {
        const uint32_t d = from[i] ^ flip;
        if (to[i] != d) { to[i] = d;changed |= 1u << (i >> 2); }
        from[i] = 0;
    }
    if (changed != 0) __atomic_fetch_or(&disChanged[line],(uint8_t)changed,__ATOMIC_RELEASE);
}

static void _FieldStarts(void) {
    isEven = !isEven;fields++;
    _Wake(TASK_VERTICAL);
    alto.wake &= ~((1u << TASK_HORIZONTAL) | (1u << TASK_WORD));
    isWordBlocked = isLineBlocked = true;
    blankLines = BLANK_LINES + (isEven ? 0 : 1);
}

void KEEPINRAM(DISLine)(uint32_t at) {
    if (line < DIS_HEIGHT) { _Finish();line += 2; }
    lineAt = at;place = 0;
    EVTSet(EVENT_LINE,at + lineClocks);
    _Wake(TASK_REFRESH);ETHRefresh();
    if (nextCursor.x != 0xFFFF) { cursor = nextCursor;nextCursor.x = 0xFFFF; }
    if (line >= DIS_HEIGHT) {
        if (blankLines == 0) { _FieldStarts();return; }
        if (--blankLines != 0) return;
        line = isEven ? 0 : 1;
        isLineBlocked = false;
        _Wake(TASK_HORIZONTAL);
    }
    isHalf = isNextHalf;isInverse = isNextInverse;
    isWordBlocked = false;
    _Wake(TASK_CURSOR);
    _CheckRoom(_Shown());
}

void KEEPINRAM(DISBlock)(uint32_t task) {
    if (task == TASK_WORD) {
        isWordBlocked = true;
        if (!isLineBlocked) _Wake(TASK_HORIZONTAL);
    } else isLineBlocked = true;
    _CheckRoom(_Shown());
}

void KEEPINRAM(DISPutWord)(uint32_t d) {
    const int shown = _Shown(),most = isHalf ? DIS_WORDS / 2 : DIS_WORDS;
    if (place < shown) { if (d != 0) late++;place = shown; }
    if (place < most) words[place] = d;
    place++;
    _CheckRoom(shown);
}

void DISSetMode(uint32_t d) { isNextHalf = (d & 0x8000) != 0;isNextInverse = (d & 0x4000) != 0; }
bool DISIsEven(void) { return isEven; }

/**
 * @brief      The cursor's place and its bits are loaded for each line, before the line starts. One that comes later is the next one's.
 */
static inline CURSOR *_Cursor(void) {
    if ((((alto.now - lineAt) * scale) >> 16) < BLANK_CLOCKS) return &cursor;
    if (nextCursor.x == 0xFFFF) nextCursor = cursor;
    return &nextCursor;
}
void KEEPINRAM(DISSetCursorX)(uint32_t d) { _Cursor()->x = ~d & 0x3FF; }
void KEEPINRAM(DISSetCursor)(uint32_t d) { _Cursor()->bits = d; }

int DISGetClocks(void) { return lineClocks; }
void DISSetClocks(int n) {
    lineClocks = n;scale = ((LINE_CLOCKS << 16) + n - 1) / n;
    for (int i = 0;i <= DIS_WORDS;i++) roomAt[i] = (lineOf[i] * lineClocks + LINE_CLOCKS - 1) / LINE_CLOCKS + 1;
}

uint32_t DISGetFields(void) { return fields; }
uint32_t DISGetLate(void) { return late; }
