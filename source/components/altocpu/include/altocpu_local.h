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
       FUNCTION_F2,FUNCTION_BLOCK = FUNCTION_F2 + 6,FUNCTION_SWAP,FUNCTIONS = FUNCTION_F2 + 16 };
                                                                                    // WRITE is after WRTRAM. The last 16 are only an F2, and perhaps TASK,
                                                                                    // but F2 6 and 7 are never there : those are F1's BLOCK, and load R from L with its bytes swapped

//
//      The microinstructions that are run most have their own code, all in one piece.
//
enum { GET_PLAIN,GET_MD,GET_GENERAL,GET_AC,GET_DISP,GET_CONSTANT,GET_S,GET_STORE_S }; // Which front it is, without the ALU
#define WHOLE_KEY(get,aluf,function,loads)  (((get) << 13) | ((aluf) << 9) | ((function) << 4) | (loads))
#define LOADS_TASK      (8)                                                         // With OP_LOADT and so on, shifted down : F1 is TASK, if the function is only an F2

extern const void *altoFronts[FRONTS];                                              // Where the code for each front is
const void *ALTOWhole(uint32_t key);                                                // The code for one that has its own, or NULL
void ALTOFindCode(void);                                                            // They are known after this
const void *ALTOFront(const ALTOOP *op);                                            // The front of one, whether or not it has its own

#define PENDING_READ    (1)                                                         // RDRAM, WRTRAM, SWMODE and a reset are done by the next microinstruction
#define PENDING_WRITE   (2)
#define PENDING_MODE    (4)
#define PENDING_RESET   (8)

uint16_t CONRead(void);
void CONWrite(uint16_t high,uint16_t low);
int CONSwitch(int bank,uint32_t next);
