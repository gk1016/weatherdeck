# edworld fork notes (gk1016/edworld)

Fork of arturbac/edworld @ 13fa29f. Record: git.tacops.io/gk1016/edworld (GitHub is a mirror). These notes are
ours; nothing upstream refers to them.

## Hook layer map

How the volumetric clouds get from the game's draw stream into our shaders. Every anchor below was confirmed by
reading the line on 2026-12-03 at 13fa29f. W1 adds an effect by following the same path: recognise a game shader by
its hash, catch its draw, read what it has bound, draw ours, put the game's state back.

1. **Shader hash on create** - `src/hooks.cc:4574`, inside `hook_create_vs` (`:4562`). Every vertex shader the game
   creates is hashed (`fnv1a64` over its bytecode) after the real `CreateVertexShader` returns. The hash is the only
   stable identity a game shader has across sessions; pointers are not.
2. **Atmosphere-shell VS match** - `src/hooks.cc:4630`: `hash == atmosphere_shell_vs` (the constant at
   `src/shader_ids.h:24`, `0xFFB551B5E7E79CEA`, "the game's shell of the atmosphere over a planet"). The matching
   shader object is AddRef'd and published in `shell_vs`. `hook_vs_set_shader` (`:4750`) then sets `current_shell`
   (`:4793`) whenever the game binds that object, so a draw knows it is the shell's without hashing anything.
3. **Draw interception** - `hook_draw_indexed_instanced` (`:5900`). The game's own draw runs first; then, on the
   immediate context only and with `current_shell` set, `guarded_atmo` (`:5949`, the constants read) and
   `guarded_clouds` (`:5951`, the redraw). Every own piece of work runs inside `hook_work` with `own_depth` raised so
   our own draws do not re-enter the hooks.
4. **Constants read** - `src/hooks.cc:1982`, in `atmo_drain`. `atmo_queue` (`:1677`) copies the shell's bound constant
   buffers to staging; `atmo_drain` maps them a frame or more later (`D3D11_MAP_FLAG_DO_NOT_WAIT`, no stall) and reads
   the planet: VS b1 row 126.x = planet radius, VS b0 rows 9..11 .w = planet centre from the camera, both in metres.
   Distance / radius picks the band; under 0.9 the radius is rejected as not the planet's.
5. **Atmosphere kind fingerprint** - `src/atmosphere_kind.h:421`, `atmosphere_kind_of`. The shell's hue as r/g and b/g
   ratios is matched to the nearest known print within that print's tolerance; `atmo_note_kind` (`src/hooks.cc:1299`)
   logs `clouds: the planet of radius N m is <Kind>` (`:1309`) and the rotation period logs
   `clouds: the planet of radius N m turns in X h` (`:1455`). These are the lines the game-box run looks for.
6. **Depth copy** - `src/hooks.cc:5479`, `copy_depth`. Takes the bound DSV, copies the scene's depth (reversed-Z, as
   the game keeps it) into a texture our pixel shader reads at t0, so a ray stops at the ground or the ship.
7. **Redraw with our shaders** - `draw_clouds` (`src/hooks.cc:5699`) saves the game's VS/PS, constant buffers, blend
   and raster state; checks the game's b0/b1 windows hold the rows our shader reads (`cb_fits`); then either
   `draw_volume` (`:5556`, the ray-marched volume, only on the main picture: viewport width >= 1024 and a depth copy)
   or the flat layer with `clouds.vs`/`clouds.ps`. Both reissue the game's own indexed-instanced draw with our shaders
   and our params at b4, then restore every saved binding.
8. **Our shader** - `shaders/clouds3d.hlsl:1-60`: cbuffers `object` (b0, 13 rows of the game's) and `frame` (b1, 336
   rows of the game's) are the game's own buffers passed through; `clouds` (b4) is ours (layer heights, cover,
   steps, wind, near/far, the kind's overrides). t0 scene depth, t2 blue noise; entry points `vs_main` and `ps_main`.
   Compiled at build time by the SDK's fxc into a header (upstream: under wine on Linux; ours: natively on Windows).
   **W2 (2026-12-03) cbuffer change**: `clouds` (b4) grew from 128 to 132 floats (`clouds_value_count`,
   `src/clouds_values.h`): 128 `precip_streak` (1 = rain's streaks), 129 `fog_amount`, 130 `fog_height_m`, 131
   `fog_eye_m` (the eye over the ground from Status.json, under 0 not known). Still whole 16-byte rows; static_asserts
   on the CPU side (`clouds_values.h`, `hooks.cc` beside the buffer's creation), and render_test reads the size
   clouds3d.hlsl declares back from the shader's RDEF chunk. The flat layer (`clouds.hlsl`) and the aurora's code are
   untouched; with `precipitation = 0` and `fog = 0` values 128 and 129 are 0, the shader skips the fog and the
   streaks and draws as before (render_test's earlier pictures still match).
   **W3 (2026-12-03) cbuffer change**: `clouds` (b4) grew from 132 to 160 floats (`clouds_value_count`,
   `src/clouds_values.h`): 132 `override_radius` and 133 `override_fade` (the planet the overrides are drawn for when
   the kind's clouds are not: `clouds_by_kind` 0 or no kind; 0 unless an override is on), 134 `flash_storms_only`
   (lightning 1), 135 spare, 136..151 `flash_at[4]` (each flash's direction from the planet's centre in its frame, or
   east/north radians about the eye when shorter than 0.5, and its size in w), 152..155 `flash_power` (each one's
   brightness now; the envelope is worked out on the CPU, `src/lightning.h`), 156 `dust_amount`, 157..159 `dust_tint`.
   The same size checks: `static_assert(clouds_value_count % 4 == 0)`, the `static_assert` on both CPU arrays in
   `hooks.cc`, and render_test's read of the RDEF chunk (`ok  : render: clouds3d.hlsl's cbuffer `clouds` is
   clouds_value_count (160) floats`). The flat layer (`clouds.hlsl`) has its own 4-float buffer at b4 and shares none
   of this. With every override off the values past 131 are 0 and the shader draws as before: the 42 pictures of
   before W3 byte for byte (the lightning is added in `ps_main` after the clouds' march, `lightning_along`, because any
   code after the march inside `clouds_along` moved one channel of one pixel of `water_limb.png` by 1).
   **W4 (2026-12-04) cbuffer change**: `clouds` (b4) grew from 160 to 168 floats: 160..163 `bolt_power` (each live
   flash's bolt now, its first strike's envelope, `src/lightning.h` `lightning_first_strike`), 164..167 `bolt_seed` (the
   number 0..1 its shape is drawn from). render_test: `clouds_value_count (168) floats`. The storm deck (`storm`,
   `src/storm_deck.h`) is values only: it changes 0, 1, 2, 5, 6, 9 (the clouds above) and 35..38, 9, 89 (the kind's
   layer) in `clouds_values`, nothing with `storm` 0. Rain is drawn by its own `rain_along` (and `shafts_along`), chosen
   in `ps_main` by `precip_streak`, so `snow_along` and the snow's pictures are as before; the bolts and the lift are in
   `ps_main` after the march like W3's lightning. With every override off the 41 scene pictures of before W4 that have
   no rain or lightning on are byte for byte as before; the three with rain or lightning on and the menu's two are
   remade on purpose.

Two builds of one source: `edworld` and `edworld_eht` (`EDWORLD_EHT` defined; adds the galaxy-map hook and the
atmosphere-kind clouds).

## Weather menu input (W1)

Decided 2026-12-03 (`claude/plans/2026-12-03-w1-weather-menu.md`): the weather menu reads its keys with
`GetAsyncKeyState`, once a frame, on the render thread (`weather_menu_input`, called from `build_info_after` with the
menu's own count of the frames: a frame begins at the first draw to the swap chain's back buffer after a draw to another
target, or 4 ms after the last in a game that draws to none; a second call with the same count reads nothing; W1.1,
apart from the label's 4 ms throttle; a frame that draws to another target between two draws to the back buffer still
counts twice, which only a Present hook would close), and only while the foreground window
belongs to the game's process (`GetForegroundWindow` + `GetWindowThreadProcessId`). Presses are edge-detected against
the last frame; Up/Down/Left/Right repeat while held. No hook of the game's window procedure, of `Present`, or of raw
input: a WndProc subclass or a Present hook is a new hook point in the chain (EDHM/3Dmigoto, ReShade, ED-UP, edloader
all sit on the swap chain), and the menu needs neither. The cost is that the game sees the keys too (the menu cannot
swallow them) and that a press shorter than a frame can be missed. The one ImGui context keeps `NoMouse |
NoKeyboard`: the menu is a draw list with its own selection state (`src/weather_menu_draw.h`), not ImGui widgets.

A change is published through `publish_menu_settings` (the ini's clamp, then `live.publish`, as
`refresh_live_settings`) on the same render thread, so the live settings keep one publisher thread; written back to the
ini by `save_live_settings` (`src/ini_save.h`, a temporary file then `MoveFileExW`). When the file is as edworld last
read it, the save marks its own write seen (`ini_watch.mark_seen`), so the watch does not read the change back a second
later and put back a value the player is still changing; a file the player changed meanwhile is read as before.

## Weather menu redraw and flicker (W5)

`claude/plans/2026-12-04-w5-flicker-name-rain.md`, 2026-12-04. The label and the menu are drawn at `build_info_after`'s
once-a-frame point: the first draw to the back buffer after draws to other targets (non-indexed draws only, `Draw` and
`DrawInstanced`). Whatever is drawn to the back buffer after that point lands on top of the menu. W4 made the box opaque;
it still flickered, so W5 measures and redraws:

- **Measured.** While the menu is open, every game draw to the swap chain's back buffer is counted per frame (the menu's
  own frame count): `Draw`/`DrawInstanced` in `build_info_after`, `DrawIndexed`/`DrawIndexedInstanced` and the two
  indirect draws in `menu_after_draw` (`src/panel_patch.cc`, called by `guarded_menu_after` in `src/hooks.cc`, which
  returns at once while the menu is closed). Every 5 s:
  `menu draw 5s: frames N, back-buffer draws per frame min/median/max a/b/c, menu draws per frame min/median/max d/e/f,
  frames with 0 menu draws K, game draws to the back buffer after the menu's last draw: frames J`
  (`src/menu_draw_count.h`).
- **Redrawn.** The menu is built once a frame into ImGui's foreground list (rendered after the label's background list,
  as before in one list); after the render its buffers are swapped into a kept `ImDrawList` and that draw data is
  rendered again after each later game draw to the back buffer (both paths above), the box being opaque. The label keeps
  its gate. Cost of one redraw (`render_test --bench`, AMD 8060S): GPU 0.42 ms at 7680x2160, 0.06 ms at 1920x1080, CPU
  0.02 ms plus the state save and restore; the frame's cost is that times the back-buffer draws after the label's point
  (the line's median minus one). Menu closed: one call returning false per indexed or indirect draw.
- **Reading the line.** K > 0: frames where the label's point did not draw (its 4 ms throttle, or `create()`
  failing). J > 0 with this redraw: frames where a game draw to the back buffer was not followed by a redraw (no kept
  draw data yet, or a back buffer of another size than the frame's); every hooked draw kind redraws otherwise. J cannot
  see ED-UP: a plugin below edworld in the chain issues its own draws to the real d3d11, past these hooks. **So the
  residue to look for is a flicker with J = 0 in the `menu draw 5s:` lines of that flight**: drawing edworld does not see
  (ED-UP or another plugin below it, a `ClearRenderTargetView`, a copy or a compute pass onto the back buffer, the swap
  chain's own composition). Closing it would need a Present hook, which the W1 decision rules out.

## Our name and version (W5)

The corner reads `WEATHERDECK <version>` and the log's first line `WEATHERDECK <version> (edworld <git describe on
upstream's v tags>), read-only d3d11 observer` (`edworld_eht` in the other build), from `cmake/weatherdeck_version.cmake`
(`gen/weatherdeck_version.h`, made at each build): the version is the `VERSION` file at the root, plus the short commit
unless HEAD carries the tag `weatherdeck-v<VERSION>` on a clean tree, plus `-dirty` only when tracked files differ from
HEAD by more than line ends (`git diff HEAD --ignore-cr-at-eol`). Our tags are `weatherdeck-v*`, not `v*`: upstream's
describe, edplugin_common's `version.cmake` and the dll's version resource (`EDWORLD_VERSION`, unchanged) stay on
upstream's tags. Checked 2026-12-04 with `core.autocrlf=false` forced on a CRLF checkout and one file's stat dirtied:
edplugin_common's step said `v1.3.0-beta.1-84d3eb1-dirty`, ours `0.1.0-84d3eb1`. The dll, ini and log keep upstream's
names (`edworld.dll`, `edworld.ini`, `edworld.log`): edloader's list and upstream merges depend on them.

## Build host

Decided 2026-12-03: native Windows on the EVO-X2 (runner `x2-win-compile`), not upstream's Linux cross build. The
toolchain section is written by the W0 wave that proves it.

## Toolchain (Windows)

Proved by the W0 wave on 2026-12-03 (`claude/plans/2026-12-03-w0-build-and-run.md`). Nothing here needs admin or an
installer.

- **LLVM 20.1.8**, portable, in `C:\tools\llvm`: `clang+llvm-20.1.8-x86_64-pc-windows-msvc.tar.xz` from
  `https://github.com/llvm/llvm-project/releases/tag/llvmorg-20.1.8` (939541912 bytes, SHA-256
  `f229769f11d6a6edc8ada599c0cda964b7dee6ab1a08c6cf9dd7f513e85b107f`, the digest GitHub lists for the asset),
  extracted with Windows' own `tar -xf <file> -C C:\tools\llvm --strip-components=1`. `clang-cl --version`:
  `clang version 20.1.8`, `Target: x86_64-pc-windows-msvc`; `lld-link --version`: `LLD 20.1.8`.
- **`llvm-ml64.exe`**: the Windows tarball ships only `llvm-ml.exe`; the toolchain
  (`edplugin_common/cmake/clang-cl-msvc-sdk.cmake:25`) looks for `llvm-ml64`. `llvm-ml` picks 64-bit mode from an
  `ml64` program name (the Linux packages ship it as a symlink), so a copy does it:
  `copy C:\tools\llvm\bin\llvm-ml.exe C:\tools\llvm\bin\llvm-ml64.exe`.
- **`MSVC_ROOT=C:\winsysroot`**, clang's `/winsysroot` layout made of two directory junctions (no admin, nothing
  copied), which pass the toolchain's `IS_DIRECTORY` checks (`clang-cl-msvc-sdk.cmake:12`):

      mkdir "C:\winsysroot\VC\Tools" "C:\winsysroot\Windows Kits"
      mklink /J "C:\winsysroot\VC\Tools\MSVC" "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC"
      mklink /J "C:\winsysroot\Windows Kits\10" "C:\Program Files (x86)\Windows Kits\10"

  Behind them: MSVC 14.44.35207 (VS 2022 BuildTools) and Windows SDK 10.0.26100.0 (Include, Lib and
  `bin\10.0.26100.0\x64\fxc.exe`, the fxc the build finds as `EDPLUGIN_COMMON_FXC`).
- **cmake 3.31.6 and ninja 1.12.1** from the BuildTools
  (`...\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin` and `...\CMake\Ninja`); python 3.14 (the
  font header) on PATH.
- **edplugin_common**: cloned beside the sources as `edplugin_common\` at the commit `edplugin_common.commit` pins.
  gk1016/edplugin_common `f53b3f9` runs fxc directly on a Windows host (no wine); upstream `476ea21` needs wine.
- **Build** (PowerShell, in the checkout):

      $env:MSVC_ROOT = 'C:\winsysroot'
      $env:PATH = "C:\tools\llvm\bin;<BuildTools>\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;<BuildTools>\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;$env:PATH"
      cmake --preset edworld-release
      cmake --build build/edworld-release

  Out: `build\edworld-release\edworld\edworld.dll`, `build\edworld-release\edworld_eht\edworld_eht.dll`, and the
  test programs under `build\edworld-release\test\`. Upstream's own warnings (unused variables, missing field
  initializers in `src/`) remain; none is an error.
- **Tests**: `tools/test.sh` (and `tools/doc.sh`, which it runs) unchanged, under Git Bash, with a stand-in for
  wine first on PATH: three files in a scratch directory outside the sources (W0 used `build\wineshim\`):

      wine:        p=$1; shift; [[ $p != */* && $p != *\\* && -f $p ]] && p=./$p; exec "$p" "$@"
      wineserver:  exit 0
      wineboot:    exit 0

  each starting `#!/usr/bin/env bash`. Then, in the checkout:

      PATH="<scratch>/wineshim:$PATH" EDWORLD_WINEPREFIX=<scratch>/wineprefix WINE_COMMON_TIMEOUT=300 \
        bash tools/test.sh build/edworld-release <scratch>/test-scratch

  `WINEDLLOVERRIDES` is then just an unused variable: Windows loads the `d3d11.dll` beside the exe first by itself.
  With `EDWORLD_SKIP_TEST_APP=1` in that environment test.sh leaves test_app out (both builds' cases) and runs the rest
  (render_test, weather_test, doc.sh): the way to run it on a machine or in a lane that must not write to Saved Games
  (below; ISSUES W0-1), as the EVO-X2's lanes do (W1.1). `.gitattributes` keeps `tools/*.sh` LF in every checkout
  (W1.1), so a Windows checkout with `core.autocrlf=true` no longer hands bash CRLF scripts.
- **Danger, test_app.exe on a real Windows profile**: `test/test_app.cc:2101-2113` writes a made-up `Status.json`
  to `%USERPROFILE%\Saved Games\Frontier Developments\Elite Dangerous\` (under wine that is the throwaway prefix),
  and edworld reads it there (`SHGetKnownFolderPath(FOLDERID_SavedGames)`, `src/game_state.cc:639`, which ignores
  a changed USERPROFILE). On a machine with the game it overwrites the game's live `Status.json`. Run `test_app`
  only where there is no game; never on devmachine02. `render_test.exe`, `edworld_doc.exe` and `weather_test.exe` (W1: the
  menu's presets, ini saving and publishing) write nothing outside their run directory.
- **What passes natively** (W0, 2026-12-03, AMD Radeon 8060S): `render_test.exe`, 38 of 38 pictures like
  `test/data/render/*.png` and every number check (`PASSED (0 failure(s))`); `tools/doc.sh`, every ini check. Three
  results differ from wine, none a defect of edworld:
  1. test_app's "the game's draws reached the runtime's re-pointed entries" fails in both builds. The test patches
     the table of a second, bare device's context and expects the game's context to go through it: true under wine
     (one table for every context), not on Windows' d3d11, where each context has a private table beside it (the
     log: `context 0x...f78`, `its table at 0x...f80 (private memory)`). Every other test_app check passes; the
     fault cases (`draw-seh`, `draw-inline`, `draw-cpp`) are logged as expected but then count as FAIL only because
     test_app's exit code carries this one check.
  2. "made when there is none, all comments" fails: Git for Windows' grep 3.0 drops a line's `\r` before matching,
     so test.sh's `$'...\r$'` patterns never match; the ini is CRLF (239 lines, 239 CRs).
  3. doc.sh's "doc/settings.md up to date" fails on line ends only: a checkout with `core.autocrlf=true` has
     `doc/settings.md` in CRLF; the made one is LF, the text the same.
