# Game and HellForge notes from the GFL2 kits

What building Lenna, Faelynn and Leva established about Helldivers 2 (build **25480438**) and HellForge (SDK 15). Addresses are RVAs in `game.dll` unless marked `exe+`. "Live" means seen working in game; "static" means read from code only.

For broader topics see [ai-modding.md](ai-modding.md) (sentries, guard dogs, enemy AI), [teleport-blink.md](teleport-blink.md) (moving a Helldiver) and [ias-stutter.md](ias-stutter.md) (HD2Runtime + IAS frame spikes). Model units, the FRV, planet biomes, low-gravity dives and shield walls are in [models-world-notes.md](models-world-notes.md).

## HellForge behaviour

- **Mod folders are read-only during a session (live).** A mod cannot create or change files in its own folder while the game runs (`_wfopen` fails with error 13). After the session, a mod whose folder gained files is switched off until re-enabled on the Mods page. So mods must ship their settings file, never write it.
- **The game's AppData is per session (live, HellForge newer than 2026-10-26).** `%LOCALAPPDATA%` inside the game points at `logs/sessions/<id>/game/environment/Local`; anything written there is gone next session.
- **Paths are UTF-8.** `mod_folder()` returns UTF-8; open files with `MultiByteToWideChar(CP_UTF8)` + `_wfopen`, not `fopen`.
- **Zipped mods** are unpacked to `mods/.unpacked/<zip name>-<content hash>/<mod>/`, and that is the folder `mod_folder()` returns.
- **Source mods** are built by HellForge into `temp/mod-builds/<id>/<hash>/` before each session; only `src/` is compiled, every `.c` in it.
- **Manifest `"icon"`**: a PNG/JPEG in the mod folder shown on the Mods page.
- **Ending check:** a session is over when `logs/sessions/<id>/session.log` ends with a `Session result:` line. Only then is it safe to change mod files.
- **`HF_ON_DAMAGE_PRE`:** setting `amount = 0` is *not* honoured (the hit lands at full damage). To remove a hit, set `cancel = 1` (live).
- **`spawn_explosion` loads the explosion's package; bullet impacts don't.** An explosion set off by a projectile's impact has no sound or visual unless its package is loaded first: call `load_package` at mission start (live).

## Damage events

`HfDamageEvent.kind`: 0 projectile, 1 ricochet, 2 damage over time, 3 single-shot beam, 4 explosion, 5 impact, 6 ability, 7 flat, 8 drowning, 9 bleeding out.

Electric hits from the GL-52 De-Escalator burst (explosion 41), live:

| What | kind | element | Notes |
|---|---|---|---|
| The burst's blast | 4 | 3 (often 0 damage) | at the burst point |
| Its arcs, first strike and every chain jump | **0** | **2** | come in as *projectile* hits by the player, 3–15 m and ~0.05–0.1 s after the burst; damage in steps of 45 (90, 135, 225, 270…) |
| Some arc hits | 4 | 2 | 0 damage |

So a mod that wants to tell its arcs from the player's gun must treat element-2 projectile hits near its own bursts as arcs. One burst's chain/split hits the same enemy 4–6 times within a few hundredths of a second.

`dealer`/`owner` are network ids (0x7FFF: none); the local Helldiver's can be learned from the hit hooks below.

## Hit hooks (static + live)

Pinned by the bytes in each mod's `code_matches` table:

| RVA | Role |
|---|---|
| `0x129DC30` | hit calculation (Calculate) |
| `0x129D180` | explosion dispatch (Blast) |
| `0x129DD30` | emission (Emit) |

Hit record: `+0x20` target entity, `+0x80` dealer, `+0x100` owner, `+0x9C/+0xA0/+0xA4` armour penetration floats by impact angle (`+0xA8` the extreme angle). Raising those three is how Faelynn's Corrosion adds AP to every hit on an enemy. Result: `+0` damage float, `+4` armour share. (Layout from Helldiver Survival Rework, MIT.)

## Arcs (ArcSettings rows, live)

| Row | Velocity | Range | Spread (first) | Angle (first) | Chain | Split | Used by |
|---|---|---|---|---|---|---|---|
| 6 | 2000 | 10 | 6 (8) | 180 (180) | 2 | 2 | GL-52 burst: the fan that deals the damage |
| 7 | 300 | 55 | 40 (40) | 60 (3) | 1 | 1 | ARC-3 Arc Thrower |
| 8 | 300 | 55 | 40 (40) | 60 (3) | 2 | 5 | |
| 15 | | | | | | | GL-52 burst's second set (0/0 here changed nothing) |

- **Too many arcs at once leave their lightning on the field for good,** as do arcs that hit props instead of terrain or enemies. Arcs that find a target clean up. Rate-limit arcs (Leva: `arc_rate` per second, half-second burst at most); count chain/split children too.
- Giving the burst row 6 the Arc Thrower's shape removes its damage.
- **All 16 rows, as read live (Arc Size Probe 0.2.0, build 25480438):** damage, range (m), speed, chain, split, the
  row's effect and its bolt unit (row +0x30 effect, +0x38 linger, +0x50 bolt unit). Only type 11 has an effect.

| Type | Damage | Range | Speed | Chain | Split | Linger (s) | Bolt unit | Used by |
|---|---|---|---|---|---|---|---|---|
| 1 | 47 | 50 | 2000 | 1 | 1 | 0.25 | `69b4296484f7539a` | |
| 2 | 198 | 50 | 300 | 1 | 1 | 0.25 | `69b4296484f7539a` | |
| 3 | 199 | 25 | 300 | 1 | 0 | 0.25 | `e307b6e78b0a8573` | Blitzer (premium) |
| 4 | 44 | 15 | 50 | 0 | 1 | 0.10 | `69b4296484f7539a` | |
| 5 | 42 | 50 | 2000 | 1 | 1 | 0.25 | `69b4296484f7539a` | |
| 6 | 212 | 10 | 2000 | 2 | 2 | 0.25 | `69b4296484f7539a` | GL-52 burst |
| 7 | 197 | 55 | 300 | 1 | 1 | 0.25 | `69b4296484f7539a` | ARC-3 Arc Thrower |
| 8 | 200 | 55 | 300 | 2 | 5 | 0.25 | `69b4296484f7539a` | |
| 9 | 46 | 50 | 2000 | 2 | 2 | 0.25 | `69b4296484f7539a` | |
| 10 | 197 | 50 | 300 | 1 | 1 | 0.25 | `69b4296484f7539a` | |
| 11 | 547 | 250 | 2000 | 0 | 0 | 0.75 | `2e79046696c0e366` (effect `d8a6d8ec6e34cf20`) | not known |
| 12 | 45 | 25 | 50 | 5 | 4 | 0.40 | `69b4296484f7539a` | |
| 13 | 211 | 20 | 2000 | 2 | 2 | 0.25 | `69b4296484f7539a` | |
| 14 | 198 | 50 | 300 | 1 | 3 | 0.25 | `69b4296484f7539a` | |
| 15 | 201 | 10 | 2000 | 2 | 2 | 0.25 | `69b4296484f7539a` | GL-52 burst's second set |
| 16 | 43 | 100 | 2000 | 3 | 3 | 0.25 | `69b4296484f7539a` | |

- **An explosion's arcs are drawn from its source.** The arc takes the explosion's source as its shooter, and the game
  draws the bolt (and its lingering copy) from that shooter every frame. A projectile's impact (the carrier bullet
  below) or `spawn_explosion` (the local Helldiver) draws every arc from the player. Request the explosion with
  source 0 (Beelzebub's request, as Leva's lockdown and Orbital Thunderstorm do) to draw them from the blast. Details:
  [arc-freeze.md](arc-freeze.md), last section.
- **Bigger bolts:** scale the bolt unit (`World +0x5A0`, x and z) after the game places it: x60 suits a big strike,
  x30 a secondary one (Arc Size Probe 0.1.1). Scaling the particle pose did nothing (the Arc Thrower's bolt has no effect).
- **Bolts of your own, with no arc:** spawn the bolt unit `69b4296484f7539a` (`World +0x40` with an identity matrix),
  place it from p to q (`+0x590` position p, `+0x598` the turn from +Y to q - p, `+0x5A0` scale (k, |q - p|, k)), and
  destroy it (`+0x60`) after about 0.35 s. Zigzag segments from 200 m up draw a lightning strike (Arc Size Probe 0.2.0,
  Orbital Thunderstorm). Hold the Arc Thrower's package (`0x2A9FB8F5D0576EAE`, `load_package`) first: the unit is in it.

## Explosions and packages

To give a skill an explosion or arc of its own (own damage, own arc), see [native-tables.md](native-tables.md).

| Explosion | What | Package (load at mission start) |
|---|---|---|
| 41 | GL-52 De-Escalator impact burst (element 3, releases arcs; 300 direct / 146 jumps) | `0x4FEE9CC13C0B4CEC` |
| 157 | G-31 Arc grenade detonation (its lightning tends to stay on the field) | `0xDDCEA5FDD4071767` |
| 125 | B-100 Portable Hellbomb | `0x346D785D6CA13FF4` |
| 150 | AM-23 EMS Mortar Sentry impact | `0x4666692B63185121` |
| 188 | Orbital EMS Strike shell impact | `0x1E6C958B95568DD7` |

- The EMS blasts (150, 188) go off twice at the same spot, about 0.5 s apart, each time with their arcs (Orbital
  Thunderstorm 0.1.3's log). Count one blast per spot and second.

**Carrier bullet trick (Leva, live), for blasts without arcs:** to set an explosion off at a point with its sound and arcs, fire a copy of a Liberator bullet (projectile 276, `add_projectile`) straight down from 3 m with `impact_explosion = 41`. The GL-52 shell itself (projectile 222) bounces. Zero the copy's own damage row (`add_damage` copy of 108, then `damage_row` after `HF_EVENT_PROJECTILES_READY`) or it hits for Liberator damage. If the explosion chains arcs, they run from the player (the bullet is its source): use the game's explosion request with source 0 instead (Leva 0.5.5, Orbital Thunderstorm 0.1.5).

## The Helldiver

- **Health:** the health manager at `0x3326688` (53634696; HD2Runtime research); `HealthOf` per entity.
- **Stamina (0..1):** action manager `[0x3326D20]`, per Helldiver at `+0x547854 + index * 0x78`. The game's stamina write at `0xA50E2D` is `f3 42 0f 11 8c 11 54 78 54 00`.
- **Teleport:** the LIFT-182 Warp Pack's own position setter `0x5A2BB0` (called from `0x88D795` with NULL, the entity, the destination), then velocity zeroed with `0x4A7550`. Found with the Warp Probe (`probes/warp-probe`). Details in [teleport-blink.md](teleport-blink.md).
- **Raycast:** `exe+0x79F860` world id, `exe+0x7F4590` raycast (as Helldiver Survival Rework's cover check calls it), world at `[0x346BFA0]`, filter `0x80000009`. Hits are 44 bytes: `+24` distance, `+28` unit. `probes/groundat.c` is the ground finder built on it.
- **What a strike hits from above (Orbital Thunderstorm, played):** the raycast straight down from 80 m over the spot,
  nearest hit first, skipping actors whose filter is foliage (`0x04A8FBF9`) or a zone face (`0xEDC5EBE0`, invisible
  level faces about 2 m over the ground). It lands on ground, rocks, roofs and enemies; no carrier round is needed.
- **Status:** `apply_status(HF_STATUS_STUN_LARGE /* 39 */, seconds)` paralyses; renew it to hold an enemy.
- **Aim** sways with the head; average it over ~0.2 s before laying lines or fields along it.

## Mod Options Menu (live)

- At most **32 options per mod**; rows past 32 are dropped silently.
- A slider with a **negative minimum** reads back as 0. Keep ranges at 0 and above.
- Saved menu values are pushed to the DLL at load (they override the .ini for that session).

## Sound sources must be kept or ended (crash found 2026-12-31)

The Wwise plugin's API (`[game + 0x3326318]`): `+0x588` makes a source on a game object, `+0x590` MAKES one on a unit's node with every call, `+0x598`
ends one, `+0x5A0` answers a source's object, or -1 once it is gone. A source lasts as long as its unit. A unit's list of them doubles as it fills,
out of 4096 places for the whole world; the step from 1024 to 2048 failed and wrote out of bounds (`+0x53892`). So: make one, keep its number, ask
`+0x5A0` before each post, and make another only on -1. The game does that for its weapons (0x614A16). The bridge's `run sources` shows the count.

## A mod's own sounds (played)

- **A game bank's sounds can be swapped** (Weapon Sound Probe 0.4.3, played): the AR-23 Liberator's shots played a
  clip of our own; its other sounds and the rest of the game stayed normal. What it takes:
  - the media as Wwise Vorbis (`.wem` from Wwise 2023.1.7; codec `0x00040001`, as every game bank has);
  - the game's bank, its structure kept, with only the media under the weapon's sound event swapped (its play
    actions' targets and their children: 37 media for the Liberator's shot `0xAC6B5FFB`), each with its own cache key
    and size in its sound object;
  - the bank's patch named for the bundle holding the weapon's loadout package (`9ba626afa44a3aa3` for the Liberator),
    not the archive the bank is stored in (`3b2c86dd5b316eb2`: not used).
- **What went silent:** every media swapped (9.2 MB against 2.3) muted nearly every other game sound but voice lines,
  even with one cache key each; one shared cache key muted more. Keep a swapped bank near its own size.
- **HellForge's data spec `sounds` has not been heard** (Weapon Sound Probe 0.1.0 to 0.3.0): 16-bit PCM in a new bank,
  in the bundle its docs name; then Vorbis; then under the Liberator's bank id in the bank's own archive. All silent,
  and none in the bundle that loads the Liberator's package. Untested: HellForge's layout there.
- **Otherwise, sounds through Windows** (Ascalon 0.4.x). Sounds a mod brings are played through
  Windows from WAV files in its folder, at the game's Master x SFX volume read from the newest
  `userdata\profiles\<profile>\user_settings.config`. They are 2D: same volume wherever the player stands.
- **`PlaySound` plays one sound at a time** (each call cuts the last): enough for one parry sound (Ascalon).
- **Many sounds at once: `waveOut`, one device per voice** (Orbital Thunderstorm 0.1.2). Load winmm with
  `GetProcAddress` (nothing new to link). Open every voice when the mod starts: opening one when the sound is due
  holds the frame up and the sound comes late. Poll `WHDR_DONE` each frame to free a voice (never from its callback).
- **Enough voices:** 6 voices for 40 thunders over 30 s with 7 to 11 s clips left most bolts silent (0.1.1). 12 voices,
  the oldest cut for a new one, kept every bolt heard on time.

## A dark sky (played in Orbital Thunderstorm 0.1.1 to 0.2.0)

- Night Probe's method (branch `night-research`, `docs/research/night-lighting.md`) darkens a mission on the
  machine running it: the sun/moon light off (`LightSetEnabled`, its address pinned since HellForge does not map it),
  and the sky, direct and ambient shading terms held down in the game's one shading-variable setter (`game.dll+0x100A720`).
- Letting the ambient terms through for 0.12 to 0.22 s makes a lightning flash. Played with the ambient at 0.05;
  Yui played it and called the storm working; no brightening back by auto-exposure was noticed.

## HUDs (HD2Runtime)

- Skill icons: `images/<id>.png`, 256×256. An orange-and-white picture on a transparent background works; the build converts it to the game's R/G masks.
- The Lua HUD reads the DLL's exported state struct through LuaJIT's ffi; keep the struct layout versioned.

## The camera (where the reticle points)

- **The camera's pose** is a 4x4 matrix at **World + 0x230920**. Its rows are right, forward, up and position. This is
  what Lua's `World.debug_camera_pose` returns: the binding at exe+0x3f1270, found by Khi and used by Apache - Rise
  Above (Riggs) for its gunner turret.
- **Finding the World:** a unit object's `+0x18` (EXO Beacon Launcher's layout). Failing that, search the unit object's
  pointers one level deep for a valid camera matrix within 300 m, as the Apache does.
- **What it replaces:** the forward row is the reticle's direction, with no head sway. Leva 0.5.5 (`aim_camera = 1`)
  uses it for her lines and fields.

## Floating gun models (Gun Probe 0.1.9, 2026-11-04)

- A HUD addon can show a gun hovering beside the view with no physics fight: spawn the Guard Dog's body
  (`content/fac_helldivers/equipment/backpacks/drone_mg/drone_mg`, which holds where it is put), hide it with
  `Unit.set_unit_visibility(dog, false)`, spawn the Guard Dog's own gun (`.../drone_mg/drone_mg_weapon`) and
  `World.link_unit(world, gun, 1, dog, 1)` with local position 0, then move only the dog each frame
  (`Unit.set_local_position` / `set_local_rotation` node 1). The gun stays on the dog to the centimetre.
- What doesn't work: a support weapon's model (the MG-43 `machinegun`) is a dropped-weapon pickup with a physics body
  that `Unit.disable_physics` does not stop; linked to a dog it jumps 5-7 m and falls. `Unit.num_actors` is not
  reachable from HD2Runtime addons.
- Both models load only with the Guard Dog in someone's loadout (`Application.can_get('unit', ...)`); a kit that
  shows them without one needs their package requested (hd2.require_assets) first.

## Status effects: add, check, remove (build 25480438, static, from the game.dll dump)

Read from the memory dump the Booster Table Probe writes (tools/dump-analysis). Static analysis only; nothing patched yet.

- **Add / build up** `game.dll+0x699E40` (31 callers): `(manager, entity, status, r9 0, float buildup @[rsp+0x20], u32 entity
  @[rsp+0x28], u64 0 @[rsp+0x30])`, as Death March calls it at `0xA8B5B4` (manager `[game+0x3326620]`, status 0x3B).
  Every status on every entity passes through it, so a hook here can refuse a status for chosen entities (immunity).
  Early outs (status rejected, `0x69A808` / `0x69A7F8` / `0x69A7E8`): `0x927050` true (263 callers; dead, guess) allows
  only status 0x42; an entity holding status **0x38** refuses statuses **0x35-0x37** (a native immunity); an entity
  with no resistance entry for a build-up status (`0x6992A0` returns none) refuses it; build-up below the entity's
  threshold (`+0x90`) or failing its roll (`+0x94` x the LCG) does not apply yet.
- **Has** `game.dll+0x69B1F0` (53 callers): `(manager, entity, status, 0)` -> al.
- **Remove** `game.dll+0x69AEC0` (8 callers): `(manager, entity, status)`: what Death March uses to take its status off,
  so a cleanse can call it on the game thread for each status to clear.
- Slow/Stun Resistance booster: x0.5 on the build-up at `0x69A505`.
- The damage event's cancel leaves a hit's status (SDK note), so cancelling an EMS blast's damage on an ally does not
  stop its stun: refusing the status in the add hook does. Which rows EMS puts on a Helldiver is still to be logged.

## Weapons: magazines, rounds and aim (build 25480438, from the game.dll dump and Hina's play, 2026-11-28)

Read statically (game.dll RVAs), then used by Hina 0.1.4 and seen working in play.

- **Three weapon managers keyed by entity**, each a hash map (linear probing, slot `(i + multiplier * entity) & (size - 1)`,
  each bucket `{entity, index}`, `-1` none):

  | Manager (pointer at) | Map: buckets, size, empty key, multiplier | Holds |
  |---|---|---|
  | WeaponManager `0x3326660` | +0x28, +0x30, +0x34, +0x38 | every weapon: its kind flags (+0x50, 40-byte rows: bit 7 magazine, bit 8 rounds, bit 9 heat) |
  | WeaponMagazines `0x3326648` | +0x20, +0x28, +0x2C, +0x30 | magazine weapons: AddMagazineRounds (`0x76E080`) |
  | WeaponRounds `0x3326CF0` | +0x28, +0x30, +0x34, +0x38 | weapons loaded by rounds (shotguns like the Sweeper): live rows of 20 bytes at +0x58: spare rounds, the active feed (0 or 1), rounds loaded in each feed |

- **MagazineRounds** (`0x742900`, on WeaponManager) reads any kind by its flags (for rounds: the active feed's count; it
  may add a chambered round). **MagazineCapacity** (`0x743410`) handles both magazines and rounds (the active feed's
  capacity: the rounds record's +0x48 / +0x4C).
- **AddMagazineRounds does not check its map:** a weapon not in WeaponMagazines (a shotgun loaded by rounds) is read at
  index -1 and the game crashes. Look first.
- **Set loaded rounds** (`0x7422B0`, `(WeaponManager, weapon, rounds)`): what the reload's step (ReloadMagazine
  `0x7768F0`) calls; it sends heat weapons to `0x764E00`, magazines to `0x76E2A0`, rounds to **`0x77A6F0`**
  (`(unused, weapon, rounds)`: writes the active feed's count and queues its network field). No authority check and no
  map check (index -1 crashes): host or solo, after looking in WeaponRounds. Takes no spare rounds.
- **Aiming down sights is avatar state bit 82:** bit 18 of the dword at AvatarManager (`0x3326D20`) +0x53E888 + 0x1238
  x her index (the manager's map: buckets +0xF8, size +0x100, empty key +0x104, multiplier +0x108; indices below the
  simulated count at +0x70). `0xA40B50` reads it for the start and stop aim actions (`0xA40C20`, `0xA40C60`), and the
  walk speed picks the `aim` / `crouch_aim` speeds by it. It is the state, not the input: hold and toggle aim alike.
  Seen right in play, also through quick on and off.
- **Network fields:** a magazine's rounds are 11 bits (2047), spare magazines (`magazines_remaining`) 5 bits (31).
- **ProjectileWeapon.fire_rate has three slots** (the weapon menu's choices), the middle the default the gun spawns with.
- **A weapon spawned straight from its entity builds no attachments** (its scope draws the missing-model mark): the
  pickup spawn (`0x9A6630`) hands its spawn record (+0x50) the attachments' list `0x74B010(NULL, resource)` builds, and
  so must a mod's spawn (kitbase `SpawnAt`).
- **The warp setter (`0x5A2BB0`) crashes on a weapon.**
- **An entity copy is no armory weapon** (Mostima 0.3.13, played): `add_entity` of a weapon base gives a weapon with
  no armory or loadout entry, which a kit can still spawn and wield (HellForge's own self-check log still names the
  base's armory list; the armory showed no entry). Its rounds and firing sounds are set in its own records at
  ENTITIES_READY, since `sound_from` belongs to `add_weapon` only: the members HellForge copies (ProjectileWeapon +237,
  +240..+283, +528..+539, +556) come from the donor's record.
