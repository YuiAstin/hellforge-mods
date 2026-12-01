# Moon planets: how the game tells a moon from a planet (for a low-gravity-on-moons mod)

Target: game build 25480438, HellForge with SDK headers as installed on 2026-12-01. All RVAs are game.dll. Date:
2026-12-01. Static research only: a memory dump of game.dll (module layout, so file offset = RVA; kept private, not in
this repo), HellForge's SDK headers/docs and CLI, the war JSON HellForge serves, and the game's `data/game/*.dl_bin`
names. Nothing was run in game.

Labels: **VERIFIED (code)** = read in the dump's instructions or data. **VERIFIED (data)** = read in a data file.
**GUESSED** = inferred, needs the probe in section 6.

Short answer: there is **no "moon" flag** anywhere. "Moon" is a **planet type** (biome):
`planet_desert_sandy_moon`. The game keys planet types by `murmur64(name) >> 32`, which for the moon type is
**`0xE3D157D7`**. In a mission the planet's entry is reachable from `Game->level` and holds a type key at `+0x2D0`
that the game itself uses to pick the biome's audio state. The galactic map has no moon hierarchy (no parent planet,
no orbit). No per-planet gravity exists; gravity is the one vector at `game+0x328CC60`.

For all 35 types, their player-facing biomes and the planets on each, see [planet-biomes.md](planet-biomes.md).

---

## 1. Where "moon" lives in data

- **War / galaxy JSON (VERIFIED, data).** `live-war.json` and `hellforge-war/war.hf-mod.com-*.json` (war 801):
  `planetInfos[]` = `index, settingsHash (u32), planetNameId32, planetBiomeId32, position, waypoints, sector,
  maxHealth, disabled, initialOwner`. `planetBiomeId32` is **0 for all 273 planets** and `planetNameId32` is 0 or one
  shared value, so the war data carries no biome and no moon / satellite / parent field. `settingsHash` is unique per
  planet (273 distinct) and points at the planet's settings in the game data.
- **Planet types in game.dll (VERIFIED, code).** A table of 35 type names sits at `0x223E040..0x223E440`:
  `planet_desert_sandy_base`, `..._sandy_spiky`, **`planet_desert_sandy_moon` (0x223E080)**, `..._sandy_acid`,
  `..._sandy_mineral`, `..._sandy_klen_dahth_2`, `..._oasis_base/bleak`, `..._magma_base`,
  `planet_arctic_glacier_base/coldrocky`, `planet_forest_{coniferous,deciduous,moor,primordial,swamp,rift}_*`,
  `planet_bug_hiveworld`, `planet_arctic_cyberstan`, `planet_homeworld_superearth`, `planet_tutorial(_02)`,
  `planet_forest_primordial_base_bug`, `planet_tien_kwan`, `planet_generation_testing`. There is one moon type only.
- **How the game keys them (VERIFIED, code).** About 19 static initializers (one per source file: `0x115F0`, `0x5440`
  area, `0x176E3`, ... `0xB36C3`) hash each name with MurmurHash64A (seed 0, the same one as everywhere else in the
  game) and store the **upper 32 bits** in a dword table, e.g. `0x3289740..0x32897C8` (moon at `0x3289748`). The dump
  holds the computed values: moon = **`0xE3D157D7`**, sandy_base = `0x2B4BB55E`, sandy_spiky = `0x0C3D19BB`,
  sandy_acid = `0xF2529F73`, superearth = `0x69E83FF3`, swamp_base = `0x02C6558D` (the rest: run `mm64(name) >> 32`).
- **No hard-coded moon logic (VERIFIED, code).** None of the 19 copies of the moon hash has a code reader (the only
  "hit", `0xE809FF`, is a false match in an unrelated copy loop), and `0xE3D157D7` never appears as an immediate. So
  game.dll does nothing special on moons in C++; moon-ness is data only.
- **The planet settings resources (VERIFIED, data, but unreadable).** `game/data/game/` has
  `generated_planet_data.dl_bin` (492 KB, about 1.8 KB per planet for ~273 planets), `generated_planet_types_settings.dl_bin`
  (17 KB, ~490 B per type for 35 types), `generated_planet_override_settings.dl_bin`, `generated_planet_region_settings.dl_bin`,
  `generated_planet_territory_graphs.dl_bin`, `generated_environment_settings.dl_bin`. All are encrypted / packed on
  disk (no plain strings, none of the war `settingsHash`es or type hashes found), so their fields could not be read
  offline. game.dll loads `generated_planet_types_settings.dl_bin` at `0x10112FF`.
- **Which planets are moons, offline (VERIFIED, data; community labels).** HellForge.Core.dll embeds a planet table
  ("names and biomes from the community data at github.com/helldivers-2/json", made by HellForge's ExportPlanets.py).
  Its biome `sandy_moon` (= the game's `planet_desert_sandy_moon`) is on **12 planets**:

  | index | name | sector | war settingsHash |
  |---|---|---|---|
  | 3 | Widow's Harbor | Altus | 0xA4FD7487 |
  | 66 | Curia | Marspira | 0x6858236E |
  | 76 | Terrek | Orion | 0x364679ED |
  | 86 | Rasp | Gallux | 0x9AE976D3 |
  | 109 | Dolph | Nanos | 0x7F131D8F |
  | 125 | Fenrir III | Umlaut | 0xAB62A3F7 |
  | 161 | Claorell | Tanis | 0x42257A4A |
  | 195 | Maia | Severin | 0x43251093 |
  | 224 | RD-4 | Rigel | 0xDA1E66FE |
  | 232 | Sirius | Xi Tauri | 0x01E6CFAB |
  | 252 | Zosma | Gellert | 0x8CAE493C |
  | 255 | Euphoria III | Hawking | 0xE30AC618 |

  Caveat (GUESSED): these are the community's labels, not read from the game. The game has a planet-specific type
  `planet_desert_sandy_klen_dahth_2` that the community lists as `sandy_base`, so a label can differ from the real type.
  The runtime check in section 5 is authoritative; the table is a fallback / cross-check.
- **HellForge SDK.** No SDK global, component or API field exposes the current planet or biome. The only planet field
  is `HfBrowseLobby.planet` (other lobbies in the browser). HellForge's backend knows the planet (session
  `backend/mission-bodies/*-Operation_Mission_Start.json` has `planetIndex`, and `backend/hellforge-war.log` logs
  "Mission start reported (planet 171, difficulty 8).") but does not hand it to mods.

## 2. Where it lives at runtime

**The path the game itself uses (VERIFIED, code):**

```
Game  = *(game + 0x3326340)            // HfGame, hf_global_Game()
lg    = Game + 0xAE288 -> ptr          // HfGame.level, the mission's level (lg+0xF9 = difficulty)
key   = *(u32*)(lg + 0xFC)             // the planet's key (meaning GUESSED, see below)
S     = *(lg + 0x2D0)                  // planet settings database (S+0x68 = generation settings, per HellForge docs)
  planets:  count u32 S+0xB0, keys u32[] at *(S+0x20), entries ptr[] at *(S+0x18)
            P = entries[i] where keys[i] == key, else entries[0]
  P+0x08  u32  "planet_hash" (the telemetry line writes it)
  P+0x2D0 u32  the planet's TYPE key
  types:    count u32 S+0xB8, records ptr[] at *(S+0x30); record+0 u32 = type key,
            record+0x28 = the Wwise "ENVIRONMENT_Planet_Biome" state value
```

- `0xAD9550` (a one-shot per level, flag at `[rsi+8]`): takes `lg = Game+0xAE288`, looks up P by `lg+0xFC` exactly as
  above (`0xAD95C4..0xAD960F`), then looks up `P+0x2D0` in the type list (`0xAD9613..0xAD9640`) and calls the Wwise
  API's set-state (`[[0x3326318]+0x90]`) with the name `ENVIRONMENT_Planet_Biome` (`0x2255060`) and `record+0x28`.
  So **`P+0x2D0` is the key of the planet's biome type**.
- `0x13468F0` (mission telemetry, called from `0xACE9C5`): the same lookup from `[game+0x3326340]+0xAE288`
  (`0x1346959..0x13469BA`), writing `P+8` as `"planet_hash"`.
- **GUESSED:** `P+0x2D0` holds the type hash `0xE3D157D7` on a moon (it is a u32 key matched against the type list,
  and the game's type identifiers are exactly these hashes). `lg+0xFC` is the planet's war `settingsHash` (u32 keys
  searched linearly rather than indexed, and the war JSON references planet settings by that hash); it might instead
  be the planet index. `P+8` is probably the same settingsHash. The probe settles all three.
- While on the ship the same path exists (lg is the ship level); with a key that is not found the game falls back to
  entry 0, so only trust it after `HF_ON_MISSION_START`.
- Other things seen, not needed: global `game+0x347CEE8` (war table / mission board): `+0x17A2A0` the chosen mission
  slot (< 110), `+0xF7280 + slot * 0x5C` the slot records; the war table's planet index is `[rcx+0x2788]` in
  `GenerateCampaignPlanetMissions 0x11E3C10`. Audio RTPCs named `planet_id` / `planet_type` are registered at
  `0xACF0E8` / `0xACF107`.

## 3. The galactic map and moons

- The map draws planets from `planetInfos` (position, sector, waypoints = supply lines) plus a per-planet preview
  picture and hologram material (HellForge's table lists their resource hashes). There is **no parent / orbit field**
  in the war data, and nothing in game.dll groups planets into planet + moons (VERIFIED for data; GUESSED for the map
  code, which was not traced). "Moon" on the map is just how a `sandy_moon` planet's hologram looks.
- So no map-side flag exists to carry into a mission. The mission-side type key (section 2) is the same information.
- `ENVIRONMENT_CelestialBody` (`0x2264488`) sits among planet-effect names (`Planet_BlackHole`, `Planet_Storm_Illuminate`,
  `Planet_Destroyed`, ...) used at `0x111D1B9..0x111D6C9`; it reads as an audio/effect state, not a moon flag (GUESSED).

## 4. Gravity and physics per planet

- **No per-planet gravity (VERIFIED, code, as far as searched).** Nothing reads the type hashes, and no gravity-like
  string is near the planet code. The motion gravity is still the one vector **`game+0x328CC60` = (0, 0, -9.82)**,
  read only at `0x59D6B7..0x59D7F3` (motion update `0x59CED0`, see flight-research `flight.md`).
- **Correction to flight.md:** `0x328CC60` is in the **writable .data section** (`0x263C000`, characteristics
  `0xC0000040`), not .rdata, and nothing writes it after load. A mod can write `+0x328CC68` (the z float) at mission
  start and restore it at mission end, without a page-protection change (GUESSED until tried: WinLicense might
  re-protect pages, so the probe should test the write).
- Other gravity constants (VERIFIED, code), which a lower-gravity mod would not change by writing `0x328CC68`:
  - `9.82` at `0x23C754C` (.rdata): divided by in the same motion update at `0x59D9D2`, and read by the fake gravity
    at `0x8D8AB0` (probably the fake gravity motion system: its component name is used at `0x8DA04D`), and at
    `0x13AAE58` / `0x13AB04D` (projectile code area, GUESSED).
  - `-9.82` at `0x23C8128`: `0x13B1383`, `0x13B18E5`, `0x13B1BF7` (projectile / ballistics area).
  - `-9.81` at `0x23C8124`: stored into a world settings struct at `0xAB1995` (`+0x510`) during world setup (near
    `CreateWorld 0xAB8B70`): probably the engine physics world's gravity for ragdolls / debris (GUESSED).
  - other `9.82`s at `0x2145FCC` (`0x145FC7`), `0x213B504` (`0x1AAFB27`), `0x211D364` (`0x20D1A47`) not traced.
  - Projectiles have their own per-row `ProjectileSettings.gravity` (`+0x2C`, SDK `HfProjectileSettings`).
- Moon planets differ in data only in their type settings (atmosphere / shading / audio). `planet_atmosphere_enabled`
  and similar names exist as shading parameters (`0x225E700`), so moons may render without atmosphere; nothing
  physics-related was found (GUESSED; the type settings file is encrypted).

## 5. Recommended detection

1. **Primary: the type key the game uses (read-only, least risk).** On `HF_ON_MISSION_START` (and again a second or two
   later, in case the level finishes setting up after the state change), walk section 2's path with every pointer and
   count null-checked; moon = `*(u32*)(P + 0x2D0) == 0xE3D157D7`. Uses only addresses the game reads the same way in
   two places, writes nothing, and covers every moon planet, including any the community list mislabels.
2. **Cross-check / fallback: the planet key.** If the probe shows `lg+0xFC` is the war `settingsHash`, also accept a
   hit in the 12-entry table above (or map it to the index with the war JSON). Only needed if `P+0x2D0` turns out not
   to be the type hash.
3. **Do not** rely on the map, `planetBiomeId32`, or the HellForge lobby planet field.
4. Longer term, ask HellForge for an SDK field with the mission's planet index (its backend already gets it at
   `Operation_Mission_Start`).

Applying the low gravity: write `*(float*)(game+0x328CC68) = -9.82 * k` on a moon at mission start, restore `-9.82`
on `HF_ON_MISSION_END` (and at mod unload). This changes every entity's motion gravity, enemies too. Each machine
simulates its own motion, so in co-op every player needs the mod (GUESSED).

## 6. Probe plan (what to log)

A small C probe, no writes except the optional gravity test, on `HF_ON_MISSION_START` and 3 s later:

- `Game`, `lg`, `lg+0xF9` (difficulty), `lg+0xFC` (hex and decimal), `S`.
- `S+0xB0` (planet count; expect about 273) and `S+0xB8` (type count; expect about 35).
- Found index i (or "fallback to 0"), `P`, `P+0x08`, `P+0x2D0`.
- The type record matched (`S+0x30` list, key at `+0`) and its `+0x28` raw value (and the string at it, if it looks
  like a pointer to text).
- Once per session: every type record's key from `S+0x30`, to compare with the 35 hashes in section 1 (if they match,
  `P+0x2D0` is proven to be the type hash).
- The gravity vector at `game+0x328CC60`.
- Optional: write `-4.0` to `game+0x328CC68` behind a hotkey (not F5 / F8), jump / fall, and log the value back.

Missions to run: **Fenrir III (125)** and **Widow's Harbor (3)** (moons), **Gacrux (171)** (swamp), plus one on the
ship. Compare with `logs/sessions/<id>/backend/hellforge-war.log` ("Mission start reported (planet N ...)").
Expected: `P+0x2D0 = 0xE3D157D7` on both moons and a different known type hash on Gacrux (`0x02C6558D` if the
community's swamp_base is right); `lg+0xFC = 0xAB62A3F7` on Fenrir III if the key is the settingsHash, or `125` if it
is the index.
