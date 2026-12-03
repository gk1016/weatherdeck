# 2026-12-03 — edworld fork W0: build it on Windows, run it, learn the hook layer (rev 3, win-forge lane)

**Goal.** Build `gk1016/edworld` (fork of arturbac/edworld @ 13fa29f) natively on the EVO-X2 Windows runner, run it on the game box under edloader, and record the toolchain so W1 can add an effect of ours.

## Non-goals
No feature of ours. No change to `src/` or `shaders/`. No upstream PR. No release lane, no installer (next wave).

## Context
- Record is the forge (git.tacops.io/gk1016/edworld); GitHub is a mirror. Lane issue #1. Lane: `.gitea/workflows/code-wave-forge.yml` on runner `win-compile`, config `.gitea/forge-lane.env`, checkout `C:\lanes\edworld`. The hook-layer map is already on main (`doc/fork-notes.md`, from the cancelled WSL run); rev 2's criterion 5 is done.
- Decision 2026-12-03: native Windows, not upstream's Linux cross build (upstream: README:107-111; `CMakeLists.txt:2-3`).
- Verified on the EVO-X2 Windows side 2026-12-03: MSVC 14.44.35207 at `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC`; Windows SDK 10.0.26100.0 with `fxc.exe` at `C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\fxc.exe`; cmake 3.31.6 and ninja under `BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\`; git, python 3.14, Git Bash. NOT present: clang-cl, lld-link, llvm-lib, llvm-rc, llvm-mt, llvm-ml64 (no LLVM anywhere). 547 GB free on C:.
- Upstream build contract: clang-cl only (`CMakeLists.txt:20-22`), C++23 (`:25`), CMake ≥ 3.29 (`:4`), `ASM_MASM` language (`:16`) satisfied by llvm-ml64 via the toolchain; sibling `edplugin_common/` at `edplugin_common.commit` = `476ea21` (`:7-14`). Toolchain `edplugin_common/cmake/clang-cl-msvc-sdk.cmake:8-12` wants ONE `MSVC_ROOT` holding `VC/Tools/MSVC` and `Windows Kits/10`; `:19-25` find clang-cl, lld-link, llvm-lib, llvm-rc, llvm-mt, llvm-ml64 on PATH. Shaders: `edplugin_common/cmake/edplugin_common.cmake:113-123` `find_program(EDPLUGIN_COMMON_WINE wine REQUIRED)` and runs `fxc.exe` through wine with Z:-drive paths — on a Windows host this must run fxc directly.
- Our `edplugin_common` fork is `gk1016/edplugin_common` on the forge (mirror of upstream at `476ea21` + whatever we commit). Tests: `tools/test.sh` (bash, wine prefix) — the test binaries are Windows exes and run natively here.

## Acceptance criteria
1. LLVM portable (`clang+llvm-<ver>-x86_64-pc-windows-msvc.tar.xz` from llvm/llvm-project releases, LLVM 19 or 20) extracted to `C:\tools\llvm`, no installer, no admin; `clang-cl --version` recorded. Capture: in `doc/fork-notes.md` and the report.
2. `C:\winsysroot` built from directory junctions (`mklink /J`, no admin) so that `C:\winsysroot\VC\Tools\MSVC` and `C:\winsysroot\Windows Kits\10` resolve to the BuildTools and SDK trees; `MSVC_ROOT=C:\winsysroot`. Capture: `dir C:\winsysroot` in the report.
3. `edplugin_common` fork: `cmake/edplugin_common.cmake` `edplugin_common_fxc` runs `fxc.exe` directly when `CMAKE_HOST_WIN32` (wine not required, native paths), else unchanged; `cmake/clang-cl-msvc-sdk.cmake` unchanged. Committed on a branch `code/w0-build-and-run` of `gk1016/edplugin_common` on the forge (pushed with tools\forge.ps1 with FORGE_REPO=gk1016/edplugin_common) and its PR opened there too; `edworld`'s `edplugin_common.commit` updated to that commit. Capture: both PR URLs in the report; diff ≤ 40 lines in edplugin_common.
4. `cmake --preset edworld-release` and `cmake --build build/edworld-release` exit 0 on the runner and yield `edworld.dll` + `edworld_eht.dll` (the sibling clone at `C:\lanes\edworld\edplugin_common` from the forge). Capture: build log tail + `Get-FileHash -Algorithm SHA256` of both.
5. The test binaries run natively: `test_app.exe`, `render_test.exe` (and the others `test/CMakeLists.txt` builds) pass against `test/data/render/*.png`; `tools/test.sh` run under Git Bash if it works as-is, else the equivalent commands recorded in `doc/fork-notes.md` (no new script unless needed). Capture: the summary lines.
6. `CLAUDE.md` TODO tokens filled for this repo (app name, build/test commands from 4-5, release path "none yet", limits "no GPU on the runner, no game"); `doc/fork-notes.md` gets a "Toolchain (Windows)" section with every path and version used. Capture: diff.
7. Game-box run (manual, after merge — not in the wave): edloader + our `edworld.dll` in `edloader\plugins` on devmachine02; `edloader.log` shows `chain[0] = edworld`, no `TAKEOVER:`/`MISCONFIGURATION:`; on a CO2 world > 2500 km, `edworld.log` has `clouds: the planet of radius N m is CarbonDioxide` and a `turns in X h` line; a ground screenshot shows clouds. Capture: logs + screenshot on issue #1 by Cowork.

## Likely files
edworld: `edplugin_common.commit`, `CLAUDE.md`, `doc/fork-notes.md`, `claude/reports/2026-12-03-w0-build-and-run.md`. edplugin_common: `cmake/edplugin_common.cmake`. Nothing under edworld `src/`, `shaders/`, `cmake/`, `CMakeLists.txt`.

## Verification
1-5 inside the wave on the runner, outputs in the report. 6 by diff on the PR. 7 by Cowork after merge.

## Stop-and-ask if
- The LLVM download is blocked (no network from the runner to github.com releases): stop, name the URL.
- The junction trick fails the toolchain's `IS_DIRECTORY` checks (`clang-cl-msvc-sdk.cmake:12`): stop; do not copy 10 GB of SDK.
- A build error inside upstream `src/` or `shaders/`: do not patch; report it with the compiler line.
- Anything needs admin or a VS Installer run.

## Model
Opus (grind).
