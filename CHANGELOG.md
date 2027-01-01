# Changelog

## 2027-01-01: Shining 0.34.0 (for HellForge 0.5)

### Shining 0.34.0

- New: her loadout. A LOADOUT page in Companion options (F6) picks her primary, support weapon and backpack for her next drop.
- Support weapons: she takes it in hand against medium and heavy enemies and goes back to her primary for small ones. The Laser Cannon, Quasar Cannon, Railgun, Epoch, Arc Thrower, Anti-Materiel Rifle, MG-43 and GL-21 are tested on her. She holds the trigger of weapons that charge or build up, and uses her primary while a Quasar Cannon cools down.
- Backpacks: a Shield Generator Pack shields her, a Guard Dog or another drone fights beside her, and a Supply Pack has her hand a box to a Helldiver who is low on ammunition.
- With `upgrades = 1` her primaries are bought for medals at the prices of their warbond pages; a support weapon or backpack is hers once its stratagem is.
- Gear and stratagems from a premium warbond, the Superstore or an edition are hers only if you own them. They say PREMIUM on her pages until you do.
- She sees bosses added by other mods that she could not see before, and counts a boss as a big target.
- Co-op is built in and not yet tested with other players.

## 2026-12-27: Shining 0.33.0 (first release, for HellForge 0.5)

### Shining 0.33.0 (first release)

- First release: Shining from Arknights as a companion, not a kit. She is a squad member the game runs: she drops in beside you in her own hellpod at mission start, follows the squad, fights, and heals with her stim pistol.
- Healing: a dart heals a hurt Helldiver, and she heals herself. With her kit a dart gives 42 health by default.
- Skills, used by themselves: Creed (+67% healing for 20 s), Auto Protect (a barrier bubble on the Helldiver she heals) and Creed Field (+40% healing and +600 armour rating for allies near her, shown as a barrier with rising stars).
- Companion options (F6): pick the four stratagems she calls, with the game's own icons and a search box. Offensive ones go on the thickest group of enemies she can see, defensive ones beside her when enemies close in, supply ones beside you. She can also call Resupply, and Reinforce for a Helldiver nobody has called back. Her picks are fixed for the mission.
- Upgrades (second page of F6): her promotion, her three skill masteries and her stratagems are bought with the game's own currencies, at the game's prices and her Arknights costs. Her trust grows with her kills, full at 1,000. `upgrades = 0` in shining.ini gives her everything from the start.
- The roster at the right of F6: Shining, No kit (a plain companion with the regular stim and her health) or Off.
- She has a row in the game's squad list (her tag, her health) and her tag on the map.
- When she is down, your Reinforce brings her back and takes one reinforcement.
- She presses the second button of a two-button bunker door: stand at one button and hold it.
- The mission counts her as one more Helldiver for enemy numbers and reinforcements.
- She wears the SEAF medic's body: no character model is included.
- Co-op is built in and not yet tested with other players.

## 2026-12-26: Macchiato 0.1.27 (first release, for HellForge 0.5), Lemuen 0.1.23 and Alva 0.2.17

### Macchiato 0.1.27 (first release)

- First release: Macchiato's kit from Girls' Frontline 2 (Makiatto, WA 2000), a sniper who freezes her target solid and breaks it with one shot.
- Cold Precision Shot (Z): her next 3 rifle shots hit harder and chill what they hit. Enough cold makes an enemy Frozen: slowed, then held in place.
- Professional Tactics (X): a staggering shot, and protection from the next explosions.
- Absolute Mental Defense (C): a frost barrier around her. While it stands she shoots and chills any enemy that picks her as its target, and whoever breaks it is frozen solid.
- A Frigid enemy only takes damage from an explosion or from her shot on a weak spot, for 8 times the damage. It shatters, and the damage shows as a number.
- Battlefield Insight (passive): her rifle's shots on a Frozen or Frigid enemy pierce 3 levels more armour.
- More cold on an enemy that is already frozen keeps it frozen.
- Her WA 2000 is in the armory as a primary: heavy armour penetration, its own model and magazine. Her skills also work with any sniper, marksman or anti-materiel rifle.
- Optional: a key that puts her WA 2000 in your support slot, so you can keep another primary. It has no key until you give it one on the options screen (F9).
- T-Doll body: 1.5 times a Helldiver's health and twice the stamina. Running her stamina dry sets off a Hellbomb on her (a switch in the settings).
- An enemy and its parts count as one enemy for her cold.
- Co-op is built in and not yet tested with other players.
- WA 2000 model by DaLivelyGhost (CC BY 4.0), fitted to the game's rifle.

### Lemuen 0.1.23

- New: pings mark. An enemy you ping with the game's own ping key is marked at once, and a squadmate's ping marks it for her too. Pinging it again while the ping still shows takes the mark away. Switches in lemuen.ini (`ping_mark`, `ping_friends`, `ping_again`); `mark_auto = 0` leaves pings as the only way to mark.
- Fixed: an enemy and its parts get one mark, not two. A part belongs to the enemy it is attached to, so two enemies of a kind standing side by side no longer swap or share marks.
- Fixed: Honesta Missio (X) holds enemies it used to miss: a tank's hull, and the enemy nearest her crosshair when the shot line passes through a gap (`hull_health`, `s2_assist`).
- With 16 or more kits installed, she shows in the character picker.

### Alva 0.2.17

- Fixed: enemies no longer thaw while they stand in her cold. More cold on a frozen enemy keeps it frozen.
- Changed: a frozen enemy is held in place, as Macchiato's are (Frozen Hold on the options screen, F9; `hold_share` in alva.ini).
- With 16 or more kits installed, she shows in the character picker.

## 2026-12-24: No Resource Caps 0.2.0 (first release, for HellForge 0.5)

- First release: hold up to 9,999,999 requisition, common, rare and super samples, and medals each. The game's own limits are 50,000, 500, 250, 100 and 250.
- The limits are in no-resource-caps.ini, one a resource, up to 2,147,483,647 (the most the game can count).
- The balances at the top of the menus make room for the bigger numbers, and samples show past 999. `wide_numbers = 0` turns that off.
- Before you turn the mod off, spend down to the game's own limits: without it, whatever is over is lost the next time you earn or spend.
- For your own profile only, so it works in co-op whether or not others have it (not yet tested with other players).

## 2026-12-22: Thunderstorm Weather 0.2.1 (first release, for HellForge 0.5)

- First release: thunderstorms as part of the game's own weather. One mission in four gets one, on any planet. It comes in like a sandstorm or a blizzard: the sky darkens, rain sets in, "Thunderstorm In Progress" shows under the compass, and after a few minutes it clears, to return later.
- While it lasts, lightning strikes around the Helldivers in bursts and chains to what stands near. It hits Helldivers and enemies alike. A bolt about to land near you shows first as a thin bolt, so you can dodge it.
- In a mission that gets the thunderstorm, it takes the place of the planet's own storm. In the others the planet's weather is unchanged.
- Settings in thunderstorm-weather.ini: how often, how long, rain or a dry storm, the bolts, their damage and warning, and the thunder's volume.
- Co-op is built in and not yet tested with other players. The host's settings count, and every player needs the mod.

## 2026-12-22: Hoshino 0.5.79

- New: two guns in Assault. With her pistol in hand and the Iron Horus stowed, her primary goes in her left hand and fires too: its own rounds, fire rate, sound and muzzle flash, from its own magazine. While she aims or fires, her left arm holds it out beside her pistol.
- New: TURNS or BOTH on the weapon menu, with her pistol in hand. TURNS: the guns fire in turn, a click each, her pistol first. BOTH: both fire on every click.
- Reloading her pistol, or Tactical Suppression (Z), fills both guns. Z's high explosive rounds cover both.
- New: an "Assault: Two Guns" section on her options screen (F9): turn the second gun off, keep it from firing, or adjust how it sits in her hand.
- Changed: Handgun Rapid Fire's blast goes off where her last hit landed and pierces heavier armour (penetration 6, was 4), so it hurts War Striders and Factory Striders. If her last target is dead, it goes to a living enemy near where she last hit.
- Changed: she holds her pistol with a proper pistol grip.
- Fixed: Concentrated Breakthrough (C) with a support weapon in hand now stows the Iron Horus.
- Co-op is not yet tested with other players. The left gun in her hand, its sound and its flash show only on your own screen for now.

## 2026-12-20: every character kit but Lappland (Alva 0.2.14, Ascalon 0.7.11, Destroyer 0.2.19, Executor 0.3.10, Exusiai 0.3.11, Faelynn 0.4.11, Hina 0.1.7, Hoshino 0.5.37, Koleda 0.5.24, Lemuen 0.1.20, Lenna 0.3.10, Leva 0.6.9, Loreley 0.1.22, Mostima 0.3.15, Vector 0.2.12, Voymastina 0.4.12, W 0.9.4)

- Co-op: a joining player's kit now gets its explosions, projectiles and stuns (the host makes them for that player), and every player sees a kit's explosions. Not yet tested with other players: please report what you see. Kills made this way count for the host.
- What an enemy wears or holds (a jump pack, a backpack) and enemy turrets count as enemies for her skills. SAM sites and CCTV cameras are left alone.
- With many kits installed together, every kit's hit effects (damage bonuses, guards, her hits counted) switch on. Past 16 kits some did not.
- Alva, Destroyer, Executor, Hina, Lemuen, Lenna, Leva, Vector, Voymastina and W: a SKILLS button on her page of the options screen (F9): her portrait and a short line on each skill and passive, with your own numbers and keys.

## 2026-12-20: Exusiai 0.3.9

- New: Fire On Key (options screen, F9 > Exusiai > Advanced > Charging Mode). A full charge waits for her Charging Mode key (Z) instead of going off with your next burst. Off by default. Thanks to ElectroDasher for the idea.
- Fixed: Shooting Mode's two guns copy your primary again for guns whose round comes from their ammunition, and for laser (beam) primaries such as the LAS-22 Shear, where they used to fire slow counter-sniper rounds. A beam's guns deal its damage per shot, with its armour penetration.
- Changed: when your primary's round cannot be fired by the guns, they fire a round carrying its stats that lands with a small Orbital Gatling shell blast (for looks only, no damage), instead of Liberator rounds.
- New: a SKILLS button on her page of the options screen (F9): a short line on each skill and passive with your own numbers.

## 2026-12-20: Lappland 0.8.2 (first release, for HellForge 0.5)

- First release: Lappland's kit from Arknights for your Helldiver, a Lord whose swings reach out and whose hits silence. No character model included. It needs HellForge 0.5. Co-op handling is built in and not yet tested with other players.
- Her swords (Z): her two swords in her hands, in your sidearm's place; Z again puts them away. Her trait, talent and skills also work with any other melee weapon.
- Lord (passive): each melee swing also sends a black crescent along your aim: 554 damage, medium armour penetration, to every enemy it sweeps within 15 m.
- Spiritual Destruction (passive): an enemy her swing, slash or dash hits is silenced for 5 s: no call for reinforcements, summon, leap, charge or spit, only its plain attacks. A mark shows over it.
- Sundial: charged by 30 of her hits, then on until she dies: +70% melee and slash damage, and 40% of the hits on her cancelled.
- Wolf Spirit (X): charged by 17 of her hits: 20 s of +120% damage, 2 crescents a swing, and her hits through any armour.
- Wolf's Path (C): a step of 10 m the way you look, through enemies. Everything within 10 m of her way is cut for 600 through any armour and silenced, and no hit lands on her meanwhile. Cooldown 12 s.
- Wolf's Shroud: with a melee weapon in hand, right-click just before a hit lands to parry it: the hit does nothing, the attacker is stunned, and for 6 s she leaves smoke where she goes. In her smoke enemies see her 85% less far and lose her.
- HUD: her skills beside the stratagem list, and the silence mark over enemies. Her numbers and keys are on the character kits' options screen (F9). The HUD needs Bingus Shared Loader and HD2Runtime.
## 2026-12-19: Faelynn 0.4.9

- Fixed: her gas immunity no longer reaches you when another character kit is picked (or when Gas Immunity is off). It used to put Advanced Filtration in the helmet's passive slot at every mission start; now gas statuses (gassed, confused) are refused and gas damage is cancelled on her alone, only while she is the picked kit. Turning Gas Immunity off in F9 takes effect at once. Thanks to ElectroDasher for the report.
- Co-op: a Faelynn player is spared gas on every machine of the lobby, whichever kit the other players picked (every machine needs the mod, as HellForge's mod sync ensures).
- New: a SKILLS button on her page of the options screen (F9): a short line on each skill and passive with your own numbers, and a demo clip under each.

## 2026-12-15: Loreley 0.1.20

- The T-Doll body's Hellbomb and low-stamina warning now work: running her stamina dry sets it off, and her HUD warns first. In 0.1.19 neither happened.
- Her own Hellbomb gets through: Joint Immortality and Flawless Blaze no longer save her from it. Helldivers near her keep theirs.

## 2026-12-15: Loreley 0.1.19

- T-Doll body: 1.5x health and 2x stamina. Running her stamina dry sets off a Hellbomb on her (a switch on the options screen, F9); her HUD warns first, as her stamina runs low.
- Her fire no longer sets Helldivers alight: no burning on you or your squad from her rounds, her burning ground or the Ranger.
- Her rifle comes out and goes away almost at once.

## 2026-12-15: Loreley 0.1.18 (first release, for HellForge 0.5)

- First release: Loreley's kit from Girls' Frontline 2 for your Helldiver, a rifle support who sets the field alight. Solo or host; no character model included. It needs HellForge 0.5.
- Searing Brand (Z): her own bolt-action anti-materiel rifle in hand: 2000 damage a hit, 3 rounds a magazine and 15 in all, refilled by ammo boxes. Its hits set enemies on fire, and each shot racks the bolt with its own sound. Z again or another weapon puts it away; cooldown 30 s.
- Red-Bound Declaration (X): a burst of incendiary rounds from her, aimed at the enemies in sight within 30 m and sprayed around her. Cooldown 15 s.
- Dolorous Grace (C): a fire blast and burning ground where she aims, and Ranger Mk.II left there for 40 s, pulsing fire on the enemies near it; C again moves it. She and the nearest Helldiver each survive one killing hit. Cooldown 60 s.
- Searing Flame fills as her fire burns. Full, it gives Glowing Embers for 10 s: stronger skills, and burning ground (Incineration) where Red-Bound Declaration hits. Enemies on burning ground take Overburn damage that spreads and burn harder.
- Queen's Largesse (passive): rifles hit 10% harder in her hands, and Flawless Blaze cancels up to 3 hits every 10 s on her and the Helldivers within 20 m. Helldivers near the Ranger take no fire damage.
- HUD: her skills beside the stratagem list, her Searing Flame and buffs at the bottom. Her numbers and keys are on the character kits' options screen (F9). The HUD needs Bingus Shared Loader and HD2Runtime.

## 2026-12-09: Ascalon 0.7.9

- War Striders now lose track of her while she is hidden, like other enemies.
- While hidden with the shimmer on, her weapons and gear shimmer with her instead of vanishing, so you can still see your gun in first person.
- When she is not hidden (a backpack on or a support weapon in hand), she is drawn as normal, with no shimmer.
- Her melee swings now look faster while she is hidden and during Descent, matching their faster timing.
- Options screen (F9): the character list scrolls with the mouse wheel. "Hidden: Gear Not Drawn" is now "Hidden: Gear Too", and the SKILLS page says Descent widens the radius her strikes reach, not her swing.
- Thanks to ElectroDasher for the report.

## 2026-12-07: Koleda 0.5.22

- The FRV Sinveiler is now a car of its own: a new body and wheels over the M-103 FRV, which drives, seats and fights as before. The wheels turn and steer with it, the lamps glow and the tail lights are red. Koleda sits a little smaller while she drives it, so she fits under the roof.
- New: a SKILLS button on her page of the options screen (F9). It shows her portrait and a short line on each skill and passive, with your own numbers filled in, and her keys as you set them.
- Credits: the car is "Cyberpunk car" by 4d_Bob (CC BY 4.0).

## 2026-12-07: Orbital Thunderstorm 0.2.0 (first release, for HellForge 0.5)

- First release: a new stratagem, Orbital Thunderstorm (Left, Right, Left, Right, Down, Up, Down, Up), one use per mission. A lightning storm over 40 m around the beacon for 30 seconds.
- 10 main bolts (3000 damage) and 30 smaller ones (1000) strike at random spots in bursts, each where it meets the ground, a rock, a roof or an enemy. Armour penetration is the Orbital Railcannon Strike's. Each blast chains lightning to what stands near it (400 and 200 damage).
- Each bolt is drawn from the sky, thick for the main ones, with its own thunder. The sky goes dark while the storm lasts, and each main bolt lights it for a moment.
- It hurts Helldivers too, as every strike does. No voice lines and no smoke shell on the call-in.
- Every number, the darkness and the thunder volume are in thunderstorm.ini. Solo or host; other players see the bolts only if they run the mod too.

## 2026-12-06: Hoshino 0.5.35 (first release, for HellForge 0.5)

- First release: Takanashi Hoshino's kit from Blue Archive for your Helldiver, the Abydos Foreclosure Task Force's president. Solo or host; no character model included. It needs HellForge 0.5.
- The Iron Horus: a folding shield on her back that comes up whenever she holds a one-handed weapon, and she holds every weapon in one hand. It folds onto her back when stowed.
- Tactical Suppression (Z): her magazine refilled and every round high explosive until she reloads (150 damage, armour penetration 5), with a 300 shield for up to 30 s. Not on sidearms. Cooldown 30 s.
- Strengthened Defensive Stance (X): the Iron Horus up, then her barrier: no damage, stagger or flinch until it has taken 25 hits or 15 s pass. Cooldown 40 s.
- Concentrated Breakthrough (C): her pistol in her support slot, then three grenades stuck to the enemy she aims at, each going off when she shoots it or the enemy dies (300 damage, armour penetration 6). B gives her support weapon back. Cooldown 40 s.
- Guard passives with the shield up (Plate Replacement, Close-Ranged Combat System, Effective Tactics, whose mark shows as an enemy ping); Assault passives without it (Handgun Rapid Fire, Expanded Tactical Vision, Suppression Attacks).
- HUD: her skills beside the stratagem list, her mode and barrier at the bottom, a marker on each grenade; in Chinese when the game is. Her numbers, keys, pistol attachments and a SKILLS view are on the character kits' options screen (F9). The HUD needs Bingus Shared Loader and HD2Runtime.
## 2026-12-06: Low Gravity 1.0.0 (first release, for HellForge 0.5)

- First release. Moon-biome worlds now have low gravity (2 m/s² by default, about a fifth of normal). It comes on by itself 4 s into the mission. Everything that walks, jumps or falls floats, enemies included.
- Aim-glide: aim down sights while in the air and you fall slowly (1 m/s by default).
- Dives under low gravity stop rising at the height a normal dive would peak, so you don't sail off into the sky.
- F7 opens the settings. You can change the gravity, set it to come on for Moon biomes, every planet or never, choose what it affects, turn the glide on or off with its fall speed, and set the dive peak. Changes are saved as you make them.
- Affects: WHAT WALKS (Helldivers and enemies) or EVERYTHING. EVERYTHING adds bullets and shells, which fly flatter. With low gravity on every planet it also adds ragdolls, debris and thrown grenades, from the next mission on.
- Ctrl+[ turns low gravity on and off in a mission, and Ctrl+] turns the glide on and off.
- Solo or host. Every player's game must run it.

## 2026-12-05: Portals 0.1.21

- Every portal now shows on the minimap: the Portal Anchor's icon and the portal's number, on its spot at every zoom. A portal beyond the minimap's edge waits on its rim, dimmed. The icons hide with the minimap (big map, menus, death) and fit any resolution and HUD scale.
- The Portal Anchor is silent when called: no more "deploying smoke screen" from your Helldiver or the announcer.

## 2026-12-05: Mostima 0.3.13 (first release, for HellForge 0.5)

- First release: Mostima's kit from Arknights for your Helldiver, the Fallen messenger who bends time. Solo or host; no character model included. It needs HellForge 0.5.
- Fallen Messenger's Wand (Z): her wand in her hands, Z again to put it away and her sidearm comes back. A plasma bolt every 1.5 s that bursts for 834 damage, piercing any armour, and it never runs dry. Each time it comes out, ATK Up: her hits deal 100% more for 30 s (cooldown 60 s). The wand is not in the armory or the loadout.
- Lock of Shattered Time (X): a 25 m square in front of her, opened and closed on X. Enemies in it are slowed to 2% speed (movement, animation and abilities) and take 500 damage a second. Every shot and grenade in it, hers, other Helldivers' and the enemies', is held in the air and flies on when it closes. It runs on a battery: 7 s of charge, draining while open and recharging while closed.
- Key of Chronology (C): for 27 s, a wave of blasts ripples out from her every 1.5 s in a half circle in front of her, 30 m out, slowing each enemy it reaches by 70%. Her blasts never hurt or knock down Helldivers. Cooldown 120 s.
- Subjective Time Dilation (passive): enemies within 15 m of her slowed by 15%. Skill Aura (passive): her cooldowns run 50% faster.
- HUD: her skills beside the stratagem list with icons, keys and cooldowns. Her numbers, her keys, a SKILLS view and the character picker are on the character kits' options screen (F9). The HUD needs Bingus Shared Loader and HD2Runtime.

## 2026-12-02: Veterancy System 0.22.3

- New: the **smoke doctrine**. Smoke armaments are white phosphorus in disguise. Its level comes from your loadout, not from kills: each smoke armament you bring counts one (Eagle Smoke Strike, Orbital Smoke Strike, a G-3 or G-89 smoke grenade, and MD-S8 Smoke Mines from the Smoke Mines mod). Three of them: Veteran. All four: Elite.
- Veteran: whatever stands in a smoke cloud catches fire, Helldivers included. It is the game's own burning, so you can leave the cloud and dive to put it out.
- Elite: each smoke blast throws white phosphorus fragments up and out in arcs, landing up to 2.5x the cloud's radius away, and a light rain of them falls inside the cloud. Each lands as a small incendiary blast, and whatever is near it keeps burning until it dies.
- Something already burning is not set on fire again until its fire should have burnt out, so fires are not restarted.
- Cloud sizes and lengths, fragment counts and the burn time are in field-promotions.ini (wp_ settings).

## 2026-12-02: Smoke Mines 0.3.1 (first release, for HellForge 0.5)

- First release: a new stratagem, MD-S8 Smoke Mines (Down, Down, Up, Down, Up). The MD-8 Gas Mines' minefield, but each mine an enemy sets off pops a smoke screen (the G-3 Smoke grenade's) instead of gas. No damage, and one mine going off does not set off the rest.
- Brought with Gas Mines, each field keeps its own: gas fields stay gas.
- Its own stratagem icon. Solo or host; every player's game must run it.

## 2026-12-01: Portals 0.1.8 (first release)

- First release: a new stratagem, the Portal Anchor (Left, Down, Right, Up; 2 minutes' cooldown, unlimited uses). A portal opens where the beacon lands, facing you.
- Walk into a portal to come out of the next one placed after it; the last one leads back to the first. Place as many as you like.
- Each portal is numbered with where it leads (its HUD draws them: Bingus Shared Loader and HD2Runtime).
- Co-op: everyone needs the mod; every player sees the same portals in the same order, late joiners included. Not tested in co-op yet.

## 2026-11-28: Commando Plus 0.7.1 (works on HellForge 0.5)

- Fixed: on HellForge 0.5 no base ever counted as cleared, so no ammo boxes were banked for the Outpost Caches and the Super Destroyer's window never grew. 0.5 keeps the game's entities in a larger table of its own, so the mod could not find where the enemy spawners were; it now finds them through the game's own lookup there. Still works on HellForge 0.4.

## 2026-11-28: Hina 0.1.4 (first release, for HellForge 0.5)

- First release: Sorasaki Hina's kit from Blue Archive for your Helldiver, the Gehenna Prefect who puts as many rounds down range as possible. Solo or host; no character model included. It needs HellForge 0.5.
- The End: Destroyer (Z): her own machine gun in her hands, an MG-43 copy (a copy of the M-1000 Maxigun instead, as an option, if you own it). 1200 rounds at 1200 rounds a minute, armour penetration 5, 53 damage to durable parts. A 250-round box by default, or a 50-round drum that handles better (+30 ergonomics) and reloads on the move. Scope: 1.5x red dot, 4x or 10x. The weapon menu's rates are the MG-43's own 630 and 900 around hers. A 3000 shield while she holds it, refilled every 5 minutes, draining once the gun is gone. It goes when she switches to her primary or secondary, drops it or presses Z again (a stratagem or a grenade doesn't count); her old support weapon is left where her gun fell, and a weapon she picked up stays in her hands. Cooldown 30 s.
- Reload and Destroy (X): the gun in her hands refilled in full, whatever it is; her own gun also gets +80 ergonomics and no recoil. Cooldown 20 s.
- Ishbosheth (C): her next shot starts a 10 s barrage that fires while she fires: volleys of tracers across a fan in front of her (her gun's damage), and every half second the 12 nearest enemies in it each take a tracer dealing 636% of her gun's round. The fan is 30 degrees each side, 10 while she aims down her sights. Cooldown 30 s.
- Lock & Load (passive): an emptied magazine reloads at once (magazine guns, shotguns loaded by shells, her own gun's belt), once a minute for each gun, and her shots deal 21% more for 16 s.
- Prefect Team Member Judgment (passive): her gun fires 14% faster. Out-and-Out (passive): 2.7% more damage while crouched or prone.
- HUD: her skills beside the stratagem list with icons, keys and cooldowns. Her numbers, her keys and the character picker are on the character kits' options screen (F9). The HUD needs Bingus Shared Loader and HD2Runtime.

## 2026-11-27: Veterancy System 0.20.0 (for HellForge 0.5)

- Needs HellForge 0.5 (it does not load on 0.4).
- The MD-6 Anti-Personnel Minefield ranks up (Veteran 30 kills, Elite 150). From Veteran, a minefield you call in is run by the mod as it lands: the same mines in the same spots, with the same look and blast.
- Veteran: a mine that goes off grows back on its spot 10 s later (armed 2 s after it shows), for 3 minutes after the field lands.
- Elite: launcher mines. An enemy within 10 m makes a mine launch a shot straight up that turns onto it and lands the mine's own blast. A field fires one mine every 0.5 s (all fields together one every 0.2 s), so a field that lands in a horde works through it instead of emptying at once.
- The mines leave mission objects (things with no faction, such as a black box), dead bodies, SEAF and other allies alone.
- Fixed: the Rocket Sentry's Last Stand found no enemies on HellForge 0.5, which moves the game's entity records; it now finds them through the game's own lookup.

## 2026-11-27: W 0.9.1

- D12 now destroys Illuminate spawners. A mark's blast reaches 8 m, carries a demolition force of 60 (a spawner needs 50), and on a tall target goes off at half its height instead of at its base.
- D12 falls back to the Orbital Precision Strike's blast if the TED-63 Dynamite's (a warbond's) is refused or doesn't load.
- New D12 settings on her options page (F9): Fallback Blast, Demolition Force, and Blast Reach (takes effect when the game starts).

## 2026-11-26: Primed Sure Footed 0.1.1 (works on HellForge 0.5)

- Fixed: on HellForge 0.5 your Helldiver was knocked down and ragdolled as if the mod were off. 0.5 keeps the game's entities in a larger table of its own, so the mod could no longer tell that a hit was landing on you; it now finds your Helldiver through the game's own lookup there. Still works on HellForge 0.4.

## 2026-11-26: W 0.9.0 (first release, for HellForge 0.5)

- First release: W's kit from Arknights for your Helldiver, a mercenary with a grenade launcher, mines and remote bombs whose blasts freeze enemies in their pose. Solo or host; no character model included. It needs HellForge 0.5.
- The freeze: an enemy caught by one of her skills' blasts is held where it stands, in its pose, like stopped time, whatever its size (a Bile Titan too). A stunned sign shows over each one. One that dies frozen falls as it should.
- King of Hearts (Z): a GL-21 Grenade Launcher in her hands with 40 rounds. Each round's blast deals 3.5x its damage and freezes what it catches for 3 s. When the rounds are spent, or Z again, her own weapon comes back refilled; a support weapon she carried is replaced by a new one of its kind. Cooldown 16 s.
- Jack in the Box (X): up to 5 charges, one back every 8 s. Each press lays a mine under the enemy nearest her aim line in a box 15 m wide and 40 m ahead, or at a random spot in it. An enemy within 3 m sets it off after 1.5 s: the MD-6 mine's blast at 2.8x its damage, and a 2.2 s freeze. Up to 30 mines out, 120 s each. Her mines are the game's own mine model, marked on the HUD.
- D12 (C, and B): C marks the enemy, bug hole or structure nearest her aim line within 80 m, up to 4 marks. B blows them one after another: a dynamite blast at 3.1x its damage and a 5 s freeze. It closes bug holes. Cooldown 20 s from the detonation.
- Artilleryman: a shot of hers that lands on an enemy sets off a small blast there (not within 8 m of her, not while the launcher is out).
- Insult to Injury: an enemy her skills hold takes 18% more from her.
- Ambush: after 10 s without firing, 60% of the hits on her miss and enemies see her from 60% less far, until she fires. A second mode instead turns it on some seconds after she lands.
- HUD: her skills beside the stratagem list with icons, keys and cooldowns, the launcher's rounds, the mine charges and the marks. Her numbers, her four keys and the character picker are on the character kits' options screen (F9).
- The HUD, the freeze and the markers need Bingus Shared Loader and HD2Runtime.

## 2026-11-25: every character kit, for HellForge 0.5 (Alva 0.2.11, Ascalon 0.7.6, Executor 0.3.7, Exusiai 0.3.7, Faelynn 0.4.7, Koleda 0.4.23, Lemuen 0.1.17, Lenna 0.3.7, Leva 0.6.6, Vector 0.2.9, Voymastina 0.4.9)

- These versions need HellForge 0.5 (they do not load on 0.4). 0.5 keeps the game's entities in a larger table of its own; the kits now find an entity's record through the game's own lookup there.
- The character kits' options screen (F9, over the game): the installed kits with their icons in a column at the right, with an Off; a click picks the character (from the next mission start) and shows its numbers. Its three skill keys are bound by pressing them, and an Advanced section holds the rest of the kit's .ini. The key is `options_key` in `HellForgeMods\kits.ini`.
- With the screen there, the kits' HUD rows (always show cooldowns, the roster) leave the Mod Options Menu; the kits' numbers stay on its MODS tab too.
- A friend is never kept as an enemy: skills no longer go for SEAF troopers (Koleda's Sinveiler shot at them).
- Koleda: the Sinveiler heals, takes her share of damage and has its broken parts mended by The Winner through the game's own functions. A Sinveiler Self-Destruct stratagem while one is out (RRLLR; RRLLL for the FRV): the exosuit runs at the nearest enemy and blows up beside it, or after 5 s where it stands; the FRV blows up where it stands. Both are kept out of the loadout picker. Her own M-103 is no longer taken for an enemy. The Hellbomb When Exhausted switch is in her options, as the other GFL2 kits have it.
- Executor: his heals stop at his maximum health (an overheal crashed the game).
- Vector: the log says why her view could not be read.

## 2026-11-25: Destroyer 0.2.16 (first release, for HellForge 0.5)

- First release: Destroyer's kit from Girls' Frontline 2 for your Helldiver, a leaping shotgunner who pays for her skills with her own health. Solo or host; no character model included. It needs HellForge 0.5: it does not load on 0.4.
- Health as the price: Annihilation Directive costs 20% of her health a stage and Doom Barrage 30%, never taking her below 10%. The less health she has, the harder she hits and the less she takes.
- Annihilation Directive (Z), three stages on one key: a leap of up to 15 m with a blast where she lands, then Annihilation Directive I, a 25 m line of high-explosive rounds, then Annihilation Directive II, a 12 m cone of them. A stage opens only if the one before hit something. An enemy hit by all three takes a bonus hit. Cooldown 10 s.
- Doom Barrage (X): a barrage of blasts in a 15 m by 9 m box ahead of her. Spends all her Grenades, each adding 20%; with 3 or more it deals 1.5x. +1 Fang. Cooldown 18 s.
- Party Time (C): a leap of up to 18 m with blasts chaining along the path from where she stood to where she lands. Each enemy hit heals 20% of her health (a heavily armoured one: all of it) and gives Frenzy; her Grenades are refilled. +1 Fang. Cooldown 90 s.
- Ammo Frenzy (B, at 3 Fang): one 500 kg strike on the enemy in her crosshair with a ring of blasts around it; its damage is shared evenly among every enemy within 24 m, and each takes 20% more of her damage for 10 s (Hunting Order).
- Grenades, Fang and Frenzy: Grenades (3) add 40% to a skill each; a Frenzy stack adds 60% and gives a Grenade back.
- Sangvis Ferri: in a mission against Automatons she deals 5% more for each one within 40 m (up to 50%), her skills add 10% of a lighter Automaton's full health, and she takes 30% less from them.
- Offense Only and Ammo Loaded: each stage of Annihilation Directive gives a stack that makes the next hit on her do nothing (up to 3); after Annihilation Directive II her next skill deals 50% more.
- Denied Exit: a killing hit leaves her at 1 health and nothing hurts her for 2 s. Once every 180 s.
- Her hands: she holds every weapon in one hand, so a ballistic shield stays up with any of them. The grenades of a launcher she holds have no arming distance, home on the enemy ahead of her after half a second of free flight, and turn straight into an enemy that is within 4 m. Her own blasts, her launcher's and those on a shield she carries do not hurt or throw her.
- T-Doll body: 1.5x health and 2x stamina; running her stamina dry sets off a Hellbomb on her (a toggle).
- HUD: her skills beside the stratagem list with icons and cooldowns, her Grenades, Fang and Frenzy, the low-stamina warning. Her numbers and the character picker are on the character kits' options screen (F9).
- The HUD needs Bingus Shared Loader and HD2Runtime.

## 2026-11-21: Vector 0.2.2 (first release) · Alva 0.2.5

### Vector 0.2.2
- First release: Vector's kit from Girls' Frontline 2 for your Helldiver, a fire support. Solo or host; no character model included.
- Perception Block: fire does nothing to her. Fire statuses never land on her and fire's damage on her is cancelled.
- Dead End Meltdown (Z): for 10 s her shots set what they hit on fire. A shot on an enemy that already burns sets off a fire burst and Overburns it (it takes 30% more fire damage for 8 s).
- Portent of Doom (X): a napalm blast on the enemy under her crosshair. It is set on fire and Smolders for 12 s: it takes 50% more fire damage and stays alight for as long as it Smolders.
- Searing Finale (C): three napalm shells where she aims, Accelerant (30% more fire damage on everything for 15 s), and her other two skills are ready again.
- Confectance Index: each skill gives 2 points; at 6 they are spent and her hits deal 25% more for 12 s.
- Her fire scales with what it burns: a tick of fire she lit is never less than 1% of the enemy's full health, so a walker does not burn like a soldier.
- Her own burn: tanks, gunships and other machines that the game's fire cannot hurt burn by her hand instead, straight off their health, with the same boosts.
- T-Doll body: more health and stamina; running her stamina dry sets off a Hellbomb on her (a toggle).
- HUD: her skills beside the stratagem list with icons and cooldowns, her passive, the Confectance Index, what burns, the low-stamina warning, key bindings in the game's binding pages and every number on the MODS tab.
- Where your HellForge has screens over the game (not in the current release build), her numbers and the character picker, with an Off, are on a screen of her own (F9).
- Needs HellForge 0.4 or later; the HUD needs Bingus Shared Loader and HD2Runtime.

### Alva 0.2.5
- The Hellbomb her exhaustion sets off has its toggle on the MODS tab (Body: Hellbomb When Exhausted), as in the other kits. It was only in alva.ini before.

## 2026-11-17: Koleda 0.4.1 (first release)

- First release: Koleda's kit from Girls' Frontline 2 (AK-12, a Vanguard) for your Helldiver. Solo or host; no character model included.
- The Sinveiler: Spectre (C) makes the M-103 Supply FRV from her loadout her Sinveiler (without one: a Patriot exosuit). It takes 80% of the damage aimed at her, is never destroyed by a hit, heals when hit, is kept steady under fire and set upright when it rolls over.
- Gears: D by default; her skills set N, S or S+ for 15 s; P while it stands still. Its damage and what it takes follow its gear.
- Upshift: the Sinveiler's actions give her stacks, +15% damage each (up to 5); at 5 she takes 30% less damage. Post-Move Support: while it stands, her damage and its are x1.3.
- On foot: Snow Wolf's Eye (Z) fires heavy rounds at the enemy in her crosshair, stronger per Upshift stack, with Turbo Boost (x1.45 for 6 s), and sets S+. Tactical Routebook (X) gives Kinetic Recovery (x1.25 for 10 s) and sets S. With the Sinveiler standing, C gets her in (Let's Go For a Spin!): nothing can hurt her inside.
- In the Sinveiler her keys are its skills: Let's Go Full Speed! (Z: 6 s without damage and harder rams), Let's Go for a Drift! (X: waves of EMS bursts out to 20 m) and The Winner (C: it is restored, gear N).
- At speed it fires HE shells at the enemies ahead and sprays tracers, and its rams hit harder the faster it goes. In S and S+ it fires HE shells all around it every few seconds (Kinetic Release).
- HUD: her skills beside the stratagem list with icons and cooldowns (they change in the Sinveiler), her passive, Upshift, the Sinveiler's gear and health, her buffs, the low-stamina warning, key bindings in the game's binding pages and every number on the MODS tab.
- Needs HellForge 0.4 or later; the HUD needs Bingus Shared Loader and HD2Runtime. The FRV Sinveiler needs the M-103 Supply FRV in her loadout.

## 2026-11-16: Ascalon 0.7.0 (first release) · Voymastina 0.4.3 · Faelynn 0.4.1 · Lenna 0.3.1

### Ascalon 0.7.0
- First release: Ascalon's kit from Arknights for your Helldiver, an ambusher who fights from hiding. Solo or host; no character model included.
- Hidden until she makes noise: enemies see her far less and forget her, half the hits on her miss, and her body and gear shimmer out of sight (the look needs Bingus Shared Loader and HD2Runtime). Firing a gun reveals her; melee does not. With a backpack on or a support weapon in hand she is not hidden.
- Ambusher: every hit of hers also strikes every enemy within 15 m.
- Mortal Interrogation: her hits mark enemies (3 stacks, 25 s) with a bleed every second, 10% of the marking hit a stack, that goes through armour, and a slow.
- Pursuit (by itself, 3 charges): 210% damage, lands twice, slows.
- Endowment (X): 35 s of +130% damage, enemies around her slowed, kills spread marks.
- Descent (C): she steps out of hiding, no hit on her lands, +50% damage, a 25 m reach and faster swings; each kill extends it.
- Parry: with a melee weapon in hand, a right-click just before a hit nulls it, puts her behind the attacker, stuns it and counters. No clash sound is included; 16-bit .wav files named parry_clash_01.wav to parry_clash_09.wav in the mod's sounds folder are played if you add your own.
- Dash (Z): through the enemies in the way, striking them; the way she moves, or the way she aims when she stands still. Where she lands is checked with the game's own fit test (the Warp Pack's).
- Penumbral Image: her melee swings are faster while she is hidden.
- HUD: her skills beside the stratagem list with icons and cooldowns, damage numbers for her skill-raised hits, key bindings in the game's binding pages and every number on the MODS tab.

### Voymastina 0.4.3 · Faelynn 0.4.1 · Lenna 0.3.1
- Their teleports land better (Voymastina's dashes and leaps, Faelynn's Loyal Dash, Lenna's Leaping Pursuit): whether she has room at a spot is now asked of the game's own fit test (the Warp Pack's) instead of the mod's own measurements.
- Fixed: some maps have invisible level sheets about 2 m over the ground; a teleport could set her on one. They are no longer ground or walls.
- Voymastina and Faelynn: an enemy standing beside the landing spot no longer counts as a wall, and the ground under foliage is no longer mistaken for buried ground.
- Lenna: leaves, canopies and enemies' bodies are no longer ground to land on; with no room at a spot she lands closer.
- Voymastina: less work each frame with many enemies about (her list of enemies is pruned of the dead and the gone).

## 2026-11-13: Exusiai 0.3.1
- The summoned guns are now called Shooting Mode, her skill's own name: on the HUD, the MODS tab, the settings file's comments and the logs. The key setting is still key_guns, so your exusiai.ini keeps working.
- Charging Mode counts every gun: weapons that run on heat or fire a beam (the Sickle, the Talon) and the Grenade Pistol charged nothing before, because only a dropping magazine was counted. A gun with no round to copy fires the guns' own round for its free bursts.
- Shooting Mode's pair answer explosions: a blast from the gun in her hands (the Grenade Pistol's, say) now calls them onto whoever it hurt.
- Overloading Mode no longer gives up on walkers: a gun that is dealing damage stays on its target even while the target's health number does not move (War Striders). Thanks to ElectroDasher for the reports and logs.

## 2026-11-12: Exusiai 0.3.0 (first release)
- Exusiai's kit from Arknights for your Helldiver. Solo or host; no character model included.
- Charging Mode (passive): every 4th burst of her gun sets off 3 free bursts.
- The summoned guns (S2): a pair hover at her shoulders and fire her primary's rounds at what she hits.
- Overloading Mode (S3): four more guns for 15 s, each with its own target and rounds: a shotgun for the nearest, heavy-penetration rounds for the most armoured, staggering rounds for whoever last hit her, quick rounds for the weakest. They only pick what they have a clear shot at.
- Fast Cartridge (faster-firing guns) and Angel's Blessings (more health and damage).
- HUD (Bingus Shared Loader and HD2Runtime): her skills beside the stratagem list with icons and cooldowns, the guns' models and their firing sounds.

## 2026-11-10: Commando Plus 0.7.0 (first release)
- Commando missions made a little more forgiving; every option is a setting in commando-plus.ini. Host or solo.
- No mission timer in Commando, and one extra use of Call In Destroyer (0 to 3).
- Outpost caches: every enemy base you clear (bug holes, fabricators, Illuminate spawners) banks ammo boxes, 4 for a small base and 8 for a large one. Two stratagems on your list call them in: the Outpost Cache drops a pod of 8 boxes, the Small Outpost Cache a pod of the rest. In Commando they work while the Super Destroyer is overhead, so calling it in is cashing in.
- The Super Destroyer's window grows with the bases cleared: the game's 60 s plus 15 s a base, at most 3 minutes, after the drop-in and every call. Past the game's 60 s a banner at the top of the screen counts the time bought down (needs Bingus Shared Loader and HD2Runtime).
- every_mission 1 applies the options to every mission, not only Commando.

## 2026-11-08: Voymastina 0.4.2 · Executor 0.3.0 (first release) · Lost Contact 0.4.1 · Lemuen 0.1.11

### Voymastina 0.4.2
- Fixed: players with the Exo Experts warbond got the free Sinbreaker (on the EXO-49 Emancipator) instead of the one on the EXO-55 Breakthrough. The 0.4.1 download's voymastina.ini had a test setting (sin_fallback = 2); it is back to 1. If you keep your 0.4.1 ini, set sin_fallback = 1 yourself.

### Lost Contact 0.4.1
- Patrols setting out now walk past you instead of onto you: when a patrol's leader is aimed so that its route would pass within pass_by m of you (50 by default), it is aimed to pass you at pass_by m instead, as it sets out and whenever the game aims it again. Patrols already sent at you still walk between their own outposts.
- New setting pass_by (0 off, or 20 to 150 m): lost-contact.ini, or Pass By on the MODS tab.

### Lemuen 0.1.11
- Honesta Missio holds the first enemy under her crosshair: an enemy behind it no longer takes the lock, and another enemy takes it only after 0.3 s in her sights, so the build-up no longer resets while she aims.
- Big enemies can be held and marked wherever she aims on them: a Factory Strider's hull, a War Strider's legs and armour.
- War Striders are her foes from the moment they spawn, so Persecution marks them and Memento Mori hits them without casting Honesta Missio first.

### Executor 0.3.0
- First release: Executor the Ex Foedere's kit from Arknights, a Laterano Guard with a shotgun.
- Every enemy his shot hits heals him half his health (up to 3 a shot) and mends his injured limbs.
- The Chosen One fires free extra rounds. Each shot also fires a round of his gun at every enemy in a 15 m square in front of him (25 m during Damnatus Ex Foedere). Empathy by Shotgun adds a round to each skill for every other Laterano kit installed.
- Skills last a number of shots: Testament Exacted (more damage and armour penetration), Close Combat (more damage, 80% less damage taken, a chance to dodge a hit and get a round back), Damnatus Ex Foedere (rising damage, triple heals, then a blast on every enemy it hit).
- HUD: his skill icons and damage numbers. Keys in executor.ini (default Z, X, C); numbers on the MODS tab (Mod Options Menu). Needs Bingus Shared Loader and HD2Runtime for the HUD. Installs beside the other character kits (pick one on the MODS tab).

## 2026-11-07: Alva 0.2.4
- Her HUD now shows the low-stamina warning: below 25% stamina, "T-DOLL CATASTROPHIC FAILURE IMMINENT" flashes red above her status bar, faster as it empties, with a stamina bar under it.
- The exhaustion Hellbomb now kills her even behind Brumal Barrier: her own shield gives way when it goes off. Allies' shields still hold.

## 2026-11-06: Alva 0.2.3 (first release)
- Alva's kit from Girls' Frontline 2: a support who shields every ally around her and freezes enemies.
- Brumal Barrier: every skill (and every 20 s) gives every ally in range (Helldivers, sentries, emplacements, dogs, exosuits, SEAF, the FRV, the Pelican) a 500 shield that stacks with no cap.
- Freezing Touch and chill: her hits build Confectance and chill enemies until they freeze. A frozen enemy takes no damage except from explosions (not EMS): that hit shatters it for 8x damage, once, and thaws it. Snow fields (Frosted Echo's nitrogen field, and a 10 m field where each burst lands) freeze anyone standing in them, faster where fields overlap.
- Snow Wolf's Heart shoots any enemy that hits an ally near her; Frosted Echo drops EMS mortar bursts and a nitrogen field where she aims; Nix Requiem fires heavy rounds at her target and freezes it at 5 Confectance.
- HUD: her skill icons, cyan !damage! numbers on a shatter, and her passive's icon over every frozen enemy ready to shatter. Keys in alva.ini; numbers on the MODS tab (Mod Options Menu). Needs Bingus Shared Loader and HD2Runtime for the HUD.

## 2026-11-06: Lost Contact 0.3.0
- The MODS tab now works with the Vanilla Plus Megapack's Mod Options Menu: ESC > OPTIONS > MODS > Lost Contact has Break contact and Patrols rerouted (on, off or observe), Character kits can limit, what runs now and why, and the six numbers of lost-contact.ini (Lose After, Range, Seek Radius, Keep Away, Patrol Range, Resend). The rows need HD2Runtime and Bingus Shared Loader (Lost Contact's own data registers them), unless giblett's Vanilla Plus Megapack build is installed, which offers the tab without them.
- The tab's choices are saved in %LOCALAPPDATA%\HellForgeMods\lost-contact.ini and kept across restarts; the rows follow Ctrl+F9 / Ctrl+F10 and a kit limiting them. Without the menu, lost-contact.ini and the keys work as before.

## 2026-11-05: Lost Contact 0.2.1
- The MODS tab needs a menu that publishes HD2_MOD_OPTIONS_v1 (giblett's Vanilla Plus Megapack build). The public Vanilla Plus Megapack (0.2.0) does not offer it yet, so with it there is no Lost Contact tab: use lost-contact.ini, or Ctrl+F9 / Ctrl+F10 in a mission. The log now says so once, about 30 s after start, naming what it looked for and whether the public pack is installed and loaded.
- A menu that is found but refused (another version, table size, or functions outside any loaded module) is named in the log instead of being skipped in silence, and the line for added rows names the menu used.
- Rows the menu refuses are named in the log and asked for again up to 4 times, 10 s apart (0.2.0 asked once). A menu set up again while the game runs gets the rows again.

## 2026-11-05: Voymastina 0.4.1 · Lemuen 0.1.6 · Lenna 0.3.0 · Leva 0.6.0 · Faelynn 0.4.0 · Lost Contact 0.2.0

### All five character kits
- Built on one shared kit base, and they install together: Mod Options Menu → GFL2 Kits HUD → Active Character picks the one that acts, from the next mission start. The others stand by.
- With many code mods installed, HellForge gives at most 16 of them a turn each game update. Every kit takes one, so turn off mods you are not using if the MODS tab or a kit goes missing.

### Voymastina 0.4.1
- A free Sinbreaker for players without the Exo Experts warbond: the same kit on the EXO-49 Emancipator (or the EXO-45 Patriot, sin_free_base 1). With it, pressing Pile Bunker's key again during its cooldown fires the follow-up in place of the shield bash. sin_fallback 2 gives the free one even with the warbond; 0 gives none.

### Lemuen 0.1.6
- First release: Lemuen's sniper kit from Arknights.
  - Persecution: elite enemies she keeps in her sights for a few seconds are marked, and in first person the enemy under her crosshair is marked at once. Up to 5 marks; a new one replaces the oldest. Marks last until replaced or killed. A rider and its vehicle (a strider's walker and pilot) share one mark, and enemy turrets (base cannons, AA guns) can be marked. Marked enemies take more damage from her and carry a marker on screen with their distance.
  - Marks and Honesta Missio's lock need a clear line of sight: no marking through walls or terrain (line_of_sight 0 turns it off).
  - Modus Extraditio: her shots deal more damage a while after she lands.
  - Salve Etiam (S1): her sniper or marksman rifle's shots deal x3.10 until she reloads. Also works with Scope of Authority's R-40 Sightliner and LAS-44 Nova.
  - Honesta Missio (S2): in first person, the enemy held in her scope takes rising damage from her next shot (x1.8 to x4.25 over 3.5 s), until she reloads; locks out to 600 m.
  - Memento Mori (S3): an Orbital 120mm shell on each marked enemy.
  - Damage numbers over her hits, by Arknights' rule: only hits her on-hit multipliers raised by half or more (Honesta Missio, the marks).
  - Skill icons on the HUD.
  - With Lost Contact installed, only its patrol redirect runs while she is the active kit: enemies that saw her keep hunting her.

### Lenna 0.3.0 · Faelynn 0.4.0
- Her dash goes the way she is moving, so kiting carries her away from what she shoots at; standing still or just hit, it goes where she faces (dash_move 0: always where she faces).

### Leva 0.6.0
- Her lines and fields follow the game camera, where the reticle points, with no head sway (aim_camera 0: her head's aim, averaged).
- The lockdown's burst is requested from the game directly, so its lightning starts at the burst instead of running to and from her; the burst has its own arc again. Explosion request adapted from Beelzebub's Strat Pack (with permission); the explosion kick guard from HadePasianax's Explosives Library (MIT); the camera read after Apache - Rise Above (with permission).

### Lost Contact 0.2.0
- First release.
  - Break contact: an enemy after you that, with its squad, has not sensed you for 3 s loses you and searches where it last saw you, instead of tracking you across the map. Seeing you again brings it back. Works against bots and Illuminate; bugs (Stalkers) still find you.
  - Patrols walk between their own outposts instead of being sent straight at you: a patrol the game aims at you is sent to an outpost at least 100 m from you; one that finds you fights as usual.
  - Each on, observe (counts in the log only) or off: lost-contact.ini, or Ctrl+F9 / Ctrl+F10 in a mission. Host or solo.
  - A character kit can limit them while it is the active kit: Lemuen allows patrols only.
  - On the escape menu's MODS tab (Vanilla Plus Megapack): both modes, whether a kit may limit them, and two Now rows showing what runs and, if something is off, why. Choices there are saved and kept.

## 2026-11-03: Voymastina 0.4.0
- First release: the Sinbreaker (her own exosuit, a copy of the EXO-55 Breakthrough, granted every mission outside the loadout; needs the Exo Experts warbond) with her GFL2 kit (Sirius Fall, Eye of the White Mastiff, Pile Bunker), the Pile Bunker Hellbomb follow-up on her shield bash, her AK-15 kit on foot (Rage, Eye with overload, Blood-Curdling Howl) with +50 ergonomics, half reload time and 30% less recoil on her guns, Mastiff's Pledge on her and the suit, and a HUD that follows her kit.

## 2026-11-02: Leva 0.5.4 · Faelynn 0.3.5 · Lenna 0.2.10

### Added
- Skills on cooldown now show with the stratagem list closed, one tile per skill, placed clear of Reinforce and the stratagem cooldowns. Mod Options Menu → GFL2 Kits HUD → "<Kit>: Always Show Cooldowns" turns it off.
- In-game key rebinding on the MODS tab through the Mod Bindings Menu (Vanilla Plus Megapack). Keys start unbound there; the .ini keys keep working.

### Fixed
- Shots from sentries and guard dogs no longer count as hers. A hit is hers when she, or a weapon she holds or carries, dealt it.

## Leva 0.5.3 · Lenna 0.2.9 (published on HellForge; not recorded here at the time)

- Leva: the lockdown bursts as an explosion of her own (a copy of the GL-52 burst), so rs_damage scales its blast in the game's data. Wise Support's chain hits inside a lockdown are kept to rs_damage, and stray arcs inside it are cut.
- Lenna: her arcs set off an explosion of her own, the GL-52 burst's look and sound with the G-31 Arc grenade's damage, at most arc_rate a second. Her own arcs no longer hit her.

## 2026-11-01: Leva 0.4.2 · Faelynn 0.3.4 · Lenna 0.2.7

### Fixed
- The .ini settings file was never created. HellForge keeps mod folders read-only while the game runs, so the mods could not write it. Each release now includes a complete .ini with every setting at its default; edit it with the game closed.
- Settings are read correctly when the HellForge path contains non-English characters.

### Added
- Mod icons on HellForge's Mods page (Lenna's is her portrait).
- The mod log says where the settings were read from, or that the built-in defaults are in use.

## 2026-11-01: Leva 0.4.0
- First release: Rational Suppression, Orderly Disruption, Quantum Calculation and Superconduct Blitz; skill icons in the HUD.
