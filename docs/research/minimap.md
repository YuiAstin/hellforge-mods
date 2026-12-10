# Map and HUD markers, and icons on the minimap (game build 25480438)

## Outcome (played, Portal Marker Probe 0.1.0 to 0.3.0 and Portals 0.1.9 to 0.1.11)

- **HUD markers (AddHudMarker 0x13D0A90):** an added marker shows in the world only. Types 5 to 8 draw the enemy ping;
  the compass shows types 1 to 8 as a plain red dot; no type reaches the minimap or the map. The waypoint type (21) is
  refused outside the map screen. Expiring one (age = lifetime) removes it.
- **A marker's icon** (+0x34 name, +0x38 icon, +0x40 kind, +0x44 colour) takes a stratagem's icon only when written
  right after the add; the widget reads it once.
- **The minimap's transform:** UpdateMapScreen (0x18A7C60, a pass-through hook) gives the map object (rcx). A world
  x, y maps to map units as `((x, y) - origin(+0x120) + offset(+0x130)) * scale(+0x148)`. Zoomed in the map is centred
  on the player (offset 0); zoomed out on the world's origin (offset = origin). The map is north up; screen y is minus
  map y.
- **The circle on screen:** the map object holds it in pixels: +0x1BC centre x, +0x1C0 centre y counted up from the
  bottom, +0x1C4 radius (1674.4, 260, 223 at 1920 x 1080 and the default HUD, where a map unit is one pixel). A map
  unit is radius / 223 pixels at any resolution and HUD scale (snapshots at 1920 x 1080, 1280 x 768, 1280 x 720, three
  HUD scales).
- **Whether the minimap draws this frame:** UpdateMapScreen runs every frame even when hidden; its own checks decide:
  +0x194 set, and +0x195 set or the widget flag (+0x28E0 & 0x2000000) with a size ((+0x2988 >> 33) & 0x7FF).
- **The item layer's drawn items** (+0x18CE0, 0x38 each, count at +0x16058) match the icons zoomed in but not zoomed
  out; draw from world positions with the transform instead.
- **Portals 0.1.11** draws its icons with a HellForge screen (SDK 17) from these values: played on the spots at every
  zoom, resolution and HUD scale, hidden with the minimap.

The research notes below were written before the probes; the outcome above supersedes their guesses.


Tags: [code] read from game.dll disassembly or HellForge mappings; [docs] from HellForge or HD2Runtime docs and
research scripts; [guess] not proven. RVAs are game.dll offsets. Code patterns are each function's first bytes.

## Answer first

- The game's own marker pipeline is the HUD marker ring: player pings, drop requests, spotted entities, stratagem
  beacons and the map waypoint all go through one RPC (`rpc_add_teammate_marker`) into one 128-entry ring. [code]
- A mod can add a marker at any world position with one call. It shows in the 3D HUD, and types 1-8 also show on the
  compass. [code]
- **The minimap and tactical map do not read that ring.** None of the map's layers loads the ring or its widgets.
  So a ping-style marker will probably not show on the minimap. An in-game probe has to confirm this. [code, negative]
- Only two systems put icons on the minimap at a world position. Neither is a cheap "add icon at xyz":
  - the item layer: interactable entities, such as dropped items and resupply boxes, up to 32;
  - the 16 objective marker slots, which are full and unchecked (a 17th crashes).
- Recommendation for Portals:
  1. Ship the HUD marker now (world plus compass, low risk, works solo).
  2. For the minimap, draw the icon yourself with the HUD overlay over the minimap. This needs the minimap's transform,
     which is not mapped yet.
  3. The fallback is an interactable entity. It is heavier and has side effects.

## 1. The systems that put icons on the map, minimap or HUD

| System | Shows on | Icon from | Position | Lifetime | Who sees it | Limits |
|---|---|---|---|---|---|---|
| HUD marker ring (pings, drop requests, spotted, beacons) | 3D HUD; compass for types 1-8; not the map [code] | entity's Spottable type record, a stratagem row, a drop table or a per-type default | fixed xyz, or the entity | 8 s (categorized types), 9999 s otherwise | everyone, if sent as an RPC to all; local if added directly | 128 ring slots; per-owner caps |
| Minimap item layer `0x18B13D0` | minimap and map | Spottable `+0x38` of the entity's **type** (kind `+0x40`) | the entity's unit | while the entity exists | everyone (networked entity) | 32 drawn per frame |
| Objective marker slots (BuildMapMarkerSlots `0x18A5580`) | map and minimap | objective data | objectives, objective-linked entities, the route marker | mission | everyone | 16 slots; the 17th crashed [docs] |
| Player waypoint (map screen) | map, minimap, HUD | fixed per type (`0x15`) | xyz | until replaced | everyone | one per player [code/guess] |
| Spotted entities (Spottable instances, `game+0x3326450`) | enemies flagged spotted | n/a | entity | short | everyone | n/a |

Where the objective slots are documented [docs]:

- `native/mod-loader/difficulty_missions.c`, the comment above `DIF_MARKER_SLOTS`. With 16 or more objective instances,
  a route mission's marker took a 17th slot over the tracker list, and the map ended the game. HellForge guards the two
  unchecked writers (`0x18B51B0`, `0x18B5FF4`).
- `docs/sdk-reference.md`: UpdateHudObjectives, UpdateMapScreen and BuildMapMarkerSlots.

The objective-linked entities are the instances of component index 20 (manager `game+0x3326B90`). The map looks up
their types in a 2-slot type table at EntityManager `+0xF12518`, so it is not a general list. [code]

### 1.1 HUD marker ring [code]

**Sending.** SendAddTeammateMarker `0xBEF910` (`48 89 5C 24 18 89 54 24 10 55 48 8D 6C 24 D1 48 81 EC B0 00 00 00`):

```c
void SendAddTeammateMarker(uint64_t target, uint32_t type, const float pos[3], uint32_t entity,
                           uint8_t needsEntity, uint32_t owner, uint32_t arg, uint8_t b2, uint8_t b3);
```

- It packs `rpc_add_teammate_marker` (hash `0xCF01B01F`, index 479) and calls RpcSend `0xBDE430`.
- `target = -1` sends to the session list, which includes this machine. The game's pings use it and add nothing
  locally, so this machine gets its own marker back. `-2` sends to the others only; the map screen uses it.
- Because the RPC is vanilla, players without the mod also see the marker, with the default icon.
- HellForge's `rpc_send` cannot do the same job: it is refused solo, and `HF_TO_ALL` means the other machines only.

**Receiving.** RecvAddTeammateMarker `0xBBCE00`, reached from RpcDispatch `0xBC2D10`'s table at `0x214C2E0` + 479·8:

- It loops the UI manager `game+0x3326E68`: entries at `+0x6D70`, 16 bytes `{ptr, type}`, count at `+0x6D68`.
- For each entry of type `0x107` it calls AddHudMarker.

**Local add, no RPC.** LocalAddMarker `0xB98F00` (`48 8B C4 48 89 58 18 55 56 41 54 41 56 41 57 48 83 EC 60 48 8B 2D`):

- It runs the same loop.
- It takes the same arguments as the sender, except that the first is the **sender peer** (u64).

**The add itself.** AddHudMarker `0x13D0A90` (`4C 89 4C 24 20 44 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 53 41 55`)
takes `(system, senderPeer, type, pos*, entity, needsEntity, owner, arg, b2, b3)`:

- **Refusals.** It does nothing when:
  - the entity is the local avatar (except type `0x18`);
  - `needsEntity` is set with no entity;
  - the sender peer is not a session player with an avatar, which also means a dead player may add nothing. [code;
    the live behaviour is a probe item]
- **Categories** (table `0x21D3060`, 5 rows):

  | Types | Per-owner cap | Total cap | Lifetime |
  |---|---|---|---|
  | 0 | 1 | 3 | 8 s |
  | 24 | 1 | 1 | 8 s |
  | 1, 2, 3, 4 | 6 | 12 | 8 s |
  | 10 | 3 | 6 | 8 s |
  | 11, 13-18 | 3 | 4 | 8 s |
  | any other type | 20 | 20 | **9999 s** |

  Over a cap, the oldest marker of that category is expired.
- **Toggle.** A position marker within 0.1 m of an existing marker with no entity is not added:
  - with the same owner, the old one is removed;
  - with another owner, only flag bits change.
  An entity marker with the same entity refreshes or toggles the existing one.
- **The ring.** The system pointer is `[game+0x347CE30]`. Head is at `+0x8` and tail at `+0xC`. Entries start at
  `+0x10`, 0x58 bytes each, 128 of them. A push increments the tail with no check that the ring is full.
- **Entry layout:**

  | Offset | Field |
  |---|---|
  | `+0x00` | type |
  | `+0x04` | position, f32 x3 |
  | `+0x10` | lifetime, f32 |
  | `+0x14` | age, f32 |
  | `+0x18` | owner |
  | `+0x20` | entity |
  | `+0x2C` | flags |
  | `+0x34` | name text id |
  | `+0x38` | icon, u64 |
  | `+0x40` | icon kind: 1 atlas sprite; 2 a material and sprite, as StratagemInfo `+0xB0` uses |
  | `+0x44` | colour, f32 x4 |

- **Icon choice:**
  - an entity: its Spottable `+0x38`/`+0x40` and its Encyclopedia `+8` name;
  - types `0x0A` and `0x14`: the StratagemInfo row (`+0x28` name, `+0xB0` icon, kind 2, colour by `+0xB8`);
  - type `0x18`: the drop table `0x330D180[arg]`, 8 options;
  - otherwise the per-type default, `0x330DC40[type]`:
    - types 1-8, 16, 17: `0xA1919FA085C97B18`;
    - type 21 (`0x15`, the waypoint): `0x038B75D7AED1C20C`;
    - the rest: `0x4B81B73A36657DC9`.
- **Removal.** Expire a marker by setting age equal to lifetime.
  - ExpireEntityMarkers `0x13D08E0` (`4C 8B 05 49 C5 0A 02 41 8B 48 08 41 3B 48 0C 74`) does this for an entity's
    markers.
  - A position marker has no remover. Write `+0x14 = +0x10` on its entry, or re-add it with the same owner (toggle).
- **Per-frame update** (`0x13CF940`). It pops expired entries from the head only, and stops at the first live entry.
  - A long-lived marker at the head blocks popping.
  - After 128 more pushes the tail wraps onto the head, and the ring reads as empty.
  - So a 9999 s marker can vanish in a long mission. A mod must re-check and re-add.
- **Consumers.** The world HUD widgets (`0x13CF880` → `0x1865900`) and the compass (`0x183D900`, types 1-8, 32 at
  most). No minimap or map layer reads the ring.

### 1.2 Minimap item layer `0x18B13D0` [code, docs]

- It is called from UpdateMapScreen `0x18A7C60` at `0x18A871F`.
- It walks the Interactable manager `game+0x3326D68`:
  - count `+0x14044`, entity pointers `+0x14068`;
  - records `+0x14070`, 0x370 bytes each;
  - each record lists zones (count at `+0x340`, 0x68 bytes each, kind at `+0x44`).
- **Kinds:**
  - `3`, `7`, `0x13` and `0x1D` draw the Spottable `+0x38` icon of the entity's **type**, through GUI API `+0xD8`, with
    the Encyclopedia `+8` label;
  - `0xC` is the resupply box, whose icon depends on its fill.
- **Skipped:** entities tagged `0x800`, wielded, carried, and some deposit or other states.
- **Limit:** 32 drawn per frame.

HD2Runtime's support-item research found the same layer [docs]. Spottable `+0x38` is per type, not per instance.

## 2. Options for a persistent icon at a world position

| Option | Minimap? | Effort | Safety | Sync |
|---|---|---|---|---|
| (b) HUD marker through AddHudMarker or the sender | **no** (world plus compass only) [code] | low | good: vanilla path, but the ring can wrap (re-add) | local if added directly; everyone if sent as the RPC with -1 |
| (d) draw on the minimap with the HellForge overlay | yes | medium-high: needs the minimap's centre, scale and rotation (`clip_center`, `clip_distance`, not mapped yet) | best: game state untouched | local; every machine with the mod draws its own list |
| (a) spawn an interactable entity with a Spottable icon | yes [code] | high | medium: the item can be interacted with or picked up, the host must spawn it, and every portal is a networked entity | everyone |
| (c) add to the 16 objective slots | yes | high | **poor**: the slots are full and unchecked (17th crash); vanilla needs them | everyone |

No small invisible vanilla entity with a map-marker component was found:

- `marker_enemy_target` and `deploy_flag_area_marker` are listed in `mappings/entities.json`, but nothing ties them to
  the map. [guess]
- The map's only per-entity icon path is the item layer above.

## 3. Recipe: the HUD marker for Portals (world plus compass)

Add markers locally on every machine. Portals already shares its portal list, so this keeps everything mod-side.

1. Read the system pointer `[game+0x347CE30]` (u64). If it is 0, you are not in a mission: skip.
2. Read your sender peer at `[[game+0x347CEF0]+0xB398]` (u64). This offset is from HellForge's `rpc.c`.
3. For each portal, call AddHudMarker:

   ```c
   typedef void (*AddHudMarker)(void* sys, uint64_t peer, uint32_t type, const float* pos, uint32_t entity,
                                uint8_t needsEntity, uint32_t owner, uint32_t arg, uint8_t b2, uint8_t b3);
   ```

   - `type`: 7 or 8. These are uncategorized, so the lifetime is 9999 s, and they are within the compass's 1-8 range.
     Type 5 or 6 are the alternatives.
   - `pos`: the portal position plus 1.5 m up.
   - `entity`: the "no entity" id, read live from `[game+0x348478C]` (it is 0 in an out-of-mission dump).
   - `needsEntity` 0, `owner` your avatar entity, `arg` 0, `b2` 0, `b3` 0.

   This is the safe alternative to LocalAddMarker `0xB98F00`, which takes the same arguments without `sys`.
4. **Custom icon:**
   - Right after the call, if the tail moved, the new entry is `sys + 0x10 + ((tail-1) & 0x7F) * 0x58`.
   - Write the Portal Anchor's StratagemInfo values there: `+0x38` the `+0xB0` icon, `+0x40 = 2`, `+0x34` the `+0x28`
     name. Optionally write the colour at `+0x44`.
   - This is how the game's stratagem markers (type `0x14`) are filled. [code]
   - Whether the widget picks up a late icon write is a probe item.
5. **Keep it alive.** Once a second, for each portal, look for a live entry (lifetime > age) of your type within 0.2 m.
   If there is none, add it again:
   - If an expired entry is still within 0.1 m, offset the new position by 0.15 m. Otherwise the toggle rule eats it.
   - This also recovers from ring wraps.
6. **Remove.** When a portal closes, set the entry's `+0x14` to its `+0x10`.

**Co-op variant** [code]: call SendAddTeammateMarker `0xBEF910` with `target = -1` and the same arguments, from the
portal's owner only. Everyone, including players without the mod, gets it, but other machines show the default icon.
Removal is a second send with the same owner and position (the toggle).

**Things that could crash or misbehave:**

- Calling off the game thread. Call from `on_game_thread`.
- A null `sys`.
- A bad `pos` pointer.
- The objective-slot route (17th slot).
- Writing past entry `+0x58`.
- The ring wrap loses markers, but no crash was found.

## 4. What an in-game probe should test

1. Add one type-7 marker (and one each of types 5, 6, 8) at a known xyz through AddHudMarker. Then check, with
   screenshots:
   - whether it shows in the world, on the compass, on the minimap and on the tactical map;
   - its default icon;
   - whether a UI sound plays.
2. Overwrite `+0x38`, `+0x40` and `+0x34` with the Portal Anchor's StratagemInfo `+0xB0`/`+0x28` values. Does the
   icon change, and does it change immediately or only after the next add?
3. Set age equal to lifetime. Does the marker disappear?
4. Add while your Helldiver is dead. The code predicts a refusal.
5. Ping about 130 times with a permanent marker at the head. Does the ring wrap and the portal marker vanish, and does
   the re-add loop restore it?
6. Co-op: send with `-1` and check whether a modless client sees it.
7. If the minimap shows nothing (expected), log the map object's `clip_center` and `clip_distance` for the overlay
   route. They are set in UpdateMapScreen `0x18A7C60`, which HD2Runtime names.

Confidence:

- High [code] for the ring, its add function, its RPC, the lifetimes, caps, toggle and removal.
- High [code] that the map layers do not read the ring. The probe still has to confirm the minimap result.
- Medium for the custom-icon overwrite.
- Low [guess] for the per-player waypoint record (AvatarManager `+0x547830`).
