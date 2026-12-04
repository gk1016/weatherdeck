// edworld (W2, claude/plans/2026-12-03-w2-rain-fog.md): what falls near the ground, chosen by the player. `precipitation`
// 0 is upstream's physics byte for byte (src/snow.h: crystals of the air's own gas, only where snow_of gives them);
// 1 nothing; 2 snow and 3 rain on any kind whose atmosphere is known. 2 and 3 are overrides, not physics: these
// atmospheres lie below their gas' triple point, so no liquid falls (doc/clouds.md, Overrides). Rain uses the snow's
// cells, reach and gating (clouds3d.hlsl snow_along), drawn as streaks, and falls faster.
#pragma once

#include "atmosphere_kind.h"
#include "snow.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace edworld
  {
  enum struct precipitation_e : std::uint32_t
    {
    physical,
    none,
    snow,
    rain
    };

  inline constexpr std::uint32_t precipitation_most{3u};

  ///\brief the air near the ground of a kind snow_of gives none for, kg/m3: its typical planet's temperature and gas
  /// (atmosphere_physics_table) at an assumed 0.1 atm, p M / (R T); only for the fall speed of an override
  [[nodiscard]]
  constexpr auto precipitation_air_density(atmosphere_kind_e kind) noexcept -> float
    {
    if(kind == atmosphere_kind_e::unknown)
      return 0.f;
    atmosphere_physics_t const & p{atmosphere_physics_table[static_cast<std::size_t>(kind) - 1u]};
    return 10132.5f * (p.molar / 1000.f) / (8.314f * p.kelvin);
    }

  ///\brief an override's amount under a full cloud (as a part of snow_most, before precipitation_gain); none in a clear sky
  inline constexpr float precipitation_override_under{1.f};

  ///\brief what falls: the kind's amounts and air (before the gain), the gain, and whether as rain's streaks
  struct precipitation_t
    {
    snow_t amount{};
    float gain{};
    bool rain{};
    };

  ///\brief by the setting: 0 snow_of where `snow` is on, with snow_gain (upstream's); 1 none; 2 snow, 3 rain on any known
  /// kind, with precipitation_gain (a kind that snows keeps its own snow's air; any other the assumed one above). A
  /// setting over 3 as 3
  [[nodiscard]]
  constexpr auto precipitation_of(atmosphere_kind_e kind, bool cold, std::uint32_t mode, bool snow, float snow_gain,
                                  float precipitation_gain) noexcept -> precipitation_t
    {
    mode = std::min(mode, precipitation_most);
    if(mode == static_cast<std::uint32_t>(precipitation_e::physical))
      return snow ? precipitation_t{snow_of(kind, cold), snow_gain, false} : precipitation_t{};
    if(mode == static_cast<std::uint32_t>(precipitation_e::none) or kind == atmosphere_kind_e::unknown)
      return {};
    snow_t const own{snow_of(kind, cold)};
    float const air{own.air_density > 0.f ? own.air_density : precipitation_air_density(kind)};
    return {snow_t{precipitation_override_under, 0.f, air}, precipitation_gain, mode == static_cast<std::uint32_t>(precipitation_e::rain)};
    }

  ///\brief how fast a raindrop falls, metres a second: a 2 mm drop about 6.5 m/s in the Earth's air (1.2 kg/m3 at 1 g),
  /// scaled as snow_fall_speed by the square root of the gravity over the air's density; 1..40 m/s (in a thin air a
  /// drop would break up before any faster)
  [[nodiscard]]
  inline auto rain_fall_speed(double gravity, double air_density) noexcept -> float
    {
    double const v{6.5 * std::sqrt(std::clamp(gravity, 0.01, 3.0) * 1.2 / std::max(air_density, 1e-4))};
    return static_cast<float>(std::clamp(v, 1.0, 40.0));
    }

  ///\brief the cbuffer's first three snow values (clouds3d.hlsl snow_under, snow_clear, snow_fall) and its streak field
  /// (precip_streak): none (`drawn` false) where nothing falls by the kind
  struct precipitation_values_t
    {
    bool drawn{};
    float under{}, clear{}, fall{}, streak{};
    };

  [[nodiscard]]
  inline auto precipitation_values(precipitation_t const & p, double gravity) noexcept -> precipitation_values_t
    {
    if(p.amount.under_clouds <= 0.f)
      return {};
    float const gain{std::max(p.gain, 0.f)};
    return {true, p.amount.under_clouds * snow_most * gain, p.amount.clear * snow_most * gain,
            p.rain ? rain_fall_speed(gravity, p.amount.air_density) : snow_fall_speed(gravity, p.amount.air_density), p.rain ? 1.f : 0.f};
    }
  }  // namespace edworld
