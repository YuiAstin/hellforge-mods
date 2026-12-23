# Boss AI: attack cadence and a behaviour of its own

<!-- diataxis: reference -->

How a SEAF trooper (`0x75F7E96AF7DCD303`) decides when to attack, which timers slow it down, and how a mod can make it
act more often or decide for itself. Game build 25480438; addresses are `game.dll` RVAs. Tags: [code] read from the
game's code; [data] static rows or SDK mappings; [played] proven in game (from earlier notes); [guess] inferred.

Used by: [the Hina boss](../hina-boss-design.md). Related: [ai-modding.md](ai-modding.md) (sentries, the same behaviour records), [enemies.md](enemies.md) (behaviour,
perception and navigation records, statuses, stagger), [animation-system.md](animation-system.md) (the SEAF's machine).

## Answers first

- **Attacks are not chosen by the behaviour.** A second layer, the `AiEnemy` system, picks them. The SEAF has an
  `AiEnemyComponentData` record, so it runs this layer like the enemies do. [code, data]
- **The menu comes from the behaviour id.** Each decision asks the behaviour for a table of up to 16 option rows
  (ability, range, facing cone, cooldown). The rows are static in `game.dll`. [code]
- **Acting more often, per entity:** write the boss's `AiEnemy` instance each frame: decision timer +0x34 = 0 and the
  16 option cooldowns +0x9C.. = 0. No hooks needed. [code; untested]
- **Its own choices, cheapest route:** hook the SEAF behaviour's options function and return your own rows for the
  boss only. The game still turns, aims, animates and times the moves. [code; untested]
- **The SEAF's behaviour id is not readable from code alone.** The tables holding its abilities 2317 and 2330 belong
  to behaviours 615, 616, 630 and 631. The AI Compare Probe will read the real one. [code for the candidates; guess]

## The layers

| Layer | Manager | Per entity | Runs |
|---|---|---|---|
| Behaviour | `[0x3326740]`: map +0x40, records +0x60 of 0x1F8 | record +0 the behaviour id; P = record + 8 (P+0 stage, P+0x10 target entry, P+0x60 perceiver, P+0x70 has-target) | `BehaviourUpdate` 0x472F60 / stage 0x48EE50 / event 0x4966D0 [code] |
| AiEnemy | `[0x33266C8]`: map +0x2330 (keys, capacity +0x2338, empty key +0x233C, multiplier +0x2340), entity infos +0x2348, instances +0x2350 of 0xA50 | the instance (below); a second 0xC0 record at +0x2358 | per entity 0xAA96F0; the option picker 0xAA42D0 [code] |
| Ability | `[0x3326640]`: records of 0xE0 | +0 id, +8 elapsed, +0xC speed, +0x10 running | `StartAbility` 0x7CAF40, update 0x7C8840 [played] |

- The map has the same layout as the faction map, so the kit base's `Lookup(mgr + 0x2330, entity, ...)` finds the
  instance index. [code]
- 0xAA42D0 is the only caller of the options dispatcher 0x4A0F00. A unit whose attacks come from option rows, like
  the SEAF, runs this picker. [code]
- The picker reads the behaviour's target (P+0x10), perceiver (P+0x60) and has-target (P+0x70). It talks to the
  behaviour through events: `0x843930(behaviours, entity, hash, flag)` hands an event hash to 0x4966D0 with
  authority, or sends it otherwise. [code]

## How a decision runs (0xAA42D0)

1. **Gate.** The decision timer only counts while no ability runs (`0x4A40C0`: ability record +0x10 is 0) and the
   reaction state +0x11C is 0. A new target sets +0x11C = 7; 0x7E9880 then plays reaction abilities first. [code]
2. **Tick.** Instance +0x34 counts down by dt. At 0 it resets to `0.9 + 0.2 × rand` seconds. [code]
3. **Menu.** `0x4A0F00(ctx, behaviour id, weights, &count)` returns the row table and writes one weight per row.
   Weight 0 means "not now" (no sight, no ammo and similar). [code]
4. **Filter.** A row is skipped when its weight is 0, its cooldown slot is above 0 or its shared token is busy. It
   is also skipped when a position (the target's [guess]) lies in a live area zone of the row's zone id. [code]
5. **Pick.** The best `weight + jitter (±0.001)` wins, optionally checked against the row's range. Its index goes to
   instance +0x24. [code]
6. **Execute.** Each frame the chosen row waits until the target is within its range and facing cone, then starts
   the ability. [code]
7. **After.** It sets the cooldowns, token and zone, stores the row in +0xDC, clears +0x24 and sets the timer +0x34
   to 0. The next decision comes as soon as the ability ends. [code]

So the real cadence is: ability length, then the next frame's pick, limited by the row cooldowns. The 0.9 to 1.1 s
tick matters only while nothing is ready. [code]

### The option row (0x60 bytes)

| Offset | Field | Use |
|---|---|---|
| +0x00 | ability id | started on the unit |
| +0x04 | kind | 0: `StartAbility(mgr, entity, id, 1, 1.0)`; 1: `0x7CB340` with the target and its position; 2: a weapon-ability start through the ability record (+0x20 target) [code; kinds 1/2 guess] |
| +0x08 | type | 0xD runs an extra check (0x7F2A20); 0xC/0xD get special handling after the start [code] |
| +0x0C / +0x10 | range min / max (m) | max 0: no limit [code] |
| +0x14 / +0x18 | facing cone min / max (degrees, from 0x7EEFE0) | max 0: no limit [code] |
| +0x1C / +0x20 | distance band for the cooldown | both 0: cooldown is rand(+0x24, +0x28) [code] |
| +0x24..+0x30 | cooldown min/max at the near end, min/max at the far end (s) | lerped by distance [code] |
| +0x38 | cooldown group hash | non-zero: every row of the group gets the cooldown [code] |
| +0x3C / +0x40, +0x44 | token cooldown range, token (1-7) | token shared by every AiEnemy unit [code] |
| +0x48 / +0x4C, +0x50, +0x54 | zone lifetime range, radius, zone id | registered at 0x7F0B20 [code] |
| +0x58 | repeat key | counts repeats (to 15) into an animation variable (hash `0xE725D2D1`) [code] |
| +0x5C | flags | 2: other distance; 8: no target entity; 0x10: calls 0x648920 [code] |

### The SEAF's candidate tables

| Behaviour | Table | Fire 2317 (group `0xF5EACFD8`) | Grenade 2330 | Other rows |
|---|---|---|---|---|
| 615 | 0x211DBC0, 13 rows | cooldown 1.5-2 s, cone 16° | 6-20 m, 8-14 s, zone 3 (20 m) | 2318, 2319, 2326, 2334, 2336, 2338, 2341, 2348-2350, 2411 |
| 616 | 0x2123550, 11 rows | 0.1-0.25 s, 15° | 6-20 m, 6-12 s | 2318, 2319, 2326, 2335, 2337, 2341, 2349, 2351, 2411 |
| 630 | 0x2129DE0, 15 rows | 0.1-0.25 s, to 800 m | 10-25 m, 10 s, zone 3 (40 m) | as 631, plus 2811 |
| 631 | 0x21219A0, 14 rows | 0.1-0.25 s, to 800 m | 10-25 m, 10 s | 2318, 2320, 2326, 2334, 2336, 2338-2341, 2348-2350 |

- Values are [data] (static rows). Which table is the SEAF's is [guess] until the probe reads record +0.
- 617 and 618 hold 2330 but fire 2843 / 2324 instead of 2317; 629 fires 2317 within 80 m beside 552-557. [data]
- Boss Probe saw the SEAF start only 2317 and 2330. The other rows probably carry weight 0 for it. [played; guess]

## Cadence: every timer and who can change it

| Timer | Where | Default | Mod lever | Scope |
|---|---|---|---|---|
| Decision tick | instance +0x34 | 0.9-1.1 s; 0 after each action | write 0 each frame | one entity [code] |
| Option cooldowns | instance +0x9C + 4 × row (16 floats); ticked by 0x7E67C0 | from the row | write 0 each frame, or own rows | one entity [code] |
| Row cooldowns, ranges, cones | static rows (above) | see tables | own table through the options hook; editing in place changes every unit of that behaviour | [code, data] |
| Shared tokens | manager +0x22D8 (cooldown), +0x22F4 (owner), 7 slots | the SEAF rows use none | not needed | all units [code] |
| Area zones | 0x7F0B20 list, manager +0x510, 0x18 each, count +0x1D04 | grenade 6-10 s | own rows with zone id 0 | all units [code] |
| Engage / pause cycle | instance +0 (1 or 2), +4 elapsed, +8 length | type +0xB0/+0xB4 (state 1), +0xA8/+0xAC (state 2) | instance +0 = 1 each frame, or type +0xC4 = 1 | per entity, or every SEAF [code; names guess] |
| Reaction on a new target | instance +0x11C | 7, then reaction abilities (type +0x194..+0x1C8) | leave; clearing it is untested | one entity [code] |
| Ability length | ability record +0x0C speed | 1.0 | raise for the running ability | one ability [played for slowing; guess for speeding] |
| Turning to face | `RotationComponentData` turn speed / acceleration | per type | `set_live` (SDK-mapped for the SEAF) | every SEAF [data] |
| `BehaviorComponentData` +4 task cooldown | 20 s in every record | not read by the picker | none | [code: absent from this path] |
| Behaviour re-pick, record +0x98 | sentry targeting | 0.25 / 1 s | SGD's kick | not the attack timer [guess] |

- In state 2 of the engage/pause cycle, with type +0xC4 = 0, the chosen row is dropped: the unit holds fire. The
  cycle runs only between type +0xBC and +0xC0 metres (+0xC0 = 0: no limit). [code]
- The 0.9 / 0.2 constants live in shared `.rdata` (0x23C6CCC, 0x23C685C). Do not patch them. [code]
- `StartAbility` has no cooldown of its own in its opening code; it ends a running ability first. [code, partial]

## The dispatcher tables

| Dispatcher | Table | Index | Entry |
|---|---|---|---|
| Update 0x472F60 | 0x4795C4, 693 dwords | id - 1 | offset from the image base to the case; 370 ids share the empty case 0x479592 |
| Stage 0x48EE50 | 0x493108, 693 dwords | id - 1 | same |
| Event 0x4966D0 | 0x4A0154, 693 dwords | id - 1 | same; empty case 0x4A0139 |
| Options 0x4A0F00 | bytes 0x4A359C → dwords 0x4A32D8 | id - 2, ids 2..685 | same; other ids return no rows (0x4A32A2) |

For the human-soldier family each case is one call, so every behaviour has its own hookable functions [code]:

| Id | Update (ctx, dt) | Stage (ctx, stage) | Event (ctx, hash) | Options (ctx, weights, &count) → rows |
|---|---|---|---|---|
| 615 | 0x3FAF30 | 0x3F9730 | 0x3F7170 | 0x3FB7C0 |
| 616 | 0x408400 | 0x406C00 | 0x404460 | 0x408C90 |
| 617 | 0x4154C0 | 0x413CC0 | 0x4117A0 | 0x415D50 |
| 618 | 0x421DC0 | 0x4205C0 | 0x41DF30 | 0x422650 |
| 630 | 0x441B80 | 0x441660 | 0x43F3C0 | 0x441E70 |
| 631 | 0x448540 | 0x448020 | 0x445C60 | 0x448830 |

- ctx is `{EntityInfo*, P*}`; EntityInfo +8 is the entity id. Filter on it in a `hook_ex` detour and call the
  original for everyone else. [code]
- Patching a table entry instead redirects every unit with that id. The entry is inside `.text`, a stub must sit in
  the 4 GB above `game.dll`, and the case code expects the dispatcher's frame. Hook the functions instead. [code]
- `SetBehaviour` 0x843EA0 ends the old behaviour, writes record +0, marks it replicated (0x8449B0) and enters the
  new one through the stage dispatcher. [code]

## Routes to a behaviour of its own

| Route | What it gives | Risks | Rating |
|---|---|---|---|
| A. Instance writes each frame (+0x34, +0x9C.., +0) | Same moves, far more often | None known; host only | Easiest [guess, strong] |
| B. Hook the options function, own rows for the boss | Own menu: ranges, cones, cooldowns, priorities | Rows must stay allocated (the picker keeps the pointer in +0x50); at most 16; weights above 1.2e-7; only abilities the SEAF can play animate | Best value [guess, strong] |
| B+. "Marker" rows | A row whose ability the SEAF cannot play; the `StartAbility` hook catches it and runs a mod attack | An unplayable ability did nothing in Boss Probe; untested as a marker | Strong [played for "does nothing"; guess] |
| C. SetBehaviour to another family id (616, 630, 631) | Another stock menu (faster fire, longer range) | Id is replicated; family functions may expect parts the SEAF lacks | Medium [guess] |
| D. Hook the behaviour update (e.g. 0x3FAF30) for the boss | Own stage machine, movement and target | Attacks still come from the picker; skipping the original drops target refresh | Medium [code; guess] |
| E. Skip the picker 0xAA42D0 for the boss and drive it all | Full control: target `0x4AF4E0`, destination `0x5B36C0`, `StartAbility` 2317/2330, mod attacks | Loses strafing, speed states, events and animation variables; most work | Last resort [guess] |
| F. SetBehaviour to an enemy's id | Its menu | Its abilities do not animate on a SEAF; its functions may read missing components (crash) | Avoid [played: enemy abilities do nothing; guess] |
| G. HellForge `add_behaviour` | Bases 645 (Pelican turret) and 667 (Pelican transport) only | Ids from 694 have no options case (HellForge does not patch 0x4A0F46): no attacks; 667 flies | Unusable [code] |

All of these run on the machine with authority (solo or host). Gate on `is_authority`. [code]

## Another way: no game AI at all (read from Patchouli Knowledge Boss)

Patchouli Knowledge Boss 1.1.1 (hatano kokoro, https://github.com/1813644081/Patchouli-Knowledge-Boss) is a finished
boss for this build. Its source was read as method: it has no licence, so none of its code or assets may be used. Its
author played it solo to the end; co-op is not confirmed. All of it is their code's word: not tried by us.

| Need | Their way | Boss Probe 2.1.8 [played] |
|---|---|---|
| No game AI | `BehaviorComponentData.behavior_id` = 0 on the boss's own entity. Our dispatch tables fit: they index id - 1, so 0 has no case. `StartAbility` is refused for the abilities left over (1733 to 1751) | `SetBehaviour` 22 (idle) and the AiEnemy update skipped for her alone; stuns, staggers, pushes and downs refused |
| Base | A copy of the Elevated Overseer with a unit of its own, and the Watcher's record of component 318 (no ground mode), so it hovers | The SEAF trooper on Hina's own unit, with the same component 318 from the Watcher |
| Animation | Joint rotations sampled from Blender clips, written after the engine's animation step (`helldivers2.exe+0x1B0670`), then `UpdateUnit`. Joint positions too, for a body shaped unlike the donor's | Her own rig and state machine from the mod's data (Hoshino's left arm uses this same step [played]) |
| Moving | A horizontal velocity written to the MotionManager's input rows just before `MoveObject`: pointer at +0x48C0, 0x1C bytes each, the velocity at +0x10; only when the source row's mode (+0x1C) is 4. The game resolves walls. `SetVelocity` alone did not move it | Slid: position and source written after `MoveObject`, the record's velocity zeroed. The input row did not move her: off the ground in mode 4 the game zeroes it |
| Height | Its own hover height written to position and source after `MoveObject` | The same, 4 m over the ground under her next spot (raycast) |
| Target | Nearest living player, with a bonus for the current one so that it does not flicker | The nearest of the player and the enemies within 60 m |
| Attacks | A clock of its own for each phase; every round, blast and warning is spawned by the mod | The mod: glide, hold still, one attack, glide on |
| Taking hits | The donor's hit volumes kept. Zones of 16 times the boss's health, none fatal, each passing 0.7 to 1.0 to main health. `ApplyDamage` hooked for phases, invulnerable moments and the last stand | A twentieth of every hit |
| Despawn | `RemoveEntity` and the budget's despawn refused while it lives | Not handled |
| Spawning | `add_enemy` with a group of its own; a squad placed at a landmark | `RequestEntitySpawn` |
| Banner | Its own line in the HUD's alert queue for phases | None |
| Co-op | The host's pose, phase and height shared a few times a second (`share_set`); the others ease to it | Solo or host |

Boss Probe 2.1.8 also established [played]:

- **Turning:** `0x61E440(rotations [0x33264A0], entity, quat)` sets a unit's turn and it holds. A turn written on the unit alone is undone.
- **Hits on a model of your own:** two resources are found by the unit's name. `physics` is the body that carries it; `ragdoll_profile` (`0x1D59BD6687DB6B33`) holds the per-limb bodies that bullets and blasts meet. Copy both under the new name, in the archive the model is in. Without the second, rays meet the unit but nothing hurts it.
- **Shots of its own:** `hf->spawn_projectile` fires as the local Helldiver, whom those rounds never hurt. `FireProjectile` with the boss as the entity, and `RequestExplosion` with it as source and owner, do hurt him. The helper's first call still loads the packages.

## A character of your own as the boss

What Boss Probe 2.2 to 2.4 established on top of the table above. All [played] unless tagged.

### Her model and hit box

| Need | What works |
|---|---|
| A model that does not replace every SEAF | Rename the exported unit to a name of your own after each export; the entity copy names that unit |
| Size | The scale of the `boss` joint in the animation source. Joints and hit bodies follow it; clip positions need the same factor |
| Hit bodies that fit | The `ragdoll_profile` holds 23 shapes (11 boxes, 12 capsules), each in its joint's frame. Changing only their numbers, as `replace` entries over the player's own copy, fits them to another body |
| Bodies per part | Head, torso, hips, arms, hands, legs, feet. Cloth and hair are covered by widening the box of the joint they hang from |

- Check the fit with rays, not rifle shots: cast a grid with the raycast and print which body each ray meets.
- Three kinds of body answer on her unit. Filter `0x5C02DA8F` is the limbs (hits land here), `0x19DC4F24` the movement
  capsule, `0xD5B33D56` one volume larger than the whole test grid that bullets pass.

### Hit markers

- The crosshair marker needs all of these: an amount above 0, a living target, the event's credited peer (dwords 6 and
  7) equal to the local player's, and the dealer being the weapon in hand. [code]
- It shows only while aiming down sights. From the hip the HUD's mode is 1 and it returns at once, for every enemy.
- Hits on the boss arrived with no peer credited, so no marker showed. Filling in the local player's peer in a
  `ConsumeDamageEvent` hook fixes it. Each machine does this for its own player. [guess for co-op]

### Shooting

- A pattern is a row: volleys, shots a volley, time between, round, and whether the aim is locked or follows.
- Slow straight rounds of the mod's own (22 to 50 m/s) can be seen and dodged; a rifle's cannot.
- A boss's own rounds hurt players only when `FireProjectile` names the boss as the shooter.

### Throwing a Helldiver

- **Limp:** `0xA747D0(controller, NULL)` starts action 100, the game's ragdoll. The controller is `[0x3326D20]` +
  0x53DD48 + index x 0x1238; its +0x398 is the Helldiver's entity. It answers 0 when seated, down or already limp.
- **Thrown:** `0xBEE440(unused, entity, velocity)` sends `rpc_ragdoll_set_velocity` to every machine. 13 m/s up is 9.1 m.
- The Helldiver lands, gets up and is controllable again by itself.
- It is not a knockdown: the hit result's +0x1E is not involved, so what stops knockdowns does not stop it.
- HellForge can move the controller, so read its offset and stride from the game's own call at 0x63BB19.
- Only a Helldiver of the same machine: in co-op each player's own machine has to start theirs. [code]
- `rpc_set_ragdoll_enabled` is not this. It turns the movement body on or off, for seats. [code]

### Testing without a person

- The Game Bridge's command file is read only up to 16 KB: empty it before it grows past that.
- Spawn after the drop pod has landed; before that "20 m ahead" is in the sky.
- The game sometimes crashes at start inside the NVIDIA driver (`nvwgf2umx.dll+0x236798`), 4 of 16 launches, also
  before any of these changes. Start it again.

## Other boss needs

| Need | Route | Status |
|---|---|---|
| Stun immunity | Raise `StatusEffectReceiverComponentData` stun min/sure buildup (+1560/+1564, SDK-mapped for the SEAF), or refuse in a hook on `ApplyStatus` 0x699E40 | [data] / [code] |
| Stagger immunity | Refuse the hit reaction `0x941A20` for the boss; it is what interrupts abilities through `0x7CB610` | [guess, strong] |
| No knockdown | Clear the hit result's +0x1E at the hit hooks | [played on the player] |
| Ignore other targets | Install the player's perception entry with `0x4AF4E0` and blank other entries' sense bits (+0x4C) | [played on sentries and Lost Contact] |
| Fire sooner after turning | Raise turn speed; or own rows with a wider cone (+0x18) | [data] / [guess] |
| Aim at the player | Rows fire only inside the cone; the arm follows `aim_target` (constraint target, animation-system.md) | [guess] |

## To test

1. **AI Compare Probe:** read the SEAF's behaviour record +0. Expect 615, 616, 630 or 631.
2. **Cadence Probe:** for the boss only, write +0x34 = 0, +0x9C..+0xD8 = 0 and +0 = 1 every frame. Count 2317 and
   2330 starts a minute against a plain SEAF.
3. **Options hook:** hook the SEAF's options function; return a copy of its table with shorter cooldowns. Then add
   one marker row and catch it in the `StartAbility` hook.
4. **Log the cycle:** instance +0, +4, +8, +0x11C and type +0xA8..+0xC4 for a SEAF in a fight.
5. **Ability speed:** set the running 2317's ability record +0x0C to 1.5.
6. **Family swap:** `SetBehaviour` the boss to 631, then 630.
7. **Stagger:** hook 0x941A20 and refuse it for the boss.
