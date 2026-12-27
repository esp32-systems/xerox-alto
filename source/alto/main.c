// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Xerox Alto emulator
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -disk <file>        The first disk, on the storage : .dsk or .dsk44
//          -disk1 <file>       and the second
//          -control-memory <n> 0, 1 or 2 : 1K of ROM and 1K of RAM, 2K and 1K, or 1K and 3K
//          -shown <which>      exact (a display of 1152 x 864) or whole (1280 x 720)
//          -boot <address>     Start from this disk address (octal) : the keys that say so are held
//          -host <n>           Its number on the Ethernet (octal)
//          -real-disk          The disk as slow as it was
//          -turbo              More time for the processor, while the clock and the display keep to real time
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the memory when it closes
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -type <text>        Type this once it has started. \\n is RETURN
//

#include "alto.h"
#include "alto_module.h"
#include "control_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define TYPE_AFTER      (120)                                                       // Frames

static int speed = -1;
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL,*typeText = NULL;

static void _DisplayOptions(void) {                                                 // Those that its size depends on
    for (int i = 0;i + 1 < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-shown") == 0) VIDSetShown((value[0] == 'w') ? SHOWN_WHOLE : SHOWN_EXACT);
    }
}

static void _Options(void) {
    _DisplayOptions();
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-turbo") == 0) MCHSetTurbo(true);
        if (strcmp(option,"-real-disk") == 0) DSKSetFast(false);
        if (value == NULL) continue;
        if (strcmp(option,"-control-memory") == 0 && atoi(value) >= 0 && atoi(value) < CONTROLS) MCHSetControl(atoi(value));
        if (strcmp(option,"-host") == 0) ETHSetHost(strtol(value,NULL,8) & 255);
        if (strcmp(option,"-boot") == 0) INTBootKeys(strtol(value,NULL,8),false);
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-disk") == 0 && !PCKInsert(0,value)) LOG("%s can't be used as a disk",value);
        if (strcmp(option,"-disk1") == 0 && !PCKInsert(1,value)) LOG("%s can't be used as a disk",value);
    }
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();VIDFrame();VIDFlush();
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int i = 0;i < MEM_BANKS;i++) fwrite(memBanks[i],2,MEM_BANK,f);
    return fclose(f) == 0;
}

/**
 * @brief      -type : \\n is RETURN.
 */
static void _Type(void) {
    char *text = strdup(typeText),*to = text;
    for (const char *p = typeText;*p != '\0';p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    *to = '\0';
    INTType(text);
    free(text);
    typeText = NULL;
}

#ifdef CPU_DEBUGGER
static void _Info(int item,const char **name,char *value) {                         // The debugger's, for what isn't the CPU
    int x,y;
    INTGetMouse(&x,&y);
    switch (item) {
        case 0: *name = "CYL";sprintf(value,"%o",DSKCylinder(0));break;
        case 1: *name = "KST";sprintf(value,"%06o",(unsigned)DSKStatus());break;
        case 2: *name = "FLD";sprintf(value,"%s",DISIsEven() ? "EVEN" : "ODD");break;
        case 3: *name = "X";sprintf(value,"%o",x & 0xFFFF);break;
        case 4: *name = "Y";sprintf(value,"%o",y & 0xFFFF);break;
        case 5: *name = "DCB";sprintf(value,"%06o",MEMPeek(0420));break;
    }
}
static void _DebuggerReset(void) { MCHReset(true); }
#endif

int MAINPROGRAM(void) {
    STGInitialise();
    SETLoadDisplay();
    _DisplayOptions();
    VIDChooseDisplay();
    DSPInitialise();
    HIDInitialise();
    if (!MCHInitialise()) { LOG("Not enough memory");return 1; }
    INPInitialise();
    CTLSetWaiting(true);
    if (!MCHLoadROMs(CTLUpdate)) return 1;
    CTLSetWaiting(false);
    #ifdef CPU_DEBUGGER
    static const DBGMACHINE debugged = { .peek = MEMPeek,.run = MCHRunTo,.stepNova = MCHStepNova,.stepMicro = MCHStepMicro,.reset = _DebuggerReset,.info = _Info };
    DBGSetMachine(&debugged);
    DBGSetIdle(CTLUpdate);
    #endif
    SETLoad();
    _Options();
    INPRestart();
    if (speed >= 0) MCHSetSpeed(speed);
    if (PCKWhere(0)[0] == '\0' && framesWanted == 0) MENAskForDisk();
    LOG("Alto started");
    MCHSTATISTICS *s = MCHGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        const char *start = CTLStartWanted();
        if (start != NULL && !INPStart(start)) LOG("%s can't be started",start);
        if (MENUpdate()) { PCKUpdate();COMUpdate();continue; }
        INPUpdate();
        while (MCHUpdate()) {
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (typeText != NULL && s->frames >= TYPE_AFTER) _Type();
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, %dus out of step",
                    (int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * MCH_FRAME_US)),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,s->outOfStep);
                last = *s;
            }
            if (enough || MCHGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        if (MCHIsPaused()) PCKUpdate();
        COMUpdate();
    }
    PCKFlush();
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
