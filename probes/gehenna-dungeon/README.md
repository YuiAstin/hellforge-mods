# Gehenna Dungeon, rough version

Hina's own mission built out of cabins, to walk through and judge the sizes. Every difficulty 4 mission on Gehenna (planet 264) becomes it.
Design: `docs/hina-boss-design.md`. `src/walls.h` is written by `tools/gehenna_plan.py` from floor plan v2.

Played by the bridge, 2026-12-29, alone (0.1.0, the chase then thinned in 0.1.1):

- 160 cabins in one layer and 25 more on top round the Great Hall, 57 boxes cut out of the navmesh, up 0.4 s into the mission. Scanned from
  above it is the plan. 86 fps with the bots around her.
- Walked: every room in order. In the Great Hall the beam stands over the Great Court and bots come from behind (they follow through the
  doorways); back in the court the shuttle flies in, and the game's own list says "Shuttle landed. Board shuttle."
- Four difficulty 4 missions of different types (24, 8, 6, 41) load it, with the drop moved to the court.
- Hina Boss, when it is on, comes as soon as the mission's main objectives are done, wherever the players are.

Not checked: started from the war table, co-op, the results, bullets against the walls, 0.1.1's chase.
