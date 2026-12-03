# Report: 2026-12-03 edworld fork W0, build it on Windows, run it, learn the hook layer (rev 3, win-forge lane)

Plan: `claude/plans/2026-12-03-w0-build-and-run.md`. Run headless on the EVO-X2 Windows side, checkout
`C:\lanes\edworld`, branch `code/w0-build-and-run`. No screenshots: nothing in this wave has a screen; the evidence
is command output, quoted below.

## Criteria met

**1. LLVM portable in `C:\tools\llvm`.** `clang+llvm-20.1.8-x86_64-pc-windows-msvc.tar.xz` (939541912 bytes,
SHA-256 `f229769f...e85b107f`, equal to the digest GitHub's API lists for the asset), extracted with Windows'
`tar --strip-components=1`. No installer, no admin.

    clang version 20.1.8
    Target: x86_64-pc-windows-msvc
    Thread model: posix
    InstalledDir: C:\tools\llvm\bin
    LLD 20.1.8

The tarball has no `llvm-ml64.exe`. A copy of `llvm-ml.exe` under that name provides it (see Deviations). Recorded
in `doc/fork-notes.md`. Commit `2302b4e`.

**2. `C:\winsysroot` from junctions, `MSVC_ROOT=C:\winsysroot`.** The toolchain's `IS_DIRECTORY` checks pass (the
configure ran past `clang-cl-msvc-sdk.cmake:12`). `dir C:\winsysroot /s /a:l`:

    Directory of C:\winsysroot\VC\Tools
    03-Dec-26  09:18    <JUNCTION>     MSVC [C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC]
    Directory of C:\winsysroot\Windows Kits
    03-Dec-26  09:18    <JUNCTION>     10 [C:\Program Files (x86)\Windows Kits\10]

Commit `c119662`.

**3. edplugin_common fxc runs natively on a Windows host.** `cmake/edplugin_common.cmake` only: `find_program(wine)`
and the wine launcher with its `Z:` path now apply only when `NOT CMAKE_HOST_WIN32`. On Windows, `fxc.exe` gets the
source by its own path. `cmake/clang-cl-msvc-sdk.cmake` is unchanged. Diff: 1 file, +13 / -4 (cap 40). Commit
gk1016/edplugin_common `f53b3f9` on branch `code/w0-build-and-run`, pushed to the forge with
`FORGE_REPO=gk1016/edplugin_common`.
- edplugin_common PR: https://git.tacops.io/gk1016/edplugin_common/pulls/1
- edworld `edplugin_common.commit` = `f53b3f90920a5419dfbb33094f7329cc2bc5a22b`, commit `dc6f07d`. The pin check
  passes: `gen/edplugin_common_commit.h` reads `"f53b3f9"` with no `-dirty` and no pin warning.
- The edworld PR is the one this report ships in (its URL is printed at the end of the wave).

**4. Build exits 0, both DLLs.** `cmake --preset edworld-release` ran (Clang 20.1.8 MSVC-like, assembler
`C:/tools/llvm/bin/llvm-ml64.exe`, fxc `C:/winsysroot/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe`), then
`cmake --build build/edworld-release`. All 15 fxc steps ran natively. Log tail of the full build (71 steps):

    [68/71] Linking CXX shared library edworld\edworld.dll
    [69/71] Building CXX object CMakeFiles\edworld_eht.dir\src\hooks.cc.obj
    [70/71] Linking CXX shared library edworld_eht\edworld_eht.dll
    [71/71] Linking CXX executable test\render_test.exe
    rc=0

`Get-FileHash -Algorithm SHA256` of the DLLs at the branch head `b068fc4`. They embed the HEAD commit in their
version string, so each commit relinks them:

    0FBE856467B5DEDE42C7195A8D4FCDDE43CDE6F68441A44694FE65B136858E15  edworld\edworld.dll
    5FB129664A04EE8634AE2D94219A05AED35EF2CEA60E49DBAA8DE2A7B0D25A26  edworld_eht\edworld_eht.dll

Upstream's own warnings in `src/` are unused variables and missing field initializers. None is an error, and none
was touched. Commit `c038015` (notes).

**5. Test binaries run natively.** `tools/test.sh` and `tools/doc.sh` ran unchanged under Git Bash, with a
pass-through `wine` and no-op `wineboot`/`wineserver` first on PATH (three files in gitignored `build\wineshim\`,
recorded in fork-notes). Summary lines:
- `render_test.exe`: `render: 38 picture(s) in pictures; 38 compared with a reference, 0 different` /
  `PASSED (0 failure(s))`. It drew on the AMD Radeon 8060S.
- `tools/doc.sh`: every ini check `ok` (18) for both builds. The settings.md check fails on line ends only (below).
- `test_app.exe` (both builds, plain and chained through `fake_next.dll`): every check passes but one,
  `FAILED (1 failure(s))`. The fault cases, the second-device case, the chain/3Dmigoto case, the creator_pass cases
  and the "sessions set aside" counts pass. All four faults (`draw-seh`, `draw-inline`, `draw-cpp`, `thread`) are
  caught and logged in both builds.
- `=== overall: FAILED` from these three wine-vs-Windows differences, none a defect of edworld (fork-notes and
  ISSUES W0-2, W0-3):
  1. "the game's draws reached the runtime's re-pointed entries". The test patches a second bare device's context
     table. Windows' d3d11 gives each context a private table (log: `context 0x233d7a95f78`,
     `its table at 0x233d7a95f80 (private memory...)`), so the game's context never goes through it. Under wine all
     contexts share one table. The `draw-*` fault cases then show FAIL only through test_app's exit code 1.
  2. "made when there is none, all comments". Git for Windows' grep 3.0 strips `\r` before matching. The ini is
     CRLF (239 lines, 239 CRs).
  3. doc.sh "doc/settings.md up to date". The checkout's `core.autocrlf=true` makes it CRLF. With CRs stripped,
     `diff` shows no difference.

Commit `841c784`.

**6. CLAUDE.md tokens filled; fork-notes "Toolchain (Windows)".** CLAUDE.md now has the app description, the build
command, the verify/test command (`bash tools/test.sh build/edworld-release <scratch>`), release path "none yet",
and the runner limits. ISSUES.md title is filled. The Toolchain (Windows) section records every path and version:
LLVM 20.1.8, llvm-ml64, the junctions, MSVC 14.44.35207, SDK 10.0.26100.0 and its fxc, cmake 3.31.6, ninja 1.12.1,
python 3.14, the edplugin_common pin, the build and test commands. Commit `b068fc4`; the diff is on the PR.

## Criteria not met
- **7 (game-box run)**: by design, manual after merge on devmachine02, by Cowork. Not in the wave.
- **5 strictly** (`tools/test.sh` overall PASSED): not met. The cause is the three differences above, not the build.
  Making them pass means changing upstream's test (a premise for item 1) or the script (CR handling for items 2-3).
  Both are outside this plan's likely files and change test behaviour, so this is left to Graham (needs-Graham 2).

## Deviations from the plan
- **The sibling clone came from GitHub upstream, not the forge.** The forge repo is private. The only credential
  here is FORGE_TOKEN, and only `tools/forge.ps1` may read it; forge.ps1 has no fetch. So I cloned
  `https://github.com/arturbac/edplugin_common.git` read-only and checked out the pinned commit `476ea21` (a full
  hash, so the content is identical). I added the forge as remote `forge` and pushed `code/w0-build-and-run` there
  through forge.ps1.
- **`llvm-ml64.exe` is a copy of `llvm-ml.exe`** in `C:\tools\llvm\bin`. The plan assumed the tarball ships
  llvm-ml64; it does not. The toolchain stays unchanged as criterion 3 requires.
- **CLAUDE.md limits differ from the plan's wording.** The plan says "no GPU on the runner, no game". The runner has
  a GPU: render_test drew all 38 pictures on the Radeon 8060S. I wrote "no game on it; it has a GPU ...; test_app
  writes Saved Games". I also corrected the header ("EVO-X2 WSL (forge runner wsl-forge)" to Windows native,
  x2-win-compile) and the Action section's "The runner is WSL Linux". These are stale facts beside the tokens.
- **The final full-suite run is partial**: a rebuild at HEAD, render_test, and doc.sh. I did not rerun test_app
  because it writes outside C:\lanes (below). Its results above come from the 09:20 run, against `src/`, `test/`
  and the edplugin_common pin as they still are. The DLLs differ since then only by the embedded commit string.
- **One forbidden write happened, and I undid it.** The 09:20 test_app run wrote
  `C:\Users\Graham\Saved Games\Frontier Developments\Elite Dangerous\Status.json` (`test/test_app.cc:2101-2113`;
  under wine this path lands in the prefix). The `Frontier Developments` folder was created by that run (creation
  time 09:20:53) and held only that file. I removed it, and nothing else in the profile changed. `Saved Games`
  itself predates the run and remains. No game is installed on this box, so no live data was overwritten.

## New issues (also in ISSUES.md)
- **W0-1 (MED)**: test_app run natively writes a made-up Status.json into the real Saved Games. On the game box it
  would overwrite the live file. Never run test_app where the game is installed.
- **W0-2 (OBS)**: the re-pointed-entries check assumes wine's shared context table.
- **W0-3 (OBS)**: Git Bash grep drops `\r`, and `core.autocrlf` CRLF breaks doc.sh's compare.

## What's left / needs Graham
1. Merge gk1016/edplugin_common PR #1 first, then this one. edworld pins `f53b3f9`, which exists only on that
   branch until merge.
2. Decide on the native test gaps: redirect test_app's Status.json (W0-1), make the re-pointed-entries check
   Windows-aware (W0-2), and handle `\r` in test.sh/doc.sh under Git Bash (W0-3). Upstream test code, so this is
   your call or an upstream PR.
3. Criterion 7, the game-box run on devmachine02 under edloader, by Cowork after merge. Do not run test_app there.
