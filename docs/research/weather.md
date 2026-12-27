# Planet weather and hazards (game build 25480438)

<!-- diataxis: reference -->

A planet's weather and hazards come from game data tied to the planet, not from the war. In a mission they run as a few component managers a mod can read, and their sky and particles go through the shading-variable setter that Orbital Thunderstorm already hooks.

Tags: **[code]** read from game.dll; **[data]** from HellForge's mappings or war data; **[web]** players' public knowledge; **[guess]** inference, to test. RVAs are game.dll unless marked exe. Only "How a storm comes" is played.

## Where a mission's weather comes from

| Source | What it holds | Tag |
|---|---|---|
| War info `planetInfos[].settingsHash` | One planet settings hash per planet (273 in HellForge's war data, all different) | [data] |
| Game settings tables | `generated_planet_data`, `generated_planet_types_settings`, `generated_environment_settings`, `generated_weather_settings`, `generated_weather_color_set_settings`, `generated_planet_override_settings` (`.dl_bin`, loaded by name at 0x10117B0 and nearby) | [code] |
| War status `planetActiveEffects` | War effects (subfactions, boosters, stratagems); no weather type among them | [data] |
| Community data (hd2json) | Per planet: `environmentals` (hazards) and `weather_effects` (rain, fog, heat, cold) | [web] |

- Hazards follow the biome almost exactly: in hd2json only one biome (`arctic_glacier_coldrocky`) has planets with and without a hazard [web].
- HellForge's docs say weather hazards are not war effects; the backend serves none [data].
- So the backend cannot switch a planet's weather. Swapping a planet's `settingsHash` would change the whole planet (biome, map), not just its weather [guess].
- A data patch of the settings tables (`generated_environment_settings`, `generated_planet_override_settings`) could change weather per planet before load. HellForge's data patches do not cover settings tables today [guess].

## What runs in a mission

Each kind is a component manager inside the component world, set up at 0x568400 and onwards; a global holds a pointer to each.

| Component | Capacity | Manager global (world offset) | What it is | Tag |
|---|---|---|---|---|
| `weather` | 1 | `[game+0x33268E0]` (+0x1B1EF8) | The mission's sky, particles and wind; count at +0xA4, records at +0xE8, 0x54 bytes each | [code] |
| `weather_control` | 1 | `[game+0x33267D8]` (+0x1B2EC0) | The storm running now ("How a storm comes") | [code] |
| `environmental_hazard` | 256 | `[game+0x33269F0]` (+0x1B3008) | Hazard emitters: abilities 1250 to 1252 (explosions 54, 129, 396; damage 299), geysers 1254 to 1256, hazard vents 1258 | [code] [data] |
| `environmental_effect_tag` | 4 | `[game+0x3326DF8]` | The HUD's lines for what is going on here | [code] |
| `moving_hazard` | 24 | `[game+0x3326AD8]` (+0x7C60F0) | Fire tornadoes: count at +0x10, entity map at +0x30 (cap +0x38, empty key +0x3C, multiplier +0x40), entities at +0x48 (8 bytes), records at +0x50 (64 bytes; a random timer at +0x3C) | [code] |
| `weathering` | 64 | `[game+0x3326A50]` (+0xEB5E10) | Surface weathering (wet, snow) on units | [guess] |
| `status_effect_volume` | 128 | world +0x7575AC (max) | Areas that apply a status | [code] |

- The entity maps use the same open hash as the director's managers (`docs/research/game-director.md`).
- The weather manager is updated each frame by 0x78DA30, called once from 0x5709D6 (the world update's helper at 0x5709A0, with `rcx = world + 0x1B1EF8`) [code].
- 0x78DA30 also reads a block at `[game+0x3326340] + 0x78AF7A0` (flag +0x10, bytes +0x1C and +0x1D, a 2D vector at +0x84) that overrides two of the weather's values when set. It may be a debug or mission override [guess].
- `rpc_set_moving_hazard_time_remaining` and `rpc_trigger_hazard` sync hazards from the host [data].

## Damage and statuses the hazards use

| Hazard | Damage types | Explosions | Statuses | Tag |
|---|---|---|---|---|
| Fire tornado | 493 TornadoSmall, 494 Tornado, 495 Tornado_Pull | 65, 78, 90, 141 | 57 TornadoStun | [data] |
| Meteor storm | 474 World_Meteor | 285 | | [data] |
| Volcanic, other emitters | 299 Environmental Hazard | 54, 129, 396 | | [data] |
| Weather | | | 50 Intense Heat, 51 Extreme Cold, 52 Tremor, 53 Sandstorm, 54 Blizzard, 55 Acid Storm, 56 Weather Insulated | [data] |

- `ApplyStatus` (0x699E40, mapped, hookable) refuses 53 to 55 on a Weather Insulated target [data].
- No call of `ApplyStatus` passes 50 to 55 as a constant; the weather statuses come from data, through a status volume or receiver [code] [guess].

## The sky, fog and particles

- The weather update sets its shading variables through `SetShadingVar` (0x100A720), the setter Orbital Thunderstorm hooks for its dark sky [code].
- It names them with the engine's name-to-id call (`[[game+0x3326308]+0xC0]+0x28`) [code].
- Variables seen: `weather_effect_amount`, `weather_effect_billboard_size`, `weather_effect_billboard_opacity`, `weather_effect_color.rgb`, `weather_effect_color.intensity`, `weather_effect_dustiness`, `distant_weather_effect0` and `1`, `distant_weather_effects_color.rgb` [code].
- Cloud variables nearby: `volumetric_cloud_weather_map0` and `1`, `volumetric_high_altitude_weather_map0` and `1`, `weather_map_lerp` (0xFE4F6C) [code].
- `weather_effect_amount` at 0 should hide rain, snow and sand. Raising it on a planet without a weather particle may show nothing [guess].

## Ways to replace the planet's weather

| Way | What it removes | Effort | Risk |
|---|---|---|---|
| Hold `weather_effect_amount` (and `distant_weather_*`) at 0 in the setter hook | Rain, snow and sand particles on your screen | Small: the hook exists | Low; visual and local |
| Drop statuses 50 to 55 in an `ApplyStatus` hook while the storm runs | Heat, cold, tremor, sandstorm, blizzard and acid effects on players | Small | Low; host and local hits only |
| Remove the `moving_hazard` entities at mission start (and new ones as they spawn) | Fire tornadoes | Medium: list from the manager, remove with `RemoveEntity` | Medium: a spawner may make new ones |
| Zero damage rows 474, 493 to 495 and 299 for the mission | Meteor, tornado and emitter damage; the visuals stay | Small: `hf->damage_row` | Low; restore at mission end |
| Take the weather's hazard off the planet's list before the mission | Storms | Small: played | Low |
| Patch the settings tables | Everything, per planet, before load | Large: needs HellForge support | Unknown |

The first four combined give the closest thing to "the storm replaces the weather" without touching game data.

## How a storm comes

Read from game.dll and the loaded tables, and played on 2026-12-22 with Thunderstorm Weather 0.2.0 [code] [data] [played].

| Step | Where | What |
|---|---|---|
| 1. The planet lists its hazards | planet record +0x2C0 (resources), +0x2C8 (count) | The mission's loader loads each one's package (0xABBA0A); the host's mission spawns each (0xAD0047) |
| 2. A hazard waits | `environmental_hazard` record (table pointer [entity data + 0xF124F0], 58 slots, 0x38 bytes) | A random wait between +0x04 and +0x0C seconds, then the entity at +0x10 is spawned. The wait stands still while that entity lives |
| 3. A storm runs | `weather_control` record (+0xF126D0, 18 slots, 0x28 bytes) | Five times in seconds: coming, building, full, clearing, gone. +0x14: how far into the building it counts as on. +0x1C: the sky it turns to |
| 4. The sky turns | the planet's list of skies, built at 0x100FD20 | Up to 32 skies of 0x30 bytes. One marked as an event's (+0x28) is never in the day's turn; the storm blends to the one with its name |
| 5. The line shows | `environmental_effect_tag` record (+0xF129F0, 66 slots, 12 bytes) | The alert's kind (+0), a radius (+4, -1 everywhere). The HUD's alert kinds are 0x18-byte rows at 0x21C95A0, a text id first |

- The planets: [[[game + 0x3326340] + 0xAE288] + 0x2D0], pointers at +0x18, the count at +0xB0 (438).
- The weather rows: [[game + 0x3326340] + 0x78B1E50], pointers at +0x820, the count at +0x84C (210). A sky names two: by day and by night.
- A weather row holds its particles at +0x1C8 {pointer, count}, 0x50 bytes each, the resource at +0x30.
- The running storm: `[game + 0x33267D8]`, descriptor +0x38, on +0x44, progress +0x48, part +0x50.
- **There is room for one storm.** The game stops itself on a second.

| Storm | Entity | Coming, building, full, clearing (s) | Wait (s) |
|---|---|---|---|
| Sandstorm | `D7B60E973B295882` | 30, 30, 95, 15 | 330 to 1200 |
| Blizzard | `F4226B0EB28E94FB` | 30, 30, 155, 15 | 240 to 1080 |
| Acid storm | `EAF660CC1C611C46` | 30, 30, 90, 30 | 75 to 690 |
| Fire tornadoes | `2DF751DCA50B96EA` | 25, 35, 190, 120 | 200 to 720 |
| Dust devils | `0AD48CA95A35E86F` | 25, 35, 150, 60 | 90 to 780 |
| Ion storm | `55FF5142981119AD` | 15, 15, 30, 15 | 255 to 960 |
| Illuminate ritual storms (3) | `826643D4EAF3B508`, `D365C43981469A26`, `1A5ED54B8DD6191D` | 1, 1, 9999, 15 | brought by the weather tower |

### A storm of a mod's own

- The hazard, weather and tag tables are full and HellForge cannot grow them. An entity's row holds a record *number*; one that points past the table, into memory of the mod's own higher up, is read like any other.
- A hazard's `LoadoutPackageComponentData` names one package. A second hazard that never fires loads a second one.
- The game has a thunderstorm sky it uses in the day's turn only: weather rows `BD4EB2B24E9080C6` (day) and `64DC87D1659467D8` (night), in package `815C335A24F7AB0F`. It is dry; Super Earth's heavy rain has the rain (`D3F87A523B9DC055`, package `5D908A550EA62C69`).

## What a probe must test

1. At mission start, log each manager's count: `weather` (+0xA4), `weather_control` state (+0x50), `environmental_hazard`, `environmental_effect_tag`, `moving_hazard` (+0x10), with the entities and their resources.
2. Log the `weather_*` shading variables' values each second from the setter hook, on a rain, a sandstorm and a blizzard planet.
3. Count `ApplyStatus` calls by type 50 to 57 per minute, and who receives them.
4. With a key: set `weather_effect_amount` to 0 and to 1, and see what changes on screen.
5. With a key: remove the fire tornado entities, and see whether new ones come.
6. With a key: drop statuses 50 to 55, and see whether the blizzard slow and sandstorm stop.

## Risks

- Hazards are host-run and synced by RPC. Removing a tornado on the host should remove it for everyone; a joiner cannot do it [guess].
- Visual changes in the setter are per machine. Each player needs the mod to see them.
- Removing an entity the hazard system still points at may crash. Remove through the game's `RemoveEntity` only, and only entities the manager lists.
- Statuses dropped on the host do not reach a joiner's own Helldiver, which their machine owns [guess].
