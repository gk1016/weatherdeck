# 2026-12-03 — edworld fork W0: build it, run it, learn the hook layer (rev 2, forge lane)

**Goal.** Build `gk1016/edworld` (fork of arturbac/edworld @ 13fa29f) unchanged on the EVO-X2 WSL forge runner, run it on the game box under edloader, and document the toolchain and the hook layer so W1 can add an effect of ours.

## Non-goals
No feature of ours. No change to `src/` or `shaders/`. No upstream PR. No release lane.

## Context
- Record is the forge (git.tacops.io/gk1016/edworld); GitHub is a mirror. Lane issue #1. This is the first wave through the Linux forge lane (`.gitea/workflows/code-wave-forge.yml`, config `.gitea/forge-lane.env`): the wave itself is part of what is being proven.
- Upstream pins: `edplugin_common.commit` = `476ea21` (sibling clone required, `CMakeLists.txt:7-14`); clang-cl only (`CMakeLists.txt:20-22`); C++23 (`:25`); CMake ≥ 3.29 (`:4`); shaders via SDK `fxc.exe` under wine (`edplugin_common/cmake/edplugin_common.cmake:109-123`); MSVC+SDK tree in `/winsysroot` layout via `MSVC_ROOT` (`edplugin_common/cmake/clang-cl-msvc-sdk.cmake:1-27`). README:107-111 is the whole upstream recipe; `doc/developers.md` it cites does not exist.
- Runner state verified 2026-12-03: Ubuntu 24.04, cmake 3.28.3 (too old), no clang-cl/lld-link/llvm-rc/llvm-ml64, no wine, no ninja, no MSVC tree, 225 GB free. Userland installs are the path (no sudo assumed): LLVM release tarball under `~/ci-home/llvm`, `pip install --user cmake ninja`, msvc-wine (`vsdownload.py`) into `~/msvc`. wine has no userland install: `sudo -n apt-get install -y wine64` — if `sudo -n true` fails, that is a stop-and-ask (criterion 1 then stops at the shader step).
- Hook-layer anchors for the write-up: shader hash on create `src/hooks.cc:4574`; atmosphere-shell VS match `:4630` (`src/shader_ids.h:24`); constants read `:1982` (radius VS b1 row 126.x, centre b0 rows 9-11); depth copy `:5479`; redraw with own shaders `:5556` `draw_volume`, `:5699` `draw_clouds`; kind fingerprint `src/atmosphere_kind.h:421`; shader `shaders/clouds3d.hlsl:1-60`.

## Acceptance criteria
1. Toolchain bootstrapped in userland on the runner and recorded: `doc/fork-notes.md` lists each tool, version and install path actually used (LLVM, cmake, ninja, msvc-wine SDK version, wine). Capture: the doc + `clang-cl --version`, `cmake --version`, `wine --version` output in the report.
2. `edplugin_common` cloned beside the checkout from the forge (`gk1016/edplugin_common`) at `476ea21`; `cmake --preset edworld-release && cmake --build build/edworld-release` exits 0 and yields `edworld.dll` + `edworld_eht.dll`. Capture: build log tail + `sha256sum` of both in the report.
3. `tools/test.sh build/edworld-release <scratch>` passes (render tests vs `test/data/render/*.png`; bench skipped without a GPU). Capture: its summary lines.
4. `CLAUDE.md` TODO tokens filled for this repo (app name, build/test commands from criterion 2-3, release path "none yet", WSL limits "no GPU, no game"). Capture: diff.
5. `doc/fork-notes.md` also carries a one-page map of the hook layer citing the anchors above, each confirmed by reading the line.
6. Game-box run (manual, after the PR merges — not part of the wave): edloader + our `edworld.dll` in `edloader\plugins` on devmachine02; `edloader.log` shows `chain[0] = edworld`, no `TAKEOVER:`/`MISCONFIGURATION:`; on a CO2 world > 2500 km, `edworld.log` has `clouds: the planet of radius N m is CarbonDioxide` and a `turns in X h` line; screenshot from the ground shows clouds. Capture: logs + screenshot attached to issue #1 by Cowork.

## Likely files
New: `doc/fork-notes.md`, `claude/reports/2026-12-03-w0-build-and-run.md`. Edited: `CLAUDE.md`. Nothing under `src/`, `shaders/`, `cmake/`, `CMakeLists.txt`.

## Verification
1-3: run on the runner inside the wave; outputs pasted into the report. 4-5: diff on the PR. 6: Cowork, on the game box, after merge.

## Stop-and-ask if
- `sudo -n true` fails and wine is absent: stop at the shader step, commit the toolchain notes so far, open the draft PR with `## Stopped` naming the exact line: `sudo apt-get install -y wine64` on the EVO-X2 WSL.
- msvc-wine's download needs an interactive licence step or exceeds 15 GB.
- Any build error inside upstream code (not the toolchain): do not patch `src/`; report it.

## Model
Opus (grind); Fable High for criterion 5.
