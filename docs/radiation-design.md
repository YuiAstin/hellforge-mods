<!-- diataxis: explanation -->
# Radiation: a damage type and status of its own (plan)

Radiation is planned as a damage type and status that gas does not already cover. Gas is damage over time and confusion
in a cloud that fades in seconds. Radiation is slow, lasts, and stays with whoever took it in. Nothing here is built
yet.

## What sets it apart from gas

| Part | What it does |
|---|---|
| Dose | Each second in a radiation zone adds to a dose that stays after leaving it. Low dose: nothing. Medium: slower stamina recovery. High: real damage. What counts is how long, not only where. |
| Maximum health | Radiation lowers a Helldiver's maximum health, not their health. Stims do not restore it; a reinforcement does, or a rad-away stim or booster (a job for a medic). |
| Robots | Automatons shrug off gas; radiation fries their electronics instead: misfires, lost targeting, short stalls (Lappland's silence research). Bugs simply take its damage. |
| Mutation | Bugs that take in enough mutate into a bigger kind (below). Irradiating a nest is a gamble. |
| Lingering zones | A radiation zone lasts minutes, not seconds: it denies a route or a breach point for most of a mission. |
| Glow | Irradiated enemies glow and show through smoke and walls: radiation doubles as a tracker. |
| Contamination | Irradiated bodies and patches slowly spread it to the ground near them, so a zone left alone grows. |
| Feedback | A Geiger counter's clicks that quicken with the dose, and film grain on the screen. Most of its feel comes from this. |

## Mutation

A small bug that reaches its mutation dose stops for a moment (a cocoon: a burst effect covers the change), and is
replaced where it stood, facing the same way, by a bigger kind, which goes straight for whoever irradiated it.

| From | To |
|---|---|
| Scavenger | Warrior |
| Warrior | Hive Guard |
| Hive Guard | Brood Commander (rare) |

- A mutated bug could drop more samples, so the risk pays.
- Only Terminids mutate.

## How it would be built

| Part | From |
|---|---|
| The swap of a live enemy | Yui's Replace Probe (on his PC) already replaces enemies with Factory Striders on bot missions. Read first: whether it swaps at spawn (HellForge's `add_enemy_swap` rules) or a live enemy; a live swap is a removal and a spawn at its pose (`RequestEntitySpawn`, docs/research/enemies.md). |
| The new enemy's target | Lost Contact's retargeting, pointed at the Helldiver who irradiated it (to check). |
| Dose per Helldiver | A counter kept by the mod, raised each second in a zone. |
| Maximum health | A live write of the Helldiver's health record, as the T-Doll body raises it (`kitbase/kb_body.h`). |
| Robot malfunction | The Silence Probe's ability interrupt and refusal (`probes/silence-probe`). |
| Glow | To research: a material or an outline on the enemy's unit. |

## First steps

1. Read the Replace Probe.
2. A Mutation Probe: a key turns the nearest bug into the next kind on the spot, to test the swap, the facing and the
   target before any radiation exists.
3. The dose and the zone, then maximum health, then the rest.
