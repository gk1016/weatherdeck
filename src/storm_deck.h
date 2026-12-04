// edworld (W4, claude/plans/2026-12-04-w4-storm-look.md): the storm deck, an override, not physics. With `storm` 1 the
// layer drawn - the kind's, or the clouds above on a planet whose kind is not known - becomes a storm deck whatever the
// kind gives: its cover towards storm_deck_cover (the shader's cover, whose edge is 0.62 - 0.3 cover: 1.5 covers about
// 0.95 of the sky from under it, where 0.95 left about half of it open), its opacity towards storm_deck_opacity and its
// density storm_deck_thicken times (so the opacity is reached: a thin deck shows the sky through it), its floor lowered to
// storm_deck_base_m over the planet's mean radius where the floor is higher, its top raised by storm_deck_rise of its
// thickness (towers), the weather's clear regions closed, and its underside darkened: the star's light through the deck
// e times less each storm_deck_dark_m of its thickness (at least storm_deck_darkest of it), as the gain the clouds are
// seen with from under them. Every value blends linearly with `storm`; 0 leaves them as they were (byte for byte). The
// layer's own settings (clouds_cover, clouds_bottom, ...) stay read at the start: only the values the shader gets change.
#pragma once

#include <algorithm>
#include <cmath>

namespace edworld
  {
  inline constexpr float storm_deck_cover{1.5f};
  inline constexpr float storm_deck_opacity{0.95f};
  inline constexpr float storm_deck_thicken{4.f};
  ///\brief the deck's floor over the planet's mean radius, metres (where the layer's own floor is higher)
  inline constexpr float storm_deck_base_m{1750.f};
  ///\brief the top raised by this part of the layer's thickness
  inline constexpr float storm_deck_rise{0.25f};
  ///\brief the star's light under the deck: e times less each this many metres of its thickness, at least the darkest
  inline constexpr float storm_deck_dark_m{8000.f};
  inline constexpr float storm_deck_darkest{0.12f};

  ///\brief the layer's values the deck changes: floor and top as parts of the radius, cover, opacity, the gain from under
  struct storm_layer_t
    {
    float bottom{}, top{}, cover{}, opacity{}, under_gain{}, density{};
    };

  ///\brief `storm` held to 0..1 (NaN as 0)
  [[nodiscard]]
  constexpr auto storm_amount(float storm) noexcept -> float
    {
    return storm > 0.f ? std::min(storm, 1.f) : 0.f;
    }

  ///\brief how much of the star's light gets through a deck of `thickness_m` metres to its underside
  [[nodiscard]]
  inline auto storm_deck_through(float thickness_m) noexcept -> float
    {
    return std::max(std::exp(-std::max(thickness_m, 0.f) / storm_deck_dark_m), storm_deck_darkest);
    }

  ///\brief the layer `in` of the planet of radius `radius` (metres; 0 = not known: the floor stays) as a storm deck by
  /// `storm` (0..1)
  [[nodiscard]]
  inline auto storm_deck(storm_layer_t const & in, float storm, float radius) noexcept -> storm_layer_t
    {
    float const s{storm_amount(storm)};
    if(s <= 0.f)
      return in;
    float const bottom{radius > 0.f ? std::min(in.bottom, storm_deck_base_m / radius) : in.bottom};
    float const top{in.top + storm_deck_rise * (in.top - in.bottom)};
    float const dark{radius > 0.f ? storm_deck_through((top - bottom) * radius) : storm_deck_darkest};
    auto const blend{[s](float a, float b) noexcept { return a + (b - a) * s; }};
    return {blend(in.bottom, bottom), blend(in.top, top), blend(in.cover, storm_deck_cover), blend(in.opacity, storm_deck_opacity),
            blend(in.under_gain, in.under_gain * dark), blend(in.density, in.density * storm_deck_thicken)};
    }
  }  // namespace edworld
