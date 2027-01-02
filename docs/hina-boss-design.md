# Hina boss fight

<!-- diataxis: reference -->

Yui's design for the Hina boss, and how far the mod is with it. The code is `mods/hina-boss` (`src/hina_boss.c` says
what is where); the numbers are in `hina-boss.ini`. Her model is a pack of its own: without it she does not come. What the game allows is in [research/boss-ai.md](research/boss-ai.md).

## Attributes

| What | Value | State |
|---|---|---|
| Health | 40,000 | built |
| Shield | 40,000 more that count as health: phases and the win go by the two together (80,000); a phase never goes back. Refills 300 a second after 300 s without damage, against kiting | built |
| Head | 50% more damage, on at most 2,000 of one hit | built (`src/parts.h`), played |
| Arms and legs | 2,000 health each, of which half reaches her; once broken a limb counts in full. The bar shows which are broken | built, played |
| Ping | can be pinged as an enemy, up to 300 m | built, played |
| Enemies | their damage counts in full; none spawn while she is out | built |
| Gun | the playable Hina's machine gun and stats, but armour penetration 10; always in her hands, no reload, unlimited ammo | built: her own model's gun, held in both hands, with the MG-43's bullets, firing sound and muzzle flash (`src/gun.h`) |
| Side | an enemy to every character kit, and never an ally for their shields and buffs; the game's sentries and seekers go for her | built: her entity has no base, because the kits spare any copy of a SEAF. She is on the Illuminate's side (8), who are never on her planet: on 16, which no one uses, the game's own eyes passed her over (to 0.1.18) |
| Movement | does not move while shooting | built |
| Cover | every spot she picks has a clear line to her target, 0.4 m to either side as well, and a clear way there. Hidden from her as she is about to fire, she moves for a line, at most twice for a Helldiver; then she fires at the cover | built, played alone (0.1.10) |

## Her planet

| What | Value | State |
|---|---|---|
| Planet | Gehenna, in the Xi Tauri sector: a volcanic world held by Automatons, always at war, with the game's own operations | built (`src/planet.h`); name and enemy are settings |
| Her maps | always the same missions on the same maps, picked by `planet_seed` | built: the same 81 missions in several launches |
| Her entrance | 8 s after the mission's main objectives are done, 20 m ahead of the host | built; played |
| After her | extract as usual; a win is paid with the mission | built, played |
| Co-op | everyone needs the mod to see the planet; the host's machine brings her in | not tested with players |

She comes once a mission, and also if players leave optional objectives undone. A failed main objective keeps her away.

## Phase 1

| Step | Design | State |
|---|---|---|
| Opening | floats down, then sweeps the field 3 times in a 30 degree arc for each target she sees, enemies before Helldivers, to clear the field | built |
| Burst (repeats) | 5 shots with spread, then 10 s idle (5 from phase 2 on) | built |
| Dodge (while idle) | every 5 hits by players her hurt box is off and she moves very fast in a direction with no obstacle; she faces that way in a ninja's run, arms and gun swept back (0.1.8; since 0.1.16 whenever she goes fast, so in Skybound's rush too) | built. A shotgun blast is one hit, burning is none, nor are a sentry's, a guard dog's or a seeker's (0.1.19). Hits during a move count towards the dodge after it |

## Phase 2: 90% health

| Step | Design | State |
|---|---|---|
| Skybound (once, on entry) | goes to where the player stood as she set off and strikes there, invulnerable | built |
| ... it lands | throws the player into the sky and shoots them in the head; each shot 20% of max health or 25, whichever is greater, rounded up | built, with 3 shots |
| ... it misses | smoke bomb at her feet, backs off; after 10 s fires 250 shots with spread, then idles 4 to 8 s without dodging | built |
| Burst (repeats) | as phase 1 | built |
| Skybound (repeats) | when a player is in her melee range | built: within 4 m, at most every 15 s |
| Smoke at her feet (repeats) | teleports behind the player and fires with perfect accuracy; tracks only a standing or crouching player, so lying down dodges it | built: 20 shots, from 7 m |
| Smoke at the player (repeats) | comes at the player from a random direction and uses Skybound | built |

## Phase 3: 50% health

| Step | Design | State |
|---|---|---|
| Ishbosheth (opens, then repeats) | her ultimate; each hit 20% of max health | built |
| Burst (repeats) | as phase 1, with her kit's Lock & Load passive (60 s cooldown) | built: a second burst at once, then 21% more damage for 16 s |
| Skybound | as phase 2 | built |
| Both smokes | as phase 2 | built |

Between moves she idles 10 s, from phase 2 on 5 (`burst_idle2`, 0.1.18, Yui: "halve that for later phases"). Her 4 to 8 tired seconds are her rest
after the spray: no idle follows them. In Yui's fight of 2027-01-02 she went 19 to 27 s without an attack: the smoke moves found no place for her near him,
and each time she began another idle. Now they look all round him, and with no place at all she fires at once. A smoke move takes a burst's place at most every 20 s, the two in turn.

## Her arms

Her arms are bent by code to hold the gun wherever it points (`src/arms.h`), up to 85 degrees from straight ahead.

- Right hand on the pistol grip, left on the bar of the carry handle on top (0.1.8; before, it hung by the grip). Her arm is short: the chest is
  turned 32 degrees, left shoulder forward, for it to reach past her face.
- Both hands keep their places on the gun. The chest takes 35% of its turn and the head 70%.
- Each shot kicks the gun back 3 cm.
- A round leaves along the barrel. The log gives, for each volley, how far the gun was off its rounds a frame earlier.
- Ishbosheth fills its fan at once: a round for each third of it in turn, 30 degrees to each side, while her gun stays on her aim (0.1.19), as her
  playable kit's. Before, the gun swung from side to side, which Yui had not asked for.
- The trooper's own weapon is hidden and its headlamp is off, which lit up her smoke.
- `test/arms_test.c` checks the reach, the bone lengths and the hands over the whole range.

## Her hair and wings

Her hair and wings swing by themselves (`src/swing.h`, 0.1.20): 20 joints in strands (ponytail, two side tails, the long
hair in two halves, two front locks, the ahoge, two wings). Each joint is a rod on a spring, late when she moves and blown
back by her speed; it turns no further than its cone, hair hangs when she nods and stays off her back. The numbers are in
`hina-boss.ini` (`hair_*`, `wing_*`; `hair = 0` or `wings = 0` turns one off).

- The joints are the SEAF skeleton's 16 face joints and the first four of its cape: her model has no use for them.
  `tools/hina_hair.py` moves them into her hair and wings in the finished pack, weights the vertices and writes
  `src/swing_rest.h`. **Run it again after every new Blender export**; its output stays on the PC like the pack.
- The mod writes all 20 each frame, swinging or not: left alone they would play the trooper's face. So the new pack needs
  mod 0.1.20 or newer. The new mod with the old pack does no harm, nothing of her is weighted to them there.
- It is the mod's own spring, not the game's jiggle bones (`docs/research/jiggle-bones.md`).
- Looks only, so every machine swings its own.
- `test/swing_test.c` checks one joint. In game (2027-01-02, two minutes of phase 1): hair streams behind her in a dash and
  settles, no tearing, no crash. A wing claw can still show through the long hair. Later phases were not looked at.

## Co-op

Built, and tested in a simulated lobby only (`mods/hina-boss/test/lobby_test.c`). No real lobby has played it.

| What | How |
|---|---|
| Who runs her | the host. If the host leaves, the next host goes on from the health and phase it last heard |
| Her targets | every Helldiver, with all her moves |
| Her shots | each machine fires the same volley from one shared seed; each player is hurt by their own machine's copy |
| Hits on her | each machine counts its own player's and reports the sum to the host |
| A round through her | one hit among her body, head and broken limbs, and one more in each whole limb it passes, never more than that limb's health. The game reports each part, so an Orbital Railcannon's 10,000 would otherwise come six or seven times |
| Her limbs | their health is the host's; which are broken is in the shared row, so a late joiner and a new host have it |
| Skybound's throw | done on the machine of whoever she catches, which answers the host |
| Health bar | a shared row, so a late joiner sees it too |
| Reward | each machine pays its own player; nobody who joins after the win is paid |

## Open

- Poses for the strike and the smoke throw, by Yui. `src/arms.h` writes her chest, neck, head and arms each frame, so an animation of those needs it to let go first.
- Her health is the same for one player or four.

## End

The players win at 25% health left.

| Reward | Amount | State |
|---|---|---|
| Medals, in place of EXP and Forge Credits | 25 | built, paid in play |
| Requisition | 50,000 | built, paid in play |
| Samples | 50 common, 25 rare, 15 super | built, paid in play |
| Lock & Load | the passive as a permanent mod, not upgradable | built: Shared Mods 0.6.0 |

The reward rides on the mission's own report (`kitbase/kb_wallet.h`, amounts in `src/reward.h`): HellForge's backend saves every `lootedItems` list in it.

- It is paid when a mission ends with a report, won or lost. Leaving through the menu sends none, and the win waits for the next report.
- An entry counts at most 10,000, so 50,000 requisition is five entries.
- A profile holds at most 50,000 requisition, 500 common, 250 rare and 100 super samples, 250 medals. The rest is lost. No Resource Caps raises these limits.
- Forge Credits do not count in the report. She can drop real piles (`reward_piles`, off) and they can be picked up, but the game reports only piles that level generation placed, so they pay nothing.
- EXP cannot be paid: the backend works it out itself.
- HellForge pull request #527 would allow paying at once, without a report.

## Her own mission (idea, 2026-12-29; nothing built)

One fixed mission on Gehenna with her icon on it, in place of her arrival after any mission's main objectives.

Yui's design: a fixed drop, a way through a dungeon to her, and extraction at the drop, so the players go there and back. On the way back
enemies start to spawn and chase the players.

Proposed, not decided: drop on the extraction pad (the game places it, and the drop point can be set); 3 or 4 rooms of fixed enemies on the
way in, each door opening when its room is clear; "Defeat Hina" as a primary objective, which holds extraction; chasers spawned behind the
players only; players brought back at the last cleared room.

To find out first: whether placed units stop players and bullets, and whether enemies path through the rooms. Then her icon on the mission.

Yui, 2026-12-29: use Blenheim Palace (Woodstock, Oxfordshire) as the reference for the place; the Blue Archive wiki gives it as what
Gehenna's campus is based on. First plan on it: `gehenna-dungeon-plan-v2.png` (proposed, not decided).

Checked in game, 2026-12-29 (bridge, `run/site.c`):

- A unit placed with WorldSpawnUnit is solid: it stops rays, and a Helldiver running into it. Seen with the base cabin
  `20469ef404e2d1ed`; six of them side by side make a wall. Not checked: bullets, enemies' paths round it.
- The drop point can be anywhere on the map, off the play area too (the lava on place 14).
- Five of Gehenna's 81 missions scanned (planet 264, `planet_seed` 1). Open dry ground of 144 x 144 m that is flat: none.
  Place 4, difficulty 4 (type 24, seed 748c2d10) has three towns on level ground; about 320 x 255 m around (-32, -255),
  190 x 190 m around (-97, 289) and 130 x 130 m around (192, 192), with streets and buildings. In the first, 144 x 144 m has its ground
  within 0.4 m; the other two were only seen on the scan.

### A blank map instead of a generated one (Yui's idea, 2026-12-29; read from the code, nothing tried)

- A mission's map is made by a list of named steps, run one after another (built by game.dll+0xC1A310, run by the dispatcher around
  +0xC16D37): routes, objectives, extraction and outposts, heights (`generate_subregion_heights`), cities, stamps
  (`place_all_subregion_stamps`, `spawn_stamps`), terrain, scatter, then the navmesh (`setup_navmesh_geometry`) and the minimap.
- No finished flat map was found. The developers' list for a hand-made level is still there (+0xC3AA00, `load_testlevel`), but the level
  it names, `content/levels/asset_preview_levels/desert_style_test`, is not in the game's archives.
- So: leave out the steps that shape and fill the ground, and keep the ones for extraction, terrain, navmesh and minimap. Pieces put
  in before `setup_navmesh_geometry` may then be walked on by enemies (floors, stairs).

Tried the same day and it works: see `probes/blank-map-probe` (branch `blank-map`). The whole map flat and empty, and enemies path round
placed walls that have a navmesh cut.

### Our own extraction (played by the bridge, 2026-12-29, alone, on the blank map)
Yui: "the extraction is just a stratagem with a fix position we could just replace it with our own". It works:
- `generate_extraction_locations` left out as well: the compound in the middle (that was the extraction) is gone, the mission still loads.
- `ActivateStratagemBeacon` with element -1 and our place (the bridge's `run/extract.c`):
  - stratagem 7 (Extraction Beacon) puts the beacon there with its blue beam, but no shuttle had come 5 minutes later;
  - stratagem 148 (Extract) sends the shuttle itself, at once. The second one called landed after about 20 s, 15 m from the place asked
    for, and waited. Walking up the ramp boards it: "Extraction complete. Pelican 1 beginning ascent."
- It does not ask whether the objectives are done (ours was at 30%), so our mod decides when it comes: after Hina.
- **To fix:** the shuttle starts below the ground. The first one stayed there, hovering 500 m down with the right target (behaviour 202,
  stage 8). Next try: spawn HF_ENTITY_PELICAN_GUNSHIP with a start pose in the sky and the landing place at context +0x610, as
  HellForge's spawn_pelican does for the transport Pelican.
- Not seen: the results screen (a mission started by the bridge always stops in the take-off shot), co-op.

Fixed the same day: spawned from the sky (300 m south, 150 m up) the shuttle lands 0.4 m from the place, about 16 s later.

### Rough version (2026-12-29)
`probes/gehenna-dungeon`: the whole of floor plan v2 in cabins, the way there and back, the beam, chasers and the shuttle. Its README says what
was played. For Hina's part: she has to wait in the Great Hall and the way back has to start when she is beaten, not on entering.

0.2.4: the cabins are gone (Yui's call): our own stone wall and pillar on two of the game's solid boxes, put in while the map loads. See the
probe's README for how, and the joint the box needs.

### The game's own walls (looked at in the court, 2026-12-29; Yui: "find some wall asset ... or paint it texture onto our walls")
- Any of the game's props can be had by listing it in a data spec's own package: the unit, its `physics` and `bones`, its materials and their
  textures, all as `include` (HellForge builds it from each player's copy). HellForge's `load_package` refuses the game's packages.
- `il_ruin_*`, the temple ruins, look like a ruined palace: plaster with gold inlay. Walls a22dd0117b5deff2, 66aff1c7fbe94d9a,
  88bd8301d3b26183, round d35385898fa52868; column a13037034d7a45eb; roof arch eaebd42df6990207; dome 5a69570376f90db7. About 40 MB of
  materials for the set. There are also trims, stairs, floors, a brazier, statues and broken versions of most.
- The game's materials on our wall model: drawn, but they are sheets of ornaments made for the pieces' own UVs, so they repeat like wallpaper;
  some come out black or red. Not worth it as they are.

### The palace look (2026-12-29; Yui sent a picture of Gehenna's front: "a victorian era feel to it, so probably the arch set would suit best")

Our own pale stone palace: a portico with six leafed columns and a gable on the Great Court, arched windows below and square ones above (some
lit), a balustrade on every roof edge, round archways in the passages, an arcade of five columns down each side of the Great Hall. The game's own
arch set was tried in our stone and is too alien. Details: `probes/gehenna-dungeon/README.md`.

### One place on her map (0.3.1; Yui: "the game seems to have fixed map for each mission node can we do the same")

The dungeon is the mission of place 4 at difficulty 4 only; the other three of that difficulty are ordinary again (410 played: normal map). The
places stay as they are because `planet_seed` fixes her planet's missions. In the dungeon Hina Boss 0.1.7 does not bring her in after the objectives.
The game's minimap draws the palace's walls by itself.

### Her gun's own sounds (Hina Boss 0.1.13; played alone, 2027-01-01)

Yui's three recordings, in the game's sound engine at her gun (`src/sound.h`, the way Ascalon's clash plays): with direction and distance, under the
game's volume sliders. Each is a 16 s burst, its steady middle repeated (`tools/hina_gun_sounds.py`), and its own ending. The burst runs from a volley's
first round to its last, whether a round in between leaves her gun or not (0.1.11 cut out at each gap), then fades under the ending.

- Recordings 1 and 2 open with the skill's own sound, its tail to about 1 s, and the stop begins at 1.6 s: only 1.04 to 1.55 s is repeated, in stretches
  of 4 to 6 shots, never the same twice running. Repeats from 0.25 s (to 0.1.13) and 0.61 s (0.1.14) brought some of the opening back (Yui heard both).
- Yui's picks: recording 1 for Ishbosheth, 2 for the 250-round spray; 3 for the rest, single head shots too.
- The WAVs are not in this repository (`mods/hina-boss/sounds/` is ignored): whose they are has to be settled before a release. Without them the MG-43's sound
  plays. Settings: `gun_volume`, `gun_heard`.
- Recorded from the game and matched against the files: up to 0.99 alike, Ishbosheth's 10 s and the spray's 12.5 s unbroken, endings in place. As made they were 13 dB over the
  MG-43 in the Great Hall; now about -18 dBFS against its -26.
- Not heard by a person yet; not seen: co-op (each machine plays them for the rounds it shows).

### Lock-on weapons (Hina Boss 0.1.13; played alone, 2027-01-01)

Yui: "lock on weapon doesnt work on hina, probably because she still count as a seaf". She has been an entity type of her own since she could be
fought, but her health record was a copy of the trooper's, size class (+0x28) included: 0, a soldier's, that no lock-on weapon lists. `SetSize` gives
her own record class 2 (a Devastator's size) on every machine, and 0 again once she is beaten in the dungeon.

- Seen: the P-33 in guided mode locks fully and holds on from 7 to 30 m. Closer than about 5 m, with her overhead, it hardly does.
- The P-33's unguided mode locks nothing, whatever the enemy. The class is the mod's own; the guided mode was set by a bridge test snippet.
- Not seen: a missile fired at her, other launchers, co-op, and what else in the game reads the size class.

### Pillars, and the crash in a long fight (Hina Boss 0.1.10; played alone, 2026-12-31)

Yui: "crashed while fighting, also noticed hina got blocked by the pillars because the point she picked didnt have clear LoS to the player".

- The crash (wwise_pluginw64_release.dll+0x53892): every shot of hers made a new sound source on her unit, and none was given back; a unit's list
  of them breaks after about 1000. Now one is made and kept (`KbSoundObject`, `kitbase/kb_gunfx.h`). See research/game-notes.md.
- Measured in the hall: 0.1.9 went from 46 to 159 sources in 12 s; 0.1.10 stayed at one per object through 98 bursts of 60 rounds (13 minutes).
- Spots: 48 stops with the Helldiver put behind the columns by turns; the line to them cleared the columns by over 0.75 m in 46.
- Not seen: co-op.

### Roofs, and respawns kept inside (dungeon 0.6.0; played alone, 2026-12-31)

Yui: "player can get stuck between walls when respawning ... cover the dungeon up with roofs, spare only the areas that are planned to have open sky
like the yard, and always fix the player to spawning inside the dungeon".

- Open to the sky, as in floor plan v2: Great Court, Kitchen Court, Stable Court. Every other room and passage has a coffered ceiling at 9.5 m; the
  Great Hall's middle has upper windows and a vault, 16.7 m at its crown (Skybound throws a Helldiver about 9 m up).
- Solid: 95 of the game's two boxes, laid flat or standing on the arcades, with nothing of their own to see (`kRoof`).
- A respawn lands in a yard: the Kitchen Court from the rooms of the way in, the Stable Court from the Great Hall on, the Great Court from itself. The
  host's choice is changed before it goes out, a steered pod is held 5 m from the yard's walls, and a Helldiver that still ends up off the ground plan or
  on a roof for 1.5 s is put into the yard.
- Supply and sentry pods called in a roofed room pass its roof and land on the floor. Orbitals and Eagles hit the roof.
- Seen: a pod steered hard sideways, two pods through a roof, the fight's first phases under the vault, a bot walking out of the library through its
  archway; 85 fps in the Great Hall. Not seen: co-op (a joiner's own pod), Skybound under the vault, the chase under the roofs.

### She waits in the Great Hall (Hina Boss 0.1.9, dungeon 0.5.0; played alone, 2026-12-31)

The dungeon's host calls Hina Boss's `hina_boss_den(spot, box, wake)` every frame (`src/den.h`): she stands at the south end of the hall, wakes when a
Helldiver comes in or a player hurts her, and keeps every spot, dodge and strike inside the hall. Until 0.1.20 she stayed there beaten, on no side,
so the chasers and she leave each other alone. Then the objective is done and the way back begins; the chasers start 8 s later. If she cannot come,
the way back begins on entering, as before.

0.1.21 (2027-01-02), as Yui asked:

- Beaten, in the dungeon and outside it: 0.4 s, then a leap 9 m back from the nearest Helldiver in 0.75 s (`WonFrame`), a smoke going off where she lands, and half a second later she is gone. The bar says DEFEATED for 5 s.
- The whole hall is hers (dungeon 0.6.1 with this or newer; an older Hina Boss keeps the room between the arcades). She passes the arcades by the middle of an arch only (`src/den.h`, `DenNext`): the masonry over the columns stops no ray, so rays alone would send her through it. Glides and Skybound's rush both go round by an arch; dodges stay on one side.
- `test/den_test.c`: 200,000 ways through the hall, none stuck, 19 brushing a column. In game, five minutes: she hovered and shot in an aisle and crossed the arches; the win as above, then the way back began. Skybound through an arch and the leap in co-op were not seen.

- Gehenna's falling fire reaches the hall and hurt her while she waited: only players' hits count until she is awake.
- The ground is looked for once when she comes down: far from the players it has no body, and she sank with her own bob.
- The objective's texts are set on the way down too: a start seconds after reaching the ship left it with the donor's "Collect samples".
- Seen, with 4000 health and a weak gun: waking, all three phases, the win, the objective, the chasers, the shuttle landing. Not seen: the fight at
  full strength in there, boarding with this version (the bridge's player does not shoot, and the chasers held it off the ramp), co-op.

### Her own objective (0.4.0; played alone from the war table, 2026-12-30)

"DEFEAT SORASAKI HINA", with an icon of its own, stands in the mission's list; done, extraction opens; after boarding: Mission Completed, three stars, 800
requisition and 4 medals. (Until 0.5.0 it was done on entering the Great Hall.) The host spawns the donor's entity once the walls
stand; an objective that is not in the mission's row counts as a main one, so no row is changed and other missions keep theirs. (Before, the only
objective here was the Objective Test probe's "Run 100 metres"; without it done the results said Mission Failed.)

- Icon: definition +0x40, a data spec `icon` with `"prepare": "image"` (white on clear). `auto` is drawn green.
- **Open:** the results screen shows the objective as an empty hexagon. It reads the same +0x40 (game.dll+0x19C52B4) and was as empty with the game's own
  icon, so the picture is not the cause. Not known: whether an ordinary mission shows one (the control run never got aboard the shuttle).

### Mocap for her (Yui, 2026-12-30: "i have an animation pack from rokoko ... can we use those for hina")

Works: 13 of the Rokoko clips put on her skeleton (`tools/hina_mocap.py`) keep her proportions. Proposed, not decided: Regular_Medium waiting in the hall, Rise_01
intro, BigFrontKick for Skybound, GiantEnergyBlast for Ishbosheth, MagicExplosion for a phase change, KnockOut_Loser when beaten. To do: write them as clips
of `animations/hina.json`, and have `src/arms.h` let go of her upper body while one plays.

### Her bar (0.1.16; seen in game in all three styles, 2027-01-01)

Yui: "ask agy for some healthbar graphics this one looks plain". Antigravity made three frames on flat green and two fillings with its image model;
`tools/hina_bar.py` cuts them out, lengthens the plain rails so the ends keep their shape, and writes `mods/hina-boss/bar/*.rgba` (the originals are
on the PC in `claude-tools/hina-bar`). Of wings and horns, military plates and violet crystals Yui took the plates (0.1.18; the others are left out). `bar_style = 0`: the plain boxes.
The fillings keep their own proportions (0.1.17; squashed to the bar's height they had lost their texture, Yui): a strip each, its detail brought out,
repeated with its mirror image; the health's streams along at 24 units a second. Styles 1 and 3 seen in game with them.

### The dodge's run (0.1.8; Yui: "naruto style running, we could use that for her dodges")

The pack has no such run (Mixamo and HumanIK folders searched by name), so it is made by code: `tools/hina_poses`. The legs and lean are the clip `run`, started
by the event `yui_run` on her own unit on each machine (the engine's trigger, not the networked call); the arms are `kRun` in `src/arms.h`; `src/run.h`
decides when. Others than the leader go by her speed (over 14 m/s, not during Skybound).

- A looped clip shows its time 0, which is always the rest pose, once a turn: she flashed upright. So the clip is 12 turns long, 3.84 s.
- Measured in game (her head over her hips, 60 times a second, seven takes): in 0.05 s, out in 0.1 s, steady between. A dodge is 0.3 s long.
- Not tested: co-op with players.

## Her faction (planned, Yui 2027-01-02)

The dungeon waits. On Gehenna she holds a bot stronghold; her troops fight the Illuminate (Shete and Siemnot of the same sector are theirs) and the
Helldivers. The missions stay bot missions underneath, which brings the fortresses. Only on her planet.

- **Troops:** two Sukeban (aplaybox, by 白糕汤姆一世; SMG and HMG), rounded up by Hina. Their Bip001 skeleton is within 4 cm of hers, so
  `tools/troop_mesh.py` (FBX to arrays) and `tools/troop_pack.py` (on the PC) move them onto her joints in a copy of her unit: her skeleton, hit boxes
  and animations serve them. Read back and posed outside the game; not seen in it yet. Packs stay on the PC (`claude-tools/hina-troops`).
- **Tank:** Toramaru (Sketchfab, VuckyZ, CC BY-NC-SA 4.0), rigged: hull, turret, barrel, wheels.
- **How they fight (Yui):** as the SEAF do. `mods/hina-troops` 0.1.0: the trooper's AI and state machine; the SMG girl has an SMG-37 Defender, the HMG girl an
  MG-43, both entities of their own in our gun models (`tools/troop_data.py`). The trooper's clips hold each joint's place as well as its turn, and his
  bones are longer, so the mod puts the chibi lengths back every frame and keeps the turns (`Pose`). Data builds with HellForge's command line; not run in the game yet.
- To find out, in this order: who shoots whom (HellForge's roster code has 8 as the bots' side, `HER_SIDE` is 8), her place in a stronghold, how many troops.
- What others than players do to her has to count for less: in the last test they did all of it (`enemy_share`).

