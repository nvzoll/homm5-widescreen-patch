# HoMM5 Widescreen Patch - technical notes

Knowledge needed to reproduce or extend the patch (with coding agents in mind).

| File | Contents |
|---|---|
| [engine.md](engine.md) | Archives and priorities, xdb quirks, virtual screen, profiles, saves |
| [exe-patches.md](exe-patches.md) | `dinput8.dll`: build gate, hooks |
| [layout-recipes.md](layout-recipes.md) | Widescreen UI data for base and HoF: porting rules, exceptions, recipe format |
| [fonts.md](fonts.md) | Font file format, the Palatino generator, the `Brief` face, restyled texts |
| [intro-and-fade.md](intro-and-fade.md) | Splash fade removal, intro redirect, the blank Theora clip |
| [re-hints.md](re-hints.md) | Reverse-engineering workflow and traps |

## Supported builds

| Game | Exe | Build | PE TimeDateStamp | SizeOfImage (GOG) | Stores |
|---|---|---|---|---|---|
| Heroes V 1.6 | `bin\H5_Game.exe` | 2025 | `6847E45E` | `F83000` | GOG, Steam, Ubisoft Connect |
| Heroes V 1.6 | `bin\H5_Game.exe` | 2007 | `4706F9E4` | `DF1000` | GOG |
| Hammers of Fate 2.1 | `bina1\H5_Game.exe` | 2025 | `6847E484` | `F62000` | GOG, Steam, Ubisoft Connect |
| Hammers of Fate 2.1 | `bina1\H5_Game.exe` | 2007 | `46E7DECC` | `D92000` | GOG |
| Tribes of the East 3.1 | `bin\H5_Game.exe` | 2025 | `6841A475` | `F05000` | GOG, Steam, Ubisoft Connect |
| Tribes of the East 3.1 | `bin\H5_Game.exe` | 2008 | `48469F9F` | `DD9000` | GOG |
| Heroes 5.5 mod | `bin\MMH55.exe` | 2011 Ubisoft 3.1 build | `4EA07667` | `DE9000` | on either store's ToE |

Steam exes are the 2025 GOG builds wrapped in SteamStub 3.1. Decrypted code is byte-identical to GOG, so every 2025 patch applies to both stores.

Ubisoft Connect exes are the 2025 GOG builds with one extra trailing section, `.nidata`, that imports `uplay32.dll`. Nothing is encrypted; every original section is byte-identical to GOG. See [exe-patches.md -> Ubisoft Connect](exe-patches.md#ubisoft-connect).

## 2025 and pre-2025 exes

- In July 2025 Ubisoft rebuilt the exes of all three games. Steam, Ubisoft Connect and the GOG "v3 GOG" installers ship them. Older GOG installers (2015, "2.1"/"3.1" from 2018, "2.1 v2"/"3.1 v2" from 2019) ship the original 2007 (base, HoF) and 2008 (ToE) exes. GOG Galaxy can roll an installed product back to them: untick auto-update first, then the version list appears. Steam offers only the 2025 exes.
- Between the GOG v2 and v3 installers only the exes differ; every pak is byte-identical. Fonts and the HoF and ToE recipes are shared by both exes of a game. Base needs its own recipe per exe (see below), so the patcher picks the recipe by the exe hash (`KnownBuild::recipe` in `src/games.cpp`).
- **Stale pak check.** Install stores a fingerprint of the game's paks (name, size, write time) and the exe's SHA-256 in `homm5-widescreen.ini` (`[pak] game_paks`, `[pak] exe`). If either changes, the patcher shows "game data changed, run Install". The exe hash catches a Galaxy rollback, which changes only the exe. An ini without `exe` (older installs) is checked by the fingerprint only.
- The 2025 exes are relinked with ASLR on, so every patch is rebased at runtime, including 32-bit absolute operands inside instructions. The pre-2025 exes are a different link (VS .NET 2003, MSVCR71, x87 float code, no ASLR), so every hook site needs its own address and original bytes.
- **Engine generation.** The 2025 base exe was rebuilt from ToE-era code: it has ToE's `HorAlign`/`VerAlign`, `reposition_interfaces`, a client-rect cursor and FOV widening for 3D UI scenes. The 2007 base exe has none of these. It is HoF's engine generation, so it gets HoF's hook set ([exe-patches.md -> Pre-2025 exes](exe-patches.md#pre-2025-exes)) and a HoF-style recipe ([layout-recipes.md -> 2007 exe](layout-recipes.md#2007-exe)). Both HoF exes are that generation. The 2008 ToE exe does widescreen natively, like the 2025 one.
- Code: `src/hook/hof_engine.*` holds the callbacks and state shared by HoF 2025, HoF 2007 and base 2007. `src/hook/exe2007.*` installs both 2007 exes from per-exe site tables (`hof21_legacy.cpp`, `base16_legacy.cpp`). Their UI-cluster edit tables (`*_legacy_edits.inc`) are generated from the exe by `tools/gen_exe2007_edits.py`.

Folders each game reads:

| Game | Data folders |
|---|---|
| Base 1.6 | `data\*.pak` + hard-coded table in `datals\` + `UserMODs\*.h5u` |
| HoF 2.1 | `data\*.pak` + hard-coded table in `dataa1\` |
| ToE 3.1 | `data\*.pak` + `UserMODs\*.h5u`/`*.zip` |

## Summary

ToE 3.1 already does widescreen: a virtual screen with h=768 + (width follows the aspect ratio) + per-screen alignment and re-anchor HUD widgets in the UI data.

Base and HoF share most of that UI code but compute a fixed 1024x768 virtual screen, and their data lacks ToE's anchors.

Our patch

- hooks the virtual-screen computation in the exe to use ToE's rule + some HoF-only fixes the engine is missing.

- ports ToE's layout data onto the user's own base/HoF UI files as diffs ("recipes") applied at install time. Recipes are line diffs against game files, only a handful of small ToE-only XML files are embedded whole.
