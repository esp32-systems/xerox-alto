// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_ethernet.c
//      Purpose :   The Ethernet's controller, and the net it is on
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Sixteen words between the microcode, which has them in bursts, and the cable, which has one every 5.44us. There is never a
//      collision, as nobody else is sending.
//
//      Programs wait until what they send has gone, so it is wanted even if there is nobody to hear it.
//

#include <string.h>
#include "common_module.h"
#include "alto_module.h"

#define WORD_CLOCKS         (32)
#define FIFO                (16)
#define MOST_WORDS          (1024)                                                  // In a packet
#define PACKETS             (4)                                                     // That can wait to be received

static struct {
    int command;                                                                    // From STARTF : 1 is output, 2 is input
    bool isSending,isReceiving;                                                     // OBUSY and IBUSY
    bool isEnd;                                                                     // The microcode has put the last word in,
    bool isGone;                                                                    // or the last one has come
    bool isMoving;                                                                  // The cable has it
    bool isLate;
    bool isCounting;                                                                // EWFCT : wake it with the refresh task
    uint16_t fifo[FIFO];
    uint32_t in,out;
} e;

static struct { int size,at;uint16_t words[MOST_WORDS]; } sending,*waiting = NULL;  // (waiting : those that have come)
static uint32_t packetsIn = 0,packetsOut = 0;
static uint8_t host = 042;

#define HELD()              ((int)(e.in - e.out))

int ETHGetHost(void) { return host; }
void ETHSetHost(int n) { host = n; }

static void _Wake(void) {
    const bool isDone = !e.isSending && !e.isReceiving && (e.isGone || e.isEnd);
    const bool wants = e.command != 0 || isDone || (e.isSending && !e.isEnd && HELD() < FIFO - 1) || (e.isReceiving && HELD() >= 2);
    if (wants) alto.wake |= 1u << TASK_ETHERNET; else alto.wake &= ~(1u << TASK_ETHERNET);
}

static void _Reset(void) {
    memset(&e,0,sizeof(e));
    sending.size = 0;
    EVTCancel(EVENT_ETHERNET);
    _Wake();
}

void ETHReset(void) { packetsIn = packetsOut;_Reset(); }

/**
 * @brief      A packet has come. Its first word is who it is to, and from.
 *
 * @return     false : there is no room for it.
 */
bool ETHReceive(const uint16_t *words,int count) {
    if (waiting == NULL) waiting = MEMAllocate(sizeof(*waiting) * PACKETS,false);
    if (waiting == NULL || count > MOST_WORDS || packetsIn - packetsOut == PACKETS) return false;
    memcpy(waiting[packetsIn % PACKETS].words,words,count * 2);
    waiting[packetsIn % PACKETS].size = count;waiting[packetsIn++ % PACKETS].at = 0;
    if (e.isReceiving && !e.isMoving && !e.isGone) { e.isMoving = true;EVTSet(EVENT_ETHERNET,alto.now + WORD_CLOCKS); }
    return true;
}

/**
 * @brief      The time of a word on the cable has passed.
 */
void ETHWord(uint32_t at) {
    if (e.isSending) {
        if (HELD() > 0) {
            const uint16_t w = e.fifo[e.out++ % FIFO];
            if (sending.size < MOST_WORDS) sending.words[sending.size++] = w;
        } else if (e.isEnd) {                                                       // That was the check word.
            e.isSending = e.isMoving = false;
            NETSend(sending.words,sending.size);
            sending.size = 0;
        } else { e.isLate = true;e.isSending = false;e.isEnd = true;e.isMoving = false; }
    } else if (e.isReceiving && packetsIn != packetsOut) {
        const int n = packetsOut % PACKETS;
        if (HELD() < FIFO) e.fifo[e.in++ % FIFO] = (waiting[n].at < waiting[n].size) ? waiting[n].words[waiting[n].at] : 0; else e.isLate = true;
        if (++waiting[n].at > waiting[n].size) { packetsOut++;e.isGone = true;e.isMoving = false;if (HELD() < 2) e.isReceiving = false; } // (A check word, which isn't read)
    } else e.isMoving = false;
    if (e.isMoving) EVTSet(EVENT_ETHERNET,at + WORD_CLOCKS);
    _Wake();
}

void ETHStart(uint32_t bus) { if (bus & 3) { e.command = bus & 3;_Wake(); } }

void ETHRefresh(void) { if (e.isCounting) { e.isCounting = false;alto.wake |= 1u << TASK_ETHERNET; } }

uint32_t ETHRead(void) {                                                            // EIDFCT
    const uint16_t w = e.fifo[e.out % FIFO];
    if (HELD() > 0) e.out++;
    if (HELD() < 2 && e.isGone) e.isReceiving = false;
    _Wake();
    return w;
}

uint32_t ETHBus(uint32_t f1) {
    if (f1 == 11) return e.fifo[e.out % FIFO];                                      // EILFCT looks at it, and leaves it
    if (f1 == 12) return 0xFFFF & ~((e.isLate ? 0x20 : 0) | (e.command << 1));      // EPFCT : its state, where 0 is something wrong
    return 0xFFFF;
}

void ETHFunction1(uint32_t f1) {
    if (f1 == 12) _Reset();
    if (f1 == 13) e.isCounting = true;                                              // EWFCT
}

uint32_t ETHFunction2(uint32_t f2,uint32_t bus) {
    uint32_t next = 0;
    switch (f2) {
        case 8:                                                                     // EODFCT
            if (HELD() < FIFO) e.fifo[e.in++ % FIFO] = bus;
            if (HELD() >= FIFO - 1 && e.isSending && !e.isMoving) { e.isMoving = true;EVTSet(EVENT_ETHERNET,alto.now + WORD_CLOCKS); }
            break;
        case 9:                                                                     // EOSFCT
            e.isSending = true;break;
        case 10:                                                                    // ERBFCT
            return e.command << 2;
        case 11:                                                                    // EEFCT
            e.isEnd = true;
            if (e.isSending && !e.isMoving) { e.isMoving = true;EVTSet(EVENT_ETHERNET,alto.now + WORD_CLOCKS); }
            break;
        case 12:                                                                    // EBFCT
            next = (e.isLate || e.command != 0 || (!e.isSending && !e.isReceiving)) ? 4 : 0;break;
        case 13:                                                                    // ECBFCT
            next = (HELD() > 0) ? 4 : 0;break;
        case 14:                                                                    // EISFCT : from the start of the next packet
            if (packetsIn != packetsOut && waiting[packetsOut % PACKETS].at > 0) packetsOut++;
            e.isReceiving = true;e.isGone = false;e.in = e.out = 0;
            if (packetsIn != packetsOut && !e.isMoving) { e.isMoving = true;EVTSet(EVENT_ETHERNET,alto.now + WORD_CLOCKS); }
            break;
    }
    _Wake();                                                                        // (Which ends the one from the refresh task)
    return next;
}
