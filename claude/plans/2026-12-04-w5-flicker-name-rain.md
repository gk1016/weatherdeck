# 2026-12-04 — WEATHERDECK W5: menu flicker (measured), our own name on screen, rain that reads as rain

**Goal.** End the menu flicker with evidence, put WEATHERDECK's own name and version on screen and in the log, show the player what atmosphere was detected, and make rain look like rain.

## Non-goals
No rename of the dll, ini or log files (`edworld.dll`, `edworld.ini`, `edworld.log` stay: edloader's list and upstream merges depend on them). No Present/WndProc hook. No change with overrides off beyond the corner text.

## Context — Graham's second flight, 2026-12-04 13:34Z, devmachine02, W4 build
- Storm deck/lightning: "that fixed it". Still open: the F10 menu flickers although W4 made its box opaque; the corner reads `edworld v1.3.0-beta.1-63b5b23-dirty` and he wants our name; he believes he is not getting the author's volumetric clouds.
- `edworld.log` of that flight: `clouds: the volume is ready`, `half target 3840x1080 for a picture of 7680x2160`, `clouds gpu 5s: ... ms median 3.44`, planet `SulphurDioxide` — the volume path IS running; this kind is the thin-haze class (`doc/clouds.md` table: opacity 0.30, cover 0.45), which is why it does not look like the showcase clouds. The player has no way to see that.
- The menu is drawn inside the corner label's frame: `src/panel_patch.cc:3778-3800` (the once-a-frame gate: `other_target_since`, the 4 ms throttle, `build_info_drawn_qpc`), draw call `:3844`. That gate picks the FIRST draw to the back buffer after draws to other targets; whatever the game (or ED-UP below us in the chain) draws to the back buffer afterwards lands on top of the menu. With an opaque box still flickering, alpha doubling (W4's theory) is ruled out; overdraw or skipped frames are the candidates. Not known which: measure first.
- Version text: `EDWORLD_VERSION` from `edplugin_common_version` (`CMakeLists.txt:116`; git describe in `edplugin_common/cmake/version.cmake:63-65`), used at `src/panel_patch.cc:3803-3805` (corner), `:2987`, and `src/proxy.cc:162` (log's first line). `-dirty` comes from the lane checkout's CRLF/phantom changes; the hash was stale against the head that was built.
- Rain (W4): `shaders/clouds3d.hlsl` `rain_along` `:1140`, constants `:963-965`, `:1135-1138` (`rain_least_px 1.3`, `rain_long 8`). Cowork's read of W4's pictures: pale round flecks, snow-like, blobby through the half-size path.

## Acceptance criteria
1. **Flicker, measured.** While the menu is open, every 5 s one log line `menu draw 5s: frames N, back-buffer draws per frame min/median/max, menu draws per frame min/median/max, frames with 0 menu draws K, game draws to the back buffer after the menu's last draw: frames J`. (Frame = the existing menu_frame count.) By diff + a unit test of the counter.
2. **Flicker, fixed for both candidates.** While the menu is open it is redrawn after EVERY game draw whose target is the swap chain's back buffer (the box is opaque, so repeats are idempotent), not only at the label's once-a-frame point; the label itself keeps its gate. The redraw is cheap: the ImGui draw data is built once per frame and re-rendered. Cost with the menu open reported (bench or the GPU timer); menu closed: no added work (by diff). If criterion 1's line on Graham's box later shows J > 0 with this fix, the residue is ED-UP writing after us: documented as such in `doc/fork-notes.md` with the log line to look for.
3. **Our name.** Corner text `WEATHERDECK <version>`; version from a `VERSION` file at the repo root (start `0.1.0`), plus the short commit only when the build is not from a tagged clean tree; never `-dirty` for line-ending-only differences (compare with `git diff --ignore-cr-at-eol --quiet` or equivalent in the version step — in our tree, not by editing edplugin_common unless needed, then as a PR there). The log's first line: `WEATHERDECK <version> (edworld <upstream describe>), read-only d3d11 observer`. The off-by-3Dmigoto text renamed likewise. `doc/users.md` says `build_info = 0` hides the corner text (it is at_start) and that the menu still works.
4. **What was detected.** The menu's header shows one line: `Atmosphere: <Kind> · radius <km> · clouds: volume|flat|none · <class>` where class is `thin haze`, `cloud`, or `dense cloud` from the kind's table opacity (< 0.4, < 0.75, else), or `not classified yet`. Render picture of the menu regenerated.
5. **Rain reads as rain.** Streaks: long and thin (on-screen length at least 12x width at typical fall speed, slanted by the eye's motion and the wind), neutral grey-blue translucent (not cream), brighter only against dark; fewer, larger-spaced streaks near the eye with depth fade to the shafts; no round specks at rest (a still eye sees vertical streaks). Half-size path: streak width after upscale no more than 2 px wider than at full size. New pictures replacing W4's `so2_thunder_rain_{ground,air}{,_half}.png` and a moving-eye variant (200 m/s forward). Cowork judges these by eye before merge.
6. Byte-identical-off for scene pictures with overrides off (the corner text is not in them); suites pass (`EDWORLD_SKIP_TEST_APP=1`); docs; report with the cost numbers and picture names.

## Likely files
`src/panel_patch.cc`, `src/hooks.cc` (the back-buffer draw points), `src/weather_menu*.{h,cc}`, `src/proxy.cc`, `CMakeLists.txt` + a small cmake/version step, `VERSION`, `shaders/clouds3d.hlsl`, `src/clouds_values.h` (kind/class to the menu), tests, pictures, `doc/`.

## Verification
1, 3, 4: tests + diff + menu picture. 2: diff, cost. 5: pictures, viewed. Final proof of 2 is the `menu draw 5s` line from Graham's next flight.

## Stop-and-ask if
- Re-rendering the menu per back-buffer draw needs state the hooks do not have at those points (then: describe which draw hooks see the back buffer and which do not).
- The version step cannot avoid `-dirty` without changing edplugin_common's `version.cmake` semantics for upstream builds.

## Model
Opus.
