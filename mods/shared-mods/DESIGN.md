# Shared Mods: design

Status: agreed with Yui on 2026-12-21; first build (0.4.0) in progress. Kit mods (each kit's own four slots) are not
changed by this design.

## The idea

Warframe-style mods for the Helldiver, but without Warframe's "same build on every gun". A meta will always exist; what
this design avoids is a mod that is right for every weapon.

- **Four slots, shared by everything.** One Helldiver loadout has four slots. Diver mods, weapon mods, throwable mods,
  companion and utility mods all compete for them. Two gun mods and two Diver mods is a different Helldiver from four gun
  mods.
- **Every mod has one type, and works only on that type.** A Rifle damage mod does nothing for a shotgun. A mod whose
  type is not in the loadout is shown as inactive.
- **No mod stacks with itself.** One copy of a mod per loadout; more copies rank it up instead.
- **Capacity** (rarity and rank cost) stays as it is.

## The types

Weapons are typed by the armoury's own categories, with five of our own for weapons the armoury types badly:

| Type | What it covers |
|---|---|
| Diver | The Helldiver: health, armour, stims, stamina, the dive |
| Assault Rifle, Marksman Rifle, Submachine Gun, Shotgun, Explosive, Energy-Based, Special | Primaries, by the armoury's types (lasers and sprays go to Beam and Spray) |
| Pistol, Melee | Secondaries and melee weapons (melee support weapons too) |
| Throwable | Grenades, knives and the like |
| Support Gun | Support weapons that fire projectiles with no explosion: Stalwart, MG-43, HMG, Anti-Materiel Rifle, Railgun, HMG emplacement |
| Launcher | Support weapons with an explosive component: EAT, Recoilless, Spear, Commando, Grenade Launcher, Airburst, Autocannon, Quasar |
| Beam | Beam weapons from any slot: Scythe, Sickle, Dagger, Laser Cannon |
| Spray | Weapons with no projectile that hurt by script, from any slot: Flamethrower, Arc Thrower, Sterilizer, Torcher |
| Companion | Guard dogs |
| Utility | Every other backpack: jump pack, shield packs, supply pack |
| Ability | Kit skills (the kits' own loadouts, unchanged) |

Weapons are typed by a table in the mod (by their entity), and a player can retype any weapon in shared-mods.ini
(`category.<entity> = shotgun`) when the table is wrong or a mod adds a weapon.

## The mods

Warframe's core mods, translated per type (augments left out). The first build has one or two placeholders per type;
the real list is 3 to 5 per type.

- **Diver:** max health (Vitality), armour (Steel Fiber), damage resistance that builds against the same kind of hit
  (Adaptation), dive invulnerability (Rolling Guard), stims (+1 stim, stronger stims).
- **Ability** (kit skills, or stratagems for a plain Helldiver): strength (Intensify), duration (Continuity), range
  (Stretch), cooldown (Streamline), a bigger skill battery (Flow).
- **Guns** (each gun type its own): damage (Serration), an extra projectile chance (Split Chamber), damage with more
  recoil (Heavy Caliber), weak-spot damage (Point Strike: HD2 has weak spots, not crits), elemental damage turned into
  fire, arc or gas (Hellfire, Stormbringer, Infected Clip), fire rate, reload, magazine, and +1 armour penetration as a
  rare mod (one AP tier changes what a gun can kill, so it is worth more than any Warframe mod).
- **Melee:** damage (Pressure Point), a combo that builds weak-spot damage (Blood Rush), more damage per status on the
  target (Condition Overload), faster swings after a kill (Berserker Fury), bleed (Weeping Wounds).
- **Throwable:** +1 or +2 carried, a bigger blast or a longer cloud, a shorter or longer fuse, a longer throw, a grenade
  back on a kill, cluster bomblets, longer status effects.
- **Companion and Utility:** to be designed.

## The shop

On the ship, a copy of any mod can be bought with the player's own currencies. Drops stay the main way to rank up: rank
5 takes 16 copies.

| Rarity | A copy | All 16 |
|---|---|---|
| Common | 3,000 requisition | 48,000 |
| Uncommon | 7,000 requisition | 112,000 |
| Rare | 13,000 requisition and 100 common samples | 208,000 and 1,600 samples |

The prices follow the game's weapon attachments (3,000 to 25,000). Rare samples should join the rare price once HellForge
has its own spend call: today's way (`kb_wallet.h`) reaches requisition and common samples only.

A price is paid in parts of at most 5,000 requisition. Each part is saved, so a purchase cut short goes on where it
stopped.

## Given mods

Some mods are rewards: one copy, no ranks, never dropped and not sold. Another mod gives one by writing its key to
`shared-mods-grants.txt` beside the save; Shared Mods takes it within a second.

| Mod | From | What it does |
|---|---|---|
| Lock & Load (Diver, cost 6) | Beating Hina | An emptied magazine reloads at once and her shots deal 21% more for 16 s, once every 60 s for each gun |

With the playable Hina picked it rests, since she has it already.

## How the effects are applied

- **Per hit** (works in co-op as it is: only this machine's hits change): damage, armour penetration, status. A hit's
  dealer is looked up (its entity, then its type); only a hit of this player's, by a weapon of the mod's type, is
  changed.
- **Per weapon stat** (fire rate, magazine, reload, recoil): these live in records every copy of a weapon shares, so
  changing them would change a teammate's gun of the same kind too. They need a per-player way first (to research);
  until then they are not built.
- **Co-op:** each player's mods affect only their own gear. Damage is decided where the hit is processed, so the host
  needs every player's per-hit mods: a sync of the loadout to the host is to be designed before the per-hit mods are
  right for clients.

## Open

- Drops lean toward the types in the loadout, or not.
- Kit weapons (Mostima's wand, Blaze's chainsaw, Lappland's swords): their own type, Ability, or the armoury type they
  copy.
- Ability for a plain Helldiver (stratagems): in the four shared slots, or not.
