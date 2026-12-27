// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   Keys for the emulator itself, and the keyboard and mouse for the machine
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // All the time
void INPRestart(void);                                                              // Turn it off and on
bool INPStart(const char *name);                                                    // With this disk
void INPHoldButtons(int buttons);                                                   // As if the mouse's were down (control.py)
void INPTurnWheel(int clicks);                                                      // And its wheel
