// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   The debugger : the screen, as a grid of characters.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (a 5 x 7 font in 6 x 8 cells), which platform.c shows. The rows and
//      columns below are from 0, after a blank row at the top and a blank column on the left (and there is a blank row at
//      the bottom, and a blank column on the right) :
//
//          Rows 0-17, columns 0-48     Disassembly from the code address : the address, then the instruction from column 8
//          Rows 0-17, columns 50-81    The Nova's registers, the breakpoint, and the machine's own ; or for the microcode
//                                      R0-R37, T, L, M, the task and those that want to run
//          Rows 19-26                  Memory from the data address : the address, 8 words, and as characters
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "altocpu_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (18)                                                        // Disassembly lines
#define CODE_WIDTH      (41)                                                        // Its text, at most
#define MEMORY_TOP      (19)                                                        // Memory rows
#define MEMORY_LINES    (8)
#define LEFT_MARGIN     (1)                                                         // A blank column each side,
#define TOP_MARGIN      (1)                                                         // and a blank row above and below.
#define REGISTERS       (50)                                                        // Where the registers start

static uint32_t dbgStart = 0;                                                       // When this frame started
void DBGNewFrame(void) { dbgStart = alto.now; }

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];                                           // What is shown,
uint8_t dbgRowShift[GRID_HEIGHT];
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];                                       // and where the screen is drawn first : only
static uint8_t workShift[GRID_HEIGHT];                                              // the changes are copied.
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };

/**
 * @brief      Put text in the grid. (Not inlined : GCC's array bounds check, -O2, then
 *             wrongly thinks it runs past the end of the strings.)
 */
static __attribute__((noinline)) void _Text(int col,int row,const char *text,int colour,int background) {
    row += TOP_MARGIN;
    for (col += LEFT_MARGIN;*text != '\0' && col < GRID_WIDTH - LEFT_MARGIN;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

/**
 * @brief      Put an octal number in the grid.
 */
static void _Octal(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[12];
    snprintf(buffer,sizeof(buffer),"%0*o",digits,(unsigned)value);
    _Text(col,row,buffer,colour,background);
}

/**
 * @brief      A register : its name, then its value.
 */
static void _Register(int col,int row,const char *name,uint32_t value,int digits) {
    _Text(col,row,name,DBG_ADDRESS,DBG_BACKGROUND);
    _Octal(col + strlen(name) + 1,row,value,digits,DBG_DATA,DBG_BACKGROUND);
}

static char _Shown(int c) { return (c >= 0x20 && c < 0x7F) ? c : '.'; }

static void _Break(int row) {                                                       // The breakpoint, if there is one.
    const int32_t b = dbg.breakpoint[dbg.isMicro];
    _Text(REGISTERS,row,"BP",DBG_ADDRESS,DBG_BACKGROUND);
    if (b >= 0) _Octal(REGISTERS + 4,row,b,6,DBG_DATA,DBG_BACKGROUND); else _Text(REGISTERS + 4,row,"------",DBG_DATA,DBG_BACKGROUND);
}

static void _NovaRegisters(void) {
    char name[8],buffer[96];
    for (int i = 0;i < 4;i++) { sprintf(name,"AC%d",i);_Register(REGISTERS,i,name,alto.r[ALTOAccumulator(i)],6); }
    _Register(REGISTERS + 13,0,"PC ",(NOVA_PC + alto.skip) & 0xFFFF,6);
    _Register(REGISTERS + 13,1,"C  ",alto.carry,1);
    _Register(REGISTERS + 13,2,"IR ",alto.ir,6);
    _Register(REGISTERS + 13,3,"CY ",alto.now - dbgStart,6);
    const uint16_t nww = alto.r[4];                                                 // The interrupts that wait, or the top bit if they are off
    _Register(REGISTERS,5,"NWW",nww,6);_Register(REGISTERS + 13,5,"WW ",dbgMachine.peek(0452),6);
    _Text(REGISTERS,6,(nww & 0x8000) ? "INT OFF" : "INT ON",DBG_HIGHLIGHT,DBG_BACKGROUND);
    _Break(8);
    for (int i = 0;i < 6 && dbgMachine.info != NULL;i++) {                          // The machine's own : 2 columns of 3
        const char *what = "";
        buffer[0] = '\0';
        dbgMachine.info(i,&what,buffer);
        const int column = REGISTERS + (i / 3) * 13;
        _Text(column,10 + i % 3,what,DBG_ADDRESS,DBG_BACKGROUND);
        _Text(column + 4,10 + i % 3,buffer,DBG_DATA,DBG_BACKGROUND);
    }
}

static void _MicroRegisters(void) {
    char name[8];
    for (int i = 0;i < 32;i++) { sprintf(name,"%02o",i);_Register(REGISTERS + (i / 14) * 11,i % 14,name,alto.r[i],6); }
    static const char *const names[ALTO_TASKS] = { "EMULATOR","1","2","3","SECTOR","5","6","ETHERNET","REFRESH","WORD","CURSOR","HORIZONTAL","VERTICAL","PARITY","DISK","17" };
    _Register(REGISTERS + 22,5,"T",alto.t,6);
    _Register(REGISTERS + 22,6,"L",alto.l & 0xFFFF,6);
    _Register(REGISTERS + 22,7,"M",alto.m[0],6);
    _Register(REGISTERS + 22,8,"C",alto.l >> 16,1);
    _Register(REGISTERS + 22,10,"D",alto.md & 0xFFFF,6);
    _Register(REGISTERS + 22,11,"A",alto.mar,6);
    _Register(REGISTERS + 22,12,"N",alto.tasks[alto.task].modify,4);
    _Text(REGISTERS,15,"TASK",DBG_ADDRESS,DBG_BACKGROUND);_Text(REGISTERS + 5,15,names[alto.task],DBG_DATA,DBG_BACKGROUND);
    _Text(REGISTERS,16,"WAKE",DBG_ADDRESS,DBG_BACKGROUND);
    for (int i = 0;i < ALTO_TASKS;i++) _Text(REGISTERS + 5 + i,16,((alto.wake >> i) & 1) ? "1" : "-",DBG_DATA,DBG_BACKGROUND);
    _Break(17);_Register(REGISTERS + 13,17,"CY",alto.now - dbgStart,6);
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) {
        workShift[row] = 0;
        for (int col = 0;col < GRID_WIDTH;col++) {
            work[row][col].character = ' ';
            work[row][col].colours = DBG_BACKGROUND;
        }
    }

    char buffer[128];
    const uint32_t pc = DBGGetPC();
    uint32_t a = dbg.code[dbg.isMicro];                                             // Disassembly
    for (int row = 0;row < CODE_LINES;row++) {
        const bool isPC = a == pc;
        _Octal(0,row,a,dbg.isMicro ? 5 : 6,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,((int32_t)a == dbg.breakpoint[dbg.isMicro]) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        if (!dbg.isMicro) NOVADisassemble(a,dbgMachine.peek(a),buffer);
        else if (a < ALTO_BANK * ALTO_BANKS) ALTODisassemble(a,alto.task,buffer);
        else buffer[0] = '\0';
        buffer[CODE_WIDTH] = '\0';
        _Text(8,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a = (a + 1) & 0xFFFF;
    }
    if (dbg.isMicro) _MicroRegisters(); else _NovaRegisters();

    a = dbg.dataAddress;                                                            // Memory : 8 words, then as text.
    for (int row = MEMORY_TOP;row < MEMORY_TOP + MEMORY_LINES;row++) {
        _Octal(0,row,a,6,DBG_ADDRESS,DBG_BACKGROUND);
        for (int i = 0;i < 8;i++) {
            const uint16_t w = dbgMachine.peek((a + i) & 0x3FFFF);
            _Octal(8 + i * 7,row,w,6,DBG_DATA,DBG_BACKGROUND);
            const char text[3] = { _Shown(w >> 8),_Shown(w & 0xFF),'\0' };
            _Text(65 + i * 2,row,text,DBG_DATA,DBG_BACKGROUND);
        }
        a = (a + 8) & 0x3FFFF;
    }

    for (int row = 0;row < GRID_HEIGHT;row++) {                                     // Copy the changes to the screen.
        dbgRowShift[row] = workShift[row];
        for (int col = 0;col < GRID_WIDTH;col++) {
            if (work[row][col].character != dbgGrid[row][col].character ||
                        work[row][col].colours != dbgGrid[row][col].colours) dbgGrid[row][col] = work[row][col];
        }
    }
}
