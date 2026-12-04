# 2026-12-04 — WEATHERDECK W4: storms that read as storms (first flight findings)

**Goal.** Make the Storm / Thunderstorm / rain / lightning overrides clearly visible in flight on any atmosphere kind, and stop the menu flickering.

## Non-goals
No sound, no terrain relighting, no new hooks, no VR work, no change to the Physical preset or to anything with the overrides off (byte-identical-off stays).

## Context — Graham's first flight, 2026-12-04 03:21Z, devmachine02
- Chain works under edloader with ED-UP last; `edworld.log`: back buffer 5120x1440, scene depth 7680x2160 (SSAA 1.5), `clouds: half target 3840x1080 for a picture of 7680x2160`, planet radius 2892152 m is **SulphurDioxide**, 5 storms. He flew at ~3.4 km altitude by day, in a ship, and cycled every preset.
- His verdict: "works, sort of"; Thunderstorm/Storm show no rain and no lightning, "they all look like fog"; the F10 menu flickers constantly, its background alternating between more and less opaque.
- Why, from the code on main 4a4e6d7:
  1. The presets only scale the kind's own layer. SulphurDioxide is the weakest class (`doc/clouds.md` table: opacity 0.30, cover 0.45, haze not cloud). The layer's cover/opacity/bottom/top/light settings are at_start, not live (`src/settings_log.cc:129-136`), so no preset can thicken or darken the deck.
  2. Rain is gated by the cover over the eye: `many = snow_under * smoothstep(0.35, 0.75, cover) + snow_clear` (`shaders/clouds3d.hlsl:1014`) — at cover 0.45 that is ~0.06 of the amount. Drops are 1 mm (`rain_drop_m` `:960`), within 30 m (`snow_reach`), drawn in the half-size target: sub-pixel at his resolution.
  3. Lightning's light is "per unit of the clouds' cover" in the game's units where the star's light is about 470 (`:1194-1200`): by day on a thin layer it is lost.
  4. Menu: the box is drawn with alpha 200 (`src/weather_menu_draw.h:166`) in the label's back-buffer frame, which can run more than once per presented frame (`src/panel_patch.cc:3750-3796`, `other_target_since`); one or two alpha draws alternate = the flicker.

## Acceptance criteria
1. **Storm deck override.** A live setting `storm` (0..1, default 0) and menu row `Storm deck`: at 1 the drawn layer, on any kind and also on unclassified atmospheres, becomes a storm deck — cover toward 0.95, opacity toward 0.95, base lowered to about 1.5-2 km over the ground under the eye where the kind's floor is higher, top raised (towers), and the underside darkened (the star's light through the deck attenuated by its thickness: a grey-to-dark base, not white haze). Values blend linearly with `storm`. Storm and Thunderstorm presets set it to 1; Overcast to 0.5. Render pictures on **SulphurDioxide** and CarbonDioxide, by day, from 3 km under the deck and from orbit: the sky is overcast and dark-based, not fog.
2. **Rain you can see from a cockpit.** With rain on: (a) the gate at `clouds3d.hlsl:1014` uses the storm deck's cover when `storm > 0` (full rain under a storm deck on every kind); (b) near streaks have a minimum on-screen width of 1.5 pixels of the target they are drawn in and reach to 150 m, their count kept sane; (c) rain shafts: under the deck, columns of falling rain seen at distance (a darkening, streaked curtain between the base and the ground, a few per view, moving with the wind), visible from the ground and from the air. Render pictures: from the ground and from 3 km, day, SulphurDioxide, Thunderstorm preset — streaks and at least one shaft plainly visible at 1920x1080 and with the half-size path forced on.
3. **Lightning you can see by day.** Flash strength is set relative to the scene: the lit cloud reaches at least 3x the day-lit cloud's brightness at the flash's centre under a storm deck (strength row scales it), the whole deck base gets a brief sky-wide lift, and a bolt is drawn: a thin, jagged, branching bright line from the base toward the ground at the flash's place for its first strike (in the shader, from a hash; no geometry). Frequency at `Frequent` at least one visible flash every 5 s somewhere in view under a storm deck. Render pictures: day and night, ground and 3 km, with a bolt in frame; a unit test of the rate.
4. **Fog is fog only when asked.** With Thunderstorm/Storm and `fog = 0` the picture under the deck must not read as fog: check the three day pictures above have visible terrain contrast to at least 10 km. The Thunderstorm preset's fog goes to 0.1.
5. **Menu flicker.** The menu box and the selected-row bar are drawn opaque (alpha 255) so repeated draws in a frame are idempotent; text unchanged. Diff + the menu render picture regenerated.
6. **Menu extras from the flight.** Value column shows the preset's name and a `*` on rows that differ from Physical; `Storm deck` sits directly under `Preset`.
7. Byte-identical-off for every earlier scene picture; cost table in the report (storm deck, rain with shafts, lightning with bolt; all off); over +0.1 ms all-off is stop-and-ask. Build green, suites pass (`EDWORLD_SKIP_TEST_APP=1`), docs updated, report written. The report includes the new pictures' file names for Cowork to view.

## Likely files
`shaders/clouds3d.hlsl`, `src/clouds_values.h`, `src/precipitation.h`, `src/lightning.h`, a new `src/storm_deck.h`, `src/hooks.cc` (values only), `src/runtime.h`, `src/settings_log.cc`, `src/weather_presets.h`, `src/weather_menu_draw.h`, `test/render_test.cc`, `test/weather_test.cc`, `test/data/render/*.png`, `doc/`.

## Verification
Pictures and tests per criterion. The real acceptance is Graham's next flight on the same planet.

## Stop-and-ask if
- A storm deck cannot be had without making the at_start layer settings live in a way that breaks byte-identical-off.
- Shafts or bolts need the upscale pass (`clouds_up.hlsl`) rewritten.

## Model
Opus. `--model` may be raised for the shader work if the first attempt's pictures do not show criteria 1-3.
