#pragma once

#include "hof_engine.h"
#include "hooks.h"
#include "own_pak.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace hof_engine {

using CallBytes = std::array<uint8_t, 5>;
using ScreenSizeSetterBytes = std::array<uint8_t, 23>;

struct Exe2007Sites {
    EngineAddresses engine;
    std::array<uintptr_t, 2> cursorGetWindowRectCalls;
    IndirectCallBytes getWindowRectCallOriginal;
    VfsFactorySite vfsFactory;
    uintptr_t screenSizeSetter;
    ScreenSizeSetterBytes screenSizeSetterOriginal;
    std::span<const ByteEdit> widescreenEdits;
    std::span<const ByteEdit> minimapEdits;
    uintptr_t rootRectSite;
    uintptr_t spellBookPerspectiveCall;
    CallBytes spellBookPerspectiveCallOriginal;
    uintptr_t spellRectContainsCall;
    CallBytes spellRectContainsCallOriginal;
    uintptr_t rectContainsPoint;
    uintptr_t townCameraParamsSite;
    uintptr_t puzzleMapDistanceSite;
    std::array<uintptr_t, 2> fadeCalls;
    std::array<CallBytes, 2> fadeCallsOriginal;
};

void InstallExe2007(const Image& image, const Exe2007Sites& sites, bool frame, const Options& options, std::string& log);

}  // namespace hof_engine
