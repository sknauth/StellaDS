// Copyright (c) 2026 Steffen Knauth
// StellaDS M3d.1a adapter, introduced 2026-12-19. See LICENSE and Copyright.txt.

#ifndef STELLADS_MACRO_FRONTEND_H
#define STELLADS_MACRO_FRONTEND_H

#include <cstdint>

namespace macro_frontend {

void LoadPreferences();
void ShowGame();
void ShowControls();
void NativeSwapScreens();
void SampleQuitShortcut();
std::uint16_t ReadStartupInput();
bool RequestQuit();
bool QuitAccepted();

// Provided by the native frontend. Query the existing SaveKey busy state.
bool SaveKeyBusy();
void PressConsoleReset();
void ShowNativeControlPanel();

// Native blocking submenus own input until they return to a quit dispatch point.
class SuspendQuitShortcut {
public:
    SuspendQuitShortcut();
    ~SuspendQuitShortcut();
    SuspendQuitShortcut(const SuspendQuitShortcut &) = delete;
    SuspendQuitShortcut &operator=(const SuspendQuitShortcut &) = delete;

private:
    const bool alreadySuspended;
};

// Called before controller mapping. True means the foreground loop handled
// a modal or quit request and should skip native input for this iteration.
bool HandleGameplayInput(std::uint16_t &keys);

}

#endif
