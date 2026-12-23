# Hina boss fight

<!-- diataxis: reference -->

Yui's design for the Hina boss, and how far the mod is with it. The code is `probes/boss-probe` (`src/fight.h`); the
numbers are in `boss-probe.ini`. What the game allows is in [research/boss-ai.md](research/boss-ai.md).

## Attributes

| What | Value | State |
|---|---|---|
| Health | 40,000 | built |
| Shield | 40,000; refills 300 a second after 300 s without damage, against kiting | built |
| Enemies | their damage counts in full; none spawn while she is out | built |
| Gun | the playable Hina's machine gun and stats, always in her hands, no reload, unlimited ammo | stats built; the gun in her hands open |
| Movement | does not move while shooting | built |

## Phase 1

| Step | Design | State |
|---|---|---|
| Opening | floats down, then sweeps the field 3 times in a 30 degree arc for each target she sees, enemies before Helldivers, to clear the field | built |
| Burst (repeats) | 5 shots with spread, then 10 s idle | built |
| Dodge (while idle) | on a trigger pull her hurt box is off and she moves very fast in a direction with no obstacle | built for the local player's trigger |

## Phase 2: 90% health

| Step | Design | State |
|---|---|---|
| Skybound (once, on entry) | tries to melee the player, invulnerable | built |
| ... it lands | throws the player into the sky and shoots them in the head; each shot 20% of max health or 25, whichever is greater, rounded up | built, with 3 shots |
| ... it misses | smoke bomb at her feet, backs off; after 10 s fires 250 shots with spread, then idles 4 to 8 s without dodging | built |
| Burst (repeats) | as phase 1 | built |
| Skybound (repeats) | when a player is in her melee range | built: within 4 m, at most every 15 s |
| Smoke at her feet (repeats) | teleports behind the player and fires with perfect accuracy; tracks only a standing or crouching player, so lying down dodges it | open |
| Smoke at the player (repeats) | comes at the player from a random direction and uses Skybound | open |

## Phase 3: 50% health

| Step | Design | State |
|---|---|---|
| Ishbosheth (opens, then repeats) | her ultimate; each hit 20% of max health | built |
| Burst (repeats) | as phase 1, with her kit's Lock & Load passive (60 s cooldown) | burst built |
| Skybound | as phase 2 | built |
| Both smokes | as phase 2 | open |

## End

The players win at 25% health left.

| Reward | Amount | State |
|---|---|---|
| EXP | 80,000 | open: needs a way to grant that is saved |
| Requisition | 50,000 | open: needs a way to grant that is saved |
| Samples | 50 common, 25 rare, 15 super | open: same |
| Lock & Load | the passive as a permanent mod, not upgradable | open: Shared Mods |

Spending is proven (Currency Probe); granting is not. HellForge pull request #527 would add it.
