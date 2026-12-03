# edworld fork notes (gk1016/edworld)

Fork of arturbac/edworld @ 13fa29f. Record: git.tacops.io/gk1016/edworld (GitHub is a mirror). These notes are
ours; nothing upstream refers to them.

## Hook layer map

How the volumetric clouds get from the game's draw stream into our shaders. Every anchor below was confirmed by
reading the line on 2026-12-03 at 13fa29f. W1 adds an effect by following the same path: recognise a game shader by
its hash, catch its draw, read what it has bound, draw ours, put the game's state back.

1. **Shader hash on create** - `src/hooks.cc:4574`, inside `hook_create_vs` (`:4562`). Every vertex shader the game
   creates is hashed (`fnv1a64` over its bytecode) after the real `CreateVertexShader` returns. The hash is the only
   stable identity a game shader has across sessions; pointers are not.
2. **Atmosphere-shell VS match** - `src/hooks.cc:4630`: `hash == atmosphere_shell_vs` (the constant at
   `src/shader_ids.h:24`, `0xFFB551B5E7E79CEA`, "the game's shell of the atmosphere over a planet"). The matching
   shader object is AddRef'd and published in `shell_vs`. `hook_vs_set_shader` (`:4750`) then sets `current_shell`
   (`:4793`) whenever the game binds that object, so a draw knows it is the shell's without hashing anything.
3. **Draw interception** - `hook_draw_indexed_instanced` (`:5900`). The game's own draw runs first; then, on the
   immediate context only and with `current_shell` set, `guarded_atmo` (`:5949`, the constants read) and
   `guarded_clouds` (`:5951`, the redraw). Every own piece of work runs inside `hook_work` with `own_depth` raised so
   our own draws do not re-enter the hooks.
4. **Constants read** - `src/hooks.cc:1982`, in `atmo_drain`. `atmo_queue` (`:1677`) copies the shell's bound constant
   buffers to staging; `atmo_drain` maps them a frame or more later (`D3D11_MAP_FLAG_DO_NOT_WAIT`, no stall) and reads
   the planet: VS b1 row 126.x = planet radius, VS b0 rows 9..11 .w = planet centre from the camera, both in metres.
   Distance / radius picks the band; under 0.9 the radius is rejected as not the planet's.
5. **Atmosphere kind fingerprint** - `src/atmosphere_kind.h:421`, `atmosphere_kind_of`. The shell's hue as r/g and b/g
   ratios is matched to the nearest known print within that print's tolerance; `atmo_note_kind` (`src/hooks.cc:1299`)
   logs `clouds: the planet of radius N m is <Kind>` (`:1309`) and the rotation period logs
   `clouds: the planet of radius N m turns in X h` (`:1455`). These are the lines the game-box run looks for.
6. **Depth copy** - `src/hooks.cc:5479`, `copy_depth`. Takes the bound DSV, copies the scene's depth (reversed-Z, as
   the game keeps it) into a texture our pixel shader reads at t0, so a ray stops at the ground or the ship.
7. **Redraw with our shaders** - `draw_clouds` (`src/hooks.cc:5699`) saves the game's VS/PS, constant buffers, blend
   and raster state; checks the game's b0/b1 windows hold the rows our shader reads (`cb_fits`); then either
   `draw_volume` (`:5556`, the ray-marched volume, only on the main picture: viewport width >= 1024 and a depth copy)
   or the flat layer with `clouds.vs`/`clouds.ps`. Both reissue the game's own indexed-instanced draw with our shaders
   and our params at b4, then restore every saved binding.
8. **Our shader** - `shaders/clouds3d.hlsl:1-60`: cbuffers `object` (b0, 13 rows of the game's) and `frame` (b1, 336
   rows of the game's) are the game's own buffers passed through; `clouds` (b4) is ours (layer heights, cover,
   steps, wind, near/far, the kind's overrides). t0 scene depth, t2 blue noise; entry points `vs_main` and `ps_main`.
   Compiled at build time by the SDK's fxc into a header (upstream: under wine on Linux; ours: natively on Windows).

Two builds of one source: `edworld` and `edworld_eht` (`EDWORLD_EHT` defined; adds the galaxy-map hook and the
atmosphere-kind clouds).

## Build host

Decided 2026-12-03: native Windows on the EVO-X2 (runner `x2-win-compile`), not upstream's Linux cross build. The
toolchain section is written by the W0 wave that proves it.
