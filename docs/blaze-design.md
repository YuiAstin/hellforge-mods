# Blaze (Arknights): kit design

Status: design. Research only so far: the Dodge Probe (`probes/dodge-probe`, branch `dodge-probe`, 0.3.2 untested),
melee hit volumes (`docs/research/melee.md`, branch `research-melee`; Hitbox Probe on `hitbox-probe`), and the first
swing clip (Meshy, retargeted with `Z:\HD2HF\blender\blaze\blaze_retarget.py`, not yet in game).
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
| Z | Free (Power Strike is passive). | |
| Body | Arknights rules: no T-Doll Hellbomb; health as the other Arknights kits. | |

Melee is where her damage is: the skills raise melee only. Her chainsaw copy is the weapon the swings and the grab are
made for; no weapon is forbidden.

## Building blocks

| Part | From |
|---|---|
| Dodge (slide, i-frames, perfect dodge, counter window) | Dodge Probe 0.3.2, mode 3 |
| Melee in hand | Voymastina's melee detection (`kitbase/kb_wield.h`) |
| Wider arc, reach, keeps hitting, grab catch | Copied hit volumes (`docs/research/melee.md`): `MeleeHitVolumeStart` / `Stop` with a bigger size or a repeat interval |
| Every third hit, melee buffs, damage taken | `kitbase/kb_hits.h`, `kitbase/kb_damage.h` |
| Health floor (Defibrillation) | The hit hook on her (as Texas's parry cancels hits) |
| Stagger | apply_status (Stun Small) |
| Boiling Burst blast | spawn_explosion registered as hers (Alva) |
| Her chainsaw copy and its swings | A copy of the CQC-9 Defoliation Tool (`Melee_Chainsaw_Greatsword`) with its own animation IDs, so other players' chainsaws keep the game's swings |
| Grab clip | Yui's animation, saved over a slot with HD2SDK (as the Hoshino shield fold) |

## Open

| Question | Notes |
|---|---|
| Her chainsaw copy's own swings | Saving over the chainsaw's clips changes every chainsaw. Her copy needs animation IDs of its own; how a weapon copy points at other clips is not researched yet. |
| Holding the grabbed enemy | Attaching an enemy to her left hand (`attach_hand_l`) for the clip: move it each frame to the hand, or freeze it there (W's time-freeze trick) while it is sawn. |
| Upper-body swings | Whether the chainsaw's swing clips are upper-body only (she can swing while running). The retarget script has `UPPER_BODY_ONLY` for that. |
| What Z does | Free for now. |
