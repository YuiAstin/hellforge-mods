# Models, vehicles and world notes

Findings from the Mostima wand, Koleda's car, the Airborne, Night and Shield Wall probes, and the Iron Horus shield mod
(Hoshino). Build 25480438, HellForge 0.5.0-beta. "Not yet played" marks what is untested in game.

## Model units built by HellForge (animated wands)

- A HellForge `model` unit with its own `animations` plays them, and its geometry follows: an idle clip twirling the
  wand's `swing` joint a full turn every 2 s was plain to see, built by HellForge 0.5's own builder (Mostima 0.2.6).
- A cast flick of 30-60 degrees on a wand in hand is easy to miss beside the arm's recoil; test a clip with a big, slow
  movement first.
- Game units, and those of the Iron Horus mod, give each mesh a joint of its own, named as the mesh (mesh header
  `+0x28` the name hash, `+0x2C`/`+0x30` that joint's index). HellForge puts every mesh on joint 0, the root; that
  draws and animates as well. Mesh header fields seen: `+0x24` 9 render / 10 shadow, `+0x38` the skeleton map index
  (`0xFFFFFFFF` for none), `+0x3C` the vertex layout.

## The Iron Horus shield mod (Nexus 17132, by Loveablemint)

- Model: kir'shop's IRON HORUS (BOOTH, 300 yen): "Redistribution and sale of the 3D model are prohibited." kir'shop
  has been inactive on BOOTH for two years. Loveablemint lets Yui take over the mod and use its work, with credit;
  that covers their work (the fold, the setup), not kir'shop's model.
- Its patch (bundle `fc1a5bf2f3ff15df`) replaces the SH-20 Ballistic Shield's units (`0x967ED15E0BAE363B`, the Mk2
  `0xF5C67AED5CB5ACA0`) and, under the same ids, the SH-20's state machine and its four clips. Those clips are their
  own (2-9 KB against the game's 0.5-1.3 KB); the bones resource is the game's. The fold is in three bands: top and
  bottom turn on the SH-20's `shield_top` and `shield_bot` hinges, the middle stays.
- In first person it hides a square in the middle of the shield (from HAL9000/FAL9000's Immersive First Person View).

## The SH-20 Ballistic Shield's rig (`0x967ED15E0BAE363B`)

- `HellForge.Cli unit-joints` names its joints: `StingrayEntityRoot`, `FbxAxisSystem_ConvertNode`,
  `ballistic_shield_backpack`, `collision` > `c_collision` (z -0.002), `skeleton` > `boss` > `shield_bot`
  (0, 0.092, -0.252) and `shield_top` (0, 0.092, 0.265), `game_mesh` > `g_ballistic_shield` (turned -90 degrees about z)
  and `g_ballistic_shield_broken` (0, 0.071, 0.066). Game axes: x right, y forward, z up. All rest rotations identity
  but `g_ballistic_shield`'s.
- Its state machine: one layer, four states. Holstered (loop) --`draw`--> drawing --`draw_done`--> drawn (loop)
  --`holster`--> holstering --`holster_done`--> holstered. A fifth event, `0xE62AFEFC`, is unnamed.
- The shield is about 1.1 m tall in the SH-20's frame. The Blue Archive Iron Horus (A-Time, Sketchfab) needs 1.5x to
  look right on it; at 1.5x its panel seams fall within 6 mm of the two hinges.
- A HellForge model with `"animationsFrom"` does not copy the game unit's animations: its header points at that unit's
  own bones and state machine ids. Whatever the game holds under those ids plays, a mod's patch included.
- `edit_entity` on `HF_ENTITY_SH20_BALLISTIC_SHIELD_BACKPACK` with `Unit.unit` set to a mod's model swaps every SH-20's
  look, on the back and in hand. `edit_entity` returns 0 when it applied.
- The swapped unit has an animation state machine and blender (`UnitHasAnimationStateMachine`,
  `UnitHasAnimationBlender`). With the game's SH-20 clips, and with a state machine of HellForge's own on the SH-20's
  events (`draw`, `draw_done`, `holster`, `holster_done`), the bands did not move (Hoshino Shield Probe 0.1.0-0.1.2).

## Koleda's car on the FRV

- The M-103 Supply FRV unit is `0x9B2140378640432E` (the same as its entity), in bundle `149f685717737cae`
  (`packages/generated/loadout/frv_supply`). 201 joints, 67 named by the unit. Joint hashes are `MurmurHash64A >> 32`
  of the name; the wheel joints recovered that way: `l_front_rotation` `0x73DE6D31`, `r_front_rotation` `0xCA38C70C`,
  `l_rear_rotation` `0x568199C8`, `r_rear_rotation` `0xABF3980D` (spin), `l/r_front_steering`, `l/r_front_translation`,
  `l/r_rear_translation`.
- Read in game, against the FRV's root (x right, y forward, z up): front wheels at y 1.704, x -0.903 / 0.848; rear at
  y -1.647, x -0.907 / 0.904; all z 0.095. Wheelbase 3.35 m, track 1.8 m.
- The FRV's own materials use the LUT shader `vehicle_customization_decal_emissive` (`0x43865EF50D88395E`): body
  `0x659DC3843E9B9574`, wheels `0x0503DFB44D5AB021`, supply rack `0x73B6E4D15742BCB1`.
- `m_vehicle_base` (`0x55F47C155E2A16FE`, in `global_resources`) takes a plain `albedo` (BC1), `mra` (R metal, G
  roughness, B AO) and `normal` (BC5); m_shuttle `0x8F88D00CC016E00E` is the least weathered copy. Stingray's
  standard `0x7CFCE6C5BD563D9A` takes `color_map` and `normal_map`.
- The FRV spawns in the air under its Pelican and lands about 16 s later; anything placed at its spawn pose stays in
  the sky. Placed after it lands, units spawned with `WorldSpawnUnit` show: ours and a second FRV unit.
- An entity copy of the FRV with another unit (the car's body) crashed the game as it stood (game.dll+0x6f94c1, the
  FRV's landing code): the FRV's components look for its own joints.
- `UnitSetLocalPose` takes the engine's local pose, not a 4x4: a 3x3 rotation (rows right, forward, up), the position
  at +9 floats, the scale at +12. `UnitWorldPose` gives a 4x4, position in the last row. A 4x4 handed to
  `UnitSetLocalPose` stretched the car across the sky.
- The car (Koleda 0.5.16): 4d_Bob's "Cyberpunk car" (Sketchfab, CC BY 4.0, 11.4k triangles), its wheels split off by
  connectivity, stretched 16% long and 6% tall onto the FRV's wheelbase, then 1.3x about the ground under the FRV's
  root (0.283 m below it). It follows the FRV each frame unlinked: the body on the FRV's root, each wheel on its wheel
  joint, spread by the same 1.3x.
- `UnitSetUnitVisibility(unit, visible, include_children)`: hiding the FRV with include_children 1 hid the car linked
  to it, and showing the car again did not undo it; with 0 the linked car still did not show. The units the FRV
  brings (rack, gun) are hidden one by one.
- Those units are the friendly entities spawned within 3 s of the FRV; that also caught Yui's SH-20 drawn then.
  Koleda keeps those within 6 m of the FRV and held by no one else.
- HellForge 0.5's release maps neither `LightSetEnabled` nor `UnitNumLights` by name, nor (probably) several unit
  functions; the dev kit's `mappings/functions.json` gives each one's address and code, so a mod calls it by address
  after `code_matches`.

## Planets and moons (Airborne Probe 0.1.4-0.1.7)

- A planet entry's type field (`+0x2D0`) is an index into 17 planet types, each named in its record
  (`+0x18` points at `planet_type_<x>`): arctic, desert, forest, snowy_forest, bug_hiveworld, magma, oasis, rocky,
  sandy, savanna, coniferous, deciduous, moor, primordial, rift, swamp, superearth. No type is a moon.
- The biome is the entry's `+0xD8`, a 64-bit hash whose top half (`+0xDC`) is the biome key (`planet_desert_sandy_moon`
  `0xE3D157D7` on the moon world); `+0x60` points at the region's name (`region_sandy_moon`). Low gravity by that
  played (it dropped on a moon world by itself).

## The dive with low gravity (Airborne Probe 0.1.4)

- At -9.82 a dive ends when she lands (0.5-1.1 s, 1.1 s off a ledge). At -4 it ends at 0.43-0.45 s while she still
  rises (+1.5 m/s); off a cliff it does not end early. 0.1.5 stops a low-gravity dive still rising at 0.33 s at its
  top (not yet played).

## Night lighting (Night Probe 0.1.1)

- The shading variables' ids are not `MurmurHash64A >> 32`. The engine's own name-to-id function gives them
  (`[[game.dll+0x3326308]+0xC0]+0x28`, called with the name, as the sky writer `0x10185F0` does): it matched 24 of 25
  names. Mode 1 (the sun light off) worked in game.

## Shield walls (for Hoshino's planted shield)

- HellForge's `shield.blocks_grenades` (Shield `+0x151`) works through the collision filters' pair check, for any
  shield; `shield.blocks_enemies` (`+0x152`) only for the FX-12 relay's bubble (bubble unit `0xC6E942A840EF3E09`):
  a ring of navmesh material 6 and a hold on each object's one motion write (`native/mod-loader/shield_block.c`).
- The SH-51's wall is entity `directional_energy_shield` `0xB56FA3F5510000AB`, linked to the backpack
  `0xA4E796F84801B40A`. Spawned alone with `RequestEntitySpawn` (Shield Wall Probe), it stands on the ground where it is put,
  stops bullets on its far side (the side facing away from whoever placed it) and lets shots out from behind, comes
  back after it breaks, and does not stop enemies.
- HellForge 0.5 will not copy this wall: it has a component (194) HellForge does not know, and `add_entity` refuses the
  copy at load, with or without `own_all`.
- Neither flag reaches the SH-51 wall today. Its Shield record has radius 0 (use the model's shape), and
  `ShieldBlockAdd` skips every shield with radius 0 or less before reading either flag.
- The wall's collision (archive `93fa804787551c15`) is one actor, `c_collision`, on the bubble's filter `0xC61AD6E5`.
  It is a curved panel about 4.33 m wide, 1.65 m tall and 0.65 m deep, centred on its node, bulging toward +Y.
- Its front is about y = 0.255 - 0.06x². The node is at mid-height, so a wall placed alone goes about 0.8 m up.
- The backpack names the wall only through one 8-byte component record. 
- A wall mode for `shield_block.c` would need: a half-space hold test, 1-3 thin box hulls for the navmesh cut, the
  facing read from the physics body, and no cut or hold while the wall moves.
- `shield_block.c` hooks the per-object motion write with 3 arguments; the mapped signature has 6 (not checked).
- Enemy melee reaches through energy shields, and the host alone moves enemies in co-op.

## The Helldiver's animations

- The Helldiver (entity `0x4D1C334D294DFA97`) has the largest state machine in the game data, in archive
  `18235e0c9ec0e636` (11 MB, 31 layers, 1295 events). HellForge's game copy is DSAR-compressed (`bundles.nxa`).
- Event names checked against it (thin hash `MurmurHash64A >> 32`): `spawn_hellpod` (`0x4BA8C3EB`), `throw_short`,
  `throw_end`, `throw_done`, `melee`, `melee_exit`, `melee_done`, `stratagem_call`, `fire_pistol`, `reload_pistol`,
  `reload_revolver`, `reload_rifle`, `reload_battlerifle`, `ammocheck_pistol`, `ammocheck_revolver`,
  `ammocheck_marksmanrifle`, `draw_primary`, `pickup_weapon`, `heal`, `emote_exit`, `emote_cancel`, `exit_emote`.
- A weapon names the Helldiver's moves it triggers: `WeaponReload.wielder_event_0..3` (its reloads),
  `Equipment.wield_animation`, `holster_animation`, `ammocheck_animation`, `grip_type`.
- A mod can replace one of the Helldiver's clips: "entry_animation_ciallo" (Nexus 18396) replaces
  `0x12638B0F2BA80270`, the clip `spawn_hellpod` plays (90 bones, 1.67 s), with a pose of its own. It changes that move
  for every Helldiver.
- The weapon's grip points pull her hands: a HellForge weapon model's `IK_left`, animated, moved her left arm 60 cm;
  `IK_right` moved in the model did nothing (the weapon hangs from her right hand) (Mostima 0.2.7-0.2.8).
