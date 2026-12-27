// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_module.h
//      Purpose :   The Xerox Alto II : its memory, display, disks, keyboard, mouse and Ethernet
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      MCH the machine, MEM its memory, EVT what happens at a time, DIS its display, VID that on ours, DSK its disk
//      controller, PCK the disk packs, ETH the Ethernet's controller, NET the net, INT the keyboard and mouse (its input). The processor is in components/altocpu.
//

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "altocpu_module.h"

#define MCH_FRAMES          (60)                                                    // A field each : it is interlaced, so 30 whole pictures
#define MCH_FRAME_US        (1000000 / MCH_FRAMES)
#define MCH_MAX_SPEED       (16)

typedef struct {
    uint64_t busy;                                                                  // Microseconds, running it
    uint64_t clocks;                                                                // Microinstructions, or cycles waiting for memory, ever
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, in microseconds. -1 : it isn't followed
} MCHSTATISTICS;

// alto_machine.c
bool MCHInitialise(void);                                                           // Take the memory. false : there isn't enough
bool MCHLoadROMs(void (*idle)(void));                                               // Waits until they are there. false : they won't be
void MCHReset(bool isCold);                                                         // Off and on, or only its reset button : the memory stays
void MCHRunFrame(bool draw);
void MCHAdjustTurbo(int taken,int available);                                       // Microseconds : how long the last frame took, and may
int MCHGetTurbo(void);
void MCHSetTurbo(int on);
int MCHGetControl(void);                                                            // CONTROL_... : when it is next turned on
void MCHSetControl(int which);
void MCHRunTo(int32_t clocks);                                                      // Run this many more, or a few over
void MCHStepNova(void);                                                             // For the debugger : one of the Nova's instructions,
void MCHStepMicro(void);                                                            // or one microinstruction

// alto_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int times);                                                        // 1 to 16 times real speed, or 0 flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // This many, then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);

// alto_memory.c
#define MEM_BANK            (0x10000)                                               // Words
#define MEM_BANKS           (4)
extern uint16_t *memBanks[MEM_BANKS];
bool MEMInitialise(void);
void *MEMAllocate(uint32_t size,bool isFast);                                       // Cleared. isFast : in the board's internal RAM, if there is room
void MEMPowerUp(void);
void MEMReset(void);                                                                // The bank registers
uint16_t MEMPeek(uint32_t address);                                                 // Without any effect. Bits 16-17 are the bank
void MEMPoke(uint32_t address,uint16_t d);

// alto_events.c
enum { EVENT_LINE,EVENT_FIFO,EVENT_SECTOR,EVENT_LATE,EVENT_WORD,EVENT_SEEK,EVENT_ETHERNET,EVENTS };
void EVTReset(void);
void EVTSet(int which,uint32_t at);
void EVTSetRoom(uint32_t at);                                                       // The same for EVENT_FIFO
void EVTCancel(int which);

// alto_display.c
#define DIS_WIDTH           (606)
#define DIS_HEIGHT          (808)
#define DIS_WORDS           (38)                                                    // In a line. The last has 2 that can't be seen
extern uint16_t *disPicture;                                                        // The highest bit is on the left. 1 is black
extern uint8_t disChanged[DIS_HEIGHT];                                              // A bit for each eight words of a line
bool DISInitialise(void);
void DISReset(void);
int DISGetClocks(void);                                                             // In a line
void DISSetClocks(int n);                                                           // More than 224 is turbo : the display keeps to real time
#define DIS_LINE_CLOCKS     (224)
#define DIS_LINES           (875)                                                   // In two fields
void DISLine(uint32_t at);                                                          // EVENT_LINE, and EVENT_FIFO
void DISRoom(uint32_t at);
void DISBlock(uint32_t task);                                                       // The word or the horizontal task has nothing more to do
void DISSetMode(uint32_t d);
bool DISIsEven(void);
void DISSetCursorX(uint32_t d);
void DISSetCursor(uint32_t d);
uint32_t DISGetFields(void);
uint32_t DISGetLate(void);                                                          // Words that came too late to be seen, ever

// alto_video.c
enum { SHOWN_EXACT,SHOWN_WHOLE,SHOWNS };                                            // Dot for dot, on a display of 1152 x 864, or smaller, with greys, on 1280 x 720
enum { COLOURS_REAL,COLOURS_PAPER,COLOURS_SOFT,COLOURS_GREEN,COLOURS };
bool VIDInitialise(void);
bool VIDDisplayIsRight(void);                                                       // false : what is wanted needs the display's other size
bool VIDChooseDisplay(void);                                                        // Give it that size. The board can only before it is started
void VIDFrame(void);                                                                // Draw what has changed
bool VIDReady(void);
bool VIDHasWorker(void);                                                            // The other core draws, and writes the disks
void VIDWake(void);                                                                 // It has something to do
void VIDRedraw(void);                                                               // All of it, next time
void VIDFlush(void);                                                                // Wait until it is drawn
int VIDGetShown(void);
void VIDSetShown(int which);
int VIDGetColours(void);
void VIDSetColours(int which);
void VIDToMachine(int *x,int *y);                                                   // From a place on the display, to one in its picture
bool VIDPixel(int x,int y);                                                         // From the top left. true is black

// alto_disk.c
void DSKReset(bool isCold);
void DSKSector(uint32_t at);                                                        // EVENT_SECTOR and the rest
void DSKLate(uint32_t at);
void DSKWord(uint32_t at);
void DSKSeek(uint32_t at);
uint32_t DSKStatus(void);                                                           // <-KSTAT
uint32_t DSKData(void);                                                             // <-KDATA
void DSKFunction1(uint32_t f1,uint32_t bus);
uint32_t DSKFunction2(uint32_t task,uint32_t f2);
void DSKSectorStarts(void);                                                         // The sector task has begun
void DSKWordBlocks(void);
int DSKGetFast(void);                                                               // It doesn't wait for the disk to turn
void DSKSetFast(int on);
void DSKFlush(void);                                                                // What the head has written goes to the pack
int DSKCylinder(int drive);

// alto_ethernet.c
void ETHReset(void);
void ETHWord(uint32_t at);                                                          // EVENT_ETHERNET
void ETHStart(uint32_t bus);                                                        // STARTF, with what is on the bus
void ETHRefresh(void);                                                              // The refresh task has been woken : every 38us
uint32_t ETHRead(void);
uint32_t ETHBus(uint32_t f1);
void ETHFunction1(uint32_t f1);
uint32_t ETHFunction2(uint32_t f2,uint32_t bus);
bool ETHReceive(const uint16_t *words,int count);                                   // A packet for the machine. The first word is who it is to and from
int ETHGetHost(void);                                                               // Its address on the net
void ETHSetHost(int n);

// alto_network.c
void NETSend(const uint16_t *words,int count);                                      // The machine has sent one

// alto_pack.c
#define PCK_DRIVES          (2)
#define PCK_HEADS           (2)
#define PCK_SECTORS         (12)
#define PCK_SECTOR_WORDS    (267)                                                   // In the file : one that isn't used, header 2, label 8, data 256
bool PCKInsert(int drive,const char *name);                                         // A file on the storage : .dsk or .dsk44. "" takes it out
const char *PCKWhere(int drive);
int PCKCylinders(int drive);                                                        // 0 : there is no pack
uint16_t *PCKSector(int drive,int cylinder,int head,int sector);                    // Its words, or NULL
void PCKHasChanged(int drive,int cylinder,int head,int sector);
void PCKUpdate(void);                                                               // Each frame
void PCKWork(void);                                                                 // Write what waits : the other core's part
bool PCKFlush(void);                                                                // Everything written is really on the storage
bool PCKIsBusy(void);
bool PCKHasFailed(void);
bool PCKNew(const char *name,bool isBig);                                           // An empty one : a Diablo 31's, or a 44's

// alto_input.c
void INTReset(void);
uint16_t INTKeyboard(int n);                                                        // One of its four words : 0 is a key that is down
uint16_t INTButtons(void);                                                          // The mouse's, and the keyset
void INTUpdate(void);                                                               // Each frame : typing
void INTUSBKey(uint8_t code,bool isDown);
void INTType(const char *text);                                                     // Type this. "" stops it
int INTTypingLeft(void);
void INTMoveMouse(int dx,int dy);                                                   // Right, and down
void INTPlaceMouse(int x,int y);                                                    // From the top left of the picture
void INTGetMouse(int *x,int *y);
void INTSetButtons(int buttons);
void INTBootKeys(uint16_t bits,bool isEthernet);                                    // Held until it has started
#define MOUSE_LEFT          (4)
#define MOUSE_RIGHT         (2)
#define MOUSE_MIDDLE        (1)
