// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      altocpu_run.c
//      Purpose :   Running the microinstructions
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The hundred kinds that are 19 in 20 of those run have their own code, in one piece : WHOLES. The others
//      have two parts. The front gets what is on the bus, and does the ALU's work ; there is one for each ALU function,
//      for the simple sources and for memory. Its function does what F1 and F2 say, and loads R. Then T and L are loaded.
//
//      Time is counted in microinstructions. When one has to wait for the memory, now is moved on. Everything else that
//      happens, happens when now gets to stop : a device's event, a change of task, or something that a microinstruction
//      left for the next.
//
//      What F1 and F2 say about NEXT is ORed into the next one's, and not this one's : it is kept in modify.
//

#include <string.h>
#include "common_module.h"
#include "altocpu_local.h"

#define READ_AT         (4)                                                         // Cycles after MAR is loaded that the memory can be read,
#define STORE_AT        (2)                                                         // written,
#define FREE_AT         (5)                                                         // and used again
#define IO_ADDRESS      (0xFE00)

static bool (*check)(uint32_t task,uint32_t address) = NULL;

uint32_t ALTOAddress(uint32_t task) { return alto.bank[task] * ALTO_BANK + alto.tasks[task].pc; }
bool ALTOAtNova(uint32_t task,uint32_t address) { return task == TASK_EMULATOR && address == NOVA_START; }

/**
 * @brief      A memory cycle reads two words, and the one asked for is wanted first. Another read gets the other.
 */
static void __attribute__((noinline)) KEEPINRAM(_ReadIO)(uint32_t address) {
    const uint16_t first = MEMFetchIO(address);
    alto.md[address & 1] = first;alto.md[~address & 1] = MEMFetchIO(address ^ 1);
}

static const uint8_t highest[256] = {                                               // Which is the top bit
    #define TWO(n)      n,n
    #define FOUR(n)     TWO(n),TWO(n)
    #define SIXTEEN(n)  FOUR(n),FOUR(n),FOUR(n),FOUR(n)
    0,0,TWO(1),FOUR(2),FOUR(3),FOUR(3),SIXTEEN(4),SIXTEEN(5),SIXTEEN(5),
    SIXTEEN(6),SIXTEEN(6),SIXTEEN(6),SIXTEEN(6),SIXTEEN(7),SIXTEEN(7),SIXTEEN(7),SIXTEEN(7),SIXTEEN(7),SIXTEEN(7),SIXTEEN(7),SIXTEEN(7)
};

//
//      The emulator's ACSOURCE, ACDEST and DNS change the bottom bits of R's number.
//
static inline uint32_t _Register(const ALTOOP *op,uint32_t task) {
    const uint32_t r = op->r & 31,f2 = op->f & 15;
    if (task != TASK_EMULATOR || op->bs == BS_CONSTANT) return r;
    if (f2 == 14) return (r & ~3u) | (((alto.ir >> 13) & 3) ^ 3);
    if (f2 == 11 || f2 == 10) return (r & ~3u) | (((alto.ir >> 11) & 3) ^ 3);
    return r;
}

/**
 * @brief      The bus, for any microinstruction but one that reads the memory.
 */
static uint32_t KEEPINRAM(_Bus)(const ALTOOP *op,uint32_t task) {
    const uint32_t f1 = op->f >> 4;
    uint32_t bus = 0xFFFF;
    switch (op->bs) {
        case 0: bus = alto.r[_Register(op,task)];break;
        case 1: bus = 0;break;
        case 3: if (task == TASK_EMULATOR) bus = (op->r & 31) ? alto.sNow[op->r & 31] : ALTOGetM(); else bus = DEVBus(task,3,f1);
                break;
        case 4: if (task == TASK_EMULATOR) alto.sNow[op->r & 31] = ALTOGetM(); else bus = DEVBus(task,4,f1);
                break;
        case 6: bus = INTMouseBits();break;
        case 7: bus = alto.ir & 0xFF;
                if ((alto.ir & 0x300) && (bus & 0x80)) bus |= 0xFF00;
                break;
    }
    if (f1 == 14 && task == TASK_EMULATOR) bus &= DEVHostAddress();
    if (f1 >= 11 && task == TASK_ETHERNET) bus &= DEVBusLate(task,f1);
    return bus & op->constant;
}

/**
 * @brief      STARTF with the top bit : every task starts again, in the ROM or the RAM as RMR says.
 */
static void _SoftReset(void) {
    for (int i = 0;i < ALTO_TASKS;i++) {
        alto.tasks[i].pc = i;alto.tasks[i].modify = 0;
        alto.bank[i] = (alto.resetMode & (1 << i)) ? BANK_ROM0 : BANK_RAM0;
    }
    alto.resetMode = 0xFFFF;
    DEVSoftReset();
}

void ALTOReset(void) {
    memset(alto.r,0,sizeof(alto.r));memset(alto.s,0,sizeof(alto.s));
    for (int i = 0;i < ALTO_TASKS;i++) alto.tasks[i].m = 0;
    alto.l = alto.t = alto.ir = alto.skip = alto.carry = 0;
    alto.now = alto.stop = alto.until = 0;
    alto.memoryAt = alto.now - FREE_AT;alto.mar = 0;alto.md[0] = alto.md[1] = 0;alto.mdAt = alto.md;
    alto.fresh = NULL;alto.waiting = alto.following = 0;alto.isSwitching = false;
    alto.controlAddress = 0;alto.sBank = 0;alto.sNow = alto.s[0];
    alto.resetMode = 0xFFFF;
    for (int i = ALTO_BANK * BANK_RAM0;i < ALTO_BANK * ALTO_BANKS;i++) { alto.words[i] = 0;ALTODecode(i); }
    alto.task = TASK_EMULATOR;
    alto.wake = 1 << TASK_EMULATOR;
    _SoftReset();
}

//
//      The emulator's DNS : shift, find the new carry, and see if the Nova is to skip. true if R is to be loaded.
//
static inline bool _NovaShift(uint32_t *shifted,uint32_t l,uint32_t f1) {
    const uint32_t ir = alto.ir,how = (ir >> 4) & 3,function = (ir >> 8) & 7,d = l & 0xFFFF;
    uint32_t carry = (how == 0) ? alto.carry : (how == 1) ? 0 : (how == 2) ? 1 : alto.carry ^ 1,result = *shifted;
    if ((0x7A >> function) & 1) carry ^= l >> 16;                                   // Those that add
    if (f1 == 4) { result = ((d << 1) & 0xFFFF) | carry;carry = d >> 15; }
    if (f1 == 5) { result = (d >> 1) | (carry << 15);carry = d & 1; }
    *shifted = result;
    bool skip = false;
    switch ((ir >> 1) & 3) {                                                        // The bottom bit turns each round
        case 0: break;
        case 1: skip = carry == 0;break;
        case 2: skip = result == 0;break;
        case 3: skip = carry == 0 || result == 0;break;
    }
    alto.skip = skip ^ (ir & 1);
    if (ir & 8) return false;
    alto.carry = carry;
    return true;
}

// *******************************************************************************************
//
//                                      Running them
//
// *******************************************************************************************

#define JUMP(to)        goto *(to)
#define OP_AT(at)       (const ALTOOP *)((const uint8_t *)ops + (at))
#define NEXT()          { if ((int32_t)(++now - alto.stop) >= 0) goto event;op = OP_AT(pc);pc = op->next;JUMP(op->code); }
#define NEXT_MODIFIED() { if ((int32_t)(++now - alto.stop) >= 0) goto event;START(); }
#define START()         { op = OP_AT(pc);pc = op->next | modify;modify = 0;HIDE(modify);JUMP(op->code); }
#define HIDE(x)         __asm__("" : "+r"(x))                                       // GCC would see that it is always 0, and set it again each time
#define MODIFY(n)       modify = (n) * sizeof(ALTOOP)
#define LOAD() { \
        if (op->r & OP_LOADT) { t = (op->r & OP_TALU) ? alu & 0xFFFF : bus;alto.controlAddress = alu; } \
        if (op->r & OP_LOADL) { l = alu;self->m = alu; } \
    }
#define END()           { LOAD();NEXT(); }                                          // (modify is always 0, but after what changes it)
#define END_MODIFIED()  { LOAD();NEXT_MODIFIED(); }                                          // (Copied, not shared, so that each jump can be predicted)
#define FUNCTION()      JUMP(functions[op->function])
#define OTHER(at)       (const uint16_t *)((uintptr_t)(at) ^ 2)
#define BUS_SOURCE()    bus = *op->source
#define BUS_MEMORY()    { if ((int32_t)(now - alto.memoryAt) < READ_AT) now = alto.memoryAt + READ_AT; \
                          const uint16_t *at = alto.mdAt;bus = *at & op->constant;alto.mdAt = OTHER(at); }

//
//      Bit 16 is the carry. The logical ones have none.
//
#define ALU_0           bus
#define ALU_1           t
#define ALU_2           (bus | t)
#define ALU_3           (bus & t)
#define ALU_4           (bus ^ t)
#define ALU_5           (bus + 1)
#define ALU_6           (bus + 0xFFFF)
#define ALU_7           (bus + t)
#define ALU_8           (bus + (t ^ 0xFFFF) + 1)
#define ALU_9           (bus + (t ^ 0xFFFF))
#define ALU_10          (bus + t + 1)
#define ALU_11          (bus + alto.skip)
#define ALU_12          (bus & t)
#define ALU_13          (bus & ~t)
#define ALU_14          bus
#define ALU_15          bus

#define FRONT(n)        plain##n: BUS_SOURCE();alu = ALU_##n;FUNCTION(); \
                        memory##n: BUS_MEMORY();alu = ALU_##n;FUNCTION();
#define EACH(x)         x(0) x(1) x(2) x(3) x(4) x(5) x(6) x(7) x(8) x(9) x(10) x(11) x(12) x(13) x(14) x(15)
#define ALU_CASE(n)     case n: alu = ALU_##n;break;
#define PLAIN_LABEL(n)  &&plain##n,
#define MEMORY_LABEL(n) &&memory##n,

#define STORE() { \
        const uint32_t since = now - alto.memoryAt; \
        if (since < STORE_AT) now = alto.memoryAt + STORE_AT; \
        if (since < READ_AT) { \
            const uint32_t mar = alto.mar; \
            alto.mar = mar ^ 1;alto.mdAt = OTHER(alto.mdAt); \
            if (mar < IO_ADDRESS) alto.memoryBase[mar] = bus; else MEMStoreIO(mar,bus); \
        } \
    }

typedef uint32_t __attribute__((may_alias)) PAIR;
#define ADDRESS(banks) { \
        if (now - alto.memoryAt < FREE_AT) now = alto.memoryAt + FREE_AT; \
        const uint32_t to = alu & 0xFFFF; \
        uint16_t *base = self->banks; \
        alto.memoryAt = now;alto.mar = to;alto.memoryBase = base; \
        alto.mdAt = (const uint16_t *)((uintptr_t)alto.md | ((to & 1) * 2)); \
        if (to < IO_ADDRESS) *(PAIR *)alto.md = *(const PAIR *)((uintptr_t)(base + to) & ~(uintptr_t)3); else _ReadIO(to); \
    }

//
//      The task that is to be next is chosen now, but the next microinstruction is still this one's. The first after a change
//      can't ask.
//
#define CHANGE_TASK() { \
        if (op == alto.fresh) alto.fresh = NULL; \
        else { \
            const uint32_t wake = alto.wake; \
            const bool isOther = (wake >> task) != 1; \
            alto.isSwitching = isOther; \
            if (isOther) { \
                alto.switchTo = (wake >> 8) ? 8 + highest[wake >> 8] : highest[wake]; \
                alto.switchAt = now + 2; \
                if ((int32_t)(alto.stop - alto.switchAt) > 0) alto.stop = alto.switchAt; \
            } \
        } \
    }

//
//      Those with their own code : which GET_..., the ALU function, FUNCTION_... and what is loaded, as WHOLE_KEY(). They were
//      counted in the Executive, Bravo, Smalltalk-76, Galaxian and the diagnostics, and are in order. Everything in the macro
//      is known when it is compiled, so what isn't wanted goes.
//
#define WHOLES(x) \
        x(0,0,1,0) x(0,0,7,2) x(0,0,4,1) x(0,9,15,2) x(1,0,24,8) x(5,7,21,2) x(0,11,4,5) x(5,10,18,6) \
        x(1,0,28,3) x(3,0,30,1) x(1,0,24,0) x(0,0,12,0) x(0,0,4,0) x(0,0,13,1) x(4,7,29,10) x(5,0,13,1) \
        x(1,0,2,2) x(0,0,10,0) x(0,0,3,0) x(0,6,14,5) x(0,0,11,0) x(0,0,5,0) x(5,3,15,2) x(0,4,4,0) \
        x(0,0,24,8) x(0,0,25,0) x(1,0,29,10) x(4,7,4,2) x(3,0,27,2) x(0,0,19,8) x(0,0,2,2) x(0,1,1,2) \
        x(5,0,0,3) x(0,0,15,2) x(2,0,20,0) x(0,4,4,1) x(0,13,0,3) x(5,2,19,5) x(5,10,19,5) x(0,0,23,0) \
        x(0,0,22,2) x(0,6,4,4) x(0,6,7,6) x(5,10,14,5) x(0,7,17,10) x(1,3,25,3) x(0,7,2,2) x(5,12,0,7) \
        x(1,0,12,0) x(7,0,12,0) x(0,6,17,14) x(4,0,20,0) x(0,7,4,0) x(0,5,7,5) x(0,6,18,6) x(3,8,27,10) \
        x(5,7,2,2) x(0,1,3,2) x(3,7,27,10) x(5,12,15,6) x(1,0,13,1) x(0,0,2,0) x(1,0,15,2) x(6,0,13,1) \
        x(0,0,20,0) x(0,0,22,0) x(0,0,1,1) x(5,10,2,6) x(3,3,27,10) x(0,0,2,3) x(5,0,2,2) x(6,7,15,2) \
        x(0,7,15,2) x(6,0,4,0) x(0,8,15,2) x(6,0,15,2) x(3,9,27,10) x(6,0,5,0) x(6,7,4,2) x(0,0,20,8) \
        x(6,0,0,3) x(0,0,0,3) x(5,7,19,2) x(0,5,4,4) x(6,8,15,2) x(0,0,21,0) x(5,8,15,2) x(7,1,15,2) \
        x(5,0,4,0) x(5,0,28,0) x(0,12,2,7) x(0,12,14,5) x(4,0,20,8) x(6,0,20,8) x(0,0,17,8) x(0,6,7,7) \
        x(0,9,4,0) x(5,7,18,2) x(5,9,18,2) x(0,0,17,10) x(1,2,14,5) x(5,0,15,2) x(0,0,24,0) x(0,0,19,1) \
        x(0,4,2,2) x(6,0,24,2) x(6,12,15,6) x(0,0,7,1) x(0,13,15,2) x(4,0,13,1) x(0,0,18,1) x(1,7,15,2) \
        x(0,0,3,2)

#define TASK_TOO(function,loads)    { if ((loads) & LOADS_TASK) CHANGE_TASK(); }
#define ALU_IS_16(n)    ((n) <= 4 || (n) == 12)                                     // No more than 16 bits, with no carry
#define WHOLE(get,aluf,function,loads) whole_##get##_##aluf##_##function##_##loads: { \
        uint32_t bus = 0,alu;                                                       /* (Its own : the others are kept for the second part) */ \
        if (get == GET_PLAIN) { \
            if (function == FUNCTION_LOAD || function == FUNCTION_TASK_LOAD || function == FUNCTION_LOAD_AC || function == FUNCTION_SHIFT || function == FUNCTION_SWAP) bus = 0; \
            else BUS_SOURCE(); \
        } \
        if (get == GET_CONSTANT) bus = op->constant; \
        if (get == GET_MD) BUS_MEMORY(); \
        if (get == GET_GENERAL) { alto.now = now;bus = _Bus(op,task); } \
        if (get == GET_S) { \
            if (task != TASK_EMULATOR) { alto.now = now;bus = DEVBus(task,3,op->f >> 4); } \
            else { const uint32_t which = op->r & 31;bus = which ? alto.sNow[which] : (uint16_t)self->m; } \
        } \
        if (get == GET_STORE_S) { \
            if (task != TASK_EMULATOR) { alto.now = now;bus = DEVBus(task,4,op->f >> 4); } \
            else { alto.sNow[op->r & 31] = self->m;bus = 0xFFFF; } \
        } \
        if (get == GET_AC) bus = _Accumulator(op,task); \
        if (get == GET_DISP) bus = _Displacement(op); \
        alu = ALU_##aluf; \
        if (function == FUNCTION_LOAD || function == FUNCTION_TASK_LOAD) *(uint16_t *)op->source = l; \
        if (function == FUNCTION_TASK || function == FUNCTION_TASK_LOAD) CHANGE_TASK(); \
        if (function == FUNCTION_MAR) ADDRESS(normal); \
        if (function == FUNCTION_STORE) STORE(); \
        if (function == FUNCTION_ZERO && bus == 0) MODIFY(1); \
        if (function == FUNCTION_LOAD_AC) { \
            if (task != TASK_EMULATOR) goto special; \
            LOAD_AC(); \
        } \
        if (function == FUNCTION_SHIFT) { \
            if (task != TASK_EMULATOR) goto special; \
            SHIFT(); \
        } \
        if (function == FUNCTION_F2 + 1 && bus == 0) MODIFY(1); \
        if (function == FUNCTION_F2 + 2) MODIFY((l >> 15) & 1); \
        if (function == FUNCTION_F2 + 3 && (l & 0xFFFF) == 0) MODIFY(1); \
        if (function == FUNCTION_F2 + 4) MODIFY(bus & 0x3FF); \
        if (function == FUNCTION_F2 + 5) MODIFY(l >> 16); \
        if (function == FUNCTION_BLOCK && task != TASK_EMULATOR) { alto.now = now;alto.wake &= ~(1u << task);DEVBlock(task); } \
        if (function == FUNCTION_SWAP) *(uint16_t *)op->source = ((l >> 8) & 0xFF) | (l << 8); \
        if (function >= FUNCTION_F2 + 8) { \
            if (function == FUNCTION_F2 + 8 && task == TASK_WORD) { alto.now = now;DEVWord(bus); } \
            else if (task != TASK_EMULATOR) { alto.now = now;MODIFY(DEVFunction2(task,function - FUNCTION_F2,bus)); } \
            else if (function == FUNCTION_F2 + 8) MODIFY(bus & 1); \
            else if (function == FUNCTION_F2 + 12) { alto.ir = bus;alto.skip = 0;MODIFY(((bus >> 12) & 8) | ((bus >> 8) & 7)); } \
            else if (function == FUNCTION_F2 + 13) MODIFY(ALTODispatch(alto.ir)); \
            else if (function == FUNCTION_F2 + 14) MODIFY(ALTOSource(alto.ir)); \
        } \
        TASK_TOO(function,loads); \
        if ((loads) & 1) { t = !((loads) & 4) ? bus : ALU_IS_16(aluf) ? alu : alu & 0xFFFF;alto.controlAddress = alu; } \
        if ((loads) & 2) { l = alu;self->m = alu; } \
        if (function == FUNCTION_ZERO || function >= FUNCTION_F2) NEXT_MODIFIED() else NEXT(); \
    }
#define WHOLE_ENTRY(get,aluf,function,loads) { WHOLE_KEY(get,aluf,function,loads),&&whole_##get##_##aluf##_##function##_##loads },

#define LOAD_AC()       alto.r[(op->r & 28) | (((alto.ir >> 11) & 3) ^ 3)] = l;{ if ((op->f >> 4) == 2) CHANGE_TASK(); }
#define SHIFT() { \
        const uint32_t f1 = op->f >> 4; \
        uint32_t shifted = l & 0xFFFF; \
        if (f1 == 6) shifted = (shifted >> 8) | ((shifted << 8) & 0xFF00); \
        if (_NovaShift(&shifted,l,f1)) alto.r[(op->r & 28) | (((alto.ir >> 11) & 3) ^ 3)] = shifted; \
        if (f1 == 2) CHANGE_TASK(); \
    }

static inline uint32_t _Accumulator(const ALTOOP *op,uint32_t task) {               // R is chosen by the Nova's instruction
    return alto.r[(task == TASK_EMULATOR) ? (op->r & 28) | (((alto.ir >> (((op->f & 15) == 14) ? 13 : 11)) & 3) ^ 3) : op->r & 31] & op->constant;
}
static inline uint32_t _Displacement(const ALTOOP *op) {
    uint32_t bus = alto.ir & 0xFF;
    if ((alto.ir & 0x300) && (bus & 0x80)) bus |= 0xFF00;
    return bus & op->constant;
}

typedef struct { uint32_t key;const void *code; } WHOLECODE;
const void *altoFronts[FRONTS];
static const WHOLECODE *wholes = NULL;
static int wholeCount = 0;

const void *ALTOWhole(uint32_t key) {
    for (int i = 0;i < wholeCount;i++) if (wholes[i].key == key) return wholes[i].code;
    return NULL;
}

static void __attribute__((noinline,noclone)) KEEPINRAM(_Run)(bool isFinding) {     // (The labels are only right if there is one copy)
    static const void *const fronts[FRONTS] = { EACH(PLAIN_LABEL) EACH(MEMORY_LABEL) &&general,&&read,&&accumulator,&&displacement };
    static const void *const functions[FUNCTIONS] = {
        &&load,&&loadR,&&changeTask,&&changeTaskR,&&address,&&store,&&storeTask,&&isZero,&&special,&&writeControl,
        &&loadAC,&&shift,&&onlyNext,&&loadT,&&loadTALU,&&loadL,
        &&special,&&isZeroTask,&&isNegative,&&isNothing,&&isBus,&&isCarry,&&special,&&special,
        &&f2_8,&&f2_9,&&special,&&f2_other,&&f2_12,&&f2_13,&&f2_14,&&f2_other
    };
    static const WHOLECODE all[] = { WHOLES(WHOLE_ENTRY) };
    if (isFinding) {                                                                // Only the first time
        for (int i = 0;i < FRONTS;i++) altoFronts[i] = fronts[i];
        wholes = all;wholeCount = sizeof(all) / sizeof(all[0]);
        return;
    }
    ALTOCPU *machine = &alto;
    __asm__("" : "+r"(machine));                                                    // So that the compiler keeps it in a register
    #define alto (*machine)
    uint32_t task = alto.task,now = alto.now,t = alto.t,l = alto.l,bus = 0,alu = 0;
    int patchedFunction = FUNCTION_NONE;
    ALTOTASK *self = &alto.tasks[task];
    uint32_t pc = self->pc * sizeof(ALTOOP),modify = self->modify * sizeof(ALTOOP);
    const ALTOOP *ops = alto.ops + alto.bank[task] * ALTO_BANK,*op;
    goto event;

    WHOLES(WHOLE)
    EACH(FRONT)

read:                                                                               // The one before was RDRAM
    if (op->bs == 5) BUS_MEMORY() else bus = _Bus(op,task);
    bus &= CONRead();
    goto calculate;
accumulator:
    bus = _Accumulator(op,task);
    goto calculate;
displacement:
    bus = _Displacement(op);
    goto calculate;
general:
    alto.now = now;
    bus = _Bus(op,task);
calculate:
    switch (op->aluf) { EACH(ALU_CASE) }
    FUNCTION();

writeControl:                                                                       // The one before was WRTRAM
    CONWrite(ALTOGetM(),alu);
    JUMP(functions[patchedFunction]);
loadR:
    alto.r[op->r & 31] = l;
    END();
changeTaskR:
    alto.r[op->r & 31] = l;
changeTask:
    CHANGE_TASK();
    END();
address:
    ADDRESS(normal);
    END();
storeTask:
    STORE();CHANGE_TASK();
    END();
store:
    STORE();
    END();
isZero:
    if (bus == 0) MODIFY(1);
    END_MODIFIED();
//
//      F2 alone, or with TASK.
//
isZeroTask:
    if (bus == 0) MODIFY(1);
    CHANGE_TASK();END_MODIFIED();
isNegative:
    MODIFY((l >> 15) & 1);{ if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
isNothing:
    if ((l & 0xFFFF) == 0) MODIFY(1);
    { if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
isBus:
    MODIFY(bus & 0x3FF);{ if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
isCarry:
    MODIFY(l >> 16);{ if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
f2_8:
    if (task != TASK_EMULATOR) goto f2_other;
    MODIFY(bus & 1);{ if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
f2_12:
    if (task != TASK_EMULATOR) goto f2_other;
    alto.ir = bus;alto.skip = 0;
    MODIFY(((bus >> 12) & 8) | ((bus >> 8) & 7));
    { if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
f2_13:
    if (task != TASK_EMULATOR) goto f2_other;
    MODIFY(ALTODispatch(alto.ir));{ if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
f2_14:
    if (task != TASK_EMULATOR) goto f2_other;
    MODIFY(ALTOSource(alto.ir));{ if ((op->f >> 4) == 2) CHANGE_TASK();END_MODIFIED(); }
f2_9:
f2_other:
    if (task != TASK_EMULATOR) { alto.now = now;MODIFY(DEVFunction2(task,op->f & 15,bus)); }
    if ((op->f >> 4) == 2) CHANGE_TASK();
    END_MODIFIED();
loadAC:
    if (task != TASK_EMULATOR) goto special;
    LOAD_AC();
    END_MODIFIED();
shift:
    if (task != TASK_EMULATOR) goto special;
    SHIFT();
    END_MODIFIED();
special: {
        const uint32_t f1 = op->f >> 4,f2 = op->f & 15;
        uint32_t shifted = l & 0xFFFF;
        bool isLoad = op->bs == 1;
        switch (f1) {
            case 1: if (f2 == 6) ADDRESS(extended) else ADDRESS(normal);
                    break;
            case 4: shifted = (shifted << 1) & 0xFFFF;
                    if (f2 == 9 && task == TASK_EMULATOR) shifted |= t >> 15;
                    break;
            case 5: shifted >>= 1;
                    if (f2 == 9 && task == TASK_EMULATOR) shifted |= (t & 1) << 15;
                    break;
            case 6: shifted = (shifted >> 8) | ((shifted << 8) & 0xFF00);
                    break;
            case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15:
                if (task != TASK_EMULATOR) { alto.now = now;DEVFunction1(task,f1,bus);break; }
                switch (f1) {
                    case 8:     alto.waiting |= PENDING_MODE;alto.stop = now;break;
                    case 9:     alto.waiting |= PENDING_WRITE;alto.stop = now;break;
                    case 10:    alto.waiting |= PENDING_READ;alto.stop = now;break;
                    case 11:    alto.resetMode = bus;break;
                    case 13:    alto.sBank = (alto.control == CONTROL_3K) ? (bus >> 1) & 7 : 0;alto.sNow = alto.s[alto.sBank];break;
                    case 15:    if (bus & 0x8000) { alto.waiting |= PENDING_RESET;alto.stop = now; }
                                else { alto.now = now;DEVStart(bus); }
                                break;
                }
                break;
        }
        switch (f2) {
            case 1: if (bus == 0) MODIFY(1);break;
            case 2: MODIFY(shifted >> 15);break;
            case 3: if (shifted == 0) MODIFY(1);break;
            case 4: MODIFY(bus & 0x3FF);break;
            case 5: MODIFY(l >> 16);break;
            case 6: if (f1 != 1) STORE();break;
            case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15:
                if (task != TASK_EMULATOR) { alto.now = now;MODIFY(DEVFunction2(task,f2,bus));break; }
                switch (f2) {
                    case 8:     MODIFY(bus & 1);break;
                    case 10:    isLoad = _NovaShift(&shifted,l,f1) && isLoad;break;
                    case 12:    alto.ir = bus;alto.skip = 0;
                                MODIFY(((bus >> 12) & 8) | ((bus >> 8) & 7));
                                break;
                    case 13:    MODIFY(ALTODispatch(alto.ir));break;
                    case 14:    MODIFY(ALTOSource(alto.ir));break;
                }
                break;
        }
        if (f1 == 2) CHANGE_TASK();
        if (f1 == 3 && task != TASK_EMULATOR) { alto.now = now;alto.wake &= ~(1u << task);DEVBlock(task); }
        if (isLoad) alto.r[_Register(op,task)] = shifted;
    }
load:
    LOAD();
    NEXT_MODIFIED();
onlyNext:
    NEXT();
loadT:
    t = bus;alto.controlAddress = alu;
    NEXT();
loadTALU:
    t = alu & 0xFFFF;alto.controlAddress = alu;
    NEXT();
loadL:
    l = alu;self->m = alu;
    NEXT();

event:
    if ((alto.following | alto.waiting | alto.isChecking) == 0) {                   // Nearly always it is only a change of task, or an event
        if (alto.isSwitching && (int32_t)(now - alto.switchAt) >= 0) {
            alto.isSwitching = false;
            self->pc = pc / sizeof(ALTOOP);self->modify = modify / sizeof(ALTOOP);
            alto.task = task = alto.switchTo;
            self = &alto.tasks[task];
            pc = self->pc * sizeof(ALTOOP);MODIFY(self->modify);
            ops = alto.ops + alto.bank[task] * ALTO_BANK;
            alto.fresh = OP_AT(pc);
            if ((DEV_STARTS >> task) & 1) DEVTaskStarts(task);
        }
        if ((int32_t)(now - evtNext) >= 0) { alto.now = now;EVTRun(now); }
        if ((int32_t)(now - alto.until) < 0) {
            uint32_t stop = evtNext;
            if ((int32_t)(stop - alto.until) > 0) stop = alto.until;
            if (alto.isSwitching && (int32_t)(stop - alto.switchAt) > 0) stop = alto.switchAt;
            alto.stop = stop;
            START();
        }
    }
    if (alto.following != 0) {                                                      // Left by the one before the last
        if (alto.following & PENDING_MODE) { alto.bank[task] = CONSwitch(alto.bank[task],pc / sizeof(ALTOOP));ops = alto.ops + alto.bank[task] * ALTO_BANK; }
        if (alto.following & PENDING_RESET) {
            alto.now = now;alto.isSwitching = false;
            _SoftReset();
            pc = modify = 0;ops = alto.ops + alto.bank[TASK_EMULATOR] * ALTO_BANK;
        }
        alto.following = 0;
    }
    if (alto.isSwitching && (int32_t)(now - alto.switchAt) >= 0) {
        alto.isSwitching = false;
        self->pc = pc / sizeof(ALTOOP);self->modify = modify / sizeof(ALTOOP);
        alto.task = task = alto.switchTo;
        self = &alto.tasks[task];
        pc = self->pc * sizeof(ALTOOP);MODIFY(self->modify);
        ops = alto.ops + alto.bank[task] * ALTO_BANK;
        alto.fresh = OP_AT(pc);
        DEVTaskStarts(task);
    }
    if ((int32_t)(now - evtNext) >= 0) { alto.now = now;EVTRun(now); }
    if (((int32_t)(now - alto.until) >= 0 && alto.waiting == 0) || (alto.isChecking && alto.waiting == 0 && check(task,(uint32_t)(ops - alto.ops) + pc / sizeof(ALTOOP)))) {
        self->pc = pc / sizeof(ALTOOP);self->modify = modify / sizeof(ALTOOP);
        alto.task = task;alto.now = now;alto.t = t;alto.l = l;
        return;
    }
    alto.stop = ((int32_t)(evtNext - alto.until) < 0) ? evtNext : alto.until;
    if (alto.isSwitching && (int32_t)(alto.stop - alto.switchAt) > 0) alto.stop = alto.switchAt;
    if (alto.isChecking) alto.stop = now;
    if (alto.waiting != 0) {                                                        // Left for this one
        const ALTOOP *was = OP_AT(pc);
        alto.following = alto.waiting & (PENDING_MODE | PENDING_RESET);
        alto.patched = *was;
        if (was->source == &was->constant) alto.patched.source = &alto.patched.constant;
        if (alto.waiting & PENDING_WRITE) { patchedFunction = was->function;alto.patched.function = FUNCTION_WRITE;alto.patched.code = ALTOFront(was); }
        if (alto.waiting & PENDING_READ) alto.patched.code = altoFronts[FRONT_READ];
        alto.waiting = 0;alto.stop = now;
        op = &alto.patched;pc = op->next | modify;modify = 0;
        JUMP(op->code);
    }
    START();
}

#undef alto

void ALTOFindCode(void) { _Run(true); }
void ALTORun(uint32_t until) { alto.isChecking = false;alto.until = alto.stop = until;_Run(false); }

void ALTORunChecked(uint32_t until,bool (*ask)(uint32_t task,uint32_t address)) {
    check = ask;alto.isChecking = true;alto.until = alto.stop = until;
    _Run(false);
    alto.isChecking = false;
}
