#include "hof_engine.h"

#include "virtual_screen.h"

#include <algorithm>
#include <cmath>

namespace hof_engine {

namespace {

constexpr DWORD WINDOWED_STYLE = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
constexpr DWORD FULLSCREEN_STYLE = WS_POPUP | WS_VISIBLE | WS_SYSMENU;
constexpr std::array<size_t, 1> INDIRECT_CALL_ABS = {2};

constexpr float DESIGN_WIDTH = 1024.0f, DESIGN_HEIGHT = 768.0f;
constexpr float RADIANS_PER_DEGREE = 3.14159265f / 180.0f;

constexpr size_t ARENA_UID_OFFSET = 0x44;
constexpr GUID MAGIC_GUILD_ARENA = {0xE1E7A83F, 0x2703, 0x4B1C, {0x97, 0xB3, 0x24, 0xAB, 0xB7, 0x26, 0x49, 0x30}};
constexpr GUID FORTRESS_TOWN_ARENA = {0x55B3B1FC, 0xCD97, 0x45A6, {0xAB, 0x46, 0x7E, 0xF6, 0x13, 0x08, 0x9F, 0x52}};
constexpr GUID HOF_MAIN_MENU_ARENA = {0x18951991, 0x419F, 0x4F86, {0x92, 0x89, 0x65, 0xD8, 0xCF, 0x9C, 0x32, 0x6E}};
constexpr std::array<GUID, 3> ARENAS_WITHOUT_WIDENING = {MAGIC_GUILD_ARENA, FORTRESS_TOWN_ARENA, HOF_MAIN_MENU_ARENA};

constexpr size_t SCREEN_DB_OFFSET = 0xC8;
constexpr size_t VER_ALIGN_OFFSET = 0x94, HOR_ALIGN_OFFSET = 0x9C;
enum Align { ALIGN_HIGH_END = 2, ALIGN_SCREEN = 3 };

using PerspectiveFromSize = void(__thiscall*)(void* camera, const float* size, float fovDegrees, float zNear, float zFar, const float* offset);
using ArenaOfHolder = const uint8_t*(__thiscall*)(void* holder);

const BOOL* g_windowed = nullptr;
const HWND* g_mainHwnd = nullptr;
float* g_screenW = nullptr;
float* g_screenH = nullptr;
float* g_virtualW = nullptr;
float* g_virtualH = nullptr;
PerspectiveFromSize g_perspectiveFromSize = nullptr;
ArenaOfHolder g_arenaOfHolder = nullptr;

void PlaceAxis(float virtualSize, float designSize, int align, float& low, float& high) {
    if (align == ALIGN_SCREEN) {
        low = 0.0f;
        high = virtualSize;
        return;
    }

    low = virtualSize - designSize;

    if (align != ALIGN_HIGH_END) {
        low *= 0.5f;
    }

    high = low + designSize;
}

}  // namespace

float g_designOriginX = 0.0f;
float g_designOriginY = 0.0f;

void BindEngine(const Image& image, const EngineAddresses& addresses) {
    g_screenW = image.At<float>(addresses.screenW);
    g_screenH = image.At<float>(addresses.screenH);
    g_virtualW = image.At<float>(addresses.virtualW);
    g_virtualH = image.At<float>(addresses.virtualH);
    g_perspectiveFromSize = reinterpret_cast<PerspectiveFromSize>(image.At<void>(addresses.perspectiveFromSize));
    g_arenaOfHolder = reinterpret_cast<ArenaOfHolder>(image.At<void>(addresses.arenaOfHolder));
}

void BindWindow(const Image& image, const WindowAddresses& addresses) {
    g_windowed = image.At<const BOOL>(addresses.presentParamsWindowed);
    g_mainHwnd = image.At<const HWND>(addresses.mainHwnd);
}

// HoF creates a frameless popup even in windowed mode; give it a caption and grow it so the
// client area keeps the backbuffer size.
BOOL WINAPI FramedSetWindowPos(HWND hwnd, HWND insertAfter, int x, int y, int cx, int cy, UINT flags) {
    const HWND main = *g_mainHwnd;

    if (*g_windowed) {
        SetWindowLongA(main, GWL_STYLE, WINDOWED_STYLE);
        SetWindowPos(main, nullptr, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_FRAMECHANGED);
        RECT window{}, client{};
        GetWindowRect(main, &window);
        GetClientRect(main, &client);
        cx += (window.right - window.left) - client.right;
        cy += (window.bottom - window.top) - client.bottom;
    } else {
        SetWindowLongA(main, GWL_STYLE, static_cast<LONG>(FULLSCREEN_STYLE));
    }

    return SetWindowPos(hwnd, insertAfter, x, y, cx, cy, flags);
}

// NUI::CCursor maps the mouse through GetWindowRect, which is the client area only without a frame.
BOOL WINAPI ClientRectOnScreen(HWND hwnd, RECT* rect) {
    if (!GetClientRect(hwnd, rect)) {
        return FALSE;
    }

    POINT origin{};
    ClientToScreen(hwnd, &origin);
    OffsetRect(rect, origin.x, origin.y);
    return TRUE;
}

void __stdcall SetScreenSize(int width, int height) {
    *g_screenW = static_cast<float>(width);
    *g_screenH = static_cast<float>(height);

    if (height == 0) {
        return;
    }

    const VirtualScreen screen = ToeVirtualScreen(width, height, DESIGN_WIDTH, DESIGN_HEIGHT);
    *g_virtualW = screen.width;
    *g_virtualH = screen.height;
    g_designOriginX = (screen.width - DESIGN_WIDTH) * 0.5f;
    g_designOriginY = (screen.height - DESIGN_HEIGHT) * 0.5f;
}

float WidenedFov(float fovDegrees) {
    const float halfWidth = std::tan(fovDegrees * 0.5f * RADIANS_PER_DEGREE) * (*g_virtualW / DESIGN_WIDTH);
    return 2.0f * std::atan(halfWidth) / RADIANS_PER_DEGREE;
}

void __fastcall SpellBookPerspective(void* camera, void*, const float* size, float fovDegrees, float zNear, float zFar, const float* offset) {
    g_perspectiveFromSize(camera, size, WidenedFov(fovDegrees), zNear, zFar, offset);
}

void __stdcall WidenTownCameraFov(void* arenaHolder, float* fovDegrees) {
    const uint8_t* arena = g_arenaOfHolder(arenaHolder);
    if (!arena) {
        return;
    }

    const GUID& uid = *reinterpret_cast<const GUID*>(arena + ARENA_UID_OFFSET);
    const bool kept = std::any_of(ARENAS_WITHOUT_WIDENING.begin(), ARENAS_WITHOUT_WIDENING.end(),
                                  [&uid](const GUID& arenaUid) { return IsEqualGUID(uid, arenaUid) != 0; });
    if (!kept) {
        *fovDegrees = WidenedFov(*fovDegrees);
    }
}

void __stdcall WidenPuzzleMapDistanceLikeBase16(float* distance) {
    *distance = WidenedFov(*distance);
}

// HoF hard-codes every root screen to (0, 0, 1024, 768). The screen's own Placement alignment
// (unused for roots in vanilla) stands in for ToE's HorAlign/VerAlign: LOW_END and CENTER centre,
// HIGH_END goes right/bottom, MARGIN covers the whole virtual screen.
void __cdecl PlaceRootRect(const uint8_t* window, float* rect) {
    const uint8_t* db = *reinterpret_cast<const uint8_t* const*>(window + SCREEN_DB_OFFSET);
    const int horAlign = db ? *reinterpret_cast<const int*>(db + HOR_ALIGN_OFFSET) : 0;
    const int verAlign = db ? *reinterpret_cast<const int*>(db + VER_ALIGN_OFFSET) : 0;
    PlaceAxis(*g_virtualW, DESIGN_WIDTH, horAlign, rect[0], rect[2]);
    PlaceAxis(*g_virtualH, DESIGN_HEIGHT, verAlign, rect[1], rect[3]);
}

bool InstallWindowFrame(const Image& image, uintptr_t setWindowPosCall, const IndirectCallBytes& original, std::string& log) {
    const bool frame = image.Matches(setWindowPosCall, original, INDIRECT_CALL_ABS);
    if (frame) {
        image.WriteCall(setWindowPosCall, reinterpret_cast<const void*>(&FramedSetWindowPos), original.size());
    }

    Report(log, "window frame", frame);
    return frame;
}

void InstallCursorFix(const Image& image, bool frame, std::span<const uintptr_t> getWindowRectCalls, const IndirectCallBytes& original,
                      std::string& log) {
    const bool cursor = frame && std::all_of(getWindowRectCalls.begin(), getWindowRectCalls.end(),
                                             [&](uintptr_t call) { return image.Matches(call, original, INDIRECT_CALL_ABS); });
    if (cursor) {
        for (const uintptr_t call : getWindowRectCalls) {
            image.WriteCall(call, reinterpret_cast<const void*>(&ClientRectOnScreen), original.size());
        }
    }

    Report(log, "cursor offset", cursor);
}

void Report(std::string& log, const char* feature, bool installed) {
    log += "  ";
    log += feature;
    log += installed ? ": installed\r\n" : ": unexpected bytes, skipped\r\n";
}

}  // namespace hof_engine
