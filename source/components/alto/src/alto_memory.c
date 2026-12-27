// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_memory.c
//      Purpose :   The memory, and the part of it that is the machine's devices
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There are four banks of 64K words. The top 512 of each are the devices, whichever bank it is. A task has two bank
//      registers : one that MAR uses and one that XMAR does. The first bank, which nearly everything uses, is in the board's
//      internal RAM.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "alto_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define IO_BUTTONS      (0177030)                                                   // to 177033
#define IO_KEYBOARD     (0177034)                                                   // to 177037
#define IO_ERROR_STATUS (0177025)
#define IO_BANKS        (0177740)                                                   // to 177757

uint16_t *memBanks[MEM_BANKS];
static uint16_t registers[ALTO_TASKS];

void *MEMAllocate(uint32_t size,bool isFast) {
    void *p = NULL;
    #ifndef RUNTIME
    if (isFast) p = heap_caps_calloc(1,size,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (p == NULL) p = heap_caps_calloc(1,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
    return (p != NULL) ? p : calloc(1,size);
}

bool MEMInitialise(void) {
    for (int i = 0;i < MEM_BANKS;i++) {
        memBanks[i] = MEMAllocate(MEM_BANK * 2,i == 0);
        if (memBanks[i] == NULL) return false;
    }
    MEMReset();
    return true;
}

void MEMPowerUp(void) { for (int i = 0;i < MEM_BANKS;i++) memset(memBanks[i],0,MEM_BANK * 2); }

static void _SetBanks(int task,uint16_t d) {
    registers[task] = d;
    alto.tasks[task].normal = memBanks[(d >> 2) & 3];alto.tasks[task].extended = memBanks[d & 3];
}
void MEMReset(void) { for (int i = 0;i < ALTO_TASKS;i++) _SetBanks(i,0); }

uint16_t MEMFetchIO(uint32_t a) {
    if (a >= IO_BANKS && a < IO_BANKS + ALTO_TASKS) return registers[a - IO_BANKS] | 0xFFF0;
    if (a >= IO_KEYBOARD && a < IO_KEYBOARD + 4) return INTKeyboard(a - IO_KEYBOARD);
    if (a >= IO_BUTTONS && a < IO_BUTTONS + 4) return INTButtons();
    if (a == IO_ERROR_STATUS) return 0xFFFF;                                        // Its bits are 0 for an error : there are none
    return 0;
}

void MEMStoreIO(uint32_t a,uint16_t d) { if (a >= IO_BANKS && a < IO_BANKS + ALTO_TASKS) _SetBanks(a - IO_BANKS,d); }

uint16_t MEMPeek(uint32_t a) {
    const uint32_t low = a & 0xFFFF;
    return (low >= 0xFE00) ? MEMFetchIO(low) : memBanks[(a >> 16) & 3][low];
}
void MEMPoke(uint32_t a,uint16_t d) {
    const uint32_t low = a & 0xFFFF;
    if (low >= 0xFE00) MEMStoreIO(low,d); else memBanks[(a >> 16) & 3][low] = d;
}
