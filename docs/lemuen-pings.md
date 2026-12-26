# Lemuen: pings, one mark per enemy, and enemies she missed (0.1.21, test)

Not released. Played alone on 2026-12-25: a trooper pinged, pinged again and pinged a third time (marked, unmarked,
marked, and still marked after the marker faded), and a War Strider with both its guns as one mark. Squad pings, tanks and
Factory Striders are not played yet. The marker ring is in [research/minimap.md](research/minimap.md).

## What changed for the player

- **Ping to mark.** An enemy you ping with the game's own ping key is marked at once, in either camera.
- **Ping it again to unmark**, while your ping still shows (`ping_again` 1). For `mark_rewatch` s neither watching nor
  the crosshair marks it again; a new ping does. A ping after the marker has gone (8 s) keeps the mark.
- **Squad spotting.** A squadmate's ping marks the enemy for her too, whether or not they have the mod. If they take the
  ping back, the mark goes only when nothing of yours stands on it.
- **Your pings come first.** Past `mark_max` the oldest mark no one pinged gives way first, and watching never takes a
  pinged enemy's place.
- New settings: `ping_mark`, `ping_friends`, `ping_again` (0 never, 1, 2 any second ping), `mark_auto` (0: only pings mark).

## Why one enemy got two marks

The game makes what a big enemy carries an enemy of its own. From the entity tables of build 25480438 (Mount records):

| Enemy | Carries, each with its own health |
|---|---|
| Tanks (4,000) | turret 2,100, a gun 300 |
| Factory Strider (10,000) | cannon 900, chin guns 300 |
| War Strider (3,500) | two guns, 500 each |
| Shield Devastators (750) | shield or pack, 750 to 800 |
| An Overseer, an Ardent | shield 1,500 |
| Scout Strider (500) | gun 350, a part 300; its pilot rides in a seat |

0.1.20 grouped only enemies of different kinds that stood within 2.5 m, spawned within four entity numbers, and only at
the moment of marking. A turret or cannon farther off, a part read later, and a group that came apart by 6 m each got a
mark of their own.

Now a part's mark goes to the enemy whose Mount record carries it (up to three carriers up, within 15 m), and a hit on
the part gets the mark's damage. A rider joins what has seats (within 2.5 m). Marks that turn out to be on one enemy
are merged every half second.

The 2.5 m rule also took an unrelated enemy beside a marked one for its part, so that one could not be marked. Only
seats group by distance now.

The Mount record is read directly: `get_live` answers 0 for fields wider than four bytes, so before this fix nothing was
ever found to be part of anything (Honesta Missio's whole-enemy lock of 0.1.18 included).

## Why some enemies were not recognised

- **Fixes that never reached a release.** Branch `lemuen-tank-lock` (0.1.12 to 0.1.19, 2026-11-16 to 19) was never merged;
  the released 0.1.20 comes from 0.1.11 with a newer kit base. All of it is in 0.1.21:
  - a kind whose records are not found by its resource is known by its own health;
  - a pickup, clutter or an enemy's gear no longer stops the crosshair ray;
  - her frame is cheaper, and timed in the log.
- **A full table.** 0.1.20 kept armour and turret answers for 128 kinds; past that every new kind read as unarmoured.
- **The neighbour rule** above.
- **A ping says so.** A pinged enemy she did not know becomes one of her foes.

The port also brings Honesta Missio `s2_assist` (0.75 degrees) and `hull_health` (600), new to anyone on 0.1.20.
`hull_health` things are not marked by the crosshair.

## Co-op

Nothing is sent: the game gives every machine every ping. Each Lemuen marks on her own machine and raises the hits her
own player deals there, as before. So two Lemuens can hold different marks. Memento Mori's shells still go through the
host (kb_act.h).

## How a ping's end is read (src/pings.h)

A marker that ends always shows as age = life. The age it had the frame before tells a ping that ran out; a new ping of
the same player in the same frame tells one pushed out by the limit; the enemy's health tells a death. What is left is a
ping taken away. Pinging what a squadmate has pinged adds no marker, only an answer bit in the first one's flags
(`+0x1C`: `1 << slot` and `1 << (slot + 4)`).

Test: `mods/lemuen/test/marks_test.c` runs the shipped headers on a made-up game and ring.
