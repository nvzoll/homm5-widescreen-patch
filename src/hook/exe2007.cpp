#include "exe2007.h"

namespace hof_engine {

namespace {

constexpr std::array<size_t, 2> SCREEN_SIZE_SETTER_ABS = {6, 16};

constexpr std::array<uint8_t, 32> ROOT_RECT_ORIGINAL = {
    0xC7, 0x44, 0x24, 0x0C, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x44, 0x24, 0x14, 0x00, 0x00, 0x80, 0x44,
    0xC7, 0x44, 0x24, 0x10, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x44, 0x24, 0x18, 0x00, 0x00, 0x40, 0x44,
};

constexpr std::array<uint8_t, 6> TOWN_CAMERA_PARAMS_SITE_ORIGINAL = {0x8B, 0x06, 0x8D, 0x4C, 0x24, 0x0C};

constexpr std::array<uint8_t, 8> PUZZLE_MAP_DISTANCE_SITE_ORIGINAL = {0xC7, 0x44, 0x24, 0x20, 0x00, 0x00, 0x70, 0x42};
constexpr float PUZZLE_MAP_DISTANCE = 60.0f;

using RectContainsPoint = BOOL(__thiscall*)(const void* rect, const float* point);
RectContainsPoint g_rectContainsPoint = nullptr;

BOOL __fastcall SpellRectContainsCursor(const void* rect, void*, const float* cursor) {
    const float designCursor[2] = {cursor[0] - g_designOriginX, cursor[1] - g_designOriginY};
    return g_rectContainsPoint(rect, designCursor);
}

void __stdcall StorePuzzleMapDistance(float* distance) {
    *distance = PUZZLE_MAP_DISTANCE;
    WidenPuzzleMapDistanceLikeBase16(distance);
}

__declspec(naked) void PuzzleMapDistanceStub() {
    __asm {
        push eax
        push ecx
        push edx
        lea eax, [esp + 0x30]
        push eax
        call StorePuzzleMapDistance
        pop edx
        pop ecx
        pop eax
        ret
    }
}

__declspec(naked) void TownCameraParamsStub() {
    __asm {
        lea eax, [esp + 0x20]
        push eax
        push edi
        call WidenTownCameraFov
        mov eax, dword ptr [esi]
        lea ecx, [esp + 0x10]
        ret
    }
}

__declspec(naked) void PlaceRootRectStub() {
    __asm {
        push eax
        push ecx
        push edx
        lea eax, [esp + 0x1C]
        push eax
        push esi
        call PlaceRootRect
        add esp, 8
        pop edx
        pop ecx
        pop eax
        ret
    }
}

}  // namespace

void InstallExe2007(const Image& image, const Exe2007Sites& sites, bool frame, const Options& options, std::string& log) {
    BindEngine(image, sites.engine);
    g_rectContainsPoint = reinterpret_cast<RectContainsPoint>(image.At<void>(sites.rectContainsPoint));

    InstallCursorFix(image, frame, sites.cursorGetWindowRectCalls, sites.getWindowRectCallOriginal, log);

    const bool pak = InstallOwnPak(image, sites.vfsFactory, log);
    const bool widescreen = pak && image.Matches(sites.screenSizeSetter, sites.screenSizeSetterOriginal, SCREEN_SIZE_SETTER_ABS) &&
                            image.MatchesAll(sites.widescreenEdits) && image.Matches(sites.rootRectSite, ROOT_RECT_ORIGINAL) &&
                            image.MatchesAll(sites.minimapEdits) &&
                            image.Matches(sites.spellBookPerspectiveCall, sites.spellBookPerspectiveCallOriginal) &&
                            image.Matches(sites.spellRectContainsCall, sites.spellRectContainsCallOriginal) &&
                            image.Matches(sites.townCameraParamsSite, TOWN_CAMERA_PARAMS_SITE_ORIGINAL) &&
                            image.Matches(sites.puzzleMapDistanceSite, PUZZLE_MAP_DISTANCE_SITE_ORIGINAL);
    if (widescreen) {
        image.WriteJump(sites.screenSizeSetter, reinterpret_cast<const void*>(&SetScreenSize));
        image.ApplyAll(sites.widescreenEdits);
        image.WriteCall(sites.rootRectSite, reinterpret_cast<const void*>(&PlaceRootRectStub), ROOT_RECT_ORIGINAL.size());
        image.ApplyAll(sites.minimapEdits);
        image.WriteCall(sites.spellBookPerspectiveCall, reinterpret_cast<const void*>(&SpellBookPerspective),
                        sites.spellBookPerspectiveCallOriginal.size());
        image.WriteCall(sites.spellRectContainsCall, reinterpret_cast<const void*>(&SpellRectContainsCursor),
                        sites.spellRectContainsCallOriginal.size());
        image.WriteCall(sites.townCameraParamsSite, reinterpret_cast<const void*>(&TownCameraParamsStub),
                        TOWN_CAMERA_PARAMS_SITE_ORIGINAL.size());
        image.WriteCall(sites.puzzleMapDistanceSite, reinterpret_cast<const void*>(&PuzzleMapDistanceStub),
                        PUZZLE_MAP_DISTANCE_SITE_ORIGINAL.size());
    }

    if (pak) {
        Report(log, "widescreen", widescreen);
    } else {
        log += "  widescreen: skipped, needs the pak\r\n";
    }

    if (options.skipFade) {
        InstallSkipFade(image, sites.fadeCalls, sites.fadeCallsOriginal, log);
    }
}

}  // namespace hof_engine
