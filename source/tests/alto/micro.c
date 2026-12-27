// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      micro.c
//      Purpose :   Check the processor against a plain model of it, on microcode that is rubbish
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It needs no ROMs. The model does each microinstruction as the hardware manual describes it, with none of the emulator's
//      tables. Only the emulator task runs, and memory, SWMODE, RDRAM and WRTRAM are left out : MadTest, which Xerox wrote,
//      checks those, and run.py uses it.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "altocpu_module.h"

// The machine that it needs has nothing in it.
uint32_t evtNext = 0x40000000;
static uint16_t memory[0x10000];
void EVTRun(uint32_t now) { }
void MEMStoreIO(uint32_t address,uint16_t d) { }
uint16_t MEMFetchIO(uint32_t address) { return 0; }
void DEVStart(uint32_t bus) { }
uint16_t DEVHostAddress(void) { return 0xFF22; }
void DEVTaskStarts(uint32_t task) { }
void DEVBlock(uint32_t task) { }
void DEVSoftReset(void) { }
uint32_t DEVBus(uint32_t task,uint32_t bs,uint32_t f1) { return 0xFFFF; }
uint32_t DEVBusLate(uint32_t task,uint32_t f1) { return 0xFFFF; }
void DEVFunction1(uint32_t task,uint32_t f1,uint32_t bus) { }
void DEVWord(uint32_t bus) { }
uint32_t DEVFunction2(uint32_t task,uint32_t f2,uint32_t bus) { return 0; }
uint16_t INTMouseBits(void) { return 0xFFF5; }

typedef struct { uint16_t r[32],s[32],t,l,m,ir;int carryOut,skip,carry;uint32_t pc,modify; } MODEL;
static MODEL model;

static int _Bits(uint32_t v,int from,int to) { return (v >> (31 - to)) & ((1u << (to - from + 1)) - 1); } // Numbered from the left, as Xerox did
static int _IR(int from,int to) { return (model.ir >> (15 - to)) & ((1 << (to - from + 1)) - 1); }

static int _Dispatch(void) {                                                        // IDISP
    if (_IR(0,0)) return 3 - _IR(8,9);
    if (_IR(1,2) == 0) return _IR(3,4);
    if (_IR(1,2) == 1) return 4;
    if (_IR(1,2) == 2) return 5;
    switch (_IR(4,7)) { case 0: return 1;case 1: return 0;case 6: return 016;case 016: return 6; }
    return _IR(4,7);
}
static int _Source(void) {                                                          // ACSOURCE
    if (_IR(0,0)) return 3 - _IR(8,9);
    if (_IR(1,2) != 3) return _IR(5,5);
    switch (_IR(3,7)) { case 0: return 2;case 1: return 5;case 2: return 3;case 3: return 6;case 4: return 7;case 011: case 012: return 4;case 016: return 1;case 037: return 017; }
    return 016;
}

static void _Model(uint32_t w) {
    int r = _Bits(w,0,4);
    const int aluf = _Bits(w,5,8),bs = _Bits(w,9,11),f1 = _Bits(w,12,15),f2 = _Bits(w,16,19),loadT = _Bits(w,20,20),loadL = _Bits(w,21,21);
    const bool isConstant = f1 == 7 || f2 == 7;
    const uint16_t constant = alto.constants[r * 8 + bs];
    if (!isConstant && f2 == 016) r = (r & 034) | (3 - _IR(1,2));
    if (!isConstant && (f2 == 013 || f2 == 012)) r = (r & 034) | (3 - _IR(3,4));
    uint16_t bus = 0xFFFF;
    if (isConstant) bus = constant;
    else {
        const int8_t displacement = _IR(8,15);
        switch (bs) {
            case 0: bus = model.r[r];break;
            case 1: bus = 0;break;
            case 3: bus = (_Bits(w,0,4) == 0) ? model.m : model.s[_Bits(w,0,4)];break;
            case 4: model.s[_Bits(w,0,4)] = model.m;break;
            case 6: bus = 0xFFF5;break;
            case 7: bus = (_IR(6,7) != 0) ? (uint16_t)displacement : (uint8_t)displacement;break;
        }
        if (bs > 4) bus &= constant;
    }
    if (f1 == 016) bus &= 0xFF22;
    const uint32_t a = bus,b = model.t,notB = b ^ 0xFFFF;
    uint32_t alu = 0;
    bool isFromALU = false;
    switch (aluf) {
        case 0: alu = a;break;
        case 1: alu = b;break;
        case 2: alu = a | b;isFromALU = true;break;
        case 3: alu = a & b;break;
        case 4: alu = a ^ b;break;
        case 5: alu = a + 1;isFromALU = true;break;
        case 6: alu = a + 0xFFFF;isFromALU = true;break;
        case 7: alu = a + b;break;
        case 8: alu = a + notB + 1;break;
        case 9: alu = a + notB;break;
        case 10: alu = a + b + 1;isFromALU = true;break;
        case 11: alu = a + model.skip;isFromALU = true;break;
        case 12: alu = a & b;isFromALU = true;break;
        case 13: alu = a & notB;break;
        default: alu = a;
    }
    uint16_t shifted = model.l;
    if (f1 == 4) shifted = (model.l << 1) | ((f2 == 011) ? model.t >> 15 : 0);
    if (f1 == 5) shifted = (model.l >> 1) | ((f2 == 011) ? model.t << 15 : 0);
    if (f1 == 6) shifted = (model.l >> 8) | (model.l << 8);
    uint32_t next = 0;
    bool mayLoad = true;
    switch (f2) {
        case 1: next = bus == 0;break;
        case 2: next = shifted >> 15;break;
        case 3: next = shifted == 0;break;
        case 4: next = bus & 0x3FF;break;
        case 5: next = model.carryOut;break;
        case 010: next = bus & 1;break;
        case 012: {                                                                 // DNS<-
            const int which = _IR(10,11),function = _IR(5,7);
            const bool adds = function == 1 || function == 3 || function == 4 || function == 5 || function == 6;
            int c = (which == 0) ? model.carry : (which == 1) ? 0 : (which == 2) ? 1 : !model.carry;
            if (adds && model.carryOut) c = !c;
            if (f1 == 4) { shifted = (model.l << 1) | c;c = model.l >> 15; }
            else if (f1 == 5) { shifted = (model.l >> 1) | (c << 15);c = model.l & 1; }
            const bool isCarryZero = c == 0,isZero = shifted == 0;
            static const int tests[8][2] = { { 0,0 },{ 0,0 },{ 1,0 },{ 1,0 },{ 0,1 },{ 0,1 },{ 1,1 },{ 1,1 } }; // Which of the two are looked at
            const int k = _IR(13,15);
            bool skips = (tests[k][0] && isCarryZero) || (tests[k][1] && isZero);
            if (k & 1) skips = !skips;
            model.skip = skips;
            if (_IR(12,12)) mayLoad = false; else model.carry = c;
            break;
        }
        case 014: next = ((bus >> 15) << 3) | ((bus >> 8) & 7);break;               // IR<-
        case 015: next = _Dispatch();break;
        case 016: next = _Source();break;
    }
    if (f2 == 014) { model.ir = bus;model.skip = 0; }
    if (!isConstant && bs == 1 && mayLoad) model.r[r] = shifted;
    if (loadT) model.t = isFromALU ? alu : bus;
    if (loadL) { model.l = model.m = alu;model.carryOut = (alu >> 16) & 1; }
    const uint32_t pc = _Bits(w,22,31) | model.modify;
    model.pc = pc;model.modify = next;
}

static uint32_t _Random(void) {
    static uint32_t x = 2463534242u;
    x ^= x << 13;x ^= x >> 17;x ^= x << 5;
    return x;
}

static uint32_t at;
static int count;
static bool _Each(uint32_t task,uint32_t address) { at = address & 1023;return count++ > 0; }

static bool _IsSame(void) {
    return memcmp(alto.r,model.r,sizeof(model.r)) == 0 && memcmp(alto.s[0] + 1,model.s + 1,62) == 0 && alto.t == model.t && (alto.l & 0xFFFF) == model.l &&
           (alto.l >> 16) == model.carryOut && ALTOGetM() == model.m && alto.ir == model.ir && alto.skip == model.skip && alto.carry == model.carry &&
           alto.tasks[0].pc == model.pc && alto.tasks[0].modify == model.modify;
}

int main(void) {
    static const uint8_t f1s[] = { 0,0,0,2,3,4,5,6,4,5,7,7,013,016 },f2s[] = { 0,0,1,2,3,4,5,7,010,011,012,012,013,013,014,015,016,016 },sources[] = { 0,0,0,1,1,1,2,3,4,6,7 };
    if (!ALTOInitialise()) return 1;
    for (int i = 0;i < ALTO_TASKS;i++) alto.tasks[i].normal = alto.tasks[i].extended = memory;
    const uint8_t *none[20];
    static uint8_t rom[1024];
    for (int i = 0;i < 20;i++) none[i] = rom;
    ALTOSetROMs(none,none + 16);ALTOSetControl(CONTROL_1K);ALTOReset();
    alto.wake = 1;
    int done = 0;
    for (int program = 0;program < 200;program++) {
        for (int i = 0;i < 256;i++) alto.constants[i] = (i & 4) ? _Random() | _Random() | _Random() : _Random();
        for (int i = 0;i < ALTO_BANK;i++) {
            const uint32_t bs = sources[_Random() % sizeof(sources)],f1 = f1s[_Random() % sizeof(f1s)],f2 = f2s[_Random() % sizeof(f2s)];
            const bool isStore = bs == 4 && (f1 == 7 || f2 == 7);
            alto.words[BANK_RAM0 * ALTO_BANK + i] = (_Random() & 0xF8000000) | ((_Random() & 15) << 23) | ((isStore ? 0 : bs) << 20) | (f1 << 16) | (f2 << 12) | (_Random() & 0xFFF);
            ALTODecode(BANK_RAM0 * ALTO_BANK + i);
        }
        alto.bank[0] = BANK_RAM0;
        for (int i = 0;i < 32;i++) { alto.r[i] = _Random();alto.s[0][i] = _Random(); }
        alto.t = _Random() & 0xFFFF;alto.l = _Random() & 0x1FFFF;alto.tasks[0].m = alto.l;
        memcpy(model.r,alto.r,64);memcpy(model.s,alto.s[0],64);
        model.t = alto.t;model.l = model.m = alto.l;model.carryOut = alto.l >> 16;model.ir = alto.ir;model.skip = alto.skip;model.carry = alto.carry;
        model.pc = alto.tasks[0].pc;model.modify = alto.tasks[0].modify;
        for (int n = 0;n < 5000;n++,done++) {
            const uint32_t from = model.pc,w = alto.words[BANK_RAM0 * ALTO_BANK + from];
            count = 0;
            ALTORunChecked(alto.now + 100,_Each);
            _Model(w);
            if (_IsSame()) continue;
            char text[100];
            ALTODisassemble(BANK_RAM0 * ALTO_BANK + from,0,text);
            printf("Wrong after %d : %04o %011o %s\n",done,from,w,text);
            printf("T %06o %06o  L %06o %06o  C %u %d  IR %06o %06o  skip %u %d  carry %u %d  pc %04o %04o  OR %04o %04o\n",alto.t,model.t,alto.l & 0xFFFF,model.l,alto.l >> 16,
                   model.carryOut,alto.ir,model.ir,alto.skip,model.skip,alto.carry,model.carry,alto.tasks[0].pc,model.pc,alto.tasks[0].modify,model.modify);
            for (int i = 0;i < 32;i++) if (alto.r[i] != model.r[i]) printf("R%o %06o %06o\n",i,alto.r[i],model.r[i]);
            return 1;
        }
    }
    printf("%d microinstructions are the same as the model's\n",done);
    return 0;
}
