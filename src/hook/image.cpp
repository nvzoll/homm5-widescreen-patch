#include "image.h"

#include <windows.h>

#include <cstring>
#include <vector>

namespace {

std::vector<uint8_t> Rebased(std::span<const uint8_t> bytes, std::span<const size_t> absOffsets, uint32_t delta) {
    std::vector<uint8_t> result(bytes.begin(), bytes.end());

    for (const size_t offset : absOffsets) {
        uint32_t value{};
        std::memcpy(&value, result.data() + offset, sizeof value);
        value += delta;
        std::memcpy(result.data() + offset, &value, sizeof value);
    }

    return result;
}

bool HasName(const IMAGE_SECTION_HEADER& section, const char (&name)[IMAGE_SIZEOF_SHORT_NAME + 1]) {
    return std::memcmp(section.Name, name, IMAGE_SIZEOF_SHORT_NAME) == 0;
}

std::span<const size_t> AbsOffsets(const ByteEdit& edit, const size_t& storage) {
    return {&storage, edit.absOffset >= 0 ? 1u : 0u};
}

}  // namespace

Image::Image() : base_(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base_);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base_ + dos->e_lfanew);
    timestamp_ = nt->FileHeader.TimeDateStamp;
    unwrappedSizeOfImage_ = nt->OptionalHeader.SizeOfImage;
    store_ = Store::Gog;
    const WORD count = nt->FileHeader.NumberOfSections;
    if (count == 0) {
        return;
    }

    const IMAGE_SECTION_HEADER& last = IMAGE_FIRST_SECTION(nt)[count - 1];

    if (HasName(last, ".bind\0\0\0")) {
        store_ = Store::Steam;
    } else if (HasName(last, ".nidata\0")) {
        store_ = Store::UbisoftConnect;
    } else {
        return;
    }

    unwrappedSizeOfImage_ = last.VirtualAddress;
}

const char* Image::store() const {
    switch (store_) {
        case Store::Gog: return "GOG";
        case Store::Steam: return "Steam";
        case Store::UbisoftConnect: return "Ubisoft Connect";
    }

    return "?";
}

void** Image::ImportSlot(const char* dll, const char* function) const {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base_);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base_ + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (directory.VirtualAddress == 0) {
        return nullptr;
    }

    for (auto* descriptor = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base_ + directory.VirtualAddress); descriptor->Name != 0;
         ++descriptor) {
        if (lstrcmpiA(reinterpret_cast<const char*>(base_ + descriptor->Name), dll) != 0 || descriptor->OriginalFirstThunk == 0) {
            continue;
        }

        const auto* names = reinterpret_cast<const IMAGE_THUNK_DATA32*>(base_ + descriptor->OriginalFirstThunk);
        auto** slots = reinterpret_cast<void**>(base_ + descriptor->FirstThunk);

        for (size_t i = 0; names[i].u1.AddressOfData != 0; ++i) {
            if (IMAGE_SNAP_BY_ORDINAL32(names[i].u1.Ordinal)) {
                continue;
            }

            const auto* byName = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base_ + names[i].u1.AddressOfData);
            if (lstrcmpA(byName->Name, function) == 0) {
                return &slots[i];
            }
        }
    }

    return nullptr;
}

bool Image::Matches(uintptr_t va, std::span<const uint8_t> bytes, std::span<const size_t> absOffsets) const {
    const auto expected = Rebased(bytes, absOffsets, static_cast<uint32_t>(base_ - PREFERRED_BASE));
    return std::memcmp(At<const uint8_t>(va), expected.data(), expected.size()) == 0;
}

void Image::Write(uintptr_t va, std::span<const uint8_t> bytes, std::span<const size_t> absOffsets) const {
    const auto rebased = Rebased(bytes, absOffsets, static_cast<uint32_t>(base_ - PREFERRED_BASE));
    void* address = At<void>(va);
    DWORD oldProtect{};
    VirtualProtect(address, rebased.size(), PAGE_EXECUTE_READWRITE, &oldProtect);
    std::memcpy(address, rebased.data(), rebased.size());
    VirtualProtect(address, rebased.size(), oldProtect, &oldProtect);
    FlushInstructionCache(GetCurrentProcess(), address, rebased.size());
}

void Image::WriteCall(uintptr_t va, const void* target, size_t length) const {
    WriteBranch(va, 0xE8, target, length);
}

void Image::WriteJump(uintptr_t va, const void* target) const {
    WriteBranch(va, 0xE9, target, 5);
}

void Image::WriteBranch(uintptr_t va, uint8_t opcode, const void* target, size_t length) const {
    std::vector<uint8_t> bytes(length, 0x90);
    bytes[0] = opcode;
    const auto next = reinterpret_cast<uintptr_t>(At<uint8_t>(va)) + 5;
    const auto rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(target) - next);
    std::memcpy(bytes.data() + 1, &rel, sizeof rel);
    Write(va, bytes);
}

void Image::Nop(uintptr_t va, size_t length) const {
    Write(va, std::vector<uint8_t>(length, 0x90));
}

bool Image::MatchesAll(std::span<const ByteEdit> edits) const {
    for (const ByteEdit& edit : edits) {
        const size_t absOffset = static_cast<size_t>(edit.absOffset);

        if (!Matches(edit.va, {edit.original, edit.length}, AbsOffsets(edit, absOffset))) {
            return false;
        }
    }

    return true;
}

void Image::ApplyAll(std::span<const ByteEdit> edits) const {
    for (const ByteEdit& edit : edits) {
        const size_t absOffset = static_cast<size_t>(edit.absOffset);
        Write(edit.va, {edit.patched, edit.length}, AbsOffsets(edit, absOffset));
    }
}
