# Autodesk Stingray documentation: index and what it says about HD2's engine

Helldivers 2 runs on Autodesk Stingray (formerly Bitsquid). Autodesk's Stingray help is still online. This note indexes
it and paraphrases what bears on HellForge modding, mostly animation.

Tags: **[docs]** what the Stingray help says (paraphrased; Stingray 1.9, the last release, from about 2017); **[repo]**
what this repo already found, with the note named; **[guess]** a mapping between the two, untested. HD2's engine is a
fork that went its own way after Bitsquid, so the docs describe the design, not HD2's exact behaviour.

## What to read first

1. [Most relevant to the Blaze swing work](#most-relevant-to-the-blaze-swing-work): layer override rules, muted layers,
   constraints and IK, against the right-arm problem.
2. [Animation controller (state machine) rules](#animation-controller-state-machine-rules): what the docs say about
   layers, masks, states, transitions, constraints.
3. [Index](#index): every page read, with URLs.

## Reachability

| Part | Reachable | Notes |
|---|---|---|
| `help.autodesk.com/view/Stingray/ENU/` | yes, the landing page only | JS shell: sidebar titles, no table-of-contents JSON or script URLs exposed. `?guid=` links were not needed. |
| `cloudhelp/ENU/Stingray-Help/stingray_help/...` | yes | the real pages; each links its parent and children |
| Lua API reference (`cloudhelp/ENU/Stingray-Help/lua_ref/`) | yes | `obj_stingray_Unit.html` is 350 KB and was read in four parts |
| Engine C API reference (`cloudhelp/ENU/Stingray-SDK-Help/engine_c/`) | yes | `c_api_unit.h` and `plugin_api.h` read (`plugin_api.h` first 100 KB only) |
| `obj_stingray_Application.html` (Lua) | not read | fetch was not approved in this session; the package functions come from the patching / DLC pages instead |
| HumanIK SDK docs (external) | not read | HD2's IK is not HumanIK as far as the repo knows [repo] |

The same pages also exist under the 3ds Max Interactive help (`cloudhelp/2018/ENU/Max-Interactive-Help/...` and 2019,
2021), Stingray's successor; the content is near identical.

## Index

All URLs start with `https://help.autodesk.com/cloudhelp/ENU/`. `SH` = `Stingray-Help/stingray_help/`,
`LR` = `Stingray-Help/lua_ref/`, `SDK` = `Stingray-SDK-Help/`. Read = summarized below.

### Top-level sections (help sidebar)

Release Notes; Getting Started; Tutorials; Importing Assets; Building Levels; Lighting and Rendering; Creating Gameplay;
**Animation**; Creating FX; Cinematics; Creating User Interfaces; Working with Audio; **Managing Content and Resources**;
Using Entities; Playtesting; Deploying and Building; **After You Release** (patching, DLC); Experimental Features;
Editor plug-ins; Reference; FAQ; Flow node reference; **Lua API reference**. Separate books: **Stingray SDK Help**
(engine C API), Source Access Help, installation guides. [docs]

### Animation (`SH` + `animation.html`, parent)

| Page | Path | Read |
|---|---|---|
| Set up a character | `SH animation/set_up_character.html` | yes |
| Set up an animation controller | `SH animation/set_up_anim_controller.html` | yes |
| Animation controllers | `SH animation/animation_controllers.html` | yes |
| - Animation controller layers | `SH animation/animation_controllers/anim_ctrlr_layers.html` | yes |
| - Animation controller states | `SH animation/animation_controllers/anim_ctrlr_states.html` | yes |
| - Custom blend states | `SH animation/animation_controllers/custom_blend_states.html` | yes |
| - Clip state properties | `SH animation/animation_controllers/clip_state_properties.html` | yes |
| - Animation controller constraints | `SH animation/animation_controllers/constraints.html` | yes |
| - Animation controller transitions | `SH animation/animation_controllers/transitions.html` | yes |
| Add beats and flow events to animation clips | `SH animation/add_beats.html` | yes |
| Anim Controller Editor | `SH animation/animation_controller_editor.html` | yes (UI only) |
| Animation Clip Editor | `SH animation/anim_clip_editor.html` | no (UI) |
| Animation clip properties | `SH animation/anim_clip_properties.html` | yes |
| Animation constraints (overview) | `SH animation/anim_constraints.html` | yes |
| Ragdolls | `SH animation/ragdolls.html` | yes (short) |
| Basic animation concepts | `SH animation/basic_anim_concepts.html` | yes |
| Animation sampling | `SH animation/animation_sampling.html` | yes |
| Animation compression | `SH animation/animation_compression.html` | no |
| Previewing animation | `SH animation/previewing_animation.html` | no |
| Animation optimization | `SH animation/animation_perf.html` | yes |
| Trim animation clips | `SH animation/anim_trim.html` | no |
| Script interface for animation | `SH animation/script_interface.html` | yes |
| HumanIK | `SH animation/HumanIK.html` | yes (overview) |
| - The IK stack | `SH animation/HumanIK/hik_stack.html` | yes |
| - Character setup, sample/use cases, retargeting, Flow/Lua, floor contact, HumanIK through Flow | `SH animation/HumanIK/hik_charSetup.html`, `hik_sample_useCases.html`, `hik_retargeting.html`, `hik_using_FlowAndLua.html`, `setup_floor_contact.html`, `humanik_and_flow.html` | no |
| Blend shapes | `SH animation/blend_shapes.html` | no |
| Create and import a ragdoll | `SH creating_gameplay/physics/create_import_ragdoll.html` | no |

### Content, packages, patching

| Page | Path | Read |
|---|---|---|
| About the content lifecycle | `SH managing_content/content_lifecycle.html` | yes |
| Loading and unloading content at runtime | `SH managing_content/loading_unloading.html` | no (children read via search) |
| Defining resource packages | `SH managing_content/loading_unloading/defining_packages.html` | via search snippet |
| Loading and unloading packages | `SH managing_content/loading_unloading/loading_unloading_packages.html` | via search snippet (2018 copy) |
| Working with core resources | `SH managing_content/core_resources.html` | no |
| Patching your game | `SH after_release/patching.html` | yes |
| DLC and other extras / DLC database | `SH after_release/dlc.html`, `SH after_release/dlc/dlc_database.html` | via search snippets |
| About the project structure / about resources | `SH getting_started/set_up_project/project_structure.html`, `about_resources.html` | no |

### Lua API reference (`LR`)

| Page | Path | Read |
|---|---|---|
| Index | `LR index.html` | no |
| stingray.Unit | `LR obj_stingray_Unit.html` | yes (all four parts) |
| stingray.ResourcePackage | `LR obj_stingray_ResourcePackage.html` | yes |
| stingray.IdString64 | `LR obj_stingray_IdString64.html` | via search snippet |
| stingray.AnimationStateMachineComponent (entity system) | `LR obj_stingray_AnimationStateMachineComponent.html` | no |

### Engine C API / SDK (`SDK`)

| Page | Path | Read |
|---|---|---|
| Extend the engine | `SDK sdk_help/extend_engine.html` | yes |
| Useful engine plug-in interfaces | `SDK sdk_help/extend_engine/plugin_apis.html` | yes |
| About resource names and IDs | `SDK sdk_help/extend_engine/about_resource_ids.html` | yes |
| Engine C API reference | `SDK engine_c/index.html` | yes |
| `c_api_unit.h` (UnitCApi) | `SDK engine_c/c__api__unit_8h.html` | yes |
| `plugin_api.h` (PluginApiID, ResourceManagerApi, DataCompilerApi) | `SDK engine_c/plugin__api_8h.html` | first 100 KB of 240 KB |
| `c_api_world.h`, `c_api_application.h` | `SDK engine_c/c__api__world_8h.html`, `c__api__application_8h.html` | no |

## Animation controller (state machine) rules

### Layers and masks [docs]

- A controller is a stack of **layers**. Each layer is its own state machine with exactly one active state; a layer
  has a **default state** that is active at initialization.
- **Higher layers (later in the list) override lower ones, per bone, by the active state's blend mask.** A mask
  gives each bone a weight from 0 to 100%. A higher layer whose mask includes the arms overrides the base layer's arms.
- The base layer's states should use the full mask (all bones), or bones end up with no animation.
- A higher layer does not have to animate all the time: it transitions to an **empty state** (plays nothing) and the
  layers below show through.
- The docs never state the blend formula. The natural reading, and what masks with fractional weights imply, is a
  lerp per bone: result = lower x (1 - w) + this layer x w, with w the mask weight times the state's blend-in
  progress, applied layer by layer from the bottom. [guess] So **the topmost layer with a non-zero mask weight on a
  bone, in a non-empty state, decides that bone** (fully when its weight is 1).
- Masks are defined on the skeleton (the docs' "blend sets"), set per bone in the Skeleton Editor. [docs] In HD2's
  file they are the header's mask table, one weight per bones-resource entry. [repo: helldiver-state-machine.md]

### States [docs]

| Type | What it does | HD2 file [repo / guess] |
|---|---|---|
| Clip | plays one animation; with several listed, one is **picked at random by weight** | type 0 [animation-system.md, guess strong] |
| Empty | plays nothing; lets lower layers show | type 1 [helldiver-state-machine.md] |
| Additive clip | an additive clip, applied **after all non-additive animation**; meant for higher layers (recoil, hit reactions) | additive flag at 0x24 [helldiver-state-machine.md] |
| 1D / 2D blend space, custom blend | clips mixed by weight expressions on variables | type 2 [helldiver-state-machine.md] |
| Time | a variable drives the playhead; frozen otherwise | type 3, variable at 0x78 [animation-system.md, guess strong] |
| Ragdoll | activates a (full or partial) ragdoll | type 5, profile at 0x84 [animation-system.md, guess strong] |
| Group / shortcut | editor-only organisation; groups pass transitions, constraints and muted layers to children | flattened at compile [guess] |
| TransitionSwitch | picks a transition at runtime by testing an expression against intervals in order | the selectors [helldiver-state-machine.md, guess strong] |

State properties (clip state page): loop; blend mask; **randomize** (on entry, every loop, never twice in a row);
**emit end anim event** (sent slightly before the end, to leave room for the blend); **playback rate** (number or
expression, never negative: make a reversed clip instead); animations and weights; **constraints** active in this
state; **muted layers**; and timeline events (flow event at a time, enter flow event, exit flow event, anim event).
When a percent- or beat-synced transition jumps into a state, timed events before the entry point are skipped (enter
events still fire); a time state ignores all but enter/exit events. [docs]

**Muted layers**: a state can mute **higher** layers so it gets full control of bones they would override. The docs'
example is a base-layer animation muting the weapon-hand layer to animate the hand itself. Muted layers keep running
(they still take events, transition and change state); they are just blended at zero. [docs] This repo reads the
state's 0x88 list as muted layers (`[1]`, `[0,5,3,2,4]`). [repo: animation-system.md, guess]

### Expressions and blend weights [docs]

- Operators: `+ - * / **`, `sin`, `cos`, `abs`, `match`, `match_2d`, `match_range`, `match_range_2d`, `rand`.
- `match(x, c)` is a tent: 1 at c, 0 at distance 1. `match_range(x, t0, t1, t2)`: 0 at t0, 1 at t1, 0 at t2.
  `match_2d` / `match_range_2d` multiply two of them. These are this repo's ops 0x0B and 0x0C exactly, and
  `rand` is op 0x0D. [repo: helldiver-state-machine.md section 3, which tagged them guess strong; the docs confirm the
  shapes]
- A clip with weight 0 is not evaluated at all (optimization page). [docs]

### Transitions [docs]

- A transition has from, to, the event (`On`), a blend duration, a mode and, for beat modes, a beat name.
- The machine is **in the new state immediately**; the blend time only controls how long the old pose fades out.
- Modes: Immediate; Wait Until End (waits until the source is nearly done; another eligible transition cancels the
  wait); Sync-Beat-Closest-Immediate; Sync-Beat-Wait-Until-Beat (cancelled if another transition fires first);
  Sync-Percentage-Immediate (enter at the same percent); Sync-Inverse-Percent-Immediate (enter at 100% minus it).
  The repo maps link types 0 to 5 to this list in order. [repo: animation-system.md, guess] Link type 2 carries beats,
  which fits either beat mode.
- Beats are named markers on clips; a beat transition needs the beat in both clips. [docs]
- `animation_event` takes an optional parameter `ANIMATION_OVERRIDE_PERCENT_SYNC` (0 to 1) to override the percent
  of a percent-sync transition. [docs]

### Constraints and IK [docs]

- A constraint is a maths step **applied to a state's pose after that state's animations are evaluated**. Because it
  belongs to the state's pose, **it blends in and out with the state**: a hand constraint fades as fast as the
  transition that leaves the state. Constraints "work with blend sets and layering" (no further detail).
- They use some IK internally so the adjusted pose stays plausible.
- **Position constraint**: moves the masked bones to a target, scaled by each bone's mask weight (mainly for tests).
- **Aim constraint**: needs an aiming **reference bone** in the rig, animated to where the clip aims. It rotates the
  masked bones so that the reference bone points at the **constraint target** instead. The bones keep animating,
  relative to the target. Suggested mask: arms 100%, spine about 50%.
- **Constraint targets** are named positions (like variables, but 3D) set from script:
  `animation_find_constraint_target` / `animation_set_constraint_target` (Lua), `..._pose` / `_position` /
  `_rotation` (C).
- The docs list only those two types. HD2 has more: 16 constraint records on the Helldiver and an **IK chain table**
  with per-state (chain, weight) lists. [repo: helldiver-state-machine.md, animation-system.md] Stingray's public docs
  never describe per-state IK chains; that part is HD2's (or later Bitsquid's) own. [docs, by absence]
- HumanIK is a separate full-body IK stack driven from Flow/Lua, blended in by a per-constraint blend factor (0 by
  default). [docs] Nothing in the repo points at HumanIK in HD2.

### Script interface [docs]

| Lua (`stingray.Unit`) | C (`UnitCApi`) | What it does |
|---|---|---|
| `animation_event(u, event, params?)` | `animation_trigger_event(_with_parameters)` (event id32) | send an event; may transition |
| `has_animation_event(u, event)` | `has_animation_event` | does the machine know it |
| `animation_find_variable` / `animation_get_variable` / `animation_set_variable` / `animation_has_variable` | same, id32 names | variables, by index |
| `animation_get_state(u)` -> one state index per layer (nil if the layer plays nothing) / `animation_set_state(u, ...)` | `AnimationStates` | snapshot / restore states only: not playheads, variables or constraint targets |
| `animation_get_seeds` / `animation_set_seeds` | same | random seeds, one per layer |
| `animation_layer_info(u, layer)` -> time, length | `AnimationLayerInfo` | playhead of a layer; percent = time / length (experimental) |
| `animation_get_curve_value(u, object, param, i)` | same | extra animated curves (custom properties) |
| `animation_get_length(name)` | | clip length |
| `crossfade_animation(u, name, layer=1, blend=0, loop=true, "normal" or "offset")` -> id | `crossfade_animation(u, id64, ..., AnimationBlendType)` | play a clip directly; **only for units with no state machine** (or after disabling it) |
| `is_crossfading_animation`, `crossfade_animation_set_speed` (no negatives), `crossfade_animation_set_time(id, t, cap)` | same | |
| `disable_animation_state_machine` / `enable_animation_state_machine` | same | turn the machine off so crossfades drive the blender (debug/editor use) |
| `set_animation_state_machine(u, name)` | same (id64) | swap the unit's machine resource at runtime |
| `set_animation_bone_mode(u, mode)` | same | how animation drives bones: `ignore`, `transform` (default), `position`, `rotation`, `scale` and pairs. The root is excluded. |
| `set_animation_root_mode(u, mode)` / `animation_wanted_root_pose(u)` | same | root motion: default `ignore` (read the wanted root pose and apply it yourself, e.g. to the mover) or `delta_*` modes that move the root |
| `set_bones_lod(u, lod)` | `animation_set_bones_lod` | bones above the LOD freeze in local space |
| `set_animation_merge_options` | same | share evaluations among units playing the same clip |
| `set_animation_logging(u, on)` | same | log the machine's events to the console (dev builds) |
| `local_pose` / `set_local_pose` / `set_local_rotation` / `world_pose` / `delta_pose`, `teleport_local_*` | same | node transforms; `set_local_*` with keyframed physics sweeps, `teleport_*` does not |
| `node`, `has_node`, `bones(u)`, `scene_graph_link` (only to a lower index), `copy_scene_graph_local_from` | same, plus `resource_node` / `resource_local_pose` | scene graph |

HD2 equivalents the repo already uses: `UnitCrossfadeAnimation`, `UnitAnimationBoneMode` / `RootMode`, the
variable calls, constraint targets, and the trigger-event slot. [repo: animation-system.md "Runtime"] The C table's
shape (event id32 + debug name, variables by index, constraint target by id32) matches what the repo found. [guess]
None of the Stingray docs give the order of a frame's update (animation, then constraints, then script writes), so
bone writes still need the "after `WorldUpdateAnimations`" rule from [photomode.md](photomode.md). [repo]

### Clips [docs]

- Clips store each node's local position, rotation, scale; the engine interpolates between samples. Import samples at
  30 Hz.
- Additive clips: the first frame (or the skeleton base pose, or another clip's first frame) is the reference; the
  rest is stored as offsets.
- Compression: positions bit-packed 12 to 6 bytes (about 1 mm), rotations 16 to 4 bytes (about 0.1 degree),
  per-clip tolerances, and "ignore position / rotation / scale" options.
- Root motion is extracted from the skeleton's chosen **Root Motion Bone**.
- No file formats (`.s2d_anim`, `.state_machine`, `.bones`) are documented: the editor hides them behind the Anim
  Controller Editor and skeleton units. The repo's format notes remain the only source. [docs, by absence]

## Resources, packages, hashing

- **Resource ids**: a resource has a path name (`content/models/floor`) and a type name (`unit`, `material`), both
  hashed one way. 64-bit ids (`IdString64`) for resource names and types, 32-bit (`IdString32`) for things like node,
  event, variable and slot names. The docs do not name the hash; the repo uses MurmurHash64A and its 32-bit "thin"
  form. [docs] [repo: helldiver-state-machine.md]
- In Lua, `IdString64` values can only be compared for equality (`==` compares references, so use the API); they live
  one frame unless boxed. `to_hex` gives the id as text. [docs]
- **Compiled data**: one file per resource, named by the hash of its name, per platform. `.ini` files are not compiled.
  [docs]
- **Packages** (`.package`, SJSON): a map of resource type to a list of names (wildcards allowed). Loading a resource
  loads what it refers to. At deploy each package becomes one **bundle**, named by a hash (example
  `7d07839294be9576`). [docs]
- **Patches**: `<bundle>.patch_0`, `.patch_1`, ... beside the bundle. **The engine loads the newest patch first, then
  each older one, skipping resources already loaded, then the bundle**: the newest copy of a resource wins. [docs] This
  is the rule HellForge's patch files rely on. [guess]
- **Runtime**: `Application.resource_package(name)` -> `ResourcePackage.load` (background) -> `has_loaded` ->
  `flush` (bring online; blocks if not loaded) -> `unload` / `Application.release_resource_package`. [docs]
- **ResourceManagerApi** (C): `can_get(type, name)` / `can_get_by_id(type_id, name_id)`, `get` / `get_by_id` (asserts
  if the resource is not loaded), `is_online(_by_id)`, `loaded_resources(type_id, names, size)` (list loaded names of
  a type), `register_type(_with_callbacks)`, `new_open_stream(_by_id)`. [docs] HD2's `ResourceManagerGet` is this
  lookup. [repo: animation-system.md]
- **DataCompilerApi**: `add_compiler(type, version, fn)` for custom resource types, plus closed-platform and
  package-include compilers. [docs]
- PluginApiID numbers (0 plugin ... 8 unit, 9 scene graph, 31 C API, 34 material ... 40 physics cooking) are in
  `plugin_api.h`. [docs] Whether HD2 kept them is unknown.

## Other useful bits [docs]

- Animation optimization: zero-weight clips are skipped; aim constraints are expensive; bone LODs are chosen by
  script; ragdolls that never sleep keep simulating (`physics debug on` shows awake actors).
- Animation sampling: errors grow along long node chains; nodes can be linked straight to the root to avoid it.
- Scene graph: a node can only be parented to a node with a lower index (`scene_graph_link`).
- `set_local_scale` does not scale physics actors; for ragdolls deactivate, scale, reactivate.

## Most relevant to the Blaze swing work

The problem: during the CQC-9 swing, with the swing states' clips swapped for Yui's clip, the Helldiver's right arm
still follows the game's swing. The swing's upper-body states are in layer 9 (mask 40: chest, arms, neck, head).
[repo: blaze-design.md on the `blaze` branch, helldiver-state-machine.md]

What the docs settle or suggest:

1. **Higher layers win, per bone, by mask weight** [docs]. Any layer above 9 whose active state is not empty and whose
   mask covers the right arm overrides layer 9 there. Layer 3 (aim) is below 9, so on the docs' rule it cannot
   override layer 9; it matters only if layer order in the file is not evaluation order. [guess] Layer 18
   (`Override/Standing/Idle`, mask 41) and any of layers 10 to 30 are candidates. The game's swing may play a
   **second clip** in such a layer (a right-arm or weapon-hand pose), which the swap did not touch. Check which state
   each layer above 9 is in during a swing (`animation_get_state` equivalent: the per-layer state list) and which
   clips those states hold.
2. **Muted layers are the designed fix** [docs]. A state can mute higher layers to own the bones they would override,
   and muted layers keep running, so nothing breaks when they come back. If the 0x88 list is muted layers
   [repo: guess], the swing states' 0x88 lists name what the game already mutes; adding the offending layer (for
   example 18) to the custom swing states' lists should free the arm. This is also a cheap test of what 0x88 means.
3. **Constraints belong to states and fade with them** [docs]. An aim constraint rotates its masked bones (arms, part
   of the spine) so the reference bone (`weapon_aim_r`) points at `aim_target`. If a state active during the swing
   lists one in its 0x70 list (in layer 9 itself, or a higher layer), the arm is re-aimed after the clip, and it would
   look like "the arm follows something else". Empty the 0x70 list of the custom swing states as a test.
   [repo: animation-system.md reads 0x70 as constraints, guess strong]
4. **Additive states are applied after all normal animation** [docs]. If the game's swing also enters an additive
   state (additive flag 0x24) on a higher layer, its offsets land on top of Yui's pose whatever layer 9 does. Look for
   additive states entered on the swing events.
5. **IK is not in the public docs**. The right-arm chain (7, `0x2AB9644B`) with per-state weights in the 0x90 list,
   and the game's bind of arm chains to weapon nodes [repo: left-arm-ik.md, helldiver-state-machine.md], are HD2's
   own. If chain 7 is bound to a node of the chainsaw unit (an `IK_right`-style node) and the **weapon unit plays its
   own swing animation**, the right hand is pulled along the game's swing by IK whatever the body clip says. Tests:
   set chain 7's weight to 0 in the custom swing states' 0x90 lists, or switch the chain off at runtime with the
   enable call (unit table +0x2A0) for the swing's duration, as the Hoshino probe did for chain 4.
6. **The swap itself**: a transition is in the new state at once and only fades the old pose over the blend time
   [docs], so a long blend can show the game's pose briefly but not for the whole swing. A clip state with several
   clips picks **one at random by weight** [docs]: if a swing state lists more than one clip and only one id was
   swapped, some swings play the game's clip.

Order to try (cheapest first): log per-layer states during a swing; mute higher layers in the custom swing states
(0x88); zero right-arm IK (0x90 chain 7) or disable chain 7 at runtime; empty 0x70 in the swing states; then look for
an additive or weapon-unit animation.
