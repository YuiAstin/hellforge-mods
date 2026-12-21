# Left-arm IK chain at runtime (build 25480438)

## Outcome (played)

- **Both views work now (Hoshino 0.5.49 to 0.5.55):** no IK chain. A two-bone solve of her own poses the left arm
  after the game's animation step, as Dual Pistols does (method below). Checked in game on 0.5.55.
- **The IK chain takeover (Hoshino Pistol Probe 0.1.0 to 0.2.2) works in third person only:** unbind chain 4, enable
  it, weights 1, pose the target each frame. The wrist turn has to be measured once and orthonormalized (measuring it
  every frame crashed the game's IK). In first person the writes went to her body, which is hidden there.
- **The engine unit table is filled after game load:** resolve the IK calls lazily, not at HF_EVENT_GAME_LOADED.

### The method that works (Hoshino 0.5.55)

| Step | What |
|---|---|
| Hook | The animation step `helldivers2.exe+0x556350` (called at exe+0x1B1091, rcx = `[world+0x230050]`). Pose after the original, before the linked-units step (exe+0x1B1124), so guns hanging on the hand follow the same frame. |
| Which unit | The unit the held pistol hangs on (weapon object +0x1D0): her body in third person, the first-person arms unit (`d0cf4d493ca08bed`) while aiming down the sight in first person. It changes as she aims. |
| Joints | Body: `l_shoulder` 44, `l_elbow` 46, `l_hand` 47, `attach_hand_l` 48 (child of 47), `aim_weapon` 33. First-person arms: 10, 12, 13; `attach_hand_l` 6 hangs on node 5, outside the arm. Look them up by name. |
| Target | From the right hand, along the body's `aim_weapon` frame (rows: forward, left, up). Third person 0.30 m left, 0.08 m down, 0.07 m back; first person 0.23 m left, 0.12 m down. Reach clamped to 96 % of the arm. |
| Solve | Two-bone solve with a pole out, down and back. Hand rotation: the right hand's, mirrored. Write locals with `UnitSetLocalPose` and the world matrices of the whole subtree into the scene graph, in passes until every child is done (node order is not parent-first). |
| First-person gun | `attach_hand_l` 6 is not under the arm, so carry it with the hand: set it to the hand's world pose times the body's hand-to-attach local. |
| Blend | Only while aiming, eased in and out over 0.15 s; out of aiming the game's own animation is left alone (running, idle). |

Scene graph per unit object (vtable +0xE8): +0x10 node count, +0x20 locals (16 floats: rotation rows, position,
scale, pad), +0x28 world matrices (4 rows of 4, position at 12..14), +0x38 parents (u32: low 16 bits kind, 1 = own
node; high 16 bits the node).

### Checking it with the game bridge

1. In a mission in Assault, press C (her pistol; key 2 draws the normal sidearm) and hold RMB.
2. `pose <unit> l_hand` and `pose <unit> r_hand`, with her unit from the log line "her pistol is out ... her unit".
   Project the difference on the `aim_weapon` rows: expect the spacing in the table above.
3. First person: tap Alt while RMB is held (Alt alone does nothing). The pistol's unit becomes the arms unit (logged);
   pose that unit's joints the same way. The log's aiming check gives the gun's distance to `attach_hand_l` (about
   0.04 m when held).

How to free one Helldiver's left arm from the weapon's IK chain at runtime, from a HellForge C mod.

Tags: [code] read from bytecode or disassembly (game.dll dump, or the exe code bytes that HDR checks); [guess] inferred,
needs an in-game test. "HDR" is the third-party mod Hell Dead Redemption 0.19.3. It was read as data only.

## Answer first

- The left arm is IK chain index 4, name hash `0x0C92A44D`. The engine exposes three per-unit IK calls in its Unit API
  table: **set target pose**, **bind** and **enable**. [code]
- The game has its own off switch: `enable(unit, chain, 0)`. game.dll calls it for both arm chains through a helper
  (game.dll+0x823C80) and in a second loop. [code] HDR never switches the arm off. It takes the chain over:
  it unbinds the chain, enables it, writes its weights every frame and sets its target pose every frame. [code]
- Each chain has an 88-byte runtime row. +0x38 is the **target weight**, +0x3C the **current weight**. The engine
  blends current toward target each frame. Entering a state rewrites the target from the state's (chain, weight)
  list. [code] So a weight override has to be written every frame. HDR does that. [code]
- HDR has nothing for first person. `block_aim` only swallows the game's ADS input while the left fire key is held.
  `dual_secondary` is only a config switch: copy secondaries as left guns. [code]

## 1. Engine calls

The Unit API table is `[[game.dll+0x3326308] + 0x18]`. HellForge names it `HfEngineApi.unit` (helldivers2.exe+0x27C8F10).

| Slot | exe RVA | Signature | Meaning | Tag |
|---|---|---|---|---|
| +0x268 | read at runtime | `u32 (u32 unit)` | IK chain count | [code] game.dll use |
| +0x270 | read at runtime | `i32 (u32 unit, u32 chain_name)` | chain index by name, -1 if none | [code] game.dll use |
| +0x280 | 0x203750 | `void (u32 unit, u32 chain, const float xf[16], u32 flag)` | set the chain's target pose; HDR passes flag 0 | [code] |
| +0x288 | 0x203850 | `void (u32 unit, u32 chain, u32 target_unit, u32 target_node, u32 extra)` | bind the target to a node of another unit; all 0 unbinds | [code] |
| +0x2A0 | 0x203A80 | `void (u32 unit, u32 chain, u8 on)` | enable or disable the chain | [code] |
| +0x18 | 0x1FC520 | `UnitLocalPose` | used by HDR to read bones | [code] |
| +0x40 | 0x1FC7A0 | `UnitSetLocalRotation` | used by HDR to drive the elbow | [code] |
| +0x90 | 0x1FD220 | `UnitWorldPose` | | [code] |
| +0x6D0 / +0x6D8 | 0x1FE590 / 0x1FE5E0 | `UnitHasNode` / `UnitNode` | | [code] |

HDR checks each slot's pointer against exe base + RVA before use. The probe should do the same.

### The game's own uses (game.dll) [code]

| Site | What it does |
|---|---|
| 0x823C80 `(mgr = [game.dll+0x3326D20], unused, entity, u8 on, u8 arms_only)` | finds chains `0x0C92A44D` (left arm) and `0x2AB9644B` (right arm) by name and calls enable on both. With arms_only 0 it enables or disables every chain. Called from 8 places, among them pairs that turn the arms off and back on around an action. |
| 0x8226F0 (from the wield function at 0xB4D890) | binds the left-arm chain to node `IK_left` (`0x67C94E4B`) of a weapon unit. The weapon customization record's +0x12F4 picks which unit. |
| 0xA5DE80, 0xA7AD36 and others | assisted reload: binds the arm chains to `IK_left_assisted` / `IK_right_assisted`, then unbinds them (0, 0, 0) |
| 0x7B7380, 0xB4D890 | bind a chain named `IK_left_hand` (`0x967E19F8`) on another unit to a weapon's `IK_left`. This is not the Helldiver's chain. |

## 2. Data layout

From HDR's lookup, which checks every step (unit vtable code, count 8, name hash, chain record bytes). [code]

| Step | Read | Check |
|---|---|---|
| unit | `UnitFromHandle(unit_handle)` (exe 0x9D8C0) | not NULL |
| state machine instance `ctrl` | `[unit + 0x178]` | the unit vtable's +0x1B0 entry is `48 8B 81 78 01 00 00 C3` (`mov rax,[rcx+0x178]; ret`). enable calls this same slot. |
| IK object `ik` | `[ctrl + 0x30]` | `u32 [ik + 0x378] == 8` (chain count) |
| rows | `[ik + 0x380]`, 0x58 bytes each, row = rows + chain * 0x58 | |
| chain names | `u32 [[ctrl + 0x188] + chain * 4]` | `== 0x0C92A44D` for chain 4 |
| chain record | `[row + 0x10]` points into the state machine file's IK chain table | 22 bytes `01 00 00 00 02 00 00 00 4D A4 92 0C 05 00 00 00 0B 00 0F 00 11 00` (type 1, 2, name, 5, bones 11/15/17) |
| bindings | count `u32 [ctrl + 0x198]` (at most 64), array `[ctrl + 0x1A0]`, 16 bytes each | entry: chain u32, extra u32, target_unit u32, target_node u32 |

### The row (0x58 bytes)

| Offset | Field | Tag |
|---|---|---|
| +0x10 | pointer to the chain record in the state machine resource | [code] |
| +0x34 | u8 enabled (HDR restores it via enable with this byte) | [guess, strong] |
| +0x38 | f32 target weight: the state's (chain, weight) entry is written here on state entry | [code] 0x54B3E0 |
| +0x3C | f32 current weight: each frame `cur = t * target + (1 - t) * cur` | [code] 0x560843 |
| +0x40 | f32, set to 0 on state entry (blend timer) | [code] write, [guess] meaning |
| +0x44 | f32, set to 0.05 on state entry (blend time) | [code] write, [guess] meaning |
| +0x48 | u32, set on state entry | [code] write, meaning unknown |

The row is likely per unit: it belongs to the instance (`ctrl`), not the shared file, and it holds what the per-unit enable
call sets. [guess, strong] Test: the row address changes after a respawn.

### HDR's names

| Name | Is |
|---|---|
| `uid` | the Helldiver's unit handle (the 0x3326420 component of the avatar entity, field "unit") |
| `ctrl`, `row` | the addresses above |
| `raw` | an 88-byte snapshot of the row when taken; the source for restoring +0x34 and +0x38..+0x47 |
| `binding` | the chain's binding entry {extra, unit, node}, or none |
| `last_weights_bytes` / `right_weights` | the 16 bytes HDR last wrote to +0x38 of chain 4 / chain 7 |
| `main_raw` | identity bytes of the main weapon, to notice a weapon change |
| `restore_ik` | the chain state saved by an earlier run, reused for restoring |

## 3. What HDR does each frame [code]

1. **Take over once**: snapshot the row, then `bind(uid, 4, 0, 0, 0)` and `enable(uid, 4, 1)`.
2. **Every frame**: build the left hand's target as a world matrix. Convert it to the pose layout. Call
   `pose(uid, 4, xf, 0)`. Write the 16 bytes at row+0x38 as {w, w, 0, 0}. w is a 0..1 raise blend, 0 during the main
   gun's reload (the hand lets go).
3. **Watch rebinds**: from 0.1 s after starting, if the game has bound the chain again, unbind it again (not during the
   main reload).
4. **Restore**: only if the unit's ctrl and row are unchanged. Re-bind the saved binding, or (0, 0, 0) if none.
   Call enable with raw+0x34. Copy raw+0x38..+0x47 back, but only if those bytes still equal what HDR last wrote.

Pose layout from a 4x4 world matrix m (rows: x axis, y axis, z axis, position) [code]:

| xf | Value |
|---|---|
| 0..8 | the three axis rows, each normalized |
| 9..11 | position (m[12..14]) |
| 12..14 | the three axis lengths (scale) |
| 15 | 0 |

## 4. Recipe for the probe

### Resolve (once per unit)

1. `api = [game.dll+0x3326308]`, `ut = [api+0x18]`. Check ut+0x280/+0x288/+0x2A0 against exe+0x203750/0x203850/0x203A80.
2. Get `chain = ((i32(*)(u32,u32))ut[0x270])(unit, 0x0C92A44D)`. Expect 4; stop on -1.
3. Walk section 2 with every check. Save the 88 row bytes and chain 4's binding entry. Log row, ctrl, the binding and +0x34..+0x47.

### Option A: chain off (closest to "switch off")

- Start: `enable(unit, chain, 0)`.
- Every frame while the left pistol is out: if +0x34 is non-zero, log it and call `enable(unit, chain, 0)` again. If
  +0x38 or +0x3C is non-zero, log the values and write 0.0 to both. Leave +0x40/+0x44: with target and current both
  0, the blend stays 0 whatever its factor.
- Restore: `enable(unit, chain, saved +0x34)`. Write the saved +0x38..+0x47 only if your last write is still there.

### Option B: own the chain (HDR's way, if A leaves the hand on the grip)

- Start: `bind(unit, chain, 0, 0, 0)`, `enable(unit, chain, 1)`.
- Every frame: `pose(unit, chain, xf, 0)` with xf = where `l_hand` should be, in world space. Then write
  {1, 1, 0, 0} at +0x38. If the bindings array gets a chain-4 entry again, unbind.
- Restore: re-bind the saved entry, or (0, 0, 0) if none, then as option A.

### Log and verify

| Check | Expect |
|---|---|
| chain index, count, name, 22-byte record | 4, 8, match, match |
| +0x34 / +0x38 / +0x3C / +0x44 each frame, before your write | which game event rewrites them: aim in, aim out, ADS, reload, weapon switch |
| the chain-4 binding in third person, in first-person ADS and after a switch | whether first person binds another unit or node |
| `UnitWorldPose(l_hand)` against the bound node's world position | whether IK still pulls the hand |
| row address after respawn | changes (the row is per unit) |

## 5. Keeping the arm free in first-person ADS

- If option A frees the hand in third person but first-person ADS still shows it on the grip, the aim clip itself holds
  the arm there. Gunslinger had to edit those clips for this. [guess, strong] Option B overrides the clip pose. HDR
  uses it for both its idle and aim poses. [code]
- Driving bones with `UnitSetLocalRotation` from a per-frame update only works if it runs after the animation
  update. HDR does it for elbow corrections. Its own notes say this is not verified in game. [guess]
- Why moving the gun's `IK_left` node fails in first person is not settled. Two candidates: a weapon animation resets
  the node, or the binding points at another unit or node. The binding log above settles it. [guess]

## Code patterns (build 25480438)

Literal bytes as HDR and HellForge check them. `??` marks a rel32 call target, so the pattern survives the callee moving.

| Function | Module + RVA | Pattern |
|---|---|---|
| IK set target pose (slot +0x280) | exe 0x203750 | `48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 30 41 8B E9 49 8B F8 44 8B F2 8B F1 E8 ?? ?? ?? ?? 48 8B C8 48 8B D8` (call bytes `E8 46 A1 E9 FF`) |
| IK bind (slot +0x288) | exe 0x203850 | `48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 30 41 8B F1 41 8B E8 44 8B F2 8B F9 E8 ?? ?? ?? ?? 48 8B C8 48 8B D8` (`E8 46 A0 E9 FF`) |
| IK enable (slot +0x2A0) | exe 0x203A80 | `48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F8 8B F2 E8 ?? ?? ?? ?? 48 8B C8 48 8B D8 4C 8B 08 41 FF 91 B0 01 00 00 48 85 C0 75 46 4C` (`E8 26 9E E9 FF`) |
| bind body on ctrl (checks +0x198/+0x1A0) | exe 0x551B30 | `48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8D 99 98 01 00 00 45 33 D2 44 8B 1B 41 8B E9 48 8B F1 45 85 DB 74 2D 48 8B B9 A0` |
| state entry writes row weights (mid-function) | exe 0x54B3E0 | `41 8B CC 8B 14 C8 49 8B 81 80 03 00 00 4C 6B C2 58 48 6B CA 58 F3 41 0F 11 44 00 38 49 8B 81 80 03 00 00 45 33 D2 44 89 54 01 40` |
| per-frame weight blend (mid-function) | exe 0x560843 | `46 0F 2F 44 01 3C 0F 28 D7 F3 0F 5C D1 F3 42 0F 59 4C 01 38 F3 42 0F 59 54 01 3C F3 0F 58 D1 72 0A 41 0F 2F D0 0F B6 D2 0F 47 D5 F3 42 0F 11 54 01 3C` |
| unit vtable +0x1B0 target (ctrl getter) | exe, via the vtable | `48 8B 81 78 01 00 00 C3` |
| UnitFromHandle | exe 0x9D8C0 | HellForge mapping `UnitFromHandle` |
| game's arm IK on/off helper | game.dll 0x823C80 | `40 55 48 83 EC 30 44 3B 05 ?? ?? ?? ?? 41 0F B6 E9 0F 84 ?? ?? ?? ?? 44 8B 91 00 01 00 00 44 8B 99 08 01 00 00` |

The exe RVAs of UnitFromHandle, UnitLocalPose, UnitSetLocalRotation, UnitWorldPose, UnitHasNode and UnitNode match
HellForge's mapping byte for byte, so HDR targets this build. The slot +0x268 and +0x270 functions are not known
statically. Read them from the table and log their RVAs.

## How Dual Pistols poses the arms (read from its source)

Dual Pistols 1.0.1 (endeavourxj, Nexus 19716) ships its source. It was read as data: no code of it is used. Tags:
[file] its source says so, not checked in the game here.

| Question | Its answer | Tag |
|---|---|---|
| Which unit shows in first person? | A first-person arms unit of the Helldiver's rig, not her body. The held weapon hangs on it (the weapon object's +0x1D0). | [file] |
| How is that unit found? | The unit the weapon hangs on, when it is not her body. Its bones are looked up by the body's bone names. | [file] |
| When are bones written? | In a hook on the animation step (helldivers2.exe+0x556350), after the original, for the main world's animation system (world +0x230050). | [file] |
| How? | `UnitSetLocalPose` on each bone, and the world poses written into the scene graph, since nothing recomputes them before the linked units step. | [file] |
| Is the IK chain used? | No. Each arm reaches its pistol with a two-bone solve of its own. | [file] |
| Clips? | Third person: none swapped any more; the arms are posed each frame. Its holster, draw and reload motions are baked from the game's clips into tables. | [file] |

What this means for the first-person failure above:

- Played (Hoshino 0.5.41): aiming down the sight in first person, her pistol hangs on another unit (resource
  `d0cf4d493ca08bed`) that has `l_hand` and `attach_hand_l`; out of it, on her body (`4d1c334d294dfa97`). It changed
  20 times in 100 s as Yui aimed. So the first-person arms are a unit of their own. [played]
- The earlier bone writes went to her body, so they could not show in first person. [guess, strong]
- A model for her left hand in first person hangs on that unit's `attach_hand_l` (Hoshino 0.5.42, not yet played).

## Unknown

- Whether `enable(…, 0)` survives state changes and the game's own arm on/off calls. Log +0x34 per frame.
- The meaning of +0x40/+0x44/+0x48, the pose call's last argument and bind's fifth argument (the game passes 0).
- Where the game's per-frame IK update runs relative to the C mod's tick. A state change in the same frame may pull
  the hand for one frame.
- The first-person cause (section 5).
