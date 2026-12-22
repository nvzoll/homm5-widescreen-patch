#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

enum class GameId { Base, HammersOfFate, TribesOfTheEast };

struct KnownBuild {
    GameId game;
    std::wstring_view store;
    std::wstring_view label;
    std::string_view sha256;
    const wchar_t* recipe;
};

struct Game {
    GameId id;
    std::wstring store;
    std::wstring storeVersion;
    std::wstring language;
    std::filesystem::path root;
    std::filesystem::path exe;
    std::string exeSha256;
    const KnownBuild* build = nullptr;
};

std::wstring_view GameName(GameId id);
bool SupportsReadableFonts(const Game& game);
bool IsSupported(const Game& game);
std::vector<std::wstring> MissingGameFiles(const Game& game);
std::vector<Game> DetectGames();
