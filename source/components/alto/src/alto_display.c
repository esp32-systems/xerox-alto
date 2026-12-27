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
#define PLACES          (DIS_WORDS + BUFFER_FULL + 3)
typedef struct {
    uint32_t shown[PLACES];                                                         // How long after a line starts this many have been. 0 is more than there are
    uint32_t look[DIS_WORDS + 1];                                                   // and when to look for it
    int most;
} TIMES;
static TIMES times[2];                                                              // The second is for half as many words. With turbo's clocks
static uint16_t doubled[256];                                                       // Each bit twice

static uint32_t lineClocks = LINE_CLOCKS,scale = 1 << 16;                           // With turbo there are more, and the scale is what each is worth
static int line = 0,blankLines = 0;
enum { WORD_BLOCKED = 1,LINE_BLOCKED = 2 };
static struct {                                                                     // What each word needs is together, as it is quicker
    uint32_t at;                                                                    // When this line started
    int place;                                                                      // Where the next word goes
    uint32_t blocked;                                                               // ..._BLOCKED
    const TIMES *times;                                                             // One of the two
    _Alignas(4) uint16_t words[DIS_WORDS];                                          // It, so far
} now = { .blocked = WORD_BLOCKED | LINE_BLOCKED,.times = times };
static bool isEven = false;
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
    line = DIS_HEIGHT;blankLines = 0;now.place = 0;
    isEven = false;now.blocked = WORD_BLOCKED | LINE_BLOCKED;now.times = times;
    isHalf = isInverse = isNextHalf = isNextInverse = false;
    memset(&cursor,0,sizeof(cursor));cursor.x = nextCursor.x = 0xFFFF;nextCursor.bits = 0;
    now.at = alto.now;
    EVTSet(EVENT_LINE,now.at + lineClocks);
}

static inline void _Wake(uint32_t task) { alto.wake |= 1u << task; }

/**
 * @brief      Should the word task be running ? There is room when enough words have been shown.
 */
static inline __attribute__((always_inline)) void _CheckRoom(void) {
    const uint32_t bit = 1u << TASK_WORD;
    if (now.blocked) { alto.wake &= ~bit;return; }
    const int room = now.place - BUFFER_FULL + 1;                                   // How many that is
    const TIMES *t = now.times;
    if (room <= 0 || (room <= t->most && alto.now - now.at >= t->shown[room])) { alto.wake |= bit;return; }
    alto.wake &= ~bit;
    if (room <= t->most) EVTSetRoom(now.at + t->look[room]);
}

void KEEPINRAM(DISRoom)(uint32_t at) { _CheckRoom(); }

/**
 * @brief      The line is over : put it in the picture, if it isn't what was there.
 */
static void KEEPINRAM(_Finish)(void) {
    if (isHalf) for (int i = DIS_WORDS / 2 - 1;i >= 0;i--) { const uint16_t d = now.words[i];now.words[i * 2] = doubled[d >> 8];now.words[i * 2 + 1] = doubled[d & 0xFF]; }
    const uint32_t flip = isInverse ? 0xFFFFFFFF : 0;
    if (cursor.bits != 0 && cursor.x < DIS_WIDTH) {
        const int n = cursor.x >> 4,shift = cursor.x & 15;
        now.words[n] ^= cursor.bits >> shift;
        if (shift != 0 && n + 1 < DIS_WORDS) now.words[n + 1] ^= cursor.bits << (16 - shift);
    }
    PAIR *to = (PAIR *)(disPicture + line * DIS_WORDS),*from = (PAIR *)now.words;       // (Two words at a time)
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
    now.blocked = WORD_BLOCKED | LINE_BLOCKED;
    blankLines = BLANK_LINES + (isEven ? 0 : 1);
}

void KEEPINRAM(DISLine)(uint32_t at) {
    if (line < DIS_HEIGHT) { _Finish();line += 2; }
    now.at = at;now.place = 0;
    EVTSet(EVENT_LINE,at + lineClocks);
    _Wake(TASK_REFRESH);ETHRefresh();
    if (nextCursor.x != 0xFFFF) { cursor = nextCursor;nextCursor.x = 0xFFFF; }
    if (line >= DIS_HEIGHT) {
        if (blankLines == 0) { _FieldStarts();return; }
        if (--blankLines != 0) return;
        line = isEven ? 0 : 1;
        now.blocked &= ~LINE_BLOCKED;
        _Wake(TASK_HORIZONTAL);
    }
    isHalf = isNextHalf;isInverse = isNextInverse;
    now.blocked &= ~WORD_BLOCKED;now.times = &times[isHalf];
    _Wake(TASK_CURSOR);
    _CheckRoom();
}

void KEEPINRAM(DISBlock)(uint32_t task) {
    if (task == TASK_WORD) {
        now.blocked |= WORD_BLOCKED;
        if (!(now.blocked & LINE_BLOCKED)) _Wake(TASK_HORIZONTAL);
    } else now.blocked |= LINE_BLOCKED;
    _CheckRoom();
}

/**
 * @brief      A word that comes too late, or when the line is full or has been stopped.
 */
static void __attribute__((noinline)) KEEPINRAM(_OddWord)(uint32_t d) {
    const TIMES *t = now.times;
    const uint32_t clock = alto.now - now.at;
    if (now.place < t->most) {
        if (clock >= t->shown[now.place + 1]) {                                     // Its place has gone by
            if (d != 0) late++;
            while (now.place < t->most && clock >= t->shown[now.place + 1]) now.place++;
        }
        if (now.place < t->most) now.words[now.place] = d;
    }
    if (now.place < PLACES - 2) now.place++;                                        // (No more would make a difference)
    _CheckRoom();
}

/**
 * @brief      The next word, from the word task's F2. A line of a whole picture has 38 of these, so it is worth being quick.
 */
void KEEPINRAM(DEVWord)(uint32_t d) {
    const TIMES *t = now.times;
    const uint32_t clock = alto.now - now.at,place = now.place;
    if (__builtin_expect(clock >= t->shown[place + 1] || now.blocked,0)) { _OddWord(d);return; }// (It is 0 past the line's end)
    now.words[place] = d;now.place = place + 1;
    if (place < BUFFER_FULL - 1 || clock >= t->shown[place - (BUFFER_FULL - 2)]) { alto.wake |= 1u << TASK_WORD;return; }
    alto.wake &= ~(1u << TASK_WORD);
    EVTSetRoom(now.at + t->look[place - (BUFFER_FULL - 2)]);
}

void DISSetMode(uint32_t d) { isNextHalf = (d & 0x8000) != 0;isNextInverse = (d & 0x4000) != 0; }
bool DISIsEven(void) { return isEven; }

/**
 * @brief      The cursor's place and its bits are loaded for each line, before the line starts. One that comes later is the next one's.
 */
static inline CURSOR *_Cursor(void) {
    if ((((alto.now - now.at) * scale) >> 16) < BLANK_CLOCKS) return &cursor;
    if (nextCursor.x == 0xFFFF) nextCursor = cursor;
    return &nextCursor;
}
void KEEPINRAM(DISSetCursorX)(uint32_t d) { _Cursor()->x = ~d & 0x3FF; }
void KEEPINRAM(DISSetCursor)(uint32_t d) { _Cursor()->bits = d; }

int DISGetClocks(void) { return lineClocks; }
void DISSetClocks(int n) {
    lineClocks = n;scale = ((LINE_CLOCKS << 16) + n - 1) / n;
    times[0].most = DIS_WORDS;times[1].most = DIS_WORDS / 2;
    for (int i = 1;i <= DIS_WORDS;i++) {
        const uint32_t clock = lineOf[i],shown = ((clock << 16) + scale - 1) / scale,look = (clock * lineClocks + LINE_CLOCKS - 1) / LINE_CLOCKS + 1;
        times[0].shown[i] = shown;times[0].look[i] = look;
        if (i & 1) { times[1].shown[(i + 1) / 2] = shown;times[1].look[(i + 1) / 2] = look; }
    }
}

uint32_t DISGetFields(void) { return fields; }
uint32_t DISGetLate(void) { return late; }
