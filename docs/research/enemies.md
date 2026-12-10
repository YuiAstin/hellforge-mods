# Enemies: what they are, how they think, how a mod reaches them

<!-- diataxis: reference -->

Everything a HellForge code mod needs about Helldivers 2's enemies on game build 25480438: the units, their records,
their AI, statuses, animation, and recipes for the common jobs. Addresses are `game.dll` RVAs unless marked `exe+`.

Every claim carries a tag:

| Tag | Meaning |
|---|---|
| **[played]** | seen working in game through a mod or probe of this repo |
| **[code]** | read from the game's code (the dump, HellForge's or HD2Runtime's reviewed pins); not played by us |
| **[data]** | from the game's data (HellForge mappings, HD2Runtime's catalogues) or the wiki |
| **[other mod]** | shipped and working in another author's mod (method only, nothing copied) |
| **[guess]** | an inference, not checked |

## What to read first

1. [Mod recipes](#mod-recipes): find, spawn, damage, stun, slow, freeze, retarget an enemy.
2. [The AI records](#the-ai-records-behaviour-perception-navigation): behaviour, perception and navigation, the three
   records every AI trick here writes.
3. [Health and armour](#health-armour-and-damage-zones): how a hit becomes damage.
4. The unit tables per faction, for ids and numbers.

Related notes: [ai-modding.md](ai-modding.md) (sentries and dogs, the same AI machinery),
[game-notes.md](game-notes.md) (hit hooks, statuses), [shot-freeze.md](shot-freeze.md) (enemy shots in flight),
[native-tables.md](native-tables.md) (damage, explosion and arc lists), [../faction-research.md](../faction-research.md)
(superseded by [Factions](#factions) below). HellForge's own how-to for new enemies is `docs/modding/enemies.md` in the
HellForge repo.

## The factions in one table

| Faction | Roster flag (SDK 17) | Patrol interval / cap, level 10 | Spawn groups (vanilla names) |
|---|---|---|---|
| Terminids | `HF_ENEMY_TERMINIDS` (1) | 65 s / 41 | `Scavenger`, `Warrior`, `Hunter`, `Brood Commander`, `Charger`, `Boomer`, `Strider`, `Stalker`, `Shrieker`, `Impaler`, `Dragon`, `Hive Lord`, ... |
| Automatons | `HF_ENEMY_AUTOMATONS` (2) | 78 s / 39 | `Conscript`, `Berserker`, `Soldier`, `Soldier MG`, `Soldier RPG`, `Scout Walker`, `Lieutenant`, `Tank`, `Gunship`, `Spawner`, `Assault Walker`, ... |
| Illuminate | `HF_ENEMY_ILLUMINATE` (4) | 75 s / 48 | `corrupted`, `champion`, `observer`, `tripod`, `engineer`, `exomech`, `attack_ship`, `warmachine`, ... |

- Patrol numbers are `HfDifficultySettings` +0x2A0 / +0x2AC per faction [data]. Groups from HellForge's
  `docs/modding/enemies.md` [data].
- Director tags (`BugPredators`, `BotAssault`, `GM_IlluminateBodyHorror`, ...) switch rows and squads on per planet
  or mission [data].

## Unit tables

Main health, main armour (AV), the AV range over all its zones, and its fatal parts (`health/AV`; `main` means the zone
uses the main pool). Numbers are the game's data as HD2Runtime's `sdk/EnemyAuthoringCapabilities.json` catalogues them,
matching the [wiki](https://helldivers.wiki.gg/wiki/Enemies) where checked (Charger: 2400, AV4, head 1200) **[data]**.
Resource ids come from HellForge's `mappings/entities.json` [data]. Variants that share an anatomy are grouped.

Armour names ([wiki: Armor rating](https://helldivers.wiki.gg/wiki/Armor_rating)) [data]: AV0 unarmoured, 1 very light,
2 light, 3 medium, 4 heavy, 5 to 10 tank I to VI, 11 indestructible. AP above AV deals full damage, AP equal deals
65%, AP below ricochets.

### Terminids

| Unit (class) | Resource | HP | AV main (range) | Fatal parts | Notable [data] |
|---|---|---|---|---|---|
| Scavenger (`scavenger_base`, `_tier_1`, `_tier_2`) | `0x8FF0A839830A7692` | 60 | 0 (0) | face 20/0, body 30/0 | fast swarmer |
| Pouncer (`scavenger_predator`) | `0xAAB438596F5E8FD9` | 60 | 0 (0) | face 20/0 | leaps |
| Bile Spitter (`scavenger_spitter`) | `0x72A83E49CED6DB3D` | 60 | 0 (0) | face 20/0 | ranged acid |
| Hunter (`hunter_base`, `_tier_1`) | `0xD9511E9F6BD62E3F` | 130 | 0 (0) | 40/0 | leap, slowing hit |
| Hunter tier 2 / Spore Burst Hunter | `0x5CA832447445C0BA` / `0x1F0A91729C0004E0` | 160 | 0 (0) | 40/0 | |
| Predator Hunter (`hunter_tier_3`) | `0x883401AF2A98A5F6` | 175 | 0 (0) | 40/0 | Predator strain |
| Warrior (`warrior_base`, `_tier_1`) | `0xEACEE39FA017B495` | 250 | 1 (1) | face 110/1 | |
| Warrior tier 2, guard; Spore Burst Warrior; Bile Warrior | `0x32541FC4EC7C9CDC`, `0x728421351D440EBC`, `0x10081ACEF6163EF6` | 325 | 1 (1) | face 150/1 | |
| Rupture Warrior (`warrior_burrower`) | `0xA35207C6F2150806` | 250 | 1 (1-3) | face 110/3 | burrows |
| Hive Guard (`warrior_plus`) | `0xA1F37BF2A40FBDE4` | 500 | 2 (1-3) | face 250/3 | shielded front |
| Brood Commander (`warrior_big`) | `0xD522FD4748D443A5` | 800 | 2 (1-2) | face 200/2 | |
| Alpha Commander (`warrior_big_tier2`) | `0xF79CD8BB654397DF` | 1000 | 2 (1-2) | face 250/2 | summons warriors (ability 463) |
| Stalker | `0xF540CA9D9D4A422E` | 800 | 1 (0-2) | 175/1 | cloaks; nests |
| Shrieker (+ gloom) | `0x64090088502435DD` | 80 | 0 (0) | 20/0 | flyer, border traveller |
| Bile Spewer (`boomer`, + nurser, tier 2) | `0x36AA99CCE5E60146` | 750 | 2 (0-3) | 250/0, 300/2, 750/0 | artillery spit; belly bursts |
| Rupture Spewer (`boomer_burrower`) | `0xA381A11C07D3EB94` | 750 | 2 (0-3) | as above | burrows |
| Charger (+ Spore Charger) | `0x1A7FCDFF98C664B0` | 2400 | 4 (0-4) | head 1200/4, rear 2200/4, underside main/2 | charge; constitution 750 |
| Rupture Charger (`charger_burrower`) | `0x0AB7B92B131C228C` | 2400 | 4 (0-5) | head 1200/5 | burrows |
| Charger Behemoth (`charger_bull`, `_tier2`) | `0x3AFF5FD7D5450B99` | 3000 | 4 (0-4) | head 1600/4 | constitution 1000 |
| Impaler | `0xDCF8E74212FBEE3B` | 4000 | 4 (0-4) | head 1250/1 | tentacles (ability 333; tentacle `0x672F7DA17F3BA34A`, 5000) |
| Bile Titan (`strider`) | `0x9E2E17F2CCCCAFDD` | 6500 | 4 (0-4) | 2000/4 parts | stomp, bile beam |
| Spore Burst Bile Titan | `0xEF04CB84D097A497` | 7000 | 4 (0-4) | 2000/4 parts | |
| Dragonroach (`dragon`) | `0x960B48A421A3FAAA` | 6500 | 4 (0-4) | 2000/4 parts | flying traveller |
| Hive Lord | `0xD465D9C7F77A07CB` | 150000 | 5 (2-10) | none listed | 38 zones; immune to some statuses |

### Automatons

| Unit (class) | Resource | HP | AV main (range) | Fatal parts | Notable [data] |
|---|---|---|---|---|---|
| Trooper (`conscript_*`) | `0x7ECE5304F868F6B3` (base) | 100-125 | 0 (0) | head 40/0, chest 100/0 | rider of the Scout Strider: `0xFB9937035D652C43` |
| Marauder (`conscript_tier_3`) / Trooper elite | `0x0002BA767DF856F3` / `0x7B48CACDBACB3881` | 125 | 0 (0-3) | chest 100/2 or 3 | armoured chest |
| Commissar (`conscript_commander`) | `0xA71AAFD82C6EBC92` | 125 | 1 (1) | head 40/1 | fires the reinforcement flare |
| Pyro Trooper, Brawler, Assault/Scout Raider | `0x82A87AD8D595B2BA`, `0xD8CBC4A807A6D035`, `0x856E9710E45E760F`, `0x30CF04B2EC8C9BD4` | 125 | 0 (0) | head 40/0 | |
| Berserker (+ variants) | `0xA6A68D8AF177F3A1` | 750 | 0 (0-2) | head 110/1, chest 425/2, pelvis 600/1 | chainsaw rush; Iron Fleet 1000 |
| Devastator (`soldier*`) | `0xAE63E525853D7044` | 750 | 2 (1-3) | head 110/1, chest 425/3, pelvis 500/2 | |
| Heavy Devastator (`soldier_mg`) | `0xB92435FBF60F0748` | 750 | 2 (1-3) | as Devastator | shield `0xF96257FCAE258CAA` 800/4 |
| Rocket Devastator (`soldier_rpg`) | `0x9647B00CC3A9D36F` | 750 | 2 (0-3) | as Devastator | backpack launchers |
| Agitator / Radical (`cyborg_elite*`) | `0x9D8827FED763650E` / `0x746A7F3BEDA32699` | 750 | 1 (1-2) | head 150/1, 1400/2 | Cyborg Legion |
| Scout Strider (`walker_scout`) | `0xF8131632AA867107` | 500 | 4 (2-3) | legs 400/2, torso 300/3 | carries a rider |
| Hulk (`lieutenant_*`) | `0x96BA14C9EBB49CE1` (base) | 1800 | 4 (1-4) | head 250/4, back 900/1 | Bruiser, Scorcher, Obliterator, Firebomber |
| Annihilator / Shredder / Barrager tank | `0x31BAE74D2F064D8D` / `0xC6449FFD9EA3779C` / `0x63DF3D07B7424588` | 4000 | 5 (3-5) | 1500/4 | turrets are own entities (2100) |
| Gunship | `0x282EB766C1FFA6A1` | 950 | 3 (3) | body main/3 | flyer |
| Dropship | `0xDB90077E76FAA025` | 3500 | 5 (5) | none | squad transport |
| Factory Strider (`spawner`, `_jammer`) | `0xD37E8D120D2836E3` | 10000 | 4 (1-5) | legs 1500/4 | 33 zones; spawns troopers |
| War Strider (`assault_walker`) | `0xEF570293245A17C2` | 3500 | 4 (3-5) | legs 1500/4 | has a turret record: kit base `FoeKind` misses it |
| Vox Engine (`siege_engine`) | `0xBC242702FB46B7E7` | 9000 | 5 (1-5) | vent 7000/5 | constitution 50000 |
| Emplacements (AA, mortar, cannon, bunker) | `0xAEAEF7A1851E6C9D`, `0xFF5CC825B9571052`, `0x2CF3488C4845F8BD`, `0xCD28A27A79BE53D5` | 250-2100 | 4-5 | battery/back 400-750/3 | structures with behaviours |

### Illuminate

| Unit (class) | Resource | HP | AV main (range) | Fatal parts | Notable [data] |
|---|---|---|---|---|---|
| Voteless (`corrupted`, `_v2`, `_v3`) | `0x78E1497571012C47` | 100 / 130 / 160 | 0 (0-1) | head 40-60/1 | constitution 100 |
| Overseer (`illuminate_guy_staff`) | `0xDA40BB347C7447F2` | 600 | 0 (0-3) | head 150/3, torso 600/1 | Elevated: `0x604A794EC45BB820` (450), Crescent: `0xE8F19A0AA958E46D` |
| Xenobite Ardent (`illuminate_guy_staff_tier_2`) | `0x08E6FFC2474287BD` | 800 | 2 (1-2) | head 150/2 | |
| Watcher (`observer`) | `0xAC60E78435098C9D` | 600 | 0 (0-2) | body 400/2 | spotter; calls reinforcements |
| Wretch (`bodyhorror_bladed`) | `0xCC188F0C80505C6C` | 450 | 1 (1-3) | none listed | |
| Crusher (`bodyhorror_helmetguy`) | `0x905809A4C28D8A45` | 6000 | 1 (1-4) | head 300/1, legs 4000/1 | |
| Fleshmob (`meatglue`) | `0x67DC32DCA4F02D33` | 5000 | 0 (0) | none listed | |
| Harvester (`tripod`, `_tier_2`) | `0x965EAE5A51ACDD4A` | 3000 | 4 (1-4) | body 2000/4 | shield; beam |
| Gatekeeper (`exomech_ranged`) | `0x453FE22C634EB30F` | 2500 | 4 (1-4) | pilot seat 1200/4 | |
| Veracitor (`exomech_melee`) | `0x20B9C7734DAEAD65` | 3000 | 3 (1-3) | pilot seat 1600/3 | |
| Stingray (`illuminate_attack_ship`) | `0x19E18B46EC55D94A` | 800 | 3 (3) | none | air support |
| Warp Ship (`illuminate_dropship`) | `0x74E2285C01DA4F71` | 3500 | 5 (5) | beamer 1000/5 | transport |
| Leviathan (`illuminate_war_machine`) | `0xF22D027B37BEF107` | 15000 | 4 (5) | none | traveller; cannons 1500/4 |

Super Earth units (SEAF `0x75F7E96AF7DCD303` and others) share the same AI machinery on the Helldivers' side [data].

## How an enemy is defined

An enemy is an entity resource (a 64-bit hash) whose components hold shared records; a spawn gives it per-instance
records in each component's manager.

| Component (record size) | What it decides | Mod access |
|---|---|---|
| `HealthComponentData` (22096 B) | main health, constitution, default zone, 38 damage zones, element multipliers | `HfHealth`, `set_live` [respawn] [data] |
| `BehaviorComponentData` (12 B) | the behaviour id (read at creation, 0x510BB0) | `HfBehavior` [data] |
| `AiEnemyComponentData` (732 B) | move speed per state: patrol +0x24, combat +0x64, strafe +0x7C, retreat +0xF4, charge +0x114; charge acceleration +0x124, tracking angle +0x12C | `HfAiEnemy` [now?] [data] |
| `LocomotionComponentData` (4624 B) | acceleration +0x1170, deceleration +0x1174 | `HfLocomotion` [respawn] [data] |
| `SensorEyeComponentData` (44 B) | sight range ahead +0, sides +4, behind +8 | `HfSensorEye` [respawn] [data] |
| `StatusEffectReceiverComponentData` (46600 B) | per status: buildup minimum, sure buildup, tick multiplier; duration multipliers at +0xB5C8 | `HfStatusEffectReceiver` [data] |
| `UnitComponentData` | its model, `scale_min` +8 | `HfUnit` [data] |
| `TagComponentData` | tags (kill credit, targeting) | `HfTag`, `set_tag` [data] |
| `SquadTransportFormationComponentData` | its seat footprint in a dropship | `HfSquadTransportFormation` [data] |
| `GoreComponentData` | `whole_body_gib_damage` +0 | `HfGore` [data] |

Other enemy components named in the dump, not mapped: `AiAlertComponent`, `AiCharacterComponent`, `AiCoverComponent`,
`AiJobComponent`, `AiSquadComponent`, `AiSquadMemberComponent`, `AiSquadBehaviorComponent`, `SensorEarComponent`,
`SensorDangerComponent`, `SensorProximityComponent`, `HitReactComponent`, `RagdollSyncComponent`, `CorpseComponent`,
`CorpseDecayerComponent`, `EnemyMigrationComponent`, `SearchlightEnemyComponent`, `HiveLordComponent`,
`FactionComponent` [code: strings only].

HellForge's editor offers per-enemy health, armour, zones, speeds, sight, melee damage rows, element multipliers and
status susceptibility (`mappings/entities.json`, `mappings/enemy-combat.json`) [data].

## Health, armour and damage zones

### Settings (per type)

`HealthComponentData`, read through `HealthSettings` (0x507920: the private copy if any, else the shared record) [code]:

| Offset | Field |
|---|---|
| +0x00 | main health (i32) |
| +0x18 / +0x1C | constitution / its rate (the bleed-out pool after main health; Charger 750) |
| +0x40 | the default zone (`HealthZoneOfNode` falls back to it) |
| +0x118 | main armour |
| +0x208 + 0x228 × zone | zone *n*, 38 at most |
| +0x53FC | 4 `{element, multiplier}` pairs; element 1 fire, 2 arc, 3 acid, 4 bleed, 5 gas, 8 tornado |

Inside a zone (offset from its start) [data]: +0x60 name hash, +0xC4 damage multiplier, +0xCC durable share, +0xD8
armour, +0xE8 health (-1: uses main), +0xEC constitution, +0xF3 downs on death, +0xF4 fatal, +0xF8 share forwarded to
main, +0x144 explosion share, +0x154 main health capped. HD2Runtime live-proved main health and zone armour writes on
enemies [other mod].

### Instance (per spawn)

The `HealthManager` `[0x3326688]`: map +0x1030, descriptors +0x1048, records +0x1058 of 0x1B8 bytes [code, played
through the kit base]:

- record +0x14 health (i32), +0x19C life (0 alive, 1 downed, 2+ dead), +0x1A4 seconds since last damage.
- record +0x20: 2 bits per zone (broken states); +0xF8 + 4 × zone: zone health (Koleda 0.4.6) [played].
- `Alive()` in `kitbase/kb_world.h` reads both; dying enemies keep some health for a moment [played].

### A hit's path

1. A projectile, explosion, beam, arc or melee volume names a `DamageInfo` row (76 bytes): standard and durable
   damage, AP per angle (+0x0C..+0x18), demolition +0x1C, stagger +0x20, push +0x24, 4 status slots +0x2C [data].
2. The hit calculation `0x129DC30`, explosion dispatch `0x129D180` and emission `0x129DD30` build a hit record
   and a result [played: Faelynn, Primed Sure Footed].
   - Hit record: +0x20 target, +0x80 dealer, +0x9C..+0xA8 AP by angle.
   - Result: +0 damage, +4 armour share, +0x0C stagger, +0x10 push, +0x1E knockdown, +0x1F hit reaction.
3. `QueueDamage` 0x129F910 queues it; the frame's drain `DrainCombatQueues` 0x12A6EF0 calls `ConsumeDamageEvent`
   0x12A7D40, where `HF_ON_DAMAGE_PRE` runs [code].
4. `ApplyDamage` 0x9235F0: acceptance, element and zone multipliers, zone health, downing, death, then `KillDispatch`
   0xB96310 (`HF_ON_KILL`) [code].

- `HF_ON_DAMAGE_PRE`: `amount = 0` is ignored; set `cancel = 1` [played]. A cancel leaves the hit's push and status
  [data: SDK note, Primed Sure Footed].
- AP raised in the hit record makes every hit pierce (Faelynn's Corrosion) [played].

## Factions

The `FactionManager` `[0x3326CB8]`: entity map at +0x12050 (count +0x12058, empty key +0x1205C, multiplier
+0x12060), and a **pointer** at +0x12078 to one u32 mask per index [code; HellForge reads it in `credit_to_player`
and its Pelican turret].

- Bit 0 is the Helldivers' side [code]. The game sets masks 0, 1, 2, 4 and 8 [code, Faction Probe's reading]. Which bit
  is which enemy faction is not established [guess: 2, 4, 8 in roster order].
- Hostility: a perceiver copies its own mask to its record +0x13E8; a candidate is a target when its mask is not 0 and
  shares no bit (perception at 0x887977; same-side test at 0x4B51EC) [code].
- `0x8D61C0(NULL, entity, mask)` writes and replicates a mask; `0x886070(NULL, entity)` copies it into the perceiver.
  Neither checks the entity is mapped [code, Faction Probe 0.1.0, not played].
- Faction does not decide damage: SEAF hurt the player [played].
- This answers [faction-research.md](../faction-research.md)'s open question: it read the wrong place (inline at
  +0xE030) instead of through the pointer.

## The AI records: behaviour, perception, navigation

All three are keyed by entity through open-addressed maps (`Lookup` in the kit base) and live on the machine with
authority. Write them only on solo or host, for entities this machine simulates (`is_authority`, SDK 16) [code].

### Behaviour (`BehaviourManager` `[0x3326740]`)

Map +0x40, count +0x20, records +0x60 of 0x1F8 bytes; P = record + 8 [played: Lost Contact, Escort Probe].

| Record offset | Field |
|---|---|
| +0x08 (P+0) | the stage |
| +0x18 (P+0x10) | a 0x50-byte copy of the target's perception entry; +0x18 is the target's entity |
| +0x68 | the perceiver it reads through (its own, or its squad's) |
| +0x70 | the previous target |
| +0x78 | has-target |
| +0x98 | next re-pick time (µs) |
| +0x198 | loss time; firing goes on until 1 s after it (SGD's "loss cut") |

- One dispatcher runs every behaviour by id through 693-entry tables: update `BehaviourUpdate` 0x472F60, stage
  0x48EE50, event 0x4966D0 [code]. Enemy behaviour ids are in `BehaviorComponentData` +0.
- `BehaviourSetTarget` 0x4AF4E0 installs an entry as the target; `SetBehaviour` 0x843EA0 swaps the behaviour [code;
  HellForge and HD2Runtime use them on Pelican turrets].
- Squads: many enemies perceive through their squad's record (+0x68 ≠ itself). `AiSquadManager` `[0x33265A0]`,
  0x2510-byte records [data].

### Perception (`PerceptionManager` `[0x3326548]`)

Map +0x30, records +0x50 of 0x13F8 bytes [played: Lost Contact].

- Lists A, B, C: counts at +0x310 / +0x818 / +0xD20, entries from the next 8 bytes, 16 × 0x50 each. Singles at
  +0x1228, +0x1278, +0x12C8 (used when entry +0x48 ≠ 0).
- Entry: +0 entity, +4 last-known position, +0x10 last-sensed time, +0x30 line of sight now, +0x40 memory (1 to 0
  over about 1 s), +0x44 score, +0x48 flags (bit 0 valid), **+0x4C sense bits** ("perceived" while non-zero).
- +0x13D8 next refresh, +0x13E8 own faction mask, +0x13EC gather flags (bit 0 targets, bit 1 friends) [code].
- `PerceptionUpdate` 0x887760 runs the sensors; the gather (0x887340) admits at most 8 candidates a refresh,
  round-robin [code]. `FindPerceptionEntry` 0x8891C0, `IsValidTarget` 0x8858A0 (alive, no tag flag 25) [code].
- Sight: SensorEye range blended front/side/rear, ray-tested at 0x64C6F0 [code]. Ears and danger sensors exist,
  unmapped [code: names].

### Navigation and movement

| What | Where | Status |
|---|---|---|
| Navigation record | `[0x3326418]`: map +0x30, records +0x50 of 0xA8; +0x10 active (0 while stunned), +0x54 position, +0x60 destination | [played] |
| Set destination | `0x5B36C0(NULL, entity, &pos)` (pos 16-byte aligned, 4 floats) | [played: Lost Contact, W, Escort Probe] |
| Set position / velocity | `0x5A2BB0` / `0x4A7550 (NULL, entity, vec3)` (the Warp Pack's) | [played: W, Mostima, Black Hole Grenade] |
| Move speed caps | `AiEnemy` state speeds; navigation caps velocity to them (0x964830); the random range is picked as a state begins (0x7F0180) | [data] |
| Motion | `MotionManager` `[0x3326558]`, map +0x48A0, record +0 velocity; `MoveObject` 0x59FED0 writes each position | [code] |
| Navmesh | engine `NavWorldSetup` exe+0x7B45C0, navmesh cuts exe+0x812CC0 | [code] |
| Steering | "AI Steering Fix Native" raises the exe's character hysteresis +0xC4 and sidedness +0xC8 | [other mod, untested] |

- The setters crash on a rider (a Strider's trooper) and on the dead: use only entities with a navigation record
  (`Walks()` in `kb_world.h`) [played].
- Patrols follow a bodiless leader entity, `0xF5252BE8F520F3D8`, spawned every 30 to 40 s at 100 to 120 m with a
  destination within 45 m of you [played: Patrol Route Probe].
- Standing enemies with no target have their destination on themselves; Lost Contact marks outposts that way
  [played].

## The director: patrols, breaches, drops, despawns

| Piece | Where | Status |
|---|---|---|
| Per-frame step | `EnemyDirectorTick` 0x94EB90; `PatrolClock` 0x959740; `PickPatrolComposition` 0x959950 | [code] |
| Every squad | `SpawnSquad` 0x953580: patrols, spawners, bug holes, dropships and outposts all go through it | [code] |
| Spawn gate | `DirectorSpawnAllowed` 0x952EB0: roaming gate 70, spawn gate 448 | [code] |
| Spawn reasons | 0 guard, 1 patrol, 2 guard force, 3 encounter (breach, drop, flare), 4 produced fighter, 5 convoy, 6 convoy defending, 7 border traveller, 8 straggler, 9 air support, 10 battle squad | [code] |
| Type pick | `PickEnemy` 0x953150 (weighted by difficulty) | [code] |
| Spawners | `AiSpawnerUpdate` 0x7F7820 (fabricators, Factory Striders) | [code] |
| Bug holes | `BugholeUpdate` 0x857F90; `HF_ON_BUGHOLE` when one closes | [code] / SDK |
| Dropships | `SquadTransportUpdate` 0x6864D0 | [code] |
| Summons | ability 333 (Impaler tentacles), 463 (Alpha Commander warriors): `HfEnemySummon` rows | [data] |
| Despawn | `AiEnemyBudgetDespawnPass` 0xA2C030: one a pass, 150 m or more away; bots despawn through ability 1169 | [code] |
| Budgets | `HfDifficultySettings` (encounter points +0xE4, guard force +0xE8, patrols +0x2A0), `HfEnemyLimits`, `HfHiveMind` clock rates | SDK [data] |
| A squad's queue | 32 entries; a 33rd overruns the count and crashes | [data] |

**Alerts, flares, breach calls:** the Commissar's flare, a Watcher's call and a bug's breach call end in an
encounter spawn (reason 3). The alert itself (`AiAlertComponent`, the abilities that play it) is not mapped
[guess for the chain]. A stun status did not stop breach calls [played: Slow Probe 0.1.2]; a stagger's
interrupt (`0x7CB610`) should [guess].

## Attacks

- **Ranged:** enemy shots are ordinary projectiles from the shot pool; `FireProjectile` 0x13A8F50 can name an AI
  entity as shooter [code]. The Shot Freeze Probe held enemy shots in flight [played].
- **Melee:** a behaviour picks ability options (0x4A0F00, 0x60-byte rows), `AbilityTick` 0x11509E0 runs the
  ability, `MeleeHitVolumeStart` 0x7D38D0 copies a 0xF8-byte template (+4 its `DamageInfo` id) into the attack
  manager `[0x3326830]` [data, HellForge's research]. Template edits reach later swings only.
- **Abilities:** `StartAbility` 0x7CAF40 (`mode` 1 with authority); `AbilityManager` update 0x7C8840 advances
  each running ability (records 0xE0: +0 id, +8 elapsed, +0xC speed, +0x10 running) [played: Mostima's slow].
- Per-enemy melee `DamageInfo` rows and explosion radii are in HellForge's `mappings/entities.json` [data].

## Statuses and reactions

| Id | Status | Duration | Note |
|---|---|---|---|
| 5 | fire | 3 s | |
| 6 | fire panic | 1 s | makes enemies flee [guess]; HD2Runtime's catalogue order puts it at 7: check before relying on 6 [guess] |
| 32 | burning heavy | 1 s | |
| 37 / 38 / 39 | stun small / medium / large | 1.5 / 3 / 5 s | large paralyses; renew it to hold [played] |
| 40 / 41 | stun massive / Illuminate stun | 10 / 15 s | enemy-only [data] |
| 42 / 43 | gas / gas 2 | 6 / 10 s | |
| 44 / 45 | gas confusion / 2 | 5 / 9 s | what confusion does to AI is not traced [guess: retargeting] |
| 55 | acid storm | 1 s | lowers armour one level while on [other mod, not live-tested] |
| 59 | death march | 0.15 s | |
| 67 | flamer slowed | 0.5 s | |

Ids 37-39, 42-45, 59 and 67 agree in both the SDK and the catalogue order [data]; durations from HD2Runtime [data].

- **Apply:** `apply_status(entity, status, buildup 0..1000)`, host, through `QueueStatusRequest` 0x129F170 [played].
  The game's `ApplyStatus` 0x699E40 checks the enemy's susceptibility: below its minimum buildup nothing; above, a
  chance of buildup / sure buildup [code].
- **Has / remove:** `HasStatus` 0x69B1F0; `0x69AEC0(receivers, entity, type)` looks the entity up and calls the inner
  `RemoveStatus` 0x69AB60 [code: both checked in the dump].
- **Immunity:** hook `ApplyStatus` and refuse; status 56 refuses 53-55 natively [code].
- **Observed stun is shorter than its row:** Maxigun `stun_medium` held 1-2 s [other mod]. Susceptibility types
  are a separate id space: 4 fire, 10 acid, 20 electric, 22 stun, 23 Illuminate stun, 27 gas, 28 gas confusion [data].
- **Stagger is not a status.** It is the hit reaction, `0x941A20(*(game+0x3326490), entity, &dir, stagger, 0, hit
  entity)` [played: Slow Probe 0.1.4/0.1.5 logs, the game took it].
  - It plays the enemy's strongest reaction at or under `stagger`.
  - A reaction so marked interrupts the running ability through `0x7CB610(*(game+0x3326640), entity, 2, 1)`. HitReact
  records: map +0x20, 20-byte records at +0x50, flags +0xC (1 ready, 8 reacting) [code].
- **Knockdown and ragdoll:** the hit result's +0x1E flag; cleared at the three hit hooks, Primed Sure Footed stops
  the player's [played]. Setting it on an enemy's hit should knock it down [guess].
- **Corpses:** `Corpses` `[0x3326920]` links a body to its source; bodies keep physics. `Unit.disable_physics` from
  Lua on dead bodies: Yui saw no body frozen, so it is unproven [played: Corpse Probe 0.1.0].

## Animation

- Each enemy unit has an animation state machine. Lua's `Unit.disable_animation_state_machine` holds its pose; enable
  it to let go [played: W, Time Stop Probe]. After a long hold bots stand a moment "restarting" [played].
- No per-unit animation speed exists: the engine advances every state machine with the world's dt.
  `exe+0x5530C0(instance, dt, job)` and `exe+0x54DAC0(instance, dt)`, hooked to scale dt per instance, slow one
  enemy's animation; the instance is the engine `Unit` +0x178 [played: Mostima].
- Bug graphs expose only `move_speed`, `turn_speed`, `move_angle` as variables [played: Slow Probe 0.2.0's log].
- Engine calls by name: `UnitAnimationFindVariable` exe+0x201C20, `...SetVariable` exe+0x201DF0,
  `UnitCrossfadeAnimation` exe+0x200D80, `UnitHasAnimationStateMachine` exe+0x2016B0; game-side
  `AnimSetVariable` 0x808AD0 (replicates) [code; Ascalon uses the last on the player].
- A unit's skeleton: unit object +0x70 node count, +0x88 world poses (64 bytes each). `BodyOffset` and `UnitTop` in
  `kb_world.h` find an enemy's middle and top [played].

## Mod recipes

### Find enemies

1. Subscribe `HF_ON_SPAWN`; keep `entity` and `resource`; drop it on `HF_ON_KILL` or when the descriptor no longer
   reads as the same resource [played: every kit].
2. Decide "enemy": the kit base's `FoeKind` (has a behaviour; no turret, avatar or seats; not a friend) [played]. It
   misses the War Strider. Better: faction mask ≠ 0 and without bit 0 [code, untested as a filter].
3. Alive and where: `Alive()` (health and life) and `EntityPos()` / `TargetPos()` (`kb_world.h`) [played].

### Spawn an enemy

- **Through the director:** `add_enemy`, `add_enemy_squad`, `add_enemy_swap` (SDK 17), from `hellforge_mod_init`
  [data: HellForge's docs]. Host only; every player needs the mod.
- **Directly:** load its package (`KbLoadFor`), then call `RequestEntitySpawn` 0xFD9710 [played for SEAF; the
  Faction Probe's enemy spawn is not played].
  - The record is 0x58 bytes: +0 1, +4 0x7FFF, +8 the pose, +0x48 a zeroed 0x8A0-byte context.
  - `KbSpawnEntity` in `kitbase/kb_spawn.h` (branch `escort-probe`) does it.
- **A tougher copy:** `add_entity` / `register_entity` with `own_all`, then write its `HfHealth` (Escort Probe 0.4.0
  gave a SEAF copy 600 health, AV4) [played].

### Damage or kill one

- HellForge has no "deal damage to entity" call [code].
- **Proven:** spawn a round of your own over the enemy (a zero-damage carrier copy) and set its hit's damage in
  `HF_ON_DAMAGE_PRE`, as Ascalon and Mostima do [played]; or `spawn_explosion` at it [played].
- **Scale hits:** multiply `amount` in `HF_ON_DAMAGE_PRE` (`ScaleDamage` in `kb_damage.h`) [played].
- `QueueDamage` 0x129F910 on an enemy, as `injure` uses it on a Helldiver, would deal damage the game's way
  [guess: untested on enemies].
- Writing health record +0x14 to 0 may leave a living zero-health enemy; prefer a hit [guess]. Hakumen's note: flat
  damage, not instant kills.
- `RemoveEntity` 0xFDC310 despawns, with no kill or credit [code].

### Buff or weaken a type

- Own copy (`own_all`) or `set_live` on `HfHealth` (main +0, armour +0x118, zones), [respawn]: spawned enemies keep
  theirs [data; HD2Runtime live-proved health and zone armour].
- `HfAiEnemy` speeds ([now?]), `HfSensorEye` ranges ([respawn]), element multipliers at +0x53FC [data].
- Status susceptibility: `HfStatusEffectReceiver` minimum / sure buildup ([now?]) [data].

### Stun, hold, freeze

- **Stun:** `apply_status(e, HF_STATUS_STUN_LARGE, 100)`, renewed every 0.5 s [played].
- **Hold in place:** each frame set destination to its spot, velocity 0, and position back when it drifts more than
  3 cm (`FreezeFrame` in `mods/w`) [played].
- **Freeze the pose:** state machine off from Lua (HUD addon) [played]. Stun + pose + hold is Yui's chosen time stop;
  without the stun, shooters keep shooting [played].
- **Stagger once:** the hit reaction above [played].

### Slow

- Mostima's method: hold in place for share *s* of each 0.1 s pulse, scale animation dt and running abilities' speed
  to 1 - *s* [played; a breach call slowed to a third]. The AI still decides on the game's clock.
- Alternatives: `flamer_slowed` / `slowed` statuses [data]; lower `HfAiEnemy` speeds for a whole type [data].

### Make one ignore the player

- **Forget** (Lost Contact `ForgetIn`) [played]:
  1. Remove the player's entries from its own and its squad's perceiver lists, only while none has sense bits.
  2. Zero behaviour +0x18, +0x78 and +0x98.
  3. Send it to where it last saw the player, to search.
- **Hide:** blank the entry's sense bits +0x4C each frame [other mod: Smarter Guard Dogs, on sentries].
- **Change its side:** write its faction mask so it shares the player's bit, then sync its perceiver [code, Faction
  Probe 0.1.0 not played]. Damage still flows: cancel it in `HF_ON_DAMAGE_PRE`.

### Change its target (taunt)

- For each behaviour whose target is the player [played: Escort Probe 0.10.0, 53 of 53 switched to a SEAF copy]:
  1. Copy the player's perception entry and put the decoy's id and position in it.
  2. Add it to the perceiver's list A if missing (16 at most).
  3. Write it over behaviour +0x18. Over 40 kept the decoy until it died.
- Re-taunt every 3 s (Andoris) [played].
- The decoy needs a health record: a taunt onto a smoke grenade crashed at 0x8D5728 [played: Decoy Probe 0.1.2].
- `BehaviourSetTarget` 0x4AF4E0 is the game's own way, proven only on turrets [code].

### Redirect or move

- **Patrols:** hook `set_destination` 0x5B36C0 and bend the leader's aim (Lost Contact 0.4) [played].
- **Pull or push:** `SetVelocity` toward a point, 5-18 m/s; leave giants (Bile Titans, Factory Striders, Harvesters)
  alone, they look wrong [played: Black Hole Grenade 0.1.0].
- **Teleport:** `SetPosition`, enemies with a navigation record only [played].

### Change what spawns

- Difficulty rows, `EnemyLimits`, rosters, squads and swaps (SDK 17) [data]. HD2Runtime's spawn controls answer
  "unavailable" under HellForge [data].

## Open questions

- Which faction bit belongs to bugs, bots and squids; whether a mask change survives the next refresh. Run the
  Faction Probe.
- The alert chain: which ability or component fires a flare or breach call, and how to cancel it outright.
- What gas confusion and fire panic do inside the behaviour (target switch, flee).
- Whether `QueueDamage` deals credited damage to enemies, and whether setting the knockdown flag ragdolls one.
- Enemy behaviour ids per unit, and the stage tables of a bot's and a bug's behaviour.
- `fire_panic`'s id (6 in the SDK, 7 by HD2Runtime's catalogue order).
