// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_disk.c
//      Purpose :   The disk controller, and two Diablo drives
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The disk turns under the head all the time : 12 sectors of 3.3ms, each here 350 words of 56 cycles. A sector has three
//      records, a header of 2 words, a label of 8 and the data, 256. In front of each is a gap of 0s and then a 1, and after
//      it a checksum. Records are written backwards, from the last word to the first.
//
//      At the start of a sector the sector task is woken. It sees what is asked for, and if this is the sector it turns the
//      word task on, which is then woken for every word.
//
//      Fast disks : a sector that turns out not to be wanted goes by at once, when something is waiting for another. The
//      heads don't take time to move either. The words come no faster, so the tasks have all the time that they should.
//

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "alto_module.h"
#include "storage_module.h"

#define WORD_CLOCKS     (56)
#define SLOTS           (350)                                                       // Words, and gaps, in a sector
#define HEADER_AT       (44)                                                        // Where the 1 before each record is
#define LABEL_AT        (58)
#define DATA_AT         (78)
#define HEADER_WORDS    (2)
#define LABEL_WORDS     (8)
#define DATA_WORDS      (256)
#define CHECKSUM        (0521)                                                      // What it starts from
#define LATE_CLOCKS     (506)                                                       // 86us : the sector task has to have started
#define SKIP_CLOCKS     (100)
#define FAST_SEEK       (2000)
#define QUEUE           (0521)                                                      // Where in memory the first command's address is

#define STATUS_FAILED   (0x80)                                                      // The seek
#define STATUS_SEEKING  (0x40)
#define STATUS_NOTREADY (0x20)
#define STATUS_LATE     (0x10)

typedef struct { int cylinder,head,to; } DRIVE;
static DRIVE drives[PCK_DRIVES];
static uint16_t slots[SLOTS];                                                       // What is under the head
static struct { int drive,cylinder,head,sector;bool isValid,hasChanged; } held;     // and which sector that is

static uint32_t status,command,dataIn,dataOut;
static bool isDataNew,isOff,isInhibited,isOwnClock,isWaitingOff,isCounting,isTaskHeld,hasSync,isRestore,isLate,isLateWatched,wasUsed;
static int drive,record,sector,slot;                                                // The slot is the next one to come under the head
static uint32_t slotAt;                                                             // When
static int isFast = 1;

static inline bool _IsWrite(void) { return (command & 0x80) != 0; }
static inline bool _IsRunning(void) { return !isInhibited || !isOff; }              // Is there anything to do for each word ?
static bool _IsReady(void) { return PCKCylinders(drive) != 0 && (status & STATUS_SEEKING) == 0; }

// *******************************************************************************************
//
//                                  What is under the head
//
// *******************************************************************************************

static void _RecordIn(int at,const uint16_t *from,int count) {
    uint16_t sum = CHECKSUM;
    slots[at] = 1;
    for (int i = 0;i < count;i++) { const uint16_t d = from[count - 1 - i];slots[at + 1 + i] = d;sum ^= d; }
    slots[at + 1 + count] = sum;
}
static void _RecordOut(int at,uint16_t *to,int count) { for (int i = 0;i < count;i++) to[count - 1 - i] = slots[at + 1 + i]; }

static void _PutBack(void) {
    if (!held.hasChanged) return;
    held.hasChanged = false;
    uint16_t *w = PCKSector(held.drive,held.cylinder,held.head,held.sector);
    if (w == NULL) return;
    _RecordOut(HEADER_AT,w + 1,HEADER_WORDS);
    _RecordOut(LABEL_AT,w + 1 + HEADER_WORDS,LABEL_WORDS);
    _RecordOut(DATA_AT,w + 1 + HEADER_WORDS + LABEL_WORDS,DATA_WORDS);
    PCKHasChanged(held.drive,held.cylinder,held.head,held.sector);
}

static void _Hold(void) {
    const DRIVE *d = &drives[drive];
    if (held.isValid && held.drive == drive && held.cylinder == d->cylinder && held.head == d->head && held.sector == sector) return;
    _PutBack();
    held.drive = drive;held.cylinder = d->cylinder;held.head = d->head;held.sector = sector;held.isValid = true;
    memset(slots,0,sizeof(slots));
    const uint16_t *w = PCKSector(drive,d->cylinder,d->head,sector);
    if (w == NULL) return;
    _RecordIn(HEADER_AT,w + 1,HEADER_WORDS);
    _RecordIn(LABEL_AT,w + 1 + HEADER_WORDS,LABEL_WORDS);
    _RecordIn(DATA_AT,w + 1 + HEADER_WORDS + LABEL_WORDS,DATA_WORDS);
}

void DSKFlush(void) { _PutBack();held.isValid = false; }                            // (A pack is to be changed, or saved)

// *******************************************************************************************
//
//                                          Turning
//
// *******************************************************************************************

void DSKReset(bool isCold) {
    DSKFlush();
    status = command = dataIn = dataOut = 0;
    isDataNew = isWaitingOff = isCounting = isTaskHeld = hasSync = isRestore = isLate = isLateWatched = isOwnClock = wasUsed = false;
    isOff = isInhibited = true;
    drive = record = 0;
    if (isCold) { sector = 0;memset(drives,0,sizeof(drives)); }
    for (int i = 0;i < PCK_DRIVES;i++) if (drives[i].cylinder >= PCKCylinders(i)) drives[i].cylinder = 0;
    slot = 0;slotAt = alto.now;
    EVTSet(EVENT_SECTOR,alto.now + 1);
}

static void _SetEnd(void) { EVTSet(EVENT_SECTOR,slotAt + (uint32_t)(SLOTS - slot) * WORD_CLOCKS); }

void KEEPINRAM(DSKSector)(uint32_t at) {
    sector = (sector + 1) % PCK_SECTORS;
    status = (status & 0x0FFF & ~STATUS_NOTREADY) | ((uint32_t)sector << 12) | (PCKCylinders(drive) ? 0 : STATUS_NOTREADY);
    slot = 0;slotAt = at + WORD_CLOCKS;hasSync = false;dataIn = 0;wasUsed = false;
    if (held.hasChanged) _PutBack();
    held.isValid = false;
    _SetEnd();
    if (status & STATUS_SEEKING) { EVTCancel(EVENT_WORD);return; }
    alto.wake |= 1u << TASK_SECTOR;
    isLate = false;isLateWatched = true;status &= ~STATUS_LATE;
    EVTSet(EVENT_LATE,at + LATE_CLOCKS);
    if (_IsRunning()) EVTSet(EVENT_WORD,slotAt);
}

void DSKSectorStarts(void) { isLateWatched = false; }

/**
 * @brief      It is too late for the sector task to start, if it hasn't. If it has, and doesn't want this sector though something is
 *             waiting for another, a fast disk goes on to that.
 */
void KEEPINRAM(DSKLate)(uint32_t at) {
    if (isLateWatched) { isLate = true;status |= STATUS_LATE;return; }
    if (isFast && !wasUsed && !_IsRunning() && !(alto.wake & (1u << TASK_SECTOR)) && memBanks[0][QUEUE] != 0) EVTSet(EVENT_SECTOR,at + SKIP_CLOCKS);
}

/**
 * @brief      The clock for the words stops when nothing wants them. Start it, or bring it up to date.
 */
static void _Resume(void) {
    if (!_IsRunning() || (status & STATUS_SEEKING)) return;
    if ((int32_t)(alto.now - slotAt) >= 0) {
        const uint32_t n = (alto.now - slotAt) / WORD_CLOCKS + 1;
        slot += n;slotAt += n * WORD_CLOCKS;
    }
    if (slot < SLOTS) EVTSet(EVENT_WORD,slotAt);
}

void KEEPINRAM(DSKWord)(uint32_t at) {
    if (slot >= SLOTS || !_IsRunning()) return;
    _Hold();
    wasUsed = true;
    const uint32_t d = slots[slot];
    bool isMoved = false,isWanted = !isLate && !isInhibited && !isOwnClock;
    if (!isLate && (isWaitingOff || isCounting)) {
        if (!isOff) {
            if (!_IsWrite()) dataIn = d;
            else {
                if (isDataNew) { dataIn = dataOut;isDataNew = false; }
                if (hasSync && PCKCylinders(drive) != 0) { slots[slot] = dataOut;held.hasChanged = true; }
            }
        }
        if (!isInhibited) isWanted = true;
    }
    if (!_IsWrite()) { if (!isWaitingOff && d == 1) isCounting = true; }
    else if (isWaitingOff && dataOut == 1 && !hasSync) {                            // A record is always written where it was, however long its gap is
        hasSync = isMoved = true;
        slot = (record == 0) ? HEADER_AT : (record == 1) ? LABEL_AT : DATA_AT;
    }
    if (isWanted) alto.wake |= 1u << TASK_DISK;
    slot++;slotAt = at + WORD_CLOCKS;
    if (slot < SLOTS) EVTSet(EVENT_WORD,slotAt);
    if (isMoved) _SetEnd();
}

// *******************************************************************************************
//
//                                      Moving the heads
//
// *******************************************************************************************

static void _Seek(int to) {
    DRIVE *d = &drives[drive];
    if (to >= PCKCylinders(drive)) { status |= STATUS_FAILED;return; }
    status &= ~STATUS_FAILED;
    const int distance = abs(to - d->cylinder);
    if (distance == 0) { isRestore = false;return; }
    d->to = to;status |= STATUS_SEEKING;
    const bool isBig = PCKCylinders(drive) > 203;                                   // Milliseconds, from the hardware manual
    const float ms = isBig ? 8 + 3 * sqrtf(distance) : 15 + 8.6f * sqrtf(distance);
    EVTSet(EVENT_SEEK,alto.now + (isFast ? FAST_SEEK : (uint32_t)(ms * (ALTO_CLOCK / 1000))));
}

void DSKSeek(uint32_t at) {
    _PutBack();
    drives[drive].cylinder = drives[drive].to;
    status &= ~STATUS_SEEKING;isRestore = false;
}

// *******************************************************************************************
//
//                                  What the tasks do with it
//
// *******************************************************************************************

uint32_t DSKStatus(void) { return status | 0x0F00; }
uint32_t KEEPINRAM(DSKData)(void) { return dataIn; }
void KEEPINRAM(DSKWordBlocks)(void) { isTaskHeld = false; }

static void _Command(uint32_t bus) {                                                // KCOM<-
    isOff = (bus & 0x4000) != 0;isInhibited = (bus & 0x2000) != 0;isOwnClock = (bus & 0x1000) != 0;isWaitingOff = (bus & 0x0800) != 0;
    isCounting = isWaitingOff;
    if (isInhibited) isTaskHeld = true;
    _Resume();
}

static void _Address(uint32_t bus) {                                                // KADR<- : what to do. Where to is in KDATA
    command = bus & 0xFF;record = 0;hasSync = false;
    _PutBack();
    drive = (dataOut >> 1) & 1;drives[drive].head = (dataOut >> 2) & 1;
    if (dataOut & 1) isRestore = true;
    if (PCKCylinders(drive) == 0) status |= STATUS_NOTREADY; else status &= ~STATUS_NOTREADY;
    STGLoading();
}

void KEEPINRAM(DSKFunction1)(uint32_t f1,uint32_t bus) {
    switch (f1) {
        case 011:   _Seek(isRestore ? 0 : (dataOut >> 3) & 0x1FF);break;            // STROBE
        case 012:   status = (status & 0xFFF0) | (bus & 0xB) | ((status | ~bus) & 4);break;// KSTAT<-
        case 013:   command <<= 2;record++;hasSync = false;break;                   // INCRECNO
        case 014:   status &= 0xFF4B;isLate = false;break;                          // CLRSTAT
        case 015:   _Command(bus);break;
        case 016:   _Address(bus);break;
        case 017:   dataOut = bus;isDataNew = true;break;                           // KDATA<-
    }
}

uint32_t KEEPINRAM(DSKFunction2)(uint32_t task,uint32_t f2) {
    static const uint8_t records[4] = { 0,2,3,1 };
    const uint32_t held = (task == TASK_DISK && isTaskHeld) ? 037 : 0;
    switch (f2) {
        case 011:   return held | (((command & 0xC0) == 0) ? 0 : _IsWrite() ? 3 : 2);// RWC
        case 012:   return held | records[record & 3];                              // RECNO
        case 013:   return held | ((command & 2) ? 0 : 1);                          // XFRDAT
        case 014:   return held | (_IsReady() ? 0 : 1);                             // SWRNRDY
        case 015:   return held | (((status & (STATUS_FAILED | STATUS_NOTREADY | STATUS_LATE)) == 0 && _IsReady()) ? 1 : 0);// NFER
        case 016:   return held | ((status & STATUS_SEEKING) ? 1 : 0);              // STROBON
    }
    return held;                                                                    // INIT
}

int DSKGetFast(void) { return isFast; }
void DSKSetFast(int on) { isFast = on; }
int DSKCylinder(int n) { return drives[n & 1].cylinder; }
