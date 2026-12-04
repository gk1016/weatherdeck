# Report: 2026-12-03 WEATHERDECK W3, lightning, dust storms, W2 follow-ups

Plan: `claude/plans/2026-12-03-w3-lightning-dust.md`. Run headless on the EVO-X2 Windows side, checkout
`C:\lanes\weatherdeck`, branch `code/w3-lightning-dust` cut from main `6439c96`. The build used clang-cl 20.1.8
(`C:\tools\llvm`), `MSVC_ROOT=C:\winsysroot`, and edplugin_common at the pinned `61ee24b`. Nothing here runs the game,
so there is no `_shots\uipass\` shot. The evidence is the tests and the render_test pictures named below.

Byte-identical-off was checked the same way for every criterion: the pre-W3 `render_test.exe` (built from `6439c96`
at the start of this run) and the new one draw their pictures in the same run, and `cmp` compares them. At the end,
41 of the 41 scene pictures that existed before W3 are byte for byte the same. The 42nd, `weather_menu.png`, is
replaced on purpose by criteria 3, 5 and 7.

## Criteria met

**1. Lightning.** Commit `176c86b`.

- `lightning` (live, 0..3, default 0) and `lightning_gain` (live, 0..3, default 1), clamped in `clouds_settings_held`.
- New `src/lightning.h` schedules the flashes on the CPU. A flash comes from a hash of the planet's radius, a 0.25 s
  slot of the clouds' clock, and its source. Sources:
  - each storm of the planet, with a flash in its inner half;
  - the sky about the eye, with a flash within 40 km of the ground under it.
- Rates in flashes a minute: a storm 6, about the eye 4 (at 3: 20 and 15). With 1, the flashes about the eye light
  only where the ray's middle is in a storm.
- Each flash lasts 0.1..0.4 s: a strike and one or two re-strikes, each rising in 4 ms and dying in 35 ms.
- The four brightest live flashes go to the shader as direction, size and power now (cbuffer 134, 136..155).
- Shader: `lightning_along` in `ps_main` adds a blue-white light about each flash point, a third of the way up the
  layer. The light falls off as a Gaussian of 0.8 times the layer's thickness, held to 2..8 km. It is scaled by the
  cover the march found and does not multiply the star's light, so it shows at night.
- Unit tests (weather_test):
  - deterministic;
  - 44 flashes in 10 min about the eye at 1 (bounds 20..60), 136 at 3, 0 at 0, 63 for a storm at 1;
  - the shape of each flash;
  - at most four live, the brightest first;
  - lightning 0 leaves the values 0.
- New pictures:
  - `ammonia_ground_lightning_night.png`: from under the deck at night, light 0.0198 against 0;
  - `ammonia_orbit_storm_lightning.png`: from orbit over a storm at night, light 0.0538 against 0.
- Lightning 0: byte-identical.

**2. Dust.** Commit `c2955ab`.

- `dust` (live, 0..1, default 0) and `dust_tint` (live, RRGGBB, default grey-tan `A8957A`).
- `dust_along` runs the fog's way and integral: to the scene depth, the ground's sphere or 200 km, in 8 pieces, near
  the ground only.
- Height: 3 x `fog_height_m`. Dust 1 is 500 m to see at the ground.
- Each piece's density is noised by 1.2 km patches (0.3..1.7 x the mean). The patches are blown about the planet's
  axis with `cloud_wind_seconds` at `cloud_wind_low`.
- It is lit by the star in `dust_tint` (cbuffer 156..159).
- New picture `co2_ground_dust.png`, which uses the near depth of criterion 6. Checks:
  - cover 0.64 against 0.063 without;
  - it moves in 2 min;
  - with fog;
  - with `clouds_by_kind` 0.
- Dust 0: byte-identical.

**3. Menu rows and presets.** Commit `754167a`.

- Rows `lightning` (shown as None/Storms/Thick cloud/Frequent), `lightning_gain`, `dust`.
- `Storm` gains lightning 1.
- New presets:
  - `Thunderstorm`: precipitation 3, fog 0.3, lightning 3, cyclones 1, intensity 2;
  - `Dust storm`: dust 0.8, intensity 0.5.
- weather_test checks the presets, the rows, the names and set/read.

**4. W2 finding 1, overrides with `clouds_by_kind = 0`.** Commit `082246b`.

- When the kind's clouds are not drawn (`clouds_by_kind` 0 or no kind known) and an override is on (rain, forced snow,
  fog, dust, lightning), `clouds_values` gives the planet the clouds are for as `override_radius` and `override_fade`
  (cbuffer 132..133).
- The shader's `override_weight` gates the snow/rain, the fog and the dust on it. The lightning comes from the CPU
  values, with no storms on this path.
- weather_test: with every override off, the values with `clouds_by_kind` 0 equal an unknown kind's (the pre-W3 early
  return), 132/133 zero. render_test with `clouds_by_kind` 0: the fog, the rain, the forced snow and the dust are drawn.
- Byte-identical off: 42 of 42 at that commit.

**5. W2 finding 2, the menu scrolls.** Commit `12ab202`.

- `draw_menu_view` takes the HUD part's bottom: the picture's height less 1.5 x the text size.
- `menu_window` shows as many lines as fit with the keys' help in view. The selected line is kept near the middle, and
  `^ n more` / `v n more` mark the hidden lines.
- Tested by static_asserts and a weather_test sweep over every slot count and selection.
- Pictures:
  - `weather_menu_480.png` (640x480): scrolled, 6 hidden above and 2 below, the Snow line selected;
  - `weather_menu_1440.png` (960x1440): all lines.

**6. W2 finding 3, the fog fixture gets near depth.** Commit `74079ba`.

- render_test makes a depth of a ground plane 2 m under the eye and a box 200 m ahead.
- New picture `water_ground_fog_near.png`: the ground and the box are drawn behind the fog and fade with distance.
- Checks:
  - the fog at the box is 0.243 against 0.916 at far depth behind it (asserted under half);
  - the ground under 20 m gets 0.019 and past 300 m gets 0.932 (asserted less).

**7. W2 finding 4, labels; `fog_height_m` steps (ISSUES W2-3).** Commit `0f57ae4`.

- `weather_row_t` gains a `label` and a step `unit`.
- Each line shows its label (Precipitation, Precip. amount, Fog, Fog height, Lightning, Lightning strength, Dust, ...)
  with the ini key small (0.8 x) beside it.
- `fog_height_m` steps 10 m (Shift 100 m) and is shown in whole metres.
- weather_test checks the labels and the steps. ISSUES W2-3 is closed.

**8. Cost, docs, build, tests.** Commit `1886642`.

- `doc/clouds.md` "Overrides (not physical)" covers lightning, dust and the `clouds_by_kind` 0 path.
- `doc/users.md` covers the menu (presets, labels, scrolling) and the overrides.
- `doc/fork-notes.md` records the cbuffer growth 132 -> 160 floats and the size checks:
  - `static_assert(clouds_value_count % 4 == 0)`;
  - the array asserts in `hooks.cc`;
  - render_test's RDEF read: `ok  : render: clouds3d.hlsl's cbuffer `clouds` is clouds_value_count (160) floats`.
- `doc/settings.md` and `test/data/ini/*` were regenerated.

### Cost

Measured with `render_test --bench 1920 1080` on the runner GPU (AMD Radeon 8060S, vendor 1002 device 1586), at half
size as the game draws it. Each figure is the median of three runs, in ms.

Everything off, before W3 (`6439c96`) and after:

| scene | co2 before / after | argon before / after |
|---|---|---|
| orbit_day_2R | 1.735 / 1.723 | 0.958 / 0.963 |
| orbit_night_2R_k7 | 2.078 / 2.138 | 1.582 / 1.580 |
| inside_day | 4.242 / 4.202 | 3.805 / 3.793 |
| orbit_day_2R_no_aurora | 1.726 / 1.725 | 0.828 / 0.831 |
| orbit_night_2R_no_aurora | 1.586 / 1.577 | 0.994 / 0.997 |
| inside_aurora_k7 | 5.570 / 5.538 | 3.560 / 3.532 |
| inside_aurora_no_aurora | 0.969 / 0.963 | 0.683 / 0.676 |
| ground_off | 3.367 / 3.365 | 3.222 / 3.271 |
| ground_rain | 3.683 / 3.650 | 3.538 / 3.557 |
| ground_fog | 3.411 / 3.411 | 3.305 / 3.312 |
| ground_rain_fog | 3.668 / 3.701 | 3.543 / 3.553 |

The largest increase with everything off is +0.060 ms (co2 orbit_night_2R_k7, single runs 2.078..2.218). That is under
the +0.1 ms stop-and-ask. Run-to-run spread on this GPU is about ±0.05 ms.

Each new effect on (after W3):

| scene | co2 | argon |
|---|---|---|
| ground_off (reference) | 3.365 | 3.271 |
| ground_dust (0.8) | 3.617 (+0.25) | 3.498 (+0.23) |
| ground_lightning (3, a flash live) | 3.433 (+0.07) | 3.266 (+0.00) |
| orbit_day_2R_lightning (1, a flash live; reference orbit_day_2R) | 1.770 (+0.05) | 0.976 (+0.01) |
| ground_everything (rain, fog 0.5, dust 0.8, lightning 3) | 3.934 (+0.57) | 3.802 (+0.53) |

The lightning costs something only while a flash is live: with none live, `dot(flash_power, 1) = 0` skips it.

### Tests

Full suite: `EDWORLD_SKIP_TEST_APP=1` with the wine stand-in, `tools/test.sh build/edworld-release build/w3/suite`.

    --- test_app: not run (EDWORLD_SKIP_TEST_APP=1)
    render: 47 picture(s) in pictures; 47 compared with a reference, 0 different
    --- weather: ok
    === doc: PASSED
    === overall: PASSED

- `render.out`: 110 `ok`, 0 `FAIL`.
- `weather.out`: 112 `ok`, 0 `FAIL`.
- `C:\Users\Graham\Saved Games` still holds only `desktop.ini`.

## Criteria not met

None by test. Not verified: the in-game look of the lightning, the dust and the new menu. The plan leaves these to
Graham.

## Deviations from the plan, and where it contradicts the code

- **"The shader adds, inside the cloud march only, a blue-white light".** This was done first, inside `clouds_along`'s
  march. It broke byte-identical-off: one channel of one pixel of `water_limb.png` changed by 1 with lightning 0. Even a
  block after the march loop inside `clouds_along` did it (fxc rescheduling the march).
  - Smallest faithful reading: the light is worked out in `ps_main` (`lightning_along`) for the ray, from its nearest
    approach to each flash in the layer, times the cover the march found. It is still only where the march found cloud.
  - All earlier pictures are byte for byte again. The cost to the look is ISSUES W3-1.
  - This was not a stop: the stop-and-ask is "byte-identical-off cannot be kept", and it is kept.
- **"Position on the planet (direction from the centre)".** Storm flashes are that. Flashes about the eye
  (lightning 2, 3) are east/north radians from the ground under the eye, told apart by length under 0.5. The CPU does
  not know where the eye is in the shader's planet frame (ISSUES W3-2).
- **"Start time and strength in new cbuffer rows".** The strike envelope (re-strikes) is worked out on the CPU, so it
  is unit-tested. The shader gets each flash's power now (`flash_power`), and w carries the flash's size instead of its
  start time.
- **"Dust drawn through the W2 fog path".** It is the same way and integral but its own function, `dust_along`. Folding
  it into `fog_along` would have risked the fog pictures' bytes. It is composited after the fog.
- **Rates.** "A few per minute at 1 near the eye" is read as 4 a minute about the eye, lit only in a storm at 1, plus 6
  a minute for each storm, so storms seen from orbit flash too.
- **The preset line's range** is now `Left/Right: 7 presets`. Seven names widened the menu past a 640-wide picture.
- **Menu pictures.** `weather_menu.png` (640x600) is replaced by `weather_menu_480.png` and `weather_menu_1440.png`.
- **The lightning picture under the deck uses ammonia, not water.** Water's slow turn puts its weather's overcast on the
  day side, so its night deck is clear. Ammonia's bands are overcast at the equator.
- **`fog`'s description** in the table now says "on any planet whose clouds are drawn" (criterion 4).
- **The cbuffer is filled in `src/clouds_values.h`**, as in W2. `hooks.cc` only had comments changed. No new hook.
- **Stop-and-ask conditions:**
  - the half-size path (`clouds_up.hlsl`) is untouched: the flash is a smooth glow, so no blockiness is expected;
  - byte-identical-off is kept for every criterion;
  - the flat layer's `clouds.hlsl` has its own 4-float buffer, so nothing is shared.

## New issues (also in ISSUES.md)

- **W3-1 (OBS)**: the lightning's light is per ray, by the nearest approach and the ray's cover, not step by step.
- **W3-2 (OBS)**: flashes about the eye move with the eye during their 0.1..0.5 s.
- **W3-3 (OBS)**: the flash brightness (`flash_light` 400) and the dust were tuned on fixed-exposure pictures only.
- **W2-3** is closed (criterion 7).

## What's left / needs Graham

1. Review the new pictures on the PR:
   - `ammonia_ground_lightning_night.png`
   - `ammonia_orbit_storm_lightning.png`
   - `co2_ground_dust.png`
   - `water_ground_fog_near.png`
   - `weather_menu_480.png`
   - `weather_menu_1440.png`
2. In game on devmachine02:
   - lightning 1 in a storm from orbit, and 2/3 under a deck at night: brightness with the game's exposure, and
     whether the per-ray light reads as in the cloud (W3-1);
   - the dust storm preset on the ground: thickness, colour and patches;
   - the menu at 1080p: the small keys' legibility, scrolling in a short window;
   - the Thunderstorm preset.
3. Taste calls that are cheap to change:
   - `flash_light` (400), `flash_reach_layers` (0.8, 2..8 km) and the rates in `lightning_rate`;
   - `dust_most_per_m` (0.006), `dust_cell_m` (1200) and `dust_tint` (A8957A).
