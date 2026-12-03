// edworld — a value written back into the ini's text (the weather menu, weather_menu.cc), without Windows: the line of
// the key replaced, or a line added at the end; every other byte of the text as it was. Pure, so
// test/weather_test.cc checks it on texts with comments, CRLF and a missing key. The file's write (a temporary file,
// then a rename) is settings_log.cc's save_live_settings.
#pragma once

#include <edplugin_common/ini/ini_text.h>

#include <cstddef>
#include <string>
#include <string_view>

namespace edworld
  {
  ///\brief `text` (an ini) with `key = value` as the line of `key`: the last line that sets it (`key = ...`, not
  /// `key += ...`), else the first comment that names it (`;key = ...`, as edworld writes the settings it adds), else a
  /// new line at the end in the text's own line end (after one ended for a last line without). The line replaced keeps
  /// its line end; a UTF-8 byte order mark stays
  [[nodiscard]]
  inline auto ini_with_value(std::string_view text, std::string_view key, std::string_view value) -> std::string
    {
    std::string_view const body{edplugin_common::ini_without_bom(text)};
    std::size_t const bom{text.size() - body.size()};
    // [start, end) of the line chosen, `end` before its "\r\n" or "\n"
    std::size_t set_start{std::string_view::npos}, set_end{};
    std::size_t named_start{std::string_view::npos}, named_end{};
    for(std::size_t start{}; start < body.size();)
      {
      std::size_t const nl{body.find('\n', start)};
      std::size_t const stop{nl == std::string_view::npos ? body.size() : nl};
      std::size_t end{stop};
      if(end > start and body[end - 1] == '\r')
        --end;
      std::string_view const line{body.substr(start, end - start)};
      edplugin_common::ini_line_t const parsed{edplugin_common::parse_ini_line(line)};
      if(parsed.kind == edplugin_common::ini_line_e::setting)
        {
        if(parsed.key == key and not parsed.adding)
          {
          set_start = start;
          set_end = end;
          }
        }
      else if(parsed.kind == edplugin_common::ini_line_e::comment and named_start == std::string_view::npos
              and edplugin_common::ini_named_key(line) == key)
        {
        named_start = start;
        named_end = end;
        }
      start = nl == std::string_view::npos ? body.size() : nl + 1;
      }
    std::string out;
    out.reserve(text.size() + key.size() + value.size() + 8u);
    std::size_t const at_start{set_start != std::string_view::npos ? set_start : named_start};
    std::size_t const at_end{set_start != std::string_view::npos ? set_end : named_end};
    if(at_start != std::string_view::npos)
      {
      out.append(text.substr(0, bom + at_start));
      ((out.append(key) += " = ") += value);
      out.append(body.substr(at_end));
      return out;
      }
    std::string_view const line_end{edplugin_common::ini_line_end(body)};
    out.append(text);
    if(not body.empty() and body.back() != '\n')
      out.append(line_end);
    ((out.append(key) += " = ") += value).append(line_end);
    return out;
    }
  }  // namespace edworld
