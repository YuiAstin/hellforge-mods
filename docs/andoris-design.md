# Andoris: a Bulwark with her stick bugs (design)

Andoris is the Assault Rifle Doll of Girls' Frontline 2: Exilium, a Bulwark: she takes the hits, mends herself and
her side, and sets enemies up for Electric damage. Her stick bugs, the Self-Patrolling Turrets, stand with her. This
is her design. Built so far, on branch `andoris-kit`: `mods/andoris` 0.1.0 (2026-11-29): Simplified Decision (Z),
Electrocharge and its spread, Delayed Response (Self-Repair, Dullness, taking damage heals) and the T-Doll body; **Z
played** (9 Electric shots, each with its arc and Electrocharge). 0.2.0: Tender Offensive (X), her stick
bugs, with Momentum Support and Negative Charge; **played** (2026-11-29, a 34-minute mission): 31 stick bugs made (600
health each), 22 destroyed, 957 enemies drawn off her, 156 of their hits on friends cancelled, 11 Momentum Support
strikes (up to 3 bugs, +300%); Negative Charge's arcs never came (it needs a second Electric shot on the same enemy
within 10 s). Yui played it at 9999 health (a test edit), so its 35843 health healed and no Self-Repair fit that; its heals now count only what she is missing. 0.2.1: Negative Charge's arcs on any of her hits; stick bugs immune to Helldivers. 0.3.0 (untested): Reinforced Program (C) and the passive's Negative Charge heal: the whole kit. 0.3.3: her arcs are the GL-52 De-Escalator's burst (they jump on; the G-31's blast did not). 0.3.4: the stick bugs' own hits give Negative Charge (Yui), so her arcs find charged enemies to jump to. Source for her GFL2 kit: https://www.prydwen.gg/gfl-exilium/characters/andoris
(the site's own unofficial translation of the CN kit, at V6).

In game her turrets are called **mobile turrets** (Yui, 2026-12-07); "stick bug" stays only in these notes and in
resource names (`yui/andoris/stick_bug`, `stick_bug_unit`, the `stickbug-test` pack).

Decided (Yui, 2026-11-26):

- Andoris over Mostima as the next kit.
- **Her turrets become companions that take hits.** In GFL2 they add little to damage and are there to soak shots;
  here a stick bug walks with her, draws fire and takes it. The body under it is the game's SEAF trooper, which
  HELLBOT Companion (nicerjd, Nexus 19043) shows can be a companion in HellForge (method only; none of its code or
  assets); the Escort Probe (branch `escort-probe`) tests ours.
- **Yui models and animates the stick bugs himself**, as a first model. Its block-out is
  `tools/blender/andoris_stickbug.py` (below).
- **Her stick bugs walk**, as they do in GFL2 (the source's "can't move" is the grid rule, not how they look).
- **Her rifle stays Physical.** Only what the kit says is Electric is Electric: Simplified Decision's shot, the stick
  bugs' bolts and the chain of Negative Charge.
- As every GFL2 kit: three skills on keys, the T-Doll package (stamina run to 0 sets off a Hellbomb on her; more health
  and stamina), solo or host. The Confectance Index isn't ported (Leva's rule): what GFL2 pays in Confectance, a
  cooldown pays here.

## Progress (parked 2026-11-30)

Branch `andoris-kit`; `mods/andoris` 0.4.1 installed on Yui's PC. Not released.

**Played and working**
- Z Simplified Decision: the Electric shot (+110%, x2.1 kept), its arc (the GL-52 burst, explosion 41, jumping on to the
  enemies near), Electrocharge and its spread.
- X Tender Offensive: stick bugs (SEAF trooper copies, 600 health, armour 4, 3 at most), following, drawing the fire on
  her (the taunt), their hits on friends cancelled, Helldivers' hits on them cancelled, Dullness on them, the cooldown
  refund; Momentum Support; Negative Charge from their hits, and her hits on a charged enemy arcing to the others.
- C Reinforced Program: the heal, fire and bleeding shed, Reinforced Posture, Positive Charge (heals her and the stick
  bugs, +damage, walk/jog/sprint x1.15 at once).
- Passive: Self-Repair (played at normal health), Dullness, hurt heal, the Negative Charge heal.

**Built, not yet played**
- 0.3.5: a stick bug more than 15 m behind her is put beside her (bug_catchup).
- 0.4.1: the speed probe. Found: the trooper has no Avatar record; its speed is AiEnemyComponentData (patrol 3.00, the
  combat speeds read 0) and LocomotionComponentData (acceleration 7, deceleration 20). Next: own copies of both on the
  stick bug, speed matched to hers (combat min/max to read first), the catch-up kept as a backstop.
- Sprint under Positive Charge read unchanged in the last log (her own sprint edit wins); walk and jog work.

**The stick bug model** (see "The stick bug model" above for what it took)
- The block-out is in game on the SEAF skeleton through an HD2SDK patch; every part shows and moves with the trooper's
  animations. The test pack `HellForge\mods\stickbug-test` (over the trooper's unit, so **every SEAF is a stick bug**)
  is still installed: turn it off for normal SEAF.
- Next: the gun on `head` (or `neck`) instead of `chest` (steadier, points where the SEAF looks: Yui's idea, to test);
  the unit under its own id (`0x4023FEAC01C93D06`) so real SEAF keep theirs, and `bug_model` on; the trooper's rifle;
  Yui's final model with its own HD2 material and texture atlas; a walk cycle (and maybe an idle) on the SEAF skeleton,
  baked from an IK rig, in the stick bug's own copy of the animation set. Yui wants no more animation than that.
- HellForge 0.5's own data spec refuses a mesh on the trooper's unit (character units not supported yet): the HD2SDK
  patch is the route.

**Before release**
- Her skill icons and mod icon (Yui's art); precheck fails on them until then.
- Ship order to decide: release with the trooper's look and add the model later, or wait for the model.

**Tools on the PC**: `Z:\HD2HF\blender\` (andoris_stickbug.py, stickbug_to_seaf.py, exports),
`Z:\HD2HF\claude-tools\` (hd2_game_data.py, seafunit.py: finds a resource's bundle in HellForge's game copy).

## Her kit in GFL2

| Skill | In GFL2 (at V6) |
|---|---|
| Test Fire Practice (basic) | A rifle shot, 80% of her attack |
| Tender Offensive | A Self-Patrolling Turret on an empty tile (range 6). 3 at most; a 4th takes the oldest away. Each destroyed turret: +1 Confectance. **Momentum Support:** when an enemy in a turret's range is about to take a targeted Electric hit from an ally, the turret strikes it too (100% of her attack, Electric) and applies Negative Charge. +10% to an ally's Electric hit per turret out |
| Simplified Decision | An Electric shot, 110% of her attack, applies Electrocharge (2 turns): the attacker heals 20% of what she deals to it. At turn end it spreads to the enemies within 3 tiles; Electrocharged enemies take +15% from Electric hits |
| Reinforced Program (ultimate) | She restores her Stability, heals 20%, sheds her debuffs and takes Reinforced Posture (20% less damage, 2 rounds). Every friendly humanoid gets Cover and Positive Charge; with Positive Charge they move further and deal 20% more |
| Delayed Response (passive) | **Self-Repair:** once, armed after 3 turns: fatal damage leaves her at 60% health instead. Taking damage heals her 5% and stacks Dullness on her and her turrets (+10% defence a stack, 8 at most). Attacking a Negative-Charged enemy heals her 20%. She shares 45% of the damage a Positive-Charged ally takes |
| Turret | 50% of her health and attack, 100% of her defence. Can't move. Can apply Negative Charge |

The charges: **Negative Charge** on an enemy: when any Negative-Charged enemy is struck by a targeted Electric hit,
every Negative-Charged enemy takes 30% of that hit. **Positive Charge** on an ally: it heals at turn end (more with
another charged ally near) and deals +35% Electric damage to Negative-Charged enemies.

## Her kit in Helldivers terms

All numbers are first defaults, each a setting on her options page (F9). GFL2's turns are read as 5 s. Default keys
Z, X, C.

### Delayed Response (passive)

- **Self-Repair:** once a mission (again after each reinforce), armed 30 s after she lands: a hit that would kill her
  is cancelled and she is set to 60% health, her bleeding and fire put out. A shield flash and a sound on the HUD.
- **Dullness:** each hit she takes gives a stack, 8 at most, each 3% less damage taken (24% at 8), one stack lost every
  2 s without being hit. Her stick bugs stack it the same way.
- **Taking damage heals:** 5% of her health back after a hit, at most once a second (a cap, so a flamethrower doesn't
  turn it into immunity).
- **Striking a Negative-Charged enemy** with any hit of hers heals her 20%, at most once every 3 s.
- **Shared damage** (co-op): 45% of the damage a Positive-Charged Helldiver takes comes off them and onto her. Later:
  only in co-op, and her own copy of the hit runs through her own reductions.

### Z: Simplified Decision

Her next shot, from any weapon, is an Electric shot: **+110%** of its damage (x2.1; Yui kept it after play, 2026-11-29), an arc on the hit (Leva's), and
**Electrocharge** on the enemy for 10 s: what she deals to it heals her by 20%, it takes 15% more from her Electric
hits, and every 5 s it spreads to the enemies within 3 m. Cooldown 6 s.

It is also the trigger for her stick bugs (Momentum Support, below).

### X: Tender Offensive

A stick bug: one more of her companions, placed where she aims (6 m at most) or beside her, then walking with her.
3 at most; a 4th takes the oldest away.

- **Takes hits:** 600 health and armour 4, a sentry's (Yui: GFL2's "half her health" is a turn-based number, about
  62 here; and they are made of metal), plus her Dullness and her damage reduction. Enemies are drawn to it. Its own
  copy of the SEAF trooper (add_entity) carries the numbers, so the game's troopers keep theirs (kit base principle 6).
- **A weak gun of its own** (it soaks; it doesn't carry fights).
- **Momentum Support:** when her Simplified Decision lands, every stick bug within 25 m of that enemy strikes it with
  an Electric bolt (an arc from its muzzle, 100% of her shot's damage) and puts **Negative Charge** on it for 10 s.
- **Negative Charge:** when a Negative-Charged enemy takes one of her Electric hits, every Negative-Charged enemy takes
  30% of it (a chain arc to each, Leva's). Reapplied, it stays.
- **Destroyed:** the cooldown of Tender Offensive is cut by 10 s (GFL2's +1 Confectance).
- Cooldown 20 s; a call during the cooldown says how long is left.
- As built (0.2.0): HellForge has no call that deals damage, so Momentum Support adds its 100% to her Electric shot itself
  (one share per stick bug within 25 m) with one arc on the enemy, and Negative Charge's 30% is an arc (the G-31's) on
  each other Negative-Charged enemy. Drawing fire is the Escort Probe's taunt, every 3 s, on the enemies targeting her
  within 40 m of a stick bug. Its weak gun is the trooper's own rifle.
- 0.2.1 (Yui, 2026-11-29): Negative Charge's arcs come on **any** of her hits on a Negative-Charged enemy (at most once
  a second), and the stick bugs take **no damage from Helldivers** (their shots and grenades, her arcs beside them).

### C: Reinforced Program (ultimate)

- She heals 20% and sheds her bleeding and fire; **Reinforced Posture** for 10 s: 20% less damage, 35% less from an
  Electrocharged attacker. Her stick bugs take the same.
- **Positive Charge** for 15 s on her, every Helldiver within 30 m, the SEAF near her and her stick bugs: they heal
  4% a second (5% with another charged one within 3 m), move faster and deal 20% more; their hits on a
  Negative-Charged enemy deal 35% more.
- Cooldown 60 s.
- As built (0.3.0): HellForge can't take a status off, so shedding fire and bleeding cancels her damage-over-time and
  bleeding-out hits for 2 s and heals her limbs. "Move faster" is the Helldiver's walk, jog and sprint (a shared record:
  every Helldiver's, while hers lasts; untested whether it takes at once). Others' heals are written into their health
  records, up to their kind's maximum. Shared damage (co-op) is still to come.

### T-Doll package

As every GFL2 kit: more health and stamina; stamina run to 0 sets off a Hellbomb on her (on/off on the options page).

## What the kit reuses

| Part | From |
|---|---|
| Damage before it lands (reduction, cancel, a fatal hit) | Voymastina (Mastiff's Pledge, Drop-in), Faelynn (Last Bark), Koleda (Sinveiler). Four copies today; Andoris is the reason to lift the one damage dispatcher into the kit base |
| Electric arcs, chains | Leva |
| Marks on enemies, with HUD signs | W (D12, the stun sign) |
| Healing | HellForge's heal action |
| Spawning a unit, taking it away, a cap with the oldest replaced | the kit base's `kb_spawn.h` (W's mines) |
| Leading a unit (its destination) | the kit base's `kb_world.h` setter (the pose hold, Lost Contact) |
| Allies (who gets Positive Charge) | `kb_friends.h` |
| Options page, HUD, keys | every kit |

## New

1. **Her companions.** The Escort Probe (branch `escort-probe`), the game's SEAF trooper as a companion.
   - Played: it spawns as a soldier, **fights** (0.2.1: its combat filled the log before any order) and **follows**,
     also on the comm wheel's orders (0.2.2). 0.4.0 made the stick bug its own trooper copy (600 health, armour 4).
   - **SEAF can hurt the player** (Yui). The kit cancels any hit dealt by one of her stick bugs that lands on her,
     before it lands (`kb_guard.h`'s cancel, the hit's dealer or owner one of her bugs' network ids).
   - **Played (Escort Probe 0.10.3, 2026-11-29): the guard works.** Its bullets (4 hits, 61 to 64 damage) and HE
     grenades (3 hits, 45, 58 and 250) landed on her and every one was cancelled before it landed; its 127 hits on
     enemies went through. A stick bug's hit is known by the hit's dealer or owner network id turned into its entity
     (HellForge's entity_of_network): the spawn event gives the id asked for (0x7FFF, "no one"), which environmental
     damage (a fire tornado) also carries, so it must never be matched.
2. **Her stick bug model on that unit.** How a custom model reaches the game through HellForge (archive, materials,
   the unit it replaces) isn't known yet: tried with a plain cube before the real model.
3. **Drawing fire to a stick bug.** First whether enemies shoot SEAF by themselves (they do in the game). If not
   enough, a taunt (Yui: Lost Contact's research shows the enemies' lists): Lost Contact takes the player *out* of an
   enemy's perception lists and clears its target; the taunt does the reverse: an entry for the stick bug in the
   enemy's perceiver's list, and the enemy's behaviour target set to it (`docs/research/ai-modding.md`: the route is
   unproven, the next perception refresh may drop it). Escort Probe 0.10.0's End key tries it on every enemy targeting
   her and logs for 10 s whether they keep the stick bug.
   **Played (0.10.0, 2026-11-29): the taunt holds.** Before it, 53 to 54 enemies had her and 0 or 1 the stick bug; one
   press switched all 53 (its entry added to 9 perceivers' lists, 23 had it already), and 10 s later 45 still had the
   stick bug, 40 and more until it died. It took 20 hits (651 damage, 600 health and armour 4) in 50 s. Its own hits
   on others were not seen (its network id was never learned: fixed in 0.10.1).

## The stick bug model

Yui's description, revised from a reference image (2026-11-29): a four-legged turret. The gun is the spine: one long
angular body lying level (a barrel shroud forward, a stock behind) on a hub under its middle; four stick legs out of
the hub's corners, each a short upper segment rising to a high knee and a long thin lower one down to a pointed foot.
Dark gunmetal, near-black legs, blue lights on the gun's flanks and the hub. (The first block-out, a spine between two
ball joints with a leg pair on each, is in the history.)

`tools/blender/andoris_stickbug.py` builds the block-out in Blender 4.x/5.x (Scripting tab, Run Script): one rigidly
weighted mesh and its 16-bone rig: root, hub, gun (turns on the hub's post to aim), a `muzzle` bone (where her bolts
start), 8 leg segments and an IK target on the ground for each leg, so the feet stay planted while the body moves. Its
sizes are numbers at its top; it replaces its own objects when run again. Tested in Blender 5.3 (the hub lowered 10
cm, the feet held).

**In game (2026-11-29, a test pack over the SEAF trooper's unit, HD2SDK CE 3.12 in Blender 4.0):** the block-out,
weighted to the trooper's bones (gun `chest`, hub `hips`, legs `l/r_shoulder`, `l/r_elbow`, `l/r_thigh`, `l/r_knee`),
copied onto the trooper body's place (Copy/Paste HD2 Properties from `8500519467319350019_lod0`: MeshInfoIndex 17,
BoneInfoIndex 0; the SDK writes it into all 18 of the unit's meshes) and saved into a `9ba626afa44a3aa3` patch, **shows
and moves with the trooper's animations**. Learned on the way: one material slot only (the SDK made one section per
slot and only the first drew); the object's own transform must be applied (the SDK saves the raw mesh); the leg rods
were invisible while their UVs sampled the trooper texture's cut-out areas (all UVs on one solid spot showed them):
the real model needs its own HD2 material and texture atlas. The pack holds the unit and its state machine under
their own id (`0x4023FEAC01C93D06`, yui/andoris/stick_bug_unit) and the skeleton (bones) under `0x6D4BFBB2C96653B0`
(the id of the name yui/andoris/stick_bug_material, though it holds bones, not a material). The ids are rewritten in
the patch's index and the unit's two references, so SEAF troopers keep their own model. Andoris's copy names that unit
with `bug_model 1`. Still to do: the trooper's rifle, and its own animations
([research/animation-system.md](research/animation-system.md), route A).

Animations, easiest first: aim (the gun), fire (the gun's kick), idle (the hub's bob, legs by IK), deploy (the
legs unfolding).

## Open

- The numbers: all first defaults, for play tests.
- Shared damage: co-op only; left for later.
