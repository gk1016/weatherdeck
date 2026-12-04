# 2026-12-03 — WEATHERDECK W3: lightning, dust storms, and W2 follow-ups

**Goal.** Add lightning flashes inside the clouds and a dust-storm override, both menu-driven and off by default, and close the four Codex findings on W2.

## Non-goals
No sound. No light cast on terrain or ships (the game's shaders are not touched). No bolts as geometry: a flash is light inside the cloud. No new hooks.

## Context
- Lane issue #1; main 29ce413 (W2 merged). W2's report and ISSUES W2-1..3.
- Cloud light is one expression: `shaders/clouds3d.hlsl:602-603` (`star *= max(1, cloud_min_light / strongest)`; `colour = light * star * tint * cloud_light * frame_rows[90].y * gain`). Time since the first cloud: `cloud_wind_seconds` `:33`, used `:440`, `:876`, `:1026`. Storms: `cyclone_at[8]`, `cyclone_twist`, `cyclone_count`, `cyclone_tower` `:66-69`, loops `:240`, `:287`, tower `:453`; made on the CPU by `cyclones_of` (`src/clouds_values.h:176-178`).
- W2 overrides: cbuffer rows `precip_streak`, `fog_amount`, `fog_height_m`, `fog_eye_m` `shaders/clouds3d.hlsl:115-118` (floats 128..131, `src/clouds_values.h:18`, filled `:151-153`); fog `fog_along` `:1107`, constants `:1103-1105`; rain constants `:943-945`. Settings `precipitation`, `precipitation_gain`, `fog`, `fog_height_m` `src/settings_log.cc:265-268`; chooser `src/precipitation.h`. Menu rows `src/weather_presets.h:53`.
- W2 Codex findings (lane issue #1, 2026-12-04T00:25Z): (1) `src/clouds_values.h:156` — with `clouds_by_kind = 0` the early return leaves `cloud_kind_weight` 0 and rain, forced snow and fog silently vanish; (2) `src/weather_menu_draw.h:118` — 18 rows clip the key help on a 480-row picture, no scrolling; (3) `test/render_test.cc:231` — the fog fixture has only far depth, so fog ignoring depth would pass; (4) `src/weather_menu_draw.h:79` — rows show ini keys, not labels.
- Runner rule: `EDWORLD_SKIP_TEST_APP=1`; nothing outside `C:\lanes`.

## Acceptance criteria
1. `lightning` (live, 0..3, default 0: 0 none, 1 in storms only (where a cyclone is), 2 anywhere under thick cloud, 3 frequent) and `lightning_gain` (live, 0..3, default 1). Flashes are scheduled on the CPU from a hash of (planet radius, a time slot of `cloud_wind_seconds`): deterministic, a few per minute at 1 near the eye, each 0.1-0.4 s with one or two re-strikes; up to 4 live flashes go to the shader as position on the planet (direction from the centre), start time and strength in new cbuffer rows. The shader adds, inside the cloud march only, a blue-white light falling off with distance from the flash point (radius a few km, scaled by the layer's thickness), also at night (it does not multiply the star's light). `lightning = 0`: every existing render picture stays byte-identical. Unit test for the schedule (deterministic, rate bounds); two render pictures (flash from under the deck at night; from orbit over a storm).
2. `dust` (live, 0..1, default 0) and its preset: a low, dense, wind-driven layer drawn through the W2 fog path with its own tint (a `dust_tint` RRGGBB setting, default a grey-tan), thicker and moving: density noised by a slow field advected with `cloud_wind_seconds` at the low wind speed, height 3x `fog_height_m`. Off = byte-identical. One render picture.
3. Menu rows `Lightning` (None/Storms/Thick cloud/Frequent), `Lightning strength`, `Dust`; presets: `Storm` gains lightning 1; new `Thunderstorm` (rain, fog 0.3, lightning 3, cyclones 1, intensity 2) and `Dust storm`. weather_test extended.
4. W2 finding 1: the overrides (rain, forced snow, fog, dust, lightning) draw whenever clouds are drawn for the planet, also with `clouds_by_kind = 0`; with all overrides off that path stays byte-identical. Test.
5. W2 finding 2: the menu scrolls: at most as many rows as fit between its top and the bottom of the HUD part with the key help always visible, the selected row kept in view, a marker when rows are hidden above or below. Render pictures at 480 and 1440 rows.
6. W2 finding 3: the fog fixture gets a near-depth region (ground plane and a box at 200 m); the picture shows them fading; an assertion compares fog at near and far depth.
7. W2 finding 4: each row has a display label (`Precipitation`, `Precip. amount`, `Fog`, `Fog height`, `Lightning`, …) in `weather_rows`, the ini key shown small beside it; `fog_height_m` steps 10 m (Shift 100 m) (ISSUES W2-3).
8. Cost in the report (bench, each new effect on and all off); over +0.1 ms with everything off is a stop-and-ask. Docs updated ("Overrides (not physical)"), cbuffer growth recorded in fork-notes with the size asserts, build green, render/weather/doc pass, report written.

## Likely files
`shaders/clouds3d.hlsl`, `src/clouds_values.h`, `src/precipitation.h` (or new `src/lightning.h`, `src/dust.h`), `src/hooks.cc` (only where the frame's time and planet reach the values), `src/runtime.h`, `src/settings_log.cc`, `src/weather_presets.h`, `src/weather_menu*.{h,cc}`, `test/render_test.cc`, `test/weather_test.cc`, `test/data/render/*.png`, `doc/`.

## Verification
1-7 by the tests and pictures named; 8 by the report. In-game look is Graham's.

## Stop-and-ask if
- Lightning needs the half-size path changed (`clouds_up.hlsl`) to avoid visible blockiness: describe, do not rewrite the upscale.
- Byte-identical-off cannot be kept for any criterion.
- The cbuffer would exceed what the flat-layer shader (`clouds.hlsl`) shares.

## Model
Opus.
