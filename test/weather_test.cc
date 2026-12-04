// edworld's weather menu without the game (W1, claude/plans/2026-12-03-w1-weather-menu.md): its presets
// (src/weather_presets.h), menu_key's names (src/weather_menu.h), a value written back into the ini's text
// (src/ini_save.h) and into the file through src/settings_log.cc, as the game's start makes it.
// Usage: weather_test.exe <scratch dir>; exit 0 when all checks pass. Writes nothing outside the scratch dir.
#include "clouds_values.h"
#include "imgui_config.h"
#include "ini_save.h"
#include "menu_draw_count.h"
#include "weatherdeck_name.h"
#include "weatherdeck_version.h"
#include "precipitation.h"
#include "runtime.h"
#include "weather_menu.h"
#include "weather_menu_draw.h"
#include "weather_presets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

// weather_menu.cc's drawing is linked in with Dear ImGui (not called here); its check goes to the output
auto edworld::imgui_check_failed(char const * what, char const * file, int line) noexcept -> void
  {
  std::printf("imgui: check failed: %s (%s:%d)\n", what, file, line);
  }

namespace
  {
  using namespace edworld;

  int failures{};

  auto check(bool ok, std::string const & what) -> void
    {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if(not ok)
      ++failures;
    }

  auto close_to(float a, float b) -> bool { return std::fabs(a - b) < 1e-6f; }

  auto presets() -> void
    {
    settings_t const defaults{};
    weather_values_t const now{weather_values(defaults)};
    bool same{true};
    for(std::size_t i{}; i != weather_row_count; ++i)
      if(not close_to(now[i], weather_physical[i]))
        {
        same = false;
        std::printf("      %s: the table's default %g, Physical %g\n", std::string{weather_rows[i].key}.c_str(),
                    static_cast<double>(now[i]), static_cast<double>(weather_physical[i]));
        }
    check(same, "presets: Physical is the table's defaults, row by row");
    check(weather_preset_name(now) == "Physical", "presets: the defaults are shown as Physical");

    auto const value{[](std::size_t p, weather_row_e row) { return weather_presets[p].values[static_cast<std::size_t>(row)]; }};
    check(weather_presets[1].name == "Clear" and value(1, weather_row_e::physics_intensity) == 0.f,
          "presets: Clear has intensity 0");
    check(weather_presets[2].name == "Overcast" and value(2, weather_row_e::weather) == 2.f
            and value(2, weather_row_e::physics_intensity) == 2.f and value(2, weather_row_e::cyclones) == 0.f,
          "presets: Overcast has weather 2, intensity 2, cyclones 0");
    check(weather_presets[3].name == "Storm" and value(3, weather_row_e::weather) == 2.f
            and value(3, weather_row_e::physics_intensity) == 2.f and value(3, weather_row_e::cyclones) == 1.f
            and value(3, weather_row_e::haze) > weather_physical[static_cast<std::size_t>(weather_row_e::haze)],
          "presets: Storm has weather 2, intensity 2, cyclones 1, the haze up");
    check(value(3, weather_row_e::precipitation) == 3.f and value(3, weather_row_e::fog) == 0.3f
            and value(3, weather_row_e::precipitation_gain) == 1.f and value(3, weather_row_e::fog_height) == 300.f,
          "presets: Storm rains (precipitation 3) with fog 0.3 (W2)");
    check(weather_presets.size() == 7u and weather_presets[4].name == "Fog" and value(4, weather_row_e::fog) > 0.f
            and value(4, weather_row_e::precipitation) == 0.f,
          "presets: Fog, a new preset with the fog on and nothing falling (W2)");
    check(value(0, weather_row_e::precipitation) == 0.f and value(0, weather_row_e::fog) == 0.f,
          "presets: Physical: precipitation physical, no fog (W2)");
    check(value(3, weather_row_e::lightning) == 1.f and value(0, weather_row_e::lightning) == 0.f and value(0, weather_row_e::dust) == 0.f
            and value(0, weather_row_e::lightning_gain) == 1.f,
          "presets: Storm gains lightning 1; Physical: no lightning, no dust (W3)");
    check(weather_presets[5].name == "Thunderstorm" and value(5, weather_row_e::precipitation) == 3.f and value(5, weather_row_e::fog) == 0.1f
            and value(5, weather_row_e::lightning) == 3.f and value(5, weather_row_e::cyclones) == 1.f
            and value(5, weather_row_e::physics_intensity) == 2.f and value(5, weather_row_e::dust) == 0.f,
          "presets: Thunderstorm: rain, fog 0.1 (W4), lightning 3, cyclones 1, intensity 2 (W3)");
    check(weather_presets[6].name == "Dust storm" and value(6, weather_row_e::dust) > 0.5f and value(6, weather_row_e::lightning) == 0.f
            and value(6, weather_row_e::precipitation) == 0.f,
          "presets: Dust storm: the dust up, nothing falling, no lightning (W3)");
    bool distinct{true};
    for(std::size_t p{}; p != weather_presets.size(); ++p)
      distinct = distinct and weather_preset_of(weather_presets[p].values) == p;
    check(distinct, "presets: each preset is told apart by its values");
    weather_values_t custom{weather_physical};
    custom[static_cast<std::size_t>(weather_row_e::tint)] = 2.5f;
    check(weather_preset_name(custom) == "Custom", "presets: values that match none are Custom");
    bool in_bounds{true};
    for(weather_preset_t const & p: weather_presets)
      for(std::size_t i{}; i != weather_row_count; ++i)
        in_bounds = in_bounds and p.values[i] >= weather_rows[i].low and p.values[i] <= weather_rows[i].high;
    check(in_bounds, "presets: every value within its row's bounds");

    // a preset sets the menu's rows only: every other field as it was
    settings_t s{};
    s.clouds_mode = 2u;
    s.aurora_activity = 5.f;
    s.clouds_opacity = 0.5f;  // W1.1: aurora_dance and clouds_by_kind are menu rows now
    s.clouds_far_steps = 77u;
    s.clouds_game_fade = 0u;
    s.snow_bench = 1u;
    s.build_info = 2u;
    weather_set_all(s, weather_presets[3].values);
    check(weather_preset_name(weather_values(s)) == "Storm", "presets: Storm applied to the settings reads back as Storm");
    check(s.clouds_mode == 2u and s.aurora_activity == 5.f and s.clouds_opacity == 0.5f and s.clouds_far_steps == 77u
            and s.clouds_game_fade == 0u and s.snow_bench == 1u and s.build_info == 2u,
          "presets: applying one leaves every field that is no menu row as it was");
    }

  ///\brief W1.1 criterion 6: a step from any value the table allows moves one step in the direction asked, or stays at
  /// the bound; no integer taken of an unchecked float (1e20), a value outside the row's bounds (6) not pulled to them
  auto steps() -> void
    {
    constexpr auto pi{weather_row_e::physics_intensity};
    check(weather_step(pi, 6.f, -1, false) == 59.f / 10.f and weather_step(pi, 6.f, 1, false) == 6.f
            and weather_step(weather_row_e::snow_gain, 6.f, -1, false) == 59.f / 10.f,
          "steps: 6, over the row's 4 but allowed by the table: down to 5.9, up stays");
    check(weather_step(pi, 1e20f, -1, false) == 4.f and weather_step(pi, 1e20f, 1, true) == 1e20f,
          "steps: 1e20 down to the bound (a step too small for it), up stays");
    check(weather_step(pi, std::nanf(""), 1, false) == 0.f, "steps: NaN to the low bound");
    bool each{true};
    for(std::size_t i{}; i != weather_row_count; ++i)
      {
      weather_row_t const & r{weather_rows[i]};
      if(r.toggle)
        continue;
      auto const row{static_cast<weather_row_e>(i)};
      std::vector<float> values;
      for(std::uint32_t k{}; static_cast<float>(k * r.unit) <= r.high * static_cast<float>(r.per) + 0.5f; ++k)
        values.push_back(static_cast<float>(k * r.unit) / static_cast<float>(r.per));
      for(float const v: {r.low + 0.003f, r.high - 0.003f, r.high + 0.05f, r.high + 2.f, 6.f, 1e20f})
        values.push_back(v);
      for(float const v: values)
        for(int const direction: {1, -1})
          for(bool const coarse: {false, true})
            {
            float const n{weather_step(row, v, direction, coarse)};
            float const most{static_cast<float>((coarse ? r.coarse : 1u) * r.unit) / static_cast<float>(r.per) + 1e-4f};
            bool const at_bound{direction > 0 ? v >= r.high : v <= r.low};
            bool const ok{std::isfinite(n) and (at_bound ? n == v
                                                         : (direction > 0 ? n > v : n < v)
                                                             and (std::fabs(n - v) <= most or n == r.high or n == r.low))};
            if(not ok)
              {
              each = false;
              std::printf("      %s %g %+d%s: %g\n", std::string{r.key}.c_str(), static_cast<double>(v), direction,
                          coarse ? " coarse" : "", static_cast<double>(n));
              }
            }
      }
    check(each, "steps: every row, from its steps, between them, past its bounds: one step in the direction or at the bound");
    }

  auto ini_text() -> void
    {
    using namespace std::string_view_literals;
    // CRLF, a byte order mark, comments of every kind, a key set twice, a list's `+=`, a last line without its end
    std::string_view const crlf{"\xEF\xBB\xBF; edworld's settings\r\n"
                                "; the haze\r\n"
                                ";clouds_haze = 0.05\r\n"
                                "clouds_tint = 2 ; mine\r\n"
                                "# clouds_tint = 9\r\n"
                                "clouds_tint=3\r\n"
                                "clouds_weather += 1\r\n"
                                "\r\n"
                                "[x]\r\n"
                                "snow=0"sv};
    check(ini_with_value(crlf, "clouds_haze", "0.15")
            == "\xEF\xBB\xBF; edworld's settings\r\n; the haze\r\nclouds_haze = 0.15\r\nclouds_tint = 2 ; mine\r\n# clouds_tint = 9\r\n"
               "clouds_tint=3\r\nclouds_weather += 1\r\n\r\n[x]\r\nsnow=0",
          "ini text: a commented key's line replaced, CRLF and every other byte kept");
    check(ini_with_value(crlf, "clouds_tint", "1.5")
            == "\xEF\xBB\xBF; edworld's settings\r\n; the haze\r\n;clouds_haze = 0.05\r\nclouds_tint = 2 ; mine\r\n# clouds_tint = 9\r\n"
               "clouds_tint = 1.5\r\nclouds_weather += 1\r\n\r\n[x]\r\nsnow=0",
          "ini text: of a key set twice the last line replaced, the comment naming it left");
    check(ini_with_value(crlf, "aurora_gain", "2")
            == std::string{crlf} + "\r\naurora_gain = 2\r\n",
          "ini text: a missing key added at the end in CRLF, after the last line ended");
    check(ini_with_value(crlf, "snow", "1").ends_with("[x]\r\nsnow = 1"), "ini text: a last line without its end replaced, still without");
    check(ini_with_value(crlf, "clouds_weather", "1.5") == std::string{crlf} + "\r\nclouds_weather = 1.5\r\n",
          "ini text: a list's += is not the key's line: added");
    std::string_view const lf{"; mine\n;clouds_haze = 0.05\nclouds_mode = 1\n"sv};
    check(ini_with_value(lf, "clouds_cyclones", "0") == "; mine\n;clouds_haze = 0.05\nclouds_mode = 1\nclouds_cyclones = 0\n",
          "ini text: a missing key added in the text's own LF");
    check(ini_with_value(lf, "clouds_haze", "0.2") == "; mine\nclouds_haze = 0.2\nclouds_mode = 1\n", "ini text: LF kept");
    check(ini_with_value("", "snow", "0") == "snow = 0\r\n", "ini text: an empty file gets the line in CRLF");
    check(ini_key_line_text(crlf, "clouds_tint") == "clouds_tint=3" and ini_key_line_text(crlf, "clouds_haze") == ";clouds_haze = 0.05"
            and ini_key_line_text(crlf, "aurora_gain").empty() and ini_key_line_text(crlf, "snow") == "snow=0",
          "ini text: a key's line found as the save replaces it (the last setting, else the comment naming it), none: empty");
    check(ini_with_value("clouds_hazed = 1\r\n;clouds_haze_x = 2\r\n", "clouds_haze", "0.1")
            == "clouds_hazed = 1\r\n;clouds_haze_x = 2\r\nclouds_haze = 0.1\r\n",
          "ini text: a key that only starts like it is another key");
    }

  auto file_text(std::wstring const & path) -> std::string
    {
    std::optional<std::string> const t{read_text(path)};
    return t.value_or(std::string{});
    }

  auto count_of(std::string const & text, std::string_view what) -> int
    {
    int n{};
    for(std::size_t at{text.find(what)}; at != std::string::npos; at = text.find(what, at + what.size()))
      ++n;
    return n;
    }

  ///\brief the ini as the game's start makes it, in `dir`; a menu row's value written back to it; the watch's looks after
  auto ini_file(std::wstring const & dir) -> void
    {
    using namespace std::string_view_literals;
    std::wstring const ini{dir + L"\\" + plugin_name + L".ini"};
    std::wstring const log{dir + L"\\" + plugin_name + L".log"};
    // W1.1 criterion 5: an ini whose menu_key is a key the menu reads itself (Enter); the start completes it
    std::string_view const own_key{"menu_key = 0x0D\r\n"sv};
    write_whole_file(ini, own_key.data(), own_key.size());
    check(log_open(dir, plugin_name), "ini file: the log opened in the scratch dir");
    start_settings(dir, dir);
    edplugin_common::log_flush();
    check(start_fields().menu_key == 0x79u and count_of(file_text(log), "line 1: 'menu_key = 0x0D' cannot be read (") == 1,
          "menu_key: Enter (0x0D) refused at the read, the line's note logged, F10 kept");
    std::string const made{file_text(ini)};
    check(count_of(made, "\n;clouds_haze = 0.05\r\n") == 1, "ini file: the start completed the ini, clouds_haze a comment");

    std::string_view const names[]{"clouds_haze"sv, "clouds_mode"sv, "build_info"sv};
    check(save_live_settings(names), "ini file: saved");
    std::string const saved{file_text(ini)};
    std::string const want{ini_with_value(ini_with_value(made, "clouds_haze", "0.05"), "clouds_mode", "0")};
    check(saved == want, "ini file: the live keys' lines set, every other byte as it was (build_info, at start, passed over)");
    check(GetFileAttributesW((ini + L".menu").c_str()) == INVALID_FILE_ATTRIBUTES, "ini file: no temporary file left");
    check(save_live_settings(names) and file_text(ini) == saved, "ini file: saved again with the same values: the same bytes");

    // the watch's looks after the save: the menu's own write is not read again (at most one read allowed)
    std::uint32_t const before{settings_generation()};
    for(int i{}; i != 3; ++i)
      {
      refresh_live_settings();
      Sleep(1100);
      }
    std::uint32_t const reads{settings_generation() - before};
    edplugin_common::log_flush();
    int const lines{count_of(file_text(log), "settings: read again")};
    std::printf("      after the save: %u publication(s) by the watch, %d `read again` line(s)\n", reads, lines);
    check(reads <= 1u and lines <= 1, "ini file: the watch reads the saved ini again at most once");
    }

  ///\brief the menu's path (weather_menu.cc): a change published as a read of the ini is, logged and saved at its
  /// commit; a read of the ini changed afterwards wins. After ini_file (the settings started from `dir`'s ini)
  auto menu_publish(std::wstring const & dir) -> void
    {
    std::wstring const ini{dir + L"\\" + plugin_name + L".ini"};
    std::wstring const log{dir + L"\\" + plugin_name + L".log"};
    std::uint32_t const generation{settings_generation()};
    weather_values_t v{weather_values(settings())};
    v[static_cast<std::size_t>(weather_row_e::physics_intensity)] = 2.5f;
    v[static_cast<std::size_t>(weather_row_e::size_var)] = 5.f;  // over its range: held to 0.9 as a read is
    weather_menu_set(v);
    check(settings().clouds_physics_intensity == 2.5f and settings_generation() == generation + 1u,
          "menu: a change published, settings() has it and the generation is one more");
    check(settings().clouds_size_var == 0.9f, "menu: a value over its range held to it (the ini's clamp)");
    check(settings().clouds_mode == 0u and settings().clouds_haze == 0.05f, "menu: the other settings as they were");
    std::string const before{file_text(ini)};
    weather_menu_commit();
    edplugin_common::log_flush();
    std::string const logged{file_text(log)};
    check(count_of(logged, "menu: clouds_physics_intensity 2.5\n") == 1 and count_of(logged, "menu: clouds_size_var 0.9\n") == 1
            and count_of(logged, "menu: ") == 2,
          "menu: the commit logs one line a changed row");
    check(file_text(ini) == ini_with_value(ini_with_value(before, "clouds_physics_intensity", "2.5"), "clouds_size_var", "0.9"),
          "menu: the commit saves the changed rows to the ini");
    weather_menu_commit();
    edplugin_common::log_flush();
    check(count_of(file_text(log), "menu: ") == 2, "menu: a commit with nothing changed logs nothing");

    // the player edits the ini afterwards: the next read wins
    Sleep(1100);
    refresh_live_settings();  // the menu's own save: not read again
    std::string const edited{ini_with_value(file_text(ini), "clouds_physics_intensity", "3")};
    Sleep(50);
    write_whole_file(ini, edited.data(), edited.size());
    Sleep(1100);
    refresh_live_settings();
    check(settings().clouds_physics_intensity == 3.f, "menu: a read of the ini changed after the menu's change wins");
    weather_menu_commit();
    edplugin_common::log_flush();
    check(count_of(file_text(log), "menu: ") == 2, "menu: a value from the ini is not taken for the menu's change");
    }

  ///\brief W1.1 criterion 1: the save writes into the file as it is at the save, the key's line only; a key whose line
  /// the player changed since edworld's last read keeps the file's value, nothing written, the menu's row takes it.
  /// After menu_publish
  auto save_fresh(std::wstring const & dir) -> void
    {
    std::wstring const ini{dir + L"\\" + plugin_name + L".ini"};
    std::wstring const log{dir + L"\\" + plugin_name + L".log"};
    constexpr std::size_t intensity{static_cast<std::size_t>(weather_row_e::physics_intensity)};
    Sleep(1100);
    refresh_live_settings();
    // the player changes another key; the watch has not read it yet when the menu saves
    std::string const other{ini_with_value(file_text(ini), "clouds_tint", "2.5")};
    write_whole_file(ini, other.data(), other.size());
    weather_values_t v{weather_values(settings())};
    v[intensity] = 1.5f;
    weather_menu_set(v);
    weather_menu_commit();
    check(file_text(ini) == ini_with_value(other, "clouds_physics_intensity", "1.5"),
          "save: into the file as it is at the save (the player's unread change of another key kept), the key's line only");

    // the player changes the same key; the watch has not read it yet when the menu saves
    Sleep(1100);
    refresh_live_settings();
    std::string const same{ini_with_value(file_text(ini), "clouds_physics_intensity", "3.5")};
    write_whole_file(ini, same.data(), same.size());
    v = weather_values(settings());
    v[intensity] = 0.5f;
    weather_menu_set(v);
    weather_menu_commit();
    edplugin_common::log_flush();
    check(file_text(ini) == same, "save: a key whose line the player changed since the last read: nothing written");
    check(settings().clouds_physics_intensity == 3.5f and weather_values(settings())[intensity] == 3.5f,
          "save: the file's value wins, the menu's row takes it");
    check(count_of(file_text(log), "settings: clouds_physics_intensity changed in ") == 1, "save: the player's change kept, logged");
    }

  // the keys as the test holds them (weather_menu_test_keys): a key's being down by its virtual key, the game's window
  // in front, and how many times the menu read a key
  std::array<bool, 256> held{};
  bool front{true};
  int reads{};

  auto test_down(int virtual_key) noexcept -> bool
    {
    ++reads;
    return held[static_cast<std::size_t>(virtual_key) & 0xffu];
    }

  auto test_front() noexcept -> bool { return front; }

  constexpr std::size_t vk_f10{0x79u}, vk_down{0x28u}, vk_right{0x27u};

  std::uint64_t frame_now{100u};
  std::uint64_t ms_now{1'000'000u};

  ///\brief the menu's next frame (build_info_after's count one more), `ms` later, the keys as `held`
  auto next_frame(std::uint64_t ms = 16u) -> void
    {
    ms_now += ms;
    weather_menu_input(++frame_now, ms_now);
    }

  ///\brief a key down for a frame, then up for one
  auto tap(std::size_t vk) -> void
    {
    held[vk] = true;
    next_frame();
    held[vk] = false;
    next_frame();
    }

  auto intensity() -> float { return settings().clouds_physics_intensity; }

  ///\brief W1.1 criterion 3: the keys read once a frame of build_info_after's count: a second call with the same
  /// count reads nothing, a skipped count only reads the keys later (a held key no new press). The menu is left open
  /// on clouds_physics_intensity. After save_fresh (the settings started)
  auto frames() -> void
    {
    weather_menu_test_keys({test_down, test_front});
    tap(vk_f10);
    check(weather_menu_open(), "frames: menu_key (F10) opens the menu");
    tap(vk_down);  // line 1: storm (W4)
    tap(vk_down);  // line 2: clouds_physics_intensity
    float const v0{intensity()};
    held[vk_right] = true;
    next_frame();
    float const v1{intensity()};
    check(v1 == weather_step(weather_row_e::physics_intensity, v0, 1, false), "frames: Right pressed: one step");
    int const before{reads};
    weather_menu_input(frame_now, ms_now + 1000u);  // the same frame again, past the repeat's time
    check(reads == before and intensity() == v1, "frames: a second call in the same frame reads no key and changes nothing");
    ++frame_now;  // a frame skipped, Right still held, before the repeat's time
    next_frame();
    check(reads > before and intensity() == v1, "frames: after a skipped frame a held key is no new press");
    held[vk_right] = false;
    ++frame_now;
    next_frame();
    held[vk_right] = true;
    ++frame_now;
    next_frame();
    check(intensity() == weather_step(weather_row_e::physics_intensity, v1, 1, false),
          "frames: released and pressed again across skipped frames: one more step");
    held[vk_right] = false;
    next_frame();
    }

  // the menu's writer as the test holds it (weather_menu_test_writer): failing while `write_fails`, else the real one
  bool write_fails{true};
  int writes{};
  bool wrote_intensity{};  ///< the last write named clouds_physics_intensity

  auto test_writer(std::span<std::string_view const> names, bool say) noexcept -> bool
    {
    ++writes;
    wrote_intensity = false;
    for(std::string_view const n: names)
      wrote_intensity = wrote_intensity or n == "clouds_physics_intensity";
    if(not write_fails)
      return save_live_settings(names, say);
    if(say)
      log_line("test: the ini could not be written");
    return false;
    }

  ///\brief W1.1 criterion 4: a failed write leaves the row unsaved, written again at the next commit and at the menu's
  /// closing, one log line a run of failures. After frames (the menu open on clouds_physics_intensity)
  auto failed_save(std::wstring const & dir) -> void
    {
    std::wstring const ini{dir + L"\\" + plugin_name + L".ini"};
    std::wstring const log{dir + L"\\" + plugin_name + L".log"};
    weather_menu_test_writer(test_writer);
    auto const said{[&]
                      {
                        edplugin_common::log_flush();
                        return count_of(file_text(log), "test: the ini could not be written");
                      }};
    std::string const before{file_text(ini)};
    tap(vk_right);  // committed at the release: the write fails
    check(writes == 1 and wrote_intensity and said() == 1, "failed save: written at the commit, failed, logged");
    tap(vk_right);
    check(writes == 2 and wrote_intensity and said() == 1, "failed save: the row still unsaved, written again at the next commit, not logged again");
    tap(vk_f10);  // closed
    check(not weather_menu_open() and writes == 3 and wrote_intensity and said() == 1, "failed save: written again at the menu's closing");
    check(file_text(ini) == before, "failed save: the ini as it was");
    write_fails = false;
    tap(vk_f10);
    tap(vk_f10);  // opened and closed: the unsaved row written now
    check(writes == 4 and wrote_intensity, "failed save: written again at the next closing");
    std::string const value{std::format("{:g}", static_cast<double>(intensity()))};
    check(file_text(ini) == ini_with_value(before, "clouds_physics_intensity", value), "failed save: the ini has the row's value");
    tap(vk_f10);
    tap(vk_f10);
    check(writes == 4, "failed save: once written, nothing more to write at the closing");
    write_fails = true;
    tap(vk_f10);
    tap(vk_down);  // to clouds_weather... back to intensity below
    held[0x26u] = true;  // Up
    next_frame();
    held[0x26u] = false;
    next_frame();
    tap(vk_right);
    check(writes == 5 and said() == 2, "failed save: a new run of failures logged again, once");
    write_fails = false;
    tap(vk_f10);
    check(writes == 6, "failed save: written at the closing");
    weather_menu_test_writer(nullptr);
    }

  ///\brief W1.1 criterion 7: a key held as the game's window comes back to the front is no press, nor a repeat, until it
  /// has been up. After failed_save (the menu closed, its line clouds_physics_intensity)
  auto focus() -> void
    {
    constexpr std::size_t vk_left{0x25u};
    tap(vk_f10);
    check(weather_menu_open(), "focus: the menu open");
    float const v0{intensity()};
    front = false;
    next_frame();
    held[vk_left] = true;  // pressed while another window is in front
    next_frame();
    front = true;
    next_frame();
    check(intensity() == v0, "focus: a key held as the game's window comes back is no press");
    next_frame(1000u);
    check(intensity() == v0, "focus: nor a repeat while it stays held");
    held[vk_left] = false;
    next_frame();
    held[vk_left] = true;
    next_frame();
    check(intensity() == weather_step(weather_row_e::physics_intensity, v0, -1, false), "focus: up, then down again: a press");
    held[vk_left] = false;
    next_frame();
    front = false;
    next_frame();
    held[vk_f10] = true;
    front = true;
    next_frame();
    check(weather_menu_open(), "focus: menu_key held as the game's window comes back does not close the menu");
    held[vk_f10] = false;
    next_frame();
    tap(vk_f10);
    check(not weather_menu_open(), "focus: menu_key pressed after: closed");
    }

  ///\brief every menu row a live setting of the group Clouds in the table, and the menu's lines made from them
  auto rows() -> void
    {
    using namespace std::string_view_literals;
    std::array<std::string_view, weather_row_count> ranges{};
    bool live{true};
    for(std::size_t i{}; i != weather_row_count; ++i)
      {
      ranges[i] = menu_setting_range(weather_rows[i].key);
      if(ranges[i].empty())
        {
        live = false;
        std::printf("      %s: not a live setting of the group Clouds\n", std::string{weather_rows[i].key}.c_str());
        }
      }
    check(live, "rows: each menu row a live setting of the group Clouds, its range from the table");
    check(menu_setting_range("clouds_cover").empty() and menu_setting_range("build_info").empty(),
          "rows: an at_start setting has no range for the menu");
    weather_values_t now{weather_physical};
    now[static_cast<std::size_t>(weather_row_e::haze)] = 0.2f;
    now[static_cast<std::size_t>(weather_row_e::snow)] = 0.f;
    menu_view_t const closed_preset{make_menu_view(now, weather_physical, 4u, 0u, "F10", ranges)};
    check(std::string_view{closed_preset.title.data()} == "WEATHER   F10 closes", "view: the title names menu_key");
    check(std::string_view{closed_preset.lines[0].value.data()} == "Custom", "view: the preset's line says Custom for values of none");
    constexpr std::size_t haze{static_cast<std::size_t>(weather_row_e::haze)};
    check(std::string_view{closed_preset.lines[haze + 1u].value.data()} == "0.20 *" and closed_preset.lines[haze + 1u].changed
            and closed_preset.lines[haze + 1u].label == "Haze" and closed_preset.lines[haze + 1u].key == "clouds_haze"
            and closed_preset.lines[haze + 1u].range == ranges[haze],
          "view: a number's line: its label and key, its value, changed since opening, its range");
    // a row's line: 1 + its index (line 0 the preset's)
    constexpr std::size_t snow_line{1u + static_cast<std::size_t>(weather_row_e::snow)};
    constexpr std::size_t aurora_line{1u + static_cast<std::size_t>(weather_row_e::aurora)};
    check(std::string_view{closed_preset.lines[snow_line].value.data()} == "off *"
            and std::string_view{closed_preset.lines[aurora_line].value.data()} == "on" and not closed_preset.lines[aurora_line].changed,
          "view: a switch's line says on or off");
    // W4 criterion 6: a `*` on the rows not Physical's, none on Physical's; the preset's line names the preset
    bool physical_plain{true};
    menu_view_t const physical_view{make_menu_view(weather_physical, weather_physical, 0u, 0u, "F10", ranges)};
    for(std::size_t i{1u}; i != menu_line_count; ++i)
      physical_plain = physical_plain and not physical_view.lines[i].not_physical
                       and std::string_view{physical_view.lines[i].value.data()}.find('*') == std::string_view::npos;
    menu_view_t const thunder_view{make_menu_view(weather_presets[5].values, weather_physical, 3u, 5u, "F10", ranges)};
    bool thunder_marked{true};
    for(std::size_t i{}; i != weather_row_count; ++i)
      {
      bool const differs{weather_presets[5].values[i] != weather_physical[i]};
      std::string_view const text{thunder_view.lines[i + 1u].value.data()};
      thunder_marked = thunder_marked and differs == thunder_view.lines[i + 1u].not_physical and differs == text.ends_with(" *");
      }
    check(physical_plain and thunder_marked and std::string_view{thunder_view.lines[0].value.data()} == "Thunderstorm"
            and std::string_view{thunder_view.lines[1].value.data()} == "1.00 *" and thunder_view.lines[1].label == "Storm deck",
          "view: a * on each row not Physical's, none on Physical's; the preset's line names it; Storm deck under it (W4)");
    // W1.1: the four live rows added
    bool added{true};
    for(std::string_view const key: {"clouds_by_kind"sv, "clouds_lumps_by_layer"sv, "aurora_dance"sv, "aurora_flicker"sv})
      {
      bool found{};
      for(std::size_t i{}; i != weather_row_count; ++i)
        found = found or (weather_rows[i].key == key and closed_preset.lines[i + 1u].key == key);
      added = added and found;
      }
    check(added, "rows: clouds_by_kind, clouds_lumps_by_layer, aurora_dance, aurora_flicker are menu lines");
    // W2: the four rows of the overrides, precipitation shown by its names
    bool w2{true};
    for(std::string_view const key: {"precipitation"sv, "precipitation_gain"sv, "fog"sv, "fog_height_m"sv})
      {
      bool found{};
      for(std::size_t i{}; i != weather_row_count; ++i)
        found = found or (weather_rows[i].key == key and closed_preset.lines[i + 1u].key == key);
      w2 = w2 and found;
      }
    check(w2, "rows: precipitation, precipitation_gain, fog, fog_height_m are menu lines (W2)");
    constexpr std::size_t precipitation_line{1u + static_cast<std::size_t>(weather_row_e::precipitation)};
    bool named{true};
    for(float const v: {0.f, 1.f, 2.f, 3.f, 7.f, -1.f})
      {
      weather_values_t shown{weather_physical};
      shown[static_cast<std::size_t>(weather_row_e::precipitation)] = v;
      std::string_view const text{make_menu_view(shown, weather_physical, 0u, 0u, "F10", ranges).lines[precipitation_line].value.data()};
      std::string_view const want{v >= 3.f ? "Rain" : v >= 2.f ? "Snow" : v >= 1.f ? "None" : "Physical"};
      named = named and text == std::string{want} + (v != 0.f ? " *" : "");
      }
    check(named, "view: precipitation shown as Physical, None, Snow, Rain (out of range held to them)");
    settings_t w2_settings{};
    bool round{true};
    for(float const v: {0.f, 1.f, 2.f, 3.f})
      {
      weather_set(w2_settings, weather_row_e::precipitation, v);
      round = round and w2_settings.precipitation == static_cast<std::uint32_t>(v)
              and weather_value(w2_settings, weather_row_e::precipitation) == v;
      }
    weather_set(w2_settings, weather_row_e::fog, 0.45f);
    weather_set(w2_settings, weather_row_e::fog_height, 1200.f);
    weather_set(w2_settings, weather_row_e::precipitation_gain, 2.5f);
    check(round and w2_settings.fog == 0.45f and w2_settings.fog_height_m == 1200.f and w2_settings.precipitation_gain == 2.5f,
          "rows: the W2 rows set and read their settings");
    // W3 (W2 finding 4): every row a label of its own, not its key; the key kept beside it
    bool labelled{true};
    for(std::size_t i{}; i != weather_row_count; ++i)
      labelled = labelled and not weather_rows[i].label.empty() and weather_rows[i].label != weather_rows[i].key
                 and closed_preset.lines[i + 1u].label == weather_rows[i].label and closed_preset.lines[i + 1u].key == weather_rows[i].key;
    auto const label_of{[](weather_row_e row) { return weather_row(row).label; }};
    check(labelled and label_of(weather_row_e::precipitation) == "Precipitation" and label_of(weather_row_e::precipitation_gain) == "Precip. amount"
            and label_of(weather_row_e::fog) == "Fog" and label_of(weather_row_e::fog_height) == "Fog height"
            and label_of(weather_row_e::lightning) == "Lightning" and label_of(weather_row_e::lightning_gain) == "Lightning strength"
            and label_of(weather_row_e::dust) == "Dust",
          "rows: each row shows a label (Precipitation, Precip. amount, Fog, Fog height, Lightning, ...), its key beside it (W3)");
    check(weather_step(weather_row_e::fog_height, 300.f, 1, false) == 310.f and weather_step(weather_row_e::fog_height, 300.f, -1, true) == 200.f
            and weather_step(weather_row_e::fog_height, 13.f, 1, false) == 20.f and weather_step(weather_row_e::fog_height, 20.f, -1, false) == 10.f
            and std::string_view{make_menu_view(weather_physical, weather_physical, 0u, 0u, "F10", ranges)
                                   .lines[1u + static_cast<std::size_t>(weather_row_e::fog_height)].value.data()} == "300",
          "steps: fog_height_m steps 10 m, Shift 100 m, shown in whole metres (W3, ISSUES W2-3)");
    // W3: lightning, lightning_gain and dust; lightning by its names
    bool w3{true};
    for(std::string_view const key: {"lightning"sv, "lightning_gain"sv, "dust"sv})
      {
      bool found{};
      for(std::size_t i{}; i != weather_row_count; ++i)
        found = found or weather_rows[i].key == key;
      w3 = w3 and found;
      }
    check(w3, "rows: lightning, lightning_gain, dust are menu lines (W3)");
    constexpr std::size_t lightning_line{1u + static_cast<std::size_t>(weather_row_e::lightning)};
    bool lightning_named{true};
    for(float const v: {0.f, 1.f, 2.f, 3.f, 9.f, -2.f})
      {
      weather_values_t shown{weather_physical};
      shown[static_cast<std::size_t>(weather_row_e::lightning)] = v;
      std::string_view const text{make_menu_view(shown, weather_physical, 0u, 0u, "F10", ranges).lines[lightning_line].value.data()};
      std::string_view const want{v >= 3.f ? "Frequent" : v >= 2.f ? "Thick cloud" : v >= 1.f ? "Storms" : "None"};
      lightning_named = lightning_named and text == std::string{want} + (v != 0.f ? " *" : "");
      }
    check(lightning_named, "view: lightning shown as None, Storms, Thick cloud, Frequent (out of range held to them)");
    settings_t w3_settings{};
    bool w3_round{true};
    for(float const v: {0.f, 1.f, 2.f, 3.f})
      {
      weather_set(w3_settings, weather_row_e::lightning, v);
      w3_round = w3_round and w3_settings.lightning == static_cast<std::uint32_t>(v) and weather_value(w3_settings, weather_row_e::lightning) == v;
      }
    weather_set(w3_settings, weather_row_e::lightning_gain, 2.5f);
    weather_set(w3_settings, weather_row_e::dust, 0.65f);
    check(w3_round and w3_settings.lightning_gain == 2.5f and w3_settings.dust == 0.65f and weather_value(w3_settings, weather_row_e::dust) == 0.65f,
          "rows: the W3 rows set and read their settings");
    // W3 (W2 finding 2): the menu's window: the selected line always shown, no more lines than slots, markers counting
    // what is hidden, all lines when they fit
    bool windowed{true};
    for(std::size_t slots{}; slots != 30u; ++slots)
      for(std::size_t selected{}; selected != menu_line_count; ++selected)
        {
        menu_window_t const w{menu_window(menu_line_count, selected, slots)};
        windowed = windowed and selected >= w.first and selected < w.first + w.shown and w.above == w.first
                   and w.first + w.shown + w.below == menu_line_count
                   and (w.scrolls ? w.shown + 2u <= std::max<std::size_t>(slots, 3u) : w.shown == menu_line_count and slots >= menu_line_count);
        }
    check(windowed, "view: the rows scroll: the selected line in view, at most the slots that fit, the hidden lines counted (W3)");
    menu_view_t const picking{make_menu_view(weather_physical, weather_physical, 0u, 3u, "F10", ranges)};
    check(std::string_view{picking.lines[0].value.data()} == "< Storm >" and menu_line_range(picking, 0u) == "Enter applies it (now Physical)",
          "view: on the preset's line the preset picked, Enter to apply it");
    menu_view_t const copied{picking};  // W1.1 criterion 8: the note is the view's own, a copy has its own
    check(menu_line_range(copied, 0u) == "Enter applies it (now Physical)"
            and menu_line_range(copied, 0u).data() == copied.preset_note.data(),
          "view: a copy of the view shows its own note");
    }

  ///\brief W2 criterion 1: precipitation 0 gives the snow's values exactly as before W2 (hooks.cc atmo_snow_values as it
  /// was at 57b674a, written out here), for every kind; 1 nothing; 2 snow and 3 rain on any known kind
  auto precipitation() -> void
    {
    struct before_t
      {
      bool drawn;
      float v0, v1, v2;
      };
    // upstream's: nothing without `snow`; snow_of's amounts times snow_most and the gain, the fall by gravity and its air
    auto const before{[](atmosphere_kind_e kind, bool cold, bool snow, float gain, double gravity) -> before_t
                        {
                          if(not snow)
                            return {};
                          snow_t const s{snow_of(kind, cold)};
                          if(s.under_clouds <= 0.f)
                            return {};
                          float const g{std::max(gain, 0.f)};
                          return {true, s.under_clouds * snow_most * g, s.clear * snow_most * g, snow_fall_speed(gravity, s.air_density)};
                        }};
    bool same{true}, none{true}, snow_any{true}, rain_any{true}, unknown_none{true};
    int compared{};
    for(int k{}; k <= static_cast<int>(atmosphere_kind_e::water); ++k)
      {
      auto const kind{static_cast<atmosphere_kind_e>(k)};
      for(bool const cold: {false, true})
        for(bool const snow: {false, true})
          for(float const gain: {0.f, 1.f, 2.5f, -1.f})
            for(double const gravity: {0.06, 0.13, 1.0, 2.9})
              {
              before_t const b{before(kind, cold, snow, gain, gravity)};
              precipitation_values_t const now{precipitation_values(precipitation_of(kind, cold, 0u, snow, gain, 2.f), gravity)};
              // every byte the cbuffer gets: values 112..114 and the streak (128, 0 before W2)
              bool const equal{b.drawn == now.drawn and std::memcmp(&b.v0, &now.under, sizeof(float)) == 0
                               and std::memcmp(&b.v1, &now.clear, sizeof(float)) == 0 and std::memcmp(&b.v2, &now.fall, sizeof(float)) == 0
                               and now.streak == 0.f};
              if(not equal)
                std::printf("      kind %d cold %d snow %d gain %g gravity %g: before %d %g %g %g, now %d %g %g %g\n", k, cold, snow,
                            static_cast<double>(gain), gravity, b.drawn, static_cast<double>(b.v0), static_cast<double>(b.v1),
                            static_cast<double>(b.v2), now.drawn, static_cast<double>(now.under), static_cast<double>(now.clear),
                            static_cast<double>(now.fall));
              same = same and equal;
              ++compared;
              none = none and not precipitation_values(precipitation_of(kind, cold, 1u, snow, gain, 1.f), gravity).drawn;
              precipitation_values_t const s{precipitation_values(precipitation_of(kind, cold, 2u, snow, gain, 1.f), gravity)};
              precipitation_values_t const r{precipitation_values(precipitation_of(kind, cold, 3u, snow, gain, 1.f), gravity)};
              if(kind == atmosphere_kind_e::unknown)
                unknown_none = unknown_none and not s.drawn and not r.drawn;
              else
                {
                snow_any = snow_any and s.drawn and s.streak == 0.f and s.under == snow_most and s.clear == 0.f;
                rain_any = rain_any and r.drawn and r.streak == 1.f and r.under == snow_most and r.fall > s.fall;
                }
              }
      }
    check(same and compared == 16 * 2 * 2 * 4 * 4,
          std::format("precipitation: 0 gives every kind's snow values as before W2, byte for byte ({} cases)", compared));
    check(none, "precipitation: 1 gives nothing on any kind");
    check(snow_any, "precipitation: 2 snows on every known kind, `snow` on or off, crystals");
    check(rain_any, "precipitation: 3 rains on every known kind, as streaks, falling faster than its snow");
    check(unknown_none, "precipitation: 2 and 3 give nothing where the kind is not known");
    check(precipitation_values(precipitation_of(atmosphere_kind_e::water, false, 9u, false, 1.f, 1.f), 1.0).streak == 1.f,
          "precipitation: a value over 3 as 3");
    check(precipitation_values(precipitation_of(atmosphere_kind_e::water, false, 3u, false, 1.f, 2.f), 1.0).under == 2.f * snow_most,
          "precipitation: precipitation_gain scales an override");
    check(close_to(rain_fall_speed(1.0, 1.2), 6.5f) and rain_fall_speed(0.13, 0.00206) == 40.f,
          "precipitation: rain 6.5 m/s in the Earth's air, held to 40 m/s in a thin one");
    settings_t s{};
    s.precipitation = 7u;
    s.precipitation_gain = 5.f;
    clouds_settings_held(s);
    check(s.precipitation == 3u and s.precipitation_gain == 3.f, "precipitation: held to 0..3 and its gain to 0..3");
    }

  ///\brief W3 (W2 finding 1): with clouds_by_kind 0 the overrides keep the planet they are drawn for; with all of them
  /// off the values are the pre-W3 path's (the early return: nothing past the frame's own, as an unknown kind's)
  auto overrides_by_kind() -> void
    {
    clouds_planet_t p{};
    p.kind = atmosphere_kind_e::water;
    p.radius = 5.4e6f;
    p.kind_weight = 0.75f;
    p.day_s = 30.f * 3600.f;
    p.day_fade = 1.f;
    clouds_frame_t const f{};
    settings_t plain{};
    plain.clouds_by_kind = 0u;
    settings_t unknown{};
    clouds_planet_t p_unknown{p};
    p_unknown.kind = atmosphere_kind_e::unknown;
    std::array<float, clouds_value_count> a{}, b{};
    (void)clouds_values(plain, plain, p, f, a);
    (void)clouds_values(unknown, unknown, p_unknown, f, b);
    check(a == b and a[132] == 0.f and a[133] == 0.f,
          "overrides: clouds_by_kind 0 with every override off gives an unknown kind's values, nothing for the overrides (W3)");
    bool each{true};
    for(int which{}; which != 3; ++which)
      {
      settings_t s{plain};
      if(which == 0)
        s.precipitation = 3u;
      else if(which == 1)
        s.precipitation = 2u;
      else
        s.fog = 0.3f;
      (void)clouds_values(s, s, p, f, a);
      each = each and a[132] == p.radius and a[133] == p.kind_weight and a[33] == 0.f and a[34] == 0.f;
      }
    check(each, "overrides: clouds_by_kind 0 with rain, forced snow or fog: drawn over the planet the clouds are for (W3)");
    settings_t kind_on{};
    kind_on.fog = 0.3f;
    (void)clouds_values(kind_on, kind_on, p, f, a);
    check(a[132] == 0.f and a[33] == p.radius, "overrides: with the kind's clouds they follow the kind as before (W3)");
    }

  ///\brief W3: the lightning's schedule (src/lightning.h): the same planet and time the same flashes, a few a minute about
  /// the eye at 1, more at 3, none at 0; each 0.1..0.4 s with one or two re-strikes; at most four live, the brightest first
  auto lightning() -> void
    {
    std::uint64_t const seed{5400000u};
    float const radius{5.4e6f};
    cyclone_set_t const storms{cyclones_of(2.f, seed, 1.f)};
    bool same{true};
    for(int i{}; i != 2000; ++i)
      {
      double const now{1000.0 + i * 0.013};
      lightning_live_t const a{lightning_of(3u, 1.f, seed, radius, storms, now)}, b{lightning_of(3u, 1.f, seed, radius, storms, now)};
      same = same and a.count == b.count;
      for(std::uint32_t k{}; same and k != a.count; ++k)
        same = a.power[k] == b.power[k] and a.at[k].start == b.at[k].start and a.at[k].dir == b.at[k].dir;
      }
    check(same, "lightning: the same planet at the same time flashes the same (deterministic)");
    // how many start in ten minutes, by source
    auto const starts{[&](std::uint32_t mode, std::uint32_t source, std::uint64_t planet) -> int
                        {
                          lightning_rate_t const rate{lightning_rate(mode)};
                          int n{};
                          for(std::int64_t slot{}; slot != static_cast<std::int64_t>(600.0 / lightning_slot_s); ++slot)
                            {
                            lightning_flash_t f{};
                            bool const storm{source < lightning_eye_source};
                            if(lightning_flash(planet, slot, source, storm ? rate.storm : rate.eye, storm ? &storms.at[0] : nullptr, radius, f))
                              ++n;
                            }
                          return n;
                        }};
    int const eye1{starts(1u, lightning_eye_source, seed)}, eye3{starts(3u, lightning_eye_source, seed)};
    int const storm1{starts(1u, 0u, seed)}, eye0{starts(0u, lightning_eye_source, seed)};
    int const other{starts(1u, lightning_eye_source, seed + 1u)};
    std::printf("      lightning in 10 minutes: about the eye %d at 1, %d at 3, %d at 0; a storm's %d at 1; another planet %d at 1\n", eye1, eye3,
                eye0, storm1, other);
    check(eye1 >= 20 and eye1 <= 60, "lightning: 1 gives 2..6 flashes a minute about the eye");
    check(eye3 >= 2 * eye1 and eye3 <= 400, "lightning: 3 gives several times more, at most 40 a minute (W4: 36)");
    // W4 criterion 3: at Frequent a flash about the eye at least every 5 s: one start in 95% of the 5 s spans of 10 minutes
    // and more (36 a minute; 5 s without one e^-3 of the time), over three planets
    for(std::uint64_t const planet: {seed, seed + 7u, std::uint64_t{2892152u}})
      {
      int spans{}, with_one{};
      std::array<bool, 120> started{};
      for(std::int64_t slot{}; slot != static_cast<std::int64_t>(600.0 / lightning_slot_s); ++slot)
        {
        lightning_flash_t f{};
        if(lightning_flash(planet, slot, lightning_eye_source, lightning_rate(3u).eye, nullptr, radius, f))
          started[static_cast<std::size_t>(f.start / 5.0) % started.size()] = true;
        }
      for(bool const b: started)
        {
        ++spans;
        with_one += b ? 1 : 0;
        }
      std::printf("      lightning 3 about the eye of planet %llu: a flash starts in %d of %d spans of 5 s\n",
                  static_cast<unsigned long long>(planet), with_one, spans);
      check(with_one * 100 >= spans * 90, "lightning: Frequent: a flash about the eye in 90% of 5 s spans and more (W4)");
      }
    // W4: the bolt of the first strike only, its seed the flash's own
    {
    lightning_flash_t f{};
    std::int64_t slot{};
    while(not lightning_flash(seed, slot, lightning_eye_source, lightning_rate(3u).eye, nullptr, radius, f))
      ++slot;
    float const first{lightning_first_strike(f, f.start + 0.01)};
    float const later{lightning_first_strike(f, f.start + static_cast<double>(f.strike_at[1]) + 0.01)};
    float const before{lightning_first_strike(f, f.start - 0.01)};
    check(first > 0.5f and later < 0.5f * first and before == 0.f and lightning_first_strike(f, f.start + 1.0) == 0.f,
          "lightning: the bolt: bright at the first strike, faded by the re-strike, none before or a second on (W4)");
    check(lightning_bolt_seed(f) == lightning_bolt_seed(f) and lightning_bolt_seed(f) >= 0.f and lightning_bolt_seed(f) < 1.f,
          "lightning: the bolt's seed the same for the flash, 0..1 (W4)");
    }
    check(eye0 == 0 and lightning_of(0u, 1.f, seed, radius, storms, 1000.0).count == 0u, "lightning: 0 gives none");
    check(storm1 >= 30 and storm1 <= 90, "lightning: a storm flashes 3..9 times a minute at 1");
    // each flash: its time, its strikes and its envelope; a near one within lightning_near_m, a storm's in its inner half
    bool shaped{true};
    float most{};
    for(std::int64_t slot{}; slot != 4000; ++slot)
      for(std::uint32_t source: {0u, lightning_eye_source})
        {
        lightning_flash_t f{};
        if(not lightning_flash(seed, slot, source, 20.f, source == 0u ? &storms.at[0] : nullptr, radius, f))
          continue;
        shaped = shaped and f.duration >= 0.1f and f.duration <= 0.4f and (f.strikes == 2u or f.strikes == 3u)
                 and f.strike_at[f.strikes - 1u] == f.duration and f.start >= static_cast<double>(slot) * lightning_slot_s
                 and lightning_envelope(f, f.start - 0.001) == 0.f
                 and lightning_envelope(f, f.start + f.duration + lightning_tail_s + 0.001) == 0.f
                 and lightning_envelope(f, f.start + 0.004) > 0.99f;
        for(double t{f.start}; t < f.start + 0.6; t += 0.002)
          most = std::max(most, lightning_envelope(f, t));
        if(f.about_eye)
          shaped = shaped and std::sqrt(f.dir[0] * f.dir[0] + f.dir[1] * f.dir[1]) * radius <= lightning_near_m * 1.001f;
        else
          {
          cyclone_t const & c{storms.at[0]};
          float const along{f.dir[0] * c.x + f.dir[1] * c.y + f.dir[2] * c.z};
          shaped = shaped and along > std::cos(0.51f * c.size);
          }
        }
    check(shaped and most <= 1.f, "lightning: each flash 0.1..0.4 s with one or two re-strikes, its envelope 0..1 and none outside it");
    bool live_ok{true};
    std::uint32_t seen_most{};
    for(int i{}; i != 20000; ++i)
      {
      lightning_live_t const l{lightning_of(3u, 2.f, seed, radius, storms, 1000.0 + i * 0.011)};
      seen_most = std::max(seen_most, l.count);
      for(std::uint32_t k{}; k != l.count; ++k)
        live_ok = live_ok and l.power[k] > 0.f and l.power[k] <= 2.f and (k == 0u or l.power[k] <= l.power[k - 1u]);
      }
    check(live_ok and seen_most >= 2u and seen_most <= lightning_live_most, "lightning: at most four live, the brightest first, the gain applied");
    // the values for the shader: none with lightning 0, the flashes' rows with it
    clouds_planet_t p{};
    p.kind = atmosphere_kind_e::water;
    p.radius = radius;
    p.kind_weight = 1.f;
    p.day_s = 30.f * 3600.f;
    p.day_fade = 1.f;
    settings_t s{};
    std::array<float, clouds_value_count> v{};
    bool off_zero{true}, some_on{};
    for(int i{}; i != 3000; ++i)
      {
      clouds_frame_t f{};
      f.flicker_s = 1000.0 + i * 0.05;
      f.seconds = static_cast<float>(f.flicker_s);
      s.lightning = 0u;
      (void)clouds_values(s, s, p, f, v);
      for(std::size_t k{134u}; k != 168u; ++k)
        off_zero = off_zero and (k == 135u or (k >= 156u and k < 160u) or v[k] == 0.f);
      s.lightning = 2u;
      (void)clouds_values(s, s, p, f, v);
      some_on = some_on or v[152] > 0.f;
      }
    check(off_zero and some_on, "lightning: 0 leaves the flashes' values 0, 2 fills them");
    }

  ///\brief W4 criterion 1: the storm deck (src/storm_deck.h): 0 leaves every value as it was, 1 the deck on the kind's
  /// layer and on the clouds above (a planet of no kind known), 0.5 halfway; the presets and the menu's row
  auto storm_deck_values() -> void
    {
    clouds_planet_t p{};
    p.kind = atmosphere_kind_e::sulphur_dioxide;
    p.radius = 2892152.f;
    p.kind_weight = 1.f;
    p.day_s = 30.f * 3600.f;
    p.day_fade = 1.f;
    clouds_frame_t f{};
    f.seconds = 1000.f;
    f.flicker_s = 1000.0;
    settings_t s{};
    s.clouds_physics_intensity = 2.f;
    s.clouds_weather = 2.f;
    std::array<float, clouds_value_count> off{}, half{}, full{}, before{};
    (void)clouds_values(s, s, p, f, before);
    s.storm = 0.f;
    (void)clouds_values(s, s, p, f, off);
    s.storm = 0.5f;
    (void)clouds_values(s, s, p, f, half);
    s.storm = 1.f;
    (void)clouds_values(s, s, p, f, full);
    check(off == before, "storm deck: 0 leaves every value as it was");
    float const base_m{(full[35]) * p.radius};
    std::printf("      storm deck on SulphurDioxide: floor %.0f m (was %.0f), top %.0f m (was %.0f), cover %.2f (was %.2f), opacity %.2f "
                "(was %.2f), density %.2f (was %.2f), gain from under %.3f (was %.3f), weather %.2f (was %.2f)\n",
                static_cast<double>(base_m), static_cast<double>(off[35] * p.radius), static_cast<double>(full[36] * p.radius),
                static_cast<double>(off[36] * p.radius), static_cast<double>(full[37]), static_cast<double>(off[37]),
                static_cast<double>(full[38]), static_cast<double>(off[38]), static_cast<double>(full[5]), static_cast<double>(off[5]),
                static_cast<double>(full[9]), static_cast<double>(off[9]), static_cast<double>(full[89]), static_cast<double>(off[89]));
    check(base_m > 1500.f and base_m < 2000.f and full[36] > off[36] and full[37] == storm_deck_cover and full[38] == storm_deck_opacity
            and full[5] > off[5] and full[9] < 0.5f * off[9] and full[89] == 0.f,
          "storm deck: 1 lowers the floor to 1.5..2 km, raises the top, the cover and opacity to the deck's, thickens it, darkens its underside, "
          "closes the weather's clear regions");
    bool halfway{true};
    for(std::size_t const k: {5u, 9u, 35u, 36u, 37u, 38u, 89u})
      halfway = halfway and std::fabs(half[k] - 0.5f * (off[k] + full[k])) <= 1e-4f * std::max(1.f, std::fabs(full[k]));
    check(halfway, "storm deck: 0.5 gives each value halfway (a linear blend)");
    // a planet whose kind is not known: the clouds above (0..9) become the deck
    clouds_planet_t unknown{p};
    unknown.kind = atmosphere_kind_e::unknown;
    std::array<float, clouds_value_count> plain_off{}, plain_on{};
    s.storm = 0.f;
    (void)clouds_values(s, s, unknown, f, plain_off);
    s.storm = 1.f;
    (void)clouds_values(s, s, unknown, f, plain_on);
    check(plain_on[0] * unknown.radius > 1500.f and plain_on[0] * unknown.radius < 2000.f and plain_on[2] == storm_deck_cover
            and plain_on[6] == storm_deck_opacity and plain_on[9] < plain_off[9] and plain_on[5] > plain_off[5],
          "storm deck: on a planet of no kind known the clouds above become the deck");
    settings_t held{};
    held.storm = 7.f;
    clouds_settings_held(held);
    settings_t nan{};
    nan.storm = std::nanf("");
    clouds_settings_held(nan);
    check(held.storm == 1.f and nan.storm == 0.f, "storm deck: storm held to 0..1, NaN as 0");
    auto const value{[](std::size_t preset, weather_row_e row) { return weather_presets[preset].values[static_cast<std::size_t>(row)]; }};
    check(value(3, weather_row_e::storm) == 1.f and value(5, weather_row_e::storm) == 1.f and value(2, weather_row_e::storm) == 0.5f
            and value(0, weather_row_e::storm) == 0.f,
          "storm deck: Storm and Thunderstorm set it to 1, Overcast to 0.5, Physical 0");
    check(weather_rows[0].key == "storm" and weather_rows[0].label == "Storm deck"
            and make_menu_view(weather_physical, weather_physical, 0u, 0u, "F10", {}).lines[1].label == "Storm deck",
          "storm deck: the menu's row Storm deck directly under the preset's line");
    }

  auto keys() -> void
    {
    bool round_trip{true};
    for(std::uint32_t code{1u}; code <= 0xFEu; ++code)
      round_trip = round_trip and menu_key_of(menu_key_name(code)) == code;
    check(round_trip, "menu_key: every code 0x01..0xFE written by its name reads back as itself");
    check(menu_key_name(0x79u) == "F10" and menu_key_name(0x2Du) == "INSERT" and menu_key_name(0x1Bu) == "0x1B",
          "menu_key: F10, INSERT, a code without a name as 0x1B");
    bool refused{true};
    for(std::uint32_t const code: {0x26u, 0x28u, 0x25u, 0x27u, 0x0Du, 0x08u, 0x10u, 0xA0u, 0xA1u})
      refused = refused and not menu_key_usable(code);
    check(refused and menu_key_usable(0x79u) and menu_key_usable(0x2Du) and menu_key_usable(0x41u),
          "menu_key: Up, Down, Left, Right, Enter, Backspace and Shift refused, F10, INSERT, A taken");
    check(menu_key_of("F10 ") == 0x79u and not menu_key_of("F10x") and not menu_key_of("ctrl"), "menu_key: a name read, a wrong one refused");
    }

  // W5 criterion 1: the menu's draws counted a frame (src/menu_draw_count.h) and the log's line
  auto menu_draw_counts() -> void
    {
    menu_draw_count_t c{};
    // frame 1: the label's point (a game's draw, the menu), then 3 more game draws: the last one after the menu (J)
    c.frame();
    c.back_draw();
    c.menu_draw();
    c.back_draw();
    c.back_draw();
    c.back_draw();
    // frame 2: two game draws, each followed by the menu (the fix's redraw): nothing after it
    c.frame();
    c.back_draw();
    c.menu_draw();
    c.back_draw();
    c.menu_draw();
    // frame 3: a game draw, no menu (K)
    c.frame();
    c.back_draw();
    // frame 4 begins: 3 ended
    c.frame();
    c.back_draw();
    c.menu_draw();
    check(c.frames == 3u and c.no_menu == 1u and c.game_after == 1u, "menu draw count: 3 frames ended, 1 without the menu, 1 drawn over after it");
    check(c.back_spread.least == 1u and c.back_spread.median(c.frames) == 2u and c.back_spread.most == 4u,
          "menu draw count: back-buffer draws a frame min/median/max 1/2/4");
    check(c.menu_spread.least == 0u and c.menu_spread.median(c.frames) == 1u and c.menu_spread.most == 2u,
          "menu draw count: menu draws a frame min/median/max 0/1/2");
    std::string const line{menu_draw_line(c)};
    std::printf("      %s\n", line.c_str());
    check(line == "menu draw 5s: frames 3, back-buffer draws per frame min/median/max 1/2/4, menu draws per frame min/median/max "
                  "0/1/2, frames with 0 menu draws 1, game draws to the back buffer after the menu's last draw: frames 1",
          "menu draw count: the log's line as the plan words it");
    // a new span keeps the frame being counted; frame 4 then ends into it
    c.new_span();
    check(c.frames == 0u and c.in_frame and c.back == 1u and c.menu == 1u, "menu draw count: a new span keeps the frame in progress");
    c.frame();
    check(c.frames == 1u and c.no_menu == 0u and c.game_after == 0u and c.back_spread.median(1u) == 1u, "menu draw count: the kept frame ends into the new span");
    // many draws: the median from the histogram's last bin, the max exact
    menu_draw_count_t many{};
    for(int f{}; f != 3; ++f)
      {
      many.frame();
      for(int d{}; d != 300; ++d)
        many.back_draw();
      }
    many.frame();
    check(many.back_spread.most == 300u and many.back_spread.median(many.frames) == 255u and many.back_spread.least == 300u,
          "menu draw count: over 255 draws the max exact, the median held at the histogram's last bin");
    many.reset();
    check(not many.in_frame and many.frames == 0u and menu_draw_line(many).starts_with("menu draw 5s: frames 0, back-buffer draws per frame min/median/max 0/0/0"),
          "menu draw count: closed, nothing kept; an empty span reads 0");
    }

  // W5 criterion 3: our name on screen and in the log (src/weatherdeck_name.h), the version as the build made it
  auto weatherdeck_texts() -> void
    {
    char line[96]{};
    weatherdeck_corner_text(line, "0.1.0-1234abc", "");
    check(std::string_view{line} == "WEATHERDECK 0.1.0-1234abc", "name: the corner's line WEATHERDECK <version>");
    weatherdeck_corner_text(line, "0.1.0", "d3d11_3dm.dll");
    check(std::string_view{line} == "WEATHERDECK 0.1.0 off: 3Dmigoto before it (d3d11_3dm.dll)", "name: off by 3Dmigoto, WEATHERDECK's name too");
    char cut[12]{};
    weatherdeck_corner_text(cut, "0.1.0-1234abc", "");
    check(std::string_view{cut} == "WEATHERDECK", "name: cut to the buffer, always ended");
    check(weatherdeck_log_header("0.1.0-1234abc", "edworld", "v1.3.0-beta.1-70-g1234abc")
            == "WEATHERDECK 0.1.0-1234abc (edworld v1.3.0-beta.1-70-g1234abc), read-only d3d11 observer",
          "name: the log's first line WEATHERDECK <version> (edworld <upstream describe>)");
    std::string const built{WEATHERDECK_VERSION};
    std::printf("      this build: WEATHERDECK %s (edworld %s)\n", WEATHERDECK_VERSION, WEATHERDECK_UPSTREAM);
    check(std::regex_match(built, std::regex{"[0-9]+\\.[0-9]+\\.[0-9]+(-[0-9a-f]{7}(-dirty)?|-dev)?"}),
          "name: the build's version is VERSION, with the short commit off a tagged clean tree");
    check(std::string_view{WEATHERDECK_UPSTREAM}.starts_with("v") or std::string_view{WEATHERDECK_UPSTREAM} == "dev",
          "name: upstream's describe on its v tags");
    }

  // W5 criterion 4: what was detected, the menu's header line (src/menu_atmosphere.h, weather_menu.cc)
  auto detected_line() -> void
    {
    auto const so2_line{menu_atmosphere_line({atmosphere_kind_e::sulphur_dioxide, 2892152.f, menu_clouds_e::volume})};
    std::string_view const so2{so2_line.data()};
    std::printf("      %s\n", std::string{so2}.c_str());
    check(so2 == "Atmosphere: SulphurDioxide \xC2\xB7 radius 2892 km \xC2\xB7 clouds: volume \xC2\xB7 thin haze",
          "detected: SulphurDioxide, its radius in km, the volume, a thin haze (opacity 0.30)");
    // the class by the table's opacity: < 0.4 thin haze (Argon 0.39), < 0.75 cloud (Nitrogen 0.50, NeonRich 0.58), else dense
    // (ArgonRich 0.78, Water 0.98)
    check(menu_kind_class(atmosphere_kind_e::argon) == "thin haze" and menu_kind_class(atmosphere_kind_e::nitrogen) == "cloud"
            and menu_kind_class(atmosphere_kind_e::methane_rich) == "cloud" and menu_kind_class(atmosphere_kind_e::argon_rich) == "dense cloud"
            and menu_kind_class(atmosphere_kind_e::water) == "dense cloud" and menu_kind_class(atmosphere_kind_e::unknown) == "not classified yet",
          "detected: the class from the kind's opacity (0.4, 0.75), unknown not classified yet");
    bool every{true};
    for(std::size_t k{1}; k <= atmosphere_clouds_table.size(); ++k)
      {
      auto const kind{static_cast<atmosphere_kind_e>(k)};
      auto const kept{menu_atmosphere_line({kind, 3e6f, menu_clouds_e::flat})};
      std::string_view const line{kept.data()};
      every = every and menu_kind_name(kind) != "unknown" and line.find(menu_kind_name(kind)) != std::string_view::npos
              and line.ends_with(menu_kind_class(kind)) and line.size() < 111u;
      }
    check(every, "detected: every kind named as the journal has it, its class at the end, the line within its buffer");
    auto const none_line{menu_atmosphere_line({})};
    std::string_view const none{none_line.data()};
    check(none == "Atmosphere: unknown \xC2\xB7 radius not read \xC2\xB7 clouds: none \xC2\xB7 not classified yet",
          "detected: nothing read yet");
    // which clouds: drawn within the last 2 s, the volume before the flat layer
    check(weather_menu_atmosphere(1000u).clouds == menu_clouds_e::none and weather_menu_atmosphere(1000u).kind == atmosphere_kind_e::unknown,
          "detected: no clouds drawn yet, none");
    weather_menu_note_atmosphere(atmosphere_kind_e::carbon_dioxide, 3687046.f, menu_clouds_e::flat, 10000u);
    check(weather_menu_atmosphere(11000u).clouds == menu_clouds_e::flat and weather_menu_atmosphere(11000u).kind == atmosphere_kind_e::carbon_dioxide
            and weather_menu_atmosphere(11000u).radius_m == 3687046.f,
          "detected: the flat layer drawn 1 s ago, its kind and radius");
    weather_menu_note_atmosphere(atmosphere_kind_e::carbon_dioxide, 3687046.f, menu_clouds_e::volume, 10500u);
    check(weather_menu_atmosphere(11000u).clouds == menu_clouds_e::volume, "detected: the volume and the flat layer both lately: volume");
    check(weather_menu_atmosphere(12400u).clouds == menu_clouds_e::volume and weather_menu_atmosphere(12600u).clouds == menu_clouds_e::none,
          "detected: none 2 s after the last draw");
    }
  }  // namespace

auto main(int argc, char ** argv) -> int
  {
  if(argc != 2)
    {
    std::printf("usage: weather_test.exe <scratch dir>\n");
    return 2;
    }
  std::printf("weather_test: scratch %s\n", argv[1]);
  presets();
  precipitation();
  overrides_by_kind();
  lightning();
  storm_deck_values();
  keys();
  rows();
  steps();
  ini_text();
  CreateDirectoryA(argv[1], nullptr);
  wchar_t full[MAX_PATH]{};
  std::string const scratch{argv[1]};
  GetFullPathNameW(std::wstring(scratch.begin(), scratch.end()).c_str(), MAX_PATH, full, nullptr);
  ini_file(full);
  menu_publish(full);
  save_fresh(full);
  frames();
  failed_save(full);
  focus();
  menu_draw_counts();
  weatherdeck_texts();
  detected_line();
  weather_menu_test_keys({nullptr, nullptr});
  std::printf(failures ? "FAILED (%d failure(s))\n" : "PASSED (%d failure(s))\n", failures);
  return failures ? 1 : 0;
  }
