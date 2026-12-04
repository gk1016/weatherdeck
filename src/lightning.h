// edworld (W3, claude/plans/2026-12-03-w3-lightning-dust.md): lightning in the clouds, an override, not physics. The
// flashes are scheduled here, on the CPU, from a hash of the planet (its radius) and a time slot of the clouds' clock:
// the same planet at the same time always flashes the same way, and the shader only draws the light of what is live now
// (clouds3d.hlsl, inside the clouds' march: a blue-white light falling off with the distance from the flash's point).
// Sources: each storm of the planet (cyclones_of: a flash somewhere in its inner part), and the sky about the eye (a
// flash within lightning_near_m of the ground under it, placed by the shader about the eye; with `lightning` 1 lit only
// where the march is in a storm). A flash lasts 0.1..0.4 s: a first strike and one or two re-strikes, each rising in a
// few milliseconds and dying in tens.
#pragma once

#include "atmosphere_kind.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace edworld
  {
  enum struct lightning_e : std::uint32_t
    {
    none,
    storms,  ///< in storms only (where a cyclone is)
    thick,   ///< anywhere under thick cloud
    frequent
    };

  inline constexpr std::uint32_t lightning_most{3u};
  ///\brief the most flashes live at once, as the shader takes them
  inline constexpr std::size_t lightning_live_most{4u};
  ///\brief the schedule's time slot: each source starts at most one flash in each
  inline constexpr double lightning_slot_s{0.25};
  ///\brief a flash lasts its strikes' time (0.1..0.4 s) and this much more, the last strike dying
  inline constexpr double lightning_tail_s{0.12};
  inline constexpr double lightning_longest_s{0.4};
  ///\brief how far from the ground under the eye a flash of the sky about the eye falls, metres
  inline constexpr float lightning_near_m{40000.f};
  ///\brief the source of the sky about the eye: after the storms' (cyclones_most of them)
  inline constexpr std::uint32_t lightning_eye_source{static_cast<std::uint32_t>(cyclones_most)};

  ///\brief flashes a minute of one source: a storm's, then the sky about the eye's, by the setting (0 = none)
  struct lightning_rate_t
    {
    float storm;
    float eye;
    };

  [[nodiscard]]
  constexpr auto lightning_rate(std::uint32_t mode) noexcept -> lightning_rate_t
    {
    switch(std::min(mode, lightning_most))
      {
      case static_cast<std::uint32_t>(lightning_e::storms): return {6.f, 4.f};
      case static_cast<std::uint32_t>(lightning_e::thick): return {6.f, 4.f};
      // W4: about the eye 36 a minute, so that under a storm deck a flash is seen at least every 5 s (95% of 5 s spans)
      case static_cast<std::uint32_t>(lightning_e::frequent): return {20.f, 36.f};
      default: return {0.f, 0.f};
      }
    }

  namespace detail
    {
    ///\brief splitmix64's finish
    constexpr auto lightning_mix(std::uint64_t z) noexcept -> std::uint64_t
      {
      z += 0x9e3779b97f4a7c15ull;
      z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
      z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
      return z ^ (z >> 31);
      }

    ///\brief the n-th of a flash's draws, 0..1
    constexpr auto lightning_draw(std::uint64_t h, std::uint32_t n) noexcept -> float
      {
      return static_cast<float>(lightning_mix(h + n * 0x632be59bd9b4e019ull) >> 40) / static_cast<float>(1u << 24);
      }
    }  // namespace detail

  ///\brief one flash: when it starts (the clouds' clock, seconds), how long its strikes take, how many (2 or 3: the
  /// first and its re-strikes) and each strike's strength, its own strength and size, and where: `dir` a direction from
  /// the planet's centre in its frame (a storm's), or with `about_eye` east and north in radians from the ground under the eye
  struct lightning_flash_t
    {
    double start{};
    float duration{};
    std::uint32_t strikes{};
    std::array<float, 3> strike_at{};    ///< seconds after the start
    std::array<float, 3> strike_power{}; ///< the first 1
    float power{};
    float size{};
    std::array<float, 3> dir{};
    bool about_eye{};
    std::uint32_t source{};
    };

  ///\brief the flash `source` starts in time slot `slot` of the planet `seed`, if any: a storm's (`storm`) somewhere in
  /// its inner part, the sky about the eye's within lightning_near_m of the ground under it (`radius` the planet's)
  [[nodiscard]]
  inline auto lightning_flash(std::uint64_t seed, std::int64_t slot, std::uint32_t source, float per_minute, cyclone_t const * storm,
                              float radius, lightning_flash_t & out) noexcept -> bool
    {
    if(not(per_minute > 0.f))
      return false;
    std::uint64_t const h{detail::lightning_mix(detail::lightning_mix(seed ^ 0x4c69676874ull) + static_cast<std::uint64_t>(slot) * 0x9e3779b97f4a7c15ull
                                                + source * 0xd1b54a32d192ed03ull)};
    float const chance{per_minute * static_cast<float>(lightning_slot_s) / 60.f};
    if(detail::lightning_draw(h, 0u) >= chance)
      return false;
    lightning_flash_t f{};
    f.source = source;
    f.start = (static_cast<double>(slot) + static_cast<double>(detail::lightning_draw(h, 1u))) * lightning_slot_s;
    f.duration = 0.1f + 0.3f * detail::lightning_draw(h, 2u);
    f.strikes = detail::lightning_draw(h, 3u) < 0.5f ? 2u : 3u;
    f.strike_power = {1.f, 0.55f + 0.35f * detail::lightning_draw(h, 4u), 0.45f + 0.35f * detail::lightning_draw(h, 5u)};
    // the re-strikes spread over the flash, the last at its end
    for(std::uint32_t k{1u}; k != f.strikes; ++k)
      {
      float const even{f.duration * static_cast<float>(k) / static_cast<float>(f.strikes - 1u)};
      f.strike_at[k] = k + 1u == f.strikes ? f.duration : even * (0.7f + 0.3f * detail::lightning_draw(h, 6u + k));
      }
    f.power = 0.6f + 0.4f * detail::lightning_draw(h, 9u);
    f.size = 0.7f + 0.6f * detail::lightning_draw(h, 10u);
    float const a{6.2831853f * detail::lightning_draw(h, 11u)};
    float const along{std::sqrt(detail::lightning_draw(h, 12u))};
    if(storm)
      {
      // in its inner half: a turn of the centre by up to half the storm's size, about a way across it
      float const c[3]{storm->x, storm->y, storm->z};
      float const pick[3]{std::fabs(c[1]) < 0.9f ? 0.f : 1.f, std::fabs(c[1]) < 0.9f ? 1.f : 0.f, 0.f};
      float u[3]{pick[1] * c[2] - pick[2] * c[1], pick[2] * c[0] - pick[0] * c[2], pick[0] * c[1] - pick[1] * c[0]};
      float const ul{std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2])};
      for(float & x: u)
        x /= ul;
      float const v[3]{c[1] * u[2] - c[2] * u[1], c[2] * u[0] - c[0] * u[2], c[0] * u[1] - c[1] * u[0]};
      float const off{0.5f * storm->size * along};
      float d[3]{};
      float len{};
      for(int i{}; i != 3; ++i)
        {
        d[i] = c[i] + off * (std::cos(a) * u[i] + std::sin(a) * v[i]);
        len += d[i] * d[i];
        }
      len = std::sqrt(len);
      f.dir = {d[0] / len, d[1] / len, d[2] / len};
      }
    else
      {
      float const reach{radius > 0.f ? lightning_near_m / radius : 0.f};
      f.dir = {std::cos(a) * along * reach, std::sin(a) * along * reach, 0.f};
      f.about_eye = true;
      }
    out = f;
    return true;
    }

  ///\brief how bright the flash is at `now` (seconds on the clouds' clock), 0..1 before its own power: each strike rises
  /// over 4 ms and dies e times in 35 ms; nothing before its start or past its last strike's tail
  [[nodiscard]]
  inline auto lightning_envelope(lightning_flash_t const & f, double now) noexcept -> float
    {
    double const t{now - f.start};
    if(t < 0.0 or t > static_cast<double>(f.duration) + lightning_tail_s)
      return 0.f;
    float most{};
    for(std::uint32_t k{}; k != f.strikes; ++k)
      {
      double const since{t - static_cast<double>(f.strike_at[k])};
      if(since < 0.0)
        continue;
      float const rise{static_cast<float>(std::min(since / 0.004, 1.0))};
      most = std::max(most, f.strike_power[k] * rise * static_cast<float>(std::exp(-std::max(since - 0.004, 0.0) / 0.035)));
      }
    return most;
    }

  ///\brief (W4) how bright the flash's bolt is at `now`, 0..1 before its own power: its first strike's envelope alone (the
  /// bolt is drawn for the first strike only)
  [[nodiscard]]
  inline auto lightning_first_strike(lightning_flash_t const & f, double now) noexcept -> float
    {
    double const since{now - f.start};
    if(since < 0.0 or since > lightning_tail_s)
      return 0.f;
    float const rise{static_cast<float>(std::min(since / 0.004, 1.0))};
    return rise * static_cast<float>(std::exp(-std::max(since - 0.004, 0.0) / 0.035));
    }

  ///\brief (W4) the flash's own number 0..1 the shader draws its bolt's shape from: the same for the whole flash
  [[nodiscard]]
  inline auto lightning_bolt_seed(lightning_flash_t const & f) noexcept -> float
    {
    auto const slot{static_cast<std::uint64_t>(std::llround(f.start * 1000.0))};
    return detail::lightning_draw(detail::lightning_mix(slot ^ (static_cast<std::uint64_t>(f.source) << 40)), 13u);
    }

  ///\brief the flashes live at `now`, the brightest first, at most lightning_live_most; `power` each one's now (its own
  /// power times its envelope times the gain); `bolt` (W4) its bolt's now (its own power times its first strike's
  /// envelope times the gain)
  struct lightning_live_t
    {
    std::uint32_t count{};
    std::array<lightning_flash_t, lightning_live_most> at{};
    std::array<float, lightning_live_most> power{};
    std::array<float, lightning_live_most> bolt{};
    };

  ///\brief the live flashes of the planet `seed` (radius `radius`, metres) at `now` by the setting `mode`, its storms
  /// `storms` (none: the sky about the eye only), `gain` lightning_gain
  [[nodiscard]]
  inline auto lightning_of(std::uint32_t mode, float gain, std::uint64_t seed, float radius, cyclone_set_t const & storms, double now) noexcept
    -> lightning_live_t
    {
    lightning_live_t live{};
    lightning_rate_t const rate{lightning_rate(mode)};
    if((rate.storm <= 0.f and rate.eye <= 0.f) or not(gain > 0.f) or not(now >= 0.0))
      return live;
    // every slot whose flash may still be live
    auto const first{static_cast<std::int64_t>(std::floor((now - lightning_longest_s - lightning_tail_s) / lightning_slot_s))};
    auto const last{static_cast<std::int64_t>(std::floor(now / lightning_slot_s))};
    std::uint32_t const storm_count{std::min<std::uint32_t>(storms.count, static_cast<std::uint32_t>(cyclones_most))};
    auto const consider{[&](lightning_flash_t const & f) noexcept
                          {
                            float const p{f.power * lightning_envelope(f, now) * gain};
                            if(p <= 0.f)
                              return;
                            // kept the brightest: in at its place, the dimmest out when full
                            std::uint32_t at{live.count};
                            while(at > 0u and live.power[at - 1u] < p)
                              --at;
                            if(at >= lightning_live_most)
                              return;
                            for(std::uint32_t k{std::min<std::uint32_t>(live.count, lightning_live_most - 1u)}; k > at; --k)
                              {
                              live.at[k] = live.at[k - 1u];
                              live.power[k] = live.power[k - 1u];
                              live.bolt[k] = live.bolt[k - 1u];
                              }
                            live.at[at] = f;
                            live.power[at] = p;
                            live.bolt[at] = f.power * lightning_first_strike(f, now) * gain;
                            live.count = std::min<std::uint32_t>(live.count + 1u, lightning_live_most);
                          }};
    for(std::int64_t slot{first}; slot <= last; ++slot)
      {
      lightning_flash_t f{};
      for(std::uint32_t s{}; s != storm_count; ++s)
        if(lightning_flash(seed, slot, s, rate.storm, &storms.at[s], radius, f))
          consider(f);
      if(lightning_flash(seed, slot, lightning_eye_source, rate.eye, nullptr, radius, f))
        consider(f);
      }
    return live;
    }
  }  // namespace edworld
