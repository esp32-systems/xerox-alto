// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_machine.c
//      Purpose :   The whole machine
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A frame is one field, a 60th of a second : 437 and a half lines of 224 cycles. With turbo each line has as many cycles
//      as there is time for, so the clock and the display are still right, and there is more time for the emulator task.
//

#include "common_module.h"
#include "alto_module.h"
#include "roms_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CLOCKS_MOST         (DIS_LINE_CLOCKS * 60)

static bool turbo = false;
static int control = CONTROL_3K;
static int32_t over = 0;                                                            // How far past the last frame it went

bool MCHInitialise(void) { return MEMInitialise() && ALTOInitialise() && DISInitialise() && VIDInitialise(); }

/**
 * @brief      The chips' names, on the Alto II's control and ROM boards.
 */
bool MCHLoadROMs(void (*idle)(void)) {
    static ROMFILE roms[] = {
        { "U55",1024 },{ "U64",1024 },{ "U65",1024 },{ "U63",1024 },{ "U53",1024 },{ "U60",1024 },{ "U61",1024 },{ "U62",1024 },
        { "U54",1024 },{ "U74",1024 },{ "U75",1024 },{ "U73",1024 },{ "U52",1024 },{ "U70",1024 },{ "U71",1024 },{ "U72",1024 },
        { "C0",256 },{ "C1",256 },{ "C2",256 },{ "C3",256 },{ NULL,0 }
    };
    if (!ROMLoad("xerox-alto",roms,idle)) return false;
    const uint8_t *data[20];
    for (int i = 0;i < 20;i++) data[i] = roms[i].data;
    ALTOSetROMs(data,data + 16);
    for (int i = 0;i < 20;i++) ROMFree(&roms[i]);
    return true;
}

/**
 * @brief      The reset button starts the microcode again, which reads the disk. Everything in the memory stays until it is written over.
 */
void MCHReset(bool isCold) {
    PCKFlush();
    ALTOSetControl(control);
    if (isCold) MEMPowerUp();
    MEMReset();
    ALTOReset();
    over = 0;
    EVTReset();DISReset();ETHReset();DSKReset(isCold);INTReset();
    VIDRedraw();
}

int MCHGetControl(void) { return control; }
void MCHSetControl(int which) { control = which; }

int MCHGetTurbo(void) { return turbo; }
void MCHSetTurbo(int on) { turbo = on != 0;DISSetClocks(DIS_LINE_CLOCKS); }

void MCHAdjustTurbo(int taken,int available) {
    if (!turbo || taken <= 0) return;
    const int each = DISGetClocks();
    int64_t n = (int64_t)each * available / taken;
    if (n > each + each / 8) n = each + each / 8 + 1;                               // Not all at once
    DISSetClocks((n < DIS_LINE_CLOCKS) ? DIS_LINE_CLOCKS : (n > CLOCKS_MOST) ? CLOCKS_MOST : (int)n);
}

void MCHRunTo(int32_t clocks) { if (clocks > 0) ALTORun(alto.now + clocks); }       // (The debugger's, too)

static bool isFirst = false;
static bool _AtNextNova(uint32_t task,uint32_t address) {
    if (isFirst) { isFirst = false;return false; }
    return ALTOAtNova(task,address);
}
static bool _AtNext(uint32_t task,uint32_t address) { const bool was = isFirst;isFirst = false;return !was; }
void MCHStepNova(void) { isFirst = true;ALTORunChecked(alto.now + ALTO_CLOCK / 10,_AtNextNova); }
void MCHStepMicro(void) { isFirst = true;ALTORunChecked(alto.now + ALTO_CLOCK / 10,_AtNext); }

void MCHRunFrame(bool draw) {
    INTUpdate();
    const uint32_t from = alto.now;
    const int32_t clocks = DISGetClocks() * DIS_LINES / 2 - over;
    #ifdef CPU_DEBUGGER
    DBGNewFrame();DBGExecute(clocks);
    #else
    MCHRunTo(clocks);
    #endif
    over = (int32_t)(alto.now - from) - clocks;
    MCHGetStatistics()->clocks += alto.now - from;
    if (over < 0) over = 0;                                                         // (The debugger stopped it.)
    PCKUpdate();
    if (draw) VIDFrame();
}
