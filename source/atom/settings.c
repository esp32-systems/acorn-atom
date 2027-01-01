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
//      The file is atom.cfg : a line for each, its name and value. A line that isn't known, or a value that
//      can't be, is ignored. It is written when the menu closes, if something was changed. The command
//      line's options are used after it is read. (From the Spectrum Next emulator's next_settings.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "input.h"
#include "atom_machine.h"
#include "sound_module.h"
#include "display_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define DIRECTORY       "/"
#define FILE_NAME       "/atom.cfg"
#else
#define DIRECTORY       "/software/" ATM_NAME
#define FILE_NAME       "/software/" ATM_NAME "/atom.cfg"                           // The rest of the card is for other things.
#endif
#define FILE_SIZE       (1024)                                                      // The most that is read
#define USUAL_VOLUME    (70)

static int volume = USUAL_VOLUME;

int SETGetVolume(void) { return volume; }
void SETSetVolume(int percent) { volume = percent;SNDSetVolume(percent); }

static int _GetFast(void) { return TAPIsFast(); }
static void _SetFast(int on) { TAPSetFast(on != 0); }
static int _GetTurbo(void) { return ATMGetTurbo(); }
static void _SetTurbo(int on) { ATMSetTurbo(on != 0); }
static int _GetColour(void) { return ATMGetColour(); }
static void _SetColour(int on) { ATMSetColour(on != 0); }
static int _GetPack(void) { return MEMGetDisks(); }
static void _SetPack(int on) { MEMSetDisks(on != 0); }

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "ram",0,ATM_RAMS - 1,MEMGetSize,MEMSetSize },                                 // In atom_machine.h's order
    { "diskpack",0,1,_GetPack,_SetPack },
    { "colour",0,1,_GetColour,_SetColour },
    { "joystick",0,99,KEYGetLayout,KEYSetLayout },
    { "turbo",0,1,_GetTurbo,_SetTurbo },
    { "fasttape",0,1,_GetFast,_SetFast },
    { "volume",0,100,SETGetVolume,SETSetVolume }
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read the settings, if there are any. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *value = strchr(line,' ');
        if (value == NULL) continue;
        *value++ = '\0';
        const int number = atoi(value);
        const int drive = line[5] - '0';
        if (strncmp(line,"drive",5) == 0 && drive >= 0 && drive < ATM_DRIVES && !DSKInsert(drive,value)) LOG("There is no %s",value);
        if (strcmp(line,"tape") == 0 && !TAPInsert(value)) LOG("There is no %s",value);
        if (strcmp(line,"rom") == 0 && !MEMSetUtility(value)) LOG("There is no %s",value);
        for (int i = 0;i < SETTINGS;i++)
            if (strcmp(line,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
    }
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
    for (int i = 0;i < ATM_DRIVES;i++)
        if (DSKWhere(i)[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"drive%d %s\n",i,DSKWhere(i));
    if (TAPWhere()[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"tape %s\n",TAPWhere());
    if (MEMGetUtility()[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"rom %s\n",MEMGetUtility());
    if (size >= (int)sizeof(data)) return false;
    if (STGIsAvailable()) FSCreateDirectory("/software"),FSCreateDirectory(DIRECTORY); // A new card hasn't got it.
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
