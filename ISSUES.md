# edworld — issue ledger

Permanent ledger for the app. Every session touching it starts here.
Append new findings; never re-file. Closed items stay closed, with their
evidence screenshot name. Evidence lives in `_shots\uipass\`.

Severity: HIGH (core loop broken) · MED (wrong but has a workaround) ·
LOW (cosmetic / polish) · OBS (observation, not confirmed a defect).

---

### OPEN

**W0-1 (MED)** test_app.exe run natively writes a made-up `Status.json` into the real
`%USERPROFILE%\Saved Games\Frontier Developments\Elite Dangerous\` (`test/test_app.cc:2101-2113`); under
wine that path is the throwaway prefix. On a machine with the game it would overwrite the live file. Found
2026-12-03 in the W0 wave on the EVO-X2 (no game there; the folders the test made were removed). Workaround:
never run test_app where the game is installed. Fix needs edworld's state path redirectable for the test
(it uses `SHGetKnownFolderPath(FOLDERID_SavedGames)`, `src/game_state.cc:639`, not USERPROFILE).

**W0-2 (OBS)** test_app's "the game's draws reached the runtime's re-pointed entries" fails natively in
both builds: the test patches a second bare device's context table, which Windows' d3d11 does not share
with the game's context (private table per context; shared under wine). Test premise, not an edworld
defect. doc/fork-notes.md, Toolchain (Windows).

**W0-3 (OBS)** tools/test.sh under Git Bash: Git for Windows' grep 3.0 strips `\r` before matching, so
the ini check "made when there is none, all comments" fails; doc.sh's settings.md check fails on CRLF
from `core.autocrlf=true`. Harness artifacts; the files are right.

**W1-1 (OBS)** The weather menu's keys reach the game too (by design: `GetAsyncKeyState`, no WndProc/Present hook;
doc/fork-notes.md, Weather menu input). While the menu is open, Up/Down/Left/Right, Enter and Backspace also do what
the game binds them to, and the default `menu_key = F10` is, as far as known here, the game's screenshot key. Found
2026-12-03 in the W1 wave by reading, not seen in game. To check on the game box; `menu_key` moves it.

**W1-2 (OBS)** A fault in the weather menu logs two lines, not the plan's one: edplugin_common's guard_t says the
fault (`menu: ... (1 of 1)`) and then `menu: off for this session (the limit of faults, 1 fault(s))`. The menu is off
after it and the game draws on, as asked. Library behaviour, the same for every guard (build_info's too).

**W1.1-1 (OBS)** The weather menu's frame count (W1.1 criterion 3, `build_info_after`) has no Present to key on: a
frame begins at the first draw to the back buffer after a draw to another target (or 4 ms after the last). A game frame
that draws to another target between two draws to the back buffer counts as two, so the keys are read twice in it
(harmless for the edge detector, which compares with the last read). Only a Present hook closes it; the plan forbids
one. Found 2026-12-03 in the W1.1 wave by reading.

**W1.1-2 (OBS)** When the menu's save finds the player's own change of the key (W1.1 criterion 1), the log has the
menu's `menu: <key> <value>` line for the value it then does not write, followed by `settings: <key> changed in ...:
its value there kept, the menu's not written` and the `settings: read again` line with the file's value. Correct, but
the first line alone reads as saved. Found 2026-12-03 in weather_test's log.

**W2-1 (OBS)** Snow, and now rain, are drawn in the volume pass, so at half size whenever the clouds are
(`ps_main` composites `snow_along`; `clouds_up.hlsl` lays the half target over the picture with a depth-aware tent).
The W2 plan took snow to be drawn at full size; it is not, and never was. Rain's streaks therefore go through the same
upscale: thin streaks may soften. render_test draws at full size only (its bench draws half size, no picture). Not
seen in game. Found 2026-12-03 in the W2 wave by reading.

**W2-2 (OBS)** The ground fog's ground is the eye's height over the ground from Status.json (on foot, or a craft's
altitude measured from the ground); without one (altitude from the mean radius, Flags bit 29) the planet's mean
radius stands in. Standing on terrain below the mean radius then puts the eye inside the fog's densest part, and a
level ray keeps that density out to the scene depth. Also the fog is unlit at night (it only darkens). Found
2026-12-03 in the W2 wave by reading; to judge in game.

**W3-1 (OBS)** The lightning's light is worked out once per ray (`lightning_along`, in `ps_main`): from where the ray
comes nearest each flash in the layer, times the cover the clouds' march found on that ray, not step by step by the
density along it. Any code after the march inside `clouds_along` moved one channel of one pixel of `water_limb.png` by 1
(fxc rescheduling), breaking the plan's byte-identical-off; outside it the 42 earlier pictures stay byte for byte. The
cost: a flash lights a ray's whole cover by its nearest point, so a thin cloud near a flash glows as a thick one would
by its alpha only. Found 2026-12-03 in the W3 wave; the look is for the game.

**W3-2 (OBS)** A flash about the eye (lightning 2, 3; 1 in storms) is placed by the shader from the ground under the eye
each frame (`flash_at` east/north radians), so during its 0.1..0.5 s it moves with the eye: nothing on foot, a few
hundred metres at orbital speed. The CPU does not know the eye's place in the planet's frame (Status.json's latitude
and longitude are not tied to the shader's frame). Storm flashes are fixed in the planet's frame. Found 2026-12-03 in
the W3 wave by design.

**W3-3 (OBS)** The flash's brightness (`flash_light` 400 in the game's units, about the star's level, times
`frame_rows[90].y`) and the dust's look were tuned on render_test pictures only, which have a fixed exposure; the game
adapts its exposure at night. To judge in game: `lightning_gain` moves it. Found 2026-12-03 in the W3 wave.

**W4-1 (MED, needs Graham)** The W4 plan's storm deck floor ("about 1.5-2 km over the ground under the eye") and its
pictures "from 3 km under the deck" disagree: with the floor at 1.75 km (`storm_deck_base_m`) an eye at 3 km is inside
the deck, which from there is grey all round. Graham's first flight was at ~3.4 km, so under Storm/Thunderstorm he would
fly in cloud and see the rain and bolts only below 1.75 km. W4 took the pictures "from the air" at 1.2 km and kept one at
3 km (`so2_storm_3km_day.png`, `co2_storm_3km_day.png`) to show it. One constant to change if the floor should sit over
the usual flying height. Found 2026-12-04 in the W4 wave.

**W4-2 (OBS)** The storm deck's floor is over the planet's mean radius, not the ground under the eye: the CPU does not
know the eye's distance from the planet's centre, and `fog_eye_m` (Status.json's altitude) is only sent while `fog` is
on (hooks.cc, untouched in W4). On high ground the deck is lower over you, at the ground where the terrain stands 1.75 km
over the mean radius. The rain shafts and the bolts reach down to the same mean radius when the fog is off. Found
2026-12-04 in the W4 wave by design.

**W4-3 (OBS)** Cost under the storm deck (render_test --bench, 1920x1080 at half size, AMD 8060S): from the ground the
deck alone is +1.18 ms on carbon dioxide (ground_storm 4.597 against ground_off 3.422) and +0.18 ms on argon: denser and
lower, the march finds cloud at every step. Rain with its shafts is +0.36..0.51 ms over W3's rain (streaks to 150 m and a
32-step march for the shafts). Everything off: at most +0.067 ms. Found 2026-12-04 in the W4 wave.

**W4-4 (OBS)** Rain's streaks are looked for at 12 distances the same for every pixel (no per-pixel start, which broke
them into dots), so a far streak is at most a cell (0.8 m) long: dashes beyond ~50 m. The streaks do not take the frame's
noise shift (`clouds_noise_time`). Whether the fixed distances show as bands when moving is for the game. Found
2026-12-04 in the W4 wave.

**W4-5 (OBS)** The W4 pictures are 1920x1080 PNGs (15 of them, 16 MB in `test/data/render/`), as the plan asks for
that size; the checkerboard ground behind them compresses poorly. If the repository's size matters, they could move to
a smaller size or out of the references. Found 2026-12-04 in the W4 wave.

**W5-1 (MED, needs Graham's flight)** The menu flicker's fix (W5 criterion 2: the menu drawn again after every game draw
to the back buffer that edworld's hooks see) is proved only by the `menu draw 5s:` lines of a flight with the menu open.
The W5 plan reads "J > 0 with this fix" as ED-UP writing after us; J cannot see ED-UP: a plugin below edworld in the
chain issues its draws to the real d3d11, past these hooks, and every hooked draw kind now redraws, so J counts only
frames where a redraw was skipped (no kept draw data yet, a back buffer of another size). The residue to look for is a
flicker with J = 0 (doc/fork-notes.md, Weather menu redraw and flicker). Found 2026-12-04 in the W5 wave by reading.

**W5-2 (OBS)** Cost of the menu's redraw while it is open: one redraw is 0.42 ms GPU at 7680x2160 (Graham's picture,
`half target 3840x1080 for a picture of 7680x2160`) and 0.06 ms at 1920x1080 on the AMD 8060S, CPU 0.02 ms plus the
state save and restore; a frame pays that for each game draw to the back buffer after the label's point (the `menu draw
5s:` line's back-buffer median minus one), not known until a flight. Menu closed: no draw; one call returning false per
indexed or indirect draw. Found 2026-12-04 in the W5 wave (`render_test --bench`).

**W5-3 (LOW)** `src/runtime.h` has a 0x08 (backspace) byte in a doc comment where `///\brief` was meant (from the W4
commit acfb598, the `dust_tint` comment); the compiler reads it as comment text. W5 made the same slip in
`test/render_test.cc` and a NUL in `src/hooks.cc` (edit scripts through a shell that ate one backslash level), both fixed
before push. One byte to fix in runtime.h when that file is next touched. Found 2026-12-04 in the W5 wave by a scan of
the sources for control bytes.

**W5-4 (OBS)** Rain's streaks stay whole inside their cell (1.6 x 1.6 x 4 m): flying forward at 200 m/s a streak is at
most 1.44 m long (the cell's width along the way), which reads as rain in `so2_thunder_rain_air_moving.png` but is
shorter than the 8 m a 0.04 s blur would give. The 12 fixed distances (W4-4) remain. Found 2026-12-04 in the W5 wave.

**W5-5 (OBS)** The menu's `Atmosphere:` line keeps the kind and radius of the last clouds drawn for the picture; far from
a planet it reads `clouds: none` with that planet's kind still named (the kind is read with the clouds' draw). Found
2026-12-04 in the W5 wave by design.

### CLOSED

**W1-3 (MED)** tools/test.sh has no way to leave test_app out, so in a lane that forbids writes outside the checkout
the whole suite cannot run as written (W0-1: test_app writes `Saved Games\...\Status.json`). The W1 wave ran it once
by mistake (a copy meant to skip test_app did not, CRLF); the folder it made held only that file and was removed.
Fix: an option or variable in test.sh to skip run_variant, or W0-1's redirect.
  CLOSED 2026-12-03 by W1.1 criterion 9 (commit `4963d93`): `EDWORLD_SKIP_TEST_APP=1` in tools/test.sh, `tools/*.sh`
  LF by `.gitattributes`. Evidence: the W1.1 suite run (`--- test_app: not run (EDWORLD_SKIP_TEST_APP=1)`,
  `=== overall: PASSED`, Saved Games untouched); no screenshot, nothing on screen.

**W2-3 (LOW)** The menu's `fog_height_m` row steps 1 m (Shift: 100 m) over 10..5000: weather_row_t's steps are 1/`per`
with a whole `per`, so no 10 m step without a new row field. Found 2026-12-03 in the W2 wave.
  CLOSED 2026-12-03 by W3 criterion 7: weather_row_t has a `unit` (steps of unit/per); `fog_height_m` steps 10 m, Shift
  100 m, shown in whole metres. Evidence: weather_test `ok  : steps: fog_height_m steps 10 m, Shift 100 m, shown in whole
  metres (W3, ISSUES W2-3)`; the menu picture test/data/render/weather_menu.png (Fog height 300). No game screenshot.
