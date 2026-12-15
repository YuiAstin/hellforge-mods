<!-- diataxis: explanation -->
# Lappland: the wolf with two swords (plan)

Lappland of Arknights is a 6-star **Guard (Lord)**: a melee fighter whose swings also reach enemies at range, and whose
hits silence what they touch. Her kit is a melee kit that pays off at range, so it builds on the melee pieces Blaze and
Texas share. Nothing here is built yet. Sources: Arknights Wiki (wiki.gg), GamePress, dataknights.

## Her official kit, in short

| Part | What it does (max level) |
|---|---|
| Trait (Lord) | Melee, and ranged attacks at 80% ATK. |
| Spiritual Destruction (talent) | Her attacks disable the target's special abilities for 5 s (6 s with her module). |
| Sundial (S1) | Offensive recovery, 30 SP, auto. Forever after: ATK +70%, 40% chance to resist Physical damage. |
| Wolf Spirit (S2) | Offensive recovery, 17 SP, auto, 20 s. ATK +120%, damage becomes Arts, one extra target, no ranged reduction. |
| Module | Her attacks deal 10% ATK more as Arts damage. |

She has only two skills, so her third key (C) is new: [Open choices](#open-choices).

## Her kit in Helldivers terms

All numbers are first defaults, each a setting. She fights with any melee weapon for now; a sword of her own can come
later, as Blaze's chainsaw did.

### Trait: Lord, her swings reach out

- Each melee swing also sends a slash forward: `slash_reach` (15 m) in a narrow cone, `slash_share` (0.8) of the
  swing's damage to the first `slash_targets` (1) enemy in it.
- The swing is found the way Voymastina's melee detection finds it; the slash's damage is a tick round over the enemy,
  as Mostima's and Loreley's are.
- A look of its own (a thin arc along the cone) comes after it works.

### Talent: Spiritual Destruction, her hits silence

- An enemy her swing or slash hits is **silenced** for `silence_seconds` (5 s): its running ability is interrupted, and
  no new special ability starts until the silence ends.
- Special means calls and skills, not its plain attacks: a bug's breach call, a Commissar's flare, a Watcher's call, a
  Charger's charge, an Alpha Commander's summon. Which ability ids those are is the first research step.
- The way in: the stagger's interrupt (`0x7CB610`) stops the running ability, and `StartAbility` (0x7CAF40), hooked,
  refuses a silenced enemy's special abilities. A stun alone did not stop breach calls (Slow Probe 0.1.2).
- A Silence Probe comes first: log the abilities each enemy starts, then refuse a chosen list for a marked enemy.

### Sundial (key_s1, Z)

- **Charged by hits**, as in Arknights: each of her melee or slash hits adds 1 to its charge; at `s1_hits` (30), Z turns
  it on.
- On until she dies: melee and slash damage `s1_mult` (+70%), and `s1_resist` (40%) of the physical hits on her are
  cancelled (bullets, melee, explosions' blast; not fire, acid or gas). Loreley's Flawless Blaze cancels hits the same
  way.
- Charging by hits keeps her swinging: a gun-only player never turns it on, with nothing forbidden.

### Wolf Spirit (key_s2, X)

- Charged by hits: `s2_hits` (17). X starts it for `s2_seconds` (20 s).
- While on: damage `s2_mult` (+120%), her hits ignore armour (Arts), each slash hits `s2_targets` (2) enemies, and the
  slash deals the swing's full damage.
- Its charge starts again when it ends.

### Third key (key_s3, C)

To be chosen: see [Open choices](#open-choices).

### HUD and options

- Her skills beside the stratagem list, as the other kits: Sundial and Wolf Spirit show their charge (hits out of 30 and
  17) instead of a cooldown.
- A silence mark over silenced enemies, as W's frozen mark.
- Her page on the options screen (F9) with a SKILLS view, and her place in the character picker.

## Open choices

| Choice | Options |
|---|---|
| Her C | **Howl of the Lone Wolf:** silence every enemy within 25 m for 8 s and make them flee (fire panic) for 3 s. **Wolf Pack Dash:** a dash through a line of enemies, each hit slashed and silenced (Ascalon's dash). **Twin Blades:** her blades thrown as two drones that circle and fear enemies near them, borrowed from Lappland the Decadenza. |
| Charging | By hits (her Arknights offensive recovery, steers her to melee) or by cooldowns (as the other kits). |
| Silence's reach | Calls and specials only, or every attack (stronger, closer to a stun). |
| Her body | The other Arknights kits keep a normal Helldiver body; a GFL2-style health or stamina boost is not planned. |

## Research before building

1. **Silence Probe:** which ability ids each faction's calls and specials use, and whether refusing them in
   `StartAbility` holds (breach call, flare, Watcher, Charger's charge).
2. The melee swing detection and the slash cone, shared with Blaze and Texas.
