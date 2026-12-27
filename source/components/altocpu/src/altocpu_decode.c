// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      altocpu_decode.c
//      Purpose :   The control ROMs and RAM, and decoding what is in them
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A microinstruction, from its top bit : R (5), ALUF (4), BS (3), F1 (4), F2 (4), load T, load L, NEXT (10).
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "altocpu_local.h"

#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define UPSIDE_DOWN     (0x00088400)                                                // The top bits of F1 and F2, and load L, are kept the other way up

ALTOCPU alto;
static const uint16_t nothing = 0xFFFF;
uint8_t altoDispatches[1024],altoSources[1024];                                      // By IR 0-9 : what IDISP and ACSOURCE OR into NEXT

/**
 * @brief      What IDISP and ACSOURCE say for each of the Nova's instructions. The real one has a 256 x 4 ROM.
 *             These are the hardware manual's tables.
 */
static void _MakeTables(void) {
    for (int top = 0;top < 1024;top++) {                                            // The top ten bits of IR
        const int ir = top >> 2;
        if (ir & 0x80) { altoDispatches[top] = altoSources[top] = 3 - (top & 3);continue; } // Arithmetic : its shift
        const int group = ir >> 5,low = ir & 15,middle = ir & 31;
        altoDispatches[top] = (group == 0) ? (ir >> 3) & 3 : (group == 1) ? 4 : (group == 2) ? 5 : (low == 0) ? 1 : (low == 1) ? 0 :
                         (low == 6) ? 016 : (low == 016) ? 6 : low;
        int s = 016;
        if (group != 3) s = (ir & 4) ? 1 : 0;
        else switch (middle) {
            case 000:   s = 2;break;
            case 001:   s = 5;break;
            case 002:   s = 3;break;
            case 003:   s = 6;break;
            case 004:   s = 7;break;
            case 011:
            case 012:   s = 4;break;
            case 016:   s = 1;break;
            case 037:   s = 017;break;
        }
        altoSources[top] = s;
    }
}

/**
 * @brief      Take the memory. The decoded microinstructions are read all the time, so they are in the board's internal RAM.
 */
bool ALTOInitialise(void) {
    const uint32_t count = ALTO_BANKS * ALTO_BANK;
    #ifdef RUNTIME
    alto.ops = calloc(count,sizeof(ALTOOP));
    #else
    alto.ops = heap_caps_calloc(count,sizeof(ALTOOP),MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (alto.ops == NULL) alto.ops = calloc(count,sizeof(ALTOOP));
    #endif
    alto.words = calloc(count,4);
    _MakeTables();ALTOFindCode();
    return alto.ops != NULL && alto.words != NULL;
}

static uint8_t _Front(uint32_t bs,uint32_t aluf,uint32_t f1,uint32_t f2) {
    if (f1 == 11 || f1 == 12 || f1 == 14 || bs == 1 || bs == 3 || bs == 4 || bs == 6) return FRONT_GENERAL;
    if (bs == 7) return FRONT_DISP;
    if (bs == 0 && (f2 == 10 || f2 == 11 || f2 == 14)) return FRONT_AC;             // The emulator's DNS, ACDEST and ACSOURCE change R
    return (bs == 5 ? FRONT_MD : FRONT_PLAIN) + aluf;
}

static uint8_t _Function(uint32_t bs,uint32_t f1,uint32_t f2) {
    const bool isLoad = bs == 1;
    if (f1 == 7) f1 = 0;                                                            // (It has got its constant by now)
    if (f2 == 7) f2 = 0;
    if (f1 == 0 && f2 == 0) return isLoad ? FUNCTION_LOAD : FUNCTION_NONE;
    if (f1 == 2 && f2 == 0) return isLoad ? FUNCTION_TASK_LOAD : FUNCTION_TASK;
    if (isLoad && f2 == 11 && (f1 == 0 || f1 == 2)) return FUNCTION_LOAD_AC;
    if (isLoad && f2 == 10 && f1 < 7) return FUNCTION_SHIFT;
    if (isLoad) return (f1 == 6 && f2 == 0) ? FUNCTION_SWAP : FUNCTION_GENERAL;
    if (f1 == 3 && f2 == 0) return FUNCTION_BLOCK;
    if (f1 == 1 && f2 == 0) return FUNCTION_MAR;
    if (f1 == 0 && f2 == 6) return FUNCTION_STORE;
    if (f1 == 2 && f2 == 6) return FUNCTION_STORE_TASK;
    if (f1 == 0 && f2 == 1) return FUNCTION_ZERO;
    if ((f1 == 0 || f1 == 2) && f2 != 6) return FUNCTION_F2 + f2;
    return FUNCTION_GENERAL;
}

void ALTODecode(uint32_t address) {
    static const uint8_t isFromALU[16] = { 0,0,1,0,0,1,1,0,0,0,1,1,1,0,0,0 };       // For T
    const uint32_t w = alto.words[address];
    const uint32_t r = w >> 27,aluf = (w >> 23) & 15,f1 = (w >> 16) & 15,f2 = (w >> 12) & 15;
    uint32_t bs = (w >> 20) & 7;
    ALTOOP *op = &alto.ops[address];
    const uint16_t constant = alto.constants[(r << 3) | bs];
    const bool isConstant = f1 == 7 || f2 == 7;
    op->constant = (isConstant || bs > 4) ? constant : 0xFFFF;
    if (isConstant) bs = BS_CONSTANT;
    op->source = isConstant ? &op->constant : (bs == 0) ? &alto.r[r] : (bs == 1) ? &alto.r[r] : &nothing;           // (With load R it is where that goes)
    op->next = (w & 0x3FF) * sizeof(ALTOOP);
    op->bs = bs;op->aluf = aluf;op->f = (f1 << 4) | f2;
    op->r = r | ((w & 0x800) ? OP_LOADT : 0) | ((w & 0x400) ? OP_LOADL : 0) | (isFromALU[aluf] ? OP_TALU : 0);
    int function = _Function(bs,f1,f2);
    if (function == FUNCTION_NONE && (op->r & (OP_LOADT | OP_LOADL)) != (OP_LOADT | OP_LOADL)) { // What it loads is known now
        function = (op->r & OP_LOADL) ? FUNCTION_ONLY_L : !(op->r & OP_LOADT) ? FUNCTION_ONLY_NEXT : (op->r & OP_TALU) ? FUNCTION_ONLY_TALU : FUNCTION_ONLY_T;
    }
    op->function = function;
    op->code = NULL;
    const uint32_t front = _Front(bs,aluf,f1,f2);
    const int get = ((bs == 3 || bs == 4) && f1 < 11) ? (bs == 3 ? GET_S : GET_STORE_S) : (bs == BS_CONSTANT && front < FRONT_MD) ? GET_CONSTANT : (front < FRONT_MD || bs == 1) ? GET_PLAIN : (front < FRONT_GENERAL) ? GET_MD :
                    (front == FRONT_AC) ? GET_AC : (front == FRONT_DISP) ? GET_DISP : GET_GENERAL;
    op->code = ALTOWhole(WHOLE_KEY(get,aluf,function,(op->r >> 5) | ((function >= FUNCTION_F2 && f1 == 2) ? LOADS_TASK : 0)));
    if (op->code == NULL) op->code = altoFronts[front];
}

const void *ALTOFront(const ALTOOP *op) { return altoFronts[_Front(op->bs,op->aluf,op->f >> 4,op->f & 15)]; }

/**
 * @brief      The ROMs, as they were read from the chips.
 *
 * @param[in]  control   For each of two banks, eight chips of 1K x 4, the top four bits first
 * @param[in]  constant  Four chips of 256 x 4, the same
 */
void ALTOSetROMs(const uint8_t *const *control,const uint8_t *const *constant) {
    for (int i = 0;i < 256;i++) {                                                   // Its address and data lines are mixed up
        const int from = ((i & 1) << 7) | ((i & 2) << 1) | ((i & 4) >> 1) | ((i & 8) >> 3) | ((i >> 1) & 0x78);
        uint16_t d = 0;
        for (int chip = 0;chip < 4;chip++) for (int bit = 0;bit < 4;bit++) d = (d << 1) | ((constant[chip][from] >> bit) & 1);
        alto.constants[i] = ~d;
    }
    for (int i = 0;i < ALTO_BANK * 2;i++) {
        uint32_t d = 0;
        for (int chip = 0;chip < 8;chip++) d = (d << 4) | (control[(i / ALTO_BANK) * 8 + chip][~i & (ALTO_BANK - 1)] & 15);
        alto.words[i] = ~d ^ UPSIDE_DOWN;
    }
    for (int i = 0;i < ALTO_BANK * ALTO_BANKS;i++) ALTODecode(i);
}

void ALTOSetControl(int which) { alto.control = which; }

static inline uint32_t _RAMAddress(void) { return (BANK_RAM0 + ((alto.control == CONTROL_3K) ? (alto.controlAddress >> 12) & 3 : 0)) * ALTO_BANK + (alto.controlAddress & 0x3FF); }

/**
 * @brief      RDRAM : half of what is at controlAddress.
 */
uint16_t CONRead(void) {
    uint32_t w;
    if (alto.controlAddress & 0x800) w = alto.words[alto.controlAddress & 0x3FF];   // The ROM's
    else {
        const uint32_t a = _RAMAddress();
        if (a >= ALTO_BANKS * ALTO_BANK) return 0xFFFF;
        w = alto.words[a] ^ UPSIDE_DOWN;
    }
    return (alto.controlAddress & 0x400) ? w >> 16 : w;
}

void CONWrite(uint16_t high,uint16_t low) {
    const uint32_t a = _RAMAddress();
    if ((alto.controlAddress & 0x800) || a >= ALTO_BANKS * ALTO_BANK) return;
    alto.words[a] = (((uint32_t)high << 16) | low) ^ UPSIDE_DOWN;
    ALTODecode(a);
}

/**
 * @brief      SWMODE : the bank a task goes to depends on where it is, and the address that it goes to.
 */
int CONSwitch(int bank,uint32_t next) {
    const int n = (next >> 7) & 3;                                                  // NEXT[1-2]
    static const uint8_t big[ALTO_BANKS][4] = {
        { BANK_RAM0,BANK_RAM2,BANK_RAM1,BANK_RAM0 },{ BANK_RAM0,BANK_RAM2,BANK_RAM1,BANK_RAM0 },
        { BANK_ROM0,BANK_RAM2,BANK_RAM1,BANK_RAM1 },{ BANK_ROM0,BANK_RAM2,BANK_RAM0,BANK_RAM0 },{ BANK_ROM0,BANK_RAM1,BANK_RAM0,BANK_RAM0 }
    };
    static const uint8_t two[ALTO_BANKS][2] = {
        { BANK_RAM0,BANK_ROM1 },{ BANK_ROM0,BANK_RAM0 },{ BANK_ROM0,BANK_ROM1 },{ BANK_ROM0,BANK_ROM0 },{ BANK_ROM0,BANK_ROM0 }
    };
    if (alto.control == CONTROL_3K) return big[bank][n];
    if (alto.control == CONTROL_2K) return two[bank][n >> 1];
    return (bank == BANK_ROM0) ? BANK_RAM0 : BANK_ROM0;
}
