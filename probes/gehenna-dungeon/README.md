# Gehenna Dungeon, rough version

Hina's own mission, to walk through and judge the sizes. Every difficulty 4 mission on Gehenna (planet 264) becomes it.
Design: `docs/hina-boss-design.md`. `src/walls.h` is written by `tools/gehenna_plan.py` from floor plan v2 (about 3 minutes; it closes the walls
until nothing of 0.1 m gets out), the models and textures by `tools/gehenna_walls.py`.

## The walls (0.2.x; Yui: cabins are an expensive set piece and easily destructible)

- Our own glTF models with our own textures, on two of the game's solid boxes: a wall of 12 x 1 x 11 m (the physics of unit
  `c8bd033ca76a7dc1`) and a pillar of 4 x 3.3 x 11.5 m (`8e631bd09f2cbc26`). Both are fixed, one box each, of the material `concrete`.
- **The model needs the joint the borrowed box hangs on** (`collision` > `c_tutorial_bug_zoo_wall_02_01` / `_01`; the physics file has its hash
  at +0x78). Without it the game dies in Havok's tree (helldivers2.exe+0xd3e4ac, +0xd7e182).
- They are put in while the map loads: game.dll+0xC14950 runs one step of the map's list a call, and all pieces go in ahead of
  `setup_navmesh_geometry` (2.3 ms). Boxes are also cut out of the navmesh once in the mission.
- 1.5 m of them is in the ground: a Hellbomb's crater beside one is 0.9 m deep.

## Played by the bridge, 2026-12-29, alone

- 0.1.x, cabins: every room walked in order, the beam, chasers through the doorways, the shuttle; difficulty 4 missions of types 24, 8, 6, 41.
- 0.2.x: a Helldiver stops at a wall; a 380 mm shell, a 500 kg bomb and a Hellbomb at 1 m leave it whole; the whole way there and back, 15 chasers,
  the shuttle down; 98 to 114 fps; types 24 and 8. 0.2.4 scanned at 0.25 m (`run solid`): closed all round.

Not checked: rounds fired at a wall, kits that dash or teleport, started from the war table, co-op, boarding in the dungeon and the results.
Hina Boss, when it is on, comes as soon as the mission's main objectives are done, wherever the players are.
