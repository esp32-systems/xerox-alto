// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_events.c
//      Purpose :   What happens at a time, and what the tasks' special functions do
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There are few, so the next is found by looking at them all.
//

#include "common_module.h"
#include "alto_module.h"

#define NEVER           (0x40000000)                                                // This far ahead of the time that it is

uint32_t evtNext = 0;
static uint32_t due[EVENTS];
static uint32_t isSet = 0;                                                          // A bit each

//
//      The lowest bit that is set. (The board has no instruction for it, and the compiler's function is in flash.)
//
static const uint8_t lowest[1 << EVENTS] = {
    #define TWO(n)      n,0
    #define FOUR(n)     TWO(n),TWO(1)
    #define EIGHT(n)    FOUR(n),FOUR(2)
    #define SIXTEEN(n)  EIGHT(n),EIGHT(3)
    #define HALF(n)     SIXTEEN(n),SIXTEEN(4)
    HALF(0),HALF(5),HALF(6),HALF(5)
};
_Static_assert(EVENTS == 7,"The table is for seven");

//
//      Room for another of the display's words is by far the commonest, so it is kept apart : the next of the others is known, and
//      the next of all is the sooner of that and the room's.
//
#define ROOM            (1u << EVENT_FIFO)
static uint32_t otherNext = 0;

static inline void _Choose(void) {
    uint32_t next = otherNext;
    if ((isSet & ROOM) && (int32_t)(due[EVENT_FIFO] - next) < 0) next = due[EVENT_FIFO];
    evtNext = next;
}

static void KEEPINRAM(_FindNext)(void) {
    uint32_t next = alto.now + NEVER;
    for (uint32_t bits = isSet & ~ROOM;bits != 0;bits &= bits - 1) {
        const uint32_t at = due[lowest[bits]];
        if ((int32_t)(at - next) < 0) next = at;
    }
    otherNext = next;
}

void EVTReset(void) { isSet = 0;evtNext = otherNext = alto.now + NEVER; }

void KEEPINRAM(EVTSet)(int which,uint32_t at) {                                     // (Not for the room)
    const uint32_t bit = 1u << which;
    const bool wasNext = (isSet & bit) && due[which] == otherNext;                  // Only then is another perhaps the next now
    due[which] = at;isSet |= bit;
    if ((int32_t)(at - otherNext) < 0) otherNext = at; else if (wasNext) _FindNext();
    _Choose();
    if ((int32_t)(evtNext - alto.stop) < 0) alto.stop = evtNext;
}

void KEEPINRAM(EVTSetRoom)(uint32_t at) {
    due[EVENT_FIFO] = at;isSet |= ROOM;
    const uint32_t next = ((int32_t)(at - otherNext) < 0) ? at : otherNext;
    evtNext = next;
    if ((int32_t)(next - alto.stop) < 0) alto.stop = next;
}

void KEEPINRAM(EVTCancel)(int which) { if (isSet & (1u << which)) { isSet &= ~(1u << which);_FindNext();_Choose(); } }

void KEEPINRAM(EVTRun)(uint32_t now) {
    static void (*const events[EVENTS])(uint32_t at) = { DISLine,DISRoom,DSKSector,DSKLate,DSKWord,DSKSeek,ETHWord };
    if ((int32_t)(now - otherNext) < 0) {                                           // It is only the room
        isSet &= ~ROOM;evtNext = otherNext;
        DISRoom(now);
        return;
    }
    for (uint32_t bits = isSet;bits != 0;bits &= bits - 1) {
        const int n = lowest[bits];
        if ((int32_t)(now - due[n]) >= 0 && (isSet & (1u << n))) { isSet &= ~(1u << n);events[n](due[n]); }
    }
    _FindNext();_Choose();
}

// *******************************************************************************************
//
//                                      For the processor
//
// *******************************************************************************************

void DEVStart(uint32_t bus) { ETHStart(bus); }                                      // (and others that aren't here)
uint16_t DEVHostAddress(void) { return 0xFF00 | ETHGetHost(); }

void KEEPINRAM(DEVTaskStarts)(uint32_t task) {
    if (task == TASK_CURSOR || task == TASK_HORIZONTAL || task == TASK_VERTICAL) alto.wake &= ~(1u << task);
    else if (task == TASK_SECTOR) DSKSectorStarts();
}

void KEEPINRAM(DEVBlock)(uint32_t task) {
    if (task == TASK_WORD || task == TASK_HORIZONTAL) DISBlock(task);
    else if (task == TASK_DISK) DSKWordBlocks();
}

/**
 * @brief      It isn't quite a reset : what is in the registers stays. The sector task gets to its start straight away.
 */
void DEVSoftReset(void) {
    MEMReset();ETHReset();
    alto.wake = (alto.wake | (1u << TASK_SECTOR)) & ~(1u << TASK_DISK);
}

uint32_t KEEPINRAM(DEVBus)(uint32_t task,uint32_t bs,uint32_t f1) {
    if (task == TASK_DISK || task == TASK_SECTOR) return (bs == 3) ? DSKStatus() : DSKData();
    return (task == TASK_ETHERNET && bs == 4) ? ETHRead() : 0xFFFF;
}
uint32_t DEVBusLate(uint32_t task,uint32_t f1) { return (task == TASK_ETHERNET) ? ETHBus(f1) : 0xFFFF; }

void KEEPINRAM(DEVFunction1)(uint32_t task,uint32_t f1,uint32_t bus) {
    if (task == TASK_DISK || task == TASK_SECTOR) DSKFunction1(f1,bus);
    else if (task == TASK_ETHERNET) ETHFunction1(f1);
}

uint32_t KEEPINRAM(DEVFunction2)(uint32_t task,uint32_t f2,uint32_t bus) {
    switch (task) {
        case TASK_WORD:
            if (f2 == 8) DEVWord(bus);
            break;
        case TASK_CURSOR:
            if (f2 == 8) DISSetCursorX(bus);
            if (f2 == 9) DISSetCursor(bus);
            break;
        case TASK_HORIZONTAL:
            if (f2 == 9) { DISSetMode(bus);return bus >> 15; }
            return f2 == 8 && DISIsEven();
        case TASK_VERTICAL:
            return f2 == 8 && DISIsEven();
        case TASK_DISK:
        case TASK_SECTOR:
            return DSKFunction2(task,f2);
        case TASK_ETHERNET:
            return ETHFunction2(f2,bus);
    }
    return 0;
}
