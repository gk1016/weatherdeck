# Report: 2026-12-04 WEATHERDECK W4, storms that read as storms

Plan: `claude/plans/2026-12-04-w4-storm-look.md`. Run headless on the EVO-X2 Windows side, checkout
`C:\lanes\weatherdeck`, branch `code/w4-storm-look` cut from main `6634e37` (code as of `4a4e6d7`). Toolchain as
`doc/fork-notes.md` Toolchain (Windows) records: clang-cl 20.1.8 (`C:\tools\llvm`), `MSVC_ROOT=C:\winsysroot`,
edplugin_common at the pinned `61ee24b`. Nothing here runs the game, so there is no `_shots\uipass\` shot. The evidence
is the tests and the render_test pictures named below (all in `test/data/render/`).

Byte-identical-off was checked as in W3. The `render_test.exe` built from main at the start of this run
(`build/w4base`) and the new one draw their pictures, and `cmp` compares them. At the end, 42 of main's 47 pictures are
byte for byte the same. The other five are remade on purpose, each with an override on or the menu:

- `ammonia_ground_lightning_night.png` and `ammonia_orbit_storm_lightning.png` (lightning on; criterion 3 changed its
  look);
- `water_ground_rain_overcast.png` (rain on; criterion 2);
- `weather_menu_480.png` and `weather_menu_1440.png` (criteria 1, 5, 6).

## Criteria met

**1. Storm deck override.** Commit `4ca2f2c`.

- New live setting `storm` (0..1, default 0). The menu row `Storm deck` sits directly under the preset's line.
- New `src/storm_deck.h`, values only in `clouds_values.h`. It works on the kind's layer, and on the clouds above when no
  kind is known (`clouds_by_kind` 0 or unclassified). Each value blends linearly with `storm`:
  - cover to 1.5 in the shader's terms (see Deviations);
  - opacity to 0.95, density x4;
  - floor to 1.75 km over the mean radius where it is higher;
  - top raised by a quarter of the thickness;
  - the weather's clear regions closed;
  - the gain from under darkened by the deck's thickness: e^-thickness/8 km, at least 0.12.
- Storm and Thunderstorm set it to 1, Overcast to 0.5.
- weather_test on SulphurDioxide: floor 1750 m (was 9255), cover 1.50 (0.55), opacity 0.95 (0.45), gain from under 0.24
  (2.0). Also checked: `storm` 0 leaves every value the same, 0.5 is halfway, the unknown-kind path, NaN and clamping,
  presets, the row.
- Pictures (1920x1080, a checkered ground and a ridge 10 km ahead drawn behind):
  - `so2_storm_orbit_day.png`: cover 0.51 against 0.045 without;
  - `so2_storm_air_day.png` (1.2 km): sky cover 0.88 against 0.28, light per cover 0.16 against 1.36 (dark-based);
  - `so2_storm_3km_day.png`;
  - `co2_storm_orbit_day.png`: 0.56 against 0.063;
  - `co2_storm_air_day.png`: 0.92 against 0.30, 0.17 against 1.48;
  - `co2_storm_3km_day.png`.

**2. Rain you can see from a cockpit.** Commit `f758590`.

- Rain has its own `rain_along`, so `snow_along` and the snow pictures are byte for byte the same.
- (a) The gate reads the layer's cover from the cbuffer, and that cover is the deck's whenever `storm` > 0. Rain streak
  pixels: 131321 under the deck against 23032 under SO2's own haze.
- (b) Streaks:
  - at least 1.3 target pixels wide (FWHM 1.5) and at least 8x as long as wide;
  - reach to 150 m, with the same 12 samples (the count is unchanged);
  - haze at most 0.2.
- (c) `shafts_along`: one shaft per 4.5 km cell with chance 0.5, 0.5..1.1 km across, streaked and falling, blown by the
  wind, darker than the deck. Drawn in front of the clouds from under the floor and behind them from over it.
- Pictures, all four with streaks and at least one shaft detected:
  - `so2_thunder_rain_ground.png`
  - `so2_thunder_rain_ground_half.png`
  - `so2_thunder_rain_air.png`
  - `so2_thunder_rain_air_half.png`

  "Half" means drawn into a half target and laid over the picture by `clouds_up.hlsl`. Streak pixels: 131k, 226k, 245k,
  423k. Shafts: 2, 2, 1, 1.

**3. Lightning you can see by day.** Commit `1b37164`.

- Flash light is at least 4x the day-lit cloud as seen from the eye (`flash_scale`). At night it stays at W3's level.
- Each flash within 30 km of the ground under the eye lifts the whole deck (`lightning_lift`, 0.3 of the flash).
- A bolt is drawn for each live flash's first strike (`bolt_along`; cbuffer 160..167, `clouds_value_count` 168):
  - a jagged line from the floor to the ground with 3 fading branches;
  - from a hash, no geometry, at least one pixel wide;
  - hidden behind the scene.
- Frequent: 36 flashes a minute about the eye (was 15).
- Pictures:
  - `so2_thunder_bolt_ground_day.png`: lit cloud 6.2x the day-lit deck; the sky's third 0.629 against 0.115; 5634 bolt
    pixels;
  - `so2_thunder_bolt_air_day.png`: 6.4x;
  - `so2_thunder_bolt_ground_night.png`;
  - `so2_thunder_bolt_air_night.png`;
  - `so2_thunder_bolt_ground_day_half.png`.
- Rate:
  - render_test: 60 of 60 five-second spans have a flash;
  - weather_test (unit test): a flash starts in 114, 117 and 114 of 120 spans on three planets (asserted at 90% or
    more);
  - also tested: the first-strike envelope and the seed.

**4. Fog is fog only when asked.** Commit `ed16ffb`.

- The Thunderstorm fog goes to 0.1.
- With fog 0, the ridge 10 km ahead (9..11 km along the ray) keeps this much of its contrast:
  - 1.00 under the bare deck (so2 and co2, 1.2 km);
  - 0.59 in the rain from the ground;
  - 0.62 in the rain from 1.2 km (full and half size).

**5. Menu flicker.** Commit `6dc1ddf`.

- The box and the selected bar are alpha 255. So are the box's edge and the title's rule, in the colour they had over
  the box. Text is unchanged.
- render_test draws the menu twice in one frame. Only 28 pixels then differ from one draw (the rounded corners'
  antialiasing); before the fix it was 149378 of 307200. Diff: `src/weather_menu_draw.h`. Pictures remade:
  `weather_menu_480.png`, `weather_menu_1440.png`.

**6. Menu extras.** Commit `63b5b23` (and `4ca2f2c` for the row's place).

- Rows not at Physical's value get ` *`. The preset line names the preset in use. `Storm deck` is line 1.
- weather_test checks: no `*` under Physical, exactly the rows Thunderstorm changes are marked, and the preset line
  reads "Thunderstorm".

**7. Byte-identical-off, cost, suites, docs.** Commit `ec443f0`.

- Byte-identical-off: as above, 42 of 47, the rest changed on purpose.
- Docs:
  - `doc/clouds.md`
  - `doc/users.md`
  - `doc/fork-notes.md` (cbuffer 160 -> 168)
  - `doc/settings.md` and `test/data/ini/*` regenerated

### Cost

`render_test --bench 1920 1080`, half size as the game draws it, on the AMD Radeon 8060S (vendor 1002 device 1586).
Each figure is the median of 9 runs, in ms. Main `4a4e6d7` against this branch.

Everything off:

| scene | co2 before / after | argon before / after |
|---|---|---|
| orbit_day_2R | 1.718 / 1.722 | 0.956 / 0.964 |
| orbit_night_2R_k7 | 2.156 / 2.223 | 1.578 / 1.592 |
| inside_day | 4.273 / 4.338 | 3.812 / 3.840 |
| orbit_day_2R_no_aurora | 1.721 / 1.723 | 0.835 / 0.838 |
| orbit_night_2R_no_aurora | 1.596 / 1.598 | 0.998 / 1.003 |
| inside_aurora_k7 | 5.583 / 5.558 | 3.572 / 3.537 |
| inside_aurora_no_aurora | 0.970 / 0.973 | 0.680 / 0.675 |
| ground_off | 3.407 / 3.422 | 3.276 / 3.291 |
| ground_fog | 3.436 / 3.466 | 3.326 / 3.332 |
| ground_dust | 3.658 / 3.655 | 3.516 / 3.535 |

The largest increase is +0.067 ms (co2 orbit_night_2R_k7), under the +0.1 ms stop-and-ask. On the first 3 runs, argon
inside_aurora_k7 read +0.105 (single runs 3.386..3.531 against a tight base). Over 9 runs it is -0.035: run-to-run noise.

The W4 effects (after):

| scene | co2 | argon |
|---|---|---|
| ground_off (reference) | 3.422 | 3.291 |
| ground_storm (deck) | 4.597 (+1.18) | 3.474 (+0.18) |
| ground_storm_rain (deck, streaks, shafts) | 5.046 (+1.62) | 4.075 (+0.78) |
| ground_storm_bolt (deck, lightning 3, a bolt live) | 4.661 (+1.24) | 3.535 (+0.24) |
| orbit_day_2R_storm (reference orbit_day_2R 1.722 / 0.964) | 2.210 (+0.49) | 1.061 (+0.10) |
| ground_rain (W3 rain, before / after) | 3.677 / 4.040 | 3.551 / 4.057 |
| ground_lightning (before / after) | 3.416 / 3.539 | 3.280 / 3.341 |

### Tests

Full suite: `EDWORLD_SKIP_TEST_APP=1`, the wine stand-in, `tools/test.sh build/edworld-release build/w4/suite`.

    --- test_app: not run (EDWORLD_SKIP_TEST_APP=1)
    render: 62 picture(s) in pictures; 62 compared with a reference, 0 different
    --- weather: ok
    === doc: PASSED
    === overall: PASSED

- `render.out`: 167 `ok`, 0 `FAIL`.
- `weather.out`: 125 `ok`, 0 `FAIL`.
- `C:\Users\Graham\Saved Games` is the same before and after.

## Criteria not met

None by test. The plan's real acceptance, Graham's next flight on the same planet, is not done.

## Deviations from the plan, and where it contradicts the code

- **"from 3 km under the deck" against "base lowered to about 1.5-2 km".** These contradict: at 3 km the eye is inside
  the deck.
  - Smallest faithful reading: the floor stays at 1.75 km. Pictures "from the air under the deck" are at 1.2 km, and
    one 3 km picture per kind shows the inside.
  - Graham flew at 3.4 km. This is a needs-Graham item (ISSUES W4-1).
- **"cover toward 0.95".** In the shader, cover sets an edge (0.62 - 0.3 cover), not the share of sky covered.
  - Cover 0.95 with the weather's clear regions closed left about half the sky open from under it (co2 0.47, so2 0.0009).
  - The deck takes the shader's cover to 1.5 and its density x4 to reach the 0.95 opacity. The measured sky cover from
    under it is 0.88..0.93.
  - The 0.95 is read as the sky covered.
- **The weather's clear regions** are closed by blending `clouds_weather`'s shift to 0. The plan does not name this,
  but "the sky is overcast" needs it.
- **"over the ground under the eye".** The floor is over the mean radius (ISSUES W4-2). The CPU does not know the
  eye's radius, and hooks.cc is not changed.
- **Rain (2a) needed no shader change to the gate.** The gate reads the layer's cover from the cbuffer, which is the
  deck's. Rain moved to its own `rain_along` (not an edit of `snow_along`) so the snow pictures stay byte for byte.
- **"min on-screen width 1.5 pixels".** A Gaussian of 1.3 pixels, so the full width at half height is 1.5. Streaks are
  also at least 8x as long as wide, and the per-pixel distance jitter is gone for rain (ISSUES W4-4).
- **"bolt ... from a hash".** The CPU gives each flash a seed (`lightning_bolt_seed`) and its first strike's envelope
  (`lightning_first_strike`) in the new cbuffer rows. The shader draws the shape from the seed. Bolts of flashes about
  the eye move with the eye (W3-2).
- **"3x the day-lit cloud".** Measured as the brightest lit-cloud pixel against the same pixel without lightning
  (cover > 0.5): 6.2x and 6.4x. At night the deck without the flash is black, so the check there is that it is lit.
- **Criterion 5** also made the box's edge and the title's rule opaque. At 170/140 alpha they flickered the same way.
- **Pictures** are taken over a synthetic checkered ground and a ridge, with a flat sky colour behind. render_test
  draws only edworld's pass. The 1920x1080 pictures weigh 16 MB (ISSUES W4-5).
- **Stop-and-ask conditions, none hit:**
  - the at_start layer settings did not have to become live (the deck changes only the shader's values);
  - `clouds_up.hlsl` is untouched, and the half-size pictures show streaks and a bolt through it;
  - all-off cost is +0.067 ms at most.

## New issues (also in ISSUES.md)

- **W4-1 (MED, needs Graham)**: deck floor 1.75 km against flying at ~3.4 km "under the deck".
- **W4-2 (OBS)**: the floor, the shafts and the bolts use the mean radius, not the ground under the eye.
- **W4-3 (OBS)**: cost under the deck: +1.18 ms on co2 from the ground; rain with shafts +0.36..0.51 ms.
- **W4-4 (OBS)**: rain streaks sit at 12 fixed distances; far streaks are dashes of at most 0.8 m.
- **W4-5 (OBS)**: 16 MB of 1920x1080 reference PNGs.

## What's left / needs Graham

1. Decide the deck's floor (W4-1). It is one constant, `storm_deck_base_m` in `src/storm_deck.h`: keep 1.75 km, or put
   it above the usual flying height.
2. Review the pictures. File names for Cowork:
   - Storm deck:
     - `so2_storm_orbit_day.png`
     - `so2_storm_air_day.png`
     - `so2_storm_3km_day.png`
     - `co2_storm_orbit_day.png`
     - `co2_storm_air_day.png`
     - `co2_storm_3km_day.png`
   - Rain:
     - `so2_thunder_rain_ground.png`
     - `so2_thunder_rain_ground_half.png`
     - `so2_thunder_rain_air.png`
     - `so2_thunder_rain_air_half.png`
   - Lightning:
     - `so2_thunder_bolt_ground_day.png`
     - `so2_thunder_bolt_ground_day_half.png`
     - `so2_thunder_bolt_air_day.png`
     - `so2_thunder_bolt_ground_night.png`
     - `so2_thunder_bolt_air_night.png`
   - Remade:
     - `water_ground_rain_overcast.png`
     - `ammonia_ground_lightning_night.png`
     - `ammonia_orbit_storm_lightning.png`
     - `weather_menu_480.png`
     - `weather_menu_1440.png`
3. In game on devmachine02, on the same SulphurDioxide planet:
   - Storm and Thunderstorm, from the ground and below 1.75 km;
   - the menu at 5120x1440: does it still flicker?
   - the deck's cost in `clouds gpu 5s`.
4. Settings that are cheap to change:
   - `storm_deck_*` in `src/storm_deck.h`;
   - `rain_least_px`, `rain_long` and `shaft_*` in `shaders/clouds3d.hlsl`;
   - `flash_over_day`, `flash_lift`, `bolt_*`;
   - the Frequent rate (36 a minute).
