// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger_local.h
//      Purpose :   The debugger internals.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

typedef struct _DebuggerState {
    bool running;                                                                   // Running, not stopped
    bool isMicro;                                                                   // It shows the microcode, not the Nova (F10)
    bool showing;                                                                   // The debugger screen is shown
    uint32_t code[2];                                                               // Top of the disassembly, of the Nova and of the microcode
    uint32_t dataAddress;                                                           // Start of the memory dump
    int32_t breakpoint[2];                                                          // The breakpoints (F9), -1 none
    int32_t stepBreakpoint;                                                         // Where step over stops, -1 none
} DEBUGGERSTATE;

extern DEBUGGERSTATE dbg;

//
//      The screen : a grid of characters, drawn by screen.c, shown by platform.c.
//
#define GRID_WIDTH      (84)                                                        // 82, and a blank column each side.
#define GRID_HEIGHT     (29)                                                        // 27, and a blank row above and below.
#define CELL_WIDTH      (6)                                                         // Character cell, in font pixels (5 x 7 font)
#define CELL_HEIGHT     (8)

#define DBG_BACKGROUND  (0)                                                         // Colours (indices into dbgColours[])
#define DBG_ADDRESS     (1)
#define DBG_DATA        (2)
#define DBG_HIGHLIGHT   (3)
#define DBG_BREAKPOINT  (4)

typedef struct _DebuggerCell {
    uint8_t character;                                                              // $20-$7F
    uint8_t colours;                                                                // Foreground << 4 | background
} DBGCELL;

extern DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];
extern uint8_t dbgRowShift[GRID_HEIGHT];                                            // Each row moved right, in font pixels.
extern const uint16_t dbgColours[5];                                                // 0xRGB, 4 bits each.
extern DBGMACHINE dbgMachine;                                                       // DBGSetMachine()'s

uint32_t DBGGetPC(void);                                                            // Of the one that it shows
void DBGDrawScreen(void);                                                           // Fill the grid.

//
//      The platform (platform.c).
//
void DBGPlatformStart(void);                                                        // First call of DBGExecute()
void DBGPlatformShow(void);                                                         // Show the grid, or take it off.
