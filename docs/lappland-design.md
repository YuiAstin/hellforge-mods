<!-- diataxis: explanation -->
# Lappland: the wolf with two swords (plan)

Lappland of Arknights is a 6-star **Guard (Lord)**: a melee fighter whose swings also reach enemies at range, and whose
hits silence what they touch. Her kit is a melee kit that pays off at range, so it builds on the melee pieces Blaze and
Texas share. Sources: Arknights Wiki (wiki.gg), GamePress, dataknights.

## What is built

`mods/lappland` 0.8.2 (released 2026-12-20; `docs/releases.md`). Played: swings, melee hits, silences, Sundial (0.1.0), and her swords coming
out and going away on Z (0.2.0). The plasma shot hit and silenced enemies and
Wolf Spirit ran (0.2.1), and the shot along the camera's line (0.2.2). Hits on a War Strider and its silence (0.2.4),
hits on what an enemy wears (0.2.7) and the bolt ending at the slash's reach (0.2.9). Wolf's Path's slide, cuts and
dash pose (0.3.3), and the attack that ends it with her slash clip (0.3.6). Wolf's Path as a step and its pose (0.5.0). Its two clips (0.5.1), the co-op
handling (0.3.0) and a silenced caller are not yet seen in play.

| Part | State |
|---|---|
| Trait (the slash), talent (silence), Sundial's and Wolf Spirit's effects, with any melee weapon | Built |
| Her page on the options screen and her place in the character picker | Built |
| Her HUD: three tiles beside the stratagem list (`hud-src`, 0.7.0); her charges at the bottom of the screen without it | Built, not yet seen in play |
| Her two swords from Z: a CQC-2 Saber copy with her sword's model, and the same model at her left hand | Built |
| The slash as a plasma shot along her aim (`slash_shot`): what deals its damage | Built |
| The slash's look: a black crescent with a white glow (`slash_crescent`, 0.6.0) | Built, not yet seen in play |
| Her sword's model 1.3 times its size (`tools/lappland/sword_scale.py`, 0.6.0) | Built, not yet seen in play |
| Wolf's Path (C) | Built |
| Co-op: the host acts for every player who plays her; her swords drawn on every machine | Built, not played by two players |
| Wolf's Shroud: her parry and its smoke trail (0.4.0) | Built, not yet seen in play |
| Her deflect clip on the right-click (`parry_clip`, 0.5.4): her left sword swept up in 0.33 s, on her left arm only | Built, not yet seen in play |
| The silence mark: a black bolt with an X over a silenced enemy (`silence_mark`), drawn by her HUD as a masked picture (0.7.3); the shader card of 0.6.4 without the HUD | Built, not yet seen in play |
| The blink swing and its two poses, her parry's pose | Not built |

## Her official kit, in short

| Part | What it does (max level) |
|---|---|
| Trait (Lord) | Melee, and ranged attacks at 80% ATK. |
| Spiritual Destruction (talent) | Her attacks disable the target's special abilities for 5 s (6 s with her module). |
| Sundial (S1) | Offensive recovery, 30 SP, auto. Forever after: ATK +70%, 40% chance to resist Physical damage. |
| Wolf Spirit (S2) | Offensive recovery, 17 SP, auto, 20 s. ATK +120%, damage becomes Arts, one extra target, no ranged reduction. |
| Module | Her attacks deal 10% ATK more as Arts damage. |

She has only two skills, so her third key (C) is new: a dash built on Blaze's slide.

## Her kit in Helldivers terms

All numbers are first defaults, each a setting. She fights with a sword of her own (below); her trait, talent and
skills also work with any other melee weapon, without the blink.

### Her sword: the blink slash

A copy of a one-handed melee weapon, hers alone (as Blaze's chainsaw is), with her own swing: not a swing at all but a
cut in a blink.

- **The base:** the CQC-2 Saber, a one-handed sword with a swing set of its own. An entity copy needs no ownership, so
  the Entrenchment Tool's one advantage (every player has it) does not matter. Only its records are used: its unit is
  her sword's model, laid out as the Saber's is (grip at the origin, blade up +Z, guard toward +Y).
- **The model:** "Lappland's Sword - Arknights" by lemonjoos (CC BY 4.0), 1.15 m long, built by
  `mods/lappland/models/src/sword_build.py`. Its parts share one palette texture on a copy of a plain game material.
- **No scabbard:** a "?" sat on her hip while the sword was out (played); the stowed sword itself looks right. A
  weapon's Equipment record can name a scabbard unit (+0xC8), made with the weapon (its Equipment instance's +8) and
  linked to her holster node while she carries it. `component_record` finds no Equipment record for her sword or a
  Machete, so the kit works on the instances: it hides her sword's scabbard unit, and her sidearm's before the
  sidearm goes (0.2.8, not yet seen in play). Which of the two the "?" was is in the log.
- **Her second sword:** the same model as a unit of its own (`yui/lappland/sword_left`, no physics), set at
  `attach_hand_l` each frame while the right one is in her hand. It takes the pose her right hand holds its sword in;
  `left_turn_` and `left_` correct it, since the two hands' frames need not mirror.

- **The swing:** the nearest enemy to her crosshair within `blink_reach` (6 m) is cut, and she is moved through it to
  `blink_past` (1.5 m) beyond it, facing the way she cut. `blink_damage` (400) to it, plus her trait's slash.
- **No enemy in reach:** the pose plays and the trait's slash goes out, with no move.
- **The animation:** two poses by Yui, a stance before and a follow-through after, in place of the weapon's swing clips
  (Blaze's way: her own weapon copy, so no other weapon changes). Between them she is simply moved, so it reads as a
  cut in a blink.
- **Where she lands:** the warp setter Faelynn and Lenna move with, the spot checked first as Ascalon's dash checks it
  (a surface she fits on, not inside a wall); a blocked spot puts her at the nearest free point on her side of the enemy.
- Every blink cut counts as a hit for Sundial and Wolf Spirit and silences, as any of her hits. With Wolf Spirit, the
  cut also strikes `s2_targets` (2) enemies nearest the path.
- Her right-click pose (her parry, below) is on this same weapon, through its own `weapon_selected`.

### Trait: Lord, her swings reach out

- Each melee swing also sends a slash forward: `slash_reach` (15 m), within `slash_angle` (8 degrees) of the camera's heading,
  `slash_share` (0.8) of the swing's damage to the first `slash_targets` (1) enemy there that the swing itself did not hit.
- The heading is the camera's direction along the ground. A cone about the camera's own line passes over enemies
  further out: the camera of a Helldiver who is not aiming looks down at the ground a few metres ahead.
- The crescent flies on a hidden shot of its own whatever `slash_shot` says (0.8.0); `slash_shot` matters only with
  `slash_crescent` 0. `shot_ends` is 0 by default (0.8.1): the shot flies on past her reach and does nothing there.
- `slash_shot` 1 makes the slash a plasma shot: the PLAS-1 Scorcher's bolt along the camera's own line, starting
  beside her where that line passes her, its blast only a look ([research/aiming.md](research/aiming.md)). It deals
  the slash's damage to the first enemy it meets within `slash_reach`. Wolf
  Spirit fires `s2_targets` of them, 5 degrees apart. The lines below about the heading are `slash_shot` 0, the unseen slash.
- The bolt's life ends at `slash_reach`, where its blast's look shows how far the slash went (`shot_ends` 1). The
  Scorcher bolt's own life reads 0, so the life is set whenever its speed reads as a bolt's. `shot_ends` 0 lets it fly on.
- A round is ended between frames. At 550 m/s a frame's step is 9 m or more, and the bolt ended short of a War
  Strider 12 m away (0.2.8, played). The ending bolt flies `shot_speed` (80 m/s) and lives one frame longer than the
  reach takes, so it ends at the reach or a little past it, and whatever it lands on counts.
- The crescent (0.6.0). Yui: "a black crescent with bottom side longer than the top and a white glow".
  - Drawn as brush strokes, as the Melee Sword commission's slash (0.6.1): a black arc over a wider glowing white
    one, ragged edges, bristle streaks, splatter. Yui on 0.6.0's plain shape: "looks really bad".
  - Its curve leads (Yui: "the curve should face the enemies"). The card lies along the slash's line, slanted to a
    side by `crescent_tilt` (25 degrees) and leant back by `crescent_lean` (40) so it is seen from behind her.
  - It flies at `crescent_speed` (45 m/s) to `slash_reach`, `crescent_size` (3.5 m) from end to end, and thins over
    the last part of the way, which the shader reads as its fade.
  - The card is a band cut to the arc (`tools/lappland/slash_card.py`, 0.6.3). The host paints the scene behind a
    card without some effects, so a whole rectangle showed over an explosion (Yui).
  - It hits as wide as it is drawn (0.6.2): bolts fly side by side along its length, 0.7 m apart at most, and an
    enemy takes one slash once. Its damage is `slash_damage` (554) before her bonuses, at `slash_ap` (3).
  - Its bolts start along its curve (0.7.8, not yet seen in play): the middle ones 0.52 half lengths ahead of the
    ends, the way the card bulges. They started on a straight line before, and the hits did not follow the look.
  - It leaves `slash_delay` (0.2 s) into the swing. Its white is held back while it starts, and its black is solid.
  - The bolt under it is a copy of the Liberator round with no explosion, gravity, drag or ricochet (0.7.0). A copy of
    the Scorcher's bolt showed its blue blast whatever its explosion rows said. Where the slash lands on an enemy, a white burst `spark_size` (1.6 m) across shows for 0.2 s.
  - `tools/shader_build.py` compiles the shader (vkd3d-compiler 2.2 or newer). Its source is kept with the private
    brush shaders.
- An enemy is the kit base's `FoeEntity`: an enemy kind (turrets and the War Strider too), or what one wears or holds.
- A turret that is a part of an enemy counts too (`HitFoe`, 0.5.2, not yet seen in play): health and a turret record, no
  seats, no holder, no friend. Yui: her strikes on a War Strider's turrets did not count.
- The log names every target of hers that is turned down, with its records.
  A hit on a jump trooper's pack charges her and silences its wearer when the holder is known
  (see [kit-base.md](kit-base.md), "What counts as an enemy").
- The damage event does not name the projectile, so the bolt has a damage row of its own of 4: a projectile hit of
  hers of 1 to 4 within 3 s of a shot is the bolt's.
- The slash goes out when the blade lands, or `slash_delay` (0.4 s) into a swing that hits nothing.
- The swing's damage is her last melee hit's with the weapon in hand, before her bonuses; `slash_base` (110) until one has landed.
- A swing is a melee ability starting in her ability record (Ascalon's list). A melee hit with no swing known starts one
  of its own, so a weapon missing from the list still sends slashes.
- A melee hit is told as Voymastina tells it. The slash's damage is a tick round over the enemy, as Mostima's and
  Loreley's are, with the armour penetration `slash_ap` (3).
- A look of its own (a thin arc along the cone) comes after it works.

### Talent: Spiritual Destruction, her hits silence

- A hit on a part the kit does not know (a War Strider's leg or turret, a Hulk's or a tank's part) silences the nearest
  living enemy the part is within the reach of (`BodyOfPart`, 0.7.5, not yet seen in play). Played (0.7.4): no mark
  on a War Strider.
- The HUD keeps a mark at the screen's top edge when the enemy's top is over it.

- An enemy her swing or slash hits is **silenced** for `silence_seconds` (5 s): no special ability of its own starts
  until the silence ends, and one that is running is interrupted. Its plain attacks stay.
- Special is told from the enemy's own option rows (Decisions, "Silence's reach"): a bug's breach call, an Alpha
  Commander's summon, leaps, charges, spit.
- The way in: the special options' cooldowns are held above 0 for that one enemy, so its behaviour never chooses them.
  The stagger's interrupt (`0x7CB610`) stops a special already running.
- `silence_calls` (1): an encounter request from within 2 m of a silenced enemy is refused, so its call brings nothing.
- Nothing is refused in `StartAbility`: a refused caller asks again every frame (Research results).

### Sundial (key_s1, Z): her swords

- The swap's waits are Hina's (0.7.6; `docs/kit-base.md`): her sword is taken two frames after its spawn once it reads
  as one, and a weapon in hand is put away until her selection reads the primary and it has left her hand.
  - The spawned weapon is hidden until it is taken. Z is taken again 0.9 s after a swap.
  - Her right hand's hold, which her left sword copies, is read once the sword is within 5 cm of the hand's node
    (0.7.7). Read 0.4 s after the quicker take it was 0.36 m off, and her left sword sat that far out (0.7.6, played).
- Her HUD shows Sundial's tile with the list closed once it is on.

- **Z gives her swords**, as Mostima's Z gives her wand: Z puts her sword in her hands in place of her sidearm (melee
  weapons are sidearms), Z again puts it away and gives her sidearm back. Only Z gives it: it is kept out of the armory and the loadout.
  - Played (0.4.2 and 0.4.3): back on her gun after Z, she held it as a sword. Yui: only on that switch.
  - Put away first (0.4.4, not yet seen in play). The sword was taken from her slot while in her hand, so its own
    putting away never ran. Now her primary is asked for first, by the game's switch. The take waits 0.8 s and for
    her held item to be another, as Hoshino's and Hina's swaps wait. The same when Z finds her sidearm in her hand.
  - Mostima's wand swap takes the wand from her hand the same way. It is a revolver's copy and showed nothing.
- **Sundial itself** charges by hits, as in Arknights: each of her melee or slash hits adds 1; at `s1_hits` (30) it
  turns on by itself (in Arknights it is automatic too) and stays on until she dies: melee and slash damage `s1_mult`
  (+70%), and `s1_resist` (40%) of the physical hits on her are cancelled (bullets, melee, explosions' blast; not fire,
  acid or gas). Loreley's Flawless Blaze cancels hits the same way.
- Charging by hits keeps her swinging: a gun-only player never turns it on, with nothing forbidden.

### Wolf Spirit (key_s2, X)

- Charged by hits: `s2_hits` (17). X starts it for `s2_seconds` (20 s).
- While on: damage `s2_mult` (+120%), her melee and slash hits have the armour penetration `s2_ap` (10: Arts), each
  slash hits `s2_targets` (2) enemies, and the slash deals the swing's full damage.
- Sundial's and Wolf Spirit's bonuses add up (+190% with both), as attack bonuses do in Arknights.
- Its charge starts again when it ends.

### Wolf's Path (key_s3, C)

A step past enemies that cuts them, as Ascalon's dash (0.5.0, played: the step and a still pose work). Yui: "make her dash like
Ascalon where she teleport between 2 points".

- C sets her down `s3_distance` (10 m) on, the way she moves; standing, the way the camera looks along the ground.
- Every enemy within `s3_radius` (10 m) of the way, in every direction, takes `s3_damage` (600) and is silenced, as
  her talent. Yui: "about 10m radius in sphere so it could hit tall enemies".
- No hit lands on her from the press until 0.15 s after her pose ends.
- Cooldown `s3_cooldown` (12 s). A press that finds no spot costs none.

Where she lands (`TpSafeSpot`, Ascalon's checks on the kit base):

| Check | Refuses |
|---|---|
| A surface at the spot | Bodies, leaves, enemies' backs, zone faces and ground that is underground |
| Height | A rise over 0.6 of the distance (1 m at least) or a drop over 12 m |
| The way | Anything solid at waist or head height, looked for both ways. An enemy is no wall; a spawner structure is |
| The ground under her head there | A spot whose surface a look down from her head does not meet |
| Her room | `game_fit` 1: the game's own fit test (`kitbase/kb_fit.h`), as the Melee Sword commission. Not asked: the mod's looks |

- Spots are tried from `s3_distance` down to 2 m, 0.5 m apart. The first safe one is taken.
- Its cuts go through armour up to `s3_ap` (10, 0.7.4). They had the slash's `slash_ap` (3), and five steps cut a
  War Strider (armour 4 to 5) for nothing (0.7.3, played). A damage round falls from over the enemy's top, and one
  that armour turned is logged.
- Its sound (0.7.9): `sounds/dash.wav`, Yui's recording, played through Windows as Ascalon's parry clash is, when she
  presses and a spot is found. `dash_sound`, `dash_volume` (times the game's Master and SFX). Her own machine only.
- She goes the way the camera looks (`dash_aim` 1, 0.7.2). Her own movement decided it before: backing off or pushed
  by a hit, she went backward (0.7.1, played). `dash_aim` 0 keeps that.
- No look for an enemy over a spot (0.7.2): big enemies carry wide zones a look meets, and every spot near a War
  Strider, a Hulk or a Factory Strider was refused (0.7.1, played). The game's test decides her room.
- A unit's face is a wall only where her shape does not fit around the point a look met, by the game's test (0.7.2,
  not yet seen in play). Spawner structures and big enemies have faces that are no walls, and she stopped short at
  them (0.7.0 and 0.7.1, played). Ground and level geometry are always walls.
- An enemy's parts are looked for within 1.3 times its height of it, 3.5 to 14 m.
- Set back after a step (0.7.0, played once): 0.43 s after it she stood 1.2 m before where she pressed, on rising
  ground. Probably a move of the game's own that began before the press. Within 2 s of a step she is set down at her
  landing again, three times at most (0.7.1). Each step logs her state words to tell that move by.
- A unit met within 3.5 m of a known enemy is a part of it and no wall (0.5.3, not yet seen in play). A big enemy is
  many units and the kit knows one. Played (0.5.2): an enemy 0.4 to 2.4 m ahead refused every spot.
- Open: at one place she was back where she pressed within 2.4 s of the step, three times. The fit test had said she
  fits. For 4 s after a step the log tells a move of over 3 m between two frames. `dash_hold` 0 lets her move
  through the two clips.

Her two clips (0.5.1, not yet seen in play). Yui: a still pose was "a little stiff because of no leading and
recovery".

- The dash clip goes from standing into her lunge in 0.33 s. It plays for `dash_before` (0.33 s) where she starts.
- The recovery goes from her landing stance up to standing in 0.33 s. It plays for `dash_after` (0.4 s) where she lands.
- She is kept in place for both. Each clip is 1.5 s and loops, so both times end at 1.2 s.
- They play in two emote states of layer 14
  ([research/helldiver-state-machine.md](research/helldiver-state-machine.md), section 10). Those states have no
  mask and sit over the weapon arm's layer, so all of her is the clip.
- Played (0.5.0, one still pose in the first state): her body measured at the clip's places, legs included.
- `dash_slash_legs` 1 turns her legs' IK off meanwhile. `dash_pose` 0 shows no pose.
- No attack follows the step.
- The log measures her body in the pose on the first six steps of a mission.

`dash_teleport` 0 keeps the slide below. It shows the dash clip.

The slide, as built (0.3.0):

- C slides her `s3_speed` (20 m/s) for `s3_time` (0.5 s), about 10 m, with i-frames for the whole slide.

- It is Blaze's stepped slide: the slide's animation events, and she is moved a step each frame by the Warp Pack's
  setters. Each step looks ahead at knee and chest height and finds the ground where it lands.
- Walls and structures stop it. Bodies and enemies do not: she goes through what she cuts.
- The game's own slide (0.4.2, not yet seen in play). Yui: "blaze use actual sliding though". `dash_game_slide` 1:
  - The dash starts the game's slide as Blaze's dodge does: her velocity set along the dash, then `SlideStart`.
  - Her Avatar settings' slide speeds are `s3_speed`'s for the dash and its times longer than `s3_time`. The dash
    ends the slide itself with the game's `SlideEnd`, and the game's values go back.
  - `SlideEnd` sends the slide's exit. That entry is quieted in her pose's states for the call, so layer 1 keeps her
    pose for the attack or the pose's last part, as on the stepped move.
  - The game's slide does not pass an enemy. Under 30% of `s3_speed` after 0.12 s, or ended by the game, the stepped
    move takes over from where she is.
  - The game starts no swing in a slide, so the slide is ended before the attack.
  - The game refusing the slide, or `dash_game_slide` 0: the stepped move from the start.
  - Played (0.4.2): works, 8.5 to 9.2 m in 0.5 s. Yui: she should not dash through a spawner.
- Spawner structures stop it (0.4.3, not yet seen in play). A fabricator runs abilities, so the kit holds it as an
  enemy and the dash's rays passed it as one. The rays now look for Commando Plus's spawner kinds apart, in the
  stepped move and where the game's slide is held. Turret towers are still passed.
- 0.4.3 let her pose play only with a blade in hand. That misread Yui's report and 0.4.4 took it back.
- The log follows 200 dashes and swings of a mission (12 hid what later ones did), and a swing's line names the
  weapon in hand.
- The way she goes is the way she is moving; standing, the way the camera looks along the ground.
- An enemy within `s3_width` (2.5 m) of her as she passes is cut once, by a damage round as the unseen slash's, with
  the slash's armour penetration (`slash_ap`, or `s2_ap` in Wolf Spirit).
- Every hit on her is cancelled from the press until 0.15 s after the slide.
- Played (0.3.0): the slide, its cuts and its cooldown bar work. Pressed during a dive it threw her as a ragdoll.
- **Her dash pose (0.3.2, not yet seen in play):** the slide is three states of the Helldiver's layer 1 (start,
  loop, exit), each 5 clips by horizontal aim
  ([research/helldiver-state-machine.md](research/helldiver-state-machine.md), section 8). Yui's clip
  (`yui/lappland/dash`, 1.5 s, in `data/`) goes into the start and loop lists at the press and the game's ids go
  back 0.4 s after the slide's exit, as Blaze's swing does; no game clip is replaced. `dash_pose` 0 keeps the game's
  slide; `dash_pose_speed` sets how fast the clip plays. At speed 1 a dash shows the clip's first 0.6 s.
- The clip was exported under the CQC-9 swing's id; `data/`'s patch holds it under her own name.
- Played (0.3.2): her pose shows, and looks wrong part of the time. The slide's states leave on many events
  ([research/helldiver-state-machine.md](research/helldiver-state-machine.md), section 8): the start's own end (to
  the loop, which starts her clip over), `sprint` and `jog`, `fall` and the landings, and the steep-ground slide.
- Held for the dash (0.3.3, not yet seen in play): while her pose is in, those event entries are made events nobody
  sends, as Blaze's legs are freed, so the start state holds her pose until the dash's own exit. Death, prone, the
  dive, jumps and melee stay. The log lists the animation events her unit is sent during each of the first dashes.
- Played (0.3.3): the pose holds through the dash. Its ending pose never showed: the whole clip was squeezed into
  the move, and the exit came straight after.
- Two parts of one clip (0.3.5, not yet seen in play). Yui's clip is 45 frames at 30 a second: the dash pose to
  frame 37, then she stands up, fully posed at 45. Frames 0 to `dash_pose_frame` (37) play while she moves, fitted
  to the move's time; the rest plays where she stops, at `dash_pose_after` times its own speed, and the last frame
  stays for `dash_pose_linger` (0.3 s). She is kept in place for `dash_pose_hold` (0.35 s); after that, moving on
  cuts it short. The clip's speed is the state's playback speed word, rewritten when the move ends.
- **The attack that ends it (0.3.6).** Yui: "after dashing make her do the regular attack and
  replace it animation with that", with a second clip, the slash standing up (10 frames, 0.33 s).
  - Where the move ends she attacks as the melee key would: the game's own melee start on her action record
    ([research/helldiver-state-machine.md](research/helldiver-state-machine.md), section 9). The weapon's hit, her
    slash and her charges follow as for any swing. A swing still on from before the dash is ended first.
  - For that swing, the states a sword's first swing plays hold her clip (`yui/lappland/dash_slash`, in `data/`):
    layers 0 and 1 (body), layer 9 (sword arm) and layer 18 (left arm). The game's ids go back 0.7 s later.
  - The game's swing clip is 1.33 s. A swing state sends its end 0.2 s before its clip ends, so the end time goes
    to 0.02 s for her clip. Layers 1 and 18 get the playback speed 1, so every layer shows the same frame.
  - With another weapon in hand the game's own swing plays. `dash_slash` 0 plays the rest of the dash clip instead.
  - She is kept in place for `dash_pose_hold`. The log gives the ability started, whether a swing's events reached
    her, and how long after the start the hit landed.
  - The export held one clip, saved under the CQC-9 swing's id. The dash is frames 0 to 37 of the first clip.
  - Played (0.3.6): the attack starts and her clip plays (ability 1, the swing's events reach her; 0.6 ms for the
    writes). Her body twists to the left in the slash; Yui: the clip's spine is right.
  - Constraints off (0.3.7, not yet seen in play): the slide's states name no constraint, and her pose showed there
    as made. A swing's layer-1 states name constraint 3 and its layer-9 states constraint 0. Both lists are emptied
    while her clip is in. `dash_slash_turn` 1 keeps them. Which bones each turns is not known.
  - Played (0.3.7): no word that it helped. Yui: Blaze's turn was her clip's spine1, twisted 90 degrees, and the fix
    was in the clip; her constraints off were only a test.
  - `boss_aim` put ahead (0.3.8, not yet seen in play). The slash clip is frames 36 to 45 of the first clip, bone
    for bone. One bone differs from the game's swing clips: `boss_aim`, a child of `boss` (the body root) that no
    other bone hangs from. The game's sword swing keeps it at (0, 2.02, 1.32) in model space, facing ahead, while
    `boss` turns from -59 to -41 degrees. HD2SDK exports it unposed, 2.02 m along `boss`'s own y axis: with her
    `boss` at -41 degrees it sits 41 degrees to her right. The game's slide clips leave it unposed too, which fits
    the dash pose showing as made. `data/`'s slash has it keyed to the game's place
    (the tool is now `tools/lappland/slash_aim_bones.py`). What reads the bone is not known.
  - All three swings of the sword's set hold her clip (0.3.8): swinging just before the dash made the attack the
    set's second swing, which played the game's clip (0.3.7, played).
  - Played (0.3.8): the same twist. `boss_aim` was not it.
  - Yui's own fix, a new export (0.3.9, not yet seen in play). One clip of 45 frames under the CQC-9 swing's id. It
    starts in the dash pose, the body rises to frame 8, the arms slash to frame 14, and it is still to frame 45.
    Against the old slash: the trunk, neck and arms are posed anew, and `aim_weapon` and `weapon_aim` are moved
    from behind her to ahead of her. `data/` holds it as exported, with no `boss_aim` step.
  - Its length (0.3.9): `dash_slash_frames` (14) frames play, the last pose stays `dash_slash_linger` (0.15 s), and
    she is kept in place until then. The mod then sends `melee_move_done` and `melee_done`, the ends the swing's
    states send themselves, and puts the game's ids back 0.35 s later.
  - The body starting over (0.3.9): a layer-1 swing state goes to its moving or still twin on `walk`, `walk_back`
    and `idle`, which starts the clip over in the body alone. 0.3.7's logs show `idle` up to 0.4 s into a swing.
    Those 24 event entries are quieted while her clip is in.
  - Another weapon's swing (0.3.9): told from the swing's events (or the ability, 1 to 3, without the event hook).
    The game's ids go back at once and its swing ends by itself.
  - A third export (in `data/` since 0.3.9's second install): the same 14 moving frames and
    last pose, from a higher start (the body root at 0.67 m, not the dash pose's 0.29 m).
  - Played (0.4.0): "better, but the body still twist oddly". Yui asked for the mask off, so the feet play too.
  - All of her from the clip (0.4.1, not yet seen in play). No mask holds her legs: layer 1's swing states are
    full body. The mix is in her spine:
    - A swing sends `aim_hip`. Layer 3 then poses `spine2`, the chest, the sword arm, neck and head for its stance.
    - Layer 9 puts her clip over that through mask 40: `spine1` 0.2, `spine2` 0.4, the rest 1.
    - So `spine2` was mostly the stance's, 25 degrees from her clip's, between a `spine1` and a chest that were hers.
    - While her clip is in, layer 9's 12 swing states have no mask. `dash_slash_body` 0 keeps mask 40.
  - `dash_slash_turn` is still 1 in Yui's settings since his 0.3.7 test: each run since kept the constraints.
  - Refused attacks (0.4.0's log: 3 of 9 dashes). 0.4.1 logs her record's three state words on a refusal.
    All share bit 39 of the second word, and `stagger_loco` or `stagger_end` reach her around them.
  - Played (0.4.4): her spine makes an L in the slash, "ever since the blender animation fix".
  - The three aim bones (0.4.5, not yet seen in play). The game's swing clips hold `boss_aim`, `aim_weapon` and
    `weapon_aim` still in model space, on every frame:

    | Bone | Parent | The game's swing clip | Her third export |
    |---|---|---|---|
    | `boss_aim` | `boss` | (0, 2.02, 1.32), facing ahead | (1.31, 1.47, 0.65 to 0.85), 41 degrees to her right |
    | `aim_weapon` | `attach_weapon`, under the chest | (0, 2.02, 1.32), turned 90 degrees about up | (0, 2.0 to 2.1, 0.45 to 0.95), tilted with her trunk |
    | `weapon_aim` | `attach_hand_r` | (0, 2.00, 1.33), facing ahead | (-1.61, 0.80, 0.03) at the start, (0.47, 0.01, -0.92) at frame 14 |

    - The export leaves them riding on their parents. `weapon_aim` follows her sword hand and ends under her feet.
    - The swing's constraints name `aim_weapon` (3) and `weapon_aim` (0, 14). [guess] They bend her trunk to bring
      the bone back on the aim: the L. Before Yui's Blender fix the bones sat behind her: the twist to the left.
    - `data/` holds the third export with the three bones at the game's places on all 46 frames, built by
      `tools/lappland/slash_aim_bones.py`. 0.3.8 moved `boss_aim` alone, which changed nothing.
    - `head_aim` is not one of them: the game's clips leave it riding on the head.
  - Played (0.4.5): Yui: "hard the strike a good pose when legs are not part of the equation maybe replace a base
    temporarily and play that instead of the slash". Why her legs are not the clip's is not found: layers 1 and 9
    both held her clip over the whole body.
  - Her slash's body in the slide's state (0.4.6, not yet seen in play; `dash_slash_base` 1):
    - Where the dash ends the slide's start state is entered again on her slash clip, as the dash pose plays.
    - The swing still starts, for its hit. The trigger hook holds back its body events from her machine: the seven
      that take layers 0 and 1 into a swing state, the three of layer 18, and `aim_hip`.
    - Its arm events pass. Layer 9's sword states sit over the slide's state (mask 73 or 40, and they do not take
      `action_slide`), so the sword arm's state still holds her clip.
    - At the end: `melee_done` for the arm, the slide's exit, and `aim_hip` if one was held back.
    - A refused swing leaves the slash a pose without the sword arm's part.
  - Her legs' IK off (0.4.6; `dash_slash_legs` 1): the engine's per-unit switch, for chains 0 to 3, 5 and 6, while
    her slash plays. Layer 0's standing and crouching states ask for leg chains 1 and 3 at full weight. [guess]
    that this is what took her legs.
  - The log measures her: eight bones' places in her own frame at 0.10, 0.25, 0.40 and 0.55 s of a slash, and once
    in the dash pose. Set beside the clip's places it tells whether her legs follow.
- Her key should be one the game leaves alone: on Space the game also asks for its own jump or climb.
- Not from a dive or the ground (0.3.1): C does nothing for 1.5 s after her dive starts (the game's `DiveStart`,
  hooked as Blaze's dodge hooks it) or while her body's top is under 0.9 m over her feet (prone, thrown). A dive
  asked for during the slide is not started.

### Parry: Wolf's Shroud

As built (0.4.0, not yet seen in play):

- The parry is a right-click press within `parry_window` (0.3 s) before a hit, with her swords or a CQC weapon in
  hand. Hits over time (fire, gas, acid) and her own are not parried. Nothing lands for `parry_invuln` (0.5 s) after.
- The attacker is the hit's owner if that is an enemy, else what dealt it. It takes the medium stun (`parry_stun`).
- A parry counts as one hit toward Sundial and Wolf Spirit.
- The trail: a G-3 Smoke blast at her feet every `trail_every` (1 s, not the plan's 0.5 s: twelve blasts a parry is a
  lot of smoke and sound) for `trail_seconds` (6 s). The game decides how long the smoke is seen.
- In her smoke: within `cloud_radius` (4 m) of a cloud for `cloud_seconds` (8 s) from its start. Her visibility row
  is cut by `smoke_stealth` (85%), and every `forget_every` (1 s) each enemy within `forget_range` (80 m) drops her as
  its target and loses its perception entries of her, whether it senses her or not.
- Its sound (0.7.10): `sounds/deflect.wav` (voicebosch's sword deflection, Pixabay), played through Windows as her
  step's is. `parry_sound`, `parry_volume`. Her own machine only.
- Not built: her parry pose (it needs a sword copy of her own, below), the clash's spark and sound.
- Co-op: `LP_PARRY` and `LP_PUFF` ask the host for the stun and each cloud, and `LP_STATE` says when she is in her
  smoke: the host cuts her row and makes enemies lose her.

The plan:

Ascalon's parry, with a different reward: instead of a counter behind the attacker, a successful parry leaves a trail of
smoke she can vanish in.

- **The parry:** as Ascalon's (the Parry Probe's): melee or right-click within `parry_window` (0.3 s) before a hit, a
  melee weapon in hand. The hit is cancelled and the attacker stunned.
- **The trail:** for `trail_seconds` (6 s) after the parry, a smoke cloud is left at her feet every `trail_every`
  (0.5 s), each lasting `cloud_seconds` (8 s). The clouds are the smoke grenade's, as Smoke Mines places them.
- **Inside her smoke:** while she stands within `cloud_radius` (4 m) of one of her clouds:
  - enemies' detection of her is cut by `smoke_stealth` (85%): their perception ranges toward her at 15%, as W's
    Ambush and Ascalon's hiding lower them;
  - enemies that are after her lose her, as Lost Contact's break contact: every `forget_every` (1 s) their target and
    their perception entries of her are cleared (Ascalon's forgetting).
- Leaving the smoke ends both at once; an enemy that sees her again can take her up again.
- **Her parry pose:** the right-click pose itself is replaced by a guard-and-deflect pose (two key poses by Yui): every
  right-click shows her guard, and a parry inside the window adds the clash, a spark and a short hold of the pose (about
  0.1 to 0.15 s) before it blends out. Nothing has to be started at the moment of the parry.
- Right-click is the Helldiver's aim, not a weapon clip: the aim layer's `Aim/Stand/Aim_High` states pick their clips by
  `weapon_selected`, as Gunslinger Protocol gives pistols poses of their own (docs/research/helldiver-state-machine.md).
  So the pose is hers alone only on a weapon of her own with a `weapon_selected` value no other weapon uses: her own
  sword copy, given as Blaze's chainsaw is. Replacing the clip for an existing value would change that weapon for
  every player.
- Parrying keeps her melee loop: the stun and the cancelled hit count as one hit toward Sundial and Wolf Spirit.

### HUD and options

- Her skills beside the stratagem list, as the other kits: Sundial and Wolf Spirit show their charge in hits
  instead of a cooldown, and Wolf's Path its seconds. With the list closed, only what runs or waits on a key shows.
- Her keys can be set in the game's own bindings; the `.ini`'s keys keep working.
- The HUD is `data/9ba626afa44a3aa3.patch_0`; her clips are `patch_1`.
- A silence mark over silenced enemies, as W's stunned sign: `lappland_marks` gives the HUD each mark's point, age and
  size, and the HUD draws `lappland_silence.png` there (red channel: the black, green: the white outline).
  - The card in the world showed as a patch against explosions, which the scene copy behind it lacks (0.6.4, played).
  - While the HUD reads her state the card is not shown.
- Her page on the options screen (F9) with a SKILLS view, and her place in the character picker.

## Co-op: which machine does what

Decide this for each part before building it: which machine makes it, and how the others learn of it. A part with no
answer is not built yet. Melee Sword's AOE was invisible to the joiner because its explosions had no answer.

| Part | Made by | How the others see it |
|---|---|---|
| Sounds, her VFX units and shader effects (slash arc, silence mark, parry spark) | Each machine draws its own | A kit message to everyone (`KbSend`), then each draws it |
| Explosions | The host | `KbExplosion`: the host's own, then the game's explosion message. Never `spawn_explosion` alone |
| Damage to enemies (blink cut, slash, Wolf's Path) | The host; a joiner asks it (a checked request) | The game's own health sync |
| Silence | The host: enemies' abilities and calls run there | A joiner sends the enemy's network id; the mark is a kit message |
| Moving her (blink, Wolf's Path) | Her own machine | The game's own position sync. Open: whether the host accepts it for a joiner |
| Her dash pose | Each machine, for her Helldiver there | `LP_POSE` from her machine; a machine with the kit sends her the state's events itself |
| Smoke clouds | The host (entities are the host's to spawn) | The game's own |
| Detection cut and forgetting in her smoke | The host: perception runs there | Nothing to show |
| Charges (Sundial, Wolf Spirit), cooldowns | Her own machine | Only what others must see, as a kit message |
| Hits cancelled on her (Sundial, parry) | Her own machine: a hit is applied where its target lives | Nothing to send |

Messages carry network ids, never entity ids (`NetOf`, `EntityOfNet`).

### As built (0.3.0), not yet played by two players

A hit's damage event is raised on the machine that owns its target, so a joiner's machine never sees her hits on
enemies. The host's copy of the mod therefore acts for every player who plays her, whether the host plays her or not.

| Message | From, to | What it does |
|---|---|---|
| `LP_STATE` | her machine, to all | She is played, her damage bonus, whether her swords are in hand. Sent on a change and once a second. |
| `LP_HIT` | the host, to her | One of her hits landed: it charges Sundial and Wolf Spirit on her machine. |
| `LP_SLASH` | a joiner, to the host | Her slash: the host fires its bolts and deals their damage. |
| `LP_CUT` | a joiner, to the host | Wolf's Path: the enemies she passed; the host cuts them. |
| `LP_PARRY` | a joiner, to the host | Wolf's Shroud: the enemy she parried; the host stuns it. |
| `LP_PUFF` | a joiner, to the host | Wolf's Shroud: a smoke cloud where she stands; the host makes it for everyone. |
| `LP_MARK` | the host, to all | An enemy is silenced for so long (its mark), or her slash landed at a point (its burst). |
| `LP_ARC` | her machine, to all | Her slash's crescents: where they start and which way they fly. Each machine draws its own cards. |
| `LP_DEFLECT` | her machine, to all | Wolf's Shroud: her deflect clip plays now. Each machine plays it on her Helldiver there. |
| `LP_POSE` | her machine, to all | Wolf's Path: how long her dash clip and her recovery play. Each machine puts her clips in the states. |

- **Her melee:** the host sees a hit dealt by her Helldiver, gives it her bonus and silences its target.
- **Whose bolt a hit is:** the host's bolts for different players look alike to the damage event, so a marked hit
  goes to the shot whose line it lies nearest.
- **Her swords:** every machine draws two sword units at her hands and hides the sidearm she holds. A joiner gets no
  sword entity: hers are that look over her own sidearm, and her swings are the sidearm's.
- **Checks on a request:** the sender plays her, the numbers are finite and in range, it starts beside her, and a rate.
- `coop` 0 turns all of it off; every player needs the same value.

To find out with two players:

- Whether joiners see the bolts the host fires.
- Whether the host accepts a joiner moving herself (Wolf's Path).
- What a player without the mod sees during her dash pose. If the game passes the state's events on, it is 0.6 s of
  the emote the state belongs to.
- Whether her melee hits on enemies are raised on the host with her Helldiver as their dealer.
- Wolf Spirit's armour penetration does not reach a joiner's melee hits, nor her cuts when the host stands by.
- Kills from the host's rounds for a joiner are credited to the host.

## Decisions

| Choice | Decided |
|---|---|
| Her C | A step as Ascalon's dash, damaging and silencing everything on its way (no grab). Blaze's slide stays as `dash_teleport` 0. |
| Charging | Sundial and Wolf Spirit by hits, as her offensive recovery (Sundial turns on by itself when charged; Z is her swords); Wolf's Path on a cooldown. |
| Silence's reach | An enemy's special options: whatever has a timer (Yui). By its option row: a cooldown of 4 s or more at its longest, a shared slot, or an area lock. Its plain attacks stay. |
| Her body | A normal Helldiver body, as the other Arknights kits. |
| Her sword | From Z, as Mostima's wand; on a CQC-2 Saber copy (one-handed, and an entity copy needs no ownership), with her sword's model in each hand; a melee weapon copy of her own whose swing is a blink cut through the enemy nearest her crosshair within 6 m (two poses, no swing). |
| Her parry | Ascalon's parry; a success leaves a smoke trail: inside it, detection of her -85% and enemies lose her (Lost Contact). |

## Research results so far

Silence (Silence Probe 0.1 to 0.4, bugs and bots):

- **A call is two things.** The ability is only what plays (a Warrior's 2854 and 2852, a Scavenger's 2841 and 2842; for
  bots 2730 and 2640 are likely). The breach or drop comes from the behaviour asking the director for an encounter
  (`0x957390`, docs/research/game-director.md). Refusing 2854 eight times did not stop its breach [played].
- **Refusing the encounter request stops the breach** (Probe 0.4.0): a Warrior's request was refused and nothing was
  dispatched; its call still played [played]. The request comes from where the caller stands (0.0 m from it) and 3.0 s
  after its 2854 starts; the first wave is dispatched 3 s after an allowed request [played, one case each].
- **Refusing the call's ability is the wrong half to refuse** (Probe 0.5.0) [played]. The ids differ by enemy (a Hunter
  called with 293, not a 28xx id, so its call still played), and a refused caller asks again every frame: a Predator
  Scavenger's 2842 was refused 356 times in 7 s. The request alone, refused by position, covers every enemy without a
  list. Three requests so far, each 0.0 m from its caller. Bots' flare and drop are not yet played.
- **An enemy's ability table can be changed per entity** [read in the dump; Probe 0.6.0 built, not yet played]. The
  combat behaviour (`0xAA42D0`) keeps, for each enemy, a cooldown per ability option and only chooses an option whose
  cooldown is at 0. Holding an option's cooldown above 0 takes that ability from that one enemy: nothing starts, nothing
  is refused, no asking again. The behaviour manager is `[game+0x33266C8]`: entity map +0x2330, 0xA50 bytes of state
  per index at +0x2350 (+0x50 option rows of 0x60 bytes with the ability at +0, +0x58 count, +0x9C cooldowns).
  A Warrior's calls are options of its table (2852, and 2854 on a shared slot) [played: the table logged].
- **Held on everyone for 87 s (Probe 0.6.2)** [played]: no option ability started, no call, no summon, also from
  enemies that arrived meanwhile; a call came 4 s after the hold ended. All 16 cooldowns are held from the moment the
  enemy has a combat state, before it first chooses (0.6.1 held them later, and each enemy's first ability got through).
  - What still starts is not an option of any table (462, 496, 503, 505, 511, 382, a Hunter's 291): moves, reactions
    and the emerge, which a silence leaves alone.
  - A Hunter has 17 options and an enemy 16 cooldowns: its last, 306, cannot be held this way (not seen started).
  - Bots are not yet played: whether their guns are options at all.
- **Special by the row** (Probe 0.7.0) [built, not yet played]. In the tables logged, calls carry a shared slot (2854,
  293, 359, 471) or an area lock (2852, 2841); summons and the Impaler's tentacles an area lock (463, 464, 333); leaps,
  charges and spit a cooldown of 4 s or more. Bites are 0.5 to 3 s with neither (453, 454, 457, 458, 284 to 286).
- **"The most started ability" is not the basic attack.** With that guess the probe let a Spitter's 382 through and
  stopped its 369 and 370, the real attacks [played]. Silence needs a list of specials to refuse, not a guess of
  what to allow.
- The game's interrupt (`0x7CB610`) crashes on an enemy without an ability record: look it up first (Probe 0.1.1).

## Research before building

1. **Silence:** bugs are done (Research results so far). Bots are open: whether their guns are options, and their
   flare and drop.
2. The melee swing detection and the slash cone are built (`mods/lappland`); Blaze and Texas can share them.
3. Wolf's Shroud: placing smoke grenade clouds along her path (Smoke Mines' smoke), and the perception cut and
   forgetting while she is in them (Ascalon's and W's code).
4. The right-click pose: the Anim Log Probe (`probes/anim-log-probe`, Ctrl+M markers) with each melee weapon, right-click
   held and released: which aim events fire, which `weapon_selected` each melee weapon has, and whether melee aims go
   through `Aim_High` at all. Then whether a weapon copy can carry a `weapon_selected` of its own.
5. Her sword: a copy of the Entrenchment Tool (its package loads outside a mission without a pickup? check as Mostima's
   wand was), its model replaced by Yui's sword, the second sword at her left hand, the swing clips replaced by the two
   poses, and the blink at the swing's start. She gets it from Z (Sundial), as Mostima's wand.
6. Wolf's Path: the Dodge Probe's slide at twice the speed, and the enemies along it (a capsule along her path, as
   Lenna's and Faelynn's dash checks).
