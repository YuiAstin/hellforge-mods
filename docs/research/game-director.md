# The game director: patrols, reinforcements, outposts and awareness (game build 25480438)

<!-- diataxis: reference -->

The HiveMind director at `[game+0x3326D10]` spends difficulty-row budgets on eight spawn channels; patrols, reinforcements and outposts each have a hookable function, and HellForge already edits most of its tables.

Tags: **[played]** proven in game by a mod or probe; **[code]** read from game.dll (here, or in HellForge / HD2Runtime static research); **[guess]** inference; **[other mod]** seen in a third-party mod; **[web]** players' public measurements. All RVAs are game.dll unless marked exe.

## What to read first

- **Tune numbers, no code:** the difficulty row (`HfDifficultySettings`, [below](#the-difficulty-row)) and HellForge's `EnemyLimits` rows. Both apply from the next mission, host only.
- **New enemies or squads:** HellForge's `add_enemy`, `add_enemy_squad`, `add_enemy_swap` (SDK 17, its `docs/modding/enemies.md`).
- **Change behaviour live:** hook a channel's function ([Hooks](#functions-to-hook-or-call)). Lost Contact's `set_destination` hook is the proven pattern.
- **Change what enemies know:** perception and behaviour records, in [ai-modding.md](ai-modding.md) and `mods/lost-contact`.
- Everything runs on the host. Gate writes on solo or host.

## The pieces

| Piece | Where | What it does | Tag |
|---|---|---|---|
| HiveMind manager | `[game+0x3326D10]` (`hf_global_HiveMindManager`) | The mission's director state, countdowns and compiled squad lists | [code] |
| HiveMind component | component 212, 0x43C bytes; `HiveMindOf` 0x506580 | The mission's authored director multipliers (`HfHiveMind`) | [code] |
| EnemyDirectorTick | 0x94EB90 (one ~17 KB function; called from the world update at 0x57308C) | Patrols, travellers, stragglers, convoys, air support; copies the difficulty row each frame (0x94FE02) | [code] |
| PatrolClock | 0x959740 | Frame time × HiveMind progress and player multipliers; taken off the patrol timer | [code] |
| PickPatrolComposition | 0x959950 | Picks a patrol squad from HiveMind +0x3A538 | [code] |
| SpawnSquad | 0x953580 | Every squad spawn: patrols, spawners, bug holes, dropships, outposts | [code] |
| DirectorSpawnAllowed | 0x952EB0 | The roaming gate (70) and spawn gate (448) | [code] |
| PickEnemy | 0x953150 | One enemy of a family by weight at the mission's tech level and planet tags | [code] |
| Encounter request | 0x957390 (callers 0x8F7E11, 0x8FB01C, inside 0x8F6990) | Spawns an encounter entity at a position and raises awareness | [code] |
| EncounterUpdate | 0x8B8A20, manager `[game+0x3326618]` | Turns encounters into reinforcements | [code] |
| PickReinforcementComposition | 0x957E10 | A reinforcement squad (family 4) for a position | [code] |
| DispatchReinforcement | 0x8B7900 | Sends it by dropship or breach; returns a delay | [code] |
| GuardForceUpdate / FillOutpost | 0x9110E0 / 0x90E150; outposts `[game+0x33265C0]` | Fills outposts from map-guard squads, spending the guard budget | [code] |
| AiSpawnerUpdate | 0x7F7820, manager `[game+0x33265C8]` | Fabricators, ship spawners, breach spawners | [code] |
| BugholeUpdate | 0x857F90, manager `[game+0x33267B0]` | Bug holes | [code] |
| SquadTransportUpdate | 0x6864D0, manager `[game+0x3326CC0]` | Dropships and the squads they carry | [code] |
| AiEnemyBudgetDespawnPass | 0xA2C030 (world update calls it at 0x572C69) | Despawns far enemies once many are alive | [code] |

The world update (0x571250) runs the component updates every frame. The names come from HellForge's `sdk-reference.md`, which credits HD2Runtime's `spawn-channels-dev10` research.

## Spawn reasons and squad families

SpawnSquad takes a spawn reason. Its names are a pointer table at 0x2142590 [code]:

| Reason | Name | Family (descriptor +0x20 + 0x10 × (family − 1)) | Consumer | SDK kind |
|---|---|---|---|---|
| 0 | Guard | 2 (every row empty) | 0x94E580 | `HF_SQUAD_GUARD` |
| 1 | Patrol | 1 | 0x959950 | `HF_SQUAD_PATROL` |
| 2 | GuardForce | 3, map guards | 0x90E250 | `HF_SQUAD_OUTPOST` |
| 3 | Encounter | 4, reinforcements | 0x957E10 | `HF_SQUAD_ENCOUNTER` |
| 4 | ProducedFighter | none | spawners [guess] | none |
| 5 | Convoy | 7 | 0x868840 | `HF_SQUAD_CONVOY` |
| 6 | Convoy_Defending | none | not traced | none |
| 7 | Border_Travelling | 5, travellers | 0x95AAE0 | `HF_SQUAD_BORDER` |
| 8 | Straggler | 6 | 0x95B250 | `HF_SQUAD_STRAGGLER` |
| 9 | Airsupport | 8 | 0x95C110 | `HF_SQUAD_AIR_SUPPORT` |
| 10 | BattleSquad | none | not traced | none |

- HellForge's `ExportDirector.py` and `enemy_limits.c` disagree on reason numbers 2, 7 and 8. The table follows the name table [code].
- Every squad but an outpost's spawns a bodiless leader entity, type `0xF5252BE8F520F3D8` (`enemy_squads.c`, squad row +0x100) [code]. Lost Contact found the same type leading roaming patrols [played].

## The difficulty row

`HfDifficultySettings`, 0x330 bytes, levels 1 to 10 (11 with `add_difficulty`). `hf->difficulty_row(level)` returns it. Without level 11 the game keeps 19 copies; HellForge's live edit mirrors them.

| Field | Offset | Level 10 | Read | Tag |
|---|---|---|---|---|
| `outposts[20]` | +0x34 | per size and faction | at map generation | [code] |
| `encounter_points` | +0xE4 | 600 | squad budget of patrols, drops, breaches | [code] |
| `guardforce_points` | +0xE8 | 600 | outpost guard budget | [code] |
| `tech_level` | +0xEC | 10 | which roster weight column is used | [code] |
| `spawner_cooldown` | +0x104 | 1.5 s | shared spawners' waves | [code] |
| `patrol_interval[3]` | +0x2A0 | 65 / 78 / 75 s (Terminids / Automatons / Illuminate) | every frame | [code] |
| `patrol_cap[3]` | +0x2AC | 41 / 39 / 48 | every frame; HiveMind scales it | [code] |
| `traveller_interval[3]`, `traveller_cap[3]` | +0x2E0, +0x2EC | 130 / 160 / 90 s; 12 / 4 / 6 | unverified | [code] |
| `straggler_interval[3]`, `_batch[3]`, `_cap[3]` | +0x2F8, +0x310, +0x31C | 5 s; 32; 60 | unverified | [code] |

- The patrol interval goes down to 0.1 s: PatrolClock only counts down, with no floor [code].
- No array is sized by `patrol_cap`; the patrol gate (100) stops patrols first [code].
- `add_difficulty`'s `patrol_frequency` divides the interval and `patrol_cap` scales the cap, up to 4×. Level 11 played in HellForge's 1,000-enemy performance tests [played].

## The HiveMind manager

`[game+0x3326D10]`. Offsets read in code, here and in HellForge:

| Offset | What | Tag |
|---|---|---|
| +0x650 → +0xF9 | the mission's level (u8) | [code] |
| +0x680 | HiveMind entities present (0: none) | [code] |
| +0x6B0 | the mission's HiveMind entity; `HiveMindOf` gives its settings | [code] |
| +0x36C0 | queued enemies, which the patrol gate adds | [code] |
| +0x399E2 | a byte EnemyDirectorTick checks before its last step | [code] |
| +0x3A370, +0x3A374 | two encounter timers; a new encounter sets +0x3A374 to 5.0 s when both are spent | [code] |
| +0x3A378 | the last encounter's position (3 floats) | [code] |
| +0x3A538 | compiled patrol squads (family 1) | [code] |
| +0x41138 | compiled map-guard squads (family 3) | [code] |
| +0x432F8, count +0x5188C | compiled reinforcement squads (family 4) | [code] |
| +0x518B4 | the guard budget left | [code] |
| +0x518BC | the mission's faction: 2 Terminids, 8 Automatons, 4 Illuminate | [code] |
| +0x51948 | the mission timer: +4 ran out, +6 paused (`freeze_mission_timer`) | [played] (Commando Plus) |
| **+0x51950** | **the awareness counter** (u32), see below | [code] |

## Patrols

1. EnemyDirectorTick reads each faction's interval and cap from the row every frame [code].
2. PatrolClock (0x959740) scales the frame time by `HfHiveMind` +0x1DC (progress), +0x1F0 (players) and +0x204, then it comes off the timer [code].
3. At 0, the patrol gate (0x9514ED) compares squad + queued + living AI characters (`[game+0x3326D18]` +0x1C) with 100 [code].
4. PickPatrolComposition picks the squad; SpawnSquad spawns it with its leader [code].

What the probes saw:

- A roaming patrol's leader spawns every 30 to 40 s, 100 to 120 m from the player. Its destination is set at spawn within 45 m of the player [played] (Patrol Route Probe, Lost Contact 0.4.0).
- The game re-aims patrols through `set_destination` 0x5B36C0 `(NULL, entity, &pos)`. Hooking it to bend the aim works [played] (Lost Contact `pass_by`).
- Sending a patrol member elsewhere with `set_destination` works; the game re-aims it within seconds [played] (Lost Contact `resend`).
- Navigation records: `[game+0x3326418]`, map +0x30, records +0x50, 0xA8 each; +0x10 active, +0x54 position, +0x60 destination [played].
- EnemyDirectorTick's tail compares squared distances 2,500, 22,500, 90,000 and 10,000 (50, 150, 300 and 100 m), between 0x9527DF and 0x952AAE. Their roles are not traced [code].

Players' measurements, older patches: a patrol targets about 125 m from a player (90 to 140 m). Players over 75 m apart each get their own patrol timer. A finished primary objective makes patrols 33% more frequent. Outposts destroyed make them up to 25% more frequent [web].

## Reinforcements, encounters and breaches

The chain, read from code:

1. An alerted enemy's behaviour calls 0x8F6990 (callers 0x39F58F, 0x4B023D..0x4B03E6, 0x5E5199). It takes a record with a cooldown (+0x94) and charges (+0xA0, decremented per call) [code]. That this is the flare / shriek call is a [guess].
2. 0x8F6990 calls the encounter request 0x957390 `(director, &out_entity, position, params)` [code]. It refuses unless 0x957140 finds a live player, and unless `params+0x20` or the HiveMind setting byte +0x435 is set.
3. The request spawns an encounter entity, type `0xB04D927AFB137B9B` (0xFDC140), and writes its id to `*out_entity` [code].
4. It adds 1 to the awareness counter (+0x51950), replicated as network property `0xF240D450` (0xFD97E0) [code].
5. It stores the position at +0x3A378 and may start the 5 s timer at +0x3A374 [code].
6. EncounterUpdate (0x8B8A20) picks a reinforcement squad (0x957E10) and dispatches it (0x8B7900): a dropship, a bug breach or an Illuminate ship. The returned delay goes into the encounter's record +0x24 [code].

- `HfBugholeEvent` (`HF_ON_BUGHOLE`) reports bug holes closed, on every machine [played] (Commando Plus outpost caches).
- A breach's emission radius and spawner queue sizes are HD2Runtime's `breach.*` and `spawner.*` fields: offline-proven, not played [other mod].
- Component capacities in the dump: `encounter` 8, `reinforcement_location` 16, `ai_alert` 512, `bughole` 64, `ai_spawner` 128, `squad_transport` 32, `guard_force` 96, `guard_force_detector` 128, `detector` 512 [code].
- Further component names with no traced role: `encounter_ramp_up`, `wave_encounter_trigger`, `objective_encounter_trigger`, `ghost_squad`, `spawn_on_players`, `prespawn_location`, `AiAlertComponent`, `DetectorComponent` [code].

## Awareness: the director's "heat"

The director keeps a stealth level, which drives the infiltration music.

- **Level:** 0x958FA0(director). It returns -1 unless +0x680 > 0 and the HiveMind setting byte +0xBC is set. Otherwise it returns the highest `i` (0 to 4) whose threshold `HfHiveMind` +0x9C + 4i (u32) is at most the counter +0x51950 [code].
- **Raised by:** each encounter request (0x957390), and 0x957BF0 (+1, no direct callers: a function-pointer path) [code].
- **On a rise:** sound event `0x630899D4`, then 0x957C90 sets the music state `music_infiltate_awareness_level` to `_01`.. `_05` [code].
- **Read by:** 31 call sites: the AI spawners (0x7F7AE9..0x7FA1E1), EnemyDirectorTick, the patrol code (0x959078..0x9597AD) and 0x95D576 [code]. So spawners and patrols change with the level [guess: how].
- Which missions set +0xBC is not known. It may be only some mission types [guess].

## Outposts and map guards

- An outpost is a GuardForce record: `[game+0x33265C0]`, count +0xC, records +0x48, 0x2B8 each; +0x2A8 size (1 small to 4 stronghold), +0x2AB active [code].
- GuardForceUpdate (0x9110E0) calls FillOutpost (0x90E150) when an outpost needs guards. It draws family 3 squads and spends HiveMind +0x518B4 [code].
- Outpost squads hold pool counts of 999. An enemy without a `Behavior` record takes no guard place [code].
- Enemies standing at ease (destination on themselves) mark outposts well enough to route patrols between them [played] (Lost Contact patrol mode).
- A destroyed outpost's spawners stream out and can read as destroyed at mission load or end; Commando Plus 0.3.2 filters that [played].

## Gates and despawning

HellForge's `EnemyLimits` row per level edits these code constants (`enemy_limits.c`) [code]:

| Limit | Site | Game's | Bounds |
|---|---|---|---|
| Patrol gate | 0x9514ED | 100 | patrol squad + queued + living AI characters |
| Roaming gate | 0x952F56 | 70 | shared spawners, travellers, stragglers, less breach and fabricator enemies |
| Spawn gate | 0x952F62 | 448 | every non-patrol spawn, against `[game+0x33264D8]` +0xC |
| Despawn pass | 0x572C51 | on, from 100 | one enemy a pass; any enemy from 110 |
| Despawn distance | 0xA2C0BC | 150 m | far enemies go first |

- About 400 living enemies overflowed the navmesh edge batch and 545 the entity table. HellForge's engine fixes lift both [played] (HellForge's performance tests).
- Players' measurement: patrols despawn 175 m or more from the nearest player when out of combat [web].

## Rosters, squads and picks

| Table | Where | Layout | Tag |
|---|---|---|---|
| Roster descriptors | Terminids 0x21CBD60 (45 rows), Illuminate 0x21CE910 (46), Automatons 0x21CBCB0 (61), shared 0x21CB3C0 (12), 0x21CB890 (27), 0x21CB470 (1) | `{rows, count}` at +0; rules at +0x10; families at +0x20 | [code] |
| Roster row | 0x80 bytes | +0 family key; weights for tech levels 1 to 10 at +0x30; planet tags need/exclude at +0x58 | [code] |
| Composition (squad) | 0x118 bytes | 8 groups of {family key, count, emission time} from +0; weight +0xE0; cost ×+0xE4; post-schedule +0xE8; tech +0xEC..+0xF0; players +0xF4..+0xF8 | [code] |
| Replacement rule | 0x30 bytes | a unit swapped for another under a tag | [code] |

- A squad's groups total at most 32: the AI squad queue holds 32 entries (`[game+0x33265A0]`, record +0xC08, count +0x2508). A 33rd crashed the game [other mod] (HD2Runtime's research).
- A family with no weighted row at the level hands SpawnSquad a null enemy and crashed at 0x9530F5. HellForge's `spawn_guards.c` now guards it [code].
- The mission loads only enemies with weight above 0 at its level (0xABD6AC). Raise a weight from 0 only aboard the ship [code].
- Director tags (`BugPredators`, `GM_BotAssault`, ...) are listed in HellForge's `docs/modding/enemies.md` [code].
- Two summons are immediates in ability code: the Impaler (333) and the Alpha Commander (463), via 0x11C8230. HellForge's `EnemySummon` rows edit them [code].

## Perception and aggro

The director decides what spawns and where it walks. What an enemy does once it senses a player is the perception and behaviour layer.

- Perception `[game+0x3326548]` and behaviour `[game+0x3326740]` records are in [ai-modding.md](ai-modding.md) [played].
- Bots, bugs and Illuminate off sight keep their target for 40 s and more. Removing the player's perception entries and clearing the target (behaviour +0x18, +0x78, +0x98) makes them lose the player [played] (Lost Contact break contact).
- Sensors in the dump: `SensorEye` (384), `SensorEar` (256), `SensorDanger` (256), `SensorProximity` (64) [code]. Hearing and danger sensors are unmapped.

## Functions to hook or call

| Want | Hook or call | Tag |
|---|---|---|
| See or veto any squad spawn | SpawnSquad 0x953580: reason, composition, position | [code] |
| Change which enemy a family gives | PickEnemy 0x953150 | [code] |
| Patrol pacing | PatrolClock 0x959740 (scale its return) | [code] |
| Pick a different patrol | PickPatrolComposition 0x959950 | [code] |
| Patrol routes | `set_destination` 0x5B36C0 | [played] |
| Breach and drop control | encounter request 0x957390; PickReinforcementComposition 0x957E10; DispatchReinforcement 0x8B7900 | [code] |
| Awareness level | read 0x958FA0, or the counter at HiveMind +0x51950 | [code] |
| Outpost guards | FillOutpost 0x90E150 | [code] |
| A spawn gate per frame | DirectorSpawnAllowed 0x952EB0 | [code] |
| Know what spawned | `HF_ON_SPAWN` (leader type `0xF5252BE8F520F3D8`, encounter type `0xB04D927AFB137B9B`), `HF_ON_BUGHOLE`, `HF_ON_KILL` | [played] for the leader |

Pin every hook with `code_matches`, as Lost Contact does. HellForge's `sdk_functions.h` holds the reviewed prologues of PatrolClock, PickPatrolComposition and PickReinforcementComposition.

## Open questions

- What sets the awareness thresholds (`HfHiveMind` +0x9C..+0xAC) and the enable byte (+0xBC) per mission, and how spawners and patrols use the level.
- Whether 0x8F6990 is the bot flare, the bug shriek and the Illuminate call alike, and which behaviours call it.
- What `encounter_ramp_up`, `wave_encounter_trigger` and `ghost_squad` do.
- The patrol spawn-point search: what the 50, 100, 150 and 300 m tests in EnemyDirectorTick choose.
- How the players' "areas of influence" (+50% patrol rate near objectives) map to PatrolClock's three multipliers.
- Reason numbering: HellForge's notes give 2, 7, 8 for the roaming gate; the name table makes 2 GuardForce.
- None of the HiveMind multipliers (`HfHiveMind` +0x1F0..+0x3B8) is proven in game.

## Mod ideas

| Idea | How | Tag |
|---|---|---|
| More or fewer patrols per mission | `patrol_interval` / `patrol_cap` on the row; or scale PatrolClock's return | API [code]; Hell Forge level [played] |
| Patrols walk past, not onto, the player | Lost Contact's `pass_by` | [played] |
| Patrols between outposts only | Lost Contact's patrol mode | [played] |
| Breach control: cooldown or cap | Hook 0x957390; refuse while a mod timer runs, or count per minute | [code] |
| "No reinforcements while stealthy" | Refuse 0x957390 until the player fired or was sensed | [guess] |
| A visible heat meter | Read 0x958FA0 or +0x51950 each second; draw it in a HUD | [code] |
| Heat that decays | Lower +0x51950 over time (host), so awareness falls | [guess] (replication) |
| Spawn types per mission | `add_enemy_squad` with `with_tags`, or a SpawnSquad hook that swaps the composition by mission | API [code] |
| Garrison Tweak: guard types per outpost | `HF_SQUAD_OUTPOST` squads; or FillOutpost's composition | [code] |
| Commando-style "behind the lines" | Lower `encounter_points`, raise `guardforce_points` | [code] |
| Night battles: lower detection | SensorEye range via `set_live`, spawn-time | [played] for sentries |
| Corpse and crowd performance | Despawn pass on, nearer distance (`EnemyLimits`) | [code] |
| A horde mode | Patrol interval near 0.1 s, high caps, higher gates; needs HellForge's performance fixes | [played] (HellForge's 1,000-enemy test) |
| Call reinforcements on purpose (a bait stratagem) | Call 0x957390 at a beacon's position (host, game thread) | [guess] |
