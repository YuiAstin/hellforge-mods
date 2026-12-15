<!-- diataxis: explanation -->
# Macchiato: the cold sniper (plan)

Macchiato (Makiatto) of Girls' Frontline 2 is a **Sentinel** with the WA 2000 rifle and the Freeze element. Her kit is
precision shots that chill and freeze, a barrier that answers whoever breaks it, and an interception that fires back
at those who attack her. Nothing here is built yet. Source: IOP Wiki (Makiatto); the rifle's facts: Wikipedia and Modern Firearms (Walther WA 2000).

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

### Freeze: Alva's, with a sniper's shatter

Her freeze is Alva's, as played (docs/alva-design.md):

- **Frozen** is Alva's chill: the flamer slow (`HF_STATUS_FLAMER_SLOWED`), built up by her freezing hits.
- **Frigid** is Alva's frozen solid: a stun on top once the chill fills.
- **Shatter:** a Frigid enemy shrugs off every hit but the one that shatters it, for `shatter_mult` (8x), which thaws it,
  with a cyan damage number on the HUD. Alva's needs an explosion; **Macchiato's own rifle hit on a weak spot shatters
  it too**, with no explosion. Explosions still shatter as on Alva.
- Her hits deal `frozen_bonus` (+20%) to Frozen enemies (Frigid ones take only the shatter).
- **How Frigid looks:** a frozen enemy is held in an extreme slow, as Mostima's Lock of Shattered Time holds enemies
  (2% speed: her hold pulses and the animation and ability slow), not stopped dead, with a frozen icon over it, as W's
  King of Hearts shows its mark over frozen enemies (an ice icon of her own).

So her loop is the sniper's: freeze it, then the weak spot.

### Her rifle

Her own WA 2000 is an armory weapon players equip in their loadout like any other: a copy of the R-63 Diligence
(semi-automatic, free) registered with `add_weapon`, with her rifle's numbers and, later, its own model. It can also be
sold on the warbond (1 medal). Her skills work with it and with any other sniper or marksman rifle.

### The real WA 2000

| Spec | Value |
|---|---|
| Action | Semi-automatic only; gas-operated (short-stroke piston), rotating bolt with 7 lugs, fired from a closed bolt |
| Layout | Bullpup: a 650 mm barrel in a 905 mm rifle; the barrel clamped front and rear, fluted, free of the stock, in line with the shoulder (less recoil) |
| Calibers | .300 Winchester Magnum (the standard), 7.62x51mm NATO, 7.5x55mm Swiss |
| Magazine | 6-round detachable box (5 rounds in .300 Win Mag) |
| Weight | 6.95 kg empty, without the scope; the quick-detachable scope mount 0.96 kg |
| Sights | Schmidt & Bender 2.5-10x scope; no iron sights |
| Trigger | Single- or two-stage, 1.2 to 1.4 kgf |
| Range | Effective 700 to 800 m and beyond (.300 Win Mag) |
| Generations | First: a "can" flash suppressor. Second: a conventional flash hider and changes for accuracy |
| History | West German, designed after the 1972 Munich massacre for police marksmen; about 176 made (1982 to 1988), never adopted by an army |

In Helldivers terms, her WA 2000 is a semi-automatic marksman rifle between the R-63 Diligence and an anti-materiel
rifle: 5 rounds a magazine (.300 Win Mag), a heavier hit and more armour penetration than the Diligence, a slower
rate of fire, little recoil, a scope only. Its numbers are set in play.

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
  hit that breaks it leaves its attacker Frigid (frozen solid).
- **Alert:** while the barrier holds, an enemy within `alert_range` (27 m) that hits her is answered at once: a shot of
  `alert_damage` (300) and Frozen, from her, up to `alert_per` (2) every `alert_every` (2 s). It needs no aim (the
  kit's tick round over the enemy, as Mostima's and Loreley's damage).
- Cooldown `s3_cooldown` (45 s).

### Passive: Battlefield Insight

- **Precision:** weak-spot hits with her rifle deal `insight_weakspot` (+40%) more: HD2 has no crits, its weak spots
  play their part.
- **Steady Progress:** above `steady_health` (80%) health she cannot be knocked down or ragdolled (Primed Sure Footed's
  method), and Alert's range grows by `insight_range` (3 m).
- The Frozen bonus and her weak-spot shatter (above).

### Confectance

As Vector's: her skills add to it. Full, her next Cold Precision hit freezes the enemy solid (Frigid) at once, without
building the chill: a weak-spot hit right after shatters it.

### T-Doll body

As every GFL2 kit: 1.5 times a Helldiver's health, 2 times the stamina, and the Hellbomb when exhausted, with its switch
and warning.

### Ice Condensates

From her helix: Alert's hits leave an ice decoy where they strike, up to `condensate_max` (3), each with
`condensate_health` (2000) health, drawing the enemies near it.

- The decoy is an entity copy with a health record of its own, as Andoris's mobile turrets and the Escort Probe's SEAF
  copy are (an entity copy with `own_all` and its `HfHealth` written).
- Enemies near it that target her switch to it every `taunt_every` (3 s) within `taunt_radius` (20 m): Andoris's taunt
  (her perception entry copied with the decoy's id and place).
- Its look: an ice block (a model by Yui later; at first a recoloured copy).

## Decisions

- Her rifle: her own WA 2000 in the armory (an R-63 Diligence copy), not on a key.
- Confectance: full, the next Cold Precision hit is Frigid at once.
- Freeze: Alva's, and her rifle's weak-spot hit shatters a Frigid enemy without an explosion.
- Ice Condensates: in, through Andoris's taunt.

## What she reuses

| Part | From |
|---|---|
| Frozen, Frigid, shatter | Alva's freeze (chill, frozen solid, shatter), with her weak-spot shatter added |
| Ice Condensates | Andoris's taunt and mobile turret copies |
| Damage on enemies, Alert's answer | The kit's tick round (Mostima, Loreley) |
| Area damage cut, barrier | The kit base's hit hooks (`kb_hits.h`), as Loreley's Flawless Blaze cancels hits |
| No knockdown | Primed Sure Footed |
| Stagger | The game's hit reaction (Slow Probe) |
| Body, options, HUD, picker | The kit base |
