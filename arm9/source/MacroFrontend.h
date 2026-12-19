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

// Called before the native controller mapping. True means a menu session ran
// and the foreground loop should rebase its frame pacing before continuing.
bool HandleGameplayInput(std::uint16_t &keys);

}

#endif
