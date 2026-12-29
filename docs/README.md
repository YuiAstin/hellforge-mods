# Docs

## Research

| File | What |
|---|---|
| [research/game-notes.md](research/game-notes.md) | What the GFL2 kits established: HellForge's read-only mod folders, damage-event kinds, the hit hooks and record layout, all 16 arc rows, drawing bolts of your own, why an explosion's arcs can run from the player, explosions and their packages, Helldiver health / stamina / teleport / raycast, a mod's own sounds, Mod Options Menu limits. |
| [research/native-tables.md](research/native-tables.md) | The game's settings lists (explosion, arc, damage, projectile, stratagem), how More Plasma Stratagems adds explosions of its own, and how Leva 0.5.0 adds a private explosion and arc for her lockdown. Also its other reusable patterns (typed writes, private entities, Lua mod options, HellForge-built icons). |
| [research/game-director.md](research/game-director.md) | The enemy director: spawn reasons and squad families, the difficulty row, patrols, reinforcements and breaches, outposts, the awareness ("heat") counter, spawn gates and despawning, with the functions to hook and mod ideas. |
| [research/ai-modding.md](research/ai-modding.md) | AI modding in HellForge: friendly AI (sentries, guard dogs), enemy AI and the tools each relies on, tagged proven / static / speculative. |
| [research/enemies.md](research/enemies.md) | Enemies: every faction's units (resource ids, health, armour, fatal parts), their records, AI (behaviour, perception, navigation, factions), director, statuses, animation, and recipes to find, spawn, damage, stun, slow, freeze, hide from or retarget them. |
| [research/aiming.md](research/aiming.md) | How the game aims a shot: it leaves the muzzle the way the muzzle points, the animation turns the gun, and what a ray along the crosshair has to pass over. |
| [research/teleport-blink.md](research/teleport-blink.md) | How to move a Helldiver from a C mod (blink / teleport), from the LIFT-182 Warp Pack's own code. |
| [research/ias-stutter.md](research/ias-stutter.md) | Why HD2Runtime + IAS stutter together, and the garbage-collector tuning that became Smooth GC. |
| [research/one-handed.md](research/one-handed.md) | What makes a weapon one-handed (Equipment +0xC4 bit 0, +0xC0 grip), where the records are, and the code that uses it. |
| [research/shot-freeze.md](research/shot-freeze.md) | Time stop, the in-flight half (works, as played): shots, rockets, grenades, the G-60 seeker, fuses, missiles, fire/gas/arc damage, particles and arcs held (Shot Freeze Probe). Combine with the pose freeze for a true time stop. |
| [research/particle-freeze.md](research/particle-freeze.md) | Slowing particle effects (flames, gas, smoke) for a time stop: the engine's particle world update at 2% of its dt (played; at 0 nothing is emitted). |
| [research/arc-freeze.md](research/arc-freeze.md) | Holding Arc Thrower bolts for a time stop: the arc system's update and post pass skipped while frozen (played). |
| [research/homing.md](research/homing.md) | Homing shots: what works (a game-guided seeking missile handed a target) and what didn't (HellForge's `homing` rule on ordinary shots), notes for the Destroyer. |
| [research/lock-on.md](research/lock-on.md) | The game's lock-on and seeking missiles (static analysis plus the in-game recipe): where a missile's target lives and how to hand one to a sentry's or launcher's missiles. |
| [research/minimap.md](research/minimap.md) | HUD markers and icons on the minimap: what a marker reaches, the minimap's transform, its circle on screen at any resolution and HUD scale, and when it draws (Portals 0.1.11). |
| [research/native-hud.md](research/native-hud.md) | Drawing in the game's own HUD: the HUD's tree of pieces, the functions that make pictures and text in it, the pitfalls, a complete example, and how a mod has the game build its whole mission HUD where there is none (Utility Belt 0.8.1, V.O.I.D. Shooting Range). Tested by Electrodasher; untested on our side (its code checks match our copy of the game). |
| [research/stratagem-voice.md](research/stratagem-voice.md) | The four voice fields of a stratagem's row (Helldiver and announcer lines) and silencing them for one mod stratagem (Portals 0.1.21, Orbital Thunderstorm 0.2.0). |
| [research/weather.md](research/weather.md) | Planet weather and hazards: the managers, the statuses and damage they use, how a storm comes and how a mod adds one (Thunderstorm Weather 0.2.1). |
| [research/particles-format.md](research/particles-format.md) | The particle effect format (version 0x73): systems, initializers, the size, speed and lifetime channels used to enlarge an effect. |
| [research/helldiver-state-machine.md](research/helldiver-state-machine.md) | The Helldiver's animation state machine: layers, events, variables, IK chain table, and how Gunslinger Protocol adds states. |
| [research/left-arm-ik.md](research/left-arm-ik.md) | Posing the left arm while aiming (Hoshino's two guns): her own two-bone solve after the animation step, both views; the IK chain takeover (third person only); checking it with the game bridge. |
| [research/photomode.md](research/photomode.md) | How War Journalist (DBF_PhotoMode) poses the Helldiver (methods only; its code has no licence). |
| [research/hd2sdk-animation.md](research/hd2sdk-animation.md) | HD2SDK's animation import and export, and a pipeline from a Blender clip to a Helldiver pose. |
| [research/animation-system.md](research/animation-system.md) | The animation system: unit, bones, clips and state machine; the SEAF trooper's machine (layers, masks, IK chain, aim constraints, gait speeds); runtime calls; route A for the mobile turrets' own clips. |
| [research/animations-and-audio.md](research/animations-and-audio.md) | Played in game (2026-12-28): your own sounds in the game's sound engine (the silent output bus, buses and levels, direction and distance, replacing an event); playing any game animation by event; your own clip as a new gesture on Helldivers and SEAF with nothing replaced; masks (which bones a state moves); what crashes. |
| [research/seaf-and-objectives.md](research/seaf-and-objectives.md) | Giving a SEAF another weapon, stopping the SEAF stumble (tested), and how the game's mission objectives work and how a mod adds one (primary and secondary, tested). |
| [research/jiggle-bones.md](research/jiggle-bones.md) | The engine's jiggle bones (the Helldiver's data pad, pouch and sling): where an animation set declares them, the six the Helldiver has, none on SEAF, and a first try at adding one that did not move. |

The research notes were written while working, so their file paths point at a scratch folder (`<scratch>`, or `S` / `HF` / `RT` abbreviations defined at the top of each); the findings and addresses are what matter.

## Design

- [kit-base.md](kit-base.md): the shared kit base: what the four GFL2 kits have in common, the layers, and the extraction steps.
- [leva-design.md](leva-design.md): Leva's original kit plan.
- [leva-future.md](leva-future.md): ideas parked for later (a Lenna + Leva duo arc, a Wise Support rework).
- [executor-design.md](executor-design.md): Executor the Ex Foedere's kit (built as `mods/executor`, a test build).
- [hina-design.md](hina-design.md): Hina's kit from Blue Archive (built as `mods/hina` on branch `hina-kit`, not played yet).
- [lappland-design.md](lappland-design.md): Lappland's kit from Arknights (her swings reach out and silence; `mods/lappland`, released 2026-12-20).
