// Modified by Steffen Knauth on 2026-12-20 for M3d.1c native actions.
#ifndef __SAVESTATE_H
#define __SAVESTATE_H

void SetSaveStateRom(const char *rom);
const char *SaveStatePath();
bool SaveStateAvailable(bool load);
bool EnsureSaveStateDirectory();
void SaveState();
void LoadState();
void dsSaveStateHandler();

#endif
