# The animation system: clips, bones, state machines, and the mobile turrets' own clips

How Helldivers 2 animates a unit (resources, formats, runtime calls), with the SEAF trooper's machine decoded and the
steps to give Andoris's mobile turrets clips of their own.

Tags: **[played]** proven in game; **[code]** read from code (game.dll dump, HellForge, HD2SDK); **[format]** read
from a file; **[guess]** inferred, needs a test; **[other tool]** what another tool or its docs say. Build 25480438.

## What to read first

1. [Answer first](#answer-first): the findings in ten lines.
2. [Route A for the mobile turrets](#route-a-for-the-mobile-turrets): the steps, what each needs, what is unknown.
3. [The SEAF trooper's machine](#the-seaf-troopers-machine): its layers, masks, IK chain and aim constraints.

Background this note builds on, not repeats:

| Note | Holds |
|---|---|
| [helldiver-state-machine.md](helldiver-state-machine.md) | state machine layout: header, layers, the 0xA8 state record, events, links, selectors, the function language, the add-a-state recipe |
| [hd2sdk-animation.md](hd2sdk-animation.md) | the clip format as HD2SDK reads and writes it; HD2SDK against HellForge; licence |
| [left-arm-ik.md](left-arm-ik.md) | the IK calls (set target, bind, enable) and the per-unit IK row |
| [photomode.md](photomode.md) | posing by bone writes, bone mode, why writes need the right moment |
| [models-world-notes.md](models-world-notes.md) | HellForge model units with `animationsFrom`, clip replacement in the wild |

## Answer first

1. **Four resources make an animated unit**: the unit, its bones resource, its state machine and the clips. The unit
   names the bones resource at **+0x08** and the state machine at **+0x20**. [format]
2. **A state lists clips as u64 resource ids** (type `0x931E336D7646CC26`). Swapping one id for another is an
   in-place 8-byte write: the machine's layout does not change. [format]
3. **A clip's bone *i* is entry *i* of the bones resource.** Masks also have one weight per entry. The trooper's
   resource has 88 entries, animated at every LOD. [format]
4. **Clips are Bitsquid curves**: Hermite splines per bone channel, keys streamed in the order they are needed. They
   hold position (translation), rotation and scale, quantized or float. [other tool] [code]
5. **The trooper's machine** has 14 layers, 435 states, 528 distinct clips, 5 masks, 12 variables, one IK chain and 4
   aim/look constraints. [format]
6. **Its one IK chain is `IK_left_hand`** (`l_shoulder`, `l_elbow`, `l_hand`): the turret's front-left leg. The game
   binds it to a weapon's `IK_left` node. [format] [code]
7. **Header 0x24 is the constraint targets** `look_target`, `aim_target` and `aim_constraint_target`. Header 0x2C holds
   the constraints; a state's 0x70 list names the ones active in it. [format] for the names, [guess, strong] for 0x70
8. **Locomotion speed is `move_speed` / a reference speed**: walk 2 m/s, jog 3 m/s, sprint 5 m/s, each clamped. A new
   walk cycle must cover that ground at speed 1 or the feet slide. [format]
9. **Stingray's own docs explain most unknown fields**: random clip pick by weight, end events emitted before the end,
   time states, ragdoll states, transition modes. [other tool], mapping to fields [guess]
10. **No tool edits a state machine beyond mask weights.** HD2SDK edits weights only. HellForge writes new machines
   for weapons but cannot read character machines. Route A needs a small id-remapping tool of our own. [code]

## The resources

| Resource | Type hash | Notes |
|---|---|---|
| unit | `0xE0A48D0BE9A7453F` | +0x08 bones id, +0x20 state machine id [format] |
| bones | `0x18DEAD01056B72E9` | names in clip order, LOD thresholds and counts [format] [code] |
| state machine | `0xA486D4045106165C` | layers, states, events, variables, masks, tail tables [format] |
| animation (clip) | `0x931E336D7646CC26` | one clip; `Application.get_animation` loads it through `ResourceManagerGet` [code] |

In the `stickbug-test` patch (`9ba626afa44a3aa3.patch_0`), the index holds three entries [format]:

| Id | Type | Offset / size |
|---|---|---|
| `0x4023FEAC01C93D06` | unit | 0x198 / 139768 |
| `0x6D4BFBB2C96653B0` | bones | 0x22390 / 1466 |
| `0x4023FEAC01C93D06` | state machine | 0x2294A / 801116 |

The unit's +0x08 names `0x6D4BFBB2C96653B0` and its +0x20 names `0x4023FEAC01C93D06`. So that id is the bones
resource, not a material as `andoris-design.md` says. The clips are not in the patch: the copy still plays the game's
own clips. [format]

## Clips

The byte layout is in [hd2sdk-animation.md](hd2sdk-animation.md) section 1. What the engine's design adds:

| Fact | Tag |
|---|---|
| Each bone channel is a Hermite curve. Keys are added where the error is largest, until all spans are under a threshold. | [other tool] Bitsquid blog |
| Keys of all channels go into one stream, sorted by when they are needed. The player reads it forward and keeps the two neighbouring keys per channel. That explains HellForge's "key *n* goes out when key *n-2* is due". | [other tool] [code] |
| Quantized position: 16 bits per axis over +-10 m (about 0.3 mm). Quantized rotation: smallest-three, 2 + 3 x 10 bits. | [other tool] [code] |
| Values are local (parent space) transforms, not offsets, except in additive clips (rest scale 0). | [code] |
| Translation tracks exist: kind 2 (quantized) and subtype 4 (float) position keys. Bones without keys hold their rest pose. | [code] [format] |
| A clip can carry beats (hash, time) for foot-synced links, and timed events. | [format] |
| The engine plays float clips. Gunslinger Protocol's Helldiver clips are all float and play. | [other tool] |

What reads and writes clips:

| Tool | Reads | Writes |
|---|---|---|
| HD2SDK CE 3.12 | every kind | float keys, every bone every frame at 30 fps, no scale [code] |
| HellForge 0.5 | quantized only, no beats | quantized, for unit copies from JSON [code] |
| filediver | no animations ("planned", page possibly stale) | no [other tool] |

## Bones resource

| Offset | Field |
|---|---|
| 0x00 | name count *n* |
| 0x04 | LOD level count *m* (6) |
| 0x08 | *m* f32 LOD thresholds: 0.25, 0.15, 0.07, 0.04, 0.02, 0.01 |
| then | *n* u32 thin name hashes |
| then | *m* u32: how many of the first bones animate at each LOD |
| then | *n* NUL-ended names |

[format] [code] (HellForge `AnimationBones`, HD2SDK `bones.py`)

The trooper's 88 names start `StingrayEntityRoot`, `FbxAxisSystem_ConvertNode`, `root`, `boss`, `spine1`, `hips`. The
ones the turret uses, with their index:

| Index | Bone | Turret part (from the design) |
|---|---|---|
| 5 | `hips` | hub |
| 7 / 8 | `l_thigh` / `r_thigh` | back legs, upper |
| 9 | `chest` | gun (now); `head` (17) or `neck` (12) planned |
| 10 / 11 | `l_knee` / `r_knee` | back legs, lower |
| 18 / 19 | `r_shoulder` / `l_shoulder` | front legs, upper |
| 26 / 28 | `r_elbow` / `l_elbow` | front legs, lower |
| 32 / 35 | `r_hand` / `l_hand` | front feet (the IK chain's end) |
| 24 | `head_aim` | bone of look constraint 3 |
| 37 / 45 | `attach_hand_r` / `attach_hand_l` | hand sockets |
| 41 / 42 / 43 | `attach_weapon`, `aim_weapon`, `weapon_aim_r` | weapon sockets; 43 is aim constraint 1's bone |

[format]

## State machine: what this note adds to the Helldiver write-up

### The header's tail tables

| Header | Helldiver | Trooper | What it is |
|---|---|---|---|
| 0x24 / 0x28 | 3 entries | 3 entries | **constraint targets**: names, then (0, *a*, *b*) triples. Trooper names: `look_target`, `aim_target`, `aim_constraint_target`. Triples (0, 5, 1.5), (0, 5, 1.5), (0, 2, 1.68). [format]; the triples' meaning [guess] |
| 0x2C / 0x30 | 16 records | 4 records of 0xB8 | **constraints**: count, offsets, records. Record 1 names bone 43 (`weapon_aim_r`), record 3 bone 24 (`head_aim`), records 0 and 2 bone -1. The rest are stale runtime pointers the engine overwrites. [format]; aim and look roles [guess] |
| 0x34 / 0x38 | 8 chains | 1 chain | **IK chains**: see below [format] |
| 0x3C / 0x40 | `Ragdoll`, `flesh` | none | bone lists for ragdoll [format] |
| 0x44 / 0x48 | 6 records | none | **jiggle bones**: HD2SDK calls them ragdoll items and writes them from a bone's "Jiggle" property (bone, 9 floats, hash, enum) [code] |

`UnitAnimationFindConstraintTarget` and `UnitAnimationSetConstraintTargetPosition` reach the 0x24 targets at runtime.
[code]

### State fields Stingray's documentation explains

Stingray's state machine editor, which HD2's engine descends from, documents these. The field mapping is ours.

| Field | Stingray | Evidence | Tag |
|---|---|---|---|
| 0x08 type 0 with several clips | "Animations and Weights": one clip picked at random by weight | trooper expressions such as `random(0, 2)` per clip | [guess, strong] |
| 0x08 type 3 | "Time" state: a variable drives the playhead | `aim_horizontal`, `gunner_traverse`, `steering_turn`, `arm_wrestle` | [guess, strong] |
| 0x08 type 5 | "Ragdoll" state | trooper layer 13, profile `default` | [guess, strong] |
| 0x1C (1, sometimes 2) | "Randomize": pick once, every loop, or without repeats | | [guess] |
| 0x48 / 0x4C | "Emit end Anim event" shortly before the end; 0x4C is how long before | trooper values 0.1 to 0.5 s | [guess, strong] |
| 0x70 list | "Constraints" active in the state | trooper values 0 to 2 of 4 constraints; Helldiver 0 to 14 of 16 | [guess, strong] |
| 0x88 list | the jiggle bones active in the state | Helldiver lists `[0,5,3,2,4]` and `[1]`, its six jiggle bones; see jiggle-bones.md | [code] [game] |
| link type 0 to 5 | Immediate, Wait Until End, Sync-Beat-Closest, Sync-Beat-Wait, Sync-Percentage, Sync-Inverse-Percent | type 2 links carry beats | [guess] for the order |
| selectors | "TransitionSwitch": an expression picks the target | | [guess, strong] |

### Function ops new to the trooper's machine

Ops 0x02 and 0x09 occur, which the Helldiver table lacks. In `(V5 op9 0) * random(0, 2) + (V5 op9 10) * 1`, 0x02 reads
as multiply and 0x09 as "equals". [format] for the words, [guess] for the meaning

## The SEAF trooper's machine

Read from the `stickbug-test` copy. HD2SDK passes layers and states through as raw bytes, so they are the game's. [code] [format]

### Layers

| Layer | States | Default handles | Role | Masks used |
|---|---|---|---|---|
| 0 | 45 | `aim`, `crouch`, `idle`, `walk`, `jog`, `sprint`, `idle_turn`, vehicle enters | locomotion | full body |
| 1 | 27 | two unnamed events | upper-body stance blend on variable 5 | 0 (16), 1 (2), full (9) |
| 2 | 176 | `dead`, `emote_equip`, `action_wave_01`, many unnamed | actions and emotes | full (175) |
| 3 | 44 | `cover_low`, `cover_left`, `cover_right` | cover | full |
| 4 | 21 | `fire_rifle`, `reload_rifle`, `fire_mg`, `reload_mg` | firing and reloading | 1 (8), full (13) |
| 5 | 29 | `hit_light_*`, `stagger_done` | hit reactions | full |
| 6 | 4 | `death` | unknown | 2 (1) |
| 7 | 71 | vehicle enter/exit, `manned_turret_enter` | vehicles; `aim_horizontal`, `aim_vertical` blends | full |
| 8 | 3 | `jump_land` | jumping | full |
| 9 | 5 | `downed`, `downed_done` | downed | full |
| 10 to 12 | 2 each | `dead` | face; 11 and 12 additive | 3 |
| 13 | 4 | `death`, `ragdoll_death` | death and ragdoll (type 5) | full |

160 of 434 event names are known (the Turret Anim Probe's `anim_names.h`). [format]

### Variables

`gunner_traverse`, `move_speed` (default 2), `arm_wrestle`, `aim_vertical`, `0xED675808`, `0xB69E7C41`, `turn_speed`,
`move_angle`, `aim_horizontal`, `steering_turn`, `exertion`, `turn_rate`. [format]

| Variable | Use in the machine | Tag |
|---|---|---|
| `move_speed`, `move_angle` | 8-way locomotion blends: tents 45 degrees apart times `tent(move_speed; 0, 2, 10)` | [format] |
| `0xED675808` | an angle from -200 to 200: turn-in-place blends (clips at 0, +-10, +-90, +-180) | [format]; "turn angle" [guess] |
| `0xB69E7C41` | values 0 and 10 pick clips in layers 0, 1, 3; a stance or alert mode | [format]; meaning [guess] |
| `aim_horizontal`, `aim_vertical` | only in vehicle states and type 3 states | [format] |

### Locomotion playback speed (layer 0, expression 0)

| Gait | Speed expression | Tag |
|---|---|---|
| jog | clamp(`move_speed` / 3, 1, 4.5) | [format] |
| jog variant | clamp(`move_speed` / 3, 1, 1.5) | [format] |
| sprint | clamp(`move_speed` / 5, 1, 1.5) | [format] |
| walk | clamp(`move_speed` / 2, 0.2, 2), or with 2.4 or 1.5 as the top | [format] |

So a walk clip plays at speed 1 when the trooper moves at 2 m/s. Author it to cover 2 m per second of clip, a jog 3
m/s, a sprint 5 m/s. [guess, strong]

### Masks

| Mask | Non-zero bones | Used by |
|---|---|---|
| 0 | right clavicle, shoulder, elbow, hand, twist, `weapon_aim_r`, all fingers | layer 1 (16 states) |
| 1 | upper body: spine1 0.1, spine2 0.2, chest, neck, head and face, **both clavicles, shoulders, elbows, hands**, fingers | layers 1 (2), 4 (8) |
| 2 | none (all 0) | layers 2, 6 (one state each) |
| 3 | face only (eyes, lids, brows, cheeks, mouth, jaw, `head_aim`, `head_cam`, `head_tip`) | layers 10 to 12 |
| 4 | spine1 0.2, spine2 0.4, chest 1 | no state |

401 of 435 states use no mask (full body). [format]

### IK chain and its weights

| Field | Value |
|---|---|
| chain table | count 1 |
| chain 0 | type 1, 2, name `IK_left_hand` (`0x967E19F8`), 5, bones 19 / 28 / 35 (`l_shoulder`, `l_elbow`, `l_hand`) |
| state IK lists | (0, 0.0) in 163 states, (0, 1.0) in 2 (layers 6 and 8) |

[format] game.dll binds a chain named `IK_left_hand` on a non-Helldiver unit to a weapon's `IK_left` (0x7B7380,
0xB4D890; [left-arm-ik.md](left-arm-ik.md)). That is this chain. [code] for the bind, [guess, strong] that it is the trooper's.

### Constraints by layer

| Constraint | Bone | States listing it |
|---|---|---|
| 0 | -1 | layer 0 (5), layer 2 (7) |
| 1 | 43 `weapon_aim_r` | layer 0 (8), layer 1 (3), layer 3 (9), layer 4 (10) |
| 2 | -1 | layer 2 (2) |
| 3 | 24 `head_aim` | none [format] |

Which bones a constraint rotates is not in the readable part of the record. An aim constraint on `weapon_aim_r` most
likely turns the spine and right arm toward `aim_target`. [guess]

## Runtime: what a C mod can call

| Call | Where | Use | Tag |
|---|---|---|---|
| trigger event (unit, event) | engine interface `[game.dll+0x3326308]`, `[+0x18]` slot +0x370 | send an animation event | [code]; Anim Log Probe hooks it |
| has event (unit, event) | same table, slot +0x350 | whether the machine handles it | [guess, strong] |
| aim path (context, unit, event, ptr) | `[+0x08]` slot +0x5D0 | the Helldiver's aim events | [code] |
| `UnitAnimationFindVariable` / `Has` / `Get` / `Set` | helldivers2.exe 0x201C20.. | variables; the game rewrites them each update | [code]; rewrite seen by War Journalist [other tool] |
| `UnitCrossfadeAnimation` (unit, clip id, layer, blend, loop, offset) | 0x200D80 | play a clip directly on the animation player | [code] |
| `UnitCrossfadeAnimationSetTime` | 0x201130 | scrub a crossfade | [code] |
| `UnitHasAnimationStateMachine` / `Blender` | 0x2016B0 / 0x2016E0 | checks | [code] [played] by HellForge's checks |
| `UnitAnimationBoneMode` / `RootMode` | 0x202DE0 / 0x202DA0 | which channels drive bones; how root motion moves the unit | [code] |
| `UnitAnimationFindConstraintTarget` / `SetConstraintTargetPosition` | 0x202EA0 / 0x203120 | move `aim_target` or `look_target` | [code] |
| IK set target / bind / enable | Unit table +0x280 / +0x288 / +0x2A0 | own or switch off a chain | [code] [played] on the Helldiver |
| `UnitSetLocalPose`, `SetLocalRotation`, `UnitLocalPose` | 0x1FCAD0, 0x1FC7A0, table +0x18 | bone writes after the animation update | [code]; see photomode.md |
| `UnitSetBonesLod` | 0x202D30 | bones LOD | [code] |
| `WorldUpdateAnimations` | 0x1B0670 | the world's animation update; hook after it to write bones | [code] |

Not mapped in HellForge: `set_animation_bone_mode`, `animation_get_state` / `set_state`,
`disable_animation_state_machine`. War Journalist uses them from Lua. [other tool]

## Ragdoll, hit zones and physics

- Ragdoll is a state type (5) with a profile name hash at state +0x84 (`default` on the trooper). The ragdoll's
  bodies come from the unit's physics, bound to bones. [format] [guess]
- Hit zones are the unit's physics actors (`UnitActorByName`). They sit on scene-graph nodes, so they follow the pose:
  posed as legs, the arm actors become the front legs' hit zones. [code] for the call, [guess] for the following
- A dead turret ragdolls with the trooper's joints and limits: a human ragdoll in a bug's shape. [guess]

## Route A for the mobile turrets

Keep the trooper's machine and replace what it plays. Everything below edits the **copy** under
`0x4023FEAC01C93D06`, so real SEAF keep theirs.

| Step | What | Needs | Unknown |
|---|---|---|---|
| 1. Log | Run the Turret Anim Probe in a mission with the turrets. List the events the AI sends and the variables it sets. | the probe (built, not yet played) | which of 435 states the turret ever enters |
| 2. Pick clips | From the log, map the 528 clip ids to a few new ones: idle, walk, jog, turn left/right, fire, hit, plus a neutral pose for the rest. | a table of state to clip ids (this note's parser, rewritten in the repo) | whether a shorter or longer clip breaks a state's end-event timing (0x4C is relative to the end, [guess]) |
| 3. Author | Animate in Blender on the turret's rig: arm bones as front legs, head as gun mount. Walk at 2 m/s per playback second. | HD2SDK on the stick bug unit (88 trooper bones). Every bone keyed. | whether the trooper's clips key the root (root motion) or the AI moves the unit [guess: the AI's mover] |
| 4. New clip ids | Make a clip resource per new id in the patch: HD2SDK "Duplicate Entry" on a trooper clip, then save the action into it. | the trooper's archive loaded in HD2SDK | HD2SDK refuses to import ids the rig's machine lacks; after step 5 the copy lists them |
| 5. Remap | Overwrite each old u64 clip id in the copy's state clip lists with its new id. The file size and every offset stay. | a small tool of our own (Python), read-only on the game's file, writing the patch copy | none for the format [format]; in-game effect [guess, strong] |
| 6. Free the front legs | Zero the arm and hand bones in masks 0 and 1, keeping spine, chest, neck and head. Point layer 1 and 4's full-body states at mask 1. All in place. | HD2SDK's mask weight editor, or step 5's tool | whether type 2 blends in layer 1 still look right; whether the gun bone needs mask 4 instead |
| 7. Stop the IK | Set the two (0, 1.0) IK weights to 0. Or call IK enable(unit, 0, 0) at spawn. | step 5's tool, or the left-arm-ik calls | whether the game rebinds and re-enables the chain on wield |
| 8. Aim | Remove constraint 1 from the 0x70 lists (set count 0), or keep it if it turns only the gun. Optionally move `aim_target` from the mod. | step 5's tool; `UnitAnimationSetConstraintTargetPosition` | which bones constraint 1 turns; whether `head` follows `look_target` |
| 9. Weapon | Decide where the trooper's rifle attaches; `attach_hand_r` is a front foot on this rig. | a look in game | the attach bone the AI uses [guess: `attach_hand_r`] |
| 10. Test | One state first: replace only the walk clips, play, then widen. | the turret kit | foot sliding, hit zones, ragdoll look |

### What makes route A cheap

- **No layout change.** Clip ids, mask weights, mask indices, IK weights and list counts are fixed-size fields. A
  remapper rewrites them in place, so nothing moves and no offsets need rewriting. [format]
- **Many to few.** Pointing many states at one clip is allowed; states only name ids. [format] The 8-way locomotion
  blends can all name one forward walk, so a turret that strafes slides sideways. [guess]
- **Licence.** Ship the copy's state machine as a patch built on each player's machine, or with the asset kit, as the
  repo does for game bytes. Never commit the game's file. [code] (`docs/modding/data.md` in HellForge)

### What still blocks a clean result

- No tool writes a character machine with new states. Route A avoids needing one.
- HellForge's data spec refuses a mesh on the trooper's unit, so the turret stays an HD2SDK patch.
  [played] (Andoris 0.4.0)
- Whether the trooper's clips are shared with other units, which matters only if a clip id is overwritten instead of
  remapped. Remapping never touches them. [guess]

## Open questions

| Question | How to settle |
|---|---|
| Which events and variables the turret AI drives | Turret Anim Probe log |
| The two unnamed variables (`0xED675808`, `0xB69E7C41`) | the same log while turning and on alert |
| Constraint records' bone chains and the (0, *a*, *b*) target triples | read the engine's constraint setup, or toggle one per state in a test copy |
| 0x88 list = active jiggle bones (jiggle-bones.md); 0x1C = randomize mode | Helldiver test edits |
| Link types 1, 3, 4, 5 | swap one link's type in a copy |
| Root motion on the trooper | `UnitAnimationRootMode` on a trooper in game |
| The trooper's clip format (quantized or float, beats) | its clips are not in the connected folders; read one in HD2SDK |

## Sources

- The repo's notes above, `probes/anim-log-probe`, and `probes/turret-anim-probe` (branch `turret-anim-probe`).
- HellForge: `docs/modding/animations.md`, `docs/modding/models.md`, `src/HellForge.Core/GameData/Animation.cs`,
  `native/mod-sdk/hellforge_functions.h`.
- HD2SDK Community Edition 3.12.0 on the PC: `stingray/state_machine.py`, `bones.py`, `animation.py`, `__init__.py`
  (read as data; no licence, nothing copied).
- The `stickbug-test` patch, parsed read-only; the state names and event names hashed against game.dll strings.
- [Bitsquid: low-level animation system](https://bitsquid.blogspot.com/2009/11/bitsquid-low-level-animation-system.html),
  [part 2](https://bitsquid.blogspot.com/2011/10/low-level-animation-part-2.html).
- Stingray help: [states](https://help.autodesk.com/cloudhelp/ENU/Stingray-Help/stingray_help/animation/animation_controllers/anim_ctrlr_states.html),
  [clip state properties](https://help.autodesk.com/cloudhelp/ENU/Stingray-Help/stingray_help/animation/animation_controllers/clip_state_properties.html),
  [transitions](https://help.autodesk.com/cloudhelp/ENU/Stingray-Help/stingray_help/animation/animation_controllers/transitions.html).
- [HD2 Modding Wiki: animation](https://boxofbiscuits97.github.io/HD2-Modding-Wiki/animation/overview.html),
  [filediver](https://github.com/xypwn/filediver).
