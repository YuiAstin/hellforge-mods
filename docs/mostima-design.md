# Mostima: the Fallen messenger (design, started 2026-11-30)

Mostima of Arknights (6★ Splash Caster), keeper of the Black Lock and the White Key. Yui's design. **Built: Mostima 0.1.0
(untested, 2026-11-30, `mods/mostima`).** ATK Up's cooldown (60 s) is a guess: the design gives none. The Skill Aura
speeds her own cooldowns only so far; her allies' kits come later.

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
- **A battery, toggled:** X turns it on or off at any time. On, it drains 1 s of charge a second; off, it charges 1 s
  a second, up to **7 s**. (No cooldown: the charge is the limit.)
- **Her own shots fired into it are held too**, and fly on with the rest when it ends.

### C: Key of Chronology, a rippling wave

- A wave of grenade blasts rippling out from her in a **180-degree fan in front of her** (not a ring).
- **Enemies a blast hits are slowed by about 70%**, the same time trick.
- The fan reaches **30 m**; a wave every **1.5 s**; a hit enemy stays slowed **1.75 s**, so the waves keep chaining
  the slow on anything still in reach, and it wears off once out of reach.
- **Lasts 27 s** (S3's: about 18 waves). **Cooldown 120 s.**

### Z

- **Her wand, toggled:** Z puts the wand in her hands, Z again puts it away and gives her own sidearm back. The wand
  comes only from Z.
- **The wand's shot:** the PLAS-1 Scorcher's plasma bolt, bursting for **834 damage**, bolt and blast both armour
  penetration **10**, one every **1.5 s**, never running dry.
- **ATK Up each time it comes out:** S1 as it is, +100% damage for 30 s, with its cooldown.

### Passive

- **Subjective Time Dilation:** enemies near her slowed **15%** (the time trick). Her module's 30% is kept for the kit
  upgrade system later.
- **Skill Aura:** cooldowns **50% faster** (flat, for now) for **her and her allies** (their kits' skills in co-op). How
  near allies must be: to settle.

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

- Skill Aura: the reach for allies.
- The pulse slow: **Slow Probe** (`probes/slow-probe`, 0.1.0, 2026-11-30) first: a 25 x 25 m zone ahead holds enemies
  in pulses (70/50/90% of each 100/200/50 ms; pose and place, place only, pose only) and logs their speed.

## The time trick, proven (Slow Probe 0.2.2, played 2026-11-30)

- **Movement:** held in place a share of each 100 ms beat (the game's SetPosition/SetVelocity): about 75% slower.
- **Animation:** helldivers2.exe's per-unit state machine update (0x5530C0, 0x54DAC0) hooked, the frame's time scaled for
  a slowed enemy's instance: its animation plays slow.
- **Abilities:** game.dll's AbilityManager update (0x7C8840) hooked, each running ability's speed (+0xC) set: a breach
  call took about three times as long.
- **Not slowed yet:** the AI's decisions (timed on the game's clock, `Clock+0x18`): a slowed enemy may start its next
  attack as soon as the last one ends. A per-entity clock around the behaviour dispatcher (0x472F60) is the next step.
- **The stagger (the game's hit reaction 0x941A20, the ability interrupt 0x7CB610):** taken by the game, nothing to see
  under the pose hold; not used.
