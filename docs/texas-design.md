# Texas the Omertosa (Arknights): kit design

Status: design. Only the Parry Probe is built (`probes/parry-probe`); Ascalon ships the same parry (`mods/ascalon`).
Every number below is a starting point for play.
Source kit: Texas the Omertosa, Specialist (Executor), E2, skills at M3. Her module is left out, as Ascalon's is.

## Decisions (Yui)

| Topic | Decision |
|---|---|
| Core | The parry: right-click with a melee weapon in hand, never while aiming a gun; her own bleeding never sets it off. |
| After a perfect parry | She blinks behind the attacker and slashes it: Ascalon's parry stays in place, Texas's moves her. |
| Invulnerability | A short window with no damage after each perfect parry. |
| Skill recharge | Cooldowns, as in the other kits; each perfect parry takes time off all three. |
| Sword rain look | Yui models a falling sword with its own animation; the kit plays it as a mesh effect. |
| Weapon | Any melee weapon for now; her own sword model later. |

## Source kit (Arknights)

| Part | Effect |
|---|---|
| Trait | Much faster redeployment. |
| Texas Tradition | ATK +20% while a skill runs; the first kill during it heals her fully and restarts the skill. |
| Texas Swordmanship | Until her first kill after each deployment: ASPD +10, 30% less damage taken. |
| S1 Silent Drizzle (12 s) | ATK +70%; hits silence for 10 s and deal 400 Arts damage a second. |
| S2 Unrelenting Downpour (10 s) | On deployment a 240% Arts burst around her, RES -30%; ATK +55%, hits twice. |
| S3 Torrential Sword Rain (8 s) | Two 165% bursts that stun 2 s, then each second a sword rain on up to 4 enemies (130%, 0.2 s stun). |

## The parry (core)

Taken whole from Ascalon (Parry Probe 0.1.5): the window, the safe landing spot, the clash sound, the 1 s without hits.

| Step | What happens |
|---|---|
| Press | Right-click with a melee weapon in hand (`parry_window` 0.3 s). A whiffed press locks it out for 0.5 s. |
| Perfect parry | The hit is cancelled: no damage, stagger, push or knockdown. 1 s with no hits after it. |
| Blink | She lands 2.2 m behind the attacker, facing it (`SafeSpot`; within 25 m). No safe spot: she stays and still slashes. |
| Slash | `counter_damage` 400 to the attacker, a Stun Medium, the slash look (see Visuals). |
| Deployment | The parry counts as a deployment: Swordmanship starts again; a running X bursts again. |
| Skill time | Each perfect parry takes `parry_refund` 3 s off every cooldown. |

Explosions and attackers out of reach are parried with no blink and no slash.

## Her kit in Helldivers terms

| Key / part | Effect | Start values |
|---|---|---|
| Trait: Executor | Each perfect parry is a deployment (see above). Faster redeploy is not ported. | |
| Swordmanship (passive) | From each deployment and each spawn until her next kill: less damage taken, more melee damage. | 30% less, +15% |
| Tradition (passive) | While a skill runs her melee hits more; her first kill in it heals her fully and restarts its timer, once a cast. | +20% |
| Z Silent Drizzle | Melee +70%. Each hit silences the target (Stun Small, it stops attacking) and marks it: a blade every 0.5 s for 4 s. | 12 s, cooldown 30 s, 50 a blade |
| X Unrelenting Downpour | A sword burst around her on cast and at every parry; enemies in it take more damage from her. Melee +55%; each hit lands twice. | 10 s, cooldown 40 s, burst 6 m 300, +30% for 6 s |
| C Torrential Sword Rain | Two bursts around her that stun, then each second a sword falls on each of up to 4 enemies within 20 m. A parry during it adds one on the attacker. | 8 s, cooldown 70 s, bursts 8 m 250, a sword 200 and Stun Small |
| Body | Arknights rules: no T-Doll Hellbomb; health as Exusiai's. | health x1.1 |

Melee is where her damage is: the skills raise melee only, and Sword Rain works with any weapon in hand. No weapon is
forbidden.

## Visuals

| Effect | Look |
|---|---|
| Slash (blink, Z, X second hit) | A fan of harmless slow laser bolts across the target (Parry Probe 0.1.5's looks; at full speed none was seen). |
| Bursts (X, C) | A ring blast of her own, which spares her (Alva's blasts). |
| Falling sword (C, Z blades) | Yui's sword model and its fall animation, played where each blade lands. The damage is a spawned round; the sword only shows it. |

### The falling sword as a mesh effect

HellForge builds model units with animations of their own (Mostima's wand: its clip plays and the mesh follows). Two
ways to put one in the world, to be tested in a probe:

| Way | How | Open |
|---|---|---|
| A projectile | A projectile row whose look is the sword unit, falling onto the target (as Hoshino's grenades take the One-Two's look). The fall is the projectile's flight; the clip adds the spin and the landing. | Whether a projectile's look plays its unit's clips |
| A unit at a spot | The sword unit spawned at the landing spot, the fall in its clip, removed after it. | Whether a mod can spawn and remove a bare unit |

For the model: a sword about 1.5 m long; the clip about 0.5 s from 6 m up to stuck in the ground, then 0.5 s fading or
sinking; one material slot (HD2SDK draws only the first, as the stick bug showed).

## Building blocks

| Part | From |
|---|---|
| Parry, blink, landing spot, clash | Ascalon (`ascalon.c` parry, `kitbase/kb_fit.h`) |
| Melee in hand | Voymastina's melee detection (`kitbase/kb_wield.h`) |
| Melee buffs, more damage taken | `kitbase/kb_damage.h` |
| Hits on her, attacker | `kitbase/kb_hits.h` |
| Stuns | apply_status (Stun Small, Stun Medium) |
| Blades and swords | spawn_projectile from above (Lemuen's shells, Leva's carrier bullets) |
| Bursts | spawn_explosion registered as hers (Alva) |
| Damage numbers, skill panel, MODS rows | kit base HUD and options (as Ascalon) |

## Next steps

1. Yui: the sword model and its fall clip.
2. Sword FX Probe: try both ways above with a placeholder sword.
3. First build: the parry with the blink and the passives, then Z, X and C.
