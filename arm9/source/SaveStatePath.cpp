// Copyright (c) 2026 Steffen Knauth
// StellaDS M3d.1c frontend integration. See LICENSE and Copyright.txt.

#include "savestate.h"

#include <cctype>
#include <climits>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace {
char statePath[PATH_MAX];
}

void SetSaveStateRom(const char *rom)
{
    statePath[0] = '\0';
    const char *separator = std::strrchr(rom, '/');
    const char *name = separator ? separator + 1 : rom;
    const auto nameLength = std::strlen(name);
    if (nameLength < 5 || name[nameLength - 4] != '.' || std::strchr(rom, '\\')) return;

    char cwd[PATH_MAX];
    const char *volume = std::strchr(rom, ':');
    if (volume && (volume == rom || volume[1] != '/' || std::strchr(rom, '/') < volume ||
                   std::strchr(volume + 1, ':'))) return;

    int prefixLength = 0;
    const char *join = "";
    if (!volume) {
        if (!getcwd(cwd, sizeof(cwd))) return;
        if (*rom == '/') {
            // A rooted path without a volume uses the current libfat device.
            const char *currentVolume = std::strchr(cwd, ':');
            if (currentVolume) prefixLength = currentVolume - cwd + 1;
        } else {
            prefixLength = std::strlen(cwd);
            if (prefixLength && cwd[prefixLength - 1] != '/') join = "/";
        }
    }

    const int length = std::snprintf(statePath, sizeof(statePath), "%.*s%s%.*ssav/%s",
                                     prefixLength, prefixLength ? cwd : "", join,
                                     static_cast<int>(name - rom), rom, name);
    if (length < 0 || static_cast<unsigned>(length) >= sizeof(statePath)) {
        statePath[0] = '\0';
        return;
    }
    auto *basename = statePath + length - nameLength;
    for (auto *c = basename; *c; ++c) *c = std::tolower(static_cast<unsigned char>(*c));
    std::memcpy(statePath + length - 3, "sav", 3);
}

const char *SaveStatePath()
{
    return *statePath ? statePath : nullptr;
}

bool SaveStateAvailable(bool load)
{
    if (!SaveStatePath()) return false;
    if (!load) return true;
    struct stat info;
    return stat(statePath, &info) == 0 && S_ISREG(info.st_mode);
}

bool EnsureSaveStateDirectory()
{
    if (!SaveStatePath()) return false;
    auto *separator = std::strrchr(statePath, '/');
    *separator = '\0';
    struct stat info;
    const bool ready = stat(statePath, &info) == 0 ? S_ISDIR(info.st_mode) : mkdir(statePath, 0777) == 0;
    *separator = '/';
    return ready;
}
