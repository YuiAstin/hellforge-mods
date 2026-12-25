# Player pings, and how a bullet counts body parts

Read from game build 25480438's code (addresses are game.dll offsets) and its entity tables, 2026-12-25. Played the same
day: reading pings from the ring (Lemuen 0.1.21) and giving an entity Spottable by a part (Hina Boss 0.1.5). The marker
ring itself is in [minimap.md](minimap.md); this adds the ping that feeds it.

## A bullet through one body

The bullet update is `0x13AC1F0`. Each bullet remembers what it is passing through:

- It keeps the last unit it hit and the last **four damage zones** it dealt damage to there (zone name, `+0x60` of the
  zone in the health record).
- On the same unit, a zone still in that memory is skipped. A zone that is not deals its own full hit.
- For a player target the zone check is not used.
- Armour penetration is reduced once per unit entered, not once per zone. Its speed drops on each pass.

So the game does count several parts of one body. A bullet through six zones queues six damage events.

What keeps that in check is ApplyDamage `0x9235F0` and the health record (0x5650 bytes a type, up to 38 zones):

- Each zone has its own health, and passes on a share of the damage to the main health (`+0x300` of the zone).
- A zone marked "main health capped" (`+0x35C`) passes on no more than the health it had left, plus its bleed-out pool.
- Examples: a Factory Strider's leg armour has 1,500 health, a 0.30 share, capped. A War Strider's zones are all capped.
- Some zones are not capped (a Bile Titan's legs, share 1.00), so a pass through several can count in full.

**For a mod's own health pool** (Hina Boss): the pool has no zones, so nothing caps a part. Either count one bullet once,
as `OnceARound` does, or give the pool zones with health and shares of its own.

## The player's ping

| Step | Where | What |
|---|---|---|
| Input | `0xA47F00` → `0xA48630` | asks for a ray from the camera, 3,000 m long |
| Choice | `0xA48AA0` | picks the target, sends the marker, plays the voice line |
| Send | `0xBEF910` | `rpc_add_teammate_marker` to the whole session, this machine included |
| Receive | `0x13D0A90` | adds it to the marker ring; notes the time on the enemy's spotted row |

**Choosing.** The thing under the crosshair wins. Otherwise it is the pingable entity nearest the crosshair, within a
radius that grows with distance. If nothing fits, the ping is a point on the ground.

**What can be pinged** has the Spottable component (index **125**; type hash `0x0A5E53DB`, 1,386 slots, then 693
records of 0x48 bytes):

| Offset | Meaning |
|---|---|
| `+0x00` | name or voice category |
| `+0x04`, `+0x08` | aim radius near and far, metres |
| `+0x0C`, `+0x10` | nearest and farthest distance at which it can be pinged |
| `+0x14` | marker type; for enemies 1 to 4, by size |

| Enemy | Radius | Farthest | Type |
|---|---|---|---|
| Trooper, Devastator, Warrior, Hunter, Stalker, Overseer, Voteless | 1 to 2 m | 300 m | 1 |
| Hulk, War Strider, Tank | 2 to 4 m (tank 3 to 10) | 300 m | 2 |
| Charger, Impaler | 2 to 4 m | 400 m | 2 |
| Bile Titan, Harvester | 5 to 10 m | 600 m | 3 |
| Factory Strider | 8 to 15 m | 700 m | 3 |
| Gunship | 4 to 8 m | 1,000 m | 4 |

Types 5 to 8 are the same four sizes for an enemy in a group. The code suggests an unalerted patrol. [not proven]

**The marker.**

- It follows its entity every frame (`0x13CF940`) and ends when that entity dies.
- The same owner pinging the same entity again removes the marker (nothing happens within 0.8 s). Another player's ping
  on it adds no second marker, only flags on the first, whose owner stays.
- Types 1 to 4 last 8 s, 6 unanswered per player, 12 counting those another player answered.

**Reading pings in a mod.** No hook is needed. Every machine gets every player's ping in the ring at
`*(game+0x347CE30)`, 128 entries of 0x58 bytes from `+0x10`: type `+0`, life `+0x10`, age `+0x14`, owner `+0x18`,
entity `+0x20`. An entry of type 1 to 8 with an entity, not expired, is an enemy pinged by its owner. A second
player's ping on the same entity shows only in the flags at `+0x1C`.

**Writing pings.** Passing the entity to AddHudMarker makes the game move the marker itself. Hoshino's Effective
Tactics passes a position and moves it every frame instead.

- Pass `b2` = 1 for the other sound set, or call it as Hoshino does, which has been tested in game.
- The entity needs Spottable for its icon and name.
