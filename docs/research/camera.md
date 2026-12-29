# Camera control (build 25480438; read from code 2026-12-29, what was played is listed first)

[code] read in the game's code. [played] seen running. [guess] inferred. All offsets game.dll unless `exe`.

## Played (bridge, `run camera`, 2026-12-29, alone, Gehenna Dungeon)
- Push with a 1.5 s blend, a moving shot, back in 1 s, a cut (0 s) both ways: all as described. The view direction is the target's.
- A cut to a place 60 m away: full detail at once.
- During a shot she still walks, and by the **shot's** direction: hold her input. Aiming and crouching in a shot pushes nothing over it.
- After `back` the player looks where the shot looked: store her view direction before the shot and put it back (how: open).
- **Do not start while she aims in first person**: the shot sat 7 m off its place, and after `back` her view stayed off with the dark aiming edge until the
  next aim ended. End the aim first.
- The HUD stays on. Not played: hiding it, death, hits, mounting, respawn in a shot, sound, co-op.

## What we had
- HellForge's terminal camera [played, theirs]: hooks `EngineRenderStep` (exe+0x689BC0), finds the camera unit nearest World+0x230920, sets its
  pose with `UnitSetLocalPose` + `UpdateUnit`. Their hook is taken on build 25480438; a mod's own needs hf->hook on the same address (not checked).
- Our kits only read the pose (World+0x230920). Hoshino reads the queue below (kind 6 = aiming in first person) [played].
- SDK: CameraSyncFrustum/SyncRange/SetLocal, WorldPlayCameraShake (exe+0x337810) / WorldStopCameraShake (exe+0x22D8A0), CreateViewport.

## The game's camera system [code]
`[+0x346D560]`: +0 engine camera, +8 camera unit, +0x0C pose 4x4 (rows right, forward, up, position at +0x3C), +0x180 world,
+0x1F8 tail, +0x1FC head, +0x200 ring of 32 records of 0xE8, +0x1F00 a copy of the last pushed. The newest record wins.

| Record | |
|---|---|
| +0 u16 | kind: 0 fixed, 1 moving at a speed, 2 look at a unit's node, 3 the camera unit's own pose, 4 follow a Helldiver, 5 follow another entity (mounted), 6 first person aim, 7 a variant of 4, 8 ride a unit's node (cutscenes), 10, 11 death or spectating [guess], 12 look at a unit from behind another |
| +0xA4 | easing: 0 cut, 1 step, 2 linear, 3 to 6 curves, 7 smooth in and out, 8 to 10 its variants |
| +0xA8 / +0xAC / +0xB0 / +0xB4 | blend seconds / elapsed / delay / backwards |
| +0xB8 / +0xC4 / +0xC8 | result: place, vertical fov (radians), rotation (quaternion) |

- `0x1279190(cam, dt, render)` each frame: puts its own last pose back on the unit, updates every record, blends from oldest to newest,
  drops the older ones once the newest has blended in, writes pose and fov to the engine camera, `UpdateUnit`.
- `0x127A420(cam, dt)` at the end of GameUpdate (0xAB5000): shake, first person, final pose, and the sound listener from that pose.
- So a pose set in the render step never reaches the game (aim, sound, the next frame); a pushed record reaches all of it.
- `[[+0x3326340]+0x10E8] == world && +0xAC218 != 0`: both updates skip (the camera is frozen).

| Call | |
|---|---|
| `0x127D1F0(cam, float at[3], float q[4], int easing, float seconds, float fovDegrees)` | push a fixed camera (fov 0: the present one); returns the record. Used by the game |
| `0x127D470(cam, unit, node, float fovRadians, int easing, float seconds)` | push "ride this unit's node"; fov 0 is read from the node's scale. easing 0 also links the camera unit to it, undone when the record goes |
| `0x127BBD0(cam, entity, unit 0, set 0)` | push the follow camera; returns the record |
| `0x1296250(any, 1)` | the same for the local Helldiver, as after a cutscene |
| `0x12807A0`, `0x12809C0` | push kinds 2 and 12 |
| `0x12771D0(cam, record)` | freeze a record where the view is now (kind 0) |
| `0x173A120(float q[4], const float pose[16])` | pose to quaternion |

Hard cuts of the game also set `[+0x3326340]+0x10C4 = 1` and `+0x78AC014 = 1` (temporal effects start anew [guess]).

## Game shots
Cutscenes push kind 8 onto a camera node of an animated unit (0x1296340), which includes the hellpod and extraction shots [code for the cutscene
code; which shot is which is a guess]. A kind 4 record pushes a new follow camera when the Helldiver's camera set changes (aim, crouch), so stop it before pushing ours [code];
once it has left the ring nothing was seen to do so [guess]; SetPlayerAvatar (0x607820:
respawn), mounting, death and the game's cutscenes push on top of ours at any time [code].

## Which way
1. **Boss shots and ultimates: push a record.** Kind 0, and write +0xB8, +0xC4, +0xC8 of our own record each frame for a path (the update leaves kind 0
   alone). Or spawn a hidden unit, move it and push kind 8 on it: "a camera of our own". End: 0x1296250, then edit easing and seconds.
2. **Free camera for recordings while the Helldiver plays on: the render step override.** Aim, input and sound stay with the player.
3. **Second view:** the engine has CreateViewport, Viewport.set_output_render_target, Application.render_world. It renders the world twice; no user of it
   was read. Not worth it for a boss shot: cut instead. [guess]

- Shake: WorldPlayCameraShake; it is laid over the final pose. Roll: tilt the pose's right and up rows. Zoom: fov.
- HUD: hook the HUD's draw 0x12EB670 (hud, dt, show) and pass show 0 [the call is played, this use is not].
- Input: with a pushed camera, walking goes by the shot's direction [played], so hold the input: after the input copy 0x12F72B0 clear her
  actions (Hoshino clears one that way [played]). HellForge's HF_UI_MENU screen holds it too but shows a cursor and closes on Esc.
- Safety: cancel hits in HF_ON_DAMAGE_PRE for each player shown the shot, plus half a second.
- Never leave a shot behind: give back on a time limit, at the Helldiver's death, a new avatar, mission end, and when the newest record is not ours.
- First person: hidden head and arms are the kind 6 record's business; start a shot only outside it, or cut.

## Co-op
The queue is each machine's own; nothing is sent. The host sends one message (shot id, boss's network id) with hf->send, each machine plays the shot
from its own table when it arrives (reliable, in order). Up to a ping apart. Damage must be cancelled on the machine that applies it.

## Far shots
Many systems read the camera's place from this object (some 280 functions), so detail follows a pushed shot [code for the readers, guess for what each does].
With the render step override they stay with the player: fine within the hall, may show low detail far away [guess].
