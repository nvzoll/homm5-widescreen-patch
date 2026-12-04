#include "exe2007.h"

namespace hof_engine {

namespace {

#include "base16_legacy_edits.inc"

constexpr uint32_t TIMESTAMP = 0x4706F9E4;
constexpr uint32_t SIZE_OF_IMAGE = 0xDF1000;

constexpr Exe2007Sites SITES = {
    .engine = {.screenW = 0xF07D54, .screenH = 0xF07D58, .virtualW = 0xF07D4C, .virtualH = 0xF07D50, .perspectiveFromSize = 0x4ABC20,
               .arenaOfHolder = 0x477F20,
               .screens = {.interfaceList = 0xF71348, .objectBaseType = 0xF06A04, .baseScreenType = 0xF0EFAC, .windowScreenVtable = 0xE52840,
                           .windowScreenSubVtable = 0xE527BC, .afterPlaceWindow = 0xA77250, .afterPlaceScreen = 0xAF8E10,
                           .runtimeDll = "MSVCR71.dll"}},
    .cursorGetWindowRectCalls = {0x7C490B, 0x7C471F},
    .getWindowRectCallOriginal = {0xFF, 0x15, 0x30, 0x34, 0xDE, 0x00},
    .vfsFactory = {0xAF096E, {0xE8, 0x1D, 0x27, 0xF7, 0xFF}, 0xA63090, true, 0xA62700, "datals"},
    .screenSizeSetter = 0x9B5E00,
    .screenSizeSetterOriginal = {0xDB, 0x44, 0x24, 0x04, 0xD9, 0x1D, 0x54, 0x7D, 0xF0, 0x00, 0xDB, 0x44,
                                 0x24, 0x08, 0xD9, 0x1D, 0x58, 0x7D, 0xF0, 0x00, 0xC2, 0x08, 0x00},
    .widescreenEdits = WIDESCREEN_EDITS,
    .minimapEdits = MINIMAP_EDITS,
    .rootRectSite = 0xAF8F8D,
    .spellBookPerspectiveCall = 0x63D010,
    .spellBookPerspectiveCallOriginal = {0xE8, 0x0B, 0xEC, 0xE6, 0xFF},
    .spellRectContainsCall = 0x63D307,
    .spellRectContainsCallOriginal = {0xE8, 0x34, 0x40, 0x00, 0x00},
    .rectContainsPoint = 0x641340,
    .townCameraParamsSite = 0x767715,
    .puzzleMapDistanceSite = 0x563EDB,
    .fadeCalls = {0xC0CA28, 0xC0CEBC},
    .fadeCallsOriginal = {{{0xE8, 0x73, 0x0A, 0x00, 0x00}, {0xE8, 0x3F, 0x03, 0x00, 0x00}}},
};

}  // namespace

}  // namespace hof_engine

bool InstallBase16Legacy(const Image& image, const Options& options, std::string& log) {
    using namespace hof_engine;

    if (!image.IsBuild(TIMESTAMP, SIZE_OF_IMAGE)) {
        return false;
    }

    log += "Heroes V 1.6 (2007 exe)\r\n";

    InstallExe2007(image, SITES, true, options, log);
    return true;
}
