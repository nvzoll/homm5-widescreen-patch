# Exe patches (runtime, via `dinput8.dll`)

Proxy `dinput8.dll` next to `H5_Game.exe` forwards the DirectInput exports to the system DLL and patches the game in memory at load.

## Safety model

1. **Build gate**: PE `TimeDateStamp` + `SizeOfImage` must match a known build. For Steam and Ubisoft Connect exes, `SizeOfImage` is first unwrapped (see the sections below). Unknown build -> nothing patched, log `unknown build`.
2. **Byte check**: every site is compared against its expected original bytes, with 32-bit absolute operands rebased for ASLR, before anything is written. On mismatch that feature is skipped and logged (`unexpected bytes, skipped`).
3. **Dependencies**: base/HoF widescreen needs the own pak (layout data). Without the pak, widescreen is skipped and the HoF frame and cursor fixes still apply.
4. Log: `homm5-widescreen.log` next to the exe, or `%LOCALAPPDATA%\homm5-widescreen\homm5-widescreen-<build>.log` when the game folder is read-only (the exes are `asInvoker`, so there is no VirtualStore redirection).
5. Options: `homm5-widescreen.ini` next to the exe, `[options] skip_fade=0|1`.

Patch primitives: a call or jump to DLL code NOP-padded to the original instruction length, plain NOPs, and tables of single-instruction edits (original bytes, patched bytes, position of a rebased absolute operand). Use the exe's relocation table to find which bytes of an instruction are absolute addresses.

## Heroes V 1.6 (base, 2025 exe)

The 2007 base exe is HoF's engine generation and is patched like HoF, see [Pre-2025 exes](#pre-2025-exes).

### Widescreen virtual screen

- Inside the virtual-screen setter, a short block copies the design size (1024/768) into the virtual size and then loads the log stream. That block is replaced by a call to DLL code that writes ToE's rule (see [engine.md -> Virtual screen](engine.md#virtual-screen)) into the virtual globals instead.
- The stub must leave the registers the setter uses afterwards exactly as the original block did: height register unchanged, an SSE register holding `(float)width`, and the log-stream pointer reloaded. Registers that are dead there can be clobbered.
- Everything else (screen alignment, re-anchored HUD, fullscreen option) is data: base already has ToE's layout engine.

### Own pak and fade

- Own pak: see [Own pak](#own-pak-base--hof). Base's VFS factory takes one stack argument (`ret 4`); folder `datals`.
- Fade: two calls NOPed, see [intro-and-fade.md](intro-and-fade.md).

## Hammers of Fate 2.1

HoF needs more - its UI layer does not have the virtual-screen and screen-alignment code paths that base and ToE have.

Sections 1-9 describe the 2025 exe. The 2007 exe gets the same fixes at its own sites, see [Pre-2025 exes](#pre-2025-exes).

### 1. Window frame

- HoF creates a `WS_POPUP` window even when windowed, so there is no title bar or border.
- The single `call [SetWindowPos]` that sizes the main window is redirected to DLL code. When `D3DPRESENT_PARAMETERS.Windowed` is set, it sets style `WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX`, applies `SWP_FRAMECHANGED`, then grows `cx`/`cy` by the frame size so the **client** area equals the backbuffer. Otherwise style `WS_POPUP | WS_VISIBLE | WS_SYSMENU`. Then it calls the real `SetWindowPos`.

### 2. Cursor offset (depends on 1)

- `NUI::CCursor` maps the mouse through `GetWindowRect`, which includes the new frame, so the drawn cursor sat below the hit point.
- Its two `call [GetWindowRect]` sites are redirected to a helper returning the client rect in screen coordinates (`GetClientRect` + `ClientToScreen`).

### 3. Virtual screen

- The screen-size setter (a function that stores `(float)w`/`(float)h`, `ret 8`) is replaced by a jump to a `__stdcall` function that stores the same values and also writes ToE's virtual size into the virtual-size globals that vanilla never writes.
- **Operand edits** in the coordinate-conversion cluster:
  - `mulss x, [1/1024]` -> `divss x, [virtual_w]`
  - `divss x, [768]` -> `divss x, [virtual_h]`
  - `movss x, [1024]` / `[768]` -> `movss x, [virtual_w]` / `[virtual_h]`
  - two `mulss xmm0, xmm3` -> `divss xmm0, xmm3`, because `xmm3` is now loaded with virtual_w instead of 1/1024
  - Only operands change. The constants are shared with unrelated code.
- **Font y-scale**: the glyph scaler sets y-scale = x-scale \* (4/3) / (screen W/H) unless a markup flag is set, so at `16:9` all text looked vertically squashed. Base 1.6 always uses y = x. Fix: NOP the conditional jump (`je` -> 2-byte NOP) so the `1:1` branch always runs. Neutral at `4:3`.

### 4. Root-screen alignment

- The root-screen layout function hard-codes every root rect to (0, 0, 1024, 768) with four `mov dword [esp+...], imm` instructions. They are replaced by a call to DLL code that computes the rect.
- HoF has no ToE `HorAlign`/`VerAlign`. Instead, the root screen's own Placement alignment stands in for it (`SWindowScreen` DB reached through the window object; `VerAllign` at DB+0x94, `HorAllign` at DB+0x9C). Vanilla ignores these fields for roots.
  - 0 `EPA_LOW_END` and 1 `ERA_CENTER` -> center the 1024x768 box in the virtual screen
  - 2 `EPA_HIGH_END` -> right/bottom
  - 3 `EPA_MARGIN` -> whole virtual screen
- The HoF recipe writes these values into the root screens (see [layout-recipes.md](layout-recipes.md#hof-21)).
- The instruction after the site is a virtual call through `eax` with `ecx` = this, so the stub preserves both.

### 5. Minimap

- `NUI::CAdvMinimap` builds its draw rects and click offsets from the **DB** Placement position instead of the laid-out position. Once its parent moved, the frame moved but the picture stayed, causing minimap contents appear displaced.
- Memory operands that read the DB position are retargeted to the window's laid-out position fields.
- Other widgets that may render from DB positions too (untested): `CTownMinimap`, 3D portraits, the RMG minimap.

### 6. Spellbook

- `NUI::CSpellBook` is a 3D model drawn over the whole screen. Its camera takes the projection aspect from the virtual-size getter with a fixed horizontal FOV. Vanilla HoF never writes those globals, so they held 1024x768. Once our setter writes the wide virtual size, the same horizontal FOV spans the wider screen and the book grows by `virtual_w / 1024`.
- The camera's one call to the "perspective from size" function is redirected to DLL code that widens the FOV's half-angle tangent by `virtual_w / 1024`, then calls the original. On wide screens the book keeps its 4:3 height and covers the centered 1024x768 box. At 4:3 and narrower the FOV is unchanged. Base 1.6 and ToE solve this differently (FOV from the real screen aspect, see `FUN_009660d0` in ToE). Their narrow-screen branch zooms out instead of keeping the book on the design box.
- The hit test checks a spell part in two steps. First a 3D pick finds the part. Then the cursor must also lie inside a rect hard-coded in 1024x768 design coordinates. The cursor now comes in virtual coordinates, so the pick succeeded and the rect test failed. The two cursor loads of the rect test are redirected to stubs that subtract the centered design box's origin `((virtual_w - 1024) / 2, (virtual_h - 768) / 2)`. Base 1.6 and ToE dropped the rect test. HoF keeps it, so only the icon itself stays clickable, as in vanilla.

### 7. Town camera

- 3D scenes in UI screens take the projection aspect from the virtual size and treat the camera FOV as horizontal. On wide screens they keep the 4:3 width and lose height.
- ToE's `CTownCameraConfigurator` widens the FOV it loads from the screen's arena (`SArenaDesc`) unless the arena's ToE-only `WidenPictureIfPossible` is false (Magic Guild, Fortress town). HoF has the configurator without this step.
- The DLL widens the loaded FOV just before the configurator hands it to the camera, using the spellbook rule. Arenas are matched by `uid`: `ARENAS_WITHOUT_WIDENING` = ToE's two exceptions plus HoF's own main-menu scene.
- Adventure map and combat are not widened, as in ToE.

### 8. Puzzle map

- The puzzle map (`IPuzzleMapViewer` of `NUI::CAdventureScreen`) sets a fixed camera. Base 1.6 and ToE pass its distance through their FOV-widening function, so the camera pulls back on wide screens (slightly less than exact 4:3 framing). HoF passes the distance unchanged.
- The DLL applies the same widening to the distance, so HoF matches base 1.6.

### 9. Resolution change

- HoF lays out a root screen only when it creates it. After a resolution change in Options, open screens keep the rects of the old virtual size. Base 2025 and ToE run `reposition_interfaces` for this; HoF has no such pass.
- When the screen-size setter (section 3) gets a new size, the DLL walks the interface list like base's `reposition_interfaces`: each entry is cast to `NUI::CBaseScreen` with the exe's own `__RTDynamicCast`. A `CWindowScreen` root gets a new rect from the root-rect rule (section 4) through its place virtual, followed by the two calls the root layout makes after placing.
- Loaded saves are a separate case: they restore UI copies with their saved rects (see [engine.md -> xdb and UI data](engine.md#xdb-and-ui-data)).

### Own pak and fade

- Own pak: HoF's VFS factory takes register arguments only; folder `dataa1`.
- Fade: two calls NOPed.

## Tribes of the East 3.1

Widescreen is native. Only the optional fade NOPs. The own pak needs no hook: it sits in `data\` and wins by entry date. The 2008 exe is handled the same way, at its own two call sites.

## Heroes 5.5 (`MMH55.exe`, `MMH55_64.exe`)

- Has own executables: the 2011 Ubisoft 3.1 build + `55.dll`.
- `MMH55_64.exe` is the same file with the large-address-aware flag set.
- Only the fade NOPs, at this build's own two call sites.
- 5.5's own widescreen/windowed/borderless features are runtime patches from `55.dll`. This patch touches no window, D3D or cursor code on ToE, so the two don't collide.

## Pre-2025 exes

Base 1.6 (2007) and HoF 2.1 (2007) share one installer (`exe2007.cpp`) driven by per-exe site tables. Both get HoF's fixes 2-9. Differences from the 2025 HoF exe:

- **Window frame**: only HoF 2007 needs it, base frames its window itself. Both need the cursor fix, because both cursors map through `GetWindowRect`.
- **Virtual screen**: the screen-size setter is x87 code (`fild`/`fstp`, `ret 8`) and gets the same jump. The cluster edits are x87 too: `fmul [1/1024]` -> `fdiv [virtual_w]`, `fmul [1/768]` -> `fdiv [virtual_h]`, operands `[1024]`/`[768]` -> `[virtual_w]`/`[virtual_h]`. `tools/gen_exe2007_edits.py` finds them, checks the number of references to each constant and every original byte, and writes the edit tables (cluster, font jump, minimap).
- **Font y-scale**: the same conditional-jump NOP. Base 2007 has HoF's glyph scaler.
- **Root rect**: the same 32 bytes, but the window is in `esi` and the next instruction is `call [edx+0x48]`, so the stub keeps `eax`, `ecx` and `edx`.
- **Minimap**: the same retargeting. Where the code loads the DB pointer and then reads the position through it, that load becomes a `lea` that points the same reads at the laid-out position fields.
- **Spellbook hit test**: the design-rect test is a call to a rect-contains helper instead of two inline cursor loads. The DLL wraps that call and passes the cursor minus the design-box origin.
- **Town camera**: same site shape, but the camera and the arena holder are in other registers.
- **Puzzle map**: there is no distance load to hook. The instruction that stores the fixed camera distance is replaced by a stub that stores it and widens it in place.
- **Own pak**: base 2007's VFS factory takes one stack argument like base 2025. HoF 2007's takes register arguments only, like HoF 2025.
- **Fade**: two calls NOPed, at each exe's own sites.

## Own pak (base / HoF)

- Goal: mount `<game root>\<datals|dataa1>\homm5-widescreen.pak` above every shipped pak without taking a shipped file name.
- The exe has exactly one call to its `CWinVFS` factory, which scans `data\*.pak` and mounts the hard-coded table. The DLL replaces that call with a stub: call the original factory, then call the exe's own wildcard mount function `__thiscall (CWinVFS*, const GameString* pattern, int priority)` with our path at **priority 100** (the shipped maximum is 4 in base and 3 in HoF). The game's string type is `{begin, end, capacity}` char pointers.
- Text-pak entries (priority -1) still compare by date, so the pak's entries carry recent dates.
- ToE needs no hook: just put the pak in `data\` with newer entry dates.

## Steam (SteamStub 3.1)

- The Steam exes are the GOG builds wrapped in SteamStub 3.1 x86. They have the same timestamp and the same sections, but `.text` is AES-256-CBC encrypted on disk, the entry point sits in an extra trailing `.bind` section, and SizeOfImage grows by `0x2E000`. Decrypted `.text` is byte-identical to GOG, so no per-store tables are needed.
- Unwrapped SizeOfImage = the `.bind` section's VirtualAddress (= the GOG value).
- `DINPUT8.dll` is still imported, so the proxy's `DllMain` runs **before** the stub decrypts `.text`. Fix: when a `.bind` section is present, hook the IAT slot `api-ms-win-crt-runtime-l1-1-0.dll!_initterm_e` once. It is the first import the CRT calls in `__scrt_common_main_seh`, after decryption and before any C/C++ initializer. Restore the slot, install the patches, then forward.
- The stub restores the full code (stolen bytes included). A runtime dump matched the GOG `.text` plus relocations with 0 differing bytes.
- Steam app ids: base = 15170, HoF = 15380 (HoF installs `bin\H5_Game.exe` => base 1.6 exe whose stub hands off to app 15170; not a runnable base install), ToE = 15370. Steam HoF launches `bina1\testapp.exe`, a byte-identical copy of `bina1\H5_Game.exe`, so the same `dinput8.dll` covers it. No VAC on any of them.

## Ubisoft Connect

- The Ubisoft Connect exes are the 2025 GOG builds plus one trailing section, `.nidata`, which imports `uplay32.dll!Test`. They have the same timestamp, every original section is byte-identical to GOG, and nothing is encrypted. The files are signed, so their SHA-256 differs from GOG.
- Unwrapped SizeOfImage = the `.nidata` section's VirtualAddress (= the GOG value). The patches install in `DllMain` as on GOG; no deferral is needed.
- `uplay32.dll` starts the Ubisoft Connect API and hooks code at runtime. In the loader test it was replaced by an empty stub, so the test does not show whether its hooks touch our sites.
- Install records: `HKLM\SOFTWARE\Ubisoft\Launcher\Installs\<id>` (32-bit view), value `InstallDir` with forward slashes and a trailing slash. Base = 87, with HoF as part of the same product in `bina1\` (started through `hof_launcher.exe`); ToE = 147. The game's own `Ubisoft\Heroes of Might and Magic V\European\InstallPath` is not reliable: it pointed to the 1.5 copy until the update ran, and the HoF key can point to another store's install.
- Install flow: the launcher first installs a 1.5 InstallShield copy into `Program Files (x86)\Ubisoft\Heroes of Might and Magic V\`, then its Update downloads 1.6 into `Ubisoft Game Launcher\games\Heroes of Might and Magic V\`. The 1.5 copy stays behind and is ignored.
- Language paks are downloaded to `support\inst\data\<language>\` and copied into place by a one-time step (`support\inst\cp_manual.bat`, which calls `install_hof.bat`) right before the first Play. HoF added after that step lacks `dataa1\texts.pak`, `p3-texts.pak`, `a1-texts.pak`, `a1p1-texts.pak` and `a1-sound.pak`, and Verify does not notice. The patcher refuses HoF while any of them is missing (`MissingGameFiles` in `src/games.cpp`).

## Not supported

- **Dark Messiah mod** (`binDM\H5_Game.exe`, shipped with ToE). It is a separate build whose UI stretches, unlike ToE 3.1. Support would need its own hook sites. Presumably it's an early in development demo built from code older than release ToE.
- **Retail DVD builds**: expecting per-region DRM (StarForce, SecuROM). Code virtualization can make individual sites unportable.
- **Base 1.5** (the copy Ubisoft Connect leaves in `Program Files (x86)\Ubisoft\`, built 2007-08-28). No DRM section was found, but it is another link with its own sites, and the launcher runs the 1.6 copy anyway.
