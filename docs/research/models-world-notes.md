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

## The Iron Horus shield mod (Nexus 17132)

- Model: kir'shop's IRON HORUS (BOOTH, 300 yen): "Redistribution and sale of the 3D model are prohibited." Yui has
  asked kir'shop for permission.
- Its patch replaces the SH-20 Ballistic Shield's units (`0x967ED15E0BAE363B` and the Mk2 `0xF5C67AED5CB5ACA0`, in
  bundle `fc1a5bf2f3ff15df`) with rebuilt ones: 12 bones (the game's 30 trimmed), the game's own animations
  (`extended`, `collapsed`, `draw`, `holster`) and state machine. The fold is the game's: the halves ride the game's
  `shield_top` and `shield_bot` joints.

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
- A unit spawned with `WorldSpawnUnit` is never seen, ours or the game's: a second FRV unit spawned that way 5 m from
  the FRV did not show, nor our car's units, linked or alone, whatever their material or LOD ranges (Koleda
  0.5.0-0.5.6). The handle comes back and the units exist.
- Koleda 0.5.7 tries the entity route instead: a copy of the FRV entity whose `unit` is the car's body, spawned with
  `RequestEntitySpawn` (not yet played).
- `UnitSetUnitVisibility(unit, 0, 1)` on the FRV hides it but not the units the FRV brings (rack, gun); those hid
  separately once listed.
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
