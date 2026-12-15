# Loreley: the burning sniper support

Loreley of Girls' Frontline 2 is an Elite **Support** with a rifle (RF) and the Burn element. Her kit burns one target or
an area, and her Ranger Mk.II summon turns the ground around it into fire. Sources: IOP Wiki,
gfl2.help and KonNetwork's Loreley pages.

**Burn here is real fire.** Unlike Freeze or Electric on the other kits, her skill texts set things alight and leave
burning ground, so her skills use the game's fire, as Vector's do.

## Her official kit, in short

| Skill | What it does |
|---|---|
| Punishment Prelude (basic) | One target within 9 tiles, 80% ATK. |
| Searing Brand (S1) | One target within 9 tiles, 130% ATK Burn. With Glowing Embers: double damage and Insight for 2 turns. |
| Red-Bound Declaration (S2) | Everyone within 4 tiles of her, 120% ATK Burn split among them. With Glowing Embers: full damage each and Incineration ground for 3 turns. |
| Dolorous Grace (ult, 6 Confectance) | An empty tile within 5 tiles: 90% ATK Burn in 3 tiles, Incineration ground, and Ranger Mk.II summoned there (moved if one is out). Joint Immortality on her and the nearest ally. |
| Ranger Mk.II | Pulses (Whippoorwill Pulse) after her attacks: cleanses, restores Stability, adds Searing Flame. Enemies near it take more Burn damage. |
| Queen's Largesse (passive) | Rifle Dolls deal 10% more. Thermal Conduction from the start. An extra action while Ranger Mk.II is out. Flawless Blaze on allies before they are hit, 3 times a turn. |
| Thermal Conduction | 35 Searing Flame turns on Glowing Embers for 2 rounds. |
| Joint Immortality | A fatal hit leaves her at 25% health, cleansed, with 60% less damage taken for 1 turn. |
| Flawless Blaze | Cancels one hit. |

## Her kit in Helldivers terms

Tiles become metres at about 3 m a tile, turns become seconds. All numbers are first defaults, each a setting.

### Searing Flame and Glowing Embers

- **Searing Flame** (0-35): every enemy her fire burns adds `flame_burn` (1) a second. Her skill hits add `flame_hit`
  (3) each. The meter is on the HUD.
- At 35 the meter empties and **Glowing Embers** is on for `embers_time` (10 s): her skills are stronger, as below.

### Searing Brand (key_s1, Z): her rifle

Z puts her own rifle in her hands, as Mostima's wand: an anti-materiel rifle copy kept out of the loadout. Z again puts
it away and her weapon comes back. Both swaps are as quick as Hina's gun: a spawned weapon is taken two frames later,
and a held support weapon is put away as soon as her primary is out (0.1 to 0.8 s).

The rifle is made to feel like her DSR-50, a bolt-action .50 rifle:

- `rifle_damage` (2000) per hit, `rifle_durable` (2000) on durable parts, its own copy of the APW-1's round;
- `rifle_magazine` (3) rounds and `rifle_rpm` (40) shots a minute;
- after each shot the Constitution's bolt pull (`rifle_bolt`, 2693) plays;
- `rifle_rounds` (15) in all; she reloads as with any rifle, and ammo boxes and resupplies refill it;
- spent, or another weapon held for `rifle_grace` (0.5 s), it is put away and Z works again after `rifle_cooldown` (30 s);
- the bolt's two sounds (Pixabay) play `rifle_bolt_delay` (0.6 s) and `rifle_bolt_delay2` (0.3 s) after each shot that
  chambers a round.

Each hit is a Searing Brand: `s1_mult` (1) times, and the target set alight. With Glowing Embers: double damage, and
`s1_insight` (5 s) of `insight_mult` after.

### Red-Bound Declaration (key_s2, X)

Incendiary rounds burst out from her, the Breaker Incendiary's pellets, starting 0.8 m out so none hits her:

- `s2_aimed` (3) at each enemy she can see within `s2_reach` (30 m), a little spread (Koleda's way);
- `s2_rounds` (60) more in random directions in a dome, most of them low.

Each hit deals `s2_mult` (2) times its damage and sets the enemy on fire. With Glowing Embers: `embers_mult` more on its
hits, and the ground under the enemies within `s2_radius` (12 m) burns. Cooldown `s2_cooldown` (15 s).

### Incineration

Burning ground: `incin_seconds` (10 s) of `incin_damage` (120) a second to each enemy on it, set on fire. Red-Bound
Declaration with Glowing Embers leaves an `incin_radius` (4 m) patch where each of its rounds hits an enemy; Dolorous
Grace leaves `s3_radius` (9 m) where the Ranger lands. Helldivers on it take no fire damage.

Enemies that stay on it get two debuffs for `debuff_seconds` (6 s):

- **Overburn:** `overburn_damage` (60) at once and every second, to the enemy and the enemies within 3 m of it.
- **Conflagration:** fire damage on it `conflag_mult` (1.2) times.

### Dolorous Grace (key_s3, C)

Calls Ranger Mk.II down where she aims, within `s3_range` (25 m): a fire blast in `s3_radius` (9 m), burning ground there,
and the Ranger stays put for `ranger_seconds` (40 s). C again moves it to where she aims. Cooldown `s3_cooldown`
(60 s).

- **Ranger Mk.II** is a device, not an ally: it can't be hurt or targeted, and it doesn't fight. It shows as a marker
  on the ground and on the HUD. It pulses every `ranger_pulse` (3 s) in `ranger_radius` (12 m): `ranger_damage` fire
  damage to enemies, set on fire, and `ranger_amp` (+30%) fire damage taken by them. Helldivers in its reach take no
  fire damage (its cleanse).
  Each pulse that burns an enemy adds `ranger_flame` Searing Flame.
- **Joint Immortality**: when cast, she and the nearest Helldiver within `save_range` (20 m) each get one save. A
  killing hit is cancelled, then `save_seconds` (3 s) of 60% less damage. Their health is not raised to 25%.

### Passive: Queen's Largesse

- Sniper and marksman rifles, and the anti-materiel rifle, deal `rifle_bonus` (+10%) in her hands.
- **Flawless Blaze**: up to `blaze_hits` (3) hits are cancelled each `blaze_window` (10 s), for her and every
  Helldiver within `blaze_range` (20 m) of her.
- Extra action while the Ranger is out: her skill cooldowns run `ranger_haste` (25%) faster.
- The HUD shows her skills beside the stratagem list, and Searing Flame, Glowing Embers, the Ranger and Flawless Blaze
  at the bottom middle.
### T-Doll body

As every GFL2 kit: `hp_mult` (1.5) times a Helldiver's health, `stamina_mult` (2) times the sprint, and with
`hellbomb_on_exhaustion` (on) a Hellbomb on her when her stamina runs dry, with the HUD's warning as it runs low.

- Left out: Confectance (her ult is on a cooldown, as on the other kits), Stability and Insight's crit system.
