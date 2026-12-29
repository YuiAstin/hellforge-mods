# Jiggle bones (the game's own dangling parts): findings

> The snippets it names (`run jiggle`, `run jigseaf`, `run jigsee`) are Game Bridge snippets on Yui's PC.

2026-12-29, game build 25480438. **[game]** read from the running game, **[read]** read from the game's code only.

- The engine has jiggle bones. Lua: `Unit.update_jiggle_bone_data` (unit, two names, nine numbers, one more),
  `Unit.update_jiggle_bone_orientation`, `Unit.debug_draw_jiggle_bone`, `Unit.debug_draw_all_jiggle_bones`. [game: they are in `stingray.Unit`]
- They are declared in the unit's animation set (state machine): count at set +0x44, table offset at set +0x48,
  0x38 bytes each: bone number (u32), nine floats (+4 to +0x24), a name hash (+0x28), a u32 (2 on all six), a u32 (0).
  Read by the code at `exe+0x5491E4` on. [read]
- **Helldiver (`4D1C334D294DFA97`): 6.** [game]

| # | Bone | Floats +4 .. +0x24 |
|---|---|---|
| 0 | attach_intelpad (26) | 0.5, -9.8, 0, 0, 0.1745, 0, -10, 10, 0 |
| 1 | target_designator (68) | 2.5, -9.8, 0.8, 0.5, 0.1745, 0, 0, 0, 0 |
| 2 | support (81) | 5, -9.8, 0.8, 0.5, 0.0873, 0, 0, 0, 0 |
| 3 | sling (63) | 1.5, -9.8, 0.8, 0.5, 0.1745, 0, 40, 80, 35 |
| 4 | support_mg (71) | 5, -9.8, 0.8, 0.5, 0.0873, 0, 0, 0, 0 |
| 5 | attach_samplepouch (54) | 1, -9.8, 0, 0.5, 0.1745, 0, 0, 0, 0 |

  -9.8 is gravity; 0.1745 and 0.0873 are 10 and 5 degrees (the "Half Cone" limit, by the string beside the code). What the
  other numbers are is a guess (a length or mass first; stiffness and damping at 0.8 / 0.5). Not tested.
- **SEAF trooper (`75F7E96AF7DCD303`): none** (count 0, no table). [game]
- Not tried: adding a table to a copy of a set (as `own_gesture.h` copies the SEAF set), the update call on a bone
  without one, the debug draw.

The snippet that read them: `bridge\run\jiggle.dll` (`run jiggle`, writes `bridge\jiggle.txt`).

## Adding one to the SEAF set, in place (2026-12-29) [game]
- Her unit (the Hina Boss Model pack) has `support`, `support_mg`, `sling`, `backpack` and `cape1` among its nodes, but
  not in the 88 bones the SEAF set animates. [read: the pack's file]
- `run jigseaf` wrote a one-entry table within reach of the SEAF set (count +0x44 = 1, offset +0x48) with the data pad's
  numbers and a 0.8 rad cone. About 20 troopers were spawned after it, no crash.
- **No movement seen.** Tried on l_elbow, head_tip, jaw and l_toe, two troopers with and two without each time, the bone's
  axes against its parent's (`run jigsee`): the same in both groups. (l_elbow first looked different; it was the two
  idle stances, which troopers without the entry show too.)
- Not known why: the entry may need more than these fields (its name hash is looked up in a map, `exe+0x5494B0` on), or
  the set's count is read when the set loads, not per unit. The code that moves a jiggle bone each frame has not been read.
