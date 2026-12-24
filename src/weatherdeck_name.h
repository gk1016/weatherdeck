// WEATHERDECK W5 (claude/plans/2026-12-04-w5-flicker-name-rain.md, criterion 3): our own name on screen and in the log.
// The version texts come from the build (cmake/weatherdeck_version.cmake: WEATHERDECK_VERSION, WEATHERDECK_UPSTREAM);
// the dll, ini and log keep upstream's names (edworld.dll, edworld.ini, edworld.log).
#pragma once

#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>

namespace edworld
  {
  inline constexpr std::string_view weatherdeck_name{"WEATHERDECK"};

  ///\brief the corner's line into `out` (cut to fit, always ended): "WEATHERDECK <version>", or with `refused` (the
  /// dlls before it, edworld_eht off) "WEATHERDECK <version> off: 3Dmigoto before it (<refused>)"
  inline auto weatherdeck_corner_text(std::span<char> out, std::string_view version, std::string_view refused) noexcept -> void
    {
    if(out.empty())
      return;
    std::size_t const room{out.size() - 1u};
    char * const end{refused.empty() ? std::format_to_n(out.data(), static_cast<std::ptrdiff_t>(room), "{} {}", weatherdeck_name, version).out
                                     : std::format_to_n(out.data(), static_cast<std::ptrdiff_t>(room), "{} {} off: 3Dmigoto before it ({})",
                                                        weatherdeck_name, version, refused)
                                         .out};
    *end = '\0';
    }

  ///\brief the log's first line: "WEATHERDECK <version> (<build> <upstream describe>), read-only d3d11 observer", `build`
  /// edworld or edworld_eht
  [[nodiscard]]
  inline auto weatherdeck_log_header(std::string_view version, std::string_view build, std::string_view upstream) -> std::string
    {
    return std::format("{} {} ({} {}), read-only d3d11 observer", weatherdeck_name, version, build, upstream);
    }
  }  // namespace edworld
