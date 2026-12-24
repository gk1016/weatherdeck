# WEATHERDECK W5 (claude/plans/2026-12-04-w5-flicker-name-rain.md, criterion 3): our own name's version, run at each
# build: cmake -DSRC=<checkout> -DOUT=<header> -P weatherdeck_version.cmake. Writes the header (only when its text
# changes) with
#   WEATHERDECK_VERSION   the VERSION file's text (0.1.0); on a build that is not from a tagged clean tree,
#                         "<VERSION>-<HEAD's short hash>", with "-dirty" when tracked files differ from HEAD by more than
#                         line ends (git diff HEAD --ignore-cr-at-eol: a checkout's CRLF or phantom changes never count);
#                         "<VERSION>-dev" outside git
#   WEATHERDECK_UPSTREAM  git describe against upstream edworld's tags (v[0-9]*), e.g. v1.3.0-beta.1-70-g1234abc; "dev"
#                         outside git
# A tagged clean tree: HEAD carries the tag weatherdeck-v<VERSION> (not a v tag: upstream's describe, edplugin_common's
# version.cmake and the version resource, stay on upstream's v tags) and no tracked file differs. edplugin_common's
# EDWORLD_VERSION (the dll's version resource) is left as it is.
function(git_out var)
  execute_process(COMMAND git ${ARGN}
                  WORKING_DIRECTORY "${SRC}"
                  OUTPUT_VARIABLE out OUTPUT_STRIP_TRAILING_WHITESPACE
                  RESULT_VARIABLE rc ERROR_QUIET)
  if(NOT rc EQUAL 0)
    set(out "")
  endif()
  set(${var} "${out}" PARENT_SCOPE)
endfunction()

set(version "0.0.0")
if(EXISTS "${SRC}/VERSION")
  file(READ "${SRC}/VERSION" version)
  string(STRIP "${version}" version)
endif()
if(NOT version MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+([-.][0-9A-Za-z.]+)?$")
  message(WARNING "weatherdeck_version.cmake: VERSION reads \"${version}\", not X.Y.Z; 0.0.0 used")
  set(version "0.0.0")
endif()

git_out(hash rev-parse --short=7 HEAD)
if(hash STREQUAL "")
  set(text "${version}-dev")
  set(upstream "dev")
else()
  # tracked files against HEAD, line ends aside: exit 0 the same, 1 a change, anything else (git failing) a change
  execute_process(COMMAND git --no-optional-locks diff HEAD --ignore-cr-at-eol --quiet
                  WORKING_DIRECTORY "${SRC}"
                  RESULT_VARIABLE changed OUTPUT_QUIET ERROR_QUIET)
  git_out(tagged describe --tags --exact-match --match "weatherdeck-v${version}" HEAD)
  if(changed EQUAL 0 AND NOT tagged STREQUAL "")
    set(text "${version}")
  elseif(changed EQUAL 0)
    set(text "${version}-${hash}")
  else()
    set(text "${version}-${hash}-dirty")
  endif()
  git_out(upstream describe --tags --match "v[0-9]*" HEAD)
  if(upstream STREQUAL "")
    set(upstream "${hash}")
  endif()
endif()
string(REGEX REPLACE "[^ -~]" "?" text "${text}")
string(REGEX REPLACE "[^ -~]" "?" upstream "${upstream}")

set(header "#pragma once\n#define WEATHERDECK_VERSION \"${text}\"\n#define WEATHERDECK_UPSTREAM \"${upstream}\"\n")
set(old "")
if(EXISTS "${OUT}")
  file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL header)
  file(WRITE "${OUT}" "${header}")
endif()
