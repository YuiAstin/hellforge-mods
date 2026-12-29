# Blank Map Probe (research)

A mission's map is made by a list of 176 named steps (game.dll+0xC1A310 writes it, rows of 0x19B0: +0 the step's number, +0x1988 its
name; count at +0x19B000). This takes rows out by name before the game runs them. Settings: `HellForgeMods\blank-map.txt`, see the source;
the log lists every step once.

Played by the bridge, 2026-12-29, alone, on planet 264 (Gehenna, `planet_seed` 1), place 4, difficulty 4. Every one loaded:

| Left out | What came |
|---|---|
| `generate_outpost_locations` `spread_locations*` `generate_mandatory_exploration_locations` `generate_optional_exploration_locations` `add_satellite_locations` `generate_crossing_locations` `place_location_stamps_for_crossings` `modify_city_routes*` `generate_on_route_stamps` `place_city_road_stamps` `generate_convoy_routes` `generate_clearing_points` `place_all_subregion_stamps` `generate_road_geometry` `spawn_rock_formations_on_slopes` `spawn_exploration_levels` `spawn_earthquakes` | no towns, outposts, roads or rocks; hills, lava and the objectives stay |
| + `generate_height_from_locations` `generate_subregion_heights` `corner_downhill_stuff` `corner_slope_stuff` | the ground flat at height 0 over the whole map, dry |
| + `generate_mission_stamps` `place_the_objective_missions` `generate_force_locations` | no objectives either; one compound of about 50 x 50 m left around (20, 0): the extraction |
| + `generate_extraction_locations` | nothing left at all; the extraction is then ours to call (see `docs/hina-boss-design.md`, branch `hina-boss`) |

On the last one: enemies walk the ground; a Berserker behind six cabins placed in a row with one navmesh cut along them (the bridge's
`place` and `block`) went round the end and reached the player. The game still sends bot drops.

Not checked: co-op (every machine makes its own map, so all need the same steps out), a whole mission to its results screen.
