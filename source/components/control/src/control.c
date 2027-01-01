// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of the Alto from the PC, over the serial link.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between the machine's frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK ALTOCONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames left to run> <frame count>
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      ZERO <file> <offset> <n>    Write zeros, as WRITE
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      REGS                        OK <ac0> ... <ac3> <pc> <carry> <ir> <r0> ... <r37> <t> <l> <task>
//      SETREG <reg> <value>        AC0-AC3 PC C, or R and an octal number
//      PEEK <address> <n>          OK <data> : up to 4096 bytes. An address is of a byte, the word's high one first
//      POKE <address> <data>
//      RESET                       Turn it off and on
//      BUTTON                      Its reset button
//      TYPE <text>                 OK <n> : type it, and how many are left to type. With nothing, only that
//      MOUSE <dx> <dy> [<buttons>] Move it, right and down, with buttons held : 1 left, 2 right, 4 middle
//                                  A fourth number turns its wheel that many clicks
//      POINT <x> <y> [<buttons>]   The same, to a place in the machine's picture, from the top left
//      WHERE                       OK <x> <y> <width> <height> : the pointer, and the picture's size
//      DISK <n> [<name>]           OK <name> : what is in, or put one in, or - for none
//      BUSY                        OK <n> : 1 if something is still to be written on it, 2 if that went wrong
//      START <name>                Put this disk in, and restart
//      SET <what> [<n>]            OK <n> : CONTROL SHOWN COLOURS FAST
//      BOOT <bits> [<ethernet>]    Turn it off and on, with these keys held : a disk address
//      MENU                        OK <row> <text> : what the menu shows, if it is open
//      PAUSE, RESUME               Stop and start the machine
//      RUN <frames>                Run that many frames, then pause
//      TURBO [<n>]                 OK <n> : the CPU's, 0 or 1
//      SPEED [n]                   OK <n> : times real speed, 0 flat out
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      REPORT <type> <id> <data>   Pretend that a USB device sent this : D (its descriptor), G
//                                  (a pad), U (unplugged) or M (mouse). id is its VID and PID
//      STATS                       OK <us> <clocks> <us busy> <frames> <drawn> <free memory> <us in a frame>
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <ctype.h>
#include "control_module.h"
#include "hid_module.h"
#include "hid_module_local.h"
#include "alto_module.h"
#include "keyboard_module.h"
#include "../../../alto/input.h"
#include "../../../alto/menu.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define MAX_REPORT      (512)                                                       // and a USB report
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static char *command = NULL;                                                        // The line coming in
static int commandLength = 0;
static char *reply;                                                                 // The line going out
static uint8_t *data;                                                               // (These are malloced : in PSRAM on the board.)
static bool connected = false;
static uint32_t lastCommand;

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

static char *arguments[5];
static int argumentCount;

#define CTL_OWN_Network
#define CTL_OWN_Sound
#define CTL_NO_Network
#define CTL_NO_Sound
static bool waiting = false;                                                        // For the ROMs : there is no machine
static char startName[FS_MAXFILENAMESIZE+1];
static bool startWanted = false;
#include "control_shared.h"

// *******************************************************************************************
//
//                                      The machine's commands
//
// *******************************************************************************************

static void _Registers(void) {
    _Reply("OK");
    for (int i = 0;i < 4;i++) _AddText(" %04X",alto.r[ALTOAccumulator(i)]);
    _AddText(" %04X",(NOVA_PC + alto.skip) & 0xFFFF);_AddText(" %X",alto.carry);_AddText(" %04X",alto.ir);
    for (int i = 0;i < 32;i++) _AddText(" %04X",alto.r[i]);
    _AddText(" %04X",alto.t);_AddText(" %04X",alto.l & 0xFFFF);_AddText(" %X",alto.task);
}

static void _SetRegister(void) {
    uint32_t value;
    if (argumentCount < 3 || !_Number(2,&value)) { _Error("arguments",0);return; }
    char *r = arguments[1];
    for (char *p = r;*p != '\0';p++) *p = toupper(*p);
    if (strcmp(r,"PC") == 0) { NOVA_PC = value;alto.skip = 0; }
    else if (strcmp(r,"C") == 0) alto.carry = value & 1;
    else if (r[0] == 'A' && r[1] == 'C' && r[2] >= '0' && r[2] <= '3' && r[3] == '\0') alto.r[ALTOAccumulator(r[2] - '0')] = value;
    else if (r[0] == 'R' && r[1] != '\0' && strtol(r + 1,NULL,8) < 32) alto.r[strtol(r + 1,NULL,8)] = value;
    else { _Error("register",0);return; }
    _Reply("OK");
}

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) { const uint16_t w = MEMPeek((address + i) >> 1);data[i] = ((address + i) & 1) ? w : w >> 8; }
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) {
        const uint32_t a = address + i;
        const uint16_t w = MEMPeek(a >> 1);
        MEMPoke(a >> 1,(a & 1) ? (w & 0xFF00) | data[i] : (w & 0xFF) | (data[i] << 8));
    }
    _Reply("OK");
}

static void _Buttons(int n) {                                                       // As they are sent, to the machine's
    uint32_t bits;
    if (!_Number(n,&bits)) return;
    INPHoldButtons(((bits & 1) ? MOUSE_LEFT : 0) | ((bits & 2) ? MOUSE_RIGHT : 0) | ((bits & 4) ? MOUSE_MIDDLE : 0));
}

static void _Mouse(void) {
    uint32_t x,y,wheel;
    if (!_Number(1,&x) || !_Number(2,&y)) { _Error("arguments",0);return; }
    INTMoveMouse((int16_t)x,(int16_t)y);_Buttons(3);
    if (_Number(4,&wheel)) INPTurnWheel((int16_t)wheel);
    _Reply("OK");
}

static void _Point(void) {
    uint32_t x,y;
    if (!_Number(1,&x) || !_Number(2,&y)) { _Error("arguments",0);return; }
    INTPlaceMouse(x,y);_Buttons(3);
    _Reply("OK");
}

static void _Where(void) {
    int x,y;
    INTGetMouse(&x,&y);
    _Reply("OK");_AddText(" %X",x);_AddText(" %X",y);_AddText(" %X",DIS_WIDTH);_AddText(" %X",DIS_HEIGHT);
}

static void _Disk(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t drive;
    if (!_Number(1,&drive) || drive >= PCK_DRIVES) { _Error("arguments",0);return; }
    if (argumentCount > 2 && (!_Name(2,name) || !PCKInsert(drive,(strcmp(name,"-") == 0) ? "" : name))) { _Error("open",0);return; }
    _Reply("OK ");_AddHex((const uint8_t *)PCKWhere(drive),strlen(PCKWhere(drive)));
}

static void _Set(void) {
    static const struct { const char *name;int most;int (*get)(void);void (*set)(int); } settings[] = {
        { "CONTROL",CONTROLS - 1,MCHGetControl,MCHSetControl },{ "SHOWN",SHOWNS - 1,VIDGetShown,VIDSetShown },
        { "COLOURS",COLOURS - 1,VIDGetColours,VIDSetColours },{ "FAST",1,DSKGetFast,DSKSetFast }
    };
    uint32_t n;
    for (unsigned i = 0;argumentCount > 1 && i < sizeof(settings) / sizeof(settings[0]);i++) {
        if (strcasecmp(arguments[1],settings[i].name) != 0) continue;
        if (_Number(2,&n)) { if (n > (uint32_t)settings[i].most) { _Error("it can't be that",0);return; } settings[i].set(n); }
        _Reply("OK");_AddText(" %X",settings[i].get());
        return;
    }
    _Error("setting",0);
}

static void _Boot(void) {
    uint32_t bits,ethernet = 0;
    if (!_Number(1,&bits)) { _Error("arguments",0);return; }
    _Number(2,&ethernet);
    INTBootKeys(bits,ethernet != 0);INPRestart();
    _Reply("OK");
}

const char *CTLStartWanted(void) { const bool was = startWanted;startWanted = false;return was ? startName : NULL; }

static void _Start(void) {
    if (!_Name(1,startName)) { _Error("name",0);return; }
    startWanted = true;_Reply("OK");
}

static void _Type(void) {
    if (argumentCount > 1) {
        int count = _Bytes(1,data,MAX_DATA - 1);
        if (count < 0) { _Error("arguments",0);return; }
        data[count] = '\0';
        INTType((char *)data);
    }
    _Reply("OK");_AddText(" %X",INTTypingLeft());
}

static void _Menu(void) {
    const char *text;
    const int row = MENText(&text);
    _Reply("OK");
    if (row >= 0) { _AddText(" %X ",row);_AddHex((const uint8_t *)text,strlen(text)); }
}

static void _Turbo(void) {
    uint32_t n;
    if (_Number(1,&n)) MCHSetTurbo(n != 0);
    _Reply("OK");_AddText(" %X",MCHGetTurbo());
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > MCH_MAX_SPEED) { _Error("arguments",0);return; }
        MCHSetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",MCHGetSpeed());
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    MCHRunFrames(frames);
    MCHDrawNextFrame();                                                            // (So a picture is of now.)
    _Reply("OK");
}

static void _Reset(void) { INPRestart();_Reply("OK"); }

static void _Statistics(void) {
    const MCHSTATISTICS *s = MCHGetStatistics();
    snprintf(reply,LINE_SIZE,"OK %llX %llX %llX %X %X %X %X",(unsigned long long)COMClockMicroseconds(),
             (unsigned long long)s->clocks,(unsigned long long)s->busy,(unsigned)s->frames,(unsigned)s->drawn,
             (unsigned)COMGetFreeSystemMemory(),MCH_FRAME_US);
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < (int)(sizeof(arguments) / sizeof(arguments[0]))) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK ALTOCONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (waiting && strcmp(word,"STATUS") == 0) { _Reply("OK 1 0 0");         // Paused
    } else if (waiting && !_IsForFiles(word)) { _Error("it is waiting for its ROMs",0);
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) { _Reply("OK");_AddText(" %d",MCHIsPaused());_AddText(" %X",MCHFramesLeft());_AddText(" %X",MCHGetStatistics()->frames); }
    else if (strcmp(word,"REGS") == 0) _Registers();
    else if (strcmp(word,"SETREG") == 0) _SetRegister();
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"MOUSE") == 0) _Mouse();
    else if (strcmp(word,"POINT") == 0) _Point();
    else if (strcmp(word,"WHERE") == 0) _Where();
    else if (strcmp(word,"DISK") == 0) _Disk();
    else if (strcmp(word,"BUSY") == 0) { _Reply("OK");_AddText(" %X",(PCKIsBusy() ? 1 : 0) | (PCKHasFailed() ? 2 : 0)); }
    else if (strcmp(word,"SET") == 0) _Set();
    else if (strcmp(word,"START") == 0) _Start();
    else if (strcmp(word,"MENU") == 0) _Menu();
    else if (strcmp(word,"BOOT") == 0) _Boot();
    else if (strcmp(word,"RESET") == 0) _Reset();
    else if (strcmp(word,"BUTTON") == 0) { MCHReset(false);_Reply("OK"); }
    else if (strcmp(word,"PAUSE") == 0) { MCHPause(true);MCHDrawNextFrame();_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { MCHPause(false);_Reply("OK"); }
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"TURBO") == 0) _Turbo();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (_SharedCommand(word)) { }
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    if (command == NULL) {
        char *lines = malloc(LINE_SIZE * 2 + MAX_DATA);
        if (lines == NULL) return;
        command = lines;reply = lines + LINE_SIZE;data = (uint8_t *)(lines + LINE_SIZE * 2);
    }
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}
