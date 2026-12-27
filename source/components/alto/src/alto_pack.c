// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_pack.c
//      Purpose :   The disk packs : files on the storage
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A file has every sector, in order : for each cylinder the 12 sectors of head 0 and then those of head 1. Each is 267
//      words, the low byte first : one that isn't used, the header, the label and the data, each from its first word to its
//      last. That is what the packs that were saved from the real machines are.
//
//      A whole pack is kept in memory. What is changed is written to the file by the other core, a track at a time.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "alto_module.h"

#define TRACK_SIZE          (PCK_SECTORS * PCK_SECTOR_WORDS * 2)                    // Bytes
#define SMALL               (203)                                                   // Cylinders, of a Diablo 31
#define BIG                 (406)                                                   // and of a 44
#define TRACKS_MOST         (BIG * PCK_HEADS)
#define IDLE_FRAMES         (30)                                                    // Not written to for this long : write it

typedef struct {
    char where[FS_MAXFILENAMESIZE+1];
    int32_t file;
    int cylinders;                                                                  // 0 : nothing is in
    uint16_t *words;
    bool canWrite;
    volatile uint16_t changed[TRACKS_MOST];                                         // Sectors, a bit each
} PACK;

static PACK packs[PCK_DRIVES] = { { .file = -1 },{ .file = -1 } };
static bool hasFailed = false;
static volatile bool isAnyChanged = false,isWanted = false,isUnsure = false;
static int idle = 0;

const char *PCKWhere(int d) { return packs[d].where; }
int KEEPINRAM(PCKCylinders)(int d) { return packs[d].cylinders; }
bool PCKHasFailed(void) { return hasFailed; }
bool PCKIsBusy(void) { return isAnyChanged || isWanted || isUnsure; }

static inline uint32_t _Track(int cylinder,int head) { return (uint32_t)cylinder * PCK_HEADS + head; }

uint16_t *PCKSector(int d,int cylinder,int head,int sector) {
    const PACK *p = &packs[d];
    if (cylinder < 0 || cylinder >= p->cylinders) return NULL;
    return p->words + (_Track(cylinder,head) * PCK_SECTORS + sector) * PCK_SECTOR_WORDS;
}

void PCKHasChanged(int d,int cylinder,int head,int sector) {
    __atomic_fetch_or(&packs[d].changed[_Track(cylinder,head)],1 << sector,__ATOMIC_RELEASE);
    isAnyChanged = true;idle = 0;
}

/**
 * @brief      Write what has changed. On the board this is the other core.
 */
void PCKWork(void) {
    if (!__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) return;
    for (int d = 0;d < PCK_DRIVES;d++) {
        PACK *p = &packs[d];
        for (int t = 0;t < p->cylinders * PCK_HEADS;t++) {
            const uint32_t sectors = p->changed[t] ? __atomic_exchange_n(&p->changed[t],0,__ATOMIC_ACQ_REL) : 0;
            if (sectors == 0 || !p->canWrite) continue;
            const int first = __builtin_ctz(sectors),last = 31 - __builtin_clz(sectors);
            const uint32_t offset = t * TRACK_SIZE + first * PCK_SECTOR_WORDS * 2,size = (last - first + 1) * PCK_SECTOR_WORDS * 2;
            if (FSSeek(p->file,offset) < 0 || FSWrite(p->file,(uint8_t *)p->words + offset,size) != (int32_t)size) {
                if (!hasFailed) LOG("Can't write %s",p->where);
                hasFailed = true;
            }
        }
    }
    __atomic_store_n(&isUnsure,true,__ATOMIC_RELEASE);
    __atomic_store_n(&isWanted,false,__ATOMIC_RELEASE);
}

static void _Start(void) { isAnyChanged = false;__atomic_store_n(&isWanted,true,__ATOMIC_RELEASE);if (VIDHasWorker()) VIDWake(); else PCKWork(); }
static void _Finish(void) {
    isUnsure = false;
    for (int i = 0;i < PCK_DRIVES;i++) if (packs[i].file >= 0 && packs[i].canWrite && FSSync(packs[i].file) < 0) hasFailed = true;
}

void PCKUpdate(void) {
    if (!isAnyChanged) { if (isUnsure && !isWanted) _Finish();return; }
    if (++idle >= IDLE_FRAMES && !isWanted) _Start();
}

bool PCKFlush(void) {
    DSKFlush();
    while (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) { VIDWake();COMWait(1); }
    if (isAnyChanged) _Start();
    while (__atomic_load_n(&isWanted,__ATOMIC_ACQUIRE)) { VIDWake();COMWait(1); }
    if (isUnsure) _Finish();
    return !hasFailed;
}

bool PCKInsert(int d,const char *name) {
    PACK *p = &packs[d];
    char copy[FS_MAXFILENAMESIZE+1];
    snprintf(copy,sizeof(copy),"%s",name);
    PCKFlush();
    if (copy[0] == '\0') {
        if (p->file >= 0) FSClose(p->file);
        p->file = -1;p->cylinders = 0;p->where[0] = '\0';
        return true;
    }
    if (!STGIsAvailable() || (packs[d ^ 1].file >= 0 && strcmp(copy,packs[d ^ 1].where) == 0)) return false;// (Not in both at once)
    if (p->file >= 0) { FSClose(p->file);p->file = -1;p->cylinders = 0;p->where[0] = '\0'; }
    if (p->words == NULL) p->words = MEMAllocate(BIG * PCK_HEADS * TRACK_SIZE,false);
    if (p->words == NULL) return false;
    bool canWrite = true;
    int32_t h = FSOpenMode(copy,FSMODE_READ | FSMODE_WRITE);
    if (h < 0) { h = FSOpenMode(copy,FSMODE_READ);canWrite = false; }
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    const int cylinders = (size == SMALL * PCK_HEADS * TRACK_SIZE) ? SMALL : (size == BIG * PCK_HEADS * TRACK_SIZE) ? BIG : 0;
    bool ok = cylinders != 0;
    for (int32_t at = 0;at < size && ok;at += TRACK_SIZE * 8) {
        const int32_t n = (size - at < TRACK_SIZE * 8) ? size - at : TRACK_SIZE * 8;
        ok = FSRead(h,(uint8_t *)p->words + at,n) == n;
    }
    if (!ok) { FSClose(h);return false; }
    memset((void *)p->changed,0,sizeof(p->changed));
    p->file = h;p->canWrite = canWrite;p->cylinders = cylinders;hasFailed = false;
    strcpy(p->where,copy);
    if (!canWrite) LOG("%s can only be read",copy);
    return true;
}

/**
 * @brief      An empty one. It has to be formatted, by the Alto's own programs, but it has its headers.
 */
bool PCKNew(const char *name,bool isBig) {
    char copy[FS_MAXFILENAMESIZE+1];
    snprintf(copy,sizeof(copy),"%s",name);
    const int32_t h = STGIsAvailable() ? FSOpenMode(copy,FSMODE_READ | FSMODE_WRITE | FSMODE_NEW) : -1;
    if (h < 0) return false;
    uint16_t *track = calloc(1,TRACK_SIZE);
    bool ok = track != NULL;
    for (int t = 0;t < (isBig ? BIG : SMALL) * PCK_HEADS && ok;t++) {
        for (int s = 0;s < PCK_SECTORS;s++) track[s * PCK_SECTOR_WORDS + 2] = (s << 12) | (t / PCK_HEADS) << 3 | (t % PCK_HEADS) << 2;
        ok = FSWrite(h,track,TRACK_SIZE) == TRACK_SIZE;
    }
    free(track);
    ok = FSClose(h) >= 0 && ok;
    if (!ok) FSDelete(copy);
    return ok;
}
