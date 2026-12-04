// edworld: the clouds' constant buffer (clouds3d.hlsl's `clouds` at b4, clouds_value_count floats) made of the settings, the
// planet as read and the frame. One place for the game's draw (hooks.cc, from what it read) and the render test
// (test/render_test.cc, from a scene of its own), so the test draws what the game gets.
#pragma once

#include "atmosphere_kind.h"
#include "aurora.h"
#include "fits.h"
#include "lightning.h"
#include "runtime.h"
#include "storm_deck.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace edworld
  {
  ///\brief 128 before W2, then 128..131 the precipitation's streaks and the ground fog, W3 132..135 the planet the
  /// overrides are drawn for without the kind's clouds, 136..155 the lightning's flashes, 156..159 the dust, W4 160..163
  /// the flashes' bolts and 164..167 their seeds; whole rows of four floats (a constant buffer is a multiple of 16
  /// bytes), the same size as clouds3d.hlsl declares (render_test reads it back)
  inline constexpr std::size_t clouds_value_count{168u};
  static_assert(clouds_value_count % 4u == 0u);

  ///\brief the planet the clouds are for, as read off the game (hooks.cc) or set by a test
  struct clouds_planet_t
    {
    atmosphere_kind_e kind{atmosphere_kind_e::unknown};  ///< unknown: none of the kinds' clouds, no storms, no aurora
    float radius{};       ///< metres
    float kind_weight{};  ///< how far the kind's clouds have come in, 0..1
    float day_s{};        ///< its day, 0 = not read yet
    float day_fade{};     ///< how far what waits for the day has come in since it was read, 0..1
    float spin{-1.f};     ///< the way it turns about y, +1 or -1
    bool volcanic{};      ///< neon's second print
    float light_rg{}, light_bg{}, light_g{};  ///< the star's light at the last read (light_g 0 = none read)
    double utc_s{};       ///< the time the storm's level and the substorms follow
    };

  ///\brief what changes each draw beside the planet
  struct clouds_frame_t
    {
    float seconds{};          ///< the clouds' clock (the wind, the aurora's motion)
    double flicker_s{};       ///< the same clock in double, for the aurora's flicker
    float pixel{1.f};         ///< 2 when the volume is drawn at half size
    float port_width{};       ///< the picture's width, pixels
    float noise_shift{};      ///< the steps' start moved by this, 0..1 (clouds_noise_shift)
    std::array<float, 12> snow{};  ///< the snow's values 112..123 (hooks.cc keeps the eye's way)
    float precip_streak{};         ///< 1: what falls is rain, drawn as streaks (precipitation 3), 0: crystals
    float fog_eye_m{-1.f};         ///< the eye's height over the ground for the fog (Status.json); under 0: not known
    };

  ///\brief what the values were made of, for the log lines of a change
  struct clouds_report_t
    {
    cyclone_set_t storms{};
    float rossby{};
    bool aurora_on{};
    aurora_planet_t aurora{};
    float level{};
    aurora_height_t height{};
    };

  ///\brief the shift of the steps' start (0..1) this frame: the frame times the golden ratio's fraction, so each frame's
  /// grain differs from the last ones; by edupscale's jitter frame (-1: it does not jitter) or, with mode 2 and no
  /// jitter, edworld's own count of the clouds' draws
  [[nodiscard]]
  constexpr auto clouds_noise_shift(std::uint32_t mode, int jitter_frame, std::uint64_t own_frame) noexcept -> float
    {
    if(mode == 0u or (mode != 2u and jitter_frame < 0))
      return 0.f;  // a mode over 2 as 1
    std::uint64_t const n{jitter_frame >= 0 ? static_cast<std::uint64_t>(jitter_frame) : own_frame};
    double const x{static_cast<double>(n % 1000003u) * 0.6180339887498949};
    return static_cast<float>(x - static_cast<double>(static_cast<std::uint64_t>(x)));
    }

  static_assert(clouds_noise_shift(0u, 5, 5u) == 0.f and clouds_noise_shift(1u, -1, 5u) == 0.f and clouds_noise_shift(2u, -1, 0u) == 0.f
                and clouds_noise_shift(1u, 1, 0u) > 0.618f and clouds_noise_shift(1u, 1, 0u) < 0.619f
                and clouds_noise_shift(2u, -1, 1u) > 0.618f and clouds_noise_shift(2u, 2, 7u) == clouds_noise_shift(1u, 2, 0u));

  ///\brief the clouds' and the aurora's settings held to the ranges clouds_values gives the shader (the table's
  /// "(clamped)"), after each read of the ini: the settings published are the ones drawn. clouds_values holds them
  /// again and gets the same values (test_app checks it)
  inline auto clouds_settings_held(settings_t & s) noexcept -> void
    {
    s.clouds_steps = clouds_steps_held(s.clouds_steps);
    s.clouds_far_steps = clouds_steps_held(s.clouds_far_steps);
    s.clouds_max_steps = clouds_steps_held(s.clouds_max_steps);
    s.clouds_near_to = std::max(s.clouds_near_to, s.clouds_near_from + 0.001f);
    s.clouds_full_from_px = std::max(s.clouds_full_from_px, s.clouds_hide_below_px + 1.f);
    s.clouds_edge_full_px = std::max(s.clouds_edge_full_px, s.clouds_edge_hide_px + 0.01f);
    s.clouds_edge_band_px = std::max(s.clouds_edge_band_px, 0.01f);
    s.clouds_haze = std::max(s.clouds_haze, 0.f);
    s.clouds_size_var = std::clamp(s.clouds_size_var, 0.f, 0.9f);
    s.clouds_weather = std::clamp(s.clouds_weather, 0.f, 2.f);
    // as atmosphere_clouds and atmosphere_clouds_tinted take them: below 0 (and NaN) as 0, no top
    s.clouds_physics_intensity = s.clouds_physics_intensity > 0.f ? s.clouds_physics_intensity : 0.f;
    s.clouds_tint = s.clouds_tint > 0.f ? s.clouds_tint : 0.f;
    s.aurora_gain = std::clamp(s.aurora_gain, 0.f, 3.f);
    // below 0: by the time, kept as it is
    if(s.aurora_activity >= 0.f)
      s.aurora_activity = std::min(s.aurora_activity, 9.f);
    s.aurora_dance = std::clamp(s.aurora_dance, 0.f, 2.f);
    s.precipitation = std::min(s.precipitation, 3u);
    s.precipitation_gain = std::clamp(s.precipitation_gain, 0.f, 3.f);
    s.fog = s.fog > 0.f ? std::min(s.fog, 1.f) : 0.f;  // NaN as 0, as clouds_values takes it
    s.fog_height_m = s.fog_height_m >= 10.f ? std::min(s.fog_height_m, 5000.f) : 10.f;
    s.lightning = std::min(s.lightning, lightning_most);
    s.lightning_gain = s.lightning_gain > 0.f ? std::min(s.lightning_gain, 3.f) : 0.f;  // NaN as 0
    s.dust = s.dust > 0.f ? std::min(s.dust, 1.f) : 0.f;
    s.storm = storm_amount(s.storm);
    }

  ///\brief whether an override is on (W3, the W2 finding 1): rain or forced snow (precipitation 2, 3), the ground fog,
  /// the lightning, the dust; these are drawn whenever the clouds are drawn for the planet, also with clouds_by_kind 0
  [[nodiscard]]
  inline auto clouds_overrides_on(settings_t const & s) noexcept -> bool
    {
    return s.precipitation >= 2u or s.fog > 0.f or s.lightning != 0u or s.dust > 0.f;
    }

  ///\brief W3: the lightning's values 136..155 (clouds3d.hlsl flash_at, flash_power), W4 160..167 (bolt_power, bolt_seed)
  /// and 134 (flash_storms_only): the
  /// flashes live at the frame's time on the planet `p`, its storms `storms` (none without the kind's clouds); nothing
  /// with `lightning` 0
  inline auto clouds_lightning_values(settings_t const & s, clouds_planet_t const & p, cyclone_set_t const & storms,
                                      clouds_frame_t const & f, std::array<float, clouds_value_count> & v) noexcept -> void
    {
    std::uint32_t const mode{std::min(s.lightning, lightning_most)};
    if(mode == 0u)
      return;
    float const gain{s.lightning_gain > 0.f ? std::min(s.lightning_gain, 3.f) : 0.f};
    lightning_live_t const live{lightning_of(mode, gain, static_cast<std::uint64_t>(std::llround(p.radius)), p.radius, storms, f.flicker_s)};
    for(std::uint32_t i{}; i != live.count; ++i)
      {
      lightning_flash_t const & l{live.at[i]};
      std::copy(l.dir.begin(), l.dir.end(), v.begin() + 136 + i * 4u);
      v[139u + i * 4u] = l.size;
      v[152u + i] = live.power[i];
      // W4: the bolt of its first strike and the number its shape is drawn from
      v[160u + i] = live.bolt[i];
      v[164u + i] = lightning_bolt_seed(l);
      }
    v[134] = mode == static_cast<std::uint32_t>(lightning_e::storms) ? 1.f : 0.f;
    }

  ///\brief the values of the clouds' buffer: the start-only fields from `start`, the live ones from `s` (the game
  /// gives the two from their own places; a test may give the same settings twice)
  inline auto clouds_values(settings_t const & start, settings_t const & s, clouds_planet_t const & p,
                            clouds_frame_t const & f, std::array<float, clouds_value_count> & v) -> clouds_report_t
    {
    v.fill(0.f);
    clouds_report_t report{};
    v[0] = start.clouds_bottom;
    v[1] = start.clouds_top;
    v[2] = start.clouds_cover;
    v[3] = start.clouds_light;
    v[4] = clouds_steps_held(start.clouds_steps);
    v[5] = start.clouds_density;
    v[6] = start.clouds_opacity;
    v[7] = start.clouds_top_gain;
    v[8] = start.clouds_min_light;
    v[9] = start.clouds_under_gain;
    v[10] = start.clouds_detail;
    v[11] = start.clouds_detail_size;
    v[12] = start.clouds_detail_range;
    v[13] = start.clouds_detail_edge;
    v[14] = start.clouds_detail_gap;
    v[15] = f.seconds;
    v[16] = start.clouds_wind_low / 3.6f;
    v[17] = start.clouds_wind_high / 3.6f;
    v[18] = f.pixel;
    v[19] = static_cast<float>(s.clouds_game_fade);
    v[20] = static_cast<float>(s.clouds_mode);
    v[21] = clouds_steps_held(s.clouds_far_steps);
    v[22] = s.clouds_near_from;
    v[23] = std::max(s.clouds_near_to, s.clouds_near_from + 0.001f);
    v[24] = static_cast<float>(s.clouds_debug);
    v[25] = f.port_width;
    v[26] = s.clouds_hide_below_px;
    v[27] = std::max(s.clouds_full_from_px, s.clouds_hide_below_px + 1.f);
    v[28] = clouds_steps_held(s.clouds_max_steps);
    v[29] = s.clouds_edge_hide_px;
    v[30] = std::max(s.clouds_edge_full_px, s.clouds_edge_hide_px + 0.01f);
    v[31] = std::max(s.clouds_edge_band_px, 0.01f);
    v[32] = std::max(s.clouds_haze, 0.f);
    v[43] = std::clamp(s.clouds_size_var, 0.f, 0.9f);
    // the flicker's phase, wound in double: the shader's float seconds lose the 8 Hz after hours (C23)
    v[91] = static_cast<float>(std::fmod(f.flicker_s * 50.265, 6.283185307179586));
    std::copy(f.snow.begin(), f.snow.end(), v.begin() + 112);
    v[128] = f.precip_streak;  // W2: rain's streaks (precipitation 3), else 0
    // W2: the ground fog (0 = none: the shader draws none of it), its height and the eye's over the ground
    v[129] = s.fog > 0.f ? std::min(s.fog, 1.f) : 0.f;  // NaN as 0
    v[130] = s.fog_height_m >= 10.f ? std::min(s.fog_height_m, 5000.f) : 10.f;
    v[131] = f.fog_eye_m;
    // W3: the dust (0 = none: the shader draws none of it) and its colour
    v[156] = s.dust > 0.f ? std::min(s.dust, 1.f) : 0.f;  // NaN as 0
    if(v[156] > 0.f)
      for(std::size_t k{}; k != 3u; ++k)
        v[157u + k] = static_cast<float>((s.dust_tint >> (16u - 8u * k)) & 0xffu) / 255.f;
    // W4: the storm deck over the clouds above (every planet whose kind is not drawn); nothing with storm 0
    float const storm{storm_amount(s.storm)};
    if(storm > 0.f)
      {
      storm_layer_t const deck{storm_deck({v[0], v[1], v[2], v[6], v[9], v[5]}, storm, p.radius)};
      v[0] = deck.bottom;
      v[1] = deck.top;
      v[2] = deck.cover;
      v[6] = deck.opacity;
      v[9] = deck.under_gain;
      v[5] = deck.density;
      }
    bool const by_kind{s.clouds_by_kind and p.kind != atmosphere_kind_e::unknown};
    if(not by_kind)
      {
      // W3 (W2 finding 1): without the kind's clouds the overrides are drawn over the planet the clouds are for, read
      // as the kind's is (its radius, how far it has come in); nothing while every override is off, as before
      if(clouds_overrides_on(s))
        {
        v[132] = p.radius;
        v[133] = p.kind_weight;
        clouds_lightning_values(s, p, cyclone_set_t{}, f, v);
        }
      return report;
      }

    // 33..42: the planet whose kind is known and its clouds
    atmosphere_clouds_t const c{atmosphere_clouds_tinted(atmosphere_clouds(p.kind, s.clouds_physics_intensity), s.clouds_tint)};
    v[33] = p.radius;
    v[34] = p.kind_weight;
    v[35] = c.bottom;
    v[36] = c.top;
    v[37] = c.cover;
    v[38] = c.opacity * start.clouds_opacity;
    v[39] = c.detail * start.clouds_detail;
    v[40] = c.tint[0];
    v[41] = c.tint[1];
    v[42] = c.tint[2];

    // 44..85: the storms, each its centre and size, then their twists, then their count; none until the day is read
    // (they would stand on the kind's median and jump), then they grow in
    report.rossby = rossby_ratio(p.kind, p.radius, p.day_s);
    if(s.clouds_cyclones and p.day_s > 0.f)
      {
      report.storms = cyclones_of(report.rossby, static_cast<std::uint64_t>(std::llround(p.radius)), p.spin);
      for(std::uint32_t i{}; i != report.storms.count; ++i)
        {
        v[44u + i * 4u] = report.storms.at[i].x;
        v[45u + i * 4u] = report.storms.at[i].y;
        v[46u + i * 4u] = report.storms.at[i].z;
        v[47u + i * 4u] = report.storms.at[i].size * std::max(p.day_fade, 0.01f);  // the shader divides by the size
        v[76u + i] = report.storms.at[i].twist;
        }
      v[84] = static_cast<float>(report.storms.count);
      }

    // 86..90: the lumps by the layer, then how far the weather moves a cloud's edge and the R/L it follows
    if(s.clouds_lumps_by_layer)
      {
      atmosphere_lumps_t const l{atmosphere_lumps(p.kind, p.radius)};
      v[86] = l.scale;
      v[87] = l.detail_m;
      v[88] = l.lean;
      }
    v[89] = atmosphere_weather_shift * std::clamp(s.clouds_weather, 0.f, 2.f);
    v[90] = report.rossby;

    // 92..111: the aurora, over the clouds' top as the storms raise it (twice the layer on a planet with storms, C17)
    float const tower{v[84] > 0.f ? 2.f : 1.f};
    if(s.aurora)
      {
      std::uint64_t const seed{static_cast<std::uint64_t>(std::llround(p.radius))};
      report.aurora = aurora_planet(p.radius, p.day_s, report.rossby, p.volcanic, seed);
      if(s.aurora_field >= 0.f)
        report.aurora.field = s.aurora_field >= 0.5f;
      float const raw_level{s.aurora_activity >= 0.f ? std::min(s.aurora_activity, 9.f) : aurora_storm_level(seed, p.utc_s)};
      // a strong star's wind adds to the storm here, once, for the substorms and the shader's oval alike (C14); no
      // light read yet: no wind added
      float const wind{p.light_g > 0.f ? aurora_star_wind(p.light_rg, p.light_bg, p.light_g) : 0.6f};
      report.level = aurora_level_with_wind(raw_level, wind);
      aurora_substorm_t const sub{aurora_substorm(report.level, report.aurora.substorm_s, p.utc_s, seed)};
      aurora_colours_t const colours{aurora_colours(p.kind)};
      // no aurora until the planet's day is read (its field and substorms come from the day), then it comes in; a
      // field set by hand (aurora_field) needs no day. Without a field of its own the glow is the same in a storm as
      // in a quiet sky (C15)
      float const fade{s.aurora_field >= 0.f ? 1.f : p.day_fade};
      report.height = aurora_height(p.kind, p.radius, tower);
      report.aurora_on = true;
      v[92] = colours.yield * std::clamp(s.aurora_gain, 0.f, 3.f) * (report.aurora.field ? sub.bright : 1.f) * fade;
      v[93] = report.level;
      v[94] = sub.dance * std::clamp(s.aurora_dance, 0.f, 2.f);
      v[95] = sub.shift;
      std::copy(colours.low, colours.low + 3, v.begin() + 96);
      v[99] = s.aurora_flicker ? 1.f : 0.f;
      std::copy(colours.high, colours.high + 3, v.begin() + 100);
      v[103] = report.aurora.field ? 1.f : 0.f;
      std::copy(report.aurora.axis, report.aurora.axis + 3, v.begin() + 104);
      v[107] = report.height.floor;
      v[108] = report.height.ceiling;
      std::copy(colours.edge, colours.edge + 3, v.begin() + 109);
      }

    // 124..127: the weather's R/L from the kind's median (before the day was read) and how far the day's R/L has come
    // in, over the same 4 s as the storms (C19)
    v[124] = rossby_ratio(p.kind, p.radius, 0.f);
    v[125] = p.day_s > 0.f ? p.day_fade : 1.f;
    v[126] = f.noise_shift;  // the steps' start moved (clouds_noise_time)

    // the storms tower to twice the layer's height (v1.4s): the kind's top raised, the tower told to the shader
    if(v[84] > 0.f)
      {
      v[36] = v[35] + (v[36] - v[35]) * 2.f;
      v[85] = 2.f;
      }
    // W4: the kind's layer as a storm deck (after the storms' tower), seen from under it as dark as its thickness makes
    // it, its weather's clear regions closed
    if(storm > 0.f)
      {
      storm_layer_t const deck{storm_deck({v[35], v[36], v[37], v[38], start.clouds_under_gain}, storm, p.radius)};
      v[35] = deck.bottom;
      v[36] = deck.top;
      v[37] = deck.cover;
      v[38] = deck.opacity;
      v[9] = deck.under_gain;
      v[89] *= 1.f - storm;
      }
    // W3: the lightning, in the storms drawn (grown in as they are) and about the eye
    cyclone_set_t drawn{report.storms};
    for(std::uint32_t i{}; i != drawn.count; ++i)
      drawn.at[i].size = v[47u + i * 4u];
    clouds_lightning_values(s, p, drawn, f, v);
    return report;
    }
  }  // namespace edworld
