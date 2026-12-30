# The Helldiver's animation state machine, and how Gunslinger Protocol adds states

Tags: [file] seen consistently in the data; [code] from game.dll (build 25480438); [guess] inferred, needs a test.

## Summary

- Gunslinger does not use a new mechanism. It appends states to a layer, appends links and **selectors** to existing
  states, and routes existing events to them. No new events or variables. [file]
- An event entry's second word is a **link index**, or, with bit 31 set, a **selector index**. A selector picks a
  link from a range table on an expression's value. [file]
- Gunslinger's file was built on a **newer game build** than the offline install. Some differences are game updates,
  not the mod: 35 clip ids it references do not exist offline. Never load its file on this build. [file]
- The game sends animation events through a unit interface the game reads from one global. A HellForge mod can call
  the same slot to send its own event, for example for a Mostima cast. [code]

## 1. What is the mod and what is the game update

| Change | Layers | Whose | Evidence |
|---|---|---|---|
| Pistol stance states, aim/dodge rerouting | 2, 3 | Gunslinger [file] | uses its own clips; keyed on `weapon_selected` 1 to 9 |
| A full copy of each layer's states, entered on vehicle-enter events | 2, 3, 5 | Gunslinger [guess, strong] | copies keep vanilla routing, vanilla poses (byte copies of the 4 replaced clips) and vanilla IK weights |
| Mask 70 right arm raised to 1.0, new mask 80 | masks | Gunslinger [file] | mask 80 is used only by the new aim state |
| `Warbond_Pose_Sniper`, assisted reloads, two-hand stratagem pickup, 30 states gone from layer 8 | 7, 8, 9, 10, 18, 19 | game update [file] | their clips are absent offline; the 6 new events are used only there |
| Jog and sprint exit events at 0.333 s instead of 0.417 s | 0 | unknown | 8 states |

The "22 events each original state gained" are the vehicle-enter events of the vehicle bank. They are existing
events.

## 2. File layout

### Header (0x50 bytes, u32 words)

| Offset | Field |
|---|---|
| 0x00 | MaxClips: the most clips any state has (22). Unchanged by the mod. |
| 0x04 / 0x08 | layer count (31) / layer list offset (0x50) |
| 0x0C / 0x10 | event count / offset: thin hashes, sorted ascending, unique |
| 0x14 / 0x18 | variable count (54) / offset: names, then default values |
| 0x1C / 0x20 | mask count / offset |
| 0x24 / 0x28 | 3 entries: three name hashes, then three (0, 2, k) parameter triples [file] |
| 0x2C / 0x30 | byte size / offset of 16 records of 0xB8 bytes: bone indices, floats and unused words that differ between files (runtime slots) [guess] |
| 0x34 / 0x38 | byte size / offset of 8 **IK chains** (see l90) [file] |
| 0x3C / 0x40 | 2 bone lists: `Ragdoll` and `flesh` [file] |
| 0x44 / 0x48 | 6 records of 56 bytes: spring/gravity parameters and bone hash pairs [guess] |
| 0x4C | 0 |

All header offsets are absolute. The five tail tables use only offsets relative to themselves, so they move as a
block. [file] HellForge's `AnimationStateMachine.Read` rejects this file because 0x24..0x48 are non-zero. It names
them "dynamic bones", but they are the tables above.

### Layer list and layer

- Layer list at 0x50: count, then one offset per layer, relative to 0x50. Layers start 8-aligned. [file]
- Layer: magic 300, default state index, state count, then one offset per state, relative to the layer start.
  States start 8-aligned. [file]

### State record (0xA8 bytes, then its blocks; every block offset is relative to the state start)

| Offset | Field |
|---|---|
| 0x00 | name: full 64-bit MurmurHash64A of a path such as `Aim/Stand/Aim_High` |
| 0x08 | type: 0 clips with fixed weights, 1 empty, 2 blend (weights from functions), 3 one clip driven by the variable at 0x78 [guess], 5 ragdoll/physics [guess] |
| 0x0C / 0x10 | clips: u64 ids |
| 0x14 / 0x18 | fixed weights (type 0) |
| 0x1C | 1 (rarely 0 or 2) |
| 0x20 / 0x24 | loop / additive |
| 0x28 / 0x2C | events: 8 bytes each, (event thin hash, target word) |
| 0x30 / 0x34 | links: 16 bytes each, (target state index, blend seconds, type, beat hash) |
| 0x38 / 0x3C | count / offset of the **selector** blob |
| 0x40 / 0x44 | timed events: (seconds, event, flag); the flag is 1 when the event is in the table |
| 0x48 / 0x4C | event sent at the end / end time |
| 0x50 / 0x54 | function words (postfix code, see section 3) |
| 0x58 / 0x5C | function starts: word index of each clip's weight expression |
| 0x60, 0x64, 0x68 | 0, 0, 3 in every state |
| 0x6C | blend mask index, -1 for none (full body) |
| 0x70 / 0x74 | list of small u32s, 0 to 14; meaning unknown (maybe layer indices) |
| 0x78 | a variable **index** (type 3 states) |
| 0x7C | flags, meaning unknown; copy them from a similar state |
| 0x80 | -1 |
| 0x84 | ragdoll profile name hash: `ragdoll`, `falling`, `frozen`, `legs_disabled`, `powered_downed`, `death_powered`, `default`, `land_knockdown` |
| 0x88 / 0x8C | list of u32s: `[1]` or `[0,5,3,2,4]`; unknown |
| 0x90 / 0x94 | **IK weights**: 8 bytes each, (IK chain index, weight) |
| 0x98..0xA4 | 0 |

The game packs blocks in this order without gaps: clips, weights, 0x70 list, events, links, selectors, timed,
functions, starts, 0x88 list, IK weights. Gunslinger's states use other orders and leave dead gaps. So the engine
follows the offsets only. [file]

### The event's target word and selectors

| Target word | Meaning |
|---|---|
| bit 31 clear | index into this state's links [file] |
| bit 31 set | low 31 bits: index of a selector in this state [file] |

A selector blob: count, one offset per selector (from the blob start), then each selector:

| Field | Meaning |
|---|---|
| u32 | word index in the state's function words where the selector's expression starts |
| u32 | item count |
| items, 16 bytes | (link index, low, high, 0): take that link when low <= value <= high |

- No item matching means no transition. Gunslinger's aim state relies on it: its handlers list only the
  "not a sidearm" range. [file]
- The game has one selector per event entry. Gunslinger points many events at one selector. [file]
- Every link is used by an event or a selector in the game's file. [file]

### Links

| Type | Count | Meaning |
|---|---|---|
| 0 | most | plain crossfade over the blend time [file] |
| 2 | 368 | foot-synced: the 4th word is a beat name, `beat_l_foot`, `beat_r_foot` or one unnamed [file] |
| 4 | 12k | unknown; for example `stand` into a stance switch [guess: waits or syncs time] |
| 1, 5, 6 | 42, 12, 16 | unknown; 5 on stand/crouch "from_" states, 6 on bridge additive states |

The same event can appear twice in a state, with type-2 links to different beats. The engine then picks by the
foot that comes next. [guess, strong] Gunslinger's running state handles `idle` twice: a left-foot stop and a
right-foot stop. Clips carry the beats in their header: a count at +0x14, then (beat hash, time) pairs. Gunslinger's
run cycle has `beat_r_foot` at 0, `beat_l_foot` at 0.5 and `beat_r_foot` at 1.0. [file]

### IK weights (0x90 list) and the IK chain table

| Chain | Bones |
|---|---|
| 0, 1, 5 | left leg (thigh, knee, foot). 0 and 1 are type 0: a fourth bone and 30 more parameters. 5 is type 1 |
| 2, 3, 6 | right leg. 3 and 6 are type 0, 2 is type 1 |
| 4 | **left arm**: shoulder, elbow, hand |
| 7 | right arm |

Gunslinger removed (chain 4, weight 1.0) from 44 aim-layer states. That stops the left hand from holding the weapon
for one-handed pistol aim. [file for the change, guess for the meaning]

### Masks

A list of offsets, then per mask a bone count (90) and one weight per bone of the bones resource. [file] Gunslinger
appended mask 80, so no existing index moved. Mask 80 covers the right shoulder, elbow, hand, fingers and twist
bones, plus `weapon_aim`, `head_aim` and `head`.

## 3. The function language

Each state's function words hold postfix expressions, each ended by the end word. Expression 0 is the playback
speed. The function starts list gives one weight expression per clip. Selectors point at further expressions.
[file]

| Word | Meaning | Tag |
|---|---|---|
| any ordinary float | push that constant | [file] |
| 0x7F9 prefix, low 20 bits n | push variable n (index into the header's variable list) | [file] |
| 0x7FA00000 | end of expression | [file] |
| op 0x00 | add (2 args) | [file] |
| op 0x01 | subtract (2) | [file] |
| op 0x03 | divide (2); for example `move_speed / 1.42` as a speed | [file] |
| op 0x0B | tent(v, a, b, c): 1 at b, falling to 0 at a and c (4 args) | [guess, strong] |
| op 0x0C | tent(v1, a1, b1, c1) x tent(v2, a2, b2, c2): 2D blend (8 args) | [guess, strong] |
| op 0x0D | random(low, high) (2); used only as "on `timer`, 3% chance" | [guess, strong] |
| op 0x12 | clamp(x, low, high) (3) | [guess] |

Ops are words with the 0x7F8 prefix and the op number in the low bits. No other ops occur in either file. [file]

Gunslinger's expressions in words:

| Expression | Meaning |
|---|---|
| tent(`weapon_selected`; 0, 5, 10) | "a sidearm": above 0.05 for `weapon_selected` 1 to 9 |
| tent(ws; 0,5,10) x tent(`move_speed`; -1, 0, 0.05) / 0.05 + tent(ws; 0,5,10) x tent(`move_speed`; 0.04, 0.05, huge) | about 20 standing with a sidearm, about 1 moving with one, 0 otherwise. Ranges: 1.05 to 25 is a standing state, 0.05 to 1.04 a moving state, anything else the vanilla fallback. |
| tent(`move_speed`; 0.25, 0.3, huge) | "moving": picks the landing state |
| tent(`move_angle`; 8 directions 45 degrees apart) x tent(`move_speed`; 0, 0.5, huge) | 8-way run blend; the 180 degree clip adds the +180 and -180 tents together |

## 4. Names recovered

Thin hashes of every string in the game.dll dump and the known hash lists, tested against every hash in the file.

| What | Named |
|---|---|
| events | 805 of 1301 |
| variables | 38 of 54 |
| state names (64-bit) | 629 of 2627 |

Key names:

| Hash | Name |
|---|---|
| variable 14 (0xc617794e) | `weapon_selected` (default 10) |
| variable 42 | `move_speed` |
| variable 30 | `move_angle` |
| variable 35 / 21 | `aim_horizontal` / `aim_vertical` |
| variable 1 | unknown; used in dodge direction blends (-200 to 90 range) |
| Gunslinger's trigger events | `aim_high`, `exit_aim_high`, `aim_hip`, `exit_aim_hip`, `dodge`, `crouch`, `stand`, `prone`, `idle`, `walk`, `walk_back`, `jog`, `jog_return`, `sprint`, `equipment_switched`, `stance_switch_done`, `timer` |
| events it reroutes in the aim layer | `weapon_end`, `draw`, `draw_sidearm`, `draw_revolver`, `fire_pistol`, `fire_revolver`, `fire_autopistol`, `fire_laserpistol`, `generic_fire`, `actions_shell`, `land*`, `jump_done` |
| vehicle bank events | 22 enter events such as `vehicle_enter`, `frv_enter_front_left`, `lav_enter_driver`, `combat_walker_enter`, `manned_turret_enter`; 25 exit events such as `vehicle_exit`, `vehicle_exit_done` |
| the 6 events new in its file | `warbond_pose_sniper`, `reload_sniper_rifle_duo_fast`, 4 unnamed; all from the game update |
| link beats | `beat_l_foot`, `beat_r_foot` |

The full table (with private hashes) is `~/scan/smdecode/names_found.tsv` on the PC.

The weapon buckets of `weapon_selected` that the game's selectors use: 0, 1 to 9, 10 to 29, 30 to 39, 40 to 49 and
50 to 100, with single values 5, 20, 21, 50, 51, 52 and 60. Gunslinger treats 1 to 9 as sidearms. [file]

## 5. How Gunslinger wires its states

States are numbered as in its file. S = a game state, N = a new state, copy = the vehicle bank.

### Layer 3 (aim layer, default `Aim/Stand/Empty_State`)

- **N78 one-handed aim**: a copy of `Aim/Stand/Aim_High` with 21 clips weighted by `weapon_selected`. The sidearm
  clips are Gunslinger's poses. It uses mask 80 (right arm and head) and the flags of S59.
- In: `aim_high` from S59 to S75 with a sidearm (17 states); about 30 events in S59 with a sidearm (draw, fire,
  idle, jog, land, timer); `stand` from `Aim/Crouch/Aim_High`; `stance_switch_done` from S70.
- Out: the same events back to S59 when not a sidearm; `aim_hip` to the hip states; `exit_aim_high`,
  `exit_aim_hip` and `sprint` to `Aim/Stand/Empty_State`; `crouch`, `prone`, `dodge`, `dead`, `bridge` as S59 does.
- S60 and S61 (hip aim) swap between each other on sidearm and rifle ranges.

### Layer 2 (stance layer, 75 states)

| New state | Is | Entered from | Leaves to |
|---|---|---|---|
| N75 | standing pistol idle (Gunslinger clip, 8 clips by weapon) | `aim_high` in S66, S67, S70 when standing with a sidearm; `idle`/`walk` from N92 to N94; landing when slow | N76 on jog/walk; N77/N78 on crouch; N95 on fall/jump; N86/N87 on dodge; game states on `exit_aim_*`, `aim_hip`, other weapons |
| N76 | 8-way pistol run (`move_angle` x `move_speed`, Gunslinger clips) | `aim_high` in S65 to S70 when moving; `jog` from most new states; landing when moving | N79 or N80 on `idle` (foot-synced); N75 on landing; as N75 otherwise |
| N77 / N78 | crouched pistol idle / crouched move (the 2 replaced clips) | `crouch` from N75, N76, N79, N80, N95; `aim_high` in S3 to S7 | `stand` to N75/N76; as above |
| N79 / N80 | 8-way stop on the left / right foot (non-looping, Gunslinger clips) | `idle` in N76 with beat links | N75 on `equipment_switched`; N76 on walk or jog; otherwise as N75 |
| N95 | airborne pistol pose | `fall`, `hover`, `jump_*`, `vault_fall`, `climb_fall` from N75 to N80 | N75 or N76 on landing |
| N81 to N94, N96 to N101 | copies of game states (stance switches, prone, crawl, dodges, rifle idles) under new names | `aim_high` in the matching game state, plus moves among themselves | to Gunslinger states for sidearms and to the game states otherwise |
| N86 / N87 | the game's dodge states for buckets 0 to 9 and 30 to 39 / bucket 5 | `dodge` rerouted in 74 game states | as the game's dodges, but back into the pistol states |
| N102 / N103 | unreachable leftovers | only from each other | none |

Exits back to the game's states are `exit_aim_high`, `exit_aim_hip`, `aim_hip`, `sprint` and any event with
`weapon_selected` outside 1 to 9.

### Vehicle bank (layers 2, 3, 5) [guess, strong]

Every on-foot state routes the 22 vehicle-enter events to its own copy, chosen by a selector on `weapon_selected`.
The copies have the 25 exit events back. The copies keep the game's routing, poses and IK, so the pistol stance
stays out of vehicles.

### Clips

| Clips | What |
|---|---|
| 4 replaced game clips | aim-high poses for low `weapon_selected`; game: 0.167 s quantized, few keys; mod: 0.167 s, every channel float, every bone keyed, left arm freed (90 to 120 degrees), right arm and legs changed |
| 7 new ids | byte-identical copies of the 4 game clips, used where the game's look must stay (prone dodge, vehicle bank) |
| 3 new poses | 0.167 s |
| 8 run clips | 1.0 s, with foot beats |
| 16 stop clips | 1.983 s, two sets of 8 directions |

So "replace a game clip id" changes every state that uses it. Gunslinger keeps the old look by re-pointing those
states to copies. [file] Gunslinger's clips use float channels and float keys (u16 kind 4/5/6 = position, rotation,
scale; u16 bone; u16 0; f32 time; 3 or 4 floats). HellForge's clip reader handles neither these nor beats.

## 6. Recipe: add one state to the game's machine

Append, do not insert, so that no existing index moves:

1. **Clip**: a new clip id, its resource in a patch. Do not replace a game clip id.
2. **State record**: append it to the layer's state list. Fill the name (64-bit hash of a unique path), type, clips,
   loop, mask, links, events, end event, speed expression (`1`, end) and an empty or copied 0x70/0x88/0x90 list.
   0x60 = 0, 0x64 = 0, 0x68 = 3, 0x80 = -1.
3. **Ways in**: in each state that should lead to it (at least the layer's default and idle states), add a link
   targeting the new index and an event entry pointing at that link. To condition it on a variable, add a selector,
   append its expression words after the existing function words, and point the event at bit 31 plus the selector index.
   Append to the existing lists, so existing link and selector indices stay valid.
4. **Way out**: an end event (0x48) with a link back to the default state, plus `dead` and the layer's other
   interrupts copied from a neighbour state.
5. **Event table**: a new event name goes into the sorted table. Emitted end events must also be in it. Timed
   events have flag 1 only when they are in it.
6. **Mask**: append a new mask at the end and raise the mask count; never insert.
7. **Rewrite offsets**: the layer's state table grows by 4 bytes per state, so recompute every state offset in that
   layer and keep states 8-aligned. Recompute later layers' list entries and the header offsets at 0x10, 0x18, 0x20,
   0x28, 0x30, 0x38, 0x40 and 0x48. The tail tables move as they are.
8. **MaxClips**: raise 0x00 if the new state has more than 22 clips.

Things that need no change: variables (only append, since expressions name them by index), the tail tables and other layers'
contents. The engine reads blocks wherever their offsets point, so a tool may rewrite a grown state at the end of
the layer. [file] The game itself inserted its new warbond pose state mid-layer and renumbered every link target
after it. That is the same edit plus renumbering. [file]

A writer must round-trip the game's file byte for byte first. HellForge's current reader drops selectors, the
0x70, 0x88 and 0x90 lists and the tail tables.

### For a Mostima wand-cast probe

- Host layer: one whose default is an empty state and whose mask is the upper body. Layer 9
  (`Group_State/standing/Empty_State`, mask 40: chest, arms, neck, head) or layer 18 (`Override/Standing/Idle`,
  mask 41: left arm) both fit. [guess]
- The state: type 0, one clip, no loop, an end event such as `mostima_cast_done` with a link back to the empty state.
- Entry: a new event such as `mostima_cast`, inserted in the event table. It is handled in the layer's empty
  state(s). The game's warbond poses do the same: one new event handled by every state of their layer.
- Sending it: the game sends events through the unit interface (section 7). The mod calls its trigger slot with the
  Helldiver's unit and the event's thin hash. [code]

## 7. What only the game can settle, and what a logging probe should capture

The engine's state machine is in helldivers2.exe (Themida), so its event rules cannot be read offline.

### Where the game sends events [code]

| Hook point | Use |
|---|---|
| game.dll+0x3326308 | pointer to the engine interface G |
| `[G+0x18]` slot +0x720 (unit) | unit valid check |
| `[G+0x18]` slot +0x350 (unit, event) | "does the machine handle this event" (non-zero yes) [guess, strong] |
| `[G+0x18]` slot +0x370 (unit, event) | trigger an animation event [guess, strong] |
| `[G+0x08]` slot +0x5D0 (context, unit, event, pointer) | the path aim events take (`aim_high`, `exit_aim_high`, `aim_hip`, `exit_aim_hip`) |

### Log

1. Every call to slots +0x370 and +0x5D0 for the local Helldiver: frame, event name. Also +0x350's result.
2. Each frame: all 54 variables, read with `UnitAnimationFindVariable` and `UnitAnimationGetVariable`. Watch
   `weapon_selected` (per weapon, especially every sidearm), `move_speed`, `move_angle`, `aim_*` and the 16 unnamed
   variables (1, 8, 11, 15, 17, 18, 24, 25, 29, 32, 33, 38, 43, 45, 46, 47).
3. Actions to perform while logging: draw and holster each sidearm and a rifle; aim down sights versus hip aim;
   walk, jog, sprint, stop; crouch, prone, dodge; jump and land; enter and leave a vehicle; idle for 30 s (`timer`).

### Then test, with small edits to the game's own machine

| Question | Test |
|---|---|
| `aim_high` vs `aim_hip`: which is aiming down sights | log 1 |
| `weapon_selected` value per weapon | log 2 |
| a selector with no matching item stays in the state | a selector with an empty range on a test event |
| duplicate event entries: first match, or chosen by beat for type 2 | two type-0 entries for one event to two states |
| link types 1, 4, 5, 6 | swap a link's type on a test state |
| IK chain 4 = left hand on the weapon | remove (4, 1.0) from `Aim/Stand/Aim_High` |
| state type 3 and its variable (0x78) | change the variable on `Base/Stand/Idle/Idle` |
| the 0x70 list, 0x88 list and flags | copy unchanged until a test shows their use |
| unnamed events with a role in the wiring (an end event of rifle states in layer 2, one sent after `land_dodge`, three in the aim layer) | log 1 |

## 8. The slide (`action_slide`)

The slide is three states of layer 1, twice: one set for a crouching Helldiver and one for a standing one. [file]

| Part | Crouching | Standing | Clip length | What ends it |
|---|---|---|---|---|
| Start | S2 | S40 | 0.333 s | its own end event (`0xC3B52186`, 0.1 s before the clip's end) goes to the loop |
| Loop | S1 | S39 | 0.317 s, looped | `action_slide_exit` |
| Exit | S3 | S41 | 0.483 s | its own end event (`0x4E14502E`) goes to S5 (crouching) or S43 (standing, the layer's default) |

- `action_slide` (`0x3064EDCC`) goes to S2 from layer 1's states 1 to 32 and to S40 from states 39 to 70.
- Each state blends 5 clips by `aim_horizontal` (variable 35): tents at 0, 0.25, 0.5, 0.75 and 1. Clip 2 is straight
  ahead (the variable's default is 0.5). The loop's clips 0 and 4 are the same clip.
- Layer 0 goes to `Base/Crouch/Idle/Idle` (S16, clip `0xE826FAEACCD8D978`) on the same event: the crouch under it.
- The states have no mask (full body) and no IK weights.

| Part | Clips 0 to 4 | Clip list at (file offset) |
|---|---|---|
| Start | `bc025188d79c20ab` `82c85ff630d9fd77` `ce22cf85eaa34d2f` `cf2d0aba3cb5644c` `990b5eedba847a5e` | 0x257F8, 0x311F0 |
| Loop | `7380a307a54c695d` `309c1905e90b67e2` `312b718358e16687` `5d06c7e788411215` `7380a307a54c695d` | 0x25298, 0x30C48 |
| Exit | `0f7ad8f2ffbc465e` `51ba57f7ae216001` `bd66b3cd6651dc80` `7775587c6b3cd964` `be461aa936708655` | 0x25D70, 0x317B0 |

What takes a slide state elsewhere (the standing start, S40; the others alike): [file]

| Event | Goes to |
|---|---|
| its own end (`0xC3B52186`) | the loop |
| `action_slide_exit` | the exit |
| `sprint`, `jog` | S42 |
| `fall`, `jump_done`, `sliding_exit`, `land_done`, `land_light`, `land_roll`, `land_medium`, `land_heavy`, `melee_move_done` | S43, the layer's default |
| `sliding_forward`, `sliding_backwards` | S70, S69: the slide down steep ground |
| `jump_generic`, `jump_loco` | S49; S50 or S51 |
| `crouch`, `prone`, `dodge`, `dead`, `brace`, `emote_front_kick` | S2, S36, S34, S0, S46, S48 |
| six unnamed events, two of them the melee swings' | pairs of states by a selector |

Layer 1's states 0 and 33 to 38 do not handle `action_slide`: the dead state, the dive (S34), prone (S36) and four
unnamed ones.

The slide's code, in `game.dll` (build 25480438): [dump]

| Function | At | Does |
|---|---|---|
| is sliding | 0xA710C0 | bit 17 of her record's flags (+0x53E888) |
| can slide | 0xA71200 | her state flags allow it |
| start | 0xA722E0 | direction from her velocity in the movement records; sends `action_slide` |
| update | 0xA71390 | moves her at her Avatar settings' speed (+0xD4 flat, +0xDC / +0xE4 on slopes); ends it after +0xD0 s (+0xD8 / +0xE0) |
| end | 0xA72C50 | clears the flag and sends `action_slide_exit` |
| Avatar settings | 0x508DB0 | the settings record of her action object (`[game.dll+0x3326D20]` +0x110, by her index) |

- The action dispatcher (0x1097EE0) is given her record's base, `[game.dll+0x3326D20]` + 0x53D900 + index * 0x1238.
- It passes base + 0xD58 to the slide (her entity at its +0xC), + 0xB84 to the dive and + 0x818 to the melee.
- The slide's context holds its elapsed time at +0, so the real one must be passed.
- While the slide flag is set, can swing says no.

Lappland's Wolf's Path sends `action_slide`, then `action_slide_exit` 0.6 s later, or starts and ends the game's own slide. A pose of her own goes into these
lists while she dashes, as Blaze's swing goes into the CQC-9's (`swing_swap.h`).

## 9. A sword's swings, and the melee start

A swing with the Saber sends five events at once: `aim_hip`, `0xE24C534D`, `0x8DEF4609`, `melee_generic` and
`weapon_end`. [log] The second and third swings of its set have their own pair of events. [file]

| Swing | Body event | Layer 0 | Layer 1 standing (still / moving) | Layer 1 crouching | Arm event | Layer 9 |
|---|---|---|---|---|---|---|
| 1 | `0x8DEF4609` | S53 | S60 / S62 | S22 / S24 | `0xE24C534D` | S156, S169, S316, S329 |
| 2 | `0xEEC0DD8D` | S54 | S61 / S63 | S23 / S25 | `0x63CC541C` | S157, S170, S317, S330 |
| 3 | `0x27854699` | S55 | S66 / S67 | S28 / S29 | `0xF2CFA3A7` | S158, S171, S318, S331 |

- A layer-1 swing state goes to its twin on `walk` (still to moving) and `idle` (moving to still), and to a third
  state on `walk_back`. The new state starts its clip from the beginning. [file]
- Layer 1 picks still or moving by a selector (0 to 0.5, 0.5 to 100). The moving state blends 10 clips. Its states
  are full body, play at variable 29's speed and end with `melee_move_done`, which goes to S43.
- Layer 0's S53 is entered only from its states 38 to 57. The slide leaves layer 0 in S16, which `stand` takes out.
- Layer 9's states use mask 40 (chest, arms, neck, head), play at speed 1 and end with `melee_done`.
- `melee_generic` goes to six layer-18 states (S4, S20, S32, S42, S46, S62; mask 41, the left arm). Their speed is 0:
  a held pose. `melee_done` takes them back.
- Layer 1's swing states name constraint 3 in their 0x70 list and layer 9's name constraint 0 (the count is at the
  state's +0x70). The slide's states and layer 18's name none.
- `aim_hip` takes layer 3 from its empty default (S67) to S60, S61 or S64 by a selector. Their masks (4, 18, 44)
  cover `spine2`, the chest, the right arm and, for 18 and 44, neck and head. Mask 18 and 44 give `spine2` 1.0;
  mask 4 gives it 0.2. [file]
- Mask 40 gives `spine1` 0.2 and `spine2` 0.4. So under a layer-9 swing state `spine2` is mostly layer 3's stance.
  A clip that must show as made needs mask -1 at the layer-9 state's +0x6C. [file]
- `aim_hip` also moves two additive layers: 23 (breathing, on the spine) and 24 (S1, mask 45: trunk and legs). The
  four clips of layer 24's S1 hold no rotation but 3 degrees on the neck. [file]
- Layer 0's standing states (S16, S58, S59 and 17 more) name constraint 3 too. Emptying the layer-1 list alone
  leaves it named. [file]
- A state's end event is sent its end time (0.2 s here) before the clip ends. No state handles `0xE62AFEFC`, the
  layer-18 states' own end.
- The first swing's clips: layer 1 `0x20730EDC49A22000` (1.33 s), layer 9 `0x0A4F3DFD8A4CBCC5` (1.0 s), layer 0
  `0xB62588A8DDC4B13F` (0.67 s), layer 18 0.17 s clips.

- The swing's body clip keys three aim bones to fixed places in model space on every frame, whatever their parents
  do: `boss_aim` at (0, 2.02, 1.32) facing ahead, `aim_weapon` at the same place turned 90 degrees about up, and
  `weapon_aim` at (0, 2.00, 1.33) facing ahead. The arm clip does the same for `aim_weapon` (0, 2.02, 1.64) and
  `weapon_aim` (0, 1.83, 1.20). `head_aim` rides on the head, 2.02 m along its -z. [file]
- A clip that leaves `aim_weapon` or `weapon_aim` riding on the chest or the hand bends her trunk while a swing's
  constraints are on. [played, Lappland 0.4.4]
- Layer 9's sword states: S155 holds the sword (mask 73, the right arm), S168, S315 and S328 are stances (mask 40).
  None takes `action_slide`, so they stay over the slide's states. The sword's arm events take them to the swing's
  arm states. [file]
- 35 events take a state that is no melee state into one: seven for layers 0 and 1, 23 arm events and `prone` and
  `dig` for layer 9, three for layer 18. [file]
- Mask 51 is everything but the root and the legs. Layer 1's default state has it. [file]
- The slide's clips leave `boss_aim` at its rest, 2.02 m along `boss`'s y. [file]

Swing 1's places in the file:

| State | Clip list (count) | End time | Speed word |
|---|---|---|---|
| L1 S60 | 0x38078 (1) | 0x3801C | 0x384A0 |
| L1 S62 | 0x38A78 (10) | 0x38A1C | 0x38EE4 |
| L1 S22 | 0x2C140 (1) | 0x2C0E4 | 0x2C538 |
| L1 S24 | 0x2CAE0 (10) | 0x2CA84 | 0x2CF1C |
| L0 S53 | 0x103C0 (5) | 0x10364 | 0x107A8 |
| L9 S156, S169, S316, S329 | 0x26DFA0, 0x2715D8, 0x295080, 0x2984D8 (1 each) | 0x26DF44, 0x27157C, 0x295024, 0x29847C | |
| L18 S4, S20, S46, S62 | 0xAA7598, 0xAAA3E8, 0xAAE2B0, 0xAB1118 (5 each) | | 0xAA7788, 0xAAA5D8, 0xAAE4A0, 0xAB1308 |
| L18 S32, S42 | 0xAAC1D0, 0xAAD858 (1 each) | | 0xAAC374, 0xAAD9FC |

A state's end time is at its +0x4C and its speed expression at the offset its +0x54 holds. The expression's first
word is a float constant, or `0x7F90` and a variable's index; `0x7FA00000` ends it. [file]

The melee key's code, in `game.dll` (build 25480438): [dump]

| Function | At | Does |
|---|---|---|
| is swinging | 0xA69000 | bit 25 of her record's flags (+0x53E888) |
| can swing | 0xA69140 | her state flags allow it |
| start | 0xA69670 | picks the ability from her weapon's melee record, spends stamina, `StartAbility` |
| try | 0xA690D0 | not swinging, can swing, then start: 1 when it started |
| end | 0xA69A00 | clears the flags; its second argument 1 also interrupts the ability |

- Each takes a pointer to her entity id inside her record of the action manager (`[game.dll+0x3326D20]`, records
  0x1238 apart; the game passes +0x53E118). They read only the id.
- Lappland's Wolf's Path calls try where the slide ends, with her slash clip in swing 1's states for that swing.

## 10. A state for a full-body pose (layer 14)

Layer 14 holds what plays over the arms: climbs, stims and some emotes. Its state 10 is a slot for a pose of one's
own: [file]

| Property | Value |
|---|---|
| State | 0xA9CB60: one clip, looping, mask -1 (every bone), no constraints, IK chain 4 at 0 |
| Clip list | 0xA9CC08, the game's clip `0xB5085AB1F219FFE3` |
| In | `emote_thumbsup_chainsaw_loop` (`0xAAB42C3A`), from the default state and 24 more |
| Out | `0xED0F0CCE`, to the default state S0 |
| Blend in from S0 | 0.2 s, the float at 0xA9A6C4 |
| Blend out to S0 | 0.2 s, the float at 0xA9CDF0 |

- Only layer 14 listens to the two events, in 25 of its 26 states. No other layer changes state on them.
- The layer sits over the weapon arm's layer (9), so the clip's arms show too.
- The standing states of layer 0 still ask for foot placement. With the legs' IK chains off, the legs are the clip's.
- State 17 is its twin, and state 20 another: [file]

| Property | State 17 |
|---|---|
| Clip list | 0xA9E9E8, the game's clip `0x6DE20894049C8D3C` |
| In | `0xA8AFB7FB`, from the default state, state 10 and 23 more; only layer 14 listens |
| Out | `0xED0F0CCE`, to S0 |
| Blend in from state 10 | 0.2 s, the float at 0xA9CD50 |

- State 20: clip list 0xA9F6D8 (`0x7583BBE5C70C42FE`), in on `0xF25A0312`, its mask index at 0xA9F69C, blend in from S0
  at 0xA9A704. Mask 41 is the left arm alone (22 bones). [file]
- Lappland's deflect plays in state 20 with mask 41 written over the state's none (0.5.4, not yet seen in play).
- Lappland's Wolf's Path plays her dash clip in state 10 and her recovery in state 17. A clip in state 10 showed on
  all of her body in play (0.5.0).

## Jump events

- `jump_generic` and `jump_loco` reach two layers. [file] Layer 1 goes to S49 / S50, S51 (crouching: S11 / S12, S13): one clip, no mask, ends itself with
  `jump_done` 0.2 s before the clip's end. Layer 8 goes from any state to S307 (mask 76: chest, right arm, head).
- S307 has no end of its own. It leaves on `aim_high`, `aim_hip`, `fall`, `hover`, `land_light`, `land_medium`, `land_heavy`, `land_roll` and on
  `0x1E84C4C3`, which every layer-8 state answers by going to the default. The plain `land` event is not among them. [file]
- Mask words in the file: S307 0x221F74; S49 to S51 0x342D4, 0x3478C, 0x34C44; S11 to S13 0x285F4, 0x28A64, 0x28ED4. Mask 68 is the two legs, mask 51 no
  bone. [file] Changed while in the air they give a jump of the legs alone. [played, Nora 0.2.1]
- The rifle stance's hips are 38 degrees right of the view, the jump clips' within some 10. Legs from one on hips from the other point aside: give the
  clip mask 16 (legs, hips, spine), not 68. [played, Nora 0.2.4]
- With its end event (state +0x48) set to 0 a jump clip holds its last pose until an event ends it. [played]
