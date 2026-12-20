// Copyright (c) 2026 Steffen Knauth
// StellaDS M3d.1a adapter, introduced 2026-12-19. See LICENSE and Copyright.txt.

#include "MacroFrontend.h"
#include "savestate.h"

#include <nds.h>
#include <nds/fifomessages.h>
#include <libmacro/hotkeys.h>
#include <libmacro/menu.h>
#include <libmacro/quit.h>
#include <libmacro/settings.h>

namespace macro_frontend {
namespace {

namespace key = libmacro::key;
static_assert(KEY_A == key::A && KEY_B == key::B && KEY_SELECT == key::Select &&
              KEY_UP == key::Up && KEY_DOWN == key::Down && KEY_L == key::L &&
              KEY_R == key::R && KEY_TOUCH == key::Touch && KEY_LID == key::Lid);

constexpr int SpriteSide = 64;
constexpr int TileSide = 8;
constexpr int TilesPerSprite = (SpriteSide / TileSide) * (SpriteSide / TileSide);
constexpr int Columns = libmacro::PanelWidth / SpriteSide;
constexpr int Rows = libmacro::PanelHeight / SpriteSide;
constexpr int SpriteCount = Columns * Rows;
constexpr int TilesPerPage = SpriteCount * TilesPerSprite;
constexpr int PanelWords = libmacro::PanelWidth * libmacro::PanelHeight / 4;
constexpr int SavedTileWords = 2 * PanelWords;
constexpr int OamWords = 128 * 4;
constexpr int ScanlineDma = 3;
// One VCOUNT tick per DS display frame (about 59.8 Hz), in every guest mode.
constexpr unsigned QuitHoldIntervals = 120;
constexpr std::uint16_t SwapChord = KEY_L | KEY_R | KEY_A;
constexpr u8 LcdcBankE = VRAM_ENABLE | VRAM_E_LCD;
constexpr u16 PanelColors[] = {0, RGB15(3, 5, 9), RGB15(31, 31, 31),
                              RGB15(5, 12, 21), RGB15(17, 18, 19), RGB15(9, 18, 24)};
constexpr unsigned PaletteEntries = sizeof(PanelColors) / sizeof(*PanelColors);
static_assert(libmacro::PanelWidth % SpriteSide == 0 && libmacro::PanelHeight % SpriteSide == 0);
static_assert(2 * TilesPerPage <= 1024 && SavedTileWords * sizeof(u16) <= 64 * 1024);

// The menu is synchronous and nonrecursive. Keep the lease backup in main RAM.
u16 savedTiles[SavedTileWords];
int nextPage = 0;
bool macroMode = false;
bool confirmQuit = false;
bool overlayActive = false;
volatile bool shortcutSuspended = false;
libmacro::Quit quit(key::Quit, key::Lid, QuitHoldIntervals);
std::uint16_t previousKeys = 0;
std::uint16_t blockedKeys = 0;

bool MainOnTop()
{
    return REG_POWERCNT & static_cast<u16>(POWER_SWAP_LCDS);
}

void SetTiaVolume(unsigned volume)
{
    fifoSendValue32(FIFO_USER_01, SOUND_SET_VOLUME | (1 << 16) | volume);
}

class AudioPause {
public:
    AudioPause() : running(REG_IE & IRQ_TIMER2)
    {
        if (running) {
            irqDisable(IRQ_TIMER2);
            SetTiaVolume(0);
        }
    }

    ~AudioPause()
    {
        if (running && !quit.Accepted()) {
            SetTiaVolume(127);
            irqEnable(IRQ_TIMER2);
        }
    }

private:
    const bool running;
};

std::uint32_t Held()
{
    return keysCurrent();
}

void Present(const std::uint8_t *pixels)
{
    auto *dest = static_cast<volatile u16 *>(SPRITE_GFX) + nextPage * PanelWords;
    // Pack the panel into the inactive page in 1D tile order.
    for (int sprite = 0; sprite < SpriteCount; ++sprite) {
        const int spriteX = (sprite % Columns) * SpriteSide;
        const int spriteY = (sprite / Columns) * SpriteSide;
        for (int tile = 0; tile < TilesPerSprite; ++tile) {
            const int x = spriteX + (tile % (SpriteSide / TileSide)) * TileSide;
            const int y = spriteY + (tile / (SpriteSide / TileSide)) * TileSide;
            for (int row = 0; row < TileSide; ++row) {
                const auto *src = pixels + (y + row) * libmacro::PanelWidth + x;
                *dest++ = src[0] | (src[1] << 4) | (src[2] << 8) | (src[3] << 12);
                *dest++ = src[4] | (src[5] << 4) | (src[6] << 8) | (src[7] << 12);
            }
        }
    }
    swiWaitForVBlank();
    auto *oam = reinterpret_cast<volatile u16 *>(OAM);
    for (int sprite = 0; sprite < SpriteCount; ++sprite) {
        oam[sprite * 4 + 2] = ATTR2_PRIORITY(0) | (nextPage * TilesPerPage + sprite * TilesPerSprite);
    }
    if (!(REG_DISPCNT & DISPLAY_SPR_ACTIVE)) {
        if (macroMode && MainOnTop()) lcdMainOnBottom();
        REG_DISPCNT |= DISPLAY_SPR_ACTIVE;
    }
    nextPage ^= 1;
}

const libmacro::MenuUi menuUi{Held, swiWaitForVBlank, Present};

class MainOverlay {
public:
    MainOverlay() : control(REG_DISPCNT), brightness(REG_MASTER_BRIGHT),
                    mainWasOnTop(MainOnTop())
    {
        // Bank E is LCDC at this boundary. Only the screenshot path borrows
        // it, synchronously from the same foreground loop as this menu.
        auto *tiles = static_cast<volatile u16 *>(VRAM_E);
        for (int i = 0; i < SavedTileWords; ++i) savedTiles[i] = tiles[i];
        nextPage = 0;

        swiWaitForVBlank();
        REG_DISPCNT = (control & ~(DISPLAY_SPRITE_ATTR_MASK | DISPLAY_SPR_ACTIVE)) |
                      DISPLAY_SPR_1D_LAYOUT;
        REG_MASTER_BRIGHT = 0;
        auto *oam = reinterpret_cast<volatile u16 *>(OAM);
        for (int i = 0; i < OamWords; ++i) savedOam[i] = oam[i];
        for (int i = 0; i < OamWords; i += 4) oam[i] = ATTR0_DISABLED;
        for (unsigned i = 0; i < PaletteEntries; ++i) {
            savedPalette[i] = SPRITE_PALETTE[i];
            SPRITE_PALETTE[i] = PanelColors[i];
        }
        for (int sprite = 0; sprite < SpriteCount; ++sprite) {
            const int x = (256 - libmacro::PanelWidth) / 2 + (sprite % Columns) * SpriteSide;
            const int y = (192 - libmacro::PanelHeight) / 2 + (sprite / Columns) * SpriteSide;
            oam[sprite * 4] = ATTR0_SQUARE | ATTR0_COLOR_16 | y;
            oam[sprite * 4 + 1] = ATTR1_SIZE_64 | x;
        }
        vramSetBankE(VRAM_E_MAIN_SPRITE);
        overlayActive = true;
    }

    ~MainOverlay()
    {
        swiWaitForVBlank();
        REG_DISPCNT &= ~DISPLAY_SPR_ACTIVE;
        if (macroMode && mainWasOnTop) lcdMainOnTop();
        vramSetBankE(VRAM_E_LCD);
        auto *tiles = static_cast<volatile u16 *>(VRAM_E);
        for (int i = 0; i < SavedTileWords; ++i) tiles[i] = savedTiles[i];

        swiWaitForVBlank();
        auto *oam = reinterpret_cast<volatile u16 *>(OAM);
        for (int i = 0; i < OamWords; ++i) oam[i] = savedOam[i];
        for (unsigned i = 0; i < PaletteEntries; ++i) SPRITE_PALETTE[i] = savedPalette[i];
        REG_MASTER_BRIGHT = brightness;
        REG_DISPCNT = control;
        overlayActive = false;
    }

private:
    const u32 control;
    const u16 brightness;
    const bool mainWasOnTop;
    u16 savedOam[OamWords];
    u16 savedPalette[PaletteEntries];
};

bool CanLeaseOverlay()
{
    // TIA can leave an asynchronous scanline copy in flight after update().
    while (dmaBusy(ScanlineDma) || (REG_DISPCAPCNT & DCAP_ENABLE)) swiWaitForVBlank();
    return VRAM_E_CR == LcdcBankE;
}

bool QuitDialog(const char *title, const char *detail, bool confirmation)
{
    if (overlayActive) return libmacro::RunDialog(menuUi, title, detail, confirmation);
    if (!CanLeaseOverlay()) return false;
    const MainOverlay overlay;
    return libmacro::RunDialog(menuUi, title, detail, confirmation);
}

void RequestPausedQuit()
{
    // The foreground is stopped and the caller owns the audio pause.
    quit.Request(confirmQuit, {
        nullptr,
        [](void *) { return true; },
        [](void *, bool) {},
        [] { return QuitDialog("QUIT STELLADS?", "", true); },
        // Native periodic writes and cleanup retain ownership of persistence.
        [](void *) -> const char * { return SaveKeyBusy() ? "RESUME AND TRY AGAIN" : nullptr; },
        [](const char *detail) { QuitDialog("SAVEKEY BUSY", detail, false); },
    });
}

void BlockHeldInput()
{
    previousKeys = keysCurrent();
    blockedKeys |= previousKeys;
}

// Keep the OAM backup frame out of the FAT lookup and native action call paths.
[[gnu::noinline]] libmacro::Action SelectQuickMenuAction(libmacro::MenuActions actions)
{
    using libmacro::Action;
    const MainOverlay overlay;
    auto selected = Action::Resume;
    for (;;) {
        selected = libmacro::RunQuickMenu(menuUi, actions, selected);
        if (selected == Action::Quit) {
            RequestPausedQuit();
            if (!quit.Accepted()) continue;
        }
        if (selected == Action::Reset &&
            !libmacro::RunDialog(menuUi, "RESET ATARI?", "", true, "A: RESET    B: CANCEL")) continue;
        return selected;
    }
}

[[gnu::noinline]] bool RunQuickMenu()
{
    const SuspendQuitShortcut suspended;
    if (!CanLeaseOverlay()) return false;

    const AudioPause pause;
    using libmacro::Action;
    using libmacro::ActionBit;
    constexpr unsigned always = ActionBit(Action::Resume) | ActionBit(Action::Reset) |
                                ActionBit(Action::EmulatorMenu) | ActionBit(Action::Quit);
    constexpr unsigned supported = always | ActionBit(Action::SaveState) | ActionBit(Action::LoadState);
    unsigned available = always;
    if (!SaveKeyBusy()) {
        if (SaveStateAvailable(false)) available |= ActionBit(Action::SaveState);
        if (SaveStateAvailable(true)) available |= ActionBit(Action::LoadState);
    }

    // The selector returns after restoring the overlay. Keep audio paused for native actions.
    switch (SelectQuickMenuAction({supported, available})) {
    case Action::SaveState: SaveState(); break;
    case Action::LoadState: LoadState(); break;
    case Action::Reset: PressConsoleReset(); break;
    case Action::EmulatorMenu:
        ShowNativeControlPanel();
        if (!MainOnTop()) {
            swiWaitForVBlank();
            lcdMainOnTop();
        }
        break;
    default: break;
    }
    return true;
}

}

void LoadPreferences()
{
    const auto preferences = libmacro::LoadPreferences();
    macroMode = preferences.macroMode;
    confirmQuit = preferences.confirmQuit;
    if (macroMode) powerOff(PM_BACKLIGHT_TOP);
}

void ShowGame()
{
    if (macroMode && MainOnTop()) {
        swiWaitForVBlank();
        lcdMainOnBottom();
    }
}

void ShowControls()
{
    if (macroMode && !MainOnTop()) {
        swiWaitForVBlank();
        lcdMainOnTop();
    }
}

void NativeSwapScreens()
{
    if (!macroMode) lcdSwap();
}

SuspendQuitShortcut::SuspendQuitShortcut() : alreadySuspended(shortcutSuspended)
{
    shortcutSuspended = true;
}

SuspendQuitShortcut::~SuspendQuitShortcut()
{
    if (!alreadySuspended) {
        quit.ResetShortcut(keysCurrent());
        shortcutSuspended = false;
    }
}

void SampleQuitShortcut()
{
    if (!shortcutSuspended) quit.Sample(keysCurrent());
}

bool RequestQuit()
{
    const SuspendQuitShortcut suspended;
    const AudioPause pause;
    RequestPausedQuit();
    BlockHeldInput();
    return quit.Accepted();
}

bool QuitAccepted()
{
    return quit.Accepted();
}

std::uint16_t ReadStartupInput()
{
    const auto raw = keysCurrent();
    blockedKeys &= raw;
    if (quit.Pending()) {
        RequestQuit();
        return 0;
    }
    return quit.Filter(raw) & ~blockedKeys;
}

bool HandleGameplayInput(std::uint16_t &keys)
{
    const auto raw = keys;
    const auto pressed = raw & ~previousKeys;
    previousKeys = raw;
    blockedKeys &= raw;
    keys = quit.Filter(raw);
    if (quit.Pending()) {
        RequestQuit();
        keys = 0;
        return true;
    }
    if (macroMode && !MainOnTop()) blockedKeys |= raw & KEY_TOUCH;
    if (!(blockedKeys & key::QuickMenu) && key::QuickMenuPressed(keys, pressed)) {
        blockedKeys |= raw;
        if (RunQuickMenu()) {
            // Rendering restoration waits for VBlank after libmacro's release
            // gate. Suppress any new input that arrived during that interval.
            BlockHeldInput();
            keys = 0;
            return true;
        }
    }
    // Some native controllers consume the shoulder keys before StellaDS
    // reaches its LCD Swap handler. In Macro this chord also provides access
    // to the touch panel, so handle its physical edge before that mapping.
    if (macroMode && !(blockedKeys & SwapChord) &&
        (keys & SwapChord) == SwapChord && (pressed & SwapChord)) {
        swiWaitForVBlank();
        // Include touch that became active while waiting for the route change.
        blockedKeys |= (raw | keysCurrent()) & KEY_TOUCH;
        lcdSwap();
    }
    keys &= ~blockedKeys;
    return false;
}

}
