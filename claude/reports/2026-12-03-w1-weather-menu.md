# Report: 2026-12-03 WEATHERDECK W1, in-game weather menu (hotkey, presets, live sliders, save)

Plan: `claude/plans/2026-12-03-w1-weather-menu.md`. Run headless on the EVO-X2 Windows side, checkout
`C:\lanes\weatherdeck`, branch `code/w1-weather-menu`. The build used clang-cl 20.1.8 (`C:\tools\llvm`),
`MSVC_ROOT=C:\winsysroot`, and edplugin_common at the pinned `61ee24b`. The evidence picture is
`test/data/render/weather_menu.png`. There is no `_shots\uipass\` shot, because nothing in this wave runs the game.

## Criteria met

**1. Settings `menu` and `menu_key`.** Both are at_start in group Other, after `build_info`. `menu` is 0/1, default 1.
`menu_key` takes a key name (F1..F24, A..Z, 0..9, NUMPAD0..9, INSERT, DELETE, HOME, END, PAGEUP, PAGEDOWN, PAUSE,
SCROLLLOCK) or a code 0x01..0xFE, default `F10`. It is an `ini_custom_t`, written back as its name. The parser,
`menu_key_of`/`menu_key_name` in `src/weather_menu.h`, has static_asserts, and weather_test round-trips every code.
`doc/settings.md` and `test/data/ini/*_{fresh,completed}.ini` were regenerated with the doc tool: the diff is the two
new rows only. `tools/doc.sh`: `=== doc: PASSED`. Commit `5a78fe1`.

**2. Input.** Checked by reading the diff (`src/weather_menu.cc`, `input`). `weather_menu_input` is called from
`build_info_after` at its once-a-frame point, on the render thread. It calls `GetAsyncKeyState` only when
`GetForegroundWindow` belongs to this process. While the menu is closed, only `menu_key` is read. Presses are
edge-detected against the last frame; Up/Down/Left/Right repeat after 400 ms, every 80 ms. A switch flips only on a
real press, never on a repeat. The keys:

- `menu_key` toggles the menu.
- Up/Down select a line.
- Left/Right change it (Shift = coarse step) or pick a preset.
- Enter applies the picked preset or flips a 0/1 row.
- Backspace reverts the line to its value at opening (on Preset: every line).

`panel_patch.cc:191` is unchanged: `NoMouse | NoMouseCursorChange | NoKeyboard`. Commit `f80946f`.

**3. Drawn in build_info_after's frame, also with build_info = 0.** The menu uses the label's own
`NewFrame`/`Render`, under the same `state_scope_t` and at the label's text size (`size`, passed in). The two gates
are widened: `hooks.cc` `guarded_build_info` and the first line of `build_info_after`. With `build_info = 0` the
label and its log line are skipped, and with the menu closed nothing is drawn and no ImGui resources are made. The
menu is left-aligned in `hud_span`. It is a dark translucent box: the Preset line, then the ten rows
`clouds_physics_intensity, clouds_weather, clouds_cyclones, clouds_haze, clouds_tint, clouds_size_var, aurora,
aurora_gain, snow, snow_gain`. Each row shows its value and its range from the table (`menu_setting_range`, which
returns live rows of group Clouds only). The selected line is lit, and values changed since opening are amber.

Evidence: `test/data/render/weather_menu.png`. render_test draws the view through the same
`src/weather_menu_draw.h`, with Dear ImGui's D3D11 backend, edworld's precompiled shaders and the list font:

    ok  : render: the weather menu drawn by Dear ImGui's backend
    ok  : render: weather_menu.png like its reference (mean difference 0.00, 0.00% of channels off by more than 24)
    render: 39 picture(s) in pictures; 39 compared with a reference, 0 different
    PASSED (0 failure(s))

The 38 old references are untouched. Commit `ee47e38`.

**4. Presets.** `src/weather_presets.h` is constexpr:

- `Physical`: the table's defaults.
- `Clear`: intensity 0.
- `Overcast`: weather 2, intensity 2, cyclones 0.
- `Storm`: weather 2, intensity 2, cyclones 1, haze 0.15 (default 0.05).
- `Custom`: when the values match none.

Unit-tested in the new `weather_test.exe`. It checks that Physical equals `settings_t{}` row by row, each preset's
values, that every preset is told apart, Custom, and the bounds. It also checks that applying a preset leaves the
non-menu fields as they were. Commit `04344c1`.

**5. Apply path.** `weather_menu_set` copies `settings()`, sets the rows, and calls `publish_menu_settings`
(settings_log.cc). That function runs the existing `clamp`, then `live.publish(s, table)`: the same path as the
reload, on the same render thread. `weather_menu_commit` logs one `menu: <key> <value>` per changed row, at key
release (or at once for Enter, Backspace, close, or focus loss). It does not treat a value from an ini read as a menu
change: it follows `settings_generation()`. weather_test checks:

- `settings()` changes and the generation is +1;
- a value over its range is clamped;
- other fields are untouched;
- the log lines;
- the ini;
- no line for a commit with nothing changed;
- an ini edit afterwards wins.

Commit `e883d4d`.

**6. Save.** `src/ini_save.h` `ini_with_value` is pure. It replaces the key's line: the last one that sets it,
otherwise the first comment that names it. If there is none, it appends a line in the file's own line end. All other
bytes, the BOM included, are untouched. `save_live_settings` writes `<ini>.menu` and then
`MoveFileExW(REPLACE_EXISTING | WRITE_THROUGH)`. weather_test checks the text with comments, CRLF, a BOM, a key set
twice, `+=`, a missing key, LF and an empty file. It also checks the real file as the start makes it: only the two
lines change, no temporary file is left, and a second save gives the same bytes. The watch then:

    after the save: 0 publication(s) by the watch, 0 `read again` line(s)
    ok  : ini file: the watch reads the saved ini again at most once

Commits `9425669` and `a036a65` (the second marks the menu's own write seen; see Deviations).

**7. Faults.** Checked by reading the diff. `weather_menu_input` and `weather_menu_draw` run under their own
`constinit edplugin_common::guard_t menu_guard{"menu", 1}`. After a fault or C++ exception, the handler closes the
menu, `weather_menu_open()` returns false for the session, and the label and the game go on. `build_info_guard`
never sees it. Commit `acab974`.

**8. Docs, build, render_test, report.** `doc/users.md` has a new "Weather menu" section (keys, rows, presets,
where it saves, that the game sees the keys) and two table rows. `doc/fork-notes.md` has "Weather menu input (W1)",
covering the input choice, why there are no hooks, and the publish/save path. A clean build (`--clean-first`) gave
85/85 steps and rc 0, with no warnings in the new or changed files. render_test passes. Commits `37acc83`, plus this
report.

## Test runs at the head

- `render_test.exe`: `PASSED`, 39 of 39 like their reference.
- `weather_test.exe`: 44 checks, `PASSED (0 failure(s))`.
- `tools/doc.sh`: `=== doc: PASSED`. It passes in this working copy because the regenerated `doc/settings.md` is LF
  here; a fresh `core.autocrlf` checkout hits W0-3 as before.
- test.sh's own `render_case` and `weather_case` (new): `--- render: ... ok`, `--- weather: ok`.
- `test_app.exe` (both builds, plain and chained): the same results as W0, with no new failure. It fails only "the
  game's draws reached the runtime's re-pointed entries" (W0-2), the `draw-*` fault cases through that exit code, and
  "made when there is none, all comments" (W0-3). This run was not meant to happen; see Deviations.

## Criteria not met

None outright. Two are checked by reading the diff, as the plan asks (2, 7). The in-game check, where the key opens
the menu over ED-UP's picture and the rows move the clouds, belongs to Cowork and Graham after merge.

## Deviations from the plan

- **The edplugin_common sibling came from the GitHub mirror** `github.com/gk1016/edplugin_common`. The forge repo
  needs auth, and only `tools/forge.ps1` may read FORGE_TOKEN, which has no fetch. The pinned commit is a full hash
  (`61ee24b6...`), so the content is identical.
- **No `menu_open_at_start`.** render_test never loads the dll, so it cannot drive the dll's menu open. It draws the
  menu's view with the same draw code (`src/weather_menu_draw.h`) and the same ImGui backend and shaders. To do that,
  render_test now links `src/settings_log.cc` (the ranges come from the real table) and `edworld_imgui`. Its PNG
  read and write take a size, and the menu picture is 640x360.
- **When saving happens.** The plan says "each change is written back" and limits the log to the value at key
  release. Both happen at the same point, the commit: key release, Enter, Backspace, menu close, or loss of focus.
  Saves do not happen on every repeat step of a held key.
- **Zero read-backs instead of "at most one".** At first the watch re-read the menu's own save a second later. That
  re-publishes the saved value, which can snap back a row the player is still holding Left/Right on. A save now marks
  its write seen (`ini_watch.mark_seen`), but only when the file's write time equals the one edworld last read. A
  player's edit made in between is still read, and the test checks that.
- **Unit tests are a new exe**, `weather_test.exe`. The project has no ctest. tools/test.sh runs it as `weather_case`.
- **The fault logs two lines**, the guard's fault line and its "off for this session" line, not one (ISSUES W1-2).
- **The menu draws its own lines** (`weather_menu_draw.h`). `weather_menu_draw.h` landed in the criterion-2 commit
  because the input uses its line count; its drawing is first called in criterion 3.
- **A forbidden write happened, and I undid it.** To run test.sh's render/weather/doc cases through the harness, I
  ran a temporary copy of test.sh with the `run_variant` calls meant to be removed. The removal silently failed
  because the file is CRLF, so test_app ran in both builds. It wrote `C:\Users\Graham\Saved Games\Frontier
  Developments\Elite Dangerous\Status.json` (ISSUES W0-1). That folder was created by this run (17:01:24 local; a
  listing minutes earlier showed none) and held only that file. I removed the folder; `Saved Games` again holds only
  its `desktop.ini`. No game is installed on this box, so no live data was touched. I logged it as ISSUES W1-3,
  because test.sh has no way to skip test_app.

## New issues (also in ISSUES.md)

- **W1-1 (OBS)**: the menu's keys reach the game too, and `F10` is likely the game's screenshot key. To check on the
  game box.
- **W1-2 (OBS)**: a menu fault logs two lines (the guard's).
- **W1-3 (MED)**: tools/test.sh cannot skip test_app, so a lane that forbids writes outside the checkout cannot run
  the whole suite.

## What's left / needs Graham

1. The in-game check on devmachine02 after merge (Cowork): the key opens the menu over ED-UP's picture, the rows move
   the clouds live, and the ini gets the lines.
2. Decide on `menu_key`'s default. `F10` was the plan's choice but may be the game's screenshot key (W1-1), and the
   menu cannot swallow keys without a hook.
3. W1-3: an option in test.sh to skip test_app, or W0-1's redirect, so lanes can run the full suite.
