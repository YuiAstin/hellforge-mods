> Dual wielding a primary: a second, real weapon in the Helldiver's left hand that fires with the right one. Worked out with `probes/dual-wield-probe` 0.1.0–0.6.1 (2026-11-14/15) on game.dll build 25480438, solo, with the AR-23 Liberator. The game-function addresses and rig node names in "The real second weapon" come from the research behind *Hell Dead Redemption 0.19.3* (`mods/codex/dual_wield`, `mods/feroz/redeemer_isolation`), checked against our own dump of game.dll; none of that mod's code is used.

## Confirmed in game: a real second Liberator in the left hand

What works (Dual Wield Probe 0.6.1: no crash, the gun stays in the left hand while moving, and fires correctly with the right one):

1. **Capture the game's own spawn of the weapon.** Every entity spawns through `game.dll+0xFDC140(root, entity, resource, settings)` (HellForge also hooks it, for its entity spawner; hooks chain). When the loadout's Liberator spawns (resource 0x968211C0033DCE64), copy its 0x58-byte settings, the variant list they point to, and the first 0x8A0 bytes of the per-component block (past that the capture is the caller's stack). It spawns twice a session: once on the ship (owner 252), once on deploy (owner = the mission Helldiver).
2. **Spawn a second one from the copy.** `game.dll+0xFD9710(uint32_t* out, uint64_t resource, uint8_t* settings)` is the game's whole spawn (fills the variant list if `+0x50` is null, allocates the entity, calls 0xFDC140). Pass the copied settings with: the pose (`+0x08`, 64 bytes, translation at `+0x30` of it) at the Helldiver, `+0x48` → our copy of the block with its owner (`block +0x18`, u32) set to the current Helldiver, `+0x50` → our copy of the list. `*out` is the new entity.
3. **Wield it into slot 1.** `game.dll+0x785DE0(wielder table, Helldiver, slot, item entity, flag)` with the Wielder table `[game+0x3326420]`, slot 1, flag 0. Slot 0 is whatever the Helldiver holds; slots 1–4 are empty in normal play.
4. **Put its scene unit on `attach_hand_l`.** From the HUD addon (Lua): the entity's descriptor gives its scene unit id (`+12`); a Lua unit handle is that id times four (`math.floor(tonumber(ffi.cast('uintptr_t', u)) / 4)`), so it is found in `World.units` without engine calls on other units. Then `World.link_unit(world, gun, 1, helldiver, Unit.node(helldiver, 'attach_hand_l'))` (the 5-argument form) and a local pose of identity. No per-frame correction is needed: the node already holds a gun the right way up.
5. **Press slot 1 when slot 0 is pressed.** The player's fire input does **not** press slot 1 by itself here. Each game-thread tick: if slot 0's pressed flag is set and slot 1's is not, `press(table, Helldiver, 1)`; when slot 0 is released, `release(table, Helldiver, 1)`.

Code pins checked before calling (all matched build 25480438): 0xFDC140, 0xFD9710, 0x785DE0, 0x786BE0, 0x786DF0. Their byte patterns are in `probes/dual-wield-probe/src/dual_wield_probe.c`.

Not done yet: holstering (the real gun stays in the hand; the copy's hip mirroring below would carry over); ammo and reload for slot 1 (the game's reload functions are listed below, untested); removing the second gun on death, respawn and mission end (it is currently left alone); other primaries (the capture only takes the Liberator); the left arm's pose (it still animates as if empty-handed); co-op.

## The game's functions and tables (build 25480438)

| What | Where | Signature / layout | Status |
|---|---|---|---|
| Spawn (inner) | `game+0xFDC140` | `void (uintptr_t root, uint32_t entity, uint64_t resource, uint8_t* settings)`; root `[game+0x346BF98]` | hooked, captured |
| Spawn wrapper | `game+0xFDC0C0` | allocates through `[[game+0x3326308]+0xC0]` vtable `+0x18` (object `*root`, hash 0xB04D927AFB137B9B, `settings+8`), then 0xFDC140 | read |
| Spawn (whole) | `game+0xFD9710` | `uint32_t* (uint32_t* out, uint64_t resource, uint8_t* settings)` | called |
| Variant list | `game+0x12E5590` | `(unused, uint64_t resource, list*)`: fills `{u32 count; u64 ids[10]}` | read |
| Wield | `game+0x785DE0` | `void (table, uint32_t entity, uint32_t slot, uint32_t item, uint32_t flag)`; writes `row + slot*0x50 + 0 = item` | called |
| Trigger press | `game+0x786BE0` | `void (table, uint32_t entity, uint32_t slot)`; sets the slot's pressed byte | called (F9 fired the gun from code) |
| Trigger release | `game+0x786DF0` | same arguments | called |
| Current slot | `game+0x786920` | (table, out*, entity, 0, flag) | not used |
| Wielder table | `[game+0x3326420]` | map `+0x30` {slots, count, empty, mult}; rows `[+0x60] + i*0x1D0` = 5 slots × 0x50 (`+0` item entity); pressed bytes `[+0x58] + i*32 + slot`; state bits `[+0x68] + i*4` (3 per slot) | read |
| Attach | `game+0x812540` | `(manager, entity, parent, node hash, pos*, rot*, float)` | not used (Lua link instead) |
| Detach | `game+0x813250` | `(…, entity, u64, u64)` | not used |
| Unspawn | `game+0xFDC310` | `(root, entity)` | not used yet |
| Reload | `0x7768F0` complete `(p,u,u,u8)`, `0x76E830` add magazines `(p,u,float)`, can-reload / is-reloading | | not used yet |

Settings block for 0xFDC140 / 0xFD9710 (0x58 bytes): `+0x00` u16 1; `+0x04` u32 0x7FFF; `+0x08` 4×4 float pose; `+0x48` → per-component block; `+0x50` → variant list. The Liberator's block, besides its owner at `+0x18` (with `+0x1C` = 1): `+0x48 = {1, 0xC}`, `+0x60 = {0, 1}`, `+0x68 = 1.0f`, `+0x408 = 5` (`+0x40C` 0 on the ship, 1 in the mission); `+0x3FC` and `+0x54C` hold a value like a pointer's high half (0x134–0x137), likely leftovers; everything else in the first 0x8A0 bytes is zero. Its list: 6 ids (the Liberator's parts).

The game's own fire input (`game+0x8A4F37`) presses slots 0, 1 and 2 together in one place (likely a multi-weapon carrier such as the exosuit), but not for a Helldiver on foot here.

## The engine side (HUD addon, Lua)

- `stingray.World` has `link_unit`, `unlink_unit`, `spawn_unit`, `destroy_unit`, `units`, `unit_by_name`, `units_by_resource`; `stingray.Unit` has `node`, `has_node`, `world_position/rotation`, `set_local_position/rotation`, `num_scene_graph_items`, `resource_name`, `alive` and more. `Script.index_offset()` gives the root node index (1).
- **A unit prints as its resource hash** (`[Unit '#ID[968211c0033dce64]']`), shared by every unit of that resource, so text can't tell units apart. **A unit handle is the scene unit id × 4** (Ascalon's finding): match it against the ids the DLL reads.
- **Calling engine functions on arbitrary `World.units` entries crashes** (20,000+ units, some invalid), and so does `World.unit_by_id` with a scene unit id. Ask only units matched by id, and read a root only from a unit with `num_scene_graph_items` ≥ 1.
- The Helldiver's unit (resource 0x4d1c334d294dfa97, 107 nodes) has `l_hand` (48), `r_hand` (72) and `attach_hand_l` (49). The rig also has `l_hand_attach`, `l_hand_attach_aim`, `weapon_aim_l`, `l_grip` (from the HDR research; not tested here).
- The Liberator's unit (43 nodes, 9 meshes) is linked under the Helldiver, its 4 attachment units under it (first child `object+0x1D8`, next sibling `+0x1E0`, id at `+8`), the `muzzle` node on one of them (0x756e3fdaca41cfca).

## The visual copy (0.2.x–0.4.0): no entity, the same look

Before the real weapon, the probe spawned the Liberator's units with `World.spawn_unit` (the resource name from `Unit.resource_name`) and linked them like the original's (each attachment on the original's node nearest its root). Findings that still apply:

- On `l_hand` the gun comes out upside down and pointing down (the bone's axes). Corrected each frame: local rotation = inverse(hand rotation) × the real gun's rotation; local position = the right hand's grip offset with the gun's x flipped. On `attach_hand_l` no correction is needed (F7 test).
- Holstered (the real gun's root over 0.3 m from `r_hand`; back under 0.2 m when drawn): moved to the Helldiver's root and set where the real gun is on the body, mirrored across the body's x axis (position x negated, rotation `M R M`, quaternion `(x, −y, −z, w)`). It sat correctly on the left side and followed the hip.
- Extra rounds from its muzzle: `spawn_projectile(HF_PROJECTILE_AR23_LIBERATOR, muzzle, Quaternion.forward(muzzle rotation))`, queued from `HF_ON_STAT` shot counts for the Liberator's source. Those rounds count as the player's shots under a source of their own, never the Liberator's. Real but no sound, flash or recoil: replaced by the real weapon.

## Crash notes

- `helldivers2.exe+0x626296` (render thread) happens when the game closes, in sessions with and without this probe: not a probe crash.
- 0.1.0 crashed calling `world_position` over all `World.units`; 0.1.1 crashed on `World.unit_by_id(scene unit id)`.
