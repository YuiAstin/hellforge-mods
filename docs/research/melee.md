# Melee hit volumes: how a swing finds what it hits

<!-- diataxis: reference -->

How Helldivers 2 (game build 25480438) turns a melee swing into hits, for the melee kits (Blaze first, Texas later).
Tags: [code] read from game.dll; [data] HellForge's mappings; [guess] inferred, needs a test.

## Summary

- A swing is an **ability**. Events on the ability's timeline start and stop **hit volumes**. [code]
- A hit volume is a **248-byte template**, static in game.dll: size, offset, the damage row it deals and how often it
  may hit the same target again. [data, code]
- While a volume is active, the game runs a **physics overlap query** with it each frame. Each target is hit once,
  or again after the repeat interval. [code]
- A mod can start a volume of its own: a copied template with its own size, offset and damage row. This is the path
  to custom hitboxes (a longer chainsaw, a grab's sweep). [guess, strong]

## The pieces

| Piece | Where | What |
|---|---|---|
| `MeleeHitVolumeStart` | game.dll+0x7D38D0 (entity in edx, template in r8) | Copies a template into a free slot of the entity's attack record. [code] |
| `MeleeHitVolumeStop` | game.dll+0x7D3C50 (same arguments) | Ends that template's volume on the entity. [code, guess for the name] |
| Attack manager | `[game+0x3326830]` | Records of 0x4BD8 bytes, one per entity, found through a hash of entity ids (+0x30 table, +0x38 count). [code] |
| Volume slots | record +0x2388, 0x498 bytes each, count at +0x4848 | Up to 8 active volumes an entity. [code] |
| Frame update | game.dll+0x7CEE60 | Reads each slot's query results, applies hits, frees finished slots. [code] |
| Query issue | game.dll+0x7CF2D0 | Places the overlap query (0x175BB40, the arc thrower's chain search uses it too). [code] |

## The template (248 bytes)

| Offset | Field | Source |
|---|---|---|
| +0x00 | identity hash; a second start of the same template on one entity is refused | [code] |
| +0x04 | `DamageInfo` row it deals | [data] |
| +0x28..+0x30 | size X, Y, Z | [data, HellForge editor] |
| +0x34 | a node of the unit, by name hash, the volume follows; 0: the unit's root | [guess, strong: looked up through the unit API] |
| +0x38..+0x40 | offset X, Y, Z from that node | [data] |
| +0xAC | repeat-hit interval: 0 once a swing; above 0 the hit list clears that often | [code] |
| +0xE9 | the slot keeps its own hit list (else one list per entity) | [code] |

The slot adds: +0xF8 its hit list, +0x478 the start time, +0x480 the pending query, +0x490 done.

## How a weapon uses them

- Each melee weapon's ability has an event handler that switches on the timeline event: an event starts the
  weapon's volume, a later one stops it. The Saber: event 10 starts its volume, event 16 stops it. [code]
- Melee weapons have one volume each; the Breaching Hammer has two. Every gun shares one bash volume (103 weapons),
  with a second for some. [data: HellForge `mappings/melee.json`]
- Edits to a template reach later swings only, and every weapon sharing it. [data]
- Swing speed: the ability record's speed (+0x0C) and the state machine's `attack_speed`. [code]

## For Blaze

| Want | Route | Confidence |
|---|---|---|
| A longer or wider reach (her skill's range) | Start a copy of her weapon's template with a bigger size on the same timeline events | [guess, strong] |
| A chainsaw that keeps hitting | A copy with a repeat interval (for example 0.1 s) held for the skill's length | [guess, strong] |
| A grab's catch | A short wide volume in front of her for one frame; its first hit is the grabbed enemy (read from the hit hook) | [guess] |
| A slam's area | An explosion (`spawn_explosion`), as the kits already do | [played] |

## To test

1. Start a copy of the Saber's template on the player with a larger size: does it hit, and does it follow her hand?
2. The node at +0x34: name the hand's node and check the volume follows the hand.
3. Two copies with different identity hashes at once: both active?
4. Stop: does `MeleeHitVolumeStop` with the copy end it, and does a volume never stopped end by itself?
