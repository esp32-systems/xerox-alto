// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_debugger.h
//      Purpose :   The Alto's debugger, for the Nova that it emulates and for its microcode, on the board and in the runtime.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Compiled when CPU_DEBUGGER is defined. The machine then calls DBGExecute() to run the CPU, which calls the
//      machine's own function for that, unless there is a breakpoint : then it goes an instruction at a time, and stops
//      before one at a break address. Nothing is written into memory. Scroll Lock stops it and shows the debugger's
//      screen ; the runtime's -debug option starts it stopped.
//
//      F10 goes from the Nova's instructions to the microinstructions, and back. Every number is octal, as in Xerox's manuals.
//
//      The screen is drawn in the middle of the display's frame buffer, over what is there,
//      which is put back when it goes. While it shows, the machine should not draw
//      (DBGIsShowing()).
//

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "altocpu_module.h"

typedef void (*DBGINFOFUNCTION)(int item,const char **name,char *value);            // Some of the machine's own, 0-5

typedef struct {
    uint16_t (*peek)(uint32_t address);                                             // Read a word, with no effect
    void (*run)(int32_t clocks);                                                    // Run for this long
    void (*stepNova)(void);                                                         // One of the Nova's instructions
    void (*stepMicro)(void);                                                        // One microinstruction
    void (*reset)(void);
    DBGINFOFUNCTION info;
} DBGMACHINE;

void DBGSetMachine(const DBGMACHINE *machine);
void DBGSetIdle(void (*function)(void));                                            // Called all the time while stopped
void DBGStartStopped(void);                                                         // Start in the debugger (-debug)
void DBGExecute(int32_t clocks);                                                    // Run the CPU for this long, or not if it is stopped
bool DBGIsShowing(void);                                                            // The debugger's screen is on the display.
void DBGKeyPressed(uint8_t code);                                                   // For every key, as it goes down, that isn't the menu's
bool DBGIsStopped(void);
void DBGNewFrame(void);                                                             // CY is from here
