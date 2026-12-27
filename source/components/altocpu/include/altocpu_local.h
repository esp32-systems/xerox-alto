// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      altocpu_local.h
//      Purpose :   What the parts of the processor share
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "altocpu_module.h"

#define BS_CONSTANT     (8)                                                         // In an ALTOOP : F1 or F2 is CONSTANT, so BS is only part of its address

enum { FRONT_PLAIN,FRONT_MD = 16,FRONT_GENERAL = 32,FRONT_READ,FRONT_AC,FRONT_DISP,FRONTS };
                                                                                    // The first two are 16 each, by ALUF. FRONT_READ is after RDRAM
enum { FUNCTION_NONE,FUNCTION_LOAD,FUNCTION_TASK,FUNCTION_TASK_LOAD,FUNCTION_MAR,FUNCTION_STORE,FUNCTION_STORE_TASK,FUNCTION_ZERO,FUNCTION_GENERAL,
       FUNCTION_WRITE,FUNCTION_LOAD_AC,FUNCTION_SHIFT,FUNCTION_ONLY_NEXT,FUNCTION_ONLY_T,FUNCTION_ONLY_TALU,FUNCTION_ONLY_L,
       FUNCTION_F2,FUNCTIONS = FUNCTION_F2 + 16 };
                                                                                    // WRITE is after WRTRAM. The last 16 are only an F2, and perhaps TASK

extern int16_t altoFronts[FRONTS],altoFunctions[FUNCTIONS];                          // Where the code for each is
void ALTOFindCode(void);                                                            // They are known after this

#define PENDING_READ    (1)                                                         // RDRAM, WRTRAM, SWMODE and a reset are done by the next microinstruction
#define PENDING_WRITE   (2)
#define PENDING_MODE    (4)
#define PENDING_RESET   (8)

uint16_t CONRead(void);
void CONWrite(uint16_t high,uint16_t low);
int CONSwitch(int bank,uint32_t next);
