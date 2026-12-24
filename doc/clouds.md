# Clouds, atmospheres and cyclones

How edworld decides what clouds a planet gets, and where to look for cyclones. The settings are in
[users.md](users.md#clouds); the code is `src/atmosphere_kind.h` and `shaders/clouds3d.hlsl`.

## What edworld knows about a planet

edworld reads nothing but what the game draws: no journal, no scan, no network. Every `clouds_kind_read_s`
seconds (10) while the game draws a planet's atmosphere, edworld copies two things the game uses for it:

- **The atmosphere's kind.** The game lights its atmosphere through a table whose colour is one for each kind of
  atmosphere, at every star and on every planet measured (the ratio of red to green and of blue to green of its
  bright half). It follows the kind the scan names, not the mix of gases: an argon atmosphere with some nitrogen
  has the same colour as pure argon. All 15 kinds found on planets you can land on stand apart. Neon has a second
  colour, reddish and far brighter: every neon planet with volcanism measured has it, every one without has the
  first; both are neon. A volcanic NeonRich or Helium keeps its kind's colour. Ammonia has a second colour too,
  seen on the two coldest ammonia planets read (156 K and 154.5 K, well past saturation), while the six from 164 to
  173 K, among them a twin of one in the same system with every other number of the scan alike, have the first;
  both are ammonia (see the snow, below).
- **The planet's radius and its day.** The planet's radius is in the game's own constants; its day is read off how
  far the planet has turned between two reads (two reads in a row must agree to 1%; while the game moves its frame
  of reference a read is left out). On 74 pairs of reads, 72 gave the scan's day within 1%.

What edworld does not know is the planet's temperature, pressure and gravity. Those come from the typical
landable planet of each kind, out of about 1800 planets with an atmosphere scanned by two commanders.

## Clouds by kind

The layer, its cover and its opacity follow the physics of the kind's typical planet:

- **Height.** An atmosphere's scale height is H = R* T / (M g) (R* the gas constant, M the gas's molar mass): warm, light gases on small planets stand tall,
  cold, heavy gases on large planets lie flat. From thin neon on a large cold world to water vapour on a small warm
  one H spans three orders of magnitude, so edworld presses it into a layer from 0.6% to 4% of the radius
  (`0.012 sqrt((H/R) / 0.0025)`), its floor a quarter of its top.
- **Opacity.** From the typical pressure: `log10(p / 0.001 atm) / 2`, at least 0.3 - an atmosphere of a
  thousandth of the Earth's shows a haze, one of a tenth shows clouds. Helium is the one exception: the formula gives
  it 0.92 (0.068 atm), the table keeps 0.30. A gas that never condenses, with little else in it, shows a thin haze,
  not a deck as dense as carbon dioxide's; this is a choice, not the formula.
- **Cover.** Clouds form where the main gas condenses at the planet's temperature. A gas that condenses there gets
  clouds (cover 0.55); one that does not gets a haze of what else is in the air (0.45); helium, which never
  condenses, the least (0.35).
- **Tint.** A colour per kind, times the star's light, kept close to white. The ices of most of these gases are
  white or colourless, so their clouds are too; a colour of their own comes from what else is in the air: ammonia's
  clouds cream (the compounds that colour Jupiter's), methane's orange-brown (the haze its sunlit chemistry makes, as
  on Titan), less where the methane is only a trace, sulphur dioxide's yellowish (sulphur), silicate vapour's
  grey-brown (dust). Where nothing colours them the kind gets a slight tint only to be told apart from the others -
  cool for argon, helium and carbon dioxide, faintly lilac for neon, faintly pink for nitrogen, blue-white for oxygen.
  Water stays white. `clouds_tint` scales how far from white they are: `0` white everywhere, `2` twice as far.

The "Rich" kinds are named by a gas that is not their main one: in the scans most NeonRich, ArgonRich and
MethaneRich atmospheres are mainly nitrogen (some NeonRich mainly helium), and most CarbonDioxideRich ones mainly
oxygen. They get the clouds of their main gas.

| kind | typical planet (radius, surface) | main gas condenses? | layer top / floor (radius) | opacity | cover | tint |
|---|---|---|---|---|---|---|
| CarbonDioxide | 1115 km, 175 K, 0.018 atm | yes (130-195 K) | 0.0366 / 0.0091 | 0.63 | 0.55 | `#E6EEF8` |
| Neon | 5435 km, 31 K, 0.002 atm | barely (15-27 K) | 0.0060 / 0.0015 | 0.30 | 0.45 | `#ECE4F0` |
| SulphurDioxide | 2937 km, 270 K, 0.003 atm | at its edge (110-260 K) | 0.0126 / 0.0032 | 0.30 | 0.45 | `#EBE0B4` |
| Argon | 2953 km, 69 K, 0.006 atm | yes (50-87 K) | 0.0120 / 0.0030 | 0.39 | 0.55 | `#E4EAF4` |
| Ammonia | 1351 km, 165 K, 0.002 atm | yes (130-200 K) | 0.0400 / 0.0100 | 0.30 | 0.55 | `#EADBC0` |
| NeonRich | 5529 km, 63 K, 0.015 atm | yes, nitrogen (40-80 K) | 0.0067 / 0.0017 | 0.58 | 0.55 | `#F0E8EA` |
| Methane | 654 km, 93 K, 0.059 atm | yes (70-110 K) | 0.0400 / 0.0100 | 0.89 | 0.55 | `#E8CFB0` |
| Nitrogen | 3399 km, 79 K, 0.010 atm | yes (40-80 K) | 0.0109 / 0.0027 | 0.50 | 0.55 | `#F0E8EA` |
| ArgonRich | 4143 km, 83 K, 0.036 atm | at its edge | 0.0104 / 0.0026 | 0.78 | 0.55 | `#F0E8EA` |
| CarbonDioxideRich | 3738 km, 230 K, 0.069 atm | no | 0.0124 / 0.0031 | 0.92 | 0.45 | `#E8F0F8` |
| Helium | 7711 km, 28 K, 0.068 atm | never | 0.0060 / 0.0015 | 0.30 | 0.35 | `#DEE6F0` |
| Water | 436 km, 445 K, 0.092 atm | no (fog at night) | 0.0400 / 0.0100 | 0.98 | 0.45 | white |
| MethaneRich | 3942 km, 140 K, 0.028 atm | no, for methane | 0.0103 / 0.0026 | 0.72 | 0.45 | `#EEDDCB` |
| Oxygen | 3070 km, 181 K, 0.037 atm | no | 0.0140 / 0.0035 | 0.79 | 0.45 | `#E8F0F8` |
| SilicateVapour | 4330 km, 1808 K, 0.042 atm | yes (1500-2500 K) | 0.0152 / 0.0038 | 0.81 | 0.55 | `#B8A898` |

![The sky from the ground under each kind's clouds, beside the clouds before 1.2.0-beta.9](images/clouds-by-kind.jpg)

A simulation, not the game: the shape of the clouds worked out as the shader does, seen from the ground at midday on
each kind's typical planet, on the colour of the sky the game's own table gives that kind; the star's light is
white, and the game's exposure and haze are left out, so in the game they may look brighter or fainter. It is meant to compare
the kinds with one another: the first picture is the clouds every planet had before 1.2.0-beta.9.

The opacity is a share of `clouds_opacity`. `clouds_physics_intensity` multiplies it (at most all of it) and, above
1, brings a haze's cover up toward that of clouds, all the way at 2. Until the kind is known, and for a kind not
known, a planet gets the clouds of the ini; once it is known they change over 2 s.

The lumps are not one size over the whole planet: a slow noise makes them larger in some regions and smaller in
others, by a quarter either way (`clouds_size_var`, `0` = one size).

**Lumps by the layer's thickness (`clouds_lumps_by_layer`).** Convection cells are about as wide as the layer
they rise through is deep, and they gather into groups ten to forty times that. The layer's thickness H is taken
from the kind's typical planet (its floor to top times the kind's median radius: edworld does not know the planet's
gravity), the coarsest lumps are 25 H and the finest about 1.5 H; the scale stays between 4 and 40 lumps' lattice
spacings per radius, as under 4 a small planet would show two or three blots. So a small planet's lumps are larger
for its size than before and a large one's smaller. The fine shape near you is a quarter of H. Each lump is as high
as it is strong: a weak one is a low, flat sheet, a strong core rises to the layer's top, with the same amount of
cloud in a lower lump. How high they go also follows the kind's typical temperature, from flat sheets on the coldest
kinds (helium, neon) to towers on the warmest (water, sulphur dioxide); this is only an approximation, as what
decides it is how stable the atmosphere is, not its temperature.

| kind | median radius | H | lumps before, coarsest / finest | now |
|---|---|---|---|---|
| Water | 436 km | 13 km | 62 / 4 km | 109 / 6 km |
| CarbonDioxide | 1115 km | 31 km | 159 / 9 km | 279 / 16 km |
| Nitrogen | 3399 km | 28 km | 486 / 29 km | 697 / 41 km |
| Neon | 5435 km | 24 km | 776 / 46 km | 611 / 36 km |
| Helium | 7711 km | 35 km | 1102 / 65 km | 867 / 51 km |

**Weather (`clouds_weather`).** A cloud's edge is moved up or down by region, by at most 0.2 (the edge is
`0.62 - 0.3 cover`, so 0.2 of it is as much as 0.67 of the cover), so some regions are overcast and others clear. What shapes it is R/L, as for the storms below: under 0.3
(a slow turn for the planet's size) the clouds gather on the day side around the point under the star, where it heats
most, as models of slowly turning planets give, and they stay with the star as the planet turns. There the clear
part is the larger: over the whole planet the edge stands higher by 0.3 of the weather's strength (0.06 at 0.2, as
if the cover were 0.2 lower), so a
slowly turning planet has fewer clouds than its kind's cover, most of them over its day side. Above 0.3 they lie
in bands by latitude, the equator overcast where the air meets and rises, about 25° clearer where it sinks, the middle
latitudes overcast again with their fronts (past R/L 4 more and narrower bands), with patches the size of the Rossby
radius, the planet's highs and lows, drifting with the wind. How strong it is (0.2) is chosen to be seen, not given
by the physics; `clouds_weather` scales it (`0` = none, `2` = twice). In a storm the weather is given back, as a storm
brings its own clouds: it looks the same in a clear band as in an overcast one. Until the planet's day is read its R/L is the kind's
median one; once the day is read the pattern goes over to the day's R/L in 4 s, as the storms come in.

**The physics behind the weather.** Clouds form where air rises and cools, and they clear where it sinks and
warms. So the weather mask is a map of where a planet's air goes up and where it comes down. That pattern depends
mostly on two things: how strongly the star heats the day side and the equator, and how fast the planet turns for
its size. R/L captures the second one. L, the Rossby radius of deformation, is the distance over which the planet's
turn starts to steer the flow; R/L says how many such distances fit around the planet.

- **R/L under 0.3: one flow over the whole planet.** The turn barely steers the air. Heated air rises under the
  star, spreads out high up towards the night side and sinks there. Models of slowly turning and tidally locked
  planets put a thick, bright cloud deck around the point under the star, where the rising is strongest, and clear
  skies on the night side. The mask follows the point under the star, not the ground, so the deck stays under the
  star as the planet turns. Most carbon dioxide worlds you can land on are here: their days are long for their small
  size.
- **R/L from 0.3 to 4: bands like Earth's.** The turn breaks the one flow into cells by latitude. Air rises at the
  equator, where the trade winds from both sides meet, so there is a cloudy band there. It sinks again about 25-30°
  away, under the subtropical highs, the latitudes of Earth's deserts, so it is clearer there. The middle latitudes
  are cloudy again: that is where warm and cold air meet along fronts. Near the poles air sinks and is dry; the mask
  softens the bands there instead of drawing another clear ring. Over the bands lie patches about L across. These are
  the highs and lows of the middle latitudes, each about as large as the turn allows an eddy to grow. They drift with
  the wind.
- **R/L over 4: more and narrower bands.** A faster turn, or a larger planet, splits the flow into more jets, as on
  Jupiter. The mask narrows the bands with R/L, and the patches get smaller for the planet's size.

What comes from the physics and what was chosen to be seen:

| part | where it comes from |
|---|---|
| the threshold R/L 0.3, the same as for storms | physics, rounded: below it the turn does not split the flow |
| the deck under the star on slow planets | physics: models of slowly turning planets |
| equator and middle latitudes overcast, about 25° clear | physics: Earth's cells; on other planets the widths also depend on the heating and the layer, which edworld does not know |
| bands narrower past R/L 4 | physics, qualitatively; the exact narrowing is a choice |
| patches about L across | physics: the size of the eddies |
| the strength, at most 0.2 of the cover | chosen to be seen; `clouds_weather` scales it |

![A methane world of 553 km, the cloud deck under the star, seen from the ground](images/clouds-weather.jpg)

**Where to expect what.** Methane and water worlds are small and have the densest clouds; carbon dioxide worlds
are small to medium with clear, cool decks; nitrogen worlds are medium with plain white clouds; neon and helium
worlds are large and cold and show only a faint haze; sulphur dioxide and ammonia atmospheres are thin, a yellowish
or creamy haze.

## Cyclones

A storm's size is set by the Rossby radius of deformation, L = sqrt(R* T / M) / f, f = 2 Ω sin 45° (Ω from the day;
gravity cancels out). R/L, the planet's radius over it, says how many storms the planet holds:

| R/L | storms |
|---|---|
| under 0.3 | none: the planet turns too slowly or is too small, one flow over all of it |
| 0.3 to 1 | one to three large ones (0.25-0.35 rad across) between 15° and 50°, and one at each pole |
| 1 to 4 | three to six of medium size (0.12-0.2 rad) between 20° and 60° |
| over 4 | six to eight small ones (0.08 rad) |

Each storm turns the planet's way on one half of the planet and the other way on the other, as cyclones do. It is
a Rankine vortex: its core, out to 0.35 of its size, turns as one, and the turn falls with the square of the
distance past it, so the clouds curve in from a distance instead of being drawn out into the middle. Around the eye
the clouds gather into a dense mass; the eye is clear, its edge uneven, and a funnel: narrow at the layer's floor,
wide at its top, with a dense eyewall all the way down, lit on the side facing the sun and shaded on the other.
On a planet with storms the layer is twice as high, the clouds out of storms keeping its lower half. Where the
storms stand comes from the planet's radius, so the same planet always has the same storms. They wait for the
planet's day (read about half a minute near the planet) and then grow in over four seconds, rather than standing on
the kind's typical R/L first and jumping once the day is read. `clouds_cyclones = 0` turns them off.

**Where to look.** R/L of the planets you can land on, from the scans (10th / median / 90th percentile):

| kind | day (median) | R/L | storms on a typical planet |
|---|---|---|---|
| CarbonDioxide | 311 h | 0.01 / 0.05 / 1.17 | none - but see below |
| Neon | 32 h | 1.46 / 3.70 / 8.08 | many, faint in a thin haze |
| SulphurDioxide | 322 h | 0.02 / 0.12 / 1.58 | mostly none |
| Argon | 388 h | 0.02 / 0.09 / 2.34 | mostly none |
| Ammonia | 238 h | 0.01 / 0.05 / 0.47 | none |
| NeonRich | 31 h | 0.08 / 3.62 / 8.59 | many |
| Methane | 393 h | 0.00 / 0.02 / 0.22 | none |
| Nitrogen | 38 h | 0.02 / 1.61 / 3.45 | several, in dense clouds |
| ArgonRich | 52 h | 0.02 / 1.04 / 2.87 | a few |
| CarbonDioxideRich | 47 h | 0.02 / 0.88 / 2.44 | a few large ones |
| Helium | 21 h | 1.58 / 3.13 / 4.69 | several, barely seen |
| Water | 133 h | 0.01 / 0.02 / 0.03 | none |
| MethaneRich | 32 h | 0.02 / 1.46 / 1.96 | several |
| Oxygen | 132 h | 0.12 / 0.24 / 1.00 | mostly none |

Carbon dioxide worlds split by size: under 2500 km (seven in ten) they turn slowly and have no storms; from 2500 km
up they turn in about two days and hold one to three large cyclones with their eyes, the most striking case. Nitrogen
worlds of 3000-4000 km turning in a day or so are the other good place: several cyclones in dense white clouds.

## Aurora

On a planet whose kind is known (`aurora = 1`), an aurora over the night side, over the clouds. What edworld reads,
what it carries over from the Earth and what it chooses, the colours of each kind and how often you will meet them:
[auroras.md](auroras.md).

## Snow

`snow = 1` (on by default, `0` turns it off): on foot outdoors or in a ship or an SRV in the air, crystals of the air's own gas fall near
you under the clouds, where the
gas condenses at the planet's cold. Every landable atmosphere is thinner than its gas' triple point (ammonia's 6 kPa,
methane's 12 kPa, and so on), so a gas that condenses makes crystals, never rain. Of the scans of two commanders (1845
planets, 2026-11-16) the ammonia worlds lie on their saturation curve (the air as dense as the gas can be at that
cold), the methane ones near it; the others mostly far from it at their surface, and edworld cannot tell their cold
from the render. So:

| kind (by its colour) | under a full cloud | in a clear sky |
|---|---|---|
| Ammonia | light snow (0.5) | none |
| Ammonia, its second colour | steady light snow (1) | a few glints (0.05), as diamond dust |
| Methane | light, denser snow (0.8) | none |
| any other | none | none |

The second colour of ammonia comes with a cold planet whose air is well past saturation: both of the two seen
(156 K and 154.5 K) had it, and none of the six from 164 to 173 K, one of them in the same system.

Where it snows is where the clouds above have their overcast: the weather of the clouds (a slow planet's deck over
the day side, a faster one's bands and patches) over the place you stand, as the clouds straight above have it (moved
by the wind and wound by the storms as they are), together with the kind's cover. Only then
on foot outdoors (`Status.json` Flags2: on foot, on a planet, outdoors), in a building of a settlement never; or in a
ship, a fighter or an SRV with an altitude in `Status.json`, out of supercruise and not docked (a port's pads may lie
in a hangar), up to 5 km over the planet's mean radius in a craft (on foot wherever the ground stands, a pad lies up to
6 km over it), so the snow is there as soon as the ship comes down into the air. The
crystals are specks of 1-3 mm from 1.5 to 30 m before you, one in some of the cells of 0.8 m held to the ground (at
most about one cell in 7 under a full cloud), each its own size and brightness, drawn soft, no smaller than half a pixel
and as bright as they cover of it, with a streak of one frame's way (against you as you fly, a cell's size at the most); one near enough to show its shape is a soft
hexagonal plate at its own turn. Ice is translucent: it gives back about 15% of the star's light, in the colour of
the kind's clouds, and flashes for a moment as it turns and a face catches the star (each its own beat, 1 to 5 times
a second, brighter towards the star). Further off their many make a grey haze over the way to the ground, as dense as
the snow - under a full cloud of a cold ammonia world as if one saw 5 km - that never hides more than half of what is
behind it. They fall as fast as the gravity and the air let: a small ice
crystal falls about 0.3 m/s in the Earth's air, and for a drag growing with the square of the speed its speed goes
with the square root of the gravity over the air's density, so in an ammonia world's thin air (about 1/600 of the
Earth's) some 25 times faster - 2.6 m/s at 0.13 g, a slow wind only leaning it - and in methane's (1/10) 0.23 m/s at
0.06 g, the wind carrying it. The gravity comes from `Status.json` on foot (in a craft the last one read on foot on that planet, else
0.1 g), the air's density from the kind's typical planet. They stay in the air as you turn, walk and fly (your way from
`Status.json`'s latitude, longitude and altitude, each fix timed when the game wrote it, carried on at its last speed
between the file's updates for up to 2 s and then held where that took it, a late fix's difference taken in over half a
second, so a fast flight does not jump; a new reference every 10 km, or when the altitude's reference changes, moves no
crystal; their fall and the wind's drift are summed in double precision, so they keep their millimetres after hours). The star
lights them, brighter as you look towards it, as ice glints; at night there are none to see. The ground and buildings
hide those behind them. `snow_gain` scales how many.

## Overrides (not physical)

Everything above follows the physics of the atmosphere's kind. These settings (W2 to W4, 2026-12-03/04) put weather there
by the player's choice instead; with their defaults nothing changes. They are drawn on whatever planet the clouds are
drawn for: the kind's planet, or with `clouds_by_kind` 0 (or no kind known) the planet the clouds are for, read the same
way (before W3 they vanished with `clouds_by_kind` 0).

**`storm`** (0..1, W4): the storm deck. The layer drawn - the kind's, or the clouds above on a planet whose kind is not
known - becomes a deck whatever the kind gives (`src/storm_deck.h`): its cover towards 1.5 in the shader's terms (its
edge is 0.62 - 0.3 cover, so 1.5 covers about 0.95 of the sky seen from under it; 0.95 left half of it open), its
opacity towards 0.95 and its density four times, its floor lowered to 1.75 km over the planet's mean radius where it
is higher, its top raised by a quarter of its thickness, the weather's clear regions closed (`clouds_weather`'s shift
taken out), and its underside darkened: the gain the clouds are seen with from under them times the star's light
through the deck, e times less every 8 km of its thickness and at least 0.12 of it, so the base is grey to dark, not a
white haze. Every value is a linear blend with `storm`; `0` changes nothing (byte for byte). Only the values the shader
gets change; the layer's own settings (`clouds_cover`, `clouds_bottom`, ...) stay read at the start. The floor is over
the mean radius, not the ground under you: on high ground the deck is lower over you. A sulphur dioxide planet (a
thin haze by its kind: opacity 0.30, cover 0.45, its floor 9 km up) under `storm` 1 has a dark overcast from 1.75 km up.

**`precipitation`**: `0` physical (the snow above, byte for byte as before), `1` nothing falls, `2` snow and `3` rain
on any planet whose kind is known. Rain cannot fall on these planets: every landable atmosphere lies below its gas'
triple point, so a gas that condenses makes crystals, never liquid. Rain here is a deliberate, labelled override.
Both overrides use the snow's machinery: the same cells, reach (1.5 to 30 m), gating (on foot outdoors or in a craft
in the air, under the clouds' overcast, none at night, none behind the ground) and haze. As much falls as the most
snow under a full cloud, times `precipitation_gain`, none in a clear sky. A kind that snows keeps its own air for the
fall speed; any other takes its typical planet's gas and cold at an assumed 0.1 atm. Rain is drawn as thin translucent
streaks along each drop's way against you, as long as that way over 0.04 s (a cell at the most), 1 to 3 mm across, lit
by the star in the clouds' colour like the crystals but without their flash. A drop falls about 6.5 m/s in the Earth's
air and, as the snow, with the square root of the gravity over the air's density, held to 1..40 m/s.

Since W4 rain is drawn apart from the snow (`rain_along`; the snow's crystals are drawn as before): its streaks reach
150 m, are never narrower on the screen than 1.3 pixels of the target they are drawn in (a full width at half height of
1.5; at half size a half-size pixel) and at least 8 times as long as they are wide (a cell, 0.8 m, at the most), and are
as bright at any width (fainter with distance), so they show from a cockpit; their haze over the way is at most 0.2
(the snow's 0.5 read as fog). Every pixel looks at the same distances, so a streak is drawn whole. How much falls follows
the cover over you as before, which under the storm deck is the deck's: full rain under it on any kind. Under the
layer's floor, rain shafts: in cells of 4.5 km of the planet (blown with the low wind) one shaft in two, 0.5 to 1.1 km
across, from the floor to the ground, streaked and falling at 12 m/s, a grey darker than the deck (e times less of what
is behind every 600 m at a shaft's middle), up to 40 km away, before the clouds from under the floor and behind them
from over it.

W5 (rain that reads as rain): the streaks are cells of 1.6 x 1.6 x 4 m (fewer and farther apart near you than the
snow's 0.8 m cells), each streak at least 36 times as long as it is wide, whole inside its cell (no cut ends), along the
drop's way against you: vertical when you stand still, slanted by the wind and by your own way, and running out from the
middle of the view when you fly into the rain (the ray's nearest approach to the streak's line, not the point at the
drop's distance, which left a dot). They are a neutral grey-blue, not the clouds' tint, laid over what is behind by at
most 0.55: lighter than a dark ground, no brighter than a bright sky. They fade out from 40 m to 150 m, where the haze
(grey-blue too, as bright as before) and the shafts carry the rain on. At half size (the game's) they are at least 0.75
of a half-size pixel wide, which after the upscale is about 1.9 pixels wider than at full size. Measured by render_test
with the eye still: 21x as long as they are wide on the screen.

**`fog`** (0..1) and **`fog_height_m`** (10..5000, 300 by default): a ground fog on any planet whose kind is known,
thick at the ground (`1`: 1 km to see) and e times thinner each `fog_height_m` up, over the ground under you (on foot,
or `Status.json`'s altitude over the ground in a craft; else the planet's mean radius). It lies over the way to the
ground or the ship the scene's depth gives, so they fade with distance, in the colour of the kind's clouds and the
star's light, dark at night. It is drawn near the ground only, over the same heights where the clouds go from near to
far (`clouds_near_from` .. `clouds_near_to`), never from orbit.

**`lightning`** (0 none, 1 in storms only, 2 anywhere under thick cloud, 3 frequent) and **`lightning_gain`** (0..3):
flashes inside the clouds. They are scheduled on the CPU (`src/lightning.h`) from a hash of the planet's radius and a
0.25 s slot of the clouds' clock, so the same planet at the same time flashes the same way. The sources are each storm
of the planet (a flash somewhere in its inner half) and the sky about you (a flash within 40 km of the ground under
you); with `1` the flashes about you light only where your ray's middle is in a storm, and a planet without the kind's
storms (`clouds_by_kind` 0, `clouds_cyclones` 0, its day not read) has only those. A storm flashes about 6 times a
minute and the sky about you about 4 (at `3`: 20 and, since W4, 36, so that under a deck a flash is seen at least every
5 s). Each flash lasts 0.1 to 0.4 s: a first strike and one or two
re-strikes, each rising in 4 ms and dying e times in 35 ms. The four brightest live ones go to the shader. Each lights
the cloud about its point, a third of the way up the layer, falling off as a Gaussian of 0.8 times the layer's
thickness (held to 2..8 km, times the flash's own 0.7..1.3); the light is blue-white, its own (about the star's level in
the game's units, so as bright at night), and as strong as the cover your ray found in the clouds. It is worked out
once for the ray, where it comes nearest each flash in the layer, apart from the clouds' march, which stays as it
was. Since W4 by day the flash's light is at least 4 times the day-lit cloud's as it is seen from where you are (the
star's light, `clouds_light`, the gain from under or over the layer, the star's height over your ground); at night it
is as in W3. A flash within 30 km of the ground under you also lifts the whole deck for its moment, 0.3 of its light
(not a flash about you with `1`). Each flash's first strike draws a bolt: a thin, jagged line from the layer's floor to
the ground under the flash's place, jagged every 160 m with three branches fading along their length, at least a pixel
wide with a soft glow, six times the flash's light, from a hash of the flash (no geometry), hidden behind the ground or
a ship, in front of the clouds from under the floor and behind them from over it. No light falls on the ground or the
ships (the game's shaders are not touched), and there is no sound.

**`dust`** (0..1) and **`dust_tint`** (RRGGBB, a grey-tan `A8957A` by default): a dust storm, drawn the ground fog's way
(the way to the scene, the ground's sphere or 200 km, 8 pieces, near the ground only), three times as high as
`fog_height_m`, thicker (`1`: 500 m to see at the ground), its density in each piece noised by patches about 1.2 km
across (0.3 to 1.7 times the mean), blown about the planet's axis with the clouds' clock at the layer's low wind. It is
lit by the star in `dust_tint` and only darkens at night. With the fog it stands in front of it.

The weather menu's `Storm` preset sets the storm deck, rain, a fog of 0.3 and lightning in its storms; `Overcast` half
the storm deck; `Fog` a thick, low fog (0.7, 150 m); `Thunderstorm` the storm deck, rain, a fog of 0.1 (W4: the deck and
the rain, not fog), frequent lightning, storms and intensity 2; `Dust storm` dust 0.8 under thin clouds (intensity 0.5).
