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

- Any Automaton can be spawned on any bot mission: before a spawn the mod asks the game's package system for the
  packages the mission's loader would load for that enemy, and spawns a second later. Each tank has a package of its
  own for its turrets, beside the hull they share.
- The tanks and the Vox Engine also have a roster row (always loaded, in a group no squad draws); it brings the Vox
  Engine in and not the tanks. Rows for many enemies crashed the game loading a mission.
- A bug or an Illuminate enemy the mission lacks is refused.
- The log `mod-yui.spawner-probe.log` lists every spawn (what, where, entity) and every refusal with its reason.
- There is no "idle" option. The only proven way mutes a SEAF trooper's AI; enemies' idle behaviours are untested.

## How it works

| Part | How |
|---|---|
| Spawning | The enemy's packages from the loader's own table (`game.dll+0x4F8AF0`'s, read not called) through `RequestPackages`; a `CanGetResource` check on its unit, then `RequestEntitySpawn`. |
| Placement | The camera's ray to the ground, or a downward ray at a point ahead (`kb_world.h` `View`, `RayWith`). |
| Pause director | `DirectorSpawnAllowed` (`game.dll+0x952EB0`) answers no while on, as in Boss Probe 0.9.1. |
| Enemy list | `HF_ENTITY_*` where the SDK names the enemy; the other resource ids come from HellForge's `mappings/entities.json`. |
