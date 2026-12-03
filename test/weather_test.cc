// edworld's weather menu without the game (W1, claude/plans/2026-12-03-w1-weather-menu.md): its presets
// (src/weather_presets.h), menu_key's names (src/weather_menu.h), a value written back into the ini's text
// (src/ini_save.h) and into the file through src/settings_log.cc, as the game's start makes it.
// Usage: weather_test.exe <scratch dir>; exit 0 when all checks pass. Writes nothing outside the scratch dir.
#include "imgui_config.h"
#include "ini_save.h"
#include "runtime.h"
#include "weather_menu.h"
#include "weather_menu_draw.h"
#include "weather_presets.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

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
    s.aurora_dance = 1.5f;
    s.clouds_far_steps = 77u;
    s.clouds_by_kind = 0u;
    s.snow_bench = 1u;
    s.build_info = 2u;
    weather_set_all(s, weather_presets[3].values);
    check(weather_preset_name(weather_values(s)) == "Storm", "presets: Storm applied to the settings reads back as Storm");
    check(s.clouds_mode == 2u and s.aurora_activity == 5.f and s.aurora_dance == 1.5f and s.clouds_far_steps == 77u
            and s.clouds_by_kind == 0u and s.snow_bench == 1u and s.build_info == 2u,
          "presets: applying one leaves every field that is no menu row as it was");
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
    DeleteFileW(ini.c_str());
    check(log_open(dir, plugin_name), "ini file: the log opened in the scratch dir");
    start_settings(dir, dir);
    std::string const made{file_text(ini)};
    check(count_of(made, "\n;clouds_haze = 0.05\r\n") == 1, "ini file: the start made the ini, clouds_haze a comment");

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

  ///\brief every menu row a live setting of the group Clouds in the table, and the menu's lines made from them
  auto rows() -> void
    {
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
    check(std::string_view{closed_preset.lines[4].value.data()} == "0.20" and closed_preset.lines[4].changed
            and closed_preset.lines[4].label == "clouds_haze" and closed_preset.lines[4].range == ranges[3],
          "view: a number's line: its key, its value, changed since opening, its range");
    check(std::string_view{closed_preset.lines[9].value.data()} == "off" and std::string_view{closed_preset.lines[7].value.data()} == "on"
            and not closed_preset.lines[7].changed,
          "view: a switch's line says on or off");
    menu_view_t const picking{make_menu_view(weather_physical, weather_physical, 0u, 3u, "F10", ranges)};
    check(std::string_view{picking.lines[0].value.data()} == "< Storm >" and picking.lines[0].range == "Enter applies it (now Physical)",
          "view: on the preset's line the preset picked, Enter to apply it");
    }

  auto keys() -> void
    {
    bool round_trip{true};
    for(std::uint32_t code{1u}; code <= 0xFEu; ++code)
      round_trip = round_trip and menu_key_of(menu_key_name(code)) == code;
    check(round_trip, "menu_key: every code 0x01..0xFE written by its name reads back as itself");
    check(menu_key_name(0x79u) == "F10" and menu_key_name(0x2Du) == "INSERT" and menu_key_name(0x1Bu) == "0x1B",
          "menu_key: F10, INSERT, a code without a name as 0x1B");
    check(menu_key_of("F10 ") == 0x79u and not menu_key_of("F10x") and not menu_key_of("ctrl"), "menu_key: a name read, a wrong one refused");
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
  keys();
  rows();
  ini_text();
  CreateDirectoryA(argv[1], nullptr);
  wchar_t full[MAX_PATH]{};
  std::string const scratch{argv[1]};
  GetFullPathNameW(std::wstring(scratch.begin(), scratch.end()).c_str(), MAX_PATH, full, nullptr);
  ini_file(full);
  menu_publish(full);
  std::printf(failures ? "FAILED (%d failure(s))\n" : "PASSED (%d failure(s))\n", failures);
  return failures ? 1 : 0;
  }
