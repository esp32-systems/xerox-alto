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
//      Each has two parts. Its front gets what is on the bus, and does the ALU's work ; there is one for each ALU function,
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
 * @brief      Which of the two that a memory cycle reads is wanted first : both are kept, as another read gets the other.
 */
static inline uint32_t _Turn(uint32_t pair) { return (pair >> 16) | (pair << 16); }

static inline uint32_t _ReadPair(const uint16_t *base,uint32_t address) {
    if (address >= IO_ADDRESS) return MEMFetchIO(address) | ((uint32_t)MEMFetchIO(address ^ 1) << 16);
    const uint32_t pair = *(const uint32_t *)(base + (address & ~1u));
    return (address & 1) ? _Turn(pair) : pair;
}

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
        case 3: if (task == TASK_EMULATOR) bus = (op->r & 31) ? alto.s[alto.sBank][op->r & 31] : alto.m[0]; else bus = DEVBus(task,3,f1);
                break;
        case 4: if (task == TASK_EMULATOR) alto.s[alto.sBank][op->r & 31] = alto.m[0]; else bus = DEVBus(task,4,f1);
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
    memset(alto.r,0,sizeof(alto.r));memset(alto.s,0,sizeof(alto.s));memset(alto.m,0,sizeof(alto.m));
    alto.l = alto.t = alto.ir = alto.skip = alto.carry = 0;
    alto.now = alto.stop = alto.until = 0;
    alto.memoryAt = alto.now - FREE_AT;alto.mar = 0;alto.md = 0;
    alto.memoryBase = alto.normal[0];
    alto.fresh = NULL;alto.waiting = alto.following = 0;alto.isSwitching = false;
    alto.controlAddress = 0;alto.sBank = 0;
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

#define NEXT()          { if ((int32_t)(++now - alto.stop) >= 0) goto event;START(); }
#define JUMP(to)        goto *(&&plain0 + (to))
#define START()         { op = ops + pc;pc = op->next | modify;modify = 0;JUMP(op->front); }
#define LOAD() { \
        if (op->r & OP_LOADT) { t = (op->r & OP_TALU) ? alu & 0xFFFF : bus;alto.controlAddress = alu; } \
        if (op->r & OP_LOADL) { l = alu;alto.m[task] = alu; } \
    }
#define END()           { LOAD();NEXT(); }                                          // (Copied, not shared, so that each jump can be predicted)
#define FUNCTION()      JUMP(op->function)
#define BUS_SOURCE()    bus = *op->source
#define BUS_MEMORY()    { if ((int32_t)(now - alto.memoryAt) < READ_AT) now = alto.memoryAt + READ_AT; \
                          bus = alto.md & op->constant;alto.md = _Turn(alto.md); }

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
#define PLAIN_LABEL(n)  &&plain##n - &&plain0,
#define MEMORY_LABEL(n) &&memory##n - &&plain0,

#define STORE() { \
        const uint32_t since = now - alto.memoryAt; \
        if (since < STORE_AT) now = alto.memoryAt + STORE_AT; \
        if (since < READ_AT) { \
            if (alto.mar < IO_ADDRESS) alto.memoryBase[alto.mar] = bus; else MEMStoreIO(alto.mar,bus); \
            alto.mar ^= 1;alto.md = _Turn(alto.md); \
        } \
    }

#define ADDRESS(banks) { \
        if (now - alto.memoryAt < FREE_AT) now = alto.memoryAt + FREE_AT; \
        alto.memoryAt = now;alto.mar = alu & 0xFFFF;alto.memoryBase = alto.banks[task]; \
        alto.md = _ReadPair(alto.memoryBase,alto.mar); \
    }

//
//      The task that is to be next is chosen now, but the next microinstruction is still this one's. The first after a change
//      can't ask.
//
#define CHANGE_TASK() { \
        if (op == alto.fresh) alto.fresh = NULL; \
        else { \
            alto.switchTo = 31 - __builtin_clz(alto.wake); \
            alto.isSwitching = alto.switchTo != task; \
            if (alto.isSwitching) { \
                alto.switchAt = now + 2; \
                if ((int32_t)(alto.stop - alto.switchAt) > 0) alto.stop = alto.switchAt; \
            } \
        } \
    }

//
//      A microinstruction has where its code is, from the first of it, which is quicker than looking it up in a table. Those are
//      only right if there is one copy of this function.
//
#define HERE(label)     &&label - &&plain0
int16_t altoFronts[FRONTS],altoFunctions[FUNCTIONS];

static void __attribute__((noinline,noclone)) KEEPINRAM(_Run)(bool isFinding) {
    static const int32_t fronts[FRONTS] = { EACH(PLAIN_LABEL) EACH(MEMORY_LABEL) HERE(general),HERE(read),HERE(accumulator),HERE(displacement) };
    static const int32_t functions[FUNCTIONS] = {
        HERE(load),HERE(loadR),HERE(changeTask),HERE(changeTaskR),HERE(address),HERE(store),HERE(storeTask),HERE(isZero),HERE(special),HERE(writeControl),
        HERE(loadAC),HERE(shift),HERE(onlyNext),HERE(loadT),HERE(loadTALU),HERE(loadL),
        HERE(special),HERE(isZeroTask),HERE(isNegative),HERE(isNothing),HERE(isBus),HERE(isCarry),HERE(special),HERE(special),
        HERE(f2_8),HERE(f2_9),HERE(special),HERE(f2_other),HERE(f2_12),HERE(f2_13),HERE(f2_14),HERE(f2_other)
    };
    if (isFinding) {                                                                // Only the first time
        for (int i = 0;i < FRONTS;i++) altoFronts[i] = fronts[i];
        for (int i = 0;i < FUNCTIONS;i++) altoFunctions[i] = functions[i];
        return;
    }
    uint32_t task = alto.task,now = alto.now,t = alto.t,l = alto.l,bus = 0,alu = 0;
    int32_t patchedFunction = 0;
    uint32_t pc = alto.tasks[task].pc,modify = alto.tasks[task].modify;
    const ALTOOP *ops = alto.ops + alto.bank[task] * ALTO_BANK,*op;
    goto event;

    EACH(FRONT)

read:                                                                               // The one before was RDRAM
    if (op->bs == 5) BUS_MEMORY() else bus = _Bus(op,task);
    bus &= CONRead();
    goto calculate;
accumulator:                                                                        // R is chosen by the Nova's instruction
    bus = alto.r[(task == TASK_EMULATOR) ? (op->r & 28) | (((alto.ir >> (((op->f & 15) == 14) ? 13 : 11)) & 3) ^ 3) : op->r & 31] & op->constant;
    goto calculate;
displacement:
    bus = alto.ir & 0xFF;
    if ((alto.ir & 0x300) && (bus & 0x80)) bus |= 0xFF00;
    bus &= op->constant;
    goto calculate;
general:
    alto.now = now;
    bus = _Bus(op,task);
calculate:
    switch (op->aluf) { EACH(ALU_CASE) }
    FUNCTION();

writeControl:                                                                       // The one before was WRTRAM
    CONWrite(alto.m[0],alu);
    JUMP(patchedFunction);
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
    if (bus == 0) modify = 1;
    END();
//
//      F2 alone, or with TASK.
//
isZeroTask:
    if (bus == 0) modify = 1;
    CHANGE_TASK();END();
isNegative:
    modify = (l >> 15) & 1;{ if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
isNothing:
    if ((l & 0xFFFF) == 0) modify = 1;
    { if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
isBus:
    modify = bus & 0x3FF;{ if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
isCarry:
    modify = l >> 16;{ if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
f2_8:
    if (task != TASK_EMULATOR) goto f2_other;
    modify = bus & 1;{ if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
f2_12:
    if (task != TASK_EMULATOR) goto f2_other;
    alto.ir = bus;alto.skip = 0;
    modify = ((bus >> 12) & 8) | ((bus >> 8) & 7);
    { if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
f2_13:
    if (task != TASK_EMULATOR) goto f2_other;
    modify = ALTODispatch(alto.ir);{ if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
f2_14:
    if (task != TASK_EMULATOR) goto f2_other;
    modify = ALTOSource(alto.ir);{ if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
f2_9:
f2_other:
    if (task != TASK_EMULATOR) { alto.now = now;modify = DEVFunction2(task,op->f & 15,bus); }
    if ((op->f >> 4) == 2) CHANGE_TASK();
    END();
loadAC:
    if (task != TASK_EMULATOR) goto special;
    alto.r[(op->r & 28) | (((alto.ir >> 11) & 3) ^ 3)] = l;
    { if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
shift:
    if (task != TASK_EMULATOR) goto special;
    {
        const uint32_t f1 = op->f >> 4;
        uint32_t shifted = l & 0xFFFF;
        if (f1 == 6) shifted = (shifted >> 8) | ((shifted << 8) & 0xFF00);
        if (_NovaShift(&shifted,l,f1)) alto.r[(op->r & 28) | (((alto.ir >> 11) & 3) ^ 3)] = shifted;
    }
    { if ((op->f >> 4) == 2) CHANGE_TASK();END(); }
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
                    case 13:    alto.sBank = (alto.control == CONTROL_3K) ? (bus >> 1) & 7 : 0;break;
                    case 15:    if (bus & 0x8000) { alto.waiting |= PENDING_RESET;alto.stop = now; }
                                else { alto.now = now;DEVStart(bus); }
                                break;
                }
                break;
        }
        switch (f2) {
            case 1: if (bus == 0) modify = 1;break;
            case 2: modify = shifted >> 15;break;
            case 3: if (shifted == 0) modify = 1;break;
            case 4: modify = bus & 0x3FF;break;
            case 5: modify = l >> 16;break;
            case 6: if (f1 != 1) STORE();break;
            case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15:
                if (task != TASK_EMULATOR) { alto.now = now;modify = DEVFunction2(task,f2,bus);break; }
                switch (f2) {
                    case 8:     modify = bus & 1;break;
                    case 10:    isLoad = _NovaShift(&shifted,l,f1) && isLoad;break;
                    case 12:    alto.ir = bus;alto.skip = 0;
                                modify = ((bus >> 12) & 8) | ((bus >> 8) & 7);
                                break;
                    case 13:    modify = ALTODispatch(alto.ir);break;
                    case 14:    modify = ALTOSource(alto.ir);break;
                }
                break;
        }
        if (f1 == 2) CHANGE_TASK();
        if (f1 == 3 && task != TASK_EMULATOR) { alto.now = now;alto.wake &= ~(1u << task);DEVBlock(task); }
        if (isLoad) alto.r[_Register(op,task)] = shifted;
    }
load:
    LOAD();
    NEXT();
onlyNext:
    NEXT();
loadT:
    t = bus;alto.controlAddress = alu;
    NEXT();
loadTALU:
    t = alu & 0xFFFF;alto.controlAddress = alu;
    NEXT();
loadL:
    l = alu;alto.m[task] = alu;
    NEXT();

event:
    if (alto.following != 0) {                                                      // Left by the one before the last
        if (alto.following & PENDING_MODE) { alto.bank[task] = CONSwitch(alto.bank[task],pc);ops = alto.ops + alto.bank[task] * ALTO_BANK; }
        if (alto.following & PENDING_RESET) {
            alto.now = now;alto.isSwitching = false;
            _SoftReset();
            pc = modify = 0;ops = alto.ops + alto.bank[TASK_EMULATOR] * ALTO_BANK;
        }
        alto.following = 0;
    }
    if (alto.isSwitching && (int32_t)(now - alto.switchAt) >= 0) {
        alto.isSwitching = false;
        alto.tasks[task].pc = pc;alto.tasks[task].modify = modify;
        alto.task = task = alto.switchTo;
        pc = alto.tasks[task].pc;modify = alto.tasks[task].modify;
        ops = alto.ops + alto.bank[task] * ALTO_BANK;
        alto.fresh = ops + pc;
        DEVTaskStarts(task);
    }
    if ((int32_t)(now - evtNext) >= 0) { alto.now = now;EVTRun(now); }
    if (((int32_t)(now - alto.until) >= 0 && alto.waiting == 0) || (alto.isChecking && alto.waiting == 0 && check(task,(uint32_t)(ops - alto.ops) + pc))) {
        alto.tasks[task].pc = pc;alto.tasks[task].modify = modify;
        alto.task = task;alto.now = now;alto.t = t;alto.l = l;
        return;
    }
    alto.stop = ((int32_t)(evtNext - alto.until) < 0) ? evtNext : alto.until;
    if (alto.isSwitching && (int32_t)(alto.stop - alto.switchAt) > 0) alto.stop = alto.switchAt;
    if (alto.isChecking) alto.stop = now;
    if (alto.waiting != 0) {                                                        // Left for this one
        const ALTOOP *was = ops + pc;
        alto.following = alto.waiting & (PENDING_MODE | PENDING_RESET);
        alto.patched = *was;
        if (was->source == &was->constant) alto.patched.source = &alto.patched.constant;
        if (alto.waiting & PENDING_READ) alto.patched.front = altoFronts[FRONT_READ];
        if (alto.waiting & PENDING_WRITE) { patchedFunction = was->function;alto.patched.function = altoFunctions[FUNCTION_WRITE]; }
        alto.waiting = 0;alto.stop = now;
        op = &alto.patched;pc = op->next | modify;modify = 0;
        JUMP(op->front);
    }
    START();
}

void ALTOFindCode(void) { _Run(true); }
void ALTORun(uint32_t until) { alto.isChecking = false;alto.until = alto.stop = until;_Run(false); }

void ALTORunChecked(uint32_t until,bool (*ask)(uint32_t task,uint32_t address)) {
    check = ask;alto.isChecking = true;alto.until = alto.stop = until;
    _Run(false);
    alto.isChecking = false;
}
