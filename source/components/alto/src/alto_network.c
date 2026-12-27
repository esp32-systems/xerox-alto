// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      alto_network.c
//      Purpose :   The other machine on the net : it knows what the time is
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      An Alto had no clock that ran when it was off, and asked the net as it started. So something here answers, on the PC. The
//      board doesn't know the time, and there nobody does : the operating system asks for it to be typed, or goes on without.
//
//      A packet is : to and from (a byte each), 1000 for a Pup, its length in bytes, its type, two words to identify it, where to
//      (net and host, and two words of socket), where from, what it says, and a sum.
//

#include <time.h>
#include "common_module.h"
#include "alto_module.h"

#define MY_HOST             (1)
#define PUP                 (01000)
#define MISCELLANEOUS       (4)                                                     // The socket that answers questions
#define TIME_REQUEST        (0206)                                                  // The Alto's form of it
#define TIME_REPLY          (0207)
#define FROM_1901           (2177452800u)                                           // To 1970, in seconds
#define KNOWN               (1700000000)                                            // Before this, it is from when the board was started

static uint32_t _Now(void) {                                                        // Here, with summer time in it
    const time_t now = time(NULL);
    if (now < KNOWN) return 0;
    const struct tm local = *localtime(&now),*gmt = gmtime(&now);
    int days = local.tm_yday - gmt->tm_yday;
    if (days > 1) days = -1;
    if (days < -1) days = 1;
    return (uint32_t)now + FROM_1901 + days * 86400 + (local.tm_hour - gmt->tm_hour) * 3600 + (local.tm_min - gmt->tm_min) * 60;
}

/**
 * @brief      The machine has sent this.
 */
void NETSend(const uint16_t *words,int count) {
    const int host = words[0] >> 8;
    if (count < 13 || words[1] != PUP || (host != 0 && host != MY_HOST)) return;
    if ((words[3] & 0xFF) != TIME_REQUEST || words[7] != 0 || words[8] != MISCELLANEOUS) return;
    const uint32_t now = _Now();
    if (now == 0) return;
    const uint16_t reply[18] = {
        (words[0] << 8) | MY_HOST,PUP,22 + 10,TIME_REPLY,words[4],words[5],words[9],words[10],words[11],
        (words[9] & 0xFF00) | MY_HOST,0,MISCELLANEOUS,
        now >> 16,now & 0xFFFF,0,367,367,                                           // The time, that it is from Greenwich, and never summer
        0xFFFF                                                                      // There is no sum
    };
    ETHReceive(reply,18);
}
