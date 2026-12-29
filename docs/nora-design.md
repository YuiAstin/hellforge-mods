# Nora (Strinova): design

Her source kit (the CN wiki, 2026-12-29) and what it became. Decided with Yui on 2026-12-29: the passive is a real jump; flying the
spirit by hand (her Awakening 3) comes later; Shadow Hunt goes up to 8, since 5 was only the size of an enemy team.

| Strinova | Here |
|---|---|
| Active: a spirit (5 s, 25 s cooldown; 40 s when awakened) that shows enemies within 35 m and shoots within 15 m every 3 s, 4 m blasts | **Spirit Pursuit (Z)**: the 40 s one. Z again sends it elsewhere. The cooldown starts when it is gone |
| Tactical: a bolt through cover, 60 m at 30 m/s, 6 m burst with a slow, a second harder burst 2 s later | **Piercing Hex (X)**: the same; X again bursts it early |
| Ultimate: one decoy per enemy within 50 m, 15 s, that dashes at 6 m and bursts over 5 m; 4 s of limited perception; with nobody near, 9.5 s in which they come as enemies do | **Shadow Hunt (C)**: up to 8 on the heaviest enemies. What a burst reaches loses track of every Helldiver for 4 s |
| Passive: a third jump, about 2 m, on a charge (16.66 % a second) | **Void Step (Space)**: three jumps, the third on a charge of 6 s |
| Yuhui, her submachine gun | A copy of the SMG-37 Defender in the armory, with the Defender's model for now |

Damage is new (hers is for players with 130 health): spirit 150, hex 100 then 600 (penetration 4), hunt 500 (penetration 3).

## How

- **Jump** (`src/jump.h`): SetVelocity, then the airborne flag, as the game's own launch; the flag cleared at touchdown, then `land`, and
  0.05 s later stand + idle, walk, jog or sprint by her speed (what ends Lappland's dash), so the legs do not stay in the jump.
  On Space, a ledge within 1.4 m ahead is left to the game's vault.
- **Spirits** (`src/wisps.h`): no entities. The caster's machine flies them, the others are told once and fly a picture. Drawn on cards by
  this mod's shaders.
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

## Not done

- Flying the spirit by hand; the spirit cannot be shot down (it has 50 health in her game).
- A model for Yuhui, sounds, a portrait.
