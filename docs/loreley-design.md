# Loreley: the burning sniper support (plan)

Loreley of Girls' Frontline 2 is an Elite **Support** with a rifle (RF) and the Burn element. Her kit burns one target or
an area, and her Ranger Mk.II summon turns the ground around it into fire. Nothing here is built yet. Sources: IOP Wiki,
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

### Searing Brand (key_s1, Z)

One shot at the enemy she aims at, within `s1_range` (30 m), from any weapon: `s1_damage` fire damage and sets it
alight. Lemuen's aim pick, Vector's fire. With Glowing Embers: double damage, and her next `s1_insight` (5 s) of shots
are critical. Cooldown `s1_cooldown` (8 s).

### Red-Bound Declaration (key_s2, X)

A ring of fire around her, `s2_radius` (12 m): `s2_damage` split among the enemies in it. With Glowing Embers: full
damage to each, and the ground burns for `s2_ground` (10 s). Cooldown `s2_cooldown` (15 s).

### Dolorous Grace (key_s3, C)

Calls Ranger Mk.II down where she aims, within `s3_range` (15 m): a fire blast in `s3_radius` (9 m), burning ground there,
and the Ranger stays put. C again moves it to where she aims. Cooldown `s3_cooldown` (60 s).

- **Ranger Mk.II** is a fixed emplacement: no walking, no AI of its own. It pulses every `ranger_pulse` (3 s) in
  `ranger_radius` (12 m): enemies there take `ranger_amp` (+30%) fire damage. Helldivers there are cleansed of fire and
  gas and gain `ranger_flame` Searing Flame for her.
- **Joint Immortality**: when cast, she and the nearest Helldiver within 20 m each get one save. A killing hit leaves
  them at 25% health with 60% less damage for 3 s (Destroyer's Denied Exit).

### Passive: Queen's Largesse

- Sniper and marksman rifles, and the anti-materiel rifle, deal `rifle_bonus` (+10%) in her hands.
- **Flawless Blaze**: up to `blaze_hits` (3) hits are cancelled each `blaze_window` (10 s).
- Extra action while the Ranger is out: her skill cooldowns run `ranger_haste` (25%) faster.
- Left out: Confectance (her ult is on a cooldown, as on the other kits), Stability and Insight's crit system.

## Questions for Yui

1. **The Ranger's look:** an existing model (a sentry or the Guard Dog's body, sitting still) or a custom one later?
2. **Her gun:** any weapon, or should Z hand her an anti-materiel rifle of her own, as Mostima's wand?
3. **Flawless Blaze:** 3 cancelled hits every 10 s on her only, or on every Helldiver near her?
