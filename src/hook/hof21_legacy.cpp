#include "exe2007.h"

namespace hof_engine {

namespace {

#include "hof21_legacy_edits.inc"

constexpr uint32_t TIMESTAMP = 0x46E7DECC;
constexpr uint32_t SIZE_OF_IMAGE = 0xD92000;

constexpr WindowAddresses WINDOW = {.presentParamsWindowed = 0xF3D310, .mainHwnd = 0xF3CEBC};
constexpr uintptr_t SET_WINDOW_POS_CALL = 0x4490F7;
constexpr IndirectCallBytes SET_WINDOW_POS_CALL_ORIGINAL = {0xFF, 0x15, 0x6C, 0xA4, 0xDB, 0x00};

constexpr Exe2007Sites SITES = {
    .engine = {.screenW = 0xF24180, .screenH = 0xF24184, .virtualW = 0xF24178, .virtualH = 0xF2417C, .perspectiveFromSize = 0x9F3C00,
               .arenaOfHolder = 0x762A00,
               .screens = {.interfaceList = 0xF89AB4, .objectBaseType = 0xED47C0, .baseScreenType = 0xEDBCBC, .windowScreenVtable = 0xE1D108,
                           .windowScreenSubVtable = 0xE1D084, .afterPlaceWindow = 0xBE1C30, .afterPlaceScreen = 0xA366D0,
                           .runtimeDll = "MSVCR71.dll"}},
    .cursorGetWindowRectCalls = {0x7AD9DB, 0x7AD7EF},
    .getWindowRectCallOriginal = {0xFF, 0x15, 0x2C, 0xA4, 0xDB, 0x00},
    .vfsFactory = {0x7B1084, {0xE8, 0xE7, 0xA8, 0x17, 0x00}, 0x92B970, false, 0x92B2D0, "dataa1"},
    .screenSizeSetter = 0xA9E370,
    .screenSizeSetterOriginal = {0xDB, 0x44, 0x24, 0x04, 0xD9, 0x1D, 0x80, 0x41, 0xF2, 0x00, 0xDB, 0x44,
                                 0x24, 0x08, 0xD9, 0x1D, 0x84, 0x41, 0xF2, 0x00, 0xC2, 0x08, 0x00},
    .widescreenEdits = WIDESCREEN_EDITS,
    .minimapEdits = MINIMAP_EDITS,
    .rootRectSite = 0xA3684D,
    .spellBookPerspectiveCall = 0x641F50,
    .spellBookPerspectiveCallOriginal = {0xE8, 0xAB, 0x1C, 0x3B, 0x00},
    .spellRectContainsCall = 0x642247,
    .spellRectContainsCallOriginal = {0xE8, 0x84, 0x40, 0x00, 0x00},
    .rectContainsPoint = 0x6462D0,
    .townCameraParamsSite = 0x762315,
    .puzzleMapDistanceSite = 0x57B24B,
    .fadeCalls = {0xC08F41, 0xC093D8},
    .fadeCallsOriginal = {{{0xE8, 0x7A, 0x0A, 0x00, 0x00}, {0xE8, 0x43, 0x03, 0x00, 0x00}}},
};

}  // namespace

}  // namespace hof_engine

bool InstallHof21Legacy(const Image& image, const Options& options, std::string& log) {
    using namespace hof_engine;

    if (!image.IsBuild(TIMESTAMP, SIZE_OF_IMAGE)) {
        return false;
    }

    log += "Heroes V: Hammers of Fate 2.1 (2007 exe)\r\n";

    BindWindow(image, WINDOW);
    const bool frame = InstallWindowFrame(image, SET_WINDOW_POS_CALL, SET_WINDOW_POS_CALL_ORIGINAL, log);
    InstallExe2007(image, SITES, frame, options, log);
    return true;
}
