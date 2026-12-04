#pragma once

#include "image.h"

#include <windows.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace hof_engine {

struct ScreenStackAddresses {
    uintptr_t interfaceList;
    uintptr_t objectBaseType;
    uintptr_t baseScreenType;
    uintptr_t windowScreenVtable;
    uintptr_t windowScreenSubVtable;
    uintptr_t afterPlaceWindow;
    uintptr_t afterPlaceScreen;
    const char* runtimeDll;
};

struct EngineAddresses {
    uintptr_t screenW;
    uintptr_t screenH;
    uintptr_t virtualW;
    uintptr_t virtualH;
    uintptr_t perspectiveFromSize;
    uintptr_t arenaOfHolder;
    ScreenStackAddresses screens;
};

struct WindowAddresses {
    uintptr_t presentParamsWindowed;
    uintptr_t mainHwnd;
};

using IndirectCallBytes = std::array<uint8_t, 6>;

extern float g_designOriginX;
extern float g_designOriginY;

void BindEngine(const Image& image, const EngineAddresses& addresses);
void BindWindow(const Image& image, const WindowAddresses& addresses);

BOOL WINAPI FramedSetWindowPos(HWND hwnd, HWND insertAfter, int x, int y, int cx, int cy, UINT flags);
BOOL WINAPI ClientRectOnScreen(HWND hwnd, RECT* rect);
void __stdcall SetScreenSize(int width, int height);
float WidenedFov(float fovDegrees);
void __fastcall SpellBookPerspective(void* camera, void*, const float* size, float fovDegrees, float zNear, float zFar, const float* offset);
void __stdcall WidenTownCameraFov(void* arenaHolder, float* fovDegrees);
void __stdcall WidenPuzzleMapDistanceLikeBase16(float* distance);
void __cdecl PlaceRootRect(const uint8_t* window, float* rect);

bool InstallWindowFrame(const Image& image, uintptr_t setWindowPosCall, const IndirectCallBytes& original, std::string& log);
void InstallCursorFix(const Image& image, bool frame, std::span<const uintptr_t> getWindowRectCalls, const IndirectCallBytes& original,
                      std::string& log);
void Report(std::string& log, const char* feature, bool installed);

}  // namespace hof_engine
