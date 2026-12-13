# DMC5's melee timing (studied for Blaze, nothing copied)

Read 2026-12-13 from Yui's own DMC5 install: `re_chunk_000.pak` (KPKA v4, murmur3 UTF-16 path hashes, zstd/deflate
entries) with a small reader of our own (`D:\DMC mods\claude-study\pak.py`), the clips decoded by hand. Only timings
and track names are noted here; no DMC5 data goes into any mod.

## How an attack clip is built

Motion lists (`.motlist.85`, `mlst`) hold `mot ` entries (version 65, 60 fps); each has CLIP blocks (version 27):
nodes (track groups), properties of 0x70 bytes (name offset at +0x20 into the ASCII table, start/end frame at
+0x04/+0x08, type at +0x14: 1 bool, 6 int, 10 float, 14 enum; key start index at +0x48, key count at +0x50), keys of
0x28 bytes (frame at +0, value at +0x10). A bool property is "on" from its start to its end frame.

Track groups per attack: `app.SequenceTracks.ColliderReqTracks` (reqId1-8: collider requests; the hit windows),
`app.PlayerNeroTrack` / `app.PlayerDanteTrack` (input windows, rotation, weapon placement, rumble),
`app.SequenceTrackObject.AnimationMoveTrack` (movement), `app.SlowTrack` (MotionSpeed), camera shake, sound, VFX.

## Nero, Red Queen ComboA (frames at 60 fps)

| Hit | Hitbox on | Next swing remembered (AttackReserve02) | Next swing starts (AttackStart02) | Steering (RotationSpeed) | Pause-combo (AttackStart01) | Combo restarts (AttackStart00) | Anything (AllStart) | Clip length |
|---|---|---|---|---|---|---|---|---|
| A1 | 16-21 | 13-28 | 28-59 | 0-16 | 40-59 | 60+ | 55+ | 100 |
| A2 | 12-17 | 12-27 | 27-59 | 0-16 | 40-59 | 60+ | 65+ | 111 |
| A3 | 16-21 | 19-34 | 34-59 | 0-14 | 40-59 | 60+ | 60+ | 101 |
| A4 (finisher) | 22-28 | (restart 27-37) | (restart from 37) | 0-24 | - | 37+ | 66+ | 131 |

A4 also has rumble 24-26 and camera shake 23-25 (on the hit). Jump cancel: remembered from about the hit frame, allowed
5-10 frames after the hitbox ends. Gun: a few frames later. Hitstop is not in these clips (likely the attack
collider's own data).

Patterns:
- The next press is **remembered from (or just before) the hit frame for 15 frames (0.25 s)** and fires the moment the
  hitbox ends (+7 to +12 frames). A rhythm of about 0.45-0.57 s a hit.
- **Turning is free until the hit frame, then locked.**
- **Waiting is a move:** not pressing in the remember window and pressing at frames 40-59 takes the pause-combo branch;
  after frame 60 the combo starts over.
- Long tails (100-131 frames) are only recovery: every action can cut them from frame 55-66.
