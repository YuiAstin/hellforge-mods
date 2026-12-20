# Spawner (test tool)

Spawns enemies on demand, for testing other mods. Build 25480438 only. Solo or host only.

## Use

1. Start a mission and fire a shot (the mod learns your Helldiver from it).
2. Press **End**. Esc or End closes the screen.
3. Pick a faction tab and an enemy. Typing filters all three factions; Backspace deletes, Delete clears.
4. Pick a count (1, 3, 5, 10), where (on the crosshair, or 10 / 20 / 40 m ahead) and a formation (one group or
   spread out).
5. Press **Spawn**, or a preset.

| Control | What it does |
|---|---|
| Presets | War Strider + 2 Factory Striders, Bile Titan, a mixed bug group, a mixed bot group. They use the chosen place and formation. |
| Clear spawned | Takes away everything this mod spawned this mission, dead or alive. |
| Pause director | Holds the game's own spawns (patrols, drops, breaches). Enemies already out stay. |

## What to know

- Every Automaton the game's own roster has (tanks and the Vox Engine too) can be spawned on any bot mission: the mod
  adds each to the Automaton roster as always loaded, in a group no squad draws. Restart the game after installing.
- Any other enemy the mission lacks is refused: its unit is not in memory. A row for every listed enemy (0.2.0)
  crashed the game loading a bot mission; five listed bots have no row in the game's roster (unreleased units).
- The log `mod-yui.spawner-probe.log` lists every spawn (what, where, entity) and every refusal with its reason.
- There is no "idle" option. The only proven way mutes a SEAF trooper's AI; enemies' idle behaviours are untested.

## How it works

| Part | How |
|---|---|
| Spawning | `add_enemy` with `HF_ENEMY_ALWAYS_LOADED` for the Automatons of the game's roster, so a bot mission loads them; a `CanGetResource` check on its unit, then `RequestEntitySpawn`. |
| Placement | The camera's ray to the ground, or a downward ray at a point ahead (`kb_world.h` `View`, `RayWith`). |
| Pause director | `DirectorSpawnAllowed` (`game.dll+0x952EB0`) answers no while on, as in Boss Probe 0.9.1. |
| Enemy list | `HF_ENTITY_*` where the SDK names the enemy; the other resource ids come from HellForge's `mappings/entities.json`. |
