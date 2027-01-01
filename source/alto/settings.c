// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   The settings, and keeping them in a file on the storage.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is alto.cfg : a line for each, its name and value. A line that isn't known, or a value that
//      can't be, is ignored. It is written when the menu closes, if something was changed. The command
//      line's options are used after it is read. (From the BBC emulator's settings.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "alto_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define DIRECTORY       "/"
#define FILE_NAME       "/alto.cfg"
#else
#define DIRECTORY       "/software/xerox-alto"
#define FILE_NAME       "/software/xerox-alto/alto.cfg"                             // The rest of the card is for other things.
#endif
#define USUAL_DISK      STG_ROMS "xerox-alto/alto.dsk"
#define OLD_DISK        "/software/xerox-alto/alto.dsk"                             // Or here, with the others
#define FILE_SIZE       (1024)                                                      // The most that is read

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "control",0,CONTROLS - 1,MCHGetControl,MCHSetControl },
    { "shown",0,SHOWNS - 1,VIDGetShown,VIDSetShown },
    { "colours",0,COLOURS - 1,VIDGetColours,VIDSetColours },
    { "fast",0,1,DSKGetFast,DSKSetFast },
    { "turbo",0,1,MCHGetTurbo,MCHSetTurbo }
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read the file.
 *
 * @return     false if there is none.
 */
static bool _Read(char *data) {
    const int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    return true;
}

static void _Set(const char *name,int number) {
    for (int i = 0;i < SETTINGS;i++)
        if (strcmp(name,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
}

/**
 * @brief      Only those that say what size the display is to be, as that is chosen before anything else is started.
 */
void SETLoadDisplay(void) {
    char data[FILE_SIZE+1];
    if (!_Read(data)) return;
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *value = strchr(line,' ');
        if (value == NULL) continue;
        *value++ = '\0';
        if (strcmp(line,"shown") == 0) _Set(line,atoi(value));
    }
}

/**
 * @brief      Read the settings, if there are any, and put the disks in : those that they say, or if there is no file the usual one.
 *             The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    bool hasDisk = false;
    static const char *const names[PCK_DRIVES] = { "disk0","disk1" };
    if (_Read(data)) {
        for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
            char *value = strchr(line,' ');
            if (value == NULL) continue;
            *value++ = '\0';
            for (int d = 0;d < PCK_DRIVES;d++) {
                if (strcmp(line,names[d]) != 0) continue;
                const bool ok = PCKInsert(d,(strcmp(value,"-") == 0) ? "" : value);
                if (d == 0) hasDisk = ok;
                if (!ok) LOG("There is no %s",value);
            }
            _Set(line,atoi(value));
        }
    }
    if (!hasDisk && !PCKInsert(0,USUAL_DISK) && !PCKInsert(0,OLD_DISK)) LOG("There is no disk");
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    size += snprintf(data + size,sizeof(data) - size,"disk0 %s\ndisk1 %s\n",PCKWhere(0)[0] ? PCKWhere(0) : "-",PCKWhere(1)[0] ? PCKWhere(1) : "-");
    if (size >= (int)sizeof(data)) return false;
    if (STGIsAvailable()) FSCreateDirectory("/software"),FSCreateDirectory(DIRECTORY); // A new card hasn't got it.
    const int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    const bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
