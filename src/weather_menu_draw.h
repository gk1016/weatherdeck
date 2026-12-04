// edworld — the weather menu as it is drawn: its lines made from the rows' values (make_menu_view) and drawn into a
// Dear ImGui draw list (draw_menu_view): a dark opaque box (W4), the title, a line a row (its key, its value, its
// range from the table of settings), the selected row lit, the keys at the bottom. No state and no Windows, so
// test/render_test.cc draws the same picture the game gets (test/data/render/weather_menu.png).
#pragma once

#include "menu_atmosphere.h"
#include "weather_presets.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string_view>

namespace edworld
  {
  struct menu_line_t
    {
    std::string_view label;
    std::string_view key;  ///< the setting's key in the ini, drawn small beside the label (W3); none on the preset's line
    std::array<char, 48> value{};
    std::string_view range;
    bool changed{};  ///< not the value it had when the menu opened
    bool not_physical{};  ///< (W4) a row's value not Physical's: shown with a `*`
    };

  inline constexpr std::size_t menu_line_count{weather_row_count + 1u};

  struct menu_view_t
    {
    std::array<char, 64> title{};
    std::array<menu_line_t, menu_line_count> lines{};
    std::size_t selected{};
    ///\brief on the preset's line, when the preset picked is not the one in use: shown in place of its range (owned
    /// here, so a copy of the view keeps it; menu_line_range)
    std::array<char, 48> preset_note{};
    ///\brief (W5) the header's second line: what was detected (menu_atmosphere.h)
    std::array<char, 112> atmosphere{};
    };

  ///\brief the range text of line `i`: the preset's note when there is one, else the line's range
  [[nodiscard]]
  inline auto menu_line_range(menu_view_t const & v, std::size_t i) noexcept -> std::string_view
    {
    if(i == 0u and v.preset_note[0] != '\0')
      return std::string_view{v.preset_note.data()};
    return v.lines[i].range;
    }

  ///\brief the preset line's range: W3's seven presets named in full widened the menu past a 640-wide picture
  inline constexpr std::string_view menu_preset_range{"Left/Right: 7 presets"};
  inline constexpr std::string_view menu_hint_rows{"Up/Down: row   Left/Right: change (Shift: more)"};
  inline constexpr std::string_view menu_hint_keys{"Enter: preset, switch   Backspace: as at opening"};

  ///\brief the menu's lines: `now` the rows' values in use, `at_open` theirs when the menu opened, `selected` the line
  /// (0 the preset's), `pick` the preset Left/Right chose, `key` menu_key's name, `ranges` each row's range from the
  /// table of settings, `atmo` what was detected (W5, the header's line)
  [[nodiscard]]
  inline auto make_menu_view(weather_values_t const & now, weather_values_t const & at_open, std::size_t selected, std::size_t pick,
                             std::string_view key, std::array<std::string_view, weather_row_count> const & ranges,
                             menu_atmosphere_t const & atmo = {}) -> menu_view_t
    {
    menu_view_t v{};
    v.selected = selected < menu_line_count ? selected : 0u;
    std::format_to_n(v.title.data(), v.title.size() - 1u, "WEATHER   {} closes", key);
    v.atmosphere = menu_atmosphere_line(atmo);
    std::string_view const current{weather_preset_name(now)};
    std::string_view const picked{weather_presets[pick < weather_presets.size() ? pick : 0u].name};
    menu_line_t & preset{v.lines[0]};
    preset.label = "Preset";
    if(v.selected == 0u)
      std::format_to_n(preset.value.data(), preset.value.size() - 1u, "< {} >", picked);
    else
      std::format_to_n(preset.value.data(), preset.value.size() - 1u, "{}", current);
    preset.range = menu_preset_range;
    if(v.selected == 0u and picked != current)
      std::format_to_n(v.preset_note.data(), v.preset_note.size() - 1u, "Enter applies it (now {})", current);
    for(std::size_t i{}; i != weather_row_count; ++i)
      {
      menu_line_t & line{v.lines[i + 1u]};
      line.label = weather_rows[i].label;
      line.key = weather_rows[i].key;
      std::span<std::string_view const> const names{weather_row_names(static_cast<weather_row_e>(i))};
      // W4: a `*` after a value that is not Physical's (as weather_preset_of tells them apart)
      line.not_physical = detail::weather_abs(now[i] - weather_physical[i]) >= 0.005f;
      std::string_view const mark{line.not_physical ? " *" : ""};
      if(weather_rows[i].toggle)
        std::format_to_n(line.value.data(), line.value.size() - 1u, "{}{}", now[i] > 0.5f ? "on" : "off", mark);
      else if(not names.empty())  // a whole value by its name (precipitation), held to the names there are
        std::format_to_n(line.value.data(), line.value.size() - 1u, "{}{}",
                         names[static_cast<std::size_t>(now[i] > 0.f ? std::min(std::round(now[i]), static_cast<float>(names.size() - 1u)) : 0.f)],
                         mark);
      else if(weather_rows[i].per == 1u)  // whole steps (fog_height_m, W3): no decimals
        std::format_to_n(line.value.data(), line.value.size() - 1u, "{:.0f}{}", static_cast<double>(now[i]), mark);
      else
        std::format_to_n(line.value.data(), line.value.size() - 1u, "{:.2f}{}", static_cast<double>(now[i]), mark);
      line.range = ranges[i];
      line.changed = std::fabs(now[i] - at_open[i]) > 1e-4f;
      }
    return v;
    }

  ///\brief (W3, W2 finding 2) the lines the menu shows when only `slots` fit: all of them when they fit; else a slot at
  /// the top and one at the bottom for the markers of the lines hidden above and below, the rest the lines about the
  /// selected one (as near its middle as the ends allow), so it is always in view. At least three slots
  struct menu_window_t
    {
    std::size_t first{};  ///< the first line shown
    std::size_t shown{};  ///< how many
    std::size_t above{};  ///< lines hidden above them
    std::size_t below{};  ///< and below
    bool scrolls{};       ///< the marker slots taken
    };

  [[nodiscard]]
  constexpr auto menu_window(std::size_t count, std::size_t selected, std::size_t slots) noexcept -> menu_window_t
    {
    slots = std::max<std::size_t>(slots, 3u);
    if(slots >= count)
      return {0u, count, 0u, 0u, false};
    std::size_t const shown{slots - 2u};
    std::size_t const at{std::min(selected, count - 1u)};
    std::size_t const first{std::min(at > shown / 2u ? at - shown / 2u : 0u, count - shown)};
    return {first, shown, first, count - first - shown, true};
    }

  static_assert(menu_window(22u, 0u, 30u).shown == 22u and not menu_window(22u, 0u, 30u).scrolls);
  static_assert(menu_window(22u, 0u, 10u).first == 0u and menu_window(22u, 0u, 10u).shown == 8u and menu_window(22u, 0u, 10u).below == 14u);
  static_assert(menu_window(22u, 21u, 10u).first == 14u and menu_window(22u, 21u, 10u).below == 0u and menu_window(22u, 21u, 10u).above == 14u);
  static_assert(menu_window(22u, 11u, 10u).first == 7u and menu_window(22u, 11u, 1u).shown == 1u);

  ///\brief the menu drawn into `dl` with `font` at `size` pixels, its box's top left corner at (x, y); at most as many
  /// lines as fit above `bottom` with the keys' help under them (W3: the rest scrolled, the selected line in view, a
  /// marker for the lines hidden above and below)
  inline auto draw_menu_view(ImDrawList * dl, ImFont * font, float size, float x, float y, menu_view_t const & v, float bottom = FLT_MAX)
    -> void
    {
    auto const colour{[](std::uint32_t rgb, std::uint32_t alpha = 0xffu) -> ImU32
                        { return IM_COL32((rgb >> 16) & 0xffu, (rgb >> 8) & 0xffu, rgb & 0xffu, alpha); }};
    auto const width{[&](std::string_view s) -> float
                       { return font->CalcTextSizeA(size, FLT_MAX, 0.f, s.data(), s.data() + s.size()).x; }};
    auto const text{[&](float tx, float ty, std::uint32_t rgb, std::string_view s)
                      { dl->AddText(font, size, ImVec2{tx, ty}, colour(rgb), s.data(), s.data() + s.size()); }};
    float const key_size{std::round(size * 0.8f)};  // the keys beside the labels
    auto const small_width{[&](std::string_view s) -> float
                             { return font->CalcTextSizeA(key_size, FLT_MAX, 0.f, s.data(), s.data() + s.size()).x; }};
    float const pad{std::round(size * 0.8f)};
    float const line{std::round(size * 1.4f)};
    float const gap{std::round(size * 1.5f)};
    float label_w{}, value_w{}, range_w{};
    for(std::size_t i{}; i != menu_line_count; ++i)
      {
      menu_line_t const & l{v.lines[i]};
      label_w = std::max(label_w, width(l.label) + (l.key.empty() ? 0.f : std::round(size * 0.6f) + small_width(l.key)));
      value_w = std::max(value_w, width(std::string_view{l.value.data()}));
      range_w = std::max(range_w, width(menu_line_range(v, i)));
      }
    value_w = std::max(value_w, width("< Thunderstorm >"));
    value_w = std::max(value_w, width("Thick cloud *"));
    std::string_view const title{v.title.data()};
    std::string_view const atmosphere{v.atmosphere.data()};
    float const inner{std::max({label_w + gap + value_w + gap + range_w, width(title), width(atmosphere), width(menu_hint_rows), width(menu_hint_keys)})};
    float const w{std::ceil(inner + 2.f * pad)};
    // W5: the header is the title and, under it, what was detected
    float const header{atmosphere.empty() ? 0.f : line};
    float const rows_top{y + pad + header + line * 1.5f};
    // the slots between the title and the keys' help that fit above `bottom`
    float const room{(bottom - rows_top - (line * 0.5f + line * 2.f + pad - line * 0.3f)) / line};
    menu_window_t const window{menu_window(menu_line_count, v.selected, room > 0.f ? static_cast<std::size_t>(std::min(room, 1e6f)) : 0u)};
    std::size_t const slots{window.shown + (window.scrolls ? 2u : 0u)};
    float const hints_top{rows_top + line * static_cast<float>(slots) + line * 0.5f};
    float const h{std::ceil(hints_top + line * 2.f + pad - line * 0.3f - y)};
    float const round{std::round(size * 0.3f)};
    // W4: the box, its edge, the title's rule and the selected line's bar opaque (the edge and the rule their earlier
    // colour as it stood over the box): the label's frame may run more than once a presented frame, and a translucent box
    // drawn once or twice made the menu flicker (2026-12-04)
    dl->AddRectFilled(ImVec2{x, y}, ImVec2{x + w, y + h}, colour(0x080c12u), round);
    dl->AddRect(ImVec2{x, y}, ImVec2{x + w, y + h}, colour(0x4c5b6au), round, 0, 1.f);
    text(x + pad, y + pad, 0xe8eef4u, title);
    if(not atmosphere.empty())
      text(x + pad, y + pad + line, 0xb4bcc4u, atmosphere);
    dl->AddLine(ImVec2{x + pad, y + pad + header + line * 1.1f}, ImVec2{x + w - pad, y + pad + header + line * 1.1f}, colour(0x404d5au), 1.f);
    float const value_x{x + pad + label_w + gap};
    float const range_x{value_x + value_w + gap};
    float const lines_top{rows_top + (window.scrolls ? line : 0.f)};
    if(window.scrolls)
      {
      std::array<char, 32> more{};
      if(window.above != 0u)
        {
        std::format_to_n(more.data(), more.size() - 1u, "^ {} more", window.above);
        text(x + pad, rows_top, 0x8a9098u, std::string_view{more.data()});
        }
      if(window.below != 0u)
        {
        more = {};
        std::format_to_n(more.data(), more.size() - 1u, "v {} more", window.below);
        text(x + pad, lines_top + line * static_cast<float>(window.shown), 0x8a9098u, std::string_view{more.data()});
        }
      }
    for(std::size_t i{window.first}; i != window.first + window.shown; ++i)
      {
      menu_line_t const & l{v.lines[i]};
      float const ly{lines_top + line * static_cast<float>(i - window.first)};
      if(i == v.selected)
        dl->AddRectFilled(ImVec2{x + pad * 0.5f, ly - line * 0.15f}, ImVec2{x + w - pad * 0.5f, ly + line * 0.85f},
                          colour(0x3c6496u), round);
      text(x + pad, ly, i == 0u ? 0xe8eef4u : 0xc8ccd0u, l.label);
      if(not l.key.empty())  // the ini's key, small and dim, on the label's baseline
        dl->AddText(font, key_size, ImVec2{x + pad + width(l.label) + std::round(size * 0.6f), ly + (size - key_size) * 0.8f}, colour(0x8a9098u),
                    l.key.data(), l.key.data() + l.key.size());
      text(value_x, ly, l.changed ? 0xffd27fu : 0xffffffu, std::string_view{l.value.data()});
      text(range_x, ly, i == v.selected ? 0xb4bcc4u : 0x8a9098u, menu_line_range(v, i));
      }
    text(x + pad, hints_top, 0x8a9098u, menu_hint_rows);
    text(x + pad, hints_top + line, 0x8a9098u, menu_hint_keys);
    }
  }  // namespace edworld
