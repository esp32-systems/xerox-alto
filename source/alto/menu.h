// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      menu.h
//      Purpose :   The menu, and its settings.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

bool MENKey(uint8_t code);                                                          // One has gone down : true if it is the menu's
bool MENUpdate(void);                                                               // Call it all the time : true if it is open
void MENAskForDisk(void);                                                           // Open it, as there is no disk
int MENText(const char **text);                                                     // What it shows, all its rows, and which is chosen. -1 : it is shut
void SETLoadDisplay(void);                                                          // First : what the display's size is to be
void SETLoad(void);                                                                 // Before the command line's options
bool SETSave(void);
