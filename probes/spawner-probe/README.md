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

- Any listed enemy can be spawned on any mission, whatever its faction, with its effects. The first of a kind takes
  up to a second to load.
- A mission loads only its own faction's shared packages (effects, sounds, materials). The mod asks for the other
  faction's two, and for the enemy's own, before the spawn.
- A mission's end unloads the shared packages; the next mission's first spawn asks for them again.
- The tanks and the Vox Engine also have a roster row (always loaded, in a group no squad draws). Rows for many
  enemies crashed the game loading a mission.
- The log `mod-yui.spawner-probe.log` lists every spawn (what, where, entity) and every refusal with its reason.
- There is no "idle" option. The only proven way mutes a SEAF trooper's AI; enemies' idle behaviours are untested.

## How it works

| Part | How |
|---|---|
| Spawning | `packages/content/<faction>` and `effects_<faction>`, then the enemy's packages from the loader's own table (`game.dll+0x4F8AF0`'s, read not called), through `RequestPackages`; the engine's package list says when they are in; a `CanGetResource` check on its unit, then `RequestEntitySpawn`. |
| Scripted tests | A line `<number> <count> <place 0-3> <enemy>` (or `<number> clear`) added to `HellForgeMods\bridge\spawn.txt` is a request. |
| Placement | The camera's ray to the ground, or a downward ray at a point ahead (`kb_world.h` `View`, `RayWith`). |
| Pause director | `DirectorSpawnAllowed` (`game.dll+0x952EB0`) answers no while on, as in Boss Probe 0.9.1. |
| Enemy list | `HF_ENTITY_*` where the SDK names the enemy; the other resource ids come from HellForge's `mappings/entities.json`. |
