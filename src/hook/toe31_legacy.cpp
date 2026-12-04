#include "hooks.h"

#include <array>
#include <cstdint>

namespace {

constexpr uint32_t TIMESTAMP = 0x48469F9F;
constexpr uint32_t SIZE_OF_IMAGE = 0xDD9000;

constexpr std::array<uintptr_t, 2> FADE_CALLS = {0xD10D7D, 0xD11209};
constexpr std::array<std::array<uint8_t, 5>, 2> FADE_CALLS_ORIGINAL = {{
    {0xE8, 0x7E, 0x0A, 0x00, 0x00},
    {0xE8, 0x52, 0x03, 0x00, 0x00},
}};

}  // namespace

bool InstallToe31Legacy(const Image& image, const Options& options, std::string& log) {
    if (!image.IsBuild(TIMESTAMP, SIZE_OF_IMAGE)) {
        return false;
    }

    log += "Heroes V: Tribes of the East 3.1 (2008 exe)\r\n";

    if (options.skipFade) {
        InstallSkipFade(image, FADE_CALLS, FADE_CALLS_ORIGINAL, log);
    }

    return true;
}
