// edworld — the weather menu's rows and presets (weather_menu.cc), without Windows or the settings' struct: each row a
// live setting of the table by its key (settings_log.cc), its step and its bounds in the menu; a preset a value for
// every row. Pure constexpr, checked by test/weather_test.cc (Physical = the table's defaults).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace edworld
  {
  ///\brief the menu's weather rows, in the menu's order
  enum struct weather_row_e : std::uint8_t
    {
    storm,  ///< W4: the storm deck, directly under the preset's line
    physics_intensity,
    weather,
    cyclones,
    haze,
    tint,
    size_var,
    by_kind,
    lumps_by_layer,
    aurora,
    aurora_gain,
    aurora_dance,
    aurora_flicker,
    snow,
    snow_gain,
    precipitation,
    precipitation_gain,
    fog,
    fog_height,
    lightning,
    lightning_gain,
    dust,
    count
    };

  inline constexpr std::size_t weather_row_count{static_cast<std::size_t>(weather_row_e::count)};

  ///\brief a row: its setting's key, the label the menu shows (W3; the key small beside it), a switch (0/1) or a number
  /// from `low` to `high` in steps of `unit`/`per` (Shift: `coarse` steps at once)
  struct weather_row_t
    {
    std::string_view key;
    std::string_view label;
    bool toggle;
    float low;
    float high;
    std::uint32_t per;
    std::uint32_t coarse;
    std::uint32_t unit{1u};
    };

  inline constexpr std::array<weather_row_t, weather_row_count> weather_rows{{
    // W4: 0.05 a step, Shift 0.2
    {"storm", "Storm deck", false, 0.f, 1.f, 20u, 4u},
    {"clouds_physics_intensity", "Clouds", false, 0.f, 4.f, 10u, 5u},
    {"clouds_weather", "Weather", false, 0.f, 2.f, 10u, 5u},
    {"clouds_cyclones", "Storms", true, 0.f, 1.f, 1u, 1u},
    {"clouds_haze", "Haze", false, 0.f, 0.5f, 100u, 5u},
    {"clouds_tint", "Tint", false, 0.f, 3.f, 10u, 5u},
    {"clouds_size_var", "Lump sizes", false, 0.f, 0.9f, 20u, 4u},
    {"clouds_by_kind", "By atmosphere", true, 0.f, 1.f, 1u, 1u},
    {"clouds_lumps_by_layer", "Lumps by layer", true, 0.f, 1.f, 1u, 1u},
    {"aurora", "Aurora", true, 0.f, 1.f, 1u, 1u},
    {"aurora_gain", "Aurora strength", false, 0.f, 3.f, 10u, 5u},
    {"aurora_dance", "Aurora motion", false, 0.f, 2.f, 10u, 5u},
    {"aurora_flicker", "Aurora flicker", true, 0.f, 1.f, 1u, 1u},
    {"snow", "Snow", true, 0.f, 1.f, 1u, 1u},
    {"snow_gain", "Snow amount", false, 0.f, 4.f, 10u, 5u},
    {"precipitation", "Precipitation", false, 0.f, 3.f, 1u, 1u},
    {"precipitation_gain", "Precip. amount", false, 0.f, 3.f, 10u, 5u},
    {"fog", "Fog", false, 0.f, 1.f, 20u, 4u},
    // W3 (ISSUES W2-3): 10 m a step, Shift 100 m
    {"fog_height_m", "Fog height", false, 10.f, 5000.f, 1u, 10u, 10u},
    {"lightning", "Lightning", false, 0.f, 3.f, 1u, 1u},
    {"lightning_gain", "Lightning strength", false, 0.f, 3.f, 10u, 5u},
    {"dust", "Dust", false, 0.f, 1.f, 20u, 4u},
  }};

  ///\brief the names a row's whole values show instead of the number (0, 1, 2, ...), none for most rows: precipitation's
  /// Physical, None, Snow, Rain (src/precipitation.h)
  inline constexpr std::array<std::string_view, 4> weather_precipitation_names{"Physical", "None", "Snow", "Rain"};
  ///\brief (W3) lightning's: None, Storms, Thick cloud, Frequent (src/lightning.h)
  inline constexpr std::array<std::string_view, 4> weather_lightning_names{"None", "Storms", "Thick cloud", "Frequent"};

  [[nodiscard]]
  constexpr auto weather_row_names(weather_row_e row) noexcept -> std::span<std::string_view const>
    {
    if(row == weather_row_e::precipitation)
      return weather_precipitation_names;
    if(row == weather_row_e::lightning)
      return weather_lightning_names;
    return {};
    }

  [[nodiscard]]
  constexpr auto weather_row(weather_row_e row) noexcept -> weather_row_t const &
    {
    return weather_rows[static_cast<std::size_t>(row)];
    }

  ///\brief a value for each row, in weather_row_e's order
  using weather_values_t = std::array<float, weather_row_count>;

  struct weather_preset_t
    {
    std::string_view name;
    weather_values_t values;
    };

  ///\brief the table's defaults (runtime.h settings_t), the rows' order
  inline constexpr weather_values_t weather_physical{0.f, 1.f, 1.f, 1.f, 0.05f, 1.f, 0.25f, 1.f, 1.f, 1.f, 1.f, 1.f,
                                                     1.f, 1.f, 1.f, 0.f, 1.f, 0.f, 300.f, 0.f, 1.f, 0.f};

  namespace detail
    {
    struct weather_override_t
      {
      weather_row_e row;
      float value;
      };

    template<std::size_t n>
    constexpr auto weather_with(weather_override_t const (&changes)[n]) noexcept -> weather_values_t
      {
      weather_values_t v{weather_physical};
      for(weather_override_t const & c: changes)
        v[static_cast<std::size_t>(c.row)] = c.value;
      return v;
      }

    constexpr auto weather_abs(float x) noexcept -> float { return x < 0.f ? -x : x; }
    }  // namespace detail

  ///\brief the presets, Physical first; the rows a preset does not name keep the table's defaults
  inline constexpr std::array<weather_preset_t, 7> weather_presets{{
    {"Physical", weather_physical},
    {"Clear", detail::weather_with({{weather_row_e::physics_intensity, 0.f}})},
    {"Overcast",
     detail::weather_with(
       {{weather_row_e::weather, 2.f}, {weather_row_e::physics_intensity, 2.f}, {weather_row_e::cyclones, 0.f}, {weather_row_e::storm, 0.5f}})},
    {"Storm",
     detail::weather_with({{weather_row_e::weather, 2.f},
                           {weather_row_e::physics_intensity, 2.f},
                           {weather_row_e::cyclones, 1.f},
                           {weather_row_e::haze, 0.15f},
                           {weather_row_e::precipitation, 3.f},
                           {weather_row_e::fog, 0.3f},
                           {weather_row_e::lightning, 1.f},
                           {weather_row_e::storm, 1.f}})},
    // W2: a still, foggy day: the fog thick and low, the clouds as the physics gives them
    {"Fog", detail::weather_with({{weather_row_e::fog, 0.7f}, {weather_row_e::fog_height, 150.f}})},
    // W3: rain under a dense deck with storms, lightning everywhere under it, often; W4: the storm deck, the fog down to
    // 0.1 (the deck and the rain, not fog)
    {"Thunderstorm",
     detail::weather_with({{weather_row_e::physics_intensity, 2.f},
                           {weather_row_e::cyclones, 1.f},
                           {weather_row_e::precipitation, 3.f},
                           {weather_row_e::fog, 0.1f},
                           {weather_row_e::lightning, 3.f},
                           {weather_row_e::storm, 1.f}})},
    // W3: a dry, thin sky and the dust driven low over the ground
    {"Dust storm", detail::weather_with({{weather_row_e::physics_intensity, 0.5f}, {weather_row_e::dust, 0.8f}})},
  }};

  ///\brief the name the menu shows when the values are no preset's
  inline constexpr std::string_view weather_custom{"Custom"};

  ///\brief the first preset whose every row is within half a hundredth of `v`'s; none: Custom
  [[nodiscard]]
  constexpr auto weather_preset_of(weather_values_t const & v) noexcept -> std::optional<std::size_t>
    {
    for(std::size_t p{}; p != weather_presets.size(); ++p)
      {
      bool same{true};
      for(std::size_t i{}; i != weather_row_count and same; ++i)
        same = detail::weather_abs(weather_presets[p].values[i] - v[i]) < 0.005f;
      if(same)
        return p;
      }
    return std::nullopt;
    }

  ///\brief the preset's name, or Custom
  [[nodiscard]]
  constexpr auto weather_preset_name(weather_values_t const & v) noexcept -> std::string_view
    {
    std::optional<std::size_t> const p{weather_preset_of(v)};
    return p ? weather_presets[*p].name : weather_custom;
    }

  ///\brief `value` of `row` one step on (`direction` +1 or -1; `coarse`: the row's coarse step): a switch flips; a
  /// number moves to the next whole step in the direction, held to the row's bounds when it passes one. A value the
  /// table allows outside the row's bounds (clouds_physics_intensity 6) moves a step towards them, or to the bound when
  /// it is too large for a step to tell (1e20), and stays as it is asked away from them; a value at a bound stays when
  /// asked past it. The value is compared in float with the bounds before a whole number is taken of it (no NaN, no
  /// float too large for an integer)
  [[nodiscard]]
  constexpr auto weather_step(weather_row_e row, float value, int direction, bool coarse) noexcept -> float
    {
    weather_row_t const & r{weather_row(row)};
    if(r.toggle)
      return value > 0.5f ? 0.f : 1.f;
    if(value != value)  // NaN
      return r.low;
    if((direction > 0 and value >= r.high) or (direction < 0 and value <= r.low))
      return value;
    // steps of unit/per: a value's step count is value x per / unit, a step count's value s x unit / per
    float const per{static_cast<float>(r.per)};
    float const unit{static_cast<float>(r.unit)};
    float const at{value * per / unit};
    // far outside the bounds (every row's bounds are at most a few hundred steps): the bound it is asked towards
    if(detail::weather_abs(at) >= 1e6f)
      return direction > 0 ? r.low : r.high;
    // the step it is on (a value from the ini between two steps: the next one in the direction)
    auto const whole{static_cast<std::int64_t>(at + (at >= 0.f ? 0.5f : -0.5f))};
    std::int64_t const off{static_cast<std::int64_t>(direction) * static_cast<std::int64_t>(coarse ? r.coarse : 1u)};
    std::int64_t steps{whole + off};
    // on the step within a hundredth of a 1/per (a whole row's 0.01 m: the same in value with any unit)
    float const on_step{0.01f / unit};
    if(direction > 0 and static_cast<float>(whole) > at + on_step)
      steps = whole + off - 1;
    else if(direction < 0 and static_cast<float>(whole) < at - on_step)
      steps = whole + off + 1;
    // held to the bound it passes in the direction; one outside the bounds moved towards them is not pulled to the other
    float const low_steps{r.low * per / unit}, high_steps{r.high * per / unit};
    float s{static_cast<float>(steps)};
    if(direction > 0 and s > high_steps)
      s = high_steps;
    else if(direction < 0 and s < low_steps)
      s = low_steps;
    return s * unit / per;
    }

  static_assert(weather_preset_of(weather_physical) == 0u);
  static_assert(weather_preset_name(weather_presets[3].values) == "Storm");
  static_assert(weather_preset_name(weather_presets[4].values) == "Fog");
  static_assert(weather_preset_name(weather_presets[5].values) == "Thunderstorm");
  static_assert(weather_preset_name(weather_presets[6].values) == "Dust storm");
  static_assert(weather_step(weather_row_e::lightning, 3.f, 1, false) == 3.f);
  static_assert(weather_step(weather_row_e::precipitation, 0.f, 1, false) == 1.f);
  static_assert(weather_step(weather_row_e::precipitation, 3.f, 1, true) == 3.f);
  static_assert(weather_step(weather_row_e::fog_height, 300.f, 1, true) == 400.f);
  static_assert(weather_step(weather_row_e::fog_height, 300.f, 1, false) == 310.f);
  static_assert(weather_step(weather_row_e::fog_height, 305.f, -1, false) == 300.f);
  static_assert(weather_step(weather_row_e::fog_height, 5000.f, -1, true) == 4900.f);
  static_assert(weather_step(weather_row_e::fog_height, 10.f, -1, false) == 10.f);
  static_assert(weather_step(weather_row_e::physics_intensity, 1.f, 1, false) == 11.f / 10.f);
  static_assert(weather_step(weather_row_e::physics_intensity, 1.f, -1, true) == 5.f / 10.f);
  static_assert(weather_step(weather_row_e::physics_intensity, 0.f, -1, false) == 0.f);
  static_assert(weather_step(weather_row_e::size_var, 0.9f, 1, false) == 18.f / 20.f);
  static_assert(weather_step(weather_row_e::cyclones, 1.f, 1, false) == 0.f);
  static_assert(weather_step(weather_row_e::haze, 0.123f, 1, false) == 13.f / 100.f);
  static_assert(weather_step(weather_row_e::haze, 0.127f, -1, false) == 12.f / 100.f);
  static_assert(weather_step(weather_row_e::physics_intensity, 6.f, -1, false) == 59.f / 10.f);
  static_assert(weather_step(weather_row_e::physics_intensity, 6.f, 1, false) == 6.f);
  static_assert(weather_step(weather_row_e::physics_intensity, 1e20f, -1, false) == 4.f);
  static_assert(weather_step(weather_row_e::physics_intensity, 1e20f, 1, true) == 1e20f);
  }  // namespace edworld
