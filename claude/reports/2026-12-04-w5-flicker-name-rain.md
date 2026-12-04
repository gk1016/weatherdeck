# Report: 2026-12-04 WEATHERDECK W5, menu flicker (measured), our own name on screen, rain that reads as rain

Plan: `claude/plans/2026-12-04-w5-flicker-name-rain.md`. Run headless on the EVO-X2 Windows side, checkout
`C:\lanes\weatherdeck`, branch `code/w5-flicker-name-rain` cut from main `d5fa396`. Toolchain as `doc/fork-notes.md`
Toolchain (Windows) records: clang-cl 20.1.8 (`C:\tools\llvm`), `MSVC_ROOT=C:\winsysroot`, edplugin_common at the pinned
`61ee24b`. Nothing here runs the game, so there is no `_shots\uipass\` shot; the evidence is the tests, the log lines of
the real dlls (through `edworld_doc.exe`) and the render_test pictures named below (`test/data/render/`).

## Criteria met

**1. Flicker, measured.** Commit `28410dd`.

- `src/menu_draw_count.h`: per frame (the menu's own `menu_frame` count) the game's draws to the swap chain's back
  buffer, the menu's draws, whether a game draw to the back buffer came after the menu's last one. Histograms, no
  allocation.
- Counted in `build_info_after` (Draw, DrawInstanced) and in the new `menu_after_draw` (DrawIndexed,
  DrawIndexedInstanced, both indirect draws; `guarded_menu_after` in hooks.cc returns at once while the menu is closed).
- Every 5 s while the menu is open, one line:
  `menu draw 5s: frames N, back-buffer draws per frame min/median/max a/b/c, menu draws per frame min/median/max d/e/f,
  frames with 0 menu draws K, game draws to the back buffer after the menu's last draw: frames J`.
- weather_test `menu_draw_counts`: 8 checks, among them the exact line for a three-frame script
  (`frames 3, ... 1/2/4, ... 0/1/2, ... 1, ... frames 1`), the span keeping the frame in progress, over-255 counts.

**2. Flicker, fixed for both candidates.** Commit `e7f2081` (and `82d91e2`, a stray byte in a comment).

- The menu is built once a frame at the label's point into ImGui's foreground list (rendered after the label's
  background list, the same order as before). After the render its buffers are swapped into a kept `ImDrawList` (no
  copy). That draw data is rendered again after every later game draw to the back buffer, by both paths above. The label
  keeps its gate.
- Menu closed: no redraw. `build_info_after`'s gated path tests `menu_kept`; `guarded_menu_after` makes one call to
  `weather_menu_open()` per indexed or indirect draw.
- Cost (`render_test --bench`, AMD 8060S; one redraw of the open menu, 3880 vertices, 6426 indices):

  | picture | GPU | CPU |
  |---|---|---|
  | 7680x2160 (Graham's) | 0.4248 ms | 0.0197 ms |
  | 1920x1080 | 0.063 ms (median of 9 runs) | 0.014 ms |

  The CPU time leaves out the state save and restore. A frame pays this for each game draw to the back buffer after the
  label's point. That count is the `menu draw 5s:` line's back-buffer median minus one, so it is not known before a
  flight (ISSUES W5-2).
- The J residue is documented in `doc/fork-notes.md`, Weather menu redraw and flicker. See Deviations: J cannot see
  ED-UP.

**3. Our name.** Commit `84d3eb1`.

- `VERSION` (0.1.0). `cmake/weatherdeck_version.cmake`, run at each build, writes `gen/weatherdeck_version.h`:
  - the version is VERSION, plus the short commit unless HEAD carries `weatherdeck-v<VERSION>` on a clean tree;
  - `-dirty` only when `git diff HEAD --ignore-cr-at-eol` finds a change;
  - the upstream describe is `git describe --match "v[0-9]*"`.
- edplugin_common is untouched. Its `EDWORLD_VERSION` stays the dll's version resource.
- Corner: `WEATHERDECK <version>`. Off by 3Dmigoto: `WEATHERDECK <version> off: 3Dmigoto before it (...)`.
- The log's first line, from the real dlls (tools/doc.sh's runs):
  - `WEATHERDECK 0.1.0-e7f2081-dirty (edworld v1.3.0-beta.1-38-ge7f2081), read-only d3d11 observer`;
  - in the eht build, `(edworld_eht ...)`.
- The version step checked by hand on the committed tree:
  - clean: `0.1.0-84d3eb1`;
  - a real change: `0.1.0-84d3eb1-dirty`;
  - a temporary tag `weatherdeck-v0.1.0`: `0.1.0` (the tag deleted again);
  - with `core.autocrlf=false` forced and one CRLF file's stat dirtied (git status then shows it modified): ours
    `0.1.0-84d3eb1`, edplugin_common's `v1.3.0-beta.1-84d3eb1-dirty`. That is the phantom Graham saw.
- weather_test `weatherdeck_texts`: 6 checks (the texts, the build's version shape).
- `doc/users.md`: `build_info = 0` hides the corner text, it is read at the start, and the menu still works.
- The setting's texts, `doc/settings.md` and the expected inis follow.

**4. What was detected.** Commit `ae69839`.

- Under the menu's title: `Atmosphere: SulphurDioxide · radius 2892 km · clouds: volume · thin haze`
  (`src/menu_atmosphere.h`).
- The class comes from the kind's table opacity: under 0.4 `thin haze`, under 0.75 `cloud`, else `dense cloud`;
  `not classified yet` for none.
- hooks.cc notes the kind, the radius and volume or flat at each clouds draw for the picture (port 1024 wide or more).
  The menu says `none` when no clouds were drawn in the last 2 s.
- weather_test `detected_line`: 8 checks.
- Pictures regenerated: `weather_menu_480.png`, `weather_menu_1440.png`.

**5. Rain reads as rain.** Commit `6f7aea5`.

- Streak geometry:
  - cells of 1.6 x 1.6 x 4 m: fewer, farther apart near the eye;
  - each streak whole inside its cell, at least `rain_long` 36 times its width;
  - the ray's nearest approach to the streak's line (the old point at the drop's distance turned a streak along the ray
    into a dot).
- Look: neutral grey-blue laid over what is behind by at most 0.55 (lighter only over darker), fading from 40 m to
  150 m. The haze is grey-blue too, at W4's brightness.
- Half size: the least width is 0.75 half-target pixels.
- render_test measures:
  - width: FWHM over row peaks;
  - length: the height of 8-way joined streak pixels;
  - specks: the share of streak pixels in streaks under 3 widths;
  - colour: the streaks' own added light.

  | picture | width px | length px | ratio | specks | added r / g / b |
  |---|---|---|---|---|---|
  | so2_thunder_rain_ground | 2.25 | 48.7 | 21.6x | 0.025 | .0509 / .0562 / .0637 |
  | so2_thunder_rain_ground_half | 4.14 | 55.2 | 13.3x | 0.026 | |
  | so2_thunder_rain_air | 2.21 | 46.6 | 21.1x | 0.015 | .0506 / .0557 / .0629 |
  | so2_thunder_rain_air_half | 4.13 | 52.1 | 12.6x | 0.031 | |

- Half size against full: +1.89 and +1.92 px, so 2 or less (checked).
- Pictures replaced:
  - `so2_thunder_rain_ground.png`
  - `so2_thunder_rain_ground_half.png`
  - `so2_thunder_rain_air.png`
  - `so2_thunder_rain_air_half.png`
- New picture: `so2_thunder_rain_air_moving.png`, 200 m/s forward at 1.2 km, half size. Its streaks slant out from the
  view's middle; 37885 streak pixels.
- Remade (rain on): `water_ground_rain_overcast.png`.
- Viewed by me; **Cowork judges by eye before merge.**

**6. Byte-identical-off, suites, docs.** Commit `8d51b29`.

- Byte-identical-off: main's render_test (`build/w5base`, built from `d5fa396` at the start) against this one. 55 of
  main's 62 pictures are byte for byte the same. The 7 others all have rain on or are the menu:
  - the four rain pictures;
  - `water_ground_rain_overcast.png`;
  - `weather_menu_480.png` and `weather_menu_1440.png`.
- Corner text is not in any picture.
- Cost, everything else: `render_test --bench 1920 1080`, median of 9 runs against main. All 38 scenes are within
  +-0.022 ms:
  - co2 ground_rain +0.022;
  - argon ground_storm_bolt +0.019;
  - co2 ground_storm_rain -0.005;
  - argon ground_storm_rain -0.002;
  - ground_off -0.002 / +0.001.
- Suite: `EDWORLD_SKIP_TEST_APP=1`, the wine stand-in, `tools/test.sh build/edworld-release build/w5/suite`:

      --- test_app: not run (EDWORLD_SKIP_TEST_APP=1)
      render: 63 picture(s) in pictures; 63 compared with a reference, 0 different
      --- weather: ok
      === doc: PASSED
      === overall: PASSED

  render.out 181 ok, 0 FAIL; weather.out 147 ok, 0 FAIL. `C:\Users\Graham\Saved Games` is the same before and after.
- Docs:
  - `doc/users.md`
  - `doc/clouds.md`
  - `doc/fork-notes.md`: the menu redraw and how to read the line, the version step
  - `doc/settings.md`
  - `ISSUES.md`: W5-1..W5-5

## Criteria not met

None by test. Not provable here:

- 2's final proof is the `menu draw 5s:` lines from Graham's next flight with the menu open (ISSUES W5-1).
- 5 waits for Cowork's eye.

## Deviations from the plan, and where it contradicts the code

- **J and ED-UP.** The plan reads "J > 0 with this fix" as ED-UP writing after us. ED-UP sits below edworld in the
  chain and issues its own draws to the real d3d11, past edworld's hooks, so J can never count them. With the fix, J
  counts only frames where a redraw was skipped (no kept data yet, a back buffer of another size). Smallest faithful
  reading: J and K are counted as worded. fork-notes says the ED-UP residue shows as **a flicker with J = 0**, with that
  log line to look for.
- **Which draws reach the menu.** `build_info_after` was called from Draw and DrawInstanced only. Counting "every game
  draw to the back buffer" needed the indexed and indirect draws too. The hooks have the context and device there, so
  the stop-and-ask did not apply: a menu-open-only call (`guarded_menu_after`) was added to DrawIndexed,
  DrawIndexedInstanced and both indirect hooks. The label's gate and the frame count are unchanged (those draws neither
  open a frame nor mark "another target").
- **"Menu closed: no added work".** There is no draw and no `OMGetRenderTargets`. What remains is one call to
  `weather_menu_open()` per indexed or indirect draw.
- **Version form.** Not from a tagged clean tree: `0.1.0-<hash>`, with `-dirty` for real changes only. The tag is
  `weatherdeck-v<VERSION>`, not `v<VERSION>`, so upstream's describe and edplugin_common's version step never pick
  ours. The step lives in `cmake/` (the plan's "a small cmake/version step"); no edplugin_common change was needed.
- **Log line in the eht build.** It reads `(edworld_eht <describe>)`, so the line still tells the two builds apart.
- **Rain's haze** became grey-blue as well (same brightness). The cream haze under the streaks kept the old look.
- **Files.** Criterion 1 touched panel_patch.h beside panel_patch.cc. Criterion 3 touched settings_log.cc and the
  expected inis, because the `build_info` text names WEATHERDECK. These are inside the plan's scope (docs, tests).
- **History.** C1 was re-committed once before any push: an edit script had put a NUL byte into hooks.cc, which made git
  store the file as binary. Commit `82d91e2` fixes the same kind of slip (a 0x08 byte) in render_test.cc.

## New issues (also in ISSUES.md)

- **W5-1 (MED, needs Graham's flight):** the flicker fix is proved only by the in-game `menu draw 5s:` lines; J cannot
  see ED-UP.
- **W5-2 (OBS):** redraw cost 0.42 ms GPU per redraw at 7680x2160, times the back-buffer draws after the label's point.
- **W5-3 (LOW):** `src/runtime.h` carries a 0x08 byte in a comment since W4 (acfb598).
- **W5-4 (OBS):** flying forward, streaks are capped at the cell (1.44 m); the fixed distances (W4-4) remain.
- **W5-5 (OBS):** far from a planet the Atmosphere line keeps the last kind with `clouds: none`.

## What's left / needs Graham

1. Fly with the menu open (5120x1440 or 7680x2160) and send the `menu draw 5s:` lines:
   - flicker gone: done;
   - flicker with J = 0: drawing edworld cannot see (ED-UP), as fork-notes says;
   - also watch the frame time with the menu open (W5-2).
2. Check the corner reads `WEATHERDECK 0.1.0-<hash>` with no `-dirty`, and the log's first line.
3. The menu's `Atmosphere:` line on the SulphurDioxide planet should say `thin haze`.
4. Cowork: the rain pictures above, by eye.
5. Releases: tag `weatherdeck-v0.1.0` only on instruction.
