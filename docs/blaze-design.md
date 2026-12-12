# Blaze (Arknights): kit design

Status: first build, Blaze 0.1.0 (`mods/blaze`, 2026-12-12, untested); the grab's hold is researched by the Grab Probe 0.1.0
(`probes/grab-probe`). Before that: Research so far, played by Yui (2026-12-12): the Dodge Probe's slide (`probes/dodge-probe` 0.3.2,
branch `dodge-probe`: slide, then straight back to running or standing), the Hitbox Probe (`hitbox-probe`: a copied
hit volume hits with no melee pressed; `docs/research/melee.md`), and swing speed (Ascalon's: the ability speed works
when the state machine's `attack_speed` is raised with it). First swing clip: Meshy, retargeted with
`Z:\HD2HF\blender\blaze\blaze_retarget.py`, not yet in game.
Every number below is a starting point for play.
Source kit: Blaze, Guard (Centurion), E2, skills at M3. Her modules are left out, as Ascalon's are.

## Decisions (Yui)

| Topic | Decision |
|---|---|
| Role | A simpler melee kit than Texas, built first to flesh out the shared melee system (dodge, counter, swings). |
| Dodge | Replaces the dive entirely: the Helldiver's own slide (Dodge Probe mode 3), with i-frames. Texas gets the dodge later. |
| Perfect dodge | A hit inside the i-frames opens a counter window for a character's special action. Blaze's is the grab. |
| The grab | The enemy is attached to her left hand while Yui's grab animation plays, and she saws it: a chainsaw execution. |
| Swings | Yui's one-handed swings replace the chainsaw's melee swing clips on Blaze's own copy of the CQC-9 Defoliation Tool only. Recreation only, no copyrighted assets. |
| Z (Power Strike) | Automatic: every third melee hit is a 290% hit. No key needed. |
| X (Chainsaw Extension Module) | Charges after each spawn, then stays on until she dies. |
| Z: her chainsaw | Like Mostima's wand: Z puts her own chainsaw in her hands, Z again gives her sidearm back. It comes only from Z (kept out of the armory), with stats of its own and a ramp-up: it hits harder and faster the longer she keeps sawing. |

## Source kit (Arknights)

| Part | Effect |
|---|---|
| Trait (Centurion) | Attacks hit every blocked enemy at once. |
| Emergency Defibrillation | Below 25% HP: restores 50% HP once, and HP can't drop below 50% for 6 s. |
| Harsh Training | Status resistance after 15 s deployed (stuns, snares, freezes last half as long). |
| S1 Power Strike γ | Every 3rd attack (2 SP, offensive recovery): 290% ATK. |
| S2 Chainsaw Extension Module | 70 SP, auto, unlimited duration: ATK +100%, DEF +35%, longer reach. |
| S3 Boiling Burst | 10 s: ATK and DEF ramp up to +80%, attacks slice everything in front. At 9 s she loses 25% HP (never below 1) and deals 400% ATK around her, hitting fliers too. |

## Her kit in Helldivers terms

| Key / part | Effect | Start values |
|---|---|---|
| Trait: Centurion | Her chainsaw swings hit everything in a wider arc in front of her (a copied, wider hit volume on the swing's own events). | arc +50% width |
| Emergency Defibrillation (passive) | Dropping under 25% health heals her to 50% once, then 6 s in which health can't fall under 50%. Once a life. | 25% / 50% / 6 s |
| Harsh Training (passive) | After 15 s alive, slows, stuns and burning on her last half as long. | 15 s, x0.5 |
| Power Strike (passive, S1) | Every third melee hit lands at 290% and staggers (Stun Small). | x2.9 |
| Dodge: slide | Replaces the dive: the slide the way she moves, with i-frames from its start. | 10 m/s for 0.4 s, i-frames 0.3 s |
| Perfect dodge | A hit inside the i-frames does nothing and opens the counter window. | window 1.0 s |
| Counter: the grab | Melee in the window grabs the nearest enemy in front of her: it is held in her left hand while the grab clip plays and she saws it. Small and medium enemies die; big ones take the damage and are let go. | reach 3 m, 1500 over the clip, 1.5 s |
| X Chainsaw Extension Module | Charges from each spawn; once ready, press X and it stays on for the rest of that life. Melee x2, 35% less damage taken, reach +1.5 m, and the chainsaw keeps hitting while a swing is out. | charge 60 s |
| C Boiling Burst | 10 s: melee damage and damage resistance ramp up to +80%, swings hit everything in a wide cone. At 9 s she loses 25% of her health (never below 1) and a blast around her hits everything, fliers included. | cooldown 70 s, blast 8 m, 800 |
| Z: Blaze's chainsaw | Toggles her chainsaw (her own copy of the CQC-9 Defoliation Tool) into her hands; Z again puts it away and gives her sidearm back. Only Z gives it. Unlimited fuel. Her swing clips play on it. | see below |
| Body | Arknights rules: no T-Doll Hellbomb; health as the other Arknights kits. | |

### Z: her chainsaw

| Part | Effect | Start values |
|---|---|---|
| Stats | Its own row (a copy, so the CQC-9 everyone else carries is untouched): more damage and armour penetration than the CQC-9. | damage x1.5, AP +1 over the CQC-9 |
| Ramp-up | Heat builds while she keeps hitting: each second of sawing adds heat; at full heat damage and swing speed are at their top. Heat drains after she stops hitting. | from 60% to 150% damage and +30% swing speed over 4 s; drains after 2 s without a hit, empty in 3 s |
| Look | The heat shows on the HUD as a bar under her skills (her accent colour), and on the chainsaw as its engine sound pitching up. | |
| With the other skills | Power Strike, X and C all apply on top of the heat. The grab works with any melee, but the execution clip is made for her chainsaw. | |

Melee is where her damage is: the skills raise melee only. Her chainsaw copy is the weapon the swings and the grab are
made for; no weapon is forbidden.

## Building blocks

| Part | From |
|---|---|
| Dodge (slide, i-frames, perfect dodge, counter window) | Dodge Probe 0.3.2, mode 3 (played: works) |
| Melee in hand | Voymastina's melee detection (`kitbase/kb_wield.h`) |
| Wider arc, reach, keeps hitting, grab catch | Copied hit volumes (`docs/research/melee.md`; Hitbox Probe played: hits without a melee press): `MeleeHitVolumeStart` / `Stop` with a bigger size or a repeat interval |
| Every third hit, melee buffs, damage taken | `kitbase/kb_hits.h`, `kitbase/kb_damage.h` |
| Health floor (Defibrillation) | The hit hook on her (as Texas's parry cancels hits) |
| Stagger | apply_status (Stun Small) |
| Boiling Burst blast | spawn_explosion registered as hers (Alva) |
| Her chainsaw copy and its swings | A copy of the CQC-9 Defoliation Tool (`Melee_Chainsaw_Greatsword`) with its own animation IDs, so other players' chainsaws keep the game's swings |
| Z toggle into her hands, kept out of the armory | Mostima's wand (Z only, sidearm back on the second press) |
| Ramp-up swing speed | Ascalon's: the ability record's speed together with the state machine's `attack_speed` (played: works) |
| Grab clip | Yui's animation, saved over a slot with HD2SDK (as the Hoshino shield fold) |

## Her swings (Swing Probe 0.3.0, played 2026-12-12: works)

The CQC-9's two swings are its own moves in the Helldiver's state machine: each swing sends a pair of events, the two
swings alternating. One plays the swing on the upper body (layer 9, mask 40), the other the step under it (layers 0, 1).

| Swing | Upper-body clip | States (layer 9) |
|---|---|---|
| A | `0xCB9A5AD7E030B0A4` (14671138619338567844) | 226, 230 |
| B | `0x952AADD5222D97C4` (10748594591586162628) | 228, 232 |

The kit points those four states' clip ids at Yui's clips in the loaded state machine while her chainsaw is in her
hands, and back when it is put away: other players' chainsaws keep the game's swings. Yui's clips go in under new ids
(HD2SDK Duplicate Entry). The probe finds the machine by a memory scan that takes about 80 s; the kit needs a faster
way to find it.

## Open

| Question | Notes |
|---|---|
| Holding the grabbed enemy | Attaching an enemy to her left hand (`attach_hand_l`) for the clip: move it each frame to the hand, or freeze it there (W's time-freeze trick) while it is sawn. |
| Upper-body swings | Whether the chainsaw's swing clips are upper-body only (she can swing while running). The retarget script has `UPPER_BODY_ONLY` for that. |
| Engine sound pitch | Whether the chainsaw's engine sound can be pitched by heat, or only swapped (the Weapon Sound Probe swapped a bank's media). |

## 0.1.0: what is in and what is not yet

| Part | 0.1.0 |
|---|---|
| Z: her chainsaw | An entity copy of the CQC-9 (`yui/blaze/chainsaw`, own records, no armory entry) put in her support slot, her support weapon respawned on the second press (Mostima's wand). Fuel kept full. Damage x1.5 and +1 penetration on her melee hits while it is held (the hit's penetration raised in the hit calculation, Ascalon's way). |
| Heat | Builds while her saw lands hits (full in 4 s), 60% to 150% damage; swing speed up to +30% through `attack_speed` and the swing's ability record (only while it runs at 1.0: the chainsaw's bite sets its own). |
| Her swing | `swing_swap.h`: the Swing Probe 0.7.8 swap, on while her chainsaw is held. Her clip ships in `data/` (swing A on both swings until swing B is made). |
| Dodge, counter | The Dodge Probe's slide and i-frames; a perfect dodge opens the window; the next swing grabs (the Grab Probe's hold: placed at her left hand and frozen, a Saber-copy hit volume of hers on). |
| Power Strike | Every third swing (melee_generic on her), not every third hit: the chainsaw's hits come many a second. |
| X, C, Defibrillation | As the table above. C's blast: a copy of the Frag's at 8 m dealing 800, spared on her by the kit base's own-blast rule. |
| Not yet | Centurion's wider arc and X's reach (the chainsaw's own hit volume template is not found yet); Harsh Training (no hook on status durations); the HUD (heat bar, cooldowns): the kit exports `blaze_hud_state` for it. |
