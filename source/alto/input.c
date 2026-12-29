// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, and the keyboard and mouse for the machine
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Escape     Turn it off and on
//      Pause           Its reset button
//      Ctrl-F12        Turbo
//      Either Alt      The mouse's middle button, while it is down
//      Either Shift    With the left button, the middle one
//      The wheel       Turned either way, a click of the middle one
//
//      Alto programs use all three of a mouse's buttons. A wheel that can be pushed is the middle one.
//

#include <stdlib.h>
#include <string.h>
#include "alto.h"
#include "alto_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifndef RUNTIME
#include "esp_system.h"
#endif
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define EVENTS          (64)                                                        // A power of 2
#define EVENT_DOWN      (0x100)
#define WHEEL_DOWN      (5)                                                         // Frames that the wheel's click is down for
#define WHEEL_STILL     (20)                                                        // and that it has to be still for, before another
#define AWAY_MS         (250)                                                       // Not asked for this long : the menu, or the debugger, was open

static uint16_t events[EVENTS];                                                     // From the keyboard's task, for the one that runs the machine
static uint32_t eventsIn = 0,eventsOut = 0;
static volatile bool resetWanted = false,buttonWanted = false,turboWanted = false,isAlt[2] = { false,false },isShift[2] = { false,false };
static int held = 0,turned = 0;
#ifndef RUNTIME
#define BOARD_MS        (200)                                                       // Until the board starts again
static uint32_t boardWanted = 0;                                                    // When, or 0
#endif

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (code == KEY_LEFTALT) isAlt[0] = isDown;
    if (code == KEY_RIGHTALT) isAlt[1] = isDown;
    if (code == KEY_LEFTSHIFT) isShift[0] = isDown;
    if (code == KEY_RIGHTSHIFT) isShift[1] = isDown;
    #ifdef CPU_DEBUGGER
    if (isDown && DBGIsStopped()) { DBGKeyPressed(code);return; }
    #endif
    if (isDown && MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    if (isDown) DBGKeyPressed(code);
    #endif
    if (isDown && code == KEY_ESC && (modifiers & CTRL)) { resetWanted = true;return; }
    if (isDown && code == KEY_F12 && (modifiers & CTRL)) { turboWanted = true;return; }
    if (code == KEY_PAUSE) { if (isDown) buttonWanted = true;return; }
    if (eventsIn - __atomic_load_n(&eventsOut,__ATOMIC_ACQUIRE) >= EVENTS) return;
    events[eventsIn % EVENTS] = code | (isDown ? EVENT_DOWN : 0);
    __atomic_store_n(&eventsIn,eventsIn + 1,__ATOMIC_RELEASE);
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

/**
 * @brief      Turn it off and on. If the display's size is to change, the board has to start again itself, which is done a little
 *             later so that control.py has its answer. It finds what is wanted in the settings.
 */
void INPRestart(void) {
    INTType("");PCKFlush();
    #ifdef RUNTIME
    VIDChooseDisplay();
    #else
    static bool isFirst = true;
    if (!isFirst && !VIDDisplayIsRight() && SETSave()) { boardWanted = COMClock() + BOARD_MS;return; }
    isFirst = false;
    #endif
    MCHReset(true);
}

bool INPStart(const char *name) {
    if (!PCKInsert(0,name)) return false;
    INPRestart();
    return true;
}

void INPHoldButtons(int buttons) { held = buttons; }
void INPTurnWheel(int clicks) { turned += clicks; }

/**
 * @brief      Shift and the left button are the middle one. It is what Shift was when the button went down that matters, so letting
 *             go of Shift first doesn't make it the left one.
 */
static int _ShiftedLeft(int buttons) {
    static bool wasLeft = false,isMiddle = false;
    const bool isLeft = (buttons & MOUSE_LEFT) != 0;
    if (isLeft && !wasLeft) isMiddle = isShift[0] || isShift[1];
    wasLeft = isLeft;
    return (isLeft && isMiddle) ? ((buttons & ~MOUSE_LEFT) | MOUSE_MIDDLE) : buttons;
}

/**
 * @brief      Turning the wheel clicks the middle button. However far it is turned at once, it is one click, or a command would be
 *             done several times.
 *
 * @return     MOUSE_MIDDLE while it is down, or 0
 */
static int _WheelClick(void) {
    static int32_t last = 0;
    static uint32_t moved = 0,pressed = 0,asked = 0;
    static bool isTurning = false;
    const int32_t wheel = HIDGetMouseWheel() + turned;
    const uint32_t frame = MCHGetStatistics()->frames,now = COMClock();
    if (now - asked > AWAY_MS) last = wheel;                                        // What was turned then isn't for the machine
    asked = now;
    if (wheel != last) {
        last = wheel;moved = frame;
        if (!isTurning) { isTurning = true;pressed = frame; }
    } else if (isTurning && frame - moved >= WHEEL_STILL) isTurning = false;
    return (isTurning && frame - pressed < WHEEL_DOWN) ? MOUSE_MIDDLE : 0;
}

/**
 * @brief      The PC's pointer is where the machine's is. The board's mouse only says how far it has moved.
 */
static void _Mouse(void) {
    static int lastX = -1,lastY = -1;
    static int32_t movedX = 0,movedY = 0;
    int32_t x = 0,y = 0,down = 0;
    int px,py;
    HIDGetMouseStatus(NULL,NULL,&down);
    if (HIDGetPointer(&px,&py)) {
        if (px != lastX || py != lastY) { lastX = px;lastY = py;VIDToMachine(&px,&py);INTPlaceMouse(px,py); }
    } else if (HIDGetMouseMovement(&x,&y)) {
        if (x != movedX || y != movedY) INTMoveMouse(x - movedX,y - movedY);
        movedX = x;movedY = y;
    }
    INTSetButtons(_ShiftedLeft(((down & 1) ? MOUSE_LEFT : 0) | ((down & 2) ? MOUSE_MIDDLE : 0) | ((down & 4) ? MOUSE_RIGHT : 0) | held) |
                  ((isAlt[0] || isAlt[1]) ? MOUSE_MIDDLE : 0) | _WheelClick());
}

void INPUpdate(void) {
    #ifndef RUNTIME
    if (boardWanted != 0 && (int32_t)(COMClock() - boardWanted) >= 0) { PCKFlush();esp_restart(); }
    #endif
    while (eventsOut != __atomic_load_n(&eventsIn,__ATOMIC_ACQUIRE)) {
        const uint16_t e = events[eventsOut % EVENTS];
        __atomic_store_n(&eventsOut,eventsOut + 1,__ATOMIC_RELEASE);
        INTUSBKey((uint8_t)e,(e & EVENT_DOWN) != 0);
    }
    _Mouse();
    if (turboWanted) { turboWanted = false;MCHSetTurbo(!MCHGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
    if (buttonWanted) { buttonWanted = false;MCHReset(false); }
}
