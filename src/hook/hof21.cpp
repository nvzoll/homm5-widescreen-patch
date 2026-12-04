#include "hof_engine.h"
#include "hooks.h"
#include "own_pak.h"

#include <array>
#include <cstdint>

namespace hof_engine {

namespace {

#include "hof21_edits.inc"

constexpr uint32_t TIMESTAMP = 0x6847E484;
constexpr uint32_t SIZE_OF_IMAGE = 0xF62000;

constexpr WindowAddresses WINDOW = {.presentParamsWindowed = 0x1134CF8, .mainHwnd = 0x1135010};

constexpr EngineAddresses ENGINE = {
    .screenW = 0x10D4E2C,
    .screenH = 0x10D4E30,
    .virtualW = 0x10D4E24,
    .virtualH = 0x10D4E28,
    .perspectiveFromSize = 0x9FFFA0,
    .arenaOfHolder = 0x7D65B0,
    .screens = {.interfaceList = 0x114AB38, .objectBaseType = 0x10E90A8, .baseScreenType = 0x10EC25C, .windowScreenVtable = 0x10357CC,
                .windowScreenSubVtable = 0x1035804, .afterPlaceWindow = 0xE47880, .afterPlaceScreen = 0xE7D750, .runtimeDll = "VCRUNTIME140.dll"},
};

constexpr uintptr_t SET_WINDOW_POS_CALL = 0x629041;
constexpr IndirectCallBytes SET_WINDOW_POS_CALL_ORIGINAL = {0xFF, 0x15, 0x00, 0x53, 0xF8, 0x00};  // call [SetWindowPos]

constexpr std::array<uintptr_t, 2> CURSOR_GET_WINDOW_RECT_CALLS = {0x7279F3, 0x727ADD};
constexpr IndirectCallBytes GET_WINDOW_RECT_CALL_ORIGINAL = {0xFF, 0x15, 0xFC, 0x52, 0xF8, 0x00};  // call [GetWindowRect]

constexpr uintptr_t SCREEN_SIZE_SETTER = 0xE500D0;
constexpr std::array<uint8_t, 37> SCREEN_SIZE_SETTER_ORIGINAL = {
    0x66, 0x0F, 0x6E, 0x44, 0x24, 0x04,        // movd xmm0, [esp+4]
    0x0F, 0x5B, 0xC0,                          // cvtdq2ps xmm0, xmm0
    0xF3, 0x0F, 0x11, 0x05, 0x2C, 0x4E, 0x0D, 0x01,  // movss [screen_w], xmm0
    0x66, 0x0F, 0x6E, 0x44, 0x24, 0x08,        // movd xmm0, [esp+8]
    0x0F, 0x5B, 0xC0,                          // cvtdq2ps xmm0, xmm0
    0xF3, 0x0F, 0x11, 0x05, 0x30, 0x4E, 0x0D, 0x01,  // movss [screen_h], xmm0
    0xC2, 0x08, 0x00,                          // ret 8
};
constexpr std::array<size_t, 2> SCREEN_SIZE_SETTER_ABS = {13, 30};

constexpr uintptr_t SPELLBOOK_PERSPECTIVE_CALL = 0x7F108C;
constexpr std::array<uint8_t, 5> SPELLBOOK_PERSPECTIVE_CALL_ORIGINAL = {0xE8, 0x0F, 0xEF, 0x20, 0x00};

constexpr uintptr_t SPELL_RECT_CURSOR_X = 0x7F1B4F;
constexpr std::array<uint8_t, 6> SPELL_RECT_CURSOR_X_ORIGINAL = {0xF3, 0x0F, 0x10, 0x09, 0x03, 0xF7};
constexpr uintptr_t SPELL_RECT_CURSOR_Y = 0x7F1B74;
constexpr std::array<uint8_t, 5> SPELL_RECT_CURSOR_Y_ORIGINAL = {0xF3, 0x0F, 0x10, 0x49, 0x04};

constexpr uintptr_t TOWN_CAMERA_PARAMS_SITE = 0x7D635A;
constexpr std::array<uint8_t, 6> TOWN_CAMERA_PARAMS_SITE_ORIGINAL = {0x8B, 0x07, 0x8D, 0x4C, 0x24, 0x0C};

constexpr uintptr_t PUZZLE_MAP_CAMERA_SITE = 0x7ADBB2;
constexpr std::array<uint8_t, 6> PUZZLE_MAP_CAMERA_SITE_ORIGINAL = {0xF3, 0x0F, 0x7E, 0x44, 0x24, 0x14};

constexpr uintptr_t ROOT_RECT_SITE = 0xE7F6B2;
constexpr std::array<uint8_t, 32> ROOT_RECT_ORIGINAL = {
    0xC7, 0x44, 0x24, 0x0C, 0x00, 0x00, 0x00, 0x00,  // left = 0
    0xC7, 0x44, 0x24, 0x14, 0x00, 0x00, 0x80, 0x44,  // right = 1024
    0xC7, 0x44, 0x24, 0x10, 0x00, 0x00, 0x00, 0x00,  // top = 0
    0xC7, 0x44, 0x24, 0x18, 0x00, 0x00, 0x40, 0x44,  // bottom = 768
};

constexpr std::array<uintptr_t, 2> FADE_CALLS = {0x60C598, 0x60CB9E};
constexpr std::array<std::array<uint8_t, 5>, 2> FADE_CALLS_ORIGINAL = {{
    {0xE8, 0xE3, 0x11, 0x00, 0x00},
    {0xE8, 0x2D, 0x0C, 0x00, 0x00},
}};

constexpr VfsFactorySite VFS_FACTORY = {0x6ED274, {0xE8, 0x47, 0x06, 0x30, 0x00}, 0x9ED8C0, false, 0x9EE3D0, "dataa1"};

__declspec(naked) void PuzzleMapCameraStub() {
    __asm {
        push eax
        lea eax, [esp + 0x28]
        push eax
        call WidenPuzzleMapDistanceLikeBase16
        pop eax
        movq xmm0, qword ptr [esp + 0x18]
        ret
    }
}

__declspec(naked) void TownCameraParamsStub() {
    __asm {
        lea eax, [esp + 0x20]
        push eax
        push ebx
        call WidenTownCameraFov
        mov eax, dword ptr [edi]
        lea ecx, [esp + 0x10]
        ret
    }
}

__declspec(naked) void SpellRectCursorXStub() {
    __asm {
        add esi, edi
        movss xmm1, dword ptr [ecx]
        subss xmm1, dword ptr [g_designOriginX]
        ret
    }
}

__declspec(naked) void SpellRectCursorYStub() {
    __asm {
        movss xmm1, dword ptr [ecx + 4]
        subss xmm1, dword ptr [g_designOriginY]
        ret
    }
}

// In: edi = window, rect {left, top, right, bottom} at the site's esp+0xc. The next instruction
// is a virtual call through eax with ecx = this.
__declspec(naked) void PlaceRootRectStub() {
    __asm {
        push eax
        push ecx
        lea eax, [esp + 0x18]
        push eax
        push edi
        call PlaceRootRect
        add esp, 8
        pop ecx
        pop eax
        ret
    }
}

}  // namespace

}  // namespace hof_engine

bool InstallHof21(const Image& image, const Options& options, std::string& log) {
    using namespace hof_engine;

    if (!image.IsBuild(TIMESTAMP, SIZE_OF_IMAGE)) {
        return false;
    }

    log += "Heroes V: Hammers of Fate 2.1 (";
    log += image.store();
    log += ")\r\n";

    BindEngine(image, ENGINE);
    BindWindow(image, WINDOW);

    const bool frame = InstallWindowFrame(image, SET_WINDOW_POS_CALL, SET_WINDOW_POS_CALL_ORIGINAL, log);
    InstallCursorFix(image, frame, CURSOR_GET_WINDOW_RECT_CALLS, GET_WINDOW_RECT_CALL_ORIGINAL, log);

    const bool pak = InstallOwnPak(image, VFS_FACTORY, log);
    const bool widescreen = pak && image.Matches(SCREEN_SIZE_SETTER, SCREEN_SIZE_SETTER_ORIGINAL, SCREEN_SIZE_SETTER_ABS) &&
                            image.MatchesAll(WIDESCREEN_EDITS) && image.Matches(ROOT_RECT_SITE, ROOT_RECT_ORIGINAL) &&
                            image.MatchesAll(MINIMAP_EDITS) && image.Matches(SPELLBOOK_PERSPECTIVE_CALL, SPELLBOOK_PERSPECTIVE_CALL_ORIGINAL) &&
                            image.Matches(SPELL_RECT_CURSOR_X, SPELL_RECT_CURSOR_X_ORIGINAL) &&
                            image.Matches(SPELL_RECT_CURSOR_Y, SPELL_RECT_CURSOR_Y_ORIGINAL) &&
                            image.Matches(TOWN_CAMERA_PARAMS_SITE, TOWN_CAMERA_PARAMS_SITE_ORIGINAL) &&
                            image.Matches(PUZZLE_MAP_CAMERA_SITE, PUZZLE_MAP_CAMERA_SITE_ORIGINAL);
    if (widescreen) {
        image.WriteJump(SCREEN_SIZE_SETTER, reinterpret_cast<const void*>(&SetScreenSize));
        image.ApplyAll(WIDESCREEN_EDITS);
        image.WriteCall(ROOT_RECT_SITE, reinterpret_cast<const void*>(&PlaceRootRectStub), ROOT_RECT_ORIGINAL.size());
        image.ApplyAll(MINIMAP_EDITS);
        image.WriteCall(SPELLBOOK_PERSPECTIVE_CALL, reinterpret_cast<const void*>(&SpellBookPerspective),
                        SPELLBOOK_PERSPECTIVE_CALL_ORIGINAL.size());
        image.WriteCall(SPELL_RECT_CURSOR_X, reinterpret_cast<const void*>(&SpellRectCursorXStub), SPELL_RECT_CURSOR_X_ORIGINAL.size());
        image.WriteCall(SPELL_RECT_CURSOR_Y, reinterpret_cast<const void*>(&SpellRectCursorYStub), SPELL_RECT_CURSOR_Y_ORIGINAL.size());
        image.WriteCall(TOWN_CAMERA_PARAMS_SITE, reinterpret_cast<const void*>(&TownCameraParamsStub),
                        TOWN_CAMERA_PARAMS_SITE_ORIGINAL.size());
        image.WriteCall(PUZZLE_MAP_CAMERA_SITE, reinterpret_cast<const void*>(&PuzzleMapCameraStub),
                        PUZZLE_MAP_CAMERA_SITE_ORIGINAL.size());
    }

    if (pak) {
        Report(log, "widescreen", widescreen);
    } else {
        log += "  widescreen: skipped, needs the pak\r\n";
    }

    if (options.skipFade) {
        InstallSkipFade(image, FADE_CALLS, FADE_CALLS_ORIGINAL, log);
    }

    return true;
}
