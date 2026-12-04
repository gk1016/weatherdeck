// edworld — the weather menu (weather_menu.h): its state, the keys, the change of the live settings and their saving.
// Everything here runs on the render thread, the thread that reads the ini again (refresh_live_settings) and so the
// one that may publish the live settings.
//
// The keys: GetAsyncKeyState once a frame (build_info_after's own count of the frames), only while
// the game's own window is in front; a press is the key's going down since the last frame (edge), Up/Down/Left/Right
// repeat while held. menu_key opens and closes; Up/Down pick a line; Left/Right change it (Shift: the coarse step) or,
// on the preset's line, pick a preset; Enter applies the preset picked or flips a switch; Backspace puts the line (on
// the preset's line: every line) back to its value when the menu opened. A change by Left/Right is published at once
// and logged and saved when both keys are up again; one by Enter or Backspace at once.
#include "weather_menu.h"

#include "panel_math.h"
#include "weather_menu_draw.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <string>
#include <string_view>

namespace edworld
  {
  namespace
    {
    enum struct key_e : std::uint8_t
      {
      menu,
      up,
      down,
      left,
      right,
      enter,
      back,
      count
      };

    constexpr std::size_t key_count{static_cast<std::size_t>(key_e::count)};
    // Windows' virtual keys (winuser.h)
    constexpr std::array<std::uint32_t, key_count> fixed_codes{0u, 0x26u /*VK_UP*/, 0x28u /*VK_DOWN*/, 0x25u /*VK_LEFT*/,
                                                                0x27u /*VK_RIGHT*/, 0x0Du /*VK_RETURN*/, 0x08u /*VK_BACK*/};
    constexpr int vk_shift{0x10};
    constexpr std::uint64_t repeat_after_ms{400u};
    constexpr std::uint64_t repeat_every_ms{80u};

    struct key_state_t
      {
      bool down;
      std::uint64_t next_ms;  ///< the next repeat while held
      };

    struct menu_state_t
      {
      ///\brief the rows' values as last logged and saved by the menu, or as a read of the ini gave them
      weather_values_t committed{};
      ///\brief settings_generation() after the menu's own last publication: another one is a read of the ini
      std::uint32_t generation{};
      bool known{};
      bool open{};
      std::size_t selected{};  ///< the line: 0 the preset's, 1.. the rows'
      std::size_t pick{};      ///< the preset Left/Right chose on the preset's line
      weather_values_t at_open{};
      bool pending{};  ///< a change by Left/Right not yet committed
      std::array<key_state_t, key_count> keys{};
      std::uint64_t frame{};  ///< build_info_after's count at the last read of the keys
      bool polled{};          ///< the keys read once at least (`frame` set)
      std::array<bool, weather_row_count> unsaved{};  ///< rows whose write to the ini failed: written at the next commit
      bool failing{};                                 ///< the last write failed (its run of failures said once)
      bool away{};                                    ///< the game's window not in front at the last read
      };

    menu_state_t m;

    // W5 criterion 4: what the clouds were last drawn for (weather_menu_note_atmosphere), and when each kind of clouds was
    // drawn last (0: never)
    struct detected_t
      {
      atmosphere_kind_e kind{atmosphere_kind_e::unknown};
      float radius_m{};
      std::uint64_t volume_ms{};
      std::uint64_t flat_ms{};
      };

    detected_t detected;
    constexpr std::uint64_t detected_fresh_ms{2000u};

    auto windows_down(int virtual_key) noexcept -> bool { return (GetAsyncKeyState(virtual_key) & 0x8000) != 0; }

    auto game_in_front() noexcept -> bool;

    weather_menu_keys_t keys_read{windows_down, game_in_front};

    auto save_writer(std::span<std::string_view const> names, bool say) noexcept -> bool { return save_live_settings(names, say); }

    weather_menu_writer_t writer{save_writer};

    auto any_unsaved() noexcept -> bool
      {
      for(bool const u: m.unsaved)
        if(u)
          return true;
      return false;
      }

    ///\brief the menu's own guard: a fault in its keys or its drawing (or a C++ exception) is logged and turns the
    /// menu off for the session, the version's line and the game's picture go on (build_info_guard, around it, sees
    /// nothing)
    constinit edplugin_common::guard_t menu_guard{"menu", 1};

    ///\brief the values the menu starts from, and those a read of the changed ini gave since its last publication
    auto follow_reads() noexcept -> void
      {
      if(m.known and settings_generation() == m.generation)
        return;
      m.committed = weather_values(settings());
      m.generation = settings_generation();
      m.known = true;
      }

    ///\brief whether the window in front is one of the game's (this process's)
    auto game_in_front() noexcept -> bool
      {
      HWND const front{GetForegroundWindow()};
      DWORD process{};
      if(front)
        GetWindowThreadProcessId(front, &process);
      return front and process == GetCurrentProcessId();
      }

    ///\brief a change by Left/Right, or a row whose write failed, committed (and written again)
    auto commit_pending() -> void
      {
      if(not m.pending and not any_unsaved())
        return;
      m.pending = false;
      weather_menu_commit();
      }

    ///\brief every key taken as held, never repeating, while the game's window is not in front: a key down when it comes
    /// back is no press (nor a repeat) until it has been up
    auto keys_held() noexcept -> void
      {
      for(key_state_t & k: m.keys)
        k = key_state_t{true, std::numeric_limits<std::uint64_t>::max()};
      }

    auto open_menu() -> void
      {
      m.open = true;
      m.at_open = weather_values(settings());
      m.pick = weather_preset_of(m.at_open).value_or(0u);
      m.pending = false;
      }

    auto close_menu() -> void
      {
      commit_pending();
      m.open = false;
      }

    ///\brief the values published when they differ from those in use
    auto change_to(weather_values_t const & v) -> bool
      {
      if(v == weather_values(settings()))
        return false;
      weather_menu_set(v);
      return true;
      }
    }  // namespace

  auto weather_menu_set(weather_values_t const & values) -> void
    {
    follow_reads();
    settings_t s{settings()};
    weather_set_all(s, values);
    publish_menu_settings(s);
    m.generation = settings_generation();
    }

  auto weather_menu_commit() -> void
    {
    follow_reads();
    weather_values_t const now{weather_values(settings())};
    std::array<std::string_view, weather_row_count> names{};
    std::size_t count{};
    for(std::size_t i{}; i != weather_row_count; ++i)
      {
      if(now[i] != m.committed[i])
        {
        log_line("menu: {} {:g}", weather_rows[i].key, static_cast<double>(now[i]));
        m.unsaved[i] = true;
        }
      if(m.unsaved[i])
        names[count++] = weather_rows[i].key;
      }
    m.committed = now;
    if(count == 0u)
      return;
    // a failed write leaves its rows unsaved, written again at the next commit; only the first of a run is logged
    if(writer(std::span<std::string_view const>{names.data(), count}, not m.failing))
      {
      m.unsaved = {};
      m.failing = false;
      }
    else
      m.failing = true;
    }

  auto weather_menu_test_writer(weather_menu_writer_t w) noexcept -> void { writer = w ? w : save_writer; }

  namespace
    {
    auto input(std::uint64_t frame, std::uint64_t now_ms) -> void
      {
      settings_t const & start{start_fields()};
      if(start.menu == 0u)
        return;
      // once a frame of build_info_after's own count: a second call in the same frame reads nothing
      if(m.polled and frame == m.frame)
        return;
      m.polled = true;
      m.frame = frame;
      follow_reads();
      if(not keys_read.in_front())
        {
        // committed once as the game's window goes to the back (a failed write is not tried every frame meanwhile)
        if(not m.away)
          commit_pending();
        m.away = true;
        keys_held();
        return;
        }
      m.away = false;
      // pressed: gone down since the last frame (edge), or held past the repeat's time (`repeat`)
      std::array<bool, key_count> pressed{}, repeat{};
      for(std::size_t i{}; i != key_count; ++i)
        {
        key_state_t & k{m.keys[i]};
        // closed: only menu_key read, the others taken as up
        bool const down{(i == 0u or m.open) and keys_read.down(static_cast<int>(i == 0u ? start.menu_key : fixed_codes[i]))};
        if(down and not k.down)
          {
          pressed[i] = true;
          k.next_ms = now_ms + repeat_after_ms;
          }
        else if(down and i >= static_cast<std::size_t>(key_e::up) and i <= static_cast<std::size_t>(key_e::right) and now_ms >= k.next_ms)
          {
          pressed[i] = repeat[i] = true;
          k.next_ms = now_ms + repeat_every_ms;
          }
        k.down = down;
        }
      auto const key{[&](key_e e) { return pressed[static_cast<std::size_t>(e)]; }};
      if(key(key_e::menu))
        {
        if(m.open)
          close_menu();
        else
          open_menu();
        return;
        }
      if(not m.open)
        return;
      if(key(key_e::up) or key(key_e::down))
        {
        commit_pending();
        m.selected = (m.selected + (key(key_e::down) ? 1u : menu_line_count - 1u)) % menu_line_count;
        if(m.selected == 0u)
          m.pick = weather_preset_of(weather_values(settings())).value_or(m.pick);
        }
      bool const shift{keys_read.down(vk_shift)};
      int const direction{(key(key_e::right) ? 1 : 0) - (key(key_e::left) ? 1 : 0)};
      weather_values_t v{weather_values(settings())};
      if(direction != 0)
        {
        if(m.selected == 0u)
          m.pick = (m.pick + (direction > 0 ? 1u : weather_presets.size() - 1u)) % weather_presets.size();
        else
          {
          std::size_t const row{m.selected - 1u};
          // a switch flips once a press, never by the repeat
          bool const held_switch{weather_rows[row].toggle
                                 and (repeat[static_cast<std::size_t>(key_e::left)] or repeat[static_cast<std::size_t>(key_e::right)])};
          if(not held_switch)
            {
            v[row] = weather_step(static_cast<weather_row_e>(row), v[row], direction, shift);
            m.pending = change_to(v) or m.pending;
            }
          }
        }
      if(key(key_e::enter))
        {
        if(m.selected == 0u)
          {
          change_to(weather_presets[m.pick].values);
          m.pending = false;
          weather_menu_commit();
          }
        else if(std::size_t const row{m.selected - 1u}; weather_rows[row].toggle)
          {
          v[row] = v[row] > 0.5f ? 0.f : 1.f;
          change_to(v);
          m.pending = false;
          weather_menu_commit();
          }
        }
      if(key(key_e::back))
        {
        if(m.selected == 0u)
          v = m.at_open;
        else
          v[m.selected - 1u] = m.at_open[m.selected - 1u];
        change_to(v);
        m.pending = false;
        weather_menu_commit();
        if(m.selected == 0u)
          m.pick = weather_preset_of(v).value_or(m.pick);
        }
      // a change by Left/Right: logged and saved once both are up again
      if(m.pending and not m.keys[static_cast<std::size_t>(key_e::left)].down and not m.keys[static_cast<std::size_t>(key_e::right)].down)
        commit_pending();
      }

    auto draw(ImDrawList * dl, ImFont * font, float size, std::uint32_t width, std::uint32_t height) -> void
      {
      if(not m.open)
        return;
      std::array<std::string_view, weather_row_count> ranges{};
      for(std::size_t i{}; i != weather_row_count; ++i)
        ranges[i] = menu_setting_range(weather_rows[i].key);
      std::string const key{menu_key_name(start_fields().menu_key)};
      menu_view_t const view{make_menu_view(weather_values(settings()), m.at_open, m.selected, m.pick, key, ranges,
                                            weather_menu_atmosphere(GetTickCount64()))};
      // left in the part of the picture the game lays its HUD in, as build_info's corner
      hud_span_t const hud{hud_span(width, height)};
      float const x{static_cast<float>(hud.left) + std::round(size * 1.5f)};
      float const y{std::round(static_cast<float>(height) * 0.2f)};
      // W3: no lower than the HUD part's bottom, as far in as from its left (the rows scroll, the keys' help shown)
      draw_menu_view(dl, font, size, x, y, view, static_cast<float>(height) - std::round(size * 1.5f));
      }

    ///\brief after a fault in the menu (its guard then off for the session, said once): closed, nothing pending
    auto after_fault(edplugin_common::fault_t const &) noexcept -> void
      {
      m.open = false;
      m.pending = false;
      }
    }  // namespace

  auto weather_menu_input(std::uint64_t frame, std::uint64_t now_ms) noexcept -> void
    {
    (void)menu_guard.run([&] { input(frame, now_ms); }, after_fault);
    }

  auto weather_menu_test_keys(weather_menu_keys_t keys) noexcept -> void
    {
    keys_read.down = keys.down ? keys.down : windows_down;
    keys_read.in_front = keys.in_front ? keys.in_front : game_in_front;
    }

  auto weather_menu_open() noexcept -> bool { return m.open and not menu_guard.broken(); }

  auto weather_menu_draw(ImDrawList * dl, ImFont * font, float size, std::uint32_t width, std::uint32_t height) noexcept -> void
    {
    (void)menu_guard.run([&] { draw(dl, font, size, width, height); }, after_fault);
    }

  auto weather_menu_note_atmosphere(atmosphere_kind_e kind, float radius_m, menu_clouds_e clouds, std::uint64_t now_ms) noexcept -> void
    {
    detected.kind = kind;
    detected.radius_m = radius_m;
    if(clouds == menu_clouds_e::volume)
      detected.volume_ms = now_ms;
    else if(clouds == menu_clouds_e::flat)
      detected.flat_ms = now_ms;
    }

  auto weather_menu_atmosphere(std::uint64_t now_ms) noexcept -> menu_atmosphere_t
    {
    auto const fresh{[&](std::uint64_t at) { return at != 0u and now_ms >= at and now_ms - at <= detected_fresh_ms; }};
    menu_atmosphere_t a{detected.kind, detected.radius_m, menu_clouds_e::none};
    if(fresh(detected.volume_ms))
      a.clouds = menu_clouds_e::volume;
    else if(fresh(detected.flat_ms))
      a.clouds = menu_clouds_e::flat;
    return a;
    }
  }  // namespace edworld
