// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_input.c
//      Purpose :   The keyboard and the mouse
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each key is a bit, in four words that the operating system reads 60 times a second, so any of them can be down at
//      once. A bit is 0 when its key is down.
//
//      The mouse only says that it has moved one step. The refresh task asks for that on every line, and keeps the mouse's place
//      in memory, so to put it somewhere it is given the steps from where it is.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "alto_module.h"
#include "usb_keycodes.h"

#define MOUSE_X             (0424)                                                  // In memory
#define MOUSE_Y             (0425)
#define MOST_TYPED          (8 * 1024)
#define DOWN_FRAMES         (4)                                                     // A key that is typed is down for this long
#define EACH_FRAMES         (6)                                                     // and there is one every this many
#define BOOT_FRAMES         (10)

#define BIT(word,bit)       ((word) * 16 + (bit) + 1)                               // From the left, as Xerox numbered them. 0 is no key
enum { K_SHIFT = BIT(2,9),K_RSHIFT = BIT(3,12),K_CTRL = BIT(2,4),K_LOCK = BIT(3,8),K_RETURN = BIT(2,12),K_ESC = BIT(2,1),K_BS = BIT(0,15),
       K_TAB = BIT(2,2),K_SPACE = BIT(3,9),K_DEL = BIT(2,14),K_LF = BIT(0,14),K_ARROW = BIT(2,13),K_TOP = BIT(1,15),K_MIDDLE = BIT(1,14),
       K_BOTTOM = BIT(3,13) };

//
//      From KEY_A ($04) : A-Z, 1-9 and 0, Return, Escape, Backspace, Tab, Space, - = [ ] \ # ; ' ` , . /
//
static const uint8_t keys[] = {
    BIT(1,5),BIT(2,7),BIT(2,5),BIT(0,5),BIT(0,3),BIT(2,3),BIT(3,2),BIT(3,4),BIT(1,7),BIT(2,6),BIT(0,9),BIT(1,10),BIT(3,7),
    BIT(3,6),BIT(1,9),BIT(0,11),BIT(1,3),BIT(3,0),BIT(1,4),BIT(3,1),BIT(0,6),BIT(0,7),BIT(1,2),BIT(1,8),BIT(3,3),BIT(2,8),
    BIT(2,0),BIT(1,1),BIT(1,0),BIT(0,1),BIT(0,0),BIT(0,2),BIT(0,4),BIT(3,5),BIT(1,6),BIT(0,8),
    K_RETURN,K_ESC,K_BS,K_TAB,K_SPACE,BIT(0,10),BIT(3,11),BIT(3,10),BIT(1,13),BIT(0,13),BIT(0,13),BIT(2,11),BIT(1,12),K_ARROW,BIT(1,11),
    BIT(2,10),BIT(0,12),K_LOCK
};

static const struct { uint8_t code,key; } others[] = {
    { KEY_LEFTCTRL,K_CTRL },{ KEY_RIGHTCTRL,K_CTRL },{ KEY_LEFTSHIFT,K_SHIFT },{ KEY_RIGHTSHIFT,K_RSHIFT },{ KEY_DELETE,K_DEL },{ KEY_LEFT,K_ARROW },
    { KEY_F1,K_TOP },{ KEY_F2,K_MIDDLE },{ KEY_F3,K_BOTTOM },{ KEY_F4,K_LF },{ KEY_INSERT,K_LF },{ KEY_KPENTER,K_RETURN },{ 0x64,BIT(0,13) }
};

static uint16_t down[4],typed[4],boot[4];                                           // 1 is down here
static int bootFrames = 0,bootWanted = -1;
static bool isBootEthernet = false;
static char typing[MOST_TYPED + 1];
static int typingAt = 0,typingSize = 0,typingFrame = 0;
static int stepsX = 0,stepsY = 0,buttons = 0;

static void _Press(uint16_t *words,int key,bool isDown) {
    if (key == 0) return;
    const uint16_t bit = 0x8000 >> ((key - 1) & 15);
    if (isDown) words[(key - 1) >> 4] |= bit; else words[(key - 1) >> 4] &= ~bit;
}

void INTReset(void) {
    memset(down,0,sizeof(down));memset(typed,0,sizeof(typed));memset(boot,0,sizeof(boot));
    stepsX = stepsY = 0;bootFrames = 0;
    if (bootWanted >= 0) {
        boot[1] = bootWanted;
        if (isBootEthernet) _Press(boot,K_BS,true);
        bootFrames = BOOT_FRAMES;bootWanted = -1;
    }
}

/**
 * @brief      The keys that say where to start from when it is next reset : a disk address, a key for each bit.
 */
void INTBootKeys(uint16_t bits,bool isEthernet) { bootWanted = bits;isBootEthernet = isEthernet; }

uint16_t INTKeyboard(int n) { return ~(down[n] | typed[n] | boot[n]); }
uint16_t INTButtons(void) { return ~buttons; }
void INTSetButtons(int b) { buttons = b & 7; }

void INTUSBKey(uint8_t code,bool isDown) {
    for (unsigned i = 0;i < sizeof(others) / sizeof(others[0]);i++) if (others[i].code == code) { _Press(down,others[i].key,isDown);return; }
    if (code >= KEY_A && code < KEY_A + sizeof(keys)) _Press(down,keys[code - KEY_A],isDown);
}

// *******************************************************************************************
//
//                                          The mouse
//
// *******************************************************************************************

/**
 * @brief      One step, and never both ways at once : the microcode for that is wrong.
 */
uint16_t KEEPINRAM(INTMouseBits)(void) {
    static bool isTurn = false;
    if ((stepsX | stepsY) == 0) return 0xFFF0;
    isTurn = !isTurn;
    if (stepsY == 0 || (stepsX != 0 && isTurn)) {
        if (stepsX > 0) { stepsX--;return 0xFFF6; }
        stepsX++;return 0xFFF3;
    }
    if (stepsY > 0) { stepsY--;return 0xFFF2; }
    stepsY++;return 0xFFF1;
}

void INTGetMouse(int *x,int *y) { *x = (int16_t)memBanks[0][MOUSE_X];*y = (int16_t)memBanks[0][MOUSE_Y]; }

void INTPlaceMouse(int x,int y) {
    int nowX,nowY;
    INTGetMouse(&nowX,&nowY);
    x = (x < 0) ? 0 : (x >= DIS_WIDTH) ? DIS_WIDTH - 1 : x;y = (y < 0) ? 0 : (y >= DIS_HEIGHT) ? DIS_HEIGHT - 1 : y;
    stepsX = x - nowX;stepsY = y - nowY;
}
void INTMoveMouse(int dx,int dy) { stepsX += dx;stepsY += dy; }

// *******************************************************************************************
//
//                                      Typing by itself
//
// *******************************************************************************************

static const char plain[]   = "abcdefghijklmnopqrstuvwxyz1234567890\r\x1b\x08\t -=[]\\\1;'_,./";
static const char shifted[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%~&*()\1\1\1\1\1\1+{}|\1:\"^<>?";

void INTType(const char *text) {
    typingAt = typingFrame = 0;
    strncpy(typing,text,MOST_TYPED);
    typingSize = (int)strlen(typing);
    memset(typed,0,sizeof(typed));
}
int INTTypingLeft(void) { return typingSize - typingAt; }

//
//      Shift or Ctrl goes down a frame before the key : the operating system looks at the keys in its own order, and with both at
//      once it would have the key first.
//
static void _TypeCharacter(char c,bool isKey) {
    if (c == '\n') c = '\r';
    if (c == '`') c = '_';                                                          // Its left arrow, as on the keyboard
    const char *p = (c == 1) ? NULL : strchr(plain,c),*s = (c == 1) ? NULL : strchr(shifted,c);
    int key = 0,with = 0;
    if (c == 0x7F) key = K_DEL;
    else if (c == '\f') key = K_LF;                                                 // (Line feed can't be sent as itself)
    else if (p != NULL) key = keys[p - plain];
    else if (s != NULL) { key = keys[s - shifted];with = K_SHIFT; }
    else if (c >= 1 && c <= 26) { key = keys[c - 1];with = K_CTRL; }
    _Press(typed,isKey ? key : with,true);
}

void INTUpdate(void) {
    if (bootFrames > 0 && --bootFrames == 0) memset(boot,0,sizeof(boot));
    if (typingAt >= typingSize && typingFrame == 0) return;
    if (typingFrame < 2) _TypeCharacter(typing[typingAt],typingFrame == 1);
    if (++typingFrame == DOWN_FRAMES) memset(typed,0,sizeof(typed));
    if (typingFrame == EACH_FRAMES) { typingFrame = 0;typingAt++; }
}
