// edworld — the weather menu: a key opens it over the picture (drawn with the version's line, build_info_after), the
// arrow keys move through its rows and change the live weather settings at once; each change is published as a read
// of the ini would be, logged and written back to the ini. Keys are read with GetAsyncKeyState once a frame on the
// render thread while the game's window is in front: no hook of the window or of Present (doc/fork-notes.md).
#pragma once

#include "menu_atmosphere.h"
#include "runtime.h"
#include "weather_presets.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>

struct ImDrawList;
struct ImFont;

namespace edworld
  {
  ///\brief a named key of menu_key and its Windows virtual key's code
  struct menu_key_name_t
    {
    std::string_view name;
    std::uint32_t code;
    };

  inline constexpr menu_key_name_t menu_key_names[]{
    {"INSERT", 0x2Du},
    {"DELETE", 0x2Eu},
    {"HOME", 0x24u},
    {"END", 0x23u},
    {"PAGEUP", 0x21u},
    {"PAGEDOWN", 0x22u},
    {"PAUSE", 0x13u},
    {"SCROLLLOCK", 0x91u},
  };

  namespace detail
    {
    constexpr auto upper(char c) noexcept -> char { return c >= 'a' and c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

    constexpr auto same_name(std::string_view a, std::string_view b) noexcept -> bool
      {
      if(a.size() != b.size())
        return false;
      for(std::size_t i{}; i != a.size(); ++i)
        if(upper(a[i]) != upper(b[i]))
          return false;
      return true;
      }

    ///\brief a whole number of decimal digits only, none when empty or over `most`
    constexpr auto decimal(std::string_view s, std::uint32_t most) noexcept -> std::optional<std::uint32_t>
      {
      if(s.empty() or s.size() > 3u)
        return std::nullopt;
      std::uint32_t n{};
      for(char const c: s)
        {
        if(c < '0' or c > '9')
          return std::nullopt;
        n = n * 10u + static_cast<std::uint32_t>(c - '0');
        }
      return n <= most ? std::optional<std::uint32_t>{n} : std::nullopt;
      }
    }  // namespace detail

  ///\brief the virtual key's code of menu_key's value: F1..F24, A..Z, 0..9, NUMPAD0..NUMPAD9, the names of
  /// menu_key_names (any case), or a code 0x01..0xFE; none for anything else
  [[nodiscard]]
  constexpr auto menu_key_of(std::string_view s) noexcept -> std::optional<std::uint32_t>
    {
    while(not s.empty() and (s.front() == ' ' or s.front() == '\t'))
      s.remove_prefix(1);
    while(not s.empty() and (s.back() == ' ' or s.back() == '\t' or s.back() == '\r'))
      s.remove_suffix(1);
    if(s.size() == 1u)
      {
      char const c{detail::upper(s[0])};
      if((c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9'))
        return static_cast<std::uint32_t>(c);
      return std::nullopt;
      }
    if(s.size() > 2u and s[0] == '0' and (s[1] == 'x' or s[1] == 'X'))
      {
      std::string_view const digits{s.substr(2)};
      if(digits.size() > 2u)
        return std::nullopt;
      std::uint32_t n{};
      for(char const c0: digits)
        {
        char const c{detail::upper(c0)};
        if(c >= '0' and c <= '9')
          n = n * 16u + static_cast<std::uint32_t>(c - '0');
        else if(c >= 'A' and c <= 'F')
          n = n * 16u + static_cast<std::uint32_t>(c - 'A' + 10);
        else
          return std::nullopt;
        }
      return n >= 0x01u and n <= 0xFEu ? std::optional<std::uint32_t>{n} : std::nullopt;
      }
    if(detail::upper(s[0]) == 'F')
      if(std::optional<std::uint32_t> const n{detail::decimal(s.substr(1), 24u)}; n and *n >= 1u)
        return 0x6Fu + *n;
    if(s.size() == 7u and detail::same_name(s.substr(0, 6), "NUMPAD"))
      if(std::optional<std::uint32_t> const n{detail::decimal(s.substr(6), 9u)})
        return 0x60u + *n;
    for(menu_key_name_t const & k: menu_key_names)
      if(detail::same_name(s, k.name))
        return k.code;
    return std::nullopt;
    }

  static_assert(menu_key_of("F10") == 0x79u and menu_key_of("f1") == 0x70u and menu_key_of("F24") == 0x87u);
  static_assert(not menu_key_of("F0") and not menu_key_of("F25") and not menu_key_of("") and not menu_key_of("0x"));
  static_assert(menu_key_of("0x79") == 0x79u and menu_key_of(" 0X7a ") == 0x7Au and not menu_key_of("0xFF"));
  static_assert(menu_key_of("k") == 0x4Bu and menu_key_of("7") == 0x37u and menu_key_of("numpad5") == 0x65u);
  static_assert(menu_key_of("Insert") == 0x2Du and not menu_key_of("CTRL"));

  ///\brief whether `code` can be menu_key: not a key the open menu reads itself (Up, Down, Left, Right, Enter,
  /// Backspace, either Shift); settings_log.cc refuses the others at the read, the line's note logged, F10 kept
  [[nodiscard]]
  constexpr auto menu_key_usable(std::uint32_t code) noexcept -> bool
    {
    switch(code)
      {
      case 0x25u:  // VK_LEFT
      case 0x26u:  // VK_UP
      case 0x27u:  // VK_RIGHT
      case 0x28u:  // VK_DOWN
      case 0x0Du:  // VK_RETURN
      case 0x08u:  // VK_BACK
      case 0x10u:  // VK_SHIFT
      case 0xA0u:  // VK_LSHIFT
      case 0xA1u:  // VK_RSHIFT
        return false;
      default:
        return true;
      }
    }

  static_assert(menu_key_usable(0x79u) and not menu_key_usable(0x0Du) and not menu_key_usable(0x10u));

  ///\brief menu_key's value as the ini writes it: its name when it has one (menu_key_of takes it back), else 0xNN
  [[nodiscard]]
  inline auto menu_key_name(std::uint32_t code) -> std::string
    {
    if(code >= 0x70u and code <= 0x87u)
      return std::format("F{}", code - 0x6Fu);
    if((code >= 'A' and code <= 'Z') or (code >= '0' and code <= '9'))
      return std::string(1, static_cast<char>(code));
    if(code >= 0x60u and code <= 0x69u)
      return std::format("NUMPAD{}", code - 0x60u);
    for(menu_key_name_t const & k: menu_key_names)
      if(k.code == code)
        return std::string{k.name};
    return std::format("0x{:02X}", code);
    }

  ///\brief the setting of a menu row (weather_presets.h) as a number: a switch 0 or 1
  [[nodiscard]]
  inline auto weather_value(settings_t const & s, weather_row_e row) noexcept -> float
    {
    switch(row)
      {
      case weather_row_e::physics_intensity: return s.clouds_physics_intensity;
      case weather_row_e::weather: return s.clouds_weather;
      case weather_row_e::cyclones: return static_cast<float>(s.clouds_cyclones);
      case weather_row_e::haze: return s.clouds_haze;
      case weather_row_e::tint: return s.clouds_tint;
      case weather_row_e::size_var: return s.clouds_size_var;
      case weather_row_e::by_kind: return static_cast<float>(s.clouds_by_kind);
      case weather_row_e::lumps_by_layer: return static_cast<float>(s.clouds_lumps_by_layer);
      case weather_row_e::aurora: return static_cast<float>(s.aurora);
      case weather_row_e::aurora_gain: return s.aurora_gain;
      case weather_row_e::aurora_dance: return s.aurora_dance;
      case weather_row_e::aurora_flicker: return static_cast<float>(s.aurora_flicker);
      case weather_row_e::snow: return static_cast<float>(s.snow);
      case weather_row_e::snow_gain: return s.snow_gain;
      case weather_row_e::precipitation: return static_cast<float>(s.precipitation);
      case weather_row_e::precipitation_gain: return s.precipitation_gain;
      case weather_row_e::fog: return s.fog;
      case weather_row_e::fog_height: return s.fog_height_m;
      case weather_row_e::lightning: return static_cast<float>(s.lightning);
      case weather_row_e::lightning_gain: return s.lightning_gain;
      case weather_row_e::dust: return s.dust;
      case weather_row_e::storm: return s.storm;
      case weather_row_e::count: break;
      }
    return 0.f;
    }

  ///\brief the setting of a menu row set to `v` (a switch: 1 from 0.5 up); no other field touched
  inline auto weather_set(settings_t & s, weather_row_e row, float v) noexcept -> void
    {
    std::uint32_t const on{v > 0.5f ? 1u : 0u};
    switch(row)
      {
      case weather_row_e::physics_intensity: s.clouds_physics_intensity = v; break;
      case weather_row_e::weather: s.clouds_weather = v; break;
      case weather_row_e::cyclones: s.clouds_cyclones = on; break;
      case weather_row_e::haze: s.clouds_haze = v; break;
      case weather_row_e::tint: s.clouds_tint = v; break;
      case weather_row_e::size_var: s.clouds_size_var = v; break;
      case weather_row_e::by_kind: s.clouds_by_kind = on; break;
      case weather_row_e::lumps_by_layer: s.clouds_lumps_by_layer = on; break;
      case weather_row_e::aurora: s.aurora = on; break;
      case weather_row_e::aurora_gain: s.aurora_gain = v; break;
      case weather_row_e::aurora_dance: s.aurora_dance = v; break;
      case weather_row_e::aurora_flicker: s.aurora_flicker = on; break;
      case weather_row_e::snow: s.snow = on; break;
      case weather_row_e::snow_gain: s.snow_gain = v; break;
      // a whole number 0..3 (NaN and below 0 as 0)
      case weather_row_e::precipitation: s.precipitation = v > 0.f ? static_cast<std::uint32_t>(std::min(v, 3.f) + 0.5f) : 0u; break;
      case weather_row_e::precipitation_gain: s.precipitation_gain = v; break;
      case weather_row_e::fog: s.fog = v; break;
      case weather_row_e::fog_height: s.fog_height_m = v; break;
      // a whole number 0..3 (NaN and below 0 as 0)
      case weather_row_e::lightning: s.lightning = v > 0.f ? static_cast<std::uint32_t>(std::min(v, 3.f) + 0.5f) : 0u; break;
      case weather_row_e::lightning_gain: s.lightning_gain = v; break;
      case weather_row_e::dust: s.dust = v; break;
      case weather_row_e::storm: s.storm = v; break;
      case weather_row_e::count: break;
      }
    }

  ///\brief every menu row's value, in the rows' order
  [[nodiscard]]
  inline auto weather_values(settings_t const & s) noexcept -> weather_values_t
    {
    weather_values_t v{};
    for(std::size_t i{}; i != weather_row_count; ++i)
      v[i] = weather_value(s, static_cast<weather_row_e>(i));
    return v;
    }

  ///\brief every menu row set from `v`: a preset applied to the settings, the other fields as they were
  inline auto weather_set_all(settings_t & s, weather_values_t const & v) noexcept -> void
    {
    for(std::size_t i{}; i != weather_row_count; ++i)
      weather_set(s, static_cast<weather_row_e>(i), v[i]);
    }

  // The menu's work, on the render thread only (it publishes the live settings, as refresh_live_settings does). Not
  // noexcept: they run under the menu's guard, a C++ exception (out of memory) is caught there.

  ///\brief the menu's rows set to `values` at once: the settings in use with those rows changed, published through
  /// publish_menu_settings (held to the ranges; settings() and settings_generation() change)
  auto weather_menu_set(weather_values_t const & values) -> void;
  ///\brief each row changed since the menu's last commit (or the last read of the ini) logged, `menu: <key> <value>`,
  /// and written back to the ini (save_live_settings), all in one write. A row whose write failed stays unsaved and is
  /// written again at the next commit (and at the menu's closing); a run of failures logs its first only
  auto weather_menu_commit() -> void;
  ///\brief how the menu writes its rows to the ini: save_live_settings unless test/weather_test.cc puts its own here
  /// (nullptr: save_live_settings again)
  using weather_menu_writer_t = auto (*)(std::span<std::string_view const> names, bool say) noexcept -> bool;
  auto weather_menu_test_writer(weather_menu_writer_t writer) noexcept -> void;
  ///\brief once a frame (build_info_after): the keys read while the game's window is in front, and acted on; nothing
  /// with menu = 0. `frame` is build_info_after's own count of the frames: a second call with the same count does
  /// nothing (no key read), a count that skips one reads the keys as they are then. Under the menu's own guard: a
  /// fault turns the menu off for the session, logged
  auto weather_menu_input(std::uint64_t frame, std::uint64_t now_ms) noexcept -> void;
  ///\brief how the menu reads a key's being down and whether the game's window is in front: Windows'
  /// (GetAsyncKeyState, GetForegroundWindow) unless test/weather_test.cc puts its own here
  struct weather_menu_keys_t
    {
    auto (*down)(int virtual_key) noexcept -> bool;
    auto (*in_front)() noexcept -> bool;
    };
  ///\brief the test's keys (weather_test), or with nullptr members Windows' again
  auto weather_menu_test_keys(weather_menu_keys_t keys) noexcept -> void;
  ///\brief whether the menu shows (never after a fault in it)
  [[nodiscard]]
  auto weather_menu_open() noexcept -> bool;
  ///\brief the open menu into `dl` (the frame of build_info_after), its text `size` pixels high, left in the HUD's part
  /// of the width x height picture; nothing while it is closed. Under the menu's own guard, as weather_menu_input
  auto weather_menu_draw(ImDrawList * dl, ImFont * font, float size, std::uint32_t width, std::uint32_t height) noexcept -> void;
  ///\brief (W5) at the clouds' draw for the picture (hooks.cc, render thread): the kind and its planet's radius the clouds
  /// are drawn for and which clouds (the volume or the flat layer), at `now_ms` (GetTickCount64)
  auto weather_menu_note_atmosphere(atmosphere_kind_e kind, float radius_m, menu_clouds_e clouds, std::uint64_t now_ms) noexcept -> void;
  ///\brief (W5) what the menu's header shows at `now_ms`: the last noted kind and radius; the clouds drawn within the last
  /// 2 s (the volume before the flat layer), none when neither was
  [[nodiscard]]
  auto weather_menu_atmosphere(std::uint64_t now_ms) noexcept -> menu_atmosphere_t;
  }  // namespace edworld
