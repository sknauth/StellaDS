// Copyright (c) 2026 Steffen Knauth
// StellaDS M3d.1c frontend integration. See LICENSE and Copyright.txt.

#include "savestate.h"

#include <cctype>
#include <climits>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

namespace {
char statePath[PATH_MAX];

enum class DirectoryStatus { Unavailable, Directory, Other };

// Keep stat's result buffer off the stack while libfat creates a directory.
[[gnu::noinline]] DirectoryStatus GetSaveDirectoryStatus()
{
    struct stat info;
    if (stat(statePath, &info) != 0) return DirectoryStatus::Unavailable;
    return S_ISDIR(info.st_mode) ? DirectoryStatus::Directory : DirectoryStatus::Other;
}
}

void SetSaveStateRom(const char *rom)
{
    statePath[0] = '\0';
    if (std::strlen(rom) >= sizeof(statePath)) return;
    const char *separator = std::strrchr(rom, '/');
    const char *name = separator ? separator + 1 : rom;
    const auto nameLength = std::strlen(name);
    if (nameLength < 5 || name[nameLength - 4] != '.' || std::strchr(rom, '\\')) return;

    char cwd[PATH_MAX];
    const char *volume = std::strchr(rom, ':');
    if (volume && (volume == rom || volume[1] != '/' || std::strchr(rom, '/') < volume ||
                   std::strchr(volume + 1, ':'))) return;

    std::size_t prefixLength = 0;
    bool addSeparator = false;
    if (!volume) {
        if (!getcwd(cwd, sizeof(cwd))) return;
        if (*rom == '/') {
            // A rooted path without a volume uses the current libfat device.
            const char *currentVolume = std::strchr(cwd, ':');
            if (currentVolume) prefixLength = currentVolume - cwd + 1;
        } else {
            prefixLength = std::strlen(cwd);
            addSeparator = prefixLength && cwd[prefixLength - 1] != '/';
        }
    }

    constexpr char SaveDirectory[] = "sav/";
    constexpr std::size_t SaveDirectoryLength = sizeof(SaveDirectory) - 1;
    const auto directoryLength = static_cast<std::size_t>(name - rom);
    const auto length = prefixLength + addSeparator + directoryLength + SaveDirectoryLength + nameLength;
    if (length >= sizeof(statePath)) return;

    auto *out = statePath;
    if (prefixLength) std::memcpy(out, cwd, prefixLength);
    out += prefixLength;
    if (addSeparator) *out++ = '/';
    std::memcpy(out, rom, directoryLength);
    out += directoryLength;
    std::memcpy(out, SaveDirectory, SaveDirectoryLength);
    out += SaveDirectoryLength;
    for (std::size_t i = 0; i < nameLength - 3; ++i) {
        *out++ = std::tolower(static_cast<unsigned char>(name[i]));
    }
    std::memcpy(out, "sav", sizeof("sav"));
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
    const auto status = GetSaveDirectoryStatus();
    const bool ready = status == DirectoryStatus::Directory ||
        (status == DirectoryStatus::Unavailable && mkdir(statePath, 0777) == 0);
    *separator = '/';
    return ready;
}
