<!-- diataxis: explanation -->
# Macchiato: the cold sniper (plan)

Macchiato (Makiatto) of Girls' Frontline 2 is a **Sentinel** with the WA 2000 rifle and the Freeze element. Her kit is
precision shots that chill and freeze, a barrier that answers whoever breaks it, and an interception that fires back
at those who attack her. Nothing here is built yet. Source: IOP Wiki (Makiatto).

## Her official kit, in short

| Part | What it does |
|---|---|
| Lone Wolf Territory (basic) | One target within 9 tiles, 80% ATK, physical. |
| Cold Precision Shot (S1) | One target, 160% ATK Freeze, +30% crit damage. Each hit gives Cold Conviction (+10% ATK, up to 3), cleared when she uses another skill. |
| Professional Tactics (S2) | One target, 130% ATK physical. +4 Confectance and 2 Standard Approach: area damage on her -25% a stack (up to 3), one used per area hit. |
| Absolute Mental Defense (ult) | Frost Barrier: absorbs 65% of her ATK (at most 60% of her health); broken, it leaves the attacker Frigid. Alert: an enemy within 9 tiles who attacks her while it holds is intercepted, 90% ATK Freeze and Frozen, twice a turn. |
| Battlefield Insight (passive) | +40% crit rate, -10% crit damage. Above 80% health: Insight (+1 ultimate range) and Steady Progress (+1 move, no displacement). Her hits on Frozen enemies slow them; two stacks turn it to Frigid. Frozen: +20% damage on them; Frigid: +30%. |

## Her kit in Helldivers terms

All numbers are first defaults, each a setting. Tiles are about 3 m, turns seconds.

### Freeze: Frozen and Frigid

Two steps of cold, built on what the other kits use:

- **Frozen** (`frozen_seconds`, 4 s): the enemy slowed by `frozen_slow` (40%), as Mostima's slow (her hold pulses and
  the animation and ability slow).
- **Frigid** (`frigid_seconds`, 2 s): two Frozen stacks turn into a full freeze, as W's King of Hearts holds an
  enemy's pose (stun, pose and place held).
- Her hits deal `frozen_bonus` (+20%) to Frozen enemies and `frigid_bonus` (+30%) to Frigid ones.

### Her rifle

Her own WA 2000 is an armory weapon players equip in their loadout like any other: a copy of the R-63 Diligence
(semi-automatic, free) registered with `add_weapon`, with her rifle's numbers and, later, its own model. It can also be
sold on the warbond (1 medal). Her skills work with it and with any other sniper or marksman rifle.

### Cold Precision Shot (key_s1, Z)

- Her next `s1_shots` (3) rifle hits are Cold Precision: `s1_mult` (1.6) times their damage and Frozen on the enemy.
- Each gives **Cold Conviction**: her rifle damage `conviction_mult` (+10%) a stack, up to 3. Her other skills clear
  the stacks. It rewards staying on the same skill, as in GFL2.
- Cooldown `s1_cooldown` (12 s).

### Professional Tactics (key_s2, X)

- Her next rifle hit staggers the enemy (`s2_stagger`, the game's hit reaction) and deals `s2_mult` (1.3) times.
- She gets 2 stacks of **Standard Approach**: each cuts the next explosion's or area hit's damage on her by
  `approach_cut` (25%), up to 3 stacks, one used a hit (bullets and melee do not use them).
- +4 Confectance. Cooldown `s2_cooldown` (15 s).

### Absolute Mental Defense (key_s3, C)

- **Frost Barrier:** a shield that absorbs `barrier_amount` (300) damage, for `barrier_seconds` (20 s) at most. The
  hit that breaks it leaves its attacker Frigid.
- **Alert:** while the barrier holds, an enemy within `alert_range` (27 m) that hits her is answered at once: a shot of
  `alert_damage` (300) and Frozen, from her, up to `alert_per` (2) every `alert_every` (2 s). It needs no aim (the
  kit's tick round over the enemy, as Mostima's and Loreley's damage).
- Cooldown `s3_cooldown` (45 s).

### Passive: Battlefield Insight

- **Precision:** weak-spot hits with her rifle deal `insight_weakspot` (+40%) more: HD2 has no crits, its weak spots
  play their part.
- **Steady Progress:** above `steady_health` (80%) health she cannot be knocked down or ragdolled (Primed Sure Footed's
  method), and Alert's range grows by `insight_range` (3 m).
- The Frozen and Frigid bonuses (above).

### Confectance

As Vector's: her skills add to it. Full, her next Cold Precision hit turns the enemy Frigid at once, without the two
Frozen stacks.

### T-Doll body

As every GFL2 kit: 1.5 times a Helldiver's health, 2 times the stamina, and the Hellbomb when exhausted, with its switch
and warning.

## Decisions and open choices

- Her rifle: her own WA 2000 in the armory (an R-63 Diligence copy), not on a key.
- Confectance: full, the next Cold Precision hit is Frigid at once.


| Choice | Options |
|---|---|
| Ice Condensates | Her helix's ice decoys that draw enemies (2000 health, up to 3). The decoy research crashed on a smoke grenade (docs/research/enemies.md); left out until a decoy with a health record works. |

## What she reuses

| Part | From |
|---|---|
| Frozen (slow) | Mostima's slow |
| Frigid (full freeze) | W's King of Hearts |
| Damage on enemies, Alert's answer | The kit's tick round (Mostima, Loreley) |
| Area damage cut, barrier | The kit base's hit hooks (`kb_hits.h`), as Loreley's Flawless Blaze cancels hits |
| No knockdown | Primed Sure Footed |
| Stagger | The game's hit reaction (Slow Probe) |
| Body, options, HUD, picker | The kit base |
