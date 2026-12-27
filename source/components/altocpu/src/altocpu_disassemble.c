// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      altocpu_disassemble.c
//      Purpose :   Disassembling the microcode, and the Nova's instructions
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Every number is octal. A microinstruction is written nearly as Xerox did, but that the ones that load something are first :
//      l_t_mar_r06+skip :021. What F1 and F2 mean depends on the task, which has to be said.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "altocpu_local.h"

static const char *const f1Emulator[8] = { "swmode","wrtram","rdram","rmr_","f1=14","esrb_","rsnf","startf" };
static const char *const f2Emulator[8] = { "busodd","magic","dns_","acdest","ir_","idisp","acsource","f2=17" };
static const char *const f1Disk[8] = { "f1=10","strobe","kstat_","increcno","clrstat","kcomm_","kadr_","kdata_" };
static const char *const f2Disk[8] = { "init","rwc","recno","xfrdat","swrnrdy","nfer","strobon","f2=17" };
static const char *const f1Ethernet[8] = { "f1=10","f1=11","f1=12","eilfct","epfct","ewfct","f1=16","f1=17" };
static const char *const f2Ethernet[8] = { "eodfct","eosfct","erbfct","eefct","ebfct","ecbfct","eisfct","f2=17" };
static const char *const f1Other[8] = { "f1=10","f1=11","f1=12","f1=13","f1=14","f1=15","f1=16","f1=17" };
static const char *const f2Word[8] = { "ddr_","f2=11","f2=12","f2=13","f2=14","f2=15","f2=16","f2=17" };
static const char *const f2Cursor[8] = { "xpreg_","csr_","f2=12","f2=13","f2=14","f2=15","f2=16","f2=17" };
static const char *const f2Line[8] = { "evenfield","setmode","f2=12","f2=13","f2=14","f2=15","f2=16","f2=17" };

static const char *_F1(uint32_t f,uint32_t task) {
    static const char *const names[8] = { "","","task","block","lsh1","rsh1","lcy8","" };
    if (f < 8) return names[f];
    return ((task == TASK_EMULATOR) ? f1Emulator : (task == TASK_SECTOR || task == TASK_DISK) ? f1Disk : (task == TASK_ETHERNET) ? f1Ethernet : f1Other)[f - 8];
}
static const char *_F2(uint32_t f,uint32_t task) {
    static const char *const names[8] = { "","bus=0","sh<0","sh=0","bus","alucy","","" };
    if (f < 8) return names[f];
    switch (task) {
        case TASK_EMULATOR:     return f2Emulator[f - 8];
        case TASK_SECTOR:
        case TASK_DISK:         return f2Disk[f - 8];
        case TASK_ETHERNET:     return f2Ethernet[f - 8];
        case TASK_WORD:         return f2Word[f - 8];
        case TASK_CURSOR:       return f2Cursor[f - 8];
    }
    return f2Line[f - 8];
}

void ALTODisassemble(uint32_t address,uint32_t task,char *text) {
    const uint32_t w = alto.words[address],r = w >> 27,aluf = (w >> 23) & 15,bs = (w >> 20) & 7,f1 = (w >> 16) & 15,f2 = (w >> 12) & 15;
    const bool isConstant = f1 == 7 || f2 == 7,isAcross = ((0x1C64 >> aluf) & 1) != 0;// (T is loaded from the ALU)
    const uint16_t constant = alto.constants[(r << 3) | bs];
    char bus[24] = "",after[48] = "";
    bool isShown = (w & 0xC00) != 0 || f1 == 1;                                     // Is what the ALU does used ?
    switch (bs) {
        case 0: snprintf(bus,sizeof(bus),"r%02o",(unsigned)r);break;
        case 1: strcpy(bus,"0");break;
        case 2: strcpy(bus,"-1");break;
        case 3: if (task == TASK_EMULATOR) snprintf(bus,sizeof(bus),r ? "s%02o" : "m",(unsigned)r); else strcpy(bus,(task == TASK_ETHERNET) ? "-1" : "kstat");
                break;
        case 4: strcpy(bus,(task == TASK_EMULATOR) ? "?" : (task == TASK_ETHERNET) ? "eidfct" : "kdata");break;
        case 5: strcpy(bus,"md");break;
        case 6: strcpy(bus,"mouse");break;
        case 7: strcpy(bus,"disp");break;
    }
    if (isConstant) snprintf(bus,sizeof(bus),"%o",constant);
    else if (bs > 4 && constant != 0xFFFF) snprintf(bus + strlen(bus),sizeof(bus) - strlen(bus),".%o",constant);
    static const char *const alu[16] = { "%s","t","%s or t","%s and t","%s xor t","%s+1","%s-1","%s+t","%s-t","%s-t-1","%s+t+1","%s+skip","%s and t","%s and not t","%s","%s" };
    text[0] = '\0';
    #define ADD(s) strcat(text,s)
    if (!isConstant && (bs == 1 || (bs == 4 && task == TASK_EMULATOR))) {
        static const char *const shifts[8] = { "l","l","l","l","l lsh 1","l rsh 1","l lcy 8","l" };
        sprintf(text,(bs == 1) ? "r%02o_%s" : "s%02o_m",(unsigned)r,shifts[(f1 < 8) ? f1 : 0]);
        if (isShown) ADD(", ");
    }
    if (f2 == 6 && f1 != 1) { ADD("md_");ADD(bus);if (isShown) ADD(", "); }
    if (f1 >= 8 && _F1(f1,task)[strlen(_F1(f1,task)) - 1] == '_') { ADD(_F1(f1,task));ADD(bus);if (isShown) ADD(", "); }
    if (f2 >= 8 && f2 != 10 && _F2(f2,task)[strlen(_F2(f2,task)) - 1] == '_') { ADD(_F2(f2,task));ADD(bus);if (isShown) ADD(", "); }
    if ((w & 0x800) && !isAcross) { ADD("t_");if (aluf != 0) { ADD(bus);ADD((w & 0x400) || f1 == 1 ? ", " : "");isShown = (w & 0x400) || f1 == 1; } }
    if (w & 0x400) ADD("l_");
    if ((w & 0x800) && isAcross) ADD("t_");
    if (f1 == 1) ADD((f2 == 6) ? "xmar_" : "mar_");
    if (isShown) sprintf(text + strlen(text),alu[aluf],bus);
    if (text[0] == '\0' && (f2 == 1 || f2 == 4 || f2 >= 8)) ADD(bus);
    const char *a = (bs == 1 && f1 >= 4 && f1 < 7) ? "" : _F1(f1,task),*b = _F2(f2,task);
    if (a[0] != '\0' && a[strlen(a) - 1] != '_') { strcat(after,", ");strcat(after,a); }
    if (b[0] != '\0' && (b[strlen(b) - 1] != '_' || f2 == 10)) { strcat(after,", ");strcat(after,b); }
    ADD((text[0] == '\0' && after[0] != '\0') ? after + 2 : after);
    sprintf(text + strlen(text),"%s:%04o",text[0] ? " " : "",(unsigned)(w & 0x3FF));
}

void NOVADisassemble(uint16_t address,uint16_t w,char *text) {
    static const char *const functions[8] = { "com","neg","mov","inc","adc","sub","add","and" },*const skips[8] = { "","skp","szc","snc","szr","snr","sez","sbn" };
    static const char *const others[] = { "dir","eir","bri","rclk","sio","blt","blks","sit","jmpram","rdram","wrtram","dirs","vers","dread","dwrite","dexch",
        "mul","div","diog1","diog2","bitblt","xmlda","xmsta" };
    const unsigned a = (w >> 13) & 3,d = (w >> 11) & 3,x = (w >> 8) & 3;
    if (w & 0x8000) {
        const unsigned c = (w >> 4) & 3,s = (w >> 6) & 3;
        char *to = text + sprintf(text,"%s",functions[(w >> 8) & 7]);
        if (c != 0) *to++ = " zoc"[c];
        if (s != 0) *to++ = " lrs"[s];
        if (w & 8) *to++ = '#';
        to += sprintf(to," %u,%u",a,d);
        if (w & 7) sprintf(to,",%s",skips[w & 7]);
        return;
    }
    char where[24];
    const int offset = (int8_t)w;
    const char *at = (w & 0x400) ? "@" : "";
    if (x == 0) sprintf(where,"%s%o",at,w & 0xFF);
    else if (x == 1) sprintf(where,"%s%o",at,(address + offset) & 0xFFFF);
    else sprintf(where,"%s%s%o,%u",at,(offset < 0) ? "-" : "",(unsigned)abs(offset),x);
    if (a == 0) { static const char *const names[4] = { "jmp","jsr","isz","dsz" };sprintf(text,"%s %s",names[d],where);return; }
    if (a < 3) { sprintf(text,"%s %u,%s",(a == 1) ? "lda" : "sta",d,where);return; }
    const unsigned kind = (w >> 8) & 31,n = w & 0xFF;
    if (kind == 0) sprintf(text,"cycle %o",n & 15);
    else if (kind == 2 && n < sizeof(others) / sizeof(others[0])) strcpy(text,others[n]);
    else if (kind == 9) sprintf(text,"jsrii %o",(address + offset) & 0xFFFF);
    else if (kind == 10) sprintf(text,"jsris %s%o,2",(offset < 0) ? "-" : "",(unsigned)abs(offset));
    else if (kind == 14) sprintf(text,"convert %o",n);
    else sprintf(text,"trap %o,%o",kind,n);
}
