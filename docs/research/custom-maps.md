# Custom maps

<!-- diataxis: reference -->

What a mod can do to a mission's map on build 25480438, tried in game with the Game Bridge (`probes/game-bridge/src/map.h`).

## The same map every time

- `GenerateCampaignPlanetMissions` (`game.dll+0x11E3C10`) draws a planet's missions from one 64-bit random state, its
  third argument, made of the war's time and the planet.
- A fixed state gives the same missions, objectives and map seeds. The war's own state changed between launches; the 81
  missions stayed byte for byte the same.
- A mission row holds its map's seed at `+0x34`. The map is built from that seed.

## Pieces of the game's own

- `WorldSpawnUnit` puts any loaded unit on the map, solid, with its lighting and shadows.
- A unit's resource is `[[object + 0x30]]`; the object comes from the unit registry (`helldivers2.exe+0x1A100F0`).
- Only units the mission has loaded can be placed. The list below is from one Automaton mission on a lava world.

| Resource | What |
|---|---|
| `92d3e9abc49ae50c` | a plain wall block, about 5 m wide, 8 m deep and 3 m tall |
| `e43243c0a0d87eb1` | a concrete pillar |
| `39ff099af9a96f1b` | orange crates |
| `5d62cb3ed22e1ecc` | a blue locker |

## Enemies' paths

A piece put down later is solid to bullets and Helldivers, but enemies walk through it: they follow a navmesh made while
the map loads. A cut in the navmesh (`helldivers2.exe+0x812CC0`) under the piece fixes that. Its material decides how:

| Material | What enemies do | Seen |
|---|---|---|
| no cut | walk through the piece | 2 of 2 |
| `0` | walk through: it is painted as ordinary ground | 5 of 5 |
| `0x400003E6` | a gate to break: HellForge uses it for shields | stopped at it |
| `0xFFFFFFFF` | go around: what the game gives its own props | 8 of 8, none through |

- Ordered to the far side, an enemy went around the wall and the containers next to it and arrived in 24 s.
- The destination setter (`game.dll+0x5B36C0`) ends the game when the entity is dead. Asked several times a second, the
  enemy never sets off.

## Where a respawn lands

- The host picks the place and sends it (`rpc_from_host_respawn`, sent by `game.dll+0xBE1920`: `(-, id, float at[3], entity, bool, entity, bool)`).
- Every machine keeps it at the player list (`[game.dll+0x3326468]`) `+0x10C + 0x70 * slot` until the pod leaves, about 5 s later. The host writes its
  own copy itself, so changing the message alone does not move the host's own pod.
- Pods in flight: `[game.dll+0x3326D58]`, `+0x2C` how many, `+0x58` descriptors, `+0x68` records (0xA0 bytes: `+0` state, 1 falling, 2 down; `+0x2C`
  the target; `+0x44` sideways speed), `+0x70` the replicated place (0x14 bytes each, place at `+4`). The replicated place is the one that counts.
- The player's pod is `ef9eb729a9d6d849`, the supply and sentry pods `73f8498bffdcf415`.

## Hina

She hovers 4 to 6 m up, over a 3 m wall. Behind a 23 m wide wall she went around its end to reach the player.

## Planned use

A later mod, separate from the Hina boss: a Gehenna school dungeon with objectives of its own (Yui). The boss keeps the
game's normal maps.

## Not known

- Objectives of a mod's own: how to add one, show it on the HUD and have it count for the mission.
- Doors. (Ceilings work, and enemies walk under them: the Gehenna Dungeon 0.6.0.)

- Co-op: each machine would have to place the same pieces at the same spots.
- Whether the pieces' packages can be loaded on a map that does not have them.
- Shaping the ground: the passes that set heights are named in HellForge's `difficulty_terrain.c`.

## Licence

HellForge is GPL-3. Its exception lets a mod choose its own licence only while the mod contains no part of HellForge besides
the SDK. Facts from its source (addresses, layouts) are used here with our own code. A mod that copies its code is GPL-3.
