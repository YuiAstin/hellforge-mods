# Night battles: turning off the sun, moon and sky light (research, 2026-12-01)

Goal: a mission where the only light comes from the players' weapon flashlights, flares, fire, explosions and muzzle
flashes. ReShade adds the night-vision or thermal look on top. This note covers how a mod can turn the sun, moon and
sky light off or down to almost nothing, and whether a shadow dome would work as a fallback.

Static analysis only, nothing played yet. Sources:
- the game.dll memory dump (build 25480438, file offset = RVA);
- HellForge's SDK headers and docs (`app/sdk`);
- HD2Runtime's runtime and docs;
- the installed game data, read only.

Addresses are **game.dll RVAs** unless marked **exe**. The helldivers2.exe image was not dumped for this work. The
copy on disk is packed, so `strings` finds no Lua binding names in it. Exe facts below come from HellForge's SDK,
whose authors read the exe bindings.

Tags: **VERIFIED** means read from code or data. **GUESSED** means inferred and not checked.

## Short answer

- **Helldivers 2 has no data knob for night.** The time of day is computed every frame from the planet's rotation
  against the sun. **VERIFIED** for the data flow; what the inputs mean is **GUESSED**.
- **The sun and the moon are one directional light.** It lives on a `core/units/light_source` unit. game.dll finds
  that unit in the level, or spawns it, and keeps its handle. Every frame, the sky update sets that light's colour and
  intensity (intensity is always 1.0). It also writes about 60 shading-environment variables: the sun's colour and
  direction, ambient tints, fog, atmosphere and stars. **VERIFIED**
- **All of those shading variables pass through one game.dll function, `0x100A720`** (SetShadingVar here). The sky
  update (`0x10185F0`) and the atmosphere, fog and ambient update (`0xFE0F10`) both call it once per variable. A C mod
  that hooks it can replace any variable, picked by its name hash, with zero. **VERIFIED** for the chokepoint; the
  visual result is untested.
- **Recommended:** a HellForge C mod that does two things each frame:
  1. turns the sun/moon light off with `LightSetEnabled(light, 0)`, an exe function in HellForge's SDK;
  2. hooks `0x100A720` to zero the sun, atmosphere and ambient terms, so the sky, fog and indirect light go dark too.

  Weapon flashlights, flares, fire and explosions are separate local lights and stay on. Confidence it gives "dark
  except local lights": **medium**. The open risks are auto-exposure and the ambient cubemap; the probe checks both.
- **The dome is not worth building.** It could only block the direct sun, and only out to the sun's shadow distance.
  It would not touch sky or ambient light. The light can be switched off directly anyway.
- **Lua route: unknown.** HD2Runtime has never used `stingray.ShadingEnvironment`, and game.dll keeps the mission's
  shading environment to itself. HellForge's notes show that `Unit.light`, `Light.set_color` and `Light.set_enabled`
  exist in HD2's Lua. So a Lua mod could switch the light off if it can find the sun's unit. Everything else needs C.

## 1. Time of day

**Where it comes from (VERIFIED, code):**
- A job (`0xAB02D0`, started from `0xAB039B`) calls the sky compute function `0x1023D70`. Its second argument is a
  0x60-byte state inside the job record (`job+8`). The function reads a quaternion-like rotation at `+0x0C` / `+0x1C`
  and a position at `+0x30`.
- `0x1023D70` calls `0x1017EF0`, which turns that rotation and position into the **time of day, in minutes
  (0..1440)**. The result is stored at `P+0x1238`, where `P = Game + 0x78AD430` and `Game = *(game.dll+0x3326340)`.
  So the time of day is at **`Game+0x78AE668`**.
  - The mission telemetry reads it as `"time_of_day"` (`0x1345940`, cast to int).
  - The audio RTPC `day_night_cycle` gets `Game+0x78AE668 / 1440` (`0xACC241`).
- Next, `0x1013880` (called at `0x1027455`) works out the light amounts from it:
  - `P+0x118C` **night_amount** (`Game+0x78AE5BC`);
  - `P+0x1188` sunset_amount;
  - `P+0x1190` sun_eclipsed_amount;
  - `P+0x1244` time_of_day_blend_lightsource, which blends the light between sun and moon.
- The same pass copies the sun's colour from the sky settings (`P+0x1084`) into `P+0x11BC`, the value later sent as
  `sun_light_color.rgb` (`0x10273D5`).

**So:** the time of day is an output, recomputed from the planet's rotation every frame. Writing `Game+0x78AE668`
does nothing lasting.

**Ways to force real night:**
- **Hook `0x1023D70`** (GUESSED, untested). Copy its 0x60-byte state, rotate the rotation input by 180 degrees about
  the planet's axis, and call the original with the copy. That would give the game's own night: moon light, stars and
  `night_amount = 1`. It needs a probe first, to learn which fields are the rotation.
- **Hook `0x1013880` afterwards and write `night_amount = 1`.** This changes what gameplay sees but not the picture.
  - About 15 gameplay functions read `Game+0x78AE5BC`, for example `0x3F7170`, `0x404460`, `0x4117A0`, `0x60D770`
    and `0x835730`.
  - `0x4B9F60` is an "is it night" test: `night_amount > 0.5`. **VERIFIED** for the reads; what they do is GUESSED.
    It could be enemy perception, flashlight auto mode or ambient sounds.
  - Worth a look later if night should also change gameplay.

**Things that do not work, or are not there:**
- **No data route.** `generated_environment_settings.dl_bin`, `generated_sky_settings.dl_bin` and
  `generated_weather_settings.dl_bin` are loaded by game.dll (`0x1010DF0`, `0x10117B0`). They are packed, as
  moon-planets.md found for the planet settings.
- **The debug override is dead code.** The game has a debug time-of-day override:
  - the RPC `rpc_sync_debug_time_of_day` (`0x3B9DCDA9`) carries 6 floats and 2 ints;
  - its sender is at `0xBE3990`;
  - a shading variable `time_of_day_overrides_enabled` is set to 1.0 at level start (`0xAC6BBC`, `0xADA302`).

  But nothing calls the sender in the release build. **VERIFIED**: no direct callers or pointers.
- **`midnight_mode` is an audio setting.** It sits in the game's settings list next to `vsync`, so it has nothing to
  do with lighting.

## 2. The sun/moon light and the sky light at run time

### 2a. The light unit (VERIFIED, code)

**Finding the sun.** `0x10280D0` (FindOrSpawnSunLight; called from `0xAC1239`, `0xAC1510`, `0xF6A2F6`, `0xF6A9EA`,
`0x1297BAE`) does this:
1. It walks the level's units (EngineApi `+0x50` Level table: `+0x40` count, `+0x30` unit by index) and looks for one
   whose resource is `core/units/light_source`.
2. Of that unit's lights (Unit table `+0x580` num_lights, `+0x590` Unit.light), it takes the one that passes two
   predicates (`+0x5B0`, `+0x5A8`). Most likely these mean "is directional" and "casts shadows" (GUESSED).
3. If the level has no such unit, it spawns `core/units/light_source` in the world it was given (EngineApi `+0x08`
   World table `+0x08`). It then calls `+0x5B8(light)` and `+0x5C0(light, 1)` on each light.

It returns the unit handle. The caller passes the handle to `0x1014070` (the sky's level setup, which also sets
`shadow_max_distance`) and stores it.

**Every frame,** the sky update `0x10193C0` (called from the game state update `0xACD78D`) does this:
- `light = Unit.light([R+0xA0], 0)`, where `R = Game+0x78AE8E0`. So the sun's unit handle is at **`Game+0x78AE980`**.
- If `+0x5B0(light)` is true:
  - `+0x5C8(light, &S[0x2628])`: the colour (3 floats), where `S = Game+0x78ABFB8`;
  - `+0x5D8(light, 1.0)`: the intensity.

  These are probably Light.set_color and Light.set_intensity (GUESSED), and both end in HellForge's `LightSync`.

**What HellForge's SDK gives for the light (exe):**
- `LightSetEnabled` (exe `0x50BE10`, `hf_fn_LightSetEnabled`) turns a light on or off and tells the renderer.
- `LightSync` (exe `0x50BF90`) pushes a light's fields to the renderer.
- The light's fields: `+0x20` rgb, `+0x2C` intensity, `+0x60` flags (bit 1 = disabled).

**One light for sun and moon (GUESSED).** Only one light-source unit is looked for, and the variable
`time_of_day_blend_lightsource` blends sun into moon. So the moon is most likely this same light, recoloured.

### 2b. Shading-environment variables (VERIFIED, code)

**SetShadingVar** is `0x100A720`. It starts with `48 81 EC 88 00 00 00 48 8B 05`.

```c
void SetShadingVar(void* env_owner, const float value[4], uint32_t count /* 1 or 3 */,
                   uint64_t handle /* owner+0x50 */, uint32_t name_id, void* world /* owner+0x318 */);
```

- It picks the shading environment at `owner+0xDC8`, or `+0xDD0` when the world differs. It then calls the engine
  setter whose pointer is at `owner+0xDE8`. Scalars are sent as variant type 2, vectors as type 4.
- `name_id` comes from `[[game.dll+0x3326308]+0xC0]+0x28(name)`, the engine's name-to-id function. A hook can call it
  once at start-up for each name it wants to match. GUESSED: the id is MurmurHash64A of the name, upper 32 bits, as
  for the planet types.
- The owner object is read from `R+0x90`. The level-start writes go to `Game+0x78B1010` (fields at `+0x78B1060`,
  `+0x78B1DD8` and `+0x78B1DF8`). So the owner is most likely that object (GUESSED that the two are the same).
- It has more than 15 direct callers. Two of them run every frame and matter here.

**`0x10185F0`, the sky's light terms** (from `0x10193C0`, values from `P`):
- `sun_light_color.rgb`: from `P+0x11BC`;
- `sun_light_color.intensity`: always 1.0;
- `sun_eclipsed_amount`, `sun_light_direction`, `flare_light_direction`;
- `space_sun_light_color.rgb` / `.intensity`;
- `fake_space_light_color.rgb` / `.intensity` / `_direction`;
- `atmosphere_light_color.rgb` / `.intensity` / `_direction`;
- `high_altitude_atmosphere_light_color.rgb` / `.intensity`;
- `sun_angular_size`, `lightsource_angular_size`;
- `sunset_amount`, `night_amount`, `time_of_day_blend_lightsource`;
- `fog_ambient_during_transition_color_boost.rgb` / `.intensity`;
- `star_intensity`.

**`0xFE0F10`, atmosphere, fog and ambient** (from `0xACD75F`, every frame):
- `ambient_diffuse_tint.rgb` / `.intensity`;
- `ambient_diffuse_ground_bounce_tint.rgb` / `.intensity`;
- `fog_ambient_tint.rgb` / `.intensity`;
- `fog_ambient_ground_bounce_tint.rgb` / `.intensity`;
- `fog_light_ambient_intensity`, `fog_sun_intensity`, `fog_light_pollution.rgb` / `.intensity`;
- `atmosphere_minimum_light`, `atmosphere_saturation`, `skybox_effect_intensity`;
- `rayleigh_beta`, `mie_beta`, `rayleigh_tint_hax`, `mie_tint_hax`, `mie_height`, `sky_phase_g`;
- `fog_density`, `fog_forwardscatter_phase`, `fog_backscatter_phase`, `fog_backscatter_lerp`;
- `cloud_color.rgb`, `cloud_beer`, `cloud_density_multiplier`, `cloud_coverage`, `high_alt_cloud_coverage`,
  `cloud_start_height`;
- `exposure_center_size`;
- `glow_up_fog_intensity_multiplier`, `glow_up_light_intensity_multiplier`, `glow_up_average_intensity_multiplier`.

**At level start** (`0xAC6600..`, `0xADA2D0..`): `light_falloff_end_target_exposure_offset`,
`time_of_day_overrides_enabled = 1`, `use_static_last_slice` and `static_slice_half_size`.

**Not set by game.dll.** Auto-exposure limits, and the base intensity of the ambient cubemap or IBL, are not in this
list. They come from the shading-environment resource:
- the game data has 2 `shading_environment` resources and 582 `shading_environment_mapping` resources;
- their variable names are stored as hashes, so they cannot be read offline.

Ambient light looks like it comes from a sky cubemap the game renders itself (`cubemap_frame_history_invalidation`,
`space_probe_rendering`, `cubemap_space_motion_mat*`) multiplied by `ambient_diffuse_tint`. If so, a dark sky also
darkens the ambient light. GUESSED.

### 2c. The knobs for "pitch dark except local lights" (GUESSED until probed)

Set these to zero:
- **Direct light:** `LightSetEnabled(sun, 0)`. As a backup, zero the light's colour or intensity after the game writes
  them (hook exe `LightSync`, or write `+0x2C = 0` before it runs).
- **Sky and fog:**
  - `sun_light_color.rgb` and `.intensity`;
  - `atmosphere_light_color.intensity`;
  - `high_altitude_atmosphere_light_color.intensity`;
  - `space_sun_light_color.intensity`;
  - `fake_space_light_color.intensity`;
  - `fog_sun_intensity`;
  - `atmosphere_minimum_light`, which is a floor on the light;
  - `fog_light_pollution.intensity`;
  - `skybox_effect_intensity`;
  - `star_intensity`. Maybe keep this one low rather than zero, so there is a starry sky.
- **Ambient:**
  - `ambient_diffuse_tint.intensity`;
  - `ambient_diffuse_ground_bounce_tint.intensity`;
  - `fog_ambient_tint.intensity`;
  - `fog_ambient_ground_bounce_tint.intensity`;
  - `fog_light_ambient_intensity`;
  - `fog_ambient_during_transition_color_boost.intensity`.
- **Leave alone:** the `glow_up_*` multipliers. They probably scale how local lights glow in the fog, which helps the
  look.
- **Exposure: unknown.** If the image brightens back up after a second, it is eye adaptation, and the variable is not
  named in game.dll. Two fallbacks:
  1. keep a little ambient, around 0.02, and let ReShade crush the blacks;
  2. find the exposure variable by logging every `name_id` that passes through the engine setter at `owner+0xDE8`,
     then zeroing unknown ids one at a time.

**Timing.** Both writers run every frame from the game state update, so the hook wins every frame without fighting
anything. The mod is purely local rendering: each co-op player who wants the dark needs the mod, and nothing goes over
the network.

## 3. Local lights still work (mostly VERIFIED)

These are separate from the sun:
- **Weapon flashlights:** `WeaponFlashlightComponent` (`"weapon_flashlight"`, capacity 64), plus
  `rpc_set_weapon_flashlight_mode`, whose mode is 0..3.
- **Effect lights:** a `"dynamic_light"` component (capacity 128) and `"glow_up_light"` (capacity 128).
- **Shadows from local lights:** render settings `deferred_local_lights_cast_shadows`,
  `forward_local_lights_cast_shadows` and `local_lights_shadow_atlas_size`.
- **Game-set light intensity:** `rpc_set_light_intensity`.
- **Flares:** the Orbital Illumination Flare exists (`HF_STRATAGEM_ORBITAL_ILLUMINATION_FLARE`).

Muzzle flash, explosion and fire lights are lights inside particle effects or unit lights (GUESSED from Stingray
practice). None of them goes through the sky code above, so turning the sun off does not touch them. Not verified:
whether the flashlight's "auto" mode keys off `night_amount`. If it does, forcing `night_amount` (section 1) would make
auto flashlights turn on.

## 4. The dome fallback (not recommended)

**Spawning it would work.**
- `hf_fn_WorldSpawnUnit` spawns any loaded unit, as W's Jack in the Box does in `mods/w/src/w.c` `ModelSpawn`.
- HellForge model units built from a `.glb` can have shadow-caster nodes (`body_shadow`; see `modding/models.md`,
  "Meshes, LODs and shadows").
- A shadow-only hemisphere would be invisible and would shadow the direct sun on everything under it.

**It would not do the job:**
- It cannot block ambient or sky light. That comes from the sky cubemap and tints, not from the shadowed sun.
- Sun shadows only reach `shadow_max_distance`, set from the sky settings in `0x1014070` (the value was not read). The
  shadow cascades also have limited resolution. Ground beyond the shadow range, or outside the dome, stays sunlit, so
  the player would see bright terrain past a dark bubble.
- It does nothing for the sky, which stays bright.
- Shadow-map filtering at the dome's edge leaks light.

Switching the light off (section 2) costs less and does more.

## 5. ReShade

Notes from Yui's install, read only:
- ReShade 6.8.0 runs on D3D12 through `dxgi.dll` in `game/bin`.
- `ReShade.ini` already sets `RESHADE_DEPTH_INPUT_IS_REVERSED=1` and `RESHADE_DEPTH_INPUT_IS_UPSIDE_DOWN=0`, with
  `FAR_PLANE=1000`.
- So depth-based effects (night-vision vignettes, depth fog, thermal fakes) have a depth setup to start from.

Whether the generic depth add-on picks the right depth buffer in missions was not checked. HD2 renders through several
command queues, so verify it in the ReShade overlay's add-on tab.

## 6. Recommended approach and probe

**In order:**
1. **C mod: sun off plus shading zeroes.** Hook SetShadingVar `0x100A720`, and call `LightSetEnabled` on the sun each
   frame.
2. If exposure fights back, find the exposure variable through the engine setter at `owner+0xDE8`, then pin it.
3. Optional real night: hook `0x1023D70` and rotate the time-of-day input. This gives the game's own night sky and
   `night_amount = 1` for gameplay.
4. A Lua variant, only if a probe shows `stingray.Light` and a way to find the sun's unit.

**Night probe (`night-probe`, a C mod), read-mostly.** It writes nothing until a key is pressed.

Hooks:
- `0x100A720`: check the bytes with `code_matches`, pattern `48 81 EC 88 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4`.

At start-up:
- Build a table `name -> id` by calling the name-to-id function at `[[game.dll+0x3326308]+0xC0]+0x28` on each name from
  section 2b.
- Log the ids. Compare them with MurmurHash64A >> 32 to settle the GUESSED hash.

Log, once per mission and on demand:
- `Game = *(game.dll+0x3326340)`, and `Game+0x78AE668` (time of day in minutes; it should match the telemetry).
- `Game+0x78AE5BC` (night_amount), `P+0x1188` (sunset_amount) and `P+0x1244` (blend).
- The sun's handle `*(u32*)(Game+0x78AE980)` and its light pointer, from Unit table `+0x590` with index 0. Use
  `hf_fn_UnitNumLights` for the count, then read the light's `+0x20` rgb, `+0x2C` intensity and `+0x60` flags.
- The first 200 SetShadingVar calls of a frame: `name_id`, `count`, value, `owner` and `world`. Mark the ids that
  match the table, which confirms the per-frame writers.
- The engine setter pointer `*(owner+0xDE8)`, as `module+offset`.
- The 0x60-byte state of `0x1023D70`'s second argument once per second, and the time of day, to see which fields move.

Keys (none of them is F5, F8, F9, F10, Ctrl+F10, Ctrl+F12, the Numpad, Insert, Home, Ctrl+[ or Ctrl+]):

| Key | What it does |
|---|---|
| **F7** | Cycles the modes below. |
| **Shift+F7** | Dumps the log block above. |
| **Page Up / Page Down** | Moves the "floor" scalar used in mode 5 (0, 0.01, 0.02, 0.05, 0.1, 0.25). |
| **End** | Everything back to vanilla, and the hook passes everything through. |

The F7 modes:
1. vanilla (logging only);
2. sun light disabled (`LightSetEnabled(light, 0)`);
3. mode 2, plus the direct and sky terms of section 2c zeroed;
4. mode 3, plus the ambient terms zeroed;
5. mode 4 with ambient at the floor value, not zero;
6. mode 4, plus `night_amount = 1` written after `0x1013880`, for the gameplay side effects.

What to look for:
- whether the scene goes dark in each mode (screenshots at day, dusk and night missions);
- whether the brightness creeps back over 1-3 s, which would be auto-exposure;
- whether the sky dome goes black;
- whether flashlight, flare, fire and explosion light still show;
- whether anything flickers, which would mean another writer.

Turning modes on and off must restore vanilla on the next frame. The game rewrites every value each frame.

## As played: Orbital Thunderstorm 0.1.1 to 0.2.0 (2026-12-07)

- The method (sun/moon light off, sky and direct terms at 0, ambient terms at 0.05) darkened the mission for each
  30 s storm and lifted cleanly after it. Yui played it and called the storm working.
- `LightSetEnabled` and `UnitNumLights` were not mapped by HellForge; the pinned addresses (`exe+0x50BE10`,
  `exe+0x204CF0`) matched and were used.
- Letting the ambient terms through for 0.12 to 0.22 s gave a lightning flash on each main bolt.
- Not yet tried: the darker modes (ambient at 0) for night battles, and a whole mission in the dark.
