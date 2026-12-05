# War Journalist (DBF_PhotoMode): how it poses the Helldiver

What the HD2 photo mode `HWG90/DBF_PhotoMode` does, how, and what it offers the Hoshino left-hand problem and the
Mostima cast animation.

Tags: [code] read in the repo; [guess] inferred, needs an in-game test. Source: commit `917fbe1` (11 Nov 2026,
"War Journalist 1.4.1"), cloned read-only to `scratchpad/photomode-src`. Nothing was built, run or imported.
Paths below are relative to that clone.

## Answer first

- It is a **Lua 5.1 mod** for Boot Mod Loader, Chef's Shared Loader or LLL, not a C mod. Natively it has only a small
  MinHook DLL for the hover-pack movement update, plus helpers for input and screenshots. [code]
- **Posing:** it calls `Unit.set_animation_bone_mode(unit, 'ignore')`. Then it writes `Unit.set_local_pose` for scene
  nodes 8..92 and calls `World.update_unit`. 'ignore' stops the animation writing bones into the scene graph, so the
  writes stay. [code]
- The mode is **per unit, not per bone**. 'ignore' freezes the whole body, arms and legs too. [code]
- **It only poses with time stopped.** The time-step multiplier is set to 0, or 1e-14 with a hover pack.
  It never holds a pose against live animation. [code]
- Even frozen, the game **sets the bone mode back** to `position_and_rotation` every update on a body that was moving.
  The mod sets 'ignore' again every update *and* every render. [code]
- **Clips:** it never plays clips or sends animation events on the Helldiver. An offline Python/Lua tool decodes the
  game's `.animation` files (type `0x931E336D7646CC26`) into one sampled local pose per emote. The runtime writes
  that pose from code. [code]
- **Camera:** it finds the game's own rendering camera unit and writes that camera's local position, rotation and fov.
  It does this in a wrapper around the boot script's global `render()`, before the game's render. [code]
- **First person:** none for the arms. "Handycam" is its own head-mounted camera. When the gameplay camera comes within
  about 0.16 m of the head (native first-person ADS), Handycam yields to it. It also hides helmet/torso meshes with
  `Unit.set_mesh_visibility`. [code]
- **IK:** nothing. No IK chain calls, no weight writes. [code]
- **Licence:** no licence for the repo as a whole, so all rights are reserved by default. Some files carry their own
  licence (see section 7). We only learn methods from it.

## 1. How it hooks in [code]

| What | How | Where |
|---|---|---|
| Entry | A loader table `{on_enable, on_update, on_disable}`. Needs `mod.host_loader` (Boot Mod Loader) or `LiveLuaLoader`. | `freecam/steam51.lua:15-268` |
| Per-frame update | `on_update` → `runtime.tick()` | `steam51.lua:255` |
| Render hook | Replaces the global `render` with a wrapper. Before the game's `render(...)` it runs `self.render()`: camera writes, Handycam. After the call returns it runs `render_freeze_after_game()`: pose holds, POV mesh hiding. | `freecam/steam_runtime.lua:2705-2742`, `2385-2394` |
| Time freeze | Wraps `Application.set_time_step_policy` and calls it with `('external_multiplier', 0)`, or 1e-14 with a hover pack. Re-asserts the value at most once a second if another mod changes it. | `steam_runtime.lua:30-185` |
| Memory reads | A memory reader from the loader (`host_native.lua`). It checks the exe/game PE timestamps (`0x6ad78c0d` / `0x6ad7c05d`, game build 26568081) and code bytes before every native read. | `freecam/subject_backend.lua:7-60` |
| Native hook | MinHook on the jump-pack movement update (game.dll 0x9B4790 in its build). Passes a zero dt while frozen. | `freecam/native/hover_guard.cpp:112-200` |

Its comment on the order: "Hold after the game callback … Running before it lets native scene/bone work overwrite our
correction." (`steam_runtime.lua:2383`).

## 2. Posing a Helldiver [code]

### Fixed emote poses (`subject_poses.lua`)

1. `capture`: check the rig (107 nodes, names, parents). Save `Unit.animation_bone_mode` (stock value
   `position_and_rotation`) and the local poses of nodes 8..92 as `Matrix4x4Box`. (`subject_poses.lua:190-206`)
2. `apply`: `set_animation_bone_mode(unit,'ignore')`, then `set_local_pose(unit, i, pose)` for i = 8..92. Node 8
   (`boss`, the body root) is written only for full-body poses. Then `World.update_unit`, then re-place the cape
   meshes. (`subject_poses.lua:222-231`)
3. `restore`: write the saved poses back, restore the mode, `World.update_unit`. (`subject_poses.lua:232-243`)
4. It refuses unless the scene is paused: "Pause entire action to hold a fixed pose". (`subject_poses.lua:365`)

It never writes nodes 1..7 (entity root, FBX node, `root`, `climb_ref`, `attach_cam_1`), so world placement stays the
game's. (`subject_poses.lua:203-204`)

### Bone editor (1.4.0+)

- `freecam/pose_editor.lua` has no engine calls. It holds per-bone Bend/Swing/Twist angles. It composes each as
  `base_q * Rz(bend) * Ry(swing) * Rx(twist)` in the bone's own frame (`:122-127`). It also has swing-twist "natural
  limits" (`:89-108`), an aim-at solver for a parent bone (`:139-162`) and offsets in metres.
- `freecam/steam_subject_native.lua` writes the result. It calls `set_local_pose` per node, reads the node back and
  checks every one of the 12 floats (`:584-610`). It sets the mode with `set_animation_bone_mode` (`:629-648`) and
  commits with `World.update_unit` (`:650-686`).
- When the game took the body back, `reconcile()` drops the edits instead of fighting (`:688-701`).

### Freeze hold: posing a body frozen mid-stride (`windows_freeze_pose_probe.lua`)

This is their answer to "make bone writes stick against the animation":

1. **Capture** all 107 local poses while time is still running, except cape bones 35..42 and the carry sockets
   23, 24, 25, 28, 31 and 32. The game re-places those every frame. (`:22`, `:145-160`)
2. **In each update** (`tick`): if the mode is back to `position_and_rotation`, set it to 'ignore' again.
   (`:171-189`, `take_back` `:74-90`)
3. **In each render, after the game's render()**: make sure the mode is 'ignore'. Write every node whose current
   local pose differs from the captured one, then call `World.update_unit` once. (`:191-226`)
4. **Release:** put the original mode back. The pose is not rewound; the animation simply takes over again.

Their findings:

- "The game resets the body's mode during its update; taking it back only at render showed one animated frame."
  So they take it back in both places. (`:172-174`)
- **Pinning** with `Unit.animation_get_state` / `animation_set_state` keeps the animation running. Each update it puts
  the state back to the frozen instant. "The game reset it every frame and ~46 bones were fought per frame", which was
  worse. It is off. (`steam51.lua:200-202`, probe `:65-73`)
- **Pausing** with `Unit.disable_animation_state_machine`: "pausing broke the arms after Resume even with the state
  snapshot restored". It is off. (`:76-88`)
- With the state machine paused or pinned, the game still moves node 1 (the root). Writing it back flickered, so
  they read the root again before each pass. (`:207-210`)
- Without 'ignore', replaying local poses alone did not hold the body. It still spun and flipped. The user accepted
  only the version that claims 'ignore' after render. (`archive/research/docs/WINDOWS-FREEZE-SKELETON-TRIAL.md:72-79,
  124, 128-129`)

### The rig (stock 107-node Helldiver, resource `4d1c334d294dfa97`)

Their node numbers are **Lua 1-based** scene graph indices. Node 1 is `StingrayEntityRoot`, and parent 0 means none.
(`freecam/assets/steam_subject_poses.lua` header) HellForge's C calls take 0 as the root, so the **C index is Lua − 1**.
[guess, strong] Look nodes up by name with `UnitHasNode`/`UnitNode` anyway. Mods such as Diver Dock holsters move
sockets or add a 108th node. (`steam_subject_native.lua:172-176`)

| Lua node | Name | Lua node | Name |
|---|---|---|---|
| 8 | boss (body root) | 43 / 66 | l_clavicle / r_clavicle |
| 9 | boss_aim | 45 / 68 | l_shoulder / r_shoulder |
| 10 | hips | 46 / 69 | l_shoulder_twist / r_… |
| 22, 27, 29 | spine1, spine2, chest | 47 / 70 | l_elbow / r_elbow |
| 33 / 34 | attach_weapon / aim_weapon | 48 / 72 | l_hand / r_hand |
| 35..42 | cape1..cape8 | 49 / 85 | attach_hand_l / attach_hand_r |
| 90, 91, 92 | neck, head, head_aim | 65 / 71 | l_hand_twist / r_hand_twist |
| 50..64 | left fingers (pinky 50, ring 53, middle 56, index 59, thumb 62; 3 each) | 86 | weapon_aim |

Full table: `freecam/pose_editor.lua:26-33`.

## 3. Animation clips and the state machine [code]

- `tools/subject_pose_decoder.lua` is a CPU sampler for HD2 `.animation` resources. Its format reference is
  HD2SDK Community Edition `animation.py`/`unit.py`/`bones.py`, and it is derived from Epic-LUT's
  `player_authored_clip.lua`. It reads the 90-bone list (`4d1c334d294dfa97.18dead01056b72e9`), samples
  position/rotation/scale curves at a time and gives local poses.
- `tools/convert_emote.py:10` holds a 85-entry `CHANNELS` list: the animation bone channel for each scene node 8..92.
  That is the link between clip data and node indices.
- `tools/subject_pose_catalog.json` maps animation events to states to clips in the Helldiver's state machine
  `4d1c334d294dfa97.a486d4045106165c`. Examples (layer, state, clip):

| Event | Layer / state | Clip |
|---|---|---|
| action_salute_01 | 8 / 178 (hold), 8 / 176 | e32b270524630569, 070b422612518deb |
| action_wave_01 | 8 / 199 | f7d81dbe0142b9ee |
| emote_taunt | 8 / 135 | a4950a590f729419 |
| emote_pushup_ascent | 8 / 113 | 6e017d965bc755f4 |
| emote_boom / emote_draw | 8 / 89, 8 / 96 | 1dd4e2e2016e3bd2, f439ec70399a3624 |
| emote_cheer / emote_howdy / emote_thumbsup | 14 / 7, 14 / 8, 14 / 11 | 74ea76a444305978, 0c198d86cdbe6fae, 9b9cab445dfb0b90… |

Layer 8 holds the emotes and actions (states 72..236) and layer 14 the gestures. The poses in the mod are offline
samples of these clips. At runtime it never sends `action_*`/`emote_*` events. "No gameplay events, animation graph
swaps or time steps." (`subject_poses.lua:1`)

Other animation-API uses:

- The movement probe writes the state machine variable `move_angle` with `animation_find_variable` and
  `animation_set_variable`. The game wrote it back within 0.16 s. (`windows_movement_probe.lua:76-91`)
- `windows_animation_source.lua` lists entities' `AnimationBlenderComponent` read-only.

## 4. Camera [code]

`freecam/steam_camera.lua`:

- `open()`: `World.debug_camera_pose(world)` gives the rendered camera pose. It scans `World.units` for units with
  `Unit.num_cameras == 1` whose `Camera.world_position` matches. On a tie it compares the full pose. (`:48-94`)
- Each frame it writes `Camera.set_local_position(camera, unit, v)`, `Camera.set_local_rotation(camera, unit, q)` and
  `Camera.set_vertical_fov`, then `World.update_unit` on the camera unit. The target local pose is
  `target * inverse(world_pose) * Camera.local_pose`. (`:149`, `:205-212`)
- Release writes the original values back, but only where they still equal its own last write. (`:261-280`)
- This runs in the pre-render part of the `render` wrapper. That matches HellForge's terminal camera, which hooks
  `EngineRenderStep`: a pose set before it is what the frame renders.
- Handycam (`steam_handycam.lua`, `windows_handycam_ads.lua`) mounts that camera at the `head` node with yaw/pitch
  offsets. It treats "camera within 0.163 m of the head after a right/middle click" as native first-person ADS, versus
  1.132 m in normal aim. Then it yields the camera. (`windows_handycam_ads.lua:2`)

## 5. Visibility [code]

- `windows_pov_visibility.lua` and `windows_mesh_visibility.lua` find the render units attached to the selected
  skeleton. A unit counts when the bones it shares with the body have the same world matrices. They group the units by
  bone (helmet: head, above 1.58 m; torso: chest/spine; cape: cape1). They hide them with
  `Unit.set_mesh_visibility(unit, index, false, 'default')` and restore them on exit.
- `subject_backend.lua:20-21` checks the Lua binding (`exe+0x3f4c80`, a jump thunk) and that the mesh object's visible
  byte is at **+0xDC**.

## 6. Engine calls and offsets, mapped to HellForge

### Lua API → HellForge function (build 25480438)

| Lua call (where) | HellForge | Note |
|---|---|---|
| `Unit.local_pose` (`steam_subject_native.lua:144`) | `UnitLocalPose` 0x1FC520 | 12-float Matrix4x4 in Lua |
| `Unit.set_local_pose` (`subject_poses.lua:227`, probe `:224`) | `UnitSetLocalPose` 0x1FCAD0 | |
| `World.update_unit` (`subject_poses.lua:229`) | `UpdateUnit` 0x1B2DC0 | takes the unit object |
| `Unit.animation_bone_mode` (`steam_subject_native.lua:250`) | `UnitAnimationBoneMode` 0x202DE0 (Unit table +0x210) | Lua string ↔ bits |
| `Unit.set_animation_bone_mode` (`subject_poses.lua:224`) | **not mapped** | see below |
| `Unit.animation_get_state` / `animation_set_state` / `disable_animation_state_machine` / `enable_…` (probe `:59-104`) | not mapped | |
| `Unit.animation_find_variable` / `has` / `get` / `set_variable` | `UnitAnimationFindVariable` … `UnitAnimationSetVariable` | |
| `Unit.scene_graph_parent`, `num_scene_graph_items`, `has_node`, `node`, `world_pose`, `world_position`, `alive`, `resource_name`, `num_cameras` | `UnitSceneGraphParent`, `UnitNumSceneGraphItems`, `UnitHasNode`, `UnitNode`, `UnitWorldPose`, `UnitNodeWorldPosition`, `UnitAlive`, `UnitResourceName`, `UnitNumCameras` | |
| `Unit.set_mesh_visibility`, `Unit.mesh` | `UnitMesh`, `UnitNumMeshes`; no setter mapped | |
| `Camera.set_local_rotation` / `set_local_position` / `set_vertical_fov` | `CameraSetLocal` (queues the local matrix), `CameraSyncFrustum` (fov) | |
| global `render()` | `EngineRenderStep` 0x689BC0 | |
| `Application.set_time_step_policy('external_multiplier', x)` | not mapped | |

### Code bytes compared with `mappings/functions.json`

Their checks target game build 26568081, so the RVAs differ from 25480438.

| Their check | Bytes | HellForge match |
|---|---|---|
| Unit registry lookup `exe+0xA06B0` (`subject_backend.lua:22`) | `48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 35 <rel32>` | **`UnitFromHandle` 0x9D8C0**: same up to the rel32 [code] |
| Unit vtable +0x1A8 = `48 8B 81 68 01 00 00 C3` (`mov rax,[rcx+0x168]`) (`subject_backend.lua:259`) | blender at **unit+0x168** | `UnitAnimationBoneMode`'s code calls `FF 92 A8 01 00 00` (vtable +0x1A8): the same getter [code] |
| bone-mode getter reads `8B 88 64 01 00 00 85 C9` (`subject_backend.lua:269`) | mode = u32 at **blender+0x164**, ≤ 7 | `UnitAnimationBoneMode`: bits 1 position, 2 rotation, 4 scale [code]. 'ignore' is 0 and `position_and_rotation` is 3 [guess, strong] |
| bone-mode setter writes `89 B8 64 01 00 00` at `exe+0x3F1F40` (Lua binding `exe+0x3F1F50`) | `mov [rax+0x164], edi` | not in HellForge. The engine-side setter is probably in the Unit table near +0x208/+0x210. Find it at runtime: a slot whose code calls vtable +0x1A8 and stores to +0x164. [guess] |
| unit+0x178 is the state machine (`subject_backend.lua:256` comment) | | matches the IK write-up's `ctrl = [unit+0x178]` [code] |
| Unit children: first child +0x1D8, next sibling +0x1E0 (`exe+0x28E6E0`) | | matches `WorldLinkUnit` (child list at the parent's +0x1D8) [code] |
| registry: units `[reg+0x88]`, count `[reg+0x98]`, generations `[reg+0xA0]`; handle = index (low 22 bits) \| generation << 22 (`subject_backend.lua:36-44`) | | same object as `UnitFromHandle` reads [guess, strong] |

## 7. Licence [code]

- **No top-level LICENSE** and no licence statement in the README. All rights are reserved by default. Do not copy its
  code.
- Per-file licences: `tools/subject_pose_decoder.lua` and `build_subject_pose_frames.py` are 0BSD (HWG90; the decoder is
  derived from Epic-LUT). Vendored code: Bingus (0BSD), Link (MIT), MinHook (BSD-2). `tools/chef-LICENSE.txt` is
  Th3chef's, all rights reserved with exceptions.
- What we use here are facts and methods (bone mode, timing, offsets, file formats), not code.

## 8. What helps problem 1: Hoshino's left hand in first-person ADS

What carries over:

1. **Bone writes stick only if the animation does not transfer that frame.** The animation writes every bone each
   update, IK included [guess, strong: IK runs inside the state machine, see `left-arm-ik.md`]. So a left-arm
   override must run **after the animation update and before the render** of the same frame. [code: their camera
   timing; their note that taking the mode back only at render showed one animated frame]
2. **'ignore' is all or nothing.** Setting it would freeze the legs, the right arm and the camera's head bone too, so it
   is not a way to free one arm in gameplay. [code]

Recommended test (no IK calls needed):

- In a pre-hook of `EngineRenderStep`, while the left pistol is out, write the local rotations of `l_clavicle`,
  `l_shoulder`, `l_shoulder_twist`, `l_elbow`, `l_hand_twist` and `l_hand` with `UnitSetLocalRotation` or
  `UnitSetLocalPose`. Then call `UpdateUnit` once. Look the nodes up by name. [guess]
- Get the rotations by solving two-bone IK in C toward the wanted hand position, as their `pose_editor.aim` does for
  one bone. Or use a fixed held-out pose captured from third person. [guess]
- Log `UnitWorldPose(l_hand)` at three points: in the pre-hook after the write, at the next frame's pre-hook before the
  write, and the camera-to-head distance. In FP ADS the camera is about 0.16 m from `head`, against 1.1 m in normal
  aim, so that distance can flag FP ADS without a game flag. [code: their measurement]
- If the hand still snaps to the grip, the transfer happens after `EngineRenderStep`'s pre-hook. Then move the write
  to a post-hook of `WorldUpdateAnimations` (0x1B0670) for the main world. [guess]
- This is independent of option A/B in `left-arm-ik.md` and can be combined with it. Turning the chain off removes the
  pull, and the bone write overrides the aim clip's arm pose.

## 9. What helps problem 2: Mostima's cast animation

1. **Pose from code, the same timing as problem 1.** Write the bones of a sampled keyframe each frame before render,
   then `UpdateUnit`. This needs no state machine edits and no new clips in the archive. [guess, built on [code]]
   - **Upper-body cast** (legs keep running): write spine2, chest, both arms and the hands only, without 'ignore'.
     This gives a code-side blend mask. Blend the written rotation with the animated one by a weight (slerp) for
     ease-in/ease-out. [guess]
   - **Full-body cast:** set the bone mode to 0 ('ignore') for the cast. Set it again every update, because the game
     resets it on a moving body. Write nodes 8..92 except the cape (35..42) and the carry sockets
     (23, 24, 25, 28, 31, 32), then restore the mode. Their freeze hold shows this works; a running body is untested.
     [code for the method, guess for gameplay]
   - Leave nodes 1..7 to the game. Do not use `disable_animation_state_machine`: it broke the arms after resuming.
     [code]
2. **Keyframes.** Their pipeline shows the data path:
   - the bone list `4d1c334d294dfa97.18dead01056b72e9` (90 bones);
   - `.animation` type `0x931E336D7646CC26`;
   - the channel → node table (`convert_emote.py:10`);
   - local p/q/s per node.
   Author the cast in Blender on the Helldiver rig, or start from an existing clip such as an emote from section 3.
   Bake it to a small C table of per-node local quaternions at 30 fps. Write our own decoder from the HD2SDK CE format
   notes, not from their file. [guess]
3. **State machine route instead.** Their catalog confirms that layer 8 holds the action/emote states and maps events
   to states (e.g. `action_salute_01` → 8/178). That helps when adding a cast state to layer 8 next to the emotes, and
   when sending an existing event through the unit interface described in `helldiver-state-machine.md`. They never
   send events themselves. [code for the mapping]

## 10. Next steps

1. Look in the Unit table (`[[game.dll+0x3326308]+0x18]`) around +0x200..+0x230 for the bone-mode setter. Its code
   calls vtable +0x1A8 and stores to +0x164. Add it to the mappings as `UnitSetAnimationBoneMode`. Until then, a probe
   can write the u32 at `[unit+0x168]+0x164` after checking the vtable +0x1A8 bytes `48 8B 81 68 01 00 00 C3`.
   Read it first and expect 3.
2. Hoshino probe: the section 8 test, logging hand world pose and camera-to-head distance in FP ADS, third person and
   during reload.
3. Mostima probe: hold a constant upper-body pose (e.g. right arm raised) for 2 s while walking, using the section 9
   method without 'ignore'. If it holds, bake the cast keyframes. If not, try 'ignore' plus a full-body pose standing
   still.
