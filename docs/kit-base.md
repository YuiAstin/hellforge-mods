# Kit base: shared code for character kits

Plan for pulling the code Lenna, Faelynn, Leva and Voymastina each carry a copy of into one shared base, so the next
kit (AK-12) is mostly her skills plus wiring, and a JSON layer can sit on top later.

## Why

A function-by-function comparison of the four kit sources (Voymastina 0.4.0, Leva 0.5.4, Faelynn 0.3.5, Lenna 0.2.10):

- **31 functions, about 330 lines, are identical in all four.** Another 18 are identical in two or three.
- **16 more exist in all four but have drifted** (2 to 4 variants each): settings, the damage hook, the T-Doll body,
  blasts, the frame loop. Fixes made in one kit never reached the others.
- **The HUD Lua is about 80% the same** in Lenna, Faelynn and Leva (64% in Voymastina).
- Code shared with at least one other kit: Lenna 83%, Faelynn 83%, Leva 68%, Voymastina 44% (she has about
  1,700 lines of her own: the exosuit, the stratagem grant, the two kits).

## Principles

1. **Extract, don't invent.** The base is code the shipped kits already run. A block moves in once two kits need it.
2. **C library first, JSON later.** JSON will describe numbers, which blocks a kit uses, its triggers and its HUD
   layout. Logic stays in C (or Lua through HD2Runtime). No home-made scripting language.
3. **Compiled into each kit, not a shared DLL.** No version conflicts, nothing extra to install. A shared runtime
   mod only once other modders build on it.
4. **Every game-address block says whether it is available** and turns itself off cleanly after a game update.
5. **AK-12 is the test.** If her kit is mostly blocks plus her own skills, the base is right. If the base keeps
   changing to fit her, it is not ready.
6. **Vanilla content only when unchanged** (Yui, 2026-11-27). A kit uses the game's own stratagem, explosion, damage,
   projectile or other content type as it is only when it changes none of its numbers or behaviour. Anything a kit
   changes (a radius, demolition force, damage, a status, how it behaves) gets a copy of its own (`add_explosion`,
   `add_damage`, `add_projectile`, `add_stratagem`, ...), changed at the source. Never a hook that patches the game's
   results afterwards, and never an edit of the vanilla row, which would change it for every use and every player.
   Why: W's D12 raised each hit's demolition to 60 on the explosion hook and an Illuminate spawner still stood; a copy of
   the dynamite's damage type with demolition 60 broke it, because the game reads the force from the damage row.
7. **Load before you spawn.** Every entity a kit spawns (a weapon, a backpack, a copy of either) has its package asked
   for with `EntityReady` until it is not `HF_PACKAGE_LOADING`, and is not spawned when it returns 0. `SpawnAt` and
   `SpawnNear` refuse an entity whose unit the game does not have. `spawn_explosion` and `spawn_projectile` load their
   own packages. Why: Hoshino's P-2 was spawned with its package refused, and the game crashed when it came to hand.

## Layout

```
kitbase/                 source of truth (header-only)
  kb_core.h              layer 0: memory, lookups, entities, units, log, keys
  kb_player.h            layer 0: her avatar, items and weapons, hook bookkeeping, stamina
  kb_friends.h           layer 1: the friend list (what her blasts spare, what is never a target)
  kb_body.h              layer 1: the T-Doll body (health, stamina, the stamina Hellbomb)
  kb_hits.h              layer 1: the damage pipeline on the game's hit code (her hits and hits on her)
  kb_damage.h            layer 1: HellForge's damage event routed to the kit, with shared helpers
  kb_settings.h          layer 1: the settings table, .ini loader, skill keys and Mod Options Menu calls
  kb_roster.h            several kits installed together: the shared roster and the active kit
  kb_options.h           the kits' options screen over the game (HellForge's screens, SDK 17): rows, picker, Off
  kb_coop.h              layer 1: co-op: who acts for everyone, the mod channel and its checks
  kb_act.h               layer 1: co-op: a joiner's explosions, projectiles and statuses, asked of the host
  kb_allies.h            layer 2: shield pools on her allies or herself, taking hits first (Alva; Hina's shield)
  kb_wield.h             layer 2: a weapon or backpack of the kit's own into her hands or onto her back, hers given
                         back; magazines and backpack ammunition (W's King of Hearts, Hina's gun)
  kb_offhand.h           layer 2: a model in her other hand, hung on one of her joints by the engine's unit link
  kb_guard.h             layer 2: a hit on her before it lands: a share of it, a leap's landing, a fatal hit
  kb_parts.h             layer 2: the enemy a part belongs to (a tank's turret, a strider's guns): one enemy for marks, locks and statuses (Lemuen, Macchiato)
  kb_frozen.h            layer 2: frozen-solid enemies: the hold that keeps one almost still, and the shatter numbers (Alva, Macchiato)
  kb_wallet.h            layer 2: her player's balances, payments that stay spent, rewards that stay earned
  hud/bindings.lua       HUD: key bindings (Mod Bindings Menu) the always-show-cooldowns option and the roster picker
                         (both left off the Mod Options Menu when the options screen is there: its HUD row and character column)
  hud/list.lua           HUD: finding the open stratagem list to sit beside
  ...                    later layers as they are extracted
mods/<kit>/src/kitbase/  copies, kept in sync by tools/kitbase_sync.py
```

HellForge builds a mod from its own `src/` folder (every `.c` there), so each kit carries a copy of the headers.
`tools/kitbase_sync.py` writes the copies; `--check` fails if any is stale, and deploy and package run that check.
The headers are `static` and marked unused, so a kit only pays for what it calls and `-Wall -Werror` stays clean.

A kit includes the base right after the SDK headers, in place of its own `hf`, `self`, `game`, `exe`:

```c
#include "hellforge_content.h"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_body.h"
```

A kit changes a block's behaviour through callbacks it sets in `hellforge_mod_init`, never by editing the block. The
T-Doll body has two: `kb_hellbomb_veto` (Faelynn holds the Hellbomb back while Last Bark has her) and
`kb_hellbomb_fired` (Voymastina lets that one blast through her immunity).

## Layers

### Layer 0: identical everywhere (move as-is)

| Group | Functions |
|---|---|
| Memory and lookups | `Word` `Quad` `AddressOk` `ReadAt` `Pointer` `Lookup` `HashFind` `Descriptor` `NetOk` |
| Entities and units | `UnitNode` `PlayerPose` `WielderOf` `QueryIdle` `Focused` `Dist2` |
| Her avatar | `LearnNet` `MyItems` `MyItem` `Mine` `MineHit` `Observe` `StaminaNow` `OnWeapon` |
| Utilities | `Log` `Act` `OpenUtf8` `ParseKey` (with `Key`) |

Identical in two or three kits, to follow: `ActorFilter` `EntityPos` `FoePos` `RayWith` `Fits` `FoeAbove`
`IsFoeUnit` `Occupied` `Roofed` `SpotAt` `Unshred`.

`Body`, `OnSpawn` and `Emit` are identical too but call drifted code (`s_hpMult`, `FoeKind`, `Steady`), so they move
with layer 1.

### Layer 1: core, drifted per kit (unify, then move)

| Block | Today | Becomes |
|---|---|---|
| Friend list | `FoeKind` / `AddFoe`, 2 variants | Voymastina's `FriendTable` / `FriendRes` (the superset) for everyone |
| T-Doll body | `Body`, `Exhaustion` (3 variants) | health and stamina multipliers and the stamina Hellbomb, as settings |
| Damage pipeline | `Calculate` + `Steady` + `OnDamagePre` (4 variants) | one dispatcher; Stability, own-blast immunity, Pledge, on-hit procs as ordered handlers |
| Strikes | `Blast` / `Blast_` (3 variants) | strike spawner (kind, position, owner) with friendly filtering built in |
| Settings and binds | `Setting` / `LoadSettings` / `*_option_*` / `*_key` | one table drives the ini, Mod Options rows, Mod Bindings and defaults |
| Lifecycle | `Tick` / `Reset` / `Loaded` / `OnPlayer` / init | the base owns the frame loop and mission reset; kits register callbacks |
| HUD | `*_hud_state` + `*_hud.lua` | one generic addon reading slots (icon, cooldown, ready, label) plus one bar |
| Kit modes | Voymastina's `KitFrame` / `KitKey` / `KitReset` | a character can hold several kits with enter and leave triggers; HUD, keys and passives swap with the mode |

### Layer 2: effect blocks (shared by two or three kits)

- Movement: `DashFrame` (dashes never follow the camera), `Speed`, `HoldFor` / `HoldFrame`
- Area: `NearPulse`, `Surfaces`
- Targeting: `AimTarget`, `AimFlat`, `MarkOf` / `MarkEnemy`
- Armour: `Shred` / `Unshred`
- Native damage rows: the `Nt*` family (Lenna, Leva). Most fragile block; needs a clear unavailable state.

### Layer 3: advanced, opt-in (Voymastina only so far)

- Stratagem grant outside the loadout: `LocalStratagems` `GrantPins` `GrantFrame` `SinOwned` `SinPackage`
- Exosuit: `ReadSeat` `MechSpawn` `MechParts` `MechRay` `MechWalkFrame` `RaiseArmour`
- Live weapon tuning: `TuneWeapon`

### Stays in each kit

The named skills (`WildExtinction`, `TripleMaul`, `SuperconductBlitz`, `PileBunker`, `Howl`, ...) and the wiring
between blocks.

## Steps

1. **Done.** **Layer 0** into `kitbase/`; all four kits include it. Check: each kit's translation unit holds exactly the same
   function definitions and globals as before (only moved), and all four build with `-Wall -Werror`.
2. **Done (needs its in-game check).** **Friend list and T-Doll body.** Every kit now uses Voymastina's friend list:
   exosuits, vehicles, dog drones, SEAF, the Pelican, mod copies of any of them, and anything a Helldiver holds are
   never taken for enemies. The body is Lenna's code with the two callbacks above.
3. **Damage dispatcher, part 1: the hit hooks (done, on branch `kitbase-damage`, needs its in-game check).**
   `kb_hits.h` owns the three hooks, their code pins and one pipeline (see its header comment). Kits plug in with
   `kb_hit_before` / `kb_hit_after` (Faelynn's Shred; Voymastina's hand and Shred) and `kb_hit_taken` (Voymastina's
   attacker record, Hellbomb pass-through and Predation armour). `kb_carried_taken` gets hits on what she carries
   (`KbHers`) at all three hooks (Hoshino's barrier on her Iron Horus). Defaults per kit: `KB_OWN_SLOTS` (Leva 64,
   Voymastina 16), `KB_STEADY` (Faelynn, Voymastina 1), `KB_UNSHAKEN` (Voymastina 1).
   **Part 2: the damage event (done, on branch `kitbase-damage-event`, needs its in-game check).** `kb_damage.h`
   routes HellForge's damage event to `kb_damage_taken` (a hit on her), `kb_damage_dealt` (any other) and
   `kb_damage_seen` (every hit; Leva's probe), and holds what every kit did the same way: `IsShot`, `ScaleDamage`,
   `NoteTarget` and her last target. The rest of each kit's handler is skill logic and stays in the kit: an ordered
   handler chain would only rename it. Revisit once AK-12 shows which rules repeat.
4. **Settings table (done, on branch `kitbase-settings`, needs its in-game check)** and the shared HUD (done, on
   branch `kitbase-hud`, needs its in-game check).
   A kit lists every setting once (`KB_F` / `KB_I`: name, variable, range) and names its .ini and key names;
   `kb_settings.h` loads the .ini, clamps, and answers Mod Options Menu (the kit's `<kit>_option_get` / `_set` exports
   stay, one line each, since the menu finds them by name). Kit extras after a change go in `kb_option_after`. The
   default .ini text stays in the kit as `DefaultIni` for `tools/inigen.py`, whose output is unchanged.
5. **AK-12 on the base.** Layer 2 and 3 blocks move only when she needs them.
6. **Two layer 2 blocks lifted (2026-11-27, with Hina; `kb_wield.h` played with Hina 0.1.4 and released, 2026-11-28).** Each was in two
   kits or more, so it moved (principle 1):
   - `kb_wield.h`: the weapon swap's primitives, as W's King of Hearts and Hina's gun ran them (the inventory's take and
     drop, the switch request, a spawn at her feet, a weapon's magazine, a backpack's ammunition), plus the backpack
     slot (6). The swap's steps and timing stay in each kit (W's launcher; Hina's gun, backpack and Lock & Load swap).
     - Spawning and picking up, as Hina 0.1.4: a spawned weapon is taken two frames after its spawn once it reads as
       its kind (1.5 s at most), and a held weapon is put away until her selection reads the primary (0.1 s at least,
       0.8 s at most). No flat 0.75 s or 0.8 s wait: those showed. `kb_wield.h`'s header has the same.
   - `kb_guard.h`: the lines Faelynn, Lenna, Leva, Destroyer and Voymastina each wrote for a hit on her: keep a share
     of it (rounded; under 1 cancels), a leap's landing hit (impact or flat, dealt by nothing), a hit that would kill.
   Hina uses `kb_wield.h`; Andoris is the first for `kb_guard.h`. The released kits keep their own copies until each
   is next updated (their releases are not changed): `tools/kitbase_sync.py --check` now lists the two headers as
   missing from every other kit, which the next sync writes.

Steps 2 onward change behaviour, so each kit gets an in-game check before release, and kits ship on the base only
once tested.

### The shared HUD (step 4b)

Each kit keeps its own HUD addon (its own resource, GUID and state struct, so kits still install on their own). The
parts every kit's Lua had word for word live in `kitbase/hud/*.lua`, and `tools/kitbase_sync.py` writes them into the
marked regions of each kit's HUD Lua (`-- kitbase:<name>.lua begin` ... `end`). The kit names itself in one line
above them (`local KIT = {name, id, module, proc}`). After a change there, sync, rebuild each HUD with HD2Runtime's SDK
and copy its `mod/9ba626afa44a3aa3.patch_0*` into the kit's `data/`.

What is drawn (the skill tiles, the bottom-middle bar, the option rows) differs per kit and stays in each kit. A
generic state struct and one drawing path are left for when AK-12 shows what a kit HUD needs in common.

### Several kits installed (step 6)

There is no base mod to install. Each kit joins a roster kept in named shared memory, one per game process
(`Local\yui.kitbase.roster.<pid>`, a mutex beside it), which every kit DLL in the game opens (`kb_roster.h`).

- **One kit:** it acts, as before; nothing changes and no picker appears.
- **Two or more:** every kit's HUD offers the same row on the MODS tab, GFL2 Kits HUD > Active Character (a choice of
  the installed kits, sorted by id; a new kit makes a new row). Only the picked kit acts; with none picked, the first
  by id. A pick takes effect at the next mission start (`KitDecide()` in the kit's Reset), so a body edit is never
  left half applied.
- **Standing by** (`kb_kit_on` 0): the kit's frame returns early (no keys, no skills, no Hellbomb), its body stays
  untouched, the damage event and the hit pipeline's kit callbacks skip it (its hooks stay in HellForge's chain and
  pass every hit through), its HUD hides, and its log says so once.
- **More than 16 kits.** That roster holds 16 entries (the Off is one), in a layout every kit released before 2026-12-25 is
  built with. Kits built since also join a big list (`Local\yui.kitbase.list.<pid>`, 1,024 kits), with their icon and rows,
  and the options screen shows that. The small roster still says who is picked, for old and new kits alike: a kit picked
  while it is full takes the place of one that is not picked. The screen's owner finds old kits the roster left out by
  their exports; they have no icon or rows there. If an old kit owns the screen (the first to load does), it shows only the 16.
  `kitbase/test/roster_test.py` runs old and new kits together.
- **A kit:** `RosterJoin("id", "Name")` in hellforge_mod_init, `KitDecide()` at mission start, the frame's
  `if (!g_inMission || !kb_kit_on) return;`, the HUD state's `in_mission` gated on `kb_kit_on`, and
  `KB_ROSTER_EXPORTS(id)` once (the HUD's `<id>_roster` and `<id>_pick`). Event handlers with side effects of their
  own (Leva's OnDamage and OnExplosion, Voymastina's weapon tuning) return when it is off.
- **Co-op:** each machine picks for its own Helldiver, as before.
- **Co-op passives (kb_net.h, Yui 2026-12-19: every mod from now on handles the network):** a passive that protects
  her (an immunity, a damage share) must also work where another machine applies the status or hit. The kit sets
  `kb_net_flags` (its own bits) each frame, before the standing-by return, and calls `KbNetFrame()`; `KbNetInit(api, mod)`
  in hellforge_mod_init. The host keeps every player's row in HellForge's shared table (joiners send theirs to it), and
  any machine's hooks ask `KbNetFlagsOf(entity)`, whatever kit its own player picked. Faelynn 0.4.9's gas immunity is
  the first user.
- **Later (after the test round):** the Active Character row works for a few kits, but a Mod Options choice row gets
  cluttered past 6 or so characters. Move the picker to an overlay of its own on a key (F8, say): the installed kits
  as a grid with icon and name, the picked one marked, the rest of the roster unchanged (`<id>_roster` / `<id>_pick`).
- **Later:** standing-by kits still write the shared hit-holder diagnostic (`kb_player.h`, "a hit dealt by entity ...");
  log only from the kit that acts.

### The options screen (kb_options.h)

One screen for all the installed kits, on a HellForge with screens over the game (SDK 17; the manifest of the kit that adds
it must ask for 17). F9 opens it. At the left, the shown kit's settings: switches, sliders, fields to type in, a choice's
buttons. At the right, the characters with their mod icons and an Off; a click picks the kit and shows its settings.

- The kits meet in a hub, a second block of shared memory (`Local\yui.kitbase.options.<pid>`): each puts in its icon and
  the function that draws its rows. The first kit HellForge lets add a screen owns it; a refused kit leaves it to the next.
- A kit's rows and icon are generated: `python tools/optgen.py <kit>` writes `src/kit_options.h` from the `OPTIONS` table
  of its HUD and `src/kit_icon.h` from `icon.png`. `--check` says when they are stale.
- The Advanced section (collapsed under its own bar): a kit's `options.json` lists every other setting of its .ini that a
  player may change, with its group, label and tip, and the ones left off the screen (`hidden`: projectile and explosion
  ids, probes, physics workarounds, diagnostics). Every setting of the kit's settings table must be on the screen, advanced
  or hidden: `optgen.py` stops and names the rest. `when` marks a setting that takes effect only at the next mission or
  after a restart; the screen says so beside it. `rename` gives a row another group or label on the screen. Every kit has one
  since 2026-11-23.
- Her three skill keys head the list (every kit): click the box, press the key (Shift, Ctrl or Alt held for a combo;
  Mouse3/4/5). Another of her skills' keys is swapped; F5, F8 and the screen's own key are refused; a key the game uses
  too is allowed with a note. Saved like the other choices (`key_s1 = Shift+Q`). The rows' names are the HUD's skill
  names (optgen.py; Ascalon's first key is her dash). Mod Bindings Menu bindings are separate and keep working.
- Key names (kb_core.h `kb_key_table`): the .ini and the screen take Space, Tab, Enter, CapsLock, the arrows, Insert, Delete,
  Home, End, PageUp, PageDown, Num0-Num9, NumPlus and so on, Semicolon, Comma, Period, Slash, Quote and the other
  punctuation keys; the HUD shows Space, Num0, `;`. A `#32` from before still reads.
- Nothing is drawn or called on the game thread's behalf from the render thread: changes wait and `KbOptionsTick` sets
  them. Choices are saved to `%LOCALAPPDATA%\HellForgeMods\<kit>.ini` at the screen's close, the pick to `kits.ini`.
- A kit on the screen answers 1 from `<kit>_options_screen(1)`, and its HUD then leaves its rows off the Mod Options Menu.
- On a HellForge without screens nothing changes: the Mod Options Menu, as released.

## What counts as an enemy

`FoeKind` (`kb_friends.h`) answers per kind of unit and keeps the answer. A Helldiver or a friend is never an enemy.
Anything else is one when a row below fits.

| Kind | Test | Examples |
|---|---|---|
| A unit that acts | a behaviour record, no turret record, no seats | troopers, bugs, Hulks |
| An enemy turret | a turret record and a behaviour record | a base's cannon, a tank's turret |
| The AI's enemy | the AI's enemy record and a health record | a War Strider |

- Friends come first: `FriendRes` holds sentries, emplacements, exosuits, SEAF and mods' copies of them.
- A Helldiver-side turret missing from the friend list reads as an enemy. Add it to `kFriends`, as the SAM site and
  the CCTV camera are.
- Played on bots: nine turret kinds read as enemies, the War Strider among them (by its turret, not the AI's record).

`FoeEntity` answers per entity. It is `FoeKind`, or one of two more:

| Entity | Test | Examples |
|---|---|---|
| What an enemy holds | its holder (`WielderOf`) is an enemy kind; the holder is given back | not yet seen in play |
| What an enemy wears | its kind is in `kFoeGear` | a jump trooper's pack, the LMG backpack |

A worn pack has health and no behaviour, so `FoeKind` alone lets a hit on it count for nothing.
- A kit's copy of `kb_friends.h` decides for that kit. Kits with an older copy keep their own tests until their next sync.

## Co-op (kb_coop.h)

The kits had no co-op handling: every machine ran every skill locally. `kb_coop.h` gives them the rules HellForge sets
(its `docs/modding/concepts.md`, "Co-op"), the way the Acolyte Staff mod applies them (read as data, no code taken).

| Piece | What it does |
|---|---|
| `KbRole`, `KbActsForAll`, `KbInCoop` | The role now. Only solo or the host may spawn explosions, projectiles, statuses, entities or change enemies. |
| `NetOf`, `EntityOfNet` | An entity as a network id and back. Messages carry network ids, never local entity ids. |
| `KbExplosion` | An explosion every player sees: the host's own, then the game's explosion message to the others. Not yet played in co-op. |
| `KbMsgOn`, `KbSend` | A kind of message (tag, size range, handler) and sending it to everyone or the host. |
| `KbMessage` | Drops a message of the wrong size, out of order, from a sender that is not that player's Helldiver, or outside a mission. |
| `kb_coopOn` | A kit's off switch: 0 acts as if solo everywhere and sends and takes nothing. |
| `KbCoopInit`, `KbCoopEnd` | The listeners; a per-mission count of messages sent, taken and dropped, for bug reports. |

How a kit uses it:

- **Acting on the shared world:** `if (KbActsForAll())` do it; else send the host a request, and the host checks it
  (ranges, finite numbers, a rate) and does it.
- **Effects others should see:** send them to everyone; each machine draws its own copy.
- **Explosions:** call `KbExplosion`, never `hf->spawn_explosion` alone. An explosion a kit sets off exists in the
  host's world only, effect and all, so joiners see nothing of it. The game sends its own explosions to the other
  machines in a separate message; `KbExplosion` sends that message too.
- **Anything a kit shows through the game** (an explosion's effect, a status, a spawned entity): ask "which machine
  makes this, and how do the others learn of it?" before building on it. Units, sounds and shader effects a kit draws
  itself are per machine: send a kit message and draw them on each.
- **State a player owns** (a shield, a charge): that player's machine sends it; the others keep a copy.

### The host's three actions (kb_act.h)

HellForge lets the host alone spawn an explosion or a projectile, or apply a status. A joiner's kit got nothing from
those calls. `kb_act.h` stands in for them in every kit:

| Call | Solo or host | Joiner |
|---|---|---|
| `KbBlast(type, at)` | `hf->spawn_explosion`; the host also sends the game's explosion message | asks the host |
| `KbShot(type, at, dir)` | `hf->spawn_projectile` | asks the host |
| `KbStatus(entity, status, buildup)` | `hf->apply_status` | asks the host, the entity as its network id |

- A kit calls `KbActInit()` once in `hellforge_mod_init`, after `RosterJoin`. It adds the listeners, the update and
  the mission-end summary itself.
- The host's copy of the same kit takes a request whichever kit the host picked. It refuses one whose sender's
  Helldiver is unknown, one over 400 m from that Helldiver (`KB_ACT_REACH`) and more than 60 a second from one
  player (`KB_ACT_RATE`).
- A call from another thread (the hit hooks) is kept and sent at the next update.
- The T-Doll body's Hellbomb (`kb_body.h`) goes through `KbBlast` when the kit includes `kb_act.h` first.
- Every kit but Lappland uses it. Lappland has her own messages.

What it does not do:

- A projectile or explosion the host makes for a joiner is the host's: its kills and hits are credited to the host.
- A kit's counters fed by her own hits (charges, stacks) and its damage bonuses read hits on the machine that applies
  them. For a joiner that is the host, so they may not move. Each kit needs its own messages for that, as Lappland has.
- Direct changes to enemies (holds, pulls, teleports) are still made by the joiner's machine alone.

Not covered yet, to find out in a co-op test (the Acolyte Staff does not answer these):

- Whether `KbExplosion`'s message shows the explosion on the joiners' screens. Without it they see nothing (reported
  by Melee Sword's client: the AOE's charge and blast were missing for the joiner).
- Whether a hit on a joiner's Helldiver can be applied on two machines (it would then count twice against a copy).
- Whether animation events sent to another player's Helldiver on this machine stay, or the game's own sync overrides them.
- Whether the host accepts a joiner moving their own Helldiver by code (teleports, dashes).
- Kills from the host's strikes for a joiner are credited to the host.
- Weapons a kit spawns for a joiner: entities are the host's to spawn; not changed yet.

First user: the Melee Sword commission (private repo, 0.8.0). Lappland (0.3.0) is the first kit: its host acts for
every player who plays her (docs/lappland-design.md, "Co-op"). The released kits are unchanged until they adopt it.


## A model in her other hand (kb_offhand.h)

A second sword or gun that is only a model: a unit with no physics and no entity, hung on one of her joints.

- **Why a link.** A unit set at a hand's joint from the kit's update reads last frame's joint, so it trails the hand
  by a frame. A linked unit is placed by the engine after the animation, as a weapon's attachments are.
- **Use.** `KbOffInstall()` once, after `exe` is known. Each frame while it shows:
  `KbOffPut(&off, resource, herUnit, "attach_hand_l", hold)`. `KbOffLoose(&off)` when it does not show or she dies.
  `KbOffForget(&off, "name")` at a mission's end.
- **`hold`.** 12 floats in the joint's frame: the model's x, y and z axes, then its place in metres.
- **The kit's part.** Loading the unit's package, showing and hiding it, and a fallback when `kb_offReady` is 0.
- **Co-op.** Per machine: each machine hangs its own copy on the Helldiver it draws.
- **Source of the way.** Dual Pistols by endeavourxj (Nexus 19716) hangs its left pistol's attachments this way. It
  was read as method; none of its code or assets is used. The engine calls are HellForge's named functions.
- **First user.** Lappland 0.8.3's left sword (`left_sword` 2 keeps the per-frame way). Played by Yui: it works.
- **A copy of a game unit.** `KbOffCopyPut(&copy, sourceUnit, herUnit, joint, hold)` hangs a copy of one of the
  game's units with what hangs on it (a weapon and its attachments, two levels). The original is hidden meanwhile.
  `KbOffCopyLoose` puts it away and shows the original. Hoshino 0.5.38's two guns use it: her primary in her left
  hand in Assault with her pistol out. A look only: the copy does not fire. Played by Yui (0.5.41, 0.5.42): the gun is in
  her hand and physics does not pull it away; an AR-59 Suppressor's 3 attachments were copied with it; in first
  person it hangs on the first-person arms.

## The wallet (kb_wallet.h)

Requisition, samples and medals belong to HellForge's profile. A change made in the game alone is lost at the next reply
from the session's backend. These calls go through requests it takes, so they stay.

| Call | What it does |
|---|---|
| `KbWalletInit()` | Readies balances and payments. 0 on another build of the game. |
| `KbBalance(mix, &at)`, `KbRequisition()`, `KbCommon()` | What the player holds, or -1 when it can't be read. |
| `KbPaySend(currency, amount)` | Sends one payment and returns what it asks for. One at a time. |
| `KbPayAnswer()` | 0 while waiting, 1 paid, -1 refused with nothing taken. |
| `KbRewardInit("myModReward")` | Readies rewards, under a name of the mod's own. |
| `KbReward(mix, amount)` | Owes an amount, paid with the next mission report. |
| `KbRewardClear()` | Forgets what is owed. |

- **Payments:** requisition in steps of 10 and common samples in steps of 10, at most 5,000 and 1,000 at once. On the game
  thread only. A larger price is paid in parts: keep each paid part, as Shared Mods' shop does.
- **Rewards:** any of the five currencies, up to the player's limit for each. Forge Credits and EXP can't be given.
- **Co-op:** a payment is the local player's own. A reward is paid on the machine whose game builds the mission report.
  Not yet tested with other players.
- **When HellForge has its own calls for this,** change this header and not the mods.
- **Users:** Shared Mods' shop (payments), the Hina boss (rewards).

## The shared hit hook

HellForge chains at most 16 hooks on one function, and every kit hooks the hit calculation (game.dll+0x129DC30). So the
kits share one set of hit hooks (`kb_hits.h`):

- The first kit to call `HitsInstall` hooks the three hit functions and hosts a hub.
- Each later kit finds the hub through a named mapping (`Local\yui.kitbase.hits.<pid>`) and adds its before, after and
  emission steps. The game's code runs once; each kit's steps run in its own DLL with its own state.
- A hub of another layout makes a kit hook by itself.
- `hooks.tsv` in a session's logs lists each hooked function's chain.

`kb_nocollide.h` turns off collision between two actors (a held enemy and the kit's Helldiver) through the physics pair
check.
