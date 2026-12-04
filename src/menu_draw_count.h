// WEATHERDECK W5 (claude/plans/2026-12-04-w5-flicker-name-rain.md, criterion 1): the weather menu's draws counted a
// frame while it is open, for the log's `menu draw 5s` line. A frame is the menu's own count (panel_patch.cc
// build_info_after, menu_frame): it begins at the first draw to the back buffer after a draw to another target. In each
// frame: the game's draws to the swap chain's back buffer, the menu's draws, and whether a game's draw to the back buffer
// came after the menu's last draw (what would land on top of it). No allocation: the counts a frame go into histograms
// (a count over menu_draw_bins - 1 in the last bin for the median; the min and max exact).
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>

namespace edworld
  {
  inline constexpr std::size_t menu_draw_bins{256u};

  ///\brief one count's frames: a histogram, its least and most
  struct menu_draw_spread_t
    {
    std::array<std::uint32_t, menu_draw_bins> bins{};
    std::uint32_t least{UINT32_MAX};
    std::uint32_t most{};

    constexpr auto add(std::uint32_t n) noexcept -> void
      {
      ++bins[std::min<std::size_t>(n, menu_draw_bins - 1u)];
      least = std::min(least, n);
      most = std::max(most, n);
      }

    ///\brief the lower median of the `frames` counts added (0 with none)
    [[nodiscard]]
    constexpr auto median(std::uint32_t frames) const noexcept -> std::uint32_t
      {
      if(frames == 0u)
        return 0u;
      std::uint32_t const half{(frames + 1u) / 2u};
      std::uint32_t seen{};
      for(std::size_t i{}; i != menu_draw_bins; ++i)
        {
        seen += bins[i];
        if(seen >= half)
          return static_cast<std::uint32_t>(i);
        }
      return most;
      }
    };

  struct menu_draw_count_t
    {
    // the frame being counted (`in_frame`: one has begun since the last reset)
    bool in_frame{};
    std::uint32_t back{};   ///< the game's draws to the back buffer in it
    std::uint32_t menu{};   ///< the menu's draws in it
    bool after_menu{};      ///< a game's draw to the back buffer since the menu's last draw (or with none yet)
    // the span's frames, ended ones only
    std::uint32_t frames{};
    std::uint32_t no_menu{};     ///< frames with no menu draw (K)
    std::uint32_t game_after{};  ///< frames whose last game draw to the back buffer came after the menu's last draw (J)
    menu_draw_spread_t back_spread{};
    menu_draw_spread_t menu_spread{};

    ///\brief a frame begins: the one before it (if any) counted into the span
    constexpr auto frame() noexcept -> void
      {
      if(in_frame)
        {
        ++frames;
        back_spread.add(back);
        menu_spread.add(menu);
        if(menu == 0u)
          ++no_menu;
        else if(after_menu)
          ++game_after;
        }
      in_frame = true;
      back = 0u;
      menu = 0u;
      after_menu = false;
      }

    ///\brief a game's draw to the swap chain's back buffer (after it was drawn)
    constexpr auto back_draw() noexcept -> void
      {
      ++back;
      after_menu = true;
      }

    ///\brief the menu drawn
    constexpr auto menu_draw() noexcept -> void
      {
      ++menu;
      after_menu = false;
      }

    ///\brief a new span: the ended frames forgotten, the frame being counted kept
    constexpr auto new_span() noexcept -> void
      {
      frames = no_menu = game_after = 0u;
      back_spread = {};
      menu_spread = {};
      }

    ///\brief the menu closed: nothing kept
    constexpr auto reset() noexcept -> void { *this = {}; }
    };

  ///\brief the log's line for the span's ended frames
  [[nodiscard]]
  inline auto menu_draw_line(menu_draw_count_t const & c) -> std::string
    {
    auto const least{[&](menu_draw_spread_t const & s) { return c.frames ? s.least : 0u; }};
    return std::format("menu draw 5s: frames {}, back-buffer draws per frame min/median/max {}/{}/{}, menu draws per frame "
                       "min/median/max {}/{}/{}, frames with 0 menu draws {}, game draws to the back buffer after the menu's "
                       "last draw: frames {}",
                       c.frames, least(c.back_spread), c.back_spread.median(c.frames), c.back_spread.most, least(c.menu_spread),
                       c.menu_spread.median(c.frames), c.menu_spread.most, c.no_menu, c.game_after);
    }
  }  // namespace edworld
