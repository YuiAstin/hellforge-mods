# Jiggle bones (the game's own dangling parts): findings

> The snippets it names (`run jiggle`, `run jigseaf`, `run jigsee`) are Game Bridge snippets on Yui's PC.

2026-12-29, game build 25480438. **[game]** read from the running game, **[read]** read from the game's code only.

- The engine has jiggle bones. Lua: `Unit.update_jiggle_bone_data` (unit, two names, nine numbers, one more),
  `Unit.update_jiggle_bone_orientation`, `Unit.debug_draw_jiggle_bone`, `Unit.debug_draw_all_jiggle_bones`. [game: they are in `stingray.Unit`]
- **A jiggle bone needs two things (2027-01-02): an entry in the set's table, and its number in the list of every state it should swing in.**
  A state record's +0x88 (count) / +0x8C (offset from the state) lists the jiggle bones active while it plays. Each frame `exe+0x54DAC0` gathers the
  lists of the states now playing, one per layer, and moves those bones only (`exe+0x54E0D0`). With no state naming it, an entry does nothing. [read]
- In the Helldiver's set two layers name them: layer 10 has `1` in 797 of 816 states, layer 25 `0, 5, 3, 2, 4` in 3 of 7. All six, and no other
  value in the 31 layers. [file] (That list had been guessed to be "muted layers".)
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

  The setter behind `Unit.update_jiggle_bone_data` (`exe+0x54C700`) gives their sense: +4 length (the tip's distance from the joint), +8 gravity,
  +0xC and +0x10 the spring's two numbers (which is stiffness, which damping: not checked), +0x14 the limit's angle (radians), +0x18 one more,
  +0x1C to +0x24 the rest turn (three angles); the u8 at +0x30 is the limit's kind: 0 Sphere, 1 Cone, 2 Half Cone, 3 Hinge. [read]
- A unit's own state is made when it is spawned (`exe+0x5491E4`): the entry's bone number is looked up in the set's bone list for a name, the name in the
  unit's nodes. **An entry whose bone the unit lacks is skipped and the later ones move up a place**, while the states' lists and the table keep counting
  them: added bones belong at the end of the table, and only in a set whose every unit has them. The state lists must not be filled while units made
  before the entry are alive: they have no room for it. [read]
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
- Why: no state of the SEAF set named it (see above).

## It works (2027-01-02) [game]
- `run jigon` adds the entry and names it in all 435 states of the SEAF set's 14 layers, before any trooper is there. Troopers made after it had a loose left
  forearm.
- Measured on the head (length 0.3, cone 1.2 rad), two troopers with it and two without in the same scene, five readings each: how far the head stays
  upright on its neck was 0.96 to 1.00 in 9 of 10 without, 0.27 to 0.87 in 9 of 10 with. No crash.
- The patch is in the game's memory, for every user of that set, until the game closes. A mod needs a set of its own for its character (a copy, as
  `own_gesture.h` makes).

## For our characters
- **The player's characters** use the Helldiver's set: what is weighted to its six bones should dangle with no code. Not tried on a model of ours.
- **Hina, the boss:** her wings keep the mod's own spring (`src/wings.h`). The game's would need a copy of the SEAF set and bone names beyond its 88,
  for the same look.
