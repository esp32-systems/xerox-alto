// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      altocpu_module.h
//      Purpose :   The Alto's microprogrammed processor : its state, and what can be done with it
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      One processor is shared by 16 tasks. Task 0 emulates a Nova, and the others are parts of the disk, the display and so
//      on. Each microinstruction is 32 bits. It is decoded once, when it is read from a ROM or written to the control RAM,
//      into an ALTOOP. altocpu_run.c runs them.
//
//      The parts of the machine that a task works with are not here : what they have to have is at the end of this.
//

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define ALTO_CLOCK      (5882353)                                                   // Microinstructions a second : 170ns each
#define ALTO_TASKS      (16)
#define ALTO_BANK       (1024)                                                      // Microinstructions in a bank

enum { TASK_EMULATOR = 0,TASK_SECTOR = 4,TASK_ETHERNET = 7,TASK_REFRESH = 8,TASK_WORD = 9,TASK_CURSOR = 10,TASK_HORIZONTAL = 11,TASK_VERTICAL = 12,
       TASK_PARITY = 13,TASK_DISK = 14 };
enum { BANK_ROM0,BANK_ROM1,BANK_RAM0,BANK_RAM1,BANK_RAM2,ALTO_BANKS };
enum { CONTROL_1K,CONTROL_2K,CONTROL_3K,CONTROLS };                                 // 1K ROM and 1K RAM ; 2K and 1K ; 1K and 3K

//
//      A decoded one. 16 bytes on the board.
//
typedef struct {
    const uint16_t *source;                                                         // What goes on the bus, if it is that simple
    uint16_t next;                                                                  // The next one's address, before what is ORed in : in bytes from the bank's start
    uint16_t constant;                                                              // From the constant ROM, or $FFFF : ANDed with the bus
    const void *code;                                                               // Where to go to do it
    uint8_t function;                                                               // FUNCTION_... : what comes after the ALU, if that is by itself
    uint8_t f;                                                                      // F1 in the high half, F2 in the low
    uint8_t r;                                                                      // R in bits 0-4, and OP_...
    uint8_t bs : 4,aluf : 4;                                                        // As they are in the microinstruction
} ALTOOP;

#define OP_LOADT        (0x20)
#define OP_LOADL        (0x40)
#define OP_TALU         (0x80)                                                      // T is loaded from the ALU, and not the bus

_Static_assert((sizeof(ALTOOP) & (sizeof(ALTOOP) - 1)) == 0,"What is ORed into next is in bytes too");

typedef struct {
    uint16_t pc,modify;                                                             // If it isn't running : its next microinstruction, and what will be ORed into that one's next
    uint32_t m;                                                                     // Only the emulator's is a register, its bottom 16 bits : the rest are never read
    uint16_t *normal,*extended;                                                     // The banks of memory that it uses
} ALTOTASK;

typedef struct {
    uint16_t r[32];
    uint32_t l;                                                                     // L, and the carry of the ALU when it was loaded, in bit 16
    uint32_t t;
    uint32_t ir,skip,carry;                                                         // The Nova's. Its accumulators and PC are in R

    uint32_t now;                                                                   // Microinstructions, or cycles of 170ns, since it was turned on
    uint32_t stop;                                                                  // When something else has to be looked at
    uint32_t until;                                                                 // When ALTORun() returns
    uint32_t wake;                                                                  // The tasks that want to run, a bit for each
    uint32_t task;                                                                  // The one that is running
    ALTOTASK tasks[ALTO_TASKS];
    uint8_t bank[ALTO_TASKS];                                                       // BANK_...

    uint32_t memoryAt;                                                              // When the last memory cycle started
    uint32_t mar;                                                                   // Its address
    uint16_t *memoryBase;                                                           // and bank
    _Alignas(4) uint16_t md[2];                                                                 // The two words that it read, the even one first
    const uint16_t *mdAt;                                                           // The one that will be asked for. The next is the other

    const ALTOOP *fresh;                                                            // The first after a change of task
    uint32_t waiting,following;                                                     // PENDING_... for the next microinstruction, and for this one's end
    uint32_t switchTo,switchAt;
    bool isSwitching,isChecking,isStopped;
    ALTOOP patched;

    uint32_t controlAddress;                                                        // For RDRAM and WRTRAM : the ALU, whenever T was loaded
    uint16_t resetMode;                                                             // RMR
    uint16_t sBank;                                                                 // Which S registers
    uint16_t s[8][32];
    uint16_t *sNow;                                                                 // Those of sBank
    ALTOOP *ops;                                                                    // ALTO_BANKS banks
    uint32_t *words;                                                                // And as they were
    uint16_t constants[256];
    int control;                                                                    // CONTROL_...
} ALTOCPU;

extern ALTOCPU alto;

#define NOVA_PC         (alto.r[6])
#define NOVA_START      (020)                                                       // In ROM0. An instruction of the Nova's starts here
static inline int ALTOAccumulator(int n) { return 3 - n; }                          // Where the Nova's are, in R

bool ALTOInitialise(void);                                                          // Take the memory. false : there isn't enough
void ALTOSetROMs(const uint8_t *const *control,const uint8_t *const *constant);     // Sixteen of 1K x 4, and four of 256 x 4, in the order of altocpu_decode.c
void ALTOSetControl(int which);                                                     // CONTROL_... : reset it after this
void ALTOReset(void);                                                               // As it is when it is turned on
void ALTORun(uint32_t until);                                                       // Until now is this, or a few more
void ALTORunChecked(uint32_t until,bool (*check)(uint32_t task,uint32_t address));  // Asks before each microinstruction, which has its bank in bits 10-12. true stops
bool ALTOAtNova(uint32_t task,uint32_t address);                                    // One of the Nova's instructions is about to start
uint32_t ALTOAddress(uint32_t task);                                                // A task's next microinstruction, with its bank
void ALTODecode(uint32_t address);                                                  // It has been written
extern uint8_t altoDispatches[1024],altoSources[1024];                              // What IDISP and ACSOURCE OR into NEXT, by IR 0-9
static inline uint16_t ALTOGetM(void) { return alto.tasks[TASK_EMULATOR].m; }
static inline uint8_t ALTODispatch(uint32_t ir) { return altoDispatches[ir >> 6]; }
static inline uint8_t ALTOSource(uint32_t ir) { return altoSources[ir >> 6]; }

// altocpu_disassemble.c. In lower case
void ALTODisassemble(uint32_t address,uint32_t task,char *text);                    // A microinstruction, as that task would see it
void NOVADisassemble(uint16_t address,uint16_t word,char *text);

//
//      What the machine has to have.
//
void MEMStoreIO(uint32_t address,uint16_t d);                                       // At $FE00 and above
uint16_t MEMFetchIO(uint32_t address);
void EVTRun(uint32_t now);                                                          // Do what is due
extern uint32_t evtNext;                                                            // When the next is
void DEVStart(uint32_t bus);                                                        // STARTF
uint16_t DEVHostAddress(void);                                                      // RSNF
uint16_t INTMouseBits(void);                                                        // <-MOUSE : 4 bits, and the rest are 1s
#define DEV_STARTS      ((1u << TASK_SECTOR) | (1u << TASK_CURSOR) | (1u << TASK_HORIZONTAL) | (1u << TASK_VERTICAL)) // The tasks that this does something for
void DEVTaskStarts(uint32_t task);                                                  // It has just been given the processor
void DEVBlock(uint32_t task);                                                       // Its F1 was BLOCK
void DEVSoftReset(void);
uint32_t DEVBus(uint32_t task,uint32_t bs,uint32_t f1);                             // Bus source 3 or 4 of a task other than 0
uint32_t DEVBusLate(uint32_t task,uint32_t f1);                                     // An F1 that puts something on the bus : ANDed
void DEVFunction1(uint32_t task,uint32_t f1,uint32_t bus);                          // F1 8-15 of a task other than 0
void DEVWord(uint32_t bus);                                                          // The same for the word task's F2 8, the commonest by far
uint32_t DEVFunction2(uint32_t task,uint32_t f2,uint32_t bus);                      // F2 8-15 : what it ORs into NEXT
