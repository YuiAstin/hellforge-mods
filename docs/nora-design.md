# Nora (Strinova): design

Her source kit (the CN wiki, 2026-12-29) and what it became. Decided with Yui on 2026-12-29: the passive is a real jump; flying the
spirit by hand (her Awakening 3) comes later; Shadow Hunt goes up to 8, since 5 was only the size of an enemy team.

| Strinova | Here |
|---|---|
| Active: a spirit that flies straight on and bounces off walls and terrain "like air hockey", and spits small fire (Yui, who plays her) | **Spirit Pursuit (Z)**: 40 s; a puck on a table: chest height over gentle ground, off walls, columns and ground steeper than some 45 degrees, and off 60 m from her. A small fireball (150, 2.5 m) every 2 s at the nearest enemy within 20 m. Z again turns it to where she aims |
| Tactical: makes the spirit throw a big fireball that leaves a sphere of harm | **Piercing Hex (X)**: from the spirit to what she aims at, through walls; without a spirit she throws it herself (our choice). A burst of 300 over 6 m, then 60 twice a second for 6 s and a slow; X again bursts it early |
| Ultimate: one decoy per enemy within 50 m, 15 s, that dashes at 6 m and bursts over 5 m; 4 s of limited perception; with nobody near, 9.5 s in which they come as enemies do | **Shadow Hunt (C)**: up to 8 on the heaviest enemies. What a burst reaches loses track of every Helldiver for 4 s |
| Passive: a third jump, about 2 m, on a charge (16.66 % a second) | **Void Step (Space)**: three jumps, the third on a charge of 6 s |
| Yuhui, her submachine gun | A copy of the SMG-37 Defender in the armory, with the Defender's model for now |

Damage is new (hers is for players with 130 health); hex and sphere have penetration 4, hunt 500 with 3.

## How

- **Jump** (`src/jump.h`): SetVelocity, then the airborne flag, as the game's own launch; the flag cleared at touchdown, then `land`, and
  0.05 s later stand + idle, walk, jog or sprint by her speed (what ends Lappland's dash), so the legs do not stay in the jump.
  On Space, a ledge within 1.4 m ahead is left to the game's vault.
- **Spirits** (`src/wisps.h`): no entities. The caster's machine flies them, the others are told once and fly a picture. Drawn on cards by
  this mod's shaders.
- **The bounce** (`src/skills.h`, `FlyRay`): the raycast's hits hold the face's direction at +12 (place +0, distance +24). It passes leaves,
  bodies, enemies, Helldivers and SEAF. The caster tells the others at each bounce and once a second.
- **The sphere's ticks** are an explosion row of this mod's own with its particles (+0x38) taken out.
- **Losing track** (`src/skills.h`, `Daze`): each frame the enemy's target and what it senses of a Helldiver are taken out of its own records
  (kb_stealth.h's layout). On the host only.
- **Friends** are spared by place: a blast hit on a Helldiver or friend near one of her blasts within a second is cancelled, on every
  machine with the mod, whatever kit is picked there.

- **Yuhui** needs a unit of its own name: `add_weapon` refuses a weapon without one, so hellforge-data.json copies the Defender's.
- **The shaders** see the scene before haze and smoke are drawn, where a storm's sky glares: `Show` (nora_math.hlsli) leaves out pixels the
  effect hardly touches and holds the sky down in the rest.

## Checked in game (2026-12-29, alone, Automatons)

Jumps one to three with their landings, all three skills with their blasts, the hunt's eight spirits, Yuhui's record and numbers. Not checked:
co-op, Yuhui in the hands, bugs and Illuminate.

0.2.4 (2026-12-30; Yui: "the hip might need retargeting its off to about 30 degree or 40 on the right"): the rifle stance turns the hips 38 degrees to
the right, and 0.2.3 hung the jump's legs on them. The jump's clip now has hips and spine too (mask 16): hips within 12 degrees of her view in the air,
through all three jumps; shoulders 7 to 28. The clips' own end event is taken out while she is in the air, so a long fall keeps the pose until the landing.

0.2.3 (2026-12-30; Yui: the run's hip sway still showed in her jumps): the idle event goes out with the jump, so layer 0 stands under the legs' pose.
Measured with the bridge's `run sway` in running jumps, all sideways movement in the air: hips 8 cm before, 2 after; a shoulder 17 before, 4 after. She
runs on after the landing with the same strides as without a jump.

0.2.2 (2026-12-30; Yui: she sometimes walked on the spot after a jump): the legs' event at the landing goes by the keys held, not her speed alone, and
for a second after it is put right when it does not fit how she moves. Checked: keys let go in the air at 1.7 to 3 m/s, and held through.

0.2.1 (2026-12-30; Yui: her head was locked looking down after a jump, "only the leg pose is enough"): the jump events also put layer 8 (chest,
right arm, head) into a state that only the game's own landings leave. While she is in the air layer 1's jump states have mask 68 (the legs) and
that state mask 51 (nothing); `0x1E84C4C3` and `jump_done` end both when she lands. Checked alone: standing, double and running jumps.

0.2.0 (2026-12-29, alone, in the Gehenna dungeon): bounces off walls and columns at the right angles, passes SEAF, spits, throws the fireball from
where it is, the sphere's 12 ticks. Not checked: hills, sound, co-op.

## Not done

- Flying the spirit by hand; the spirit cannot be shot down (it has 50 health in her game).
- A model for Yuhui, sounds, a portrait.
