# Gehenna Dungeon, rough version

Hina's own mission, to walk through and judge the sizes. One mission on Gehenna (planet 264) is it: place 4 at difficulty 4, "Sabotage Supply Bases" in the Peacekeeping Operation.
Hina Boss has to be on: it puts the planet on the map and draws its missions from `planet_seed`, so a place always holds the same mission
(with another `planet_seed` than 1, place 4 may be at another difficulty or missing).
Design: `docs/hina-boss-design.md`. `src/walls.h` is written by `tools/gehenna_plan.py` from floor plan v2 (about 3 minutes; it closes the walls
until nothing of 0.1 m gets out), the models, textures and `src/palace.h` by
`tools/gehenna_palace.py` (run in this folder, with the plan's plan.json).

## The walls (0.2.x; Yui: cabins are an expensive set piece and easily destructible)

- Our own glTF models with our own textures, on two of the game's solid boxes: a wall of 12 x 1 x 11 m (the physics of unit
  `c8bd033ca76a7dc1`) and a pillar of 4 x 3.3 x 11.5 m (`8e631bd09f2cbc26`). Both are fixed, one box each, of the material `concrete`.
- **The model needs the joint the borrowed box hangs on** (`collision` > `c_tutorial_bug_zoo_wall_02_01` / `_01`; the physics file has its hash
  at +0x78). Without it the game dies in Havok's tree (helldivers2.exe+0xd3e4ac, +0xd7e182).
- They are put in while the map loads: game.dll+0xC14950 runs one step of the map's list a call, and all pieces go in ahead of
  `setup_navmesh_geometry` (2.3 ms). Boxes are also cut out of the navmesh once in the mission.
- **The world to put them in** is the map steps' own (`map + 0x40`), not `MainWorld`: started from the war table, the ship is still the main world
  while the map is made, and 0.3.1 lost the palace with it (the bridge's `mission start` never shows this). 0.3.2 found the
  right world and refused it (it read the engine's list of worlds wrongly); 0.3.3 is played from the war table: palace, court drop, closed all round.
- 1.5 m of them is in the ground: a Hellbomb's crater beside one is 0.9 m deep.

## The palace (0.3.0; Yui: "gehenna actually have a victorian era feel to it")

- The solid boxes are plain blocks now. What is seen are fronts, one mesh a room, 0.2 m out of them: windows, pilasters, cornice, balustrade.
  A front borrows the wall's box and keeps it 60 m under the ground, so it has no body of its own.
- The portico (Great Court), the arcades down both sides of the Great Hall and the archways in the passages: only the columns are solid
  (thin plates turned across each other, 1.4 m wide). **Shots pass through the arches overhead, from about 5 m up.**
- Under 65,536 vertices a material in one model: the arches have models of their own.
- The game's own vaulted arch (`eaebd42df6990207`) in our stone was tried and left out: it is an organic, alien shape.
- `copy` of a unit brings its physics along; naming the physics again makes HellForge refuse the data.

## Played by the bridge, 2026-12-29, alone

- 0.1.x, cabins: every room walked in order, the beam, chasers through the doorways, the shuttle; difficulty 4 missions of types 24, 8, 6, 41.
- 0.2.x: a Helldiver stops at a wall; a 380 mm shell, a 500 kg bomb and a Hellbomb at 1 m leave it whole; the whole way there and back, 15 chasers,
  the shuttle down; 98 to 114 fps; types 24 and 8. 0.2.4 scanned at 0.25 m (`run solid`): closed all round.
- 0.3.0: stops at both kinds of column, walks between them and through a bay of the arcade; the left way there and back, 45 chasers in the end; the
  shuttle lands clear of the portico; 107 to 112 fps at the drop, 69 in the Great Hall with Hina, chasers and SEAF; scanned: closed all round.

0.3.1: place 4 is the dungeon, place 410 an ordinary map; Hina stays away in the dungeon.

0.4.0: an objective of its own, "Defeat Sorasaki Hina" (`src/objective.h`); the whole way there and back from the war table, boarded, Mission Completed. The Objective
Test probe must be off: it writes the same donor. See the design doc for the empty hexagon on the results screen.

0.5.0: Hina waits in the Great Hall and has to be beaten; that ends the objective and starts the way back (needs Hina Boss 0.1.9).

0.6.1: Hina has the whole Great Hall, through the arches of its arcades (needs Hina Boss 0.1.21; an older one stays between them).

0.6.0: roofs over everything but the three courts, and respawns always in a court (`src/respawn.h`; the roofs are drawn and placed by `tools/gehenna_palace.py`).

Not checked: rounds fired at a wall, kits that dash or teleport, started from the war table, co-op, boarding in the dungeon and the results.
Hina Boss does not bring her in by herself here (`gehenna_dungeon_here`): the dungeon asks for her (`hina_boss_den`).
