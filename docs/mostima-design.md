# Mostima: the Fallen messenger (design, started 2026-11-30)

Mostima of Arknights (6★ Splash Caster), keeper of the Black Lock and the White Key. Yui's design; not built yet.

## Her kit in Arknights

| Part | In Arknights |
|---|---|
| Trait | Her attacks deal area Arts damage |
| Talent: Skill Aura | All Casters recover SP +0.4/s while she is deployed |
| Talent: Subjective Time Dilation | Enemies in her range move 15% slower (module: 30% in range, 18% outside) |
| S1: ATK Up γ | +100% ATK for 30 s |
| S2: Lock of Shattered Time | 7 s: stuns every enemy in range, 140% ATK as Arts damage each second |
| S3: Key of Chronology | 27 s: wider range, attacks become spreading ripples with a slight knockback, +170% ATK, Time Dilation x3 |

## In Helldivers (Yui, 2026-11-30)

### X: Lock of Shattered Time, a slowed square

- A **25 x 25 m** square in front of her.
- **Shots in it are held** where they are (bullets, rockets, grenades, missiles, enemy fire too) and **carry on along
  their path** when it ends: the in-flight freeze of [research/shot-freeze.md](research/shot-freeze.md).
- **Enemies in it are slowed** (the time trick, below) and take **500 damage a second**.
- Duration: 7 s to start (S2's), to confirm.

### C: Key of Chronology, a rippling wave

- A wave of grenade blasts rippling out from her in a **180-degree fan in front of her** (not a ring).
- **Enemies a blast hits are slowed by about 70%**, the same time trick.
- Reach, number of waves and how long the slow lasts: to settle.

### Z

- S1 (+100% damage, 30 s) unless Yui wants something more her own: to settle.

### Passive

- Subjective Time Dilation: enemies near her slowed a little (15%, her module's 30%).
- Skill Aura: her cooldowns, or her allies' kits' too in co-op: to settle.

## The time trick, partly

- **Held fully:** the kit base's pose hold (W's freeze, the Time Stop Probe) holds an enemy in its pose.
- **Slowed (new):** hold it in pulses, e.g. 70 ms of every 100 ms held for a 70% slow, so it moves at about 30% speed.
  Unproven: a probe first, to see how it looks up close (stutter). Fallbacks: a faster pulse; the game's own flamer
  slow (Ascalon's), smooth but on movement only.

## Reuses

| Part | From |
|---|---|
| Held shots in X | Shot Freeze Probe 0.4.4 ([research/shot-freeze.md](research/shot-freeze.md)) |
| The pose hold | W's King of Hearts freeze, the Time Stop Probe |
| Damage each second | Ascalon's (a round of the mod's spawned beside the enemy; HellForge has no call that deals damage) |
| The blasts of C | Leva's and Andoris's explosions (spawn_explosion with a retry) |
| Options screen, HUD, keys, roster | every kit |

## Open

- X's duration and cooldown; whether her own shots fired into X are held too (they would be, as the research's freeze
  takes every shot in the area).
- C's reach, waves, slow duration, cooldown.
- Z; the passive's numbers.
- The pulse slow: probe first.
