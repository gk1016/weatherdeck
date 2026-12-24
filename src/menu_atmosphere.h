// WEATHERDECK W5 (claude/plans/2026-12-04-w5-flicker-name-rain.md, criterion 4): what was detected, for the weather
// menu's header: the atmosphere's kind as read off the game (hooks.cc), its planet's radius, which clouds were drawn for
// the picture lately (the volume, the flat layer, or none), and the kind's class by its table's opacity
// (atmosphere_clouds_table: under 0.4 a thin haze, under 0.75 cloud, else dense cloud). One line:
//   Atmosphere: SulphurDioxide · radius 1534 km · clouds: volume · thin haze
#pragma once

#include "atmosphere_kind.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string_view>

namespace edworld
  {
  enum struct menu_clouds_e : std::uint8_t
    {
    none,
    flat,
    volume
    };

  ///\brief what the menu's header shows
  struct menu_atmosphere_t
    {
    atmosphere_kind_e kind{atmosphere_kind_e::unknown};
    float radius_m{};  ///< 0: not read
    menu_clouds_e clouds{menu_clouds_e::none};
    };

  ///\brief the kind's name as the journal has it (AtmosphereType), "unknown" for none
  [[nodiscard]]
  constexpr auto menu_kind_name(atmosphere_kind_e kind) noexcept -> std::string_view
    {
    for(atmosphere_print_t const & p: atmosphere_prints)
      if(p.kind == kind)
        return p.name;
    return "unknown";
    }

  ///\brief the kind's class by its table's opacity: thin haze (< 0.4), cloud (< 0.75), dense cloud; unknown: not
  /// classified yet
  [[nodiscard]]
  constexpr auto menu_kind_class(atmosphere_kind_e kind) noexcept -> std::string_view
    {
    if(kind == atmosphere_kind_e::unknown or static_cast<std::size_t>(kind) > atmosphere_clouds_table.size())
      return "not classified yet";
    float const opacity{atmosphere_clouds_table[static_cast<std::size_t>(kind) - 1u].opacity};
    if(opacity < 0.4f)
      return "thin haze";
    if(opacity < 0.75f)
      return "cloud";
    return "dense cloud";
    }

  [[nodiscard]]
  constexpr auto menu_clouds_name(menu_clouds_e clouds) noexcept -> std::string_view
    {
    switch(clouds)
      {
      case menu_clouds_e::volume: return "volume";
      case menu_clouds_e::flat:   return "flat";
      default:                    return "none";
      }
    }

  ///\brief the header's line (UTF-8, the middle dot U+00B7 between the parts; the list's font has Latin-1)
  [[nodiscard]]
  inline auto menu_atmosphere_line(menu_atmosphere_t const & a) -> std::array<char, 112>
    {
    std::array<char, 112> line{};
    std::string_view constexpr dot{"\xC2\xB7"};
    if(a.radius_m > 0.f)
      std::format_to_n(line.data(), line.size() - 1u, "Atmosphere: {} {} radius {:.0f} km {} clouds: {} {} {}", menu_kind_name(a.kind), dot,
                       static_cast<double>(a.radius_m) / 1000.0, dot, menu_clouds_name(a.clouds), dot, menu_kind_class(a.kind));
    else
      std::format_to_n(line.data(), line.size() - 1u, "Atmosphere: {} {} radius not read {} clouds: {} {} {}", menu_kind_name(a.kind), dot,
                       dot, menu_clouds_name(a.clouds), dot, menu_kind_class(a.kind));
    return line;
    }
  }  // namespace edworld
