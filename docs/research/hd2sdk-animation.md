# HD2SDK and Helldiver animations

Tags: [code] read in the add-on's source (read as data, never run); [docs] from the HD2 Modding Wiki or GitHub pages;
[guess] inferred, needs a test. Source: `Boxofbiscuits97/HD2SDK-CommunityEdition` at `cb2383f` (2026-12-01, v3.12.0),
cloned to `hd2sdk-research/repo`. Also checked: the original `kboykboy2/io_scene_helldivers2` (`hd2sdk-research/orig`),
the fork `z11a/HD2SDK-CommunityEdition` (stale, 2024) and every branch of `RaidingForPants/HD2SDK-CommunityEdition`
(the animation code's author, `hd2sdk-research/rfp`).

## Answer first

1. **Yes, it reads and writes clips.** Type `animation` = `0x931e336d7646cc26` (`AnimationID` in
   `utils/constants.py`). The writer emits **float keys only**: every bone that is in the bones resource and in the
   Blender armature, every frame at a fixed 30 fps, rotation always, position when "Save Bone Positions" is on (the
   default), never scale. All rest poses are stored as floats. This matches what Gunslinger ships. [code]
2. **Yes, it imports the rig.** Importing a unit builds an armature from the unit's transforms and stores
   `BonesID` and `StateMachineID` on it. A clip's bone *i* is the *i*-th name in the bones resource; the add-on matches
   it to the Blender bone of that name. [code] For the Helldiver, import the avatar unit
   (`content/fac_helldivers/cha_avatar/avatar_helldiver`, Super Destroyer Interior 2 archive `5556372446766824087`). [docs]
3. **It replaces an existing clip id.** Save writes into the clip whose id starts the action's name. A new id needs
   "Duplicate Entry" first, and then nothing plays it. HD2SDK cannot add states, events or links to a state machine. It
   edits only blend-mask weights (and, when bones are added, mask sizes). Its "Animation ID" field is not written back
   on save. [code]
4. **HellForge writes clips too, but differently.** It writes quantized clips plus a whole new bones resource and state
   machine, from JSON, for **unit copies** (weapons). It has no Blender input, does not read float clips, and cannot read
   or edit the Helldiver's state machine. [code] Missing for an arm pose: a Helldiver state-machine editor (append a
   state, event and link), a left-arm IK switch-off, and a way to get a Blender pose into a new clip id.
5. **No licence.** Neither the Community Edition nor the original has a licence file, now or in git history. Default
   copyright applies: reuse the format knowledge and methods, not the code. [code] [docs]

**Recommended pipeline:** author the pose in Blender on the avatar rig with HD2SDK, export it as a float clip into a
duplicated (new) clip id, and use that only as *input*. Convert it with our own tool into HellForge's clip format for a
new id. Add the state with a HellForge writer for the Helldiver's machine (the recipe in `smdecode` section 6), and
switch the left-arm IK chain off at runtime. Replacing an existing clip id, Gunslinger style, works with HD2SDK alone,
but it changes every state that uses that clip.

## 1. Reading and writing the clip

### Where

| What | Where |
|---|---|
| Type hash | `utils/constants.py`: `AnimationID = 10600967118105529382` (`0x931e336d7646cc26`); also `BoneID` `0x18dead01056b72e9`, `StateMachineID` `0xa486d4045106165c` |
| Parser / writer | `stingray/animation.py`: `StingrayAnimation.load` / `save`, `AnimationEntry.load` / `save`, `AnimationBoneInitialState` (quantizers) |
| Blender to clip | `StingrayAnimation.load_from_armature(context, armature, bones_data)` |
| Clip to Blender | `StingrayAnimation.to_action(context, armature, bones_data, state_machine_data, animation_id)` |
| Operators | `__init__.py`: `ImportStingrayAnimationOperator` (`helldiver2.archive_animation_import`), `SaveStingrayAnimationOperator` (`helldiver2.archive_animation_save`); loaders `LoadStingrayAnimation`, `SaveStingrayAnimation` |

### Format as HD2SDK reads it [code]

- Header: `unk` u32, bone count u32, length f32 (seconds), file size u32, hash count u32, hash-2 count u32, then the
  u64 lists, then a u16 (`unk2`). The second list is what the `smdecode` notes call beats (hash, time).
- Per-channel flag bits (3 per bone: position, rotation, scale; 1 = quantized), then each bone's rest pose:
  quantized (3 x u16 / smallest-three u32 / 3 x u16) or float (3 f32 / 4 f32 / 3 f32).
- One f32 per entry of the first hash list, then the key stream, ended by u16 `3`, then a u32 size. The whole body is
  written twice. HellForge's `AnimationClip.Write` does the same.
- Key entry header (`AnimationEntry.load`): bits 6..7 of byte 1 give the type.
  - Type 1, 2, 3: a quantized scale, position or rotation key. Bone in 10 bits, time in 20 bits of milliseconds.
  - Type 0: a u16 subtype, then a u32 bone and an f32 time in seconds. Subtype 4, 5 and 6 are float position (3 f32),
    rotation (4 f32, x y z w) and scale. Subtype 2 is an event the add-on calls "triggers sounds?".
- Additive: the add-on treats a clip as additive when any rest scale is 0 (`is_additive_animation`).

### What the writer emits (`load_from_armature`) [code]

- It keeps the original clip's type-0 subtype-2 entries (sound or event triggers) and drops all its other keys.
- It also keeps the header from the original clip: `unk`, `unk2`, both hash lists and the hash floats. Beats and
  their times survive even when the new clip's length differs.
- Rest poses come from the pose at frame 0, every channel float (`compress_* = 0`). Rest scale is always 1, or 0 for
  additive.
- Keys come for frames 1 to `ceil(end)`, for every pose bone whose name is in the bones resource:
  - subtype 5 rotation, always;
  - subtype 4 position, only when `Hd2ToolPanelSettings.SaveBonePositions` is on (default on);
  - no scale keys.
- The key time is `int(1000 * frame / 30)` ms, stored as f32 seconds. Entries are sorted by their own time.
- Values: for non-additive clips, `parent.matrix.inverted() @ bone.matrix`, the local transform in the parent's
  space. For additive clips, `matrix_basis`, the offset from rest.
- Length is `(end - start) / 30`. The keys still start at frame 1, so an action that does not start at 0 is cut
  wrong.

### Limits and pitfalls

| Limit | Detail | Tag |
|---|---|---|
| Fixed 30 fps | baked per frame; Blender's own fps is ignored on export and set to 30 on import | [code] |
| No scale keys | only the unmerged branch `RaidingForPants:animation_scaling` (2025-11-27) writes subtype 6 | [code] |
| Bone set = bones resource | the clip's bone count is the bones resource's names from `StingrayEntityRoot`. A bone in the resource but missing from the armature gets rest (0,0,0), identity, and no keys | [code] |
| Every bone, every frame | there is no channel selection and no key reduction. A 0.167 s pose is small; a long clip is big | [code] |
| Root motion | no special handling: `StingrayEntityRoot` is keyed like any bone. Whether the engine extracts root motion from it is unknown | [code] / [guess] |
| Additive | supported only by overwriting a clip that is already additive (detected from rest scale 0). The wiki warns that "Save Bone Positions" can break additive clips in game | [code] [docs] |
| Key order | float keys are sorted by their own time. HellForge found that quantized streams send key *n* when key *n-2* is due. Whether float keys need that order is untested; Gunslinger's clips play, so the simple order is probably fine | [guess] |
| Rotation quantizer bug | `compress_rotation` picks the largest component by signed `max`, not by magnitude, and does not flip the sign. It only runs when an existing quantized clip is re-saved through `add_bone` (adding animated bones to a unit). New exports are all float | [code] |
| Bone index range | 10 bits (1023) for quantized keys, u32 for float keys | [code] |
| Length | 20-bit ms (about 1048 s) for quantized keys, f32 for float | [code] |

## 2. The rig and bone names

- **Armature**: `stingray/unit.py` `CreateModel` builds an edit bone per transform of the unit. It names each bone from
  `Global_BoneNames` (hash to name), or by the decimal hash when the name is unknown. It sets the custom properties
  `BonesID` and `StateMachineID` on the rig object. [code]
- **Names**: `LoadStingrayUnit` loads the unit's bones resource before it builds the model. `StingrayBones.Serialize`
  then adds every (thin hash, name) pair of that resource to `Global_BoneNames`. So the animated bones always get real
  names. `hashlists/bonehash.txt` names the others (5,736 names were added on 2026-11-30). [code]
- **Mapping in a clip**: not by hash. `load_from_armature` and `to_action` find `b"StingrayEntityRoot"` in the raw
  bones resource, split the remainder on NUL, and use list position = clip bone index. They match by Blender bone
  name. Renaming a bone in Blender silently drops it from the clip. [code]
- **Animated flag**: bones whose name is in the bones resource get `bone['Animated'] = True`. Ticking it on a new bone
  and saving the unit adds the bone to the bones resource. It also grows every blend mask of the state machine and adds
  a rest entry to *every* clip the state machine lists, each resaved. That is the only state-machine edit beyond mask
  weights. [code] (`unit.py` around "remove and add bones from animations")
- **Import check**: `LoadStingrayAnimation` refuses a clip whose id is not in the rig's state machine ("This animation
  is not for this armature"). So you can only *import* clips the machine already references. [code]
- **Wiki workflow**: import the player avatar, not the armour pieces. Select the rig, import a clip, edit with
  keyframe recording on, then use Object mode > right click > Save Animation. Retargeting from other games uses the
  "Bone Animation Copy Tool"; turn off location matching on hands and fingers. [docs]

## 3. Getting a clip into the game

- **Replace an id (the supported path).** `SaveStingrayAnimationOperator` takes the id from the action name: the text
  before the first space, `_` or `.`, decimal or `0x` hex. It needs a clip of that id in a loaded archive
  (`GetEntryByLoadArchive`). It copies that entry into the patch and overwrites it. The wiki says to keep the id and
  append your name. Its example replaces the salute, `507572114292837867`. [code] [docs]
- **A new id.** `DuplicateEntryOperator` (with `GenerateEntryIDOperator` for a random id) copies any entry, a clip
  included, to a new id in the patch. Renaming the action to start with that id then saves into the copy. Save does
  not check the state machine, so this works; import of that id is refused. Nothing plays it until a state names it.
  [code] [guess that nobody documents it]
- **State machines.** `stingray/state_machine.py` (`StingrayStateMachine`) reads the header and walks layers and states
  only to collect clip ids and each state's mask index (record offset 0x6C). It writes back:
  - the header and everything up to the masks as the raw bytes it read (`pre_blend_mask_data`);
  - the masks, with their weights editable (`StateMachineSetWeight`, `StateMachineBlendMaskWeightOperator`);
  - the unknown tables and ragdoll records.

  `Layer.save` is marked `# unused`, and `State` has no `save`. [code]
- **The "Animation ID" field** (`StateMachineAnimationIDOperator`, added in `5d3e6ef`, 2026-05-07) changes
  `animation_ids`, a de-duplicated list built for display. Save writes layers and states from the raw bytes, so the
  change does not reach the file. [code; not tested in Blender]
- **Forks**: no branch of the animation author's fork has a state-machine writer beyond this. [code]

So with HD2SDK alone, a modder can only replace clips the game already plays, and tune masks. Gunslinger's states,
links and selectors were made with another tool or by hand ([guess]). Its *clips* match HD2SDK's writer exactly:
float channels, every bone keyed, kinds 4, 5 and 6, u32 bone, f32 time ([guess, strong], from `smdecode` "Clips").

## 4. Compared with HellForge

| | HD2SDK | HellForge |
|---|---|---|
| Input | Blender action on an imported rig | JSON (`docs/modding/animations.md`): bones, clips (keys in seconds, local transforms), layers and states |
| Clip keys written | float (subtypes 4, 5), every bone every frame | quantized only, engine stream order (`AnimationClip.Write` in `src/HellForge.Core/GameData/Animation.cs`) |
| Clip reader | everything, including float and events | refuses float channels and float keys (`AnimationClip.Read`: "the clip has float keys") |
| Bones resource | edits the unit's (adds animated bones) | writes a new one for a unit copy (`AnimationBones.For` / `Write`) |
| State machine | mask weights only; layers and states passed through as raw bytes | writes a whole new machine for a unit copy (`AnimationStateMachine.Write`). `Read` refuses the Helldiver's machine (header 0x24..0x48 non-zero), and the reader drops selectors and some lists (`smdecode` section 2) |
| Target | any unit, by overwriting ids | unit copies (`"animations"` data-spec resource), named clip ids `<unit>/animation/<clip>`; example `examples/mods/animated-liberator`, ours `mods/mostima/animations/wand.json` (wand joints only) |
| Shipping | patch files | data spec built on each player's machine; HD2SDK patch files can ship in `data/`, and the asset kit strips the game's bytes (`docs/modding/data.md`, `assets.md`) |

### Missing to go from a Blender pose to a playable Helldiver arm pose

1. **Clip into a new id.** Either HD2SDK "Duplicate Entry" plus save, or our own converter. The converter would read
   HD2SDK's float clip, or a plain export of the action, and write HellForge's quantized clip for the avatar's bones
   resource under a new named id. A Helldiver clip must cover the avatar's whole bones list (90 entries per the masks
   in `smdecode`), with untouched bones at their rest pose. HellForge has no data-spec resource today for "a clip for an
   existing unit's bones"; that is the gap on the HellForge side.
2. **State-machine edit.** We need a HellForge writer that round-trips the Helldiver's machine byte for byte, then
   appends a state, a link and an event entry (and, if needed, a mask and an event name). `smdecode` section 6 has the
   recipe. HD2SDK cannot do this.
3. **Masking.** An arm-only pose needs a mask that covers only that arm. The left-arm mask already exists (mask 41,
   layer 18 `Override/Standing/Idle`), and layer 9 has mask 40 for the upper body (`smdecode`). [guess on fit]
   HD2SDK keys every bone, so the mask decides what the clip touches. Alternatively, make the clip additive.
4. **Left-arm IK.** Chain 4 pulls the left hand back to the weapon. Remove (4, 1.0) from the state's IK list, as
   Gunslinger does. Or call the engine's IK enable(unit, 4, 0), or write the weights every frame (`ikdecode/left-arm-ik.md`). [code] for the calls,
   [guess] for the effect.
5. **Trigger.** Send the new event through the unit interface slot +0x370 from the mod (`smdecode` section 7). [guess,
   strong]
6. **Conflicts.** A replaced Helldiver state machine or clip replaces it whole. It cannot load together with
   Gunslinger's, and Gunslinger's file is from a newer build (`smdecode` summary).

### Shortcut for a first test

Replace one existing clip with HD2SDK, Gunslinger style. Pick a clip that only the target state plays, such as a pose
in the warbond-pose layer, and ship the patch. It needs no state-machine work. It is good for checking the bone order,
the space and the IK behaviour of an arm pose before building the writer.

## 5. Licence

- The Community Edition repo has no licence file. GitHub's sidebar shows none, and no `LICENSE*` file was ever
  deleted in its 1,112 commits. Only the vendored `utils/lz4_3*/LICENSE.txt` (the lz4 package's own) exists. [code]
  [docs]
- The original `kboykboy2/io_scene_helldivers2` has no licence file either, and no animation code. [code]
- So the code is all rights reserved by default. We may use what it shows about the format, such as field layouts,
  quantizers and the float-key layout, written in our own code. We must not copy its code. [guess: general copyright
  practice, not legal advice] HellForge already has its own independent clip quantizer and writer.

Sources: [HD2SDK Community Edition](https://github.com/Boxofbiscuits97/HD2SDK-CommunityEdition),
[Wiki: animation overview](https://boxofbiscuits97.github.io/HD2-Modding-Wiki/animation/overview.html),
[Wiki: other games' animations](https://boxofbiscuits97.github.io/HD2-Modding-Wiki/animation/othergamesanimations.html),
[original add-on](https://github.com/kboykboy2/io_scene_helldivers2).
