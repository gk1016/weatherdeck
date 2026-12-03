# 2026-12-03 — edworld fork W0: build it, run it, learn the hook layer

**Goal.** Build `gk1016/edworld` (fork of arturbac/edworld @ 13fa29f) unchanged on the EVO-X2 WSL, run it on the game box under edloader, and document the hook layer well enough that W1 can add an effect of ours.

## Non-goals
No feature of ours. No change to `src/` or `shaders/`. No upstream PR. No pipeline adoption (`bts-repo-init`) until the build is green by hand.

## Context
- Upstream: arturbac/edworld (MIT), arturbac/edplugin_common (pinned by `edplugin_common.commit` = `476ea21`), arturbac/edloader. All three forked to gk1016 2026-12-03.
- Build is Linux-hosted cross: clang-cl + lld-link against an MSVC/SDK tree in `/winsysroot` layout (`edplugin_common/cmake/clang-cl-msvc-sdk.cmake:1-27`), shaders by SDK `fxc.exe` under wine (`edplugin_common/cmake/edplugin_common.cmake:109-123`). `CMakeLists.txt:7-14` demands the sibling clone; `:20-22` refuses anything but clang-cl; `:25` C++23.
- `doc/developers.md` referenced by README:107 does not exist in the tree. README:107-111 is the whole build recipe.
- Hook layer anchors (for the write-up): shader hash on create `src/hooks.cc:4574`; atmosphere shell VS match `:4630` (`src/shader_ids.h:24`); constants read `:1982` (radius VS b1 row 126.x, centre b0 rows 9-11); depth copy `:5479`; re-draw of the shell with own shaders `:5556` (`draw_volume`), `:5699` (`draw_clouds`); kind fingerprint `src/atmosphere_kind.h:421`; shader `shaders/clouds3d.hlsl:1-60`.

## Acceptance criteria
1. On the EVO-X2 WSL runner: `cmake --preset edworld-release && cmake --build build/edworld-release` exits 0 and yields `edworld.dll` + `edworld_eht.dll`. Capture: build log tail + `sha256sum` of both.
2. `tools/test.sh build/edworld-release <scratch>` passes (render tests against `test/data/render/*.png`, bench skipped if no GPU). Capture: its summary lines.
3. On the game box: edloader + our `edworld.dll` in `edloader\plugins`, game starts, `edloader.log` shows `chain[0] = edworld`, no `TAKEOVER:`/`MISCONFIGURATION:`. Capture: the log.
4. Land on a CO2 world >2500 km; `edworld.log` has `clouds: the planet of radius N m is CarbonDioxide` and a `turns in X h` line; a screenshot from the ground shows clouds. Capture: log lines + screenshot.
5. `doc/fork-notes.md` in our main: the toolchain install steps actually used (msvc-wine or equivalent, LLVM version, wine version), and a one-page map of the hook layer citing the anchors above, each confirmed by reading.

## Likely files
None of upstream's. New: `doc/fork-notes.md`, `claude/plans/`, `claude/reports/`.

## Verification
1-2: the WSL runner shell, logs pasted into `claude/reports/2026-12-03-w0.md`.
3-4: game box (devmachine02): `%USERPROFILE%\edloader\logs\*.log` and a screenshot staged to the report.
5: diff of the doc against the anchor lines.

## Stop-and-ask if
- msvc-wine's SDK download needs an interactive licence step, or exceeds 10 GB on the runner.
- The game refuses to start with edloader in the chain alongside ED-UP/EDHM already on the box (order in `edloader.txt` is the first thing to try; a second failure stops).
- Any fault in `edworld.log` (`hooks` guard) on the first run — read it, do not retry blind.

## Model
Opus for the build grind; Fable High for criterion 5.
