# SEAF weapons, SEAF stumbling, custom objectives

> Copied from the working notes of 2026-12-28/29. The probes, tools and pictures it names (`probes/animation-test`,
> `probes/engine-sound-test`, `probes/objective-test`, `audio-tools/`, the `.jpg` and `.tsv` files) are on Yui's PC and not in this repository yet.

Game build 25480438. Addresses are game.dll RVAs. Each section says what was tested in the game; the rest comes from the
decompile, the dumped data tables, HellForge's source and existing mods.

**Revised 2026-12-28.** Section 2 replaces the earlier stumble fix, which was wrong. Guided weapons and section 3 are new.

Marks: **[data]** read from the game's own tables or code. **[mod]** done by an existing mod's source. **[guess]** my inference.

---------------------------------------------------------------------------------------------------------------------

## 1. Giving a SEAF another weapon

**Tested in the game, 2026-12-28 (it works).** Of 107 guns put in a trooper's hands, 99 were fired. Mod:
`hellforge-mods-src/probes/seaf-arsenal`. Per-gun counts: `seaf-guns results 2026-12-28.tsv` (this folder).

- **Only one write is needed:** the gun's resource at +0 of the SEAF's own `InventoryComponentData` record, before it spawns,
  with the gun's package loaded. No copies of the SEAF and no `add_entity`. The AI ranges and sight can stay as they are.
- **Use the primary slot (+0).** With a gun in the support slot (+16), troopers kept firing their rifle at light bots. Not tried
  against heavy enemies.
- **Never fired:** Quasar Cannon, Belt-Fed Grenade Launcher (GL-28), Cremator, Maxigun, Grenade Pistol, Peacemaker, Redeemer,
  Blitzer. The GL-28, Cremator, Maxigun and Grenade Pistol read 0 rounds, probably for want of their backpack or hand loading
  **[guess]**. Why the others don't fire is not known. The Arc Thrower fired in 1 of 4 tries.
- **Three places in the game assume a Helldiver holds the gun.** Without a guard they end the game or would:
  - R-36 Eruptor: its firing ability 2660 sets a Helldiver flag (0x11B13A0, cleared by 0x11B11F0). Crashed at 0x11B1497.
  - VG-70 Variable, MGX-42: ability 50 (0x109E6C0) in fire mode 7. Crashed at 0x827C17 with the Variable.
  - Lock-on weapons: the camera scan. Hook 0x506FE0 and hand back the record with +0x1C = 0 for a SEAF's weapon.
- **Guided weapons work:** Spear, W.A.S.P., Warrant and P-33 all fired and did damage, with lock-on off as above and each
  missile handed the trooper's own Behavior target. The Commando needs neither.

### A SEAF medic with a player's loadout (Shining 0.34.0, tested in the game 2026-12-30)

`InventoryComponentData` by slot: **+0x00 primary, +0x08 secondary, +0x10 support, +0x18 grenade, +0x20 backpack**. The live
inventory record (InventoryManager, 0x30 bytes): +0 primary, +4 secondary, +8 support, **+0xC backpack**, +0x1C the slot in hand.

- **Guard Dog crash (game.dll+0x5813E8).** The SDK's `HF_ENTITY_AXAR23_GUARD_DOG` (`DFC8B9519169B67A`) is a pack whose drone,
  `125BA73B28DBB3E3`, does not exist; 0x87F0C0 spawns `DepositComponentData` +0x18 unchecked. **The real pack is `255EBC5767D7CEEC`**, drone
  `A0FF2F9A0CA6992A`. With it the drone comes out and fires for her. Rover, K-9, Hot Dog and Dog Breath: the SDK's ids are right.
- **Support weapon.** A medic runs behaviour 617, a specialist 618. Only 618's options (0x422650, table 0x2128550) have action **2331**
  (0x11187C0: slot 3 in hand, one shot, the weapon dropped, slot 1 back), so a medic never uses slot 3 by itself. With slot 3 put in its hands by
  `SwitchWeapon(inventory, entity, 3)` its ordinary fire action shoots it and its own reload refills it (Anti-Materiel Rifle, about 4 s).
  **That call only changes which slot is used: the gun stays on the back.** The model moves with `game.dll+0x8C0E90 ([game+0x3326DC0], gun, 0 in
  hand / 1 put away, 0.0f)` for each gun (state at its record +0x10). Neither call reaches the other machines.
  Its grenade throw puts slot 1 back. Seen firing from slot 3: Anti-Materiel Rifle, MG-43, GL-21.
- **Guns that build up (Laser Cannon and other heat guns with `HfWeaponHeat` +0x94 above 0, wind-up guns).** A SEAF's AI taps the
  trigger for 0.25 s every 0.85 s (press 0x786BE0, release 0x786DF0: `(wielders [game+0x3326420], entity, slot)`; press byte at +0x58, 0x20
  each; readiness at +0x68: 3 building up, 4 firing). The charge (WeaponHeats +0x50, 0x48 each, +0xC) needs about 0.55 s held, so
  the tap never fired. Holding the release back while the AI keeps tapping makes it fire: a Hulk went 1800 to 1169 in one 2 s beam,
  16% heat **[game]**. `MagazineRounds` gives a heat gun's heat, so 0 is cool, not empty.
- **A throw** (grenade, stratagem ball) puts the gun away for about 2.5 s and brings it back by itself: do not touch the equipment meanwhile.
- **Guns that charge and fire when let go** (`WeaponCharge`: Railgun, Epoch, Accelerator, Purifier, Loyalist). Live seconds: WeaponCharges
  map +0x20, +0x40, 0x28 each, +4. In the safe mode the charge stops at full (+0x18), so a trigger point above it is never reached; a Railgun held
  3.9 s did not blow up. Let go at 97% of full they all fire for the medic **[game]**; the Arc Thrower goes off by itself (+0xB8).
  The Quasar Cannon is a heat gun (charge 100 at 33/s, 100 heat a shot, 6.66/s cooling): one shot took a Hulk from 1800 to 0 **[game]**.
- **The medic's AI is slow on the trigger** (up to 8 s without a pull with a target in front of it), though it keeps the gun within 1 to 4
  degrees of the target. Pulling the trigger for it works: press 0x786BE0 `(wielders, entity, 0)`, aim by `WeaponDegreesTo` 0x7582D0 **[game]**.
- **Side 16 is invisible.** `PerceptionUpdate` (0x887760) passes over any entity whose faction mask is exactly 0x10, so nobody's eyes
  gather it; it is only noticed when it hurts someone. Hina Boss 0.1.9 is on 16 (`HER_SIDE`): SEAF, sentries and enemies do not see her **[code; the
  medic in the game]**. Writing the entry into the perceiver's list A as the game does (time +0x10, seen +0x30, memory +0x40, the
  eye's bit +0x4C) made the medic turn, aim and fire **[game]**. The clock is `[game+0x3326348]` +0x18, in us.
- **Enemy class:** `HealthSettings` +0x28: Scout Raider 0, Hulk 2; 1 and 3 seen on others. The specialist's rule asks for 2.
- **Not the support range:** AiEnemy +0xBC / +0xC0 (specialists 20 / 75, medics 0 / 0) is the distance at which a SEAF alternates its
  burst and pause timers (0xAA42D0).
- **Shield Generator Pack.** Worn by a SEAF it stands at 150 and stays off: 0x650B90 lets a worn shield on only for a wearer in the Helldivers'
  table (`[game+0x3326D20]` +0xF8). A hook answering 1 for that pack while it is not broken turns it on; absorbing, breaking and
  the 12 s until it comes back are then the game's own. Live state (ShieldManager +0x58, 0x14 bytes): +0 asked, +1 on, +2 broken, +3 recharging, +4 health.
- **Supply Pack.** The AI has no use for one. A box for a Helldiver is `game.dll+0x880E20 (-, -, helldiver)` after `NeedsAmmo`; what
  is left is the deposit's live record (`[game+0x33265E8]` +0x50, 8 bytes each: count, drone network id).

The rest of this section is the research from before the test.

**Yes, any weapon can be assigned. Not every weapon will be used properly.**

The specialists do not carry the player's MG-43 and EAT-17. They carry NPC versions of them: **[data]**

| | Player | SEAF version |
|---|---|---|
| MG-43 | `11C27D3BABB38956` | `587878FB76F4B9B1` |
| EAT-17 | `80932FA0ED6901D3` | `5C54E81A4AAA31FC` |

(Names from HD2Runtime's weapon list: `support/mg43/seaf`, `support/eat17/seaf`.) So the base game shows the AI can use a
support slot. It does not show that player weapons work unchanged.

### Where the loadout is
`InventoryComponentData`, 144 bytes per entity: **+0 primary, +16 support** (64-bit weapon resources). **[data]**

| Entity | Resource | Primary | Support |
|---|---|---|---|
| cha_battlefront_seaf (also _2, _3, _4, leaders) | `75F7E96AF7DCD303` | service rifle `3357EEBB0184FDEE` | none |
| specialist | `BFB5C88D557595D8` | MG-43 (SEAF) | EAT-17 (SEAF) |
| specialist_2 | `A6DCC225E1263606` | MG-43 (SEAF) | EAT-17 (SEAF) |
| medics | `14453B8FCB040099` ... | `CA4BBEF63C869C18` | - |

### Steps (what SEAF REVITALIZED / SEAF Captain does) **[mod]**
1. `add_entity` a copy of a SEAF, with its own `InventoryComponentData` and `SensorEyeComponentData`.
2. After `HF_EVENT_ENTITIES_READY`, write the weapon into +0 and/or +16.
3. `load_package` the weapon's package and wait for `HF_PACKAGE_RESIDENT` before spawning.
4. Give the AI the weapon's range, in its AiEnemy record (732 bytes): +200 primary min / max / preferred, +212 the same
   for support. Without this it fights at rifle range.
5. Set `SensorEye` +0 (front sight range) to the weapon's maximum + 15 m, or it cannot see far enough to use it.
6. Spawn that entity.

For a support weapon, start from a **specialist**: its AI data is already set up for one. **[guess]**

```c
static const char* const own[] = {"InventoryComponentData", "SensorEyeComponentData", NULL};
static HfEntity e = {.size = sizeof(HfEntity), .base = 0xBFB5C88D557595D8ull, .name = "yui/seaf-test/gunner", .own_components = own};
/* init */  g_seaf = api->add_entity(mod, &e);
/* ENTITIES_READY */
uint32_t n; uintptr_t inv = hf->component_record("InventoryComponentData", g_seaf, &n);
uint64_t gun = 0xA6A735ACCB4A327Full;               /* Stalwart */
if (inv && n == 144) hf->write(inv + 0, &gun, 8);
```

### What to expect
- Best bets: ordinary automatic and semi-automatic guns (Stalwart, HMG, Amendment). **[guess]**
- Doubtful: anything charged, melee, backpack-fed or thrown. They may not fire or reload.
- Guided weapons: see below. Not as they are, but probably possible.

### Guided weapons
**The crash is not a missile without a target. It is the player's lock-on code running for an NPC's weapon.** **[data]**

- SEAF REVITALIZED crashed at game.dll+918204, inside 0x917BF0. That function picks lock-on candidates by projecting them to
  the **local player's camera**. It runs for every weapon entity that has the lock-on component (219).
- The crashing instruction takes a candidate's raycast slot, subtracts 1 and uses it as an index. The slot was 0. The
  mod's author read the same crash dump that way; blocking all five weapons was their workaround.
- Why the slot is 0 for an NPC is not proven.
- A missile that never gets a target just flies straight (your own homing notes).

Your projects already show a non-player can fire a homing missile: **lock-stim-test** had a sentry fire the P-33 missile, 17
missiles and 32 target hand-offs, none left without a target (`hellforge-mods-src/docs/research/homing.md`). Rocket Sentry's
source says a sentry cannot fire that missile; the later test contradicts it. Destroyer hands Spear and P-33 missiles an enemy it
chose itself, or steers its own grenades in the projectile pool, which needs no missile at all.

**Design to test on SEAF [guess]:**
1. Copy an ordinary weapon that has **no** component 219, so the camera code never sees it.
2. Load package `64C37A90C0D906DE` and set the copy's `projectile_entity` to the P-33 missile `A1470A4DAB237264`.
3. Hand each new missile its target, as in `homing.md`: seeking manager `[game+0x3326DF0]`, state +0x00 target network id,
   +0x04 = 0x10, +0x34 = 1. Read the target from the SEAF's Behavior record (`[game+0x3326740]`, +0x18).

| Weapon | Lock-on component | Note |
|---|---|---|
| Spear, W.A.S.P., Missile Pistol, Warrant | on | do not give the original to an NPC |
| Commando | present but switched off (+0x1C = 0) | the scan skips it, so this crash may not apply to it; untested |

SEAF REVITALIZED 0.1.12 is already in your mods folder, **disabled**. It offers 116 weapons, and its weapon catalogue has the
resource and package of each. Its own notes say gameplay is unverified, and its menu needs Bingus Shared Loader v20 and
HD2Runtime 0.50.0. It is the quickest way to see which weapons they really fire.

---------------------------------------------------------------------------------------------------------------------

## 2. Stopping the stumble

**Correction: clearing the two "enabled" bytes, as this guide first said, is not enough.** The main stumble uses a second path
that never reads those bytes.

### What was missed **[data]**
Damage reaches the flinch animation two ways:

| Path | Checks "enabled"? | Blocked by the Hina research? |
|---|---|---|
| 0x941A20 (combat queue, explosions) | yes | yes, from 0.8.2 |
| **`ApplyDamage` 0x9235F0 -> 0x942160** | **no** | **no: nothing hooks it** |

That fits Boss Probe 0.8.6, which still logged `hit_medium_front/back/left/right` with 0x941A20 refused: 0x942160 sends those
same events. 0.8.7 then stopped them at the animation trigger, which hides the symptom.

SEAF rows are: type 1 (light) from stagger 1, type 2 (medium) from 20, type 4 (its event names are not known) from 30. The light row is marked disabled, but the second path
ignores that, so SEAF may flinch from nearly any hit.

### Fix to test: end the row list at row 0
Both paths stop at the first row whose type is 0 and then do nothing. So set the type of row 0 (record +4) to 0. It is data
only, and each SEAF has its own record, so no other unit changes.

```c
static const uint64_t kSeaf[] = {
    0x75F7E96AF7DCD303, 0x6B22AE8E5F669D4F, 0xA00331F24DEEF2EE, 0x548136F66F5C9B5C,   /* troopers */
    0xBCFC57848F206106, 0x78DABC7344E50234,                                           /* leaders */
    0x14453B8FCB040099, 0x6FB1E73E00A84329, 0xC47287D738BE91C3,                       /* medics */
    0xBFB5C88D557595D8, 0xA6DCC225E1263606 };                                         /* specialists */
/* HF_EVENT_ENTITIES_READY */
for (int i = 0; i < 11; i++) {
    uint32_t type = 0, min = 0, zero = 0;
    uintptr_t r = ((uintptr_t (*)(uint64_t))(game + 0x500A50))(kSeaf[i]);   /* check its bytes with code_matches first */
    if (!r || !ReadAt(r + 4, &type, 4) || !ReadAt(r + 8, &min, 4) || type != 1 || min != 1) {
        hf->log(self, "seaf %d: record not as expected", i); continue; }
    hf->write(r + 4, &zero, 4);
}
```
Fallback: hook 0x942160 and return for SEAF entities. A mod's own SEAF copy needs `HitReactComponentData` in `own_components`.

**Tested in the game, 2026-12-28 (it works):** `hellforge-mods-src/probes/seaf-stumble-test` 0.1.3, through the Game Bridge.
0.2.0 makes the same change, always on, with no hotkey.

| | Hits with stagger | Flinches |
|---|---|---|
| Fix off | 51 | 51 of 51 flinched (by 0x942160), bullets through the "disabled" light row too; 0x941A20 asked for 39 more |
| Fix on | 46 (40 in the logged run, 6 with the final build) | 0 |

The log of the run is next to this file. HellForge's `component_record("HitReactComponentData", ...)` returns 0 here (why is not known), so
the snippet above and the mod take the record from the game's own lookup, `game.dll+0x500A50 (resource)`.
Abilities 2354-2358 fire very often in a gunfight without any hit; in pictures 0.8 s apart two of them did not look like a stumble.
Abilities 2364 and 2407 also start on every SEAF as it spawns.

### Other things that look like a stumble
| Cause | Where | Fix |
|---|---|---|
| Cower under fire (AI) | behaviour 615, event `0xD8526D18` in 0x3F7170 rolls and plays `suppressed` | hook 0x3F7170, return for that event |
| Reaction when its alert state changes (AI) | 0x7F0700 queues it, 0x7E9880 plays abilities 2354-2358 named in its AiEnemy record (+0x194, +0x198, +0x1AC..+0x1C0, +0x1CC) | set those to 0 |
| Push / knockdown from rockets and cannons | each hit's outcome | Boss Probe 0.9.0's three hooks |
| Stun, gas, fire, being downed | status effects, life state | separate; `guard.h` blocks them |

The second row corrects the older notes: 2355 and 2358 were taken for hit flinches, but the code that queues them runs when
the AI's alert state changes, not when it is hit. That being shot can trigger such a change is **[guess]**.

```c
typedef void (*SeafEventFn)(void* ctx, uint32_t event, void* c, void* d);
static SeafEventFn s_seafEvent;
static void SeafEvent(void* ctx, uint32_t event, void* c, void* d)
{
    if (event == 0xD8526D18u) return;   /* suppressed: keep fighting */
    s_seafEvent(ctx, event, c, d);
}
```
Test the causes one at a time, with a log line at 0x942160, so each stumble can be put down to one of them.

### Changing the AI more broadly
| To change | Where |
|---|---|
| Which actions it picks, how often, at what range | hook 0x3FB7C0 `(ctx, weights, &count)`: returns rows of 0x60: +0 ability, +0xC / +0x10 min / max range, +0x24..+0x30 cooldowns. 2317 fires the rifle, 2330 throws a grenade **[mod: boss-probe]** |
| How it responds to events | 0x3F7170, as above |
| Weapon ranges | AiEnemy record +200 / +212 |
| Speed | `HfAiEnemy` speeds |
| Sight | `HfSensorEye` |
| Where it goes, what it faces | 0x5B36C0 destination, 0x5B3430 speed, 0x7F10D0 face |
| Its whole behaviour | `HfEntity.behaviour` (a vanilla id). `add_behaviour` only extends the two Pelican behaviours |

---------------------------------------------------------------------------------------------------------------------

## 3. Custom objectives: how the game does it

**Tested in the game, 2026-12-28 (it works).** The game has a complete objective system that a mod can drive directly.
Example mod: `hellforge-mods-src/probes/objective-test`. **0.3.1 (installed) adds a primary objective, "OUTRUN TYRANNY: Run 100 metres"**.
0.2.3 (kill counts, two steps, a timer; all secondary) is `objective-test-0.2.3.zip`. Pictures: `primary-*.jpg` and `objective-*.jpg` here.

### A primary objective (class 0), 2026-12-28
Two missions, difficulty 1, Automatons, alone, as host, no crashes.

**Seen in the game:**
- It stands **in the primary list beside the mission's own**, same orange badge, with its step and a percentage.
- **It holds extraction.** With the mission's own primary done and ours at 0-90 m, extraction stayed shut. It opened when the 100 m were
  done ("Extraction available").
- The other way round too: ours done, the mission's own not, extraction stayed shut.
- At 100 m Mission Control says "Objective completed" and the entry is greyed out like a finished primary.
- After it the extraction terminal, the shuttle and boarding work as usual.

**Read from the game's memory at the end of the mission:** the game's result record lists ours as a completed objective. The primary credit
(badge `34FFE656`) was 1.00, **the same as in a mission without our objective**: an extra primary is one more thing you must do, but does
not add credit of its own.

**Only from code:** if it failed, the game would fail the others too (point 6 below). The metres of the whole squad count together.

**Not seen:** the results screen and the XP. A mission started by the Game Bridge never leaves the shuttle's take-off shot. The same mission
without our objective stops there too, so the objective is not the cause. A mission started from the war table is needed for this.
The mission's own primary was completed by a test helper, not played.

**How:** the row entry is `{id, 1.0f, 0, 0, 1, 1}`: class 0, no difficulty budget to change. The rest is "your own rule" in the recipe below.

### Secondary objectives (0.2.3)

**Seen working in the game** (difficulty 1, alone, as host, no crashes):
- An unused objective added to the mission, with **its own title, step text and goal**, in the game's own HUD list with its bar. On an
  Automaton and on Illuminate missions.
- **Kills count**, and at the goal Mission Control says "Objective completed" and the entry goes away.
- **Two steps** in one objective ("1/2 Kill enemies of any kind", "2/2 Kill Overseers"), each counting from 0.
- **Only a chosen enemy counts**: Watchers did not move the Overseer step, Crescent Overseers did.
- **A rule of the mod's own**: "Hold for a minute" was moved and finished by the mod alone.

**Still only from reading code, or not known:** multiplayer; failing, locking and jumping steps; spawning one in mid-mission; objectives
with a place on the map; class 1.

### Life cycle
1. **Draw.** `SelectObjectives` 0x1756730 picks ids from the mission's row: 0x3773420, 0x380 each, 162 rows; 32 entries of
   0x18 at +0x40 (filled in order): +0 id, +4 weight, +8 flag, +0xC class (0 main, 1 step, 2 secondary, 3 optional), +0x10 min, +0x14 max.
2. **Look up.** Each id has a definition: 0x32EF870, 0xA0 each: +0 id, +8 name, +0x10 faction, **+0x18 entity**, +0x20 most
   per mission, +0x24 / +0x28 difficulty range, **+0x2D "needs no place on the map"**.
   Two things can keep an objective out:
   - **The difficulty's budget** for optional (+0x28) and secondary (+0x2C) objectives, 0x330 a level. Difficulty 1 has 0 of both.
     HellForge moves this table, so take its address from the `lea` at 0x17567E9, on the ship.
   - **The game's config**, which can switch off an objective by id. In the running game it switches off
     `Objective_il_purge_illuminates`.
3. **Spawn.** With a place: 0xF8F1D0 finds a spot and 0xF8E530 picks its map piece (stamp). Without one, `LaunchMission`
   0xAD0010 simply spawns the entity.
4. **Register.** The entity's ObjectiveComponent (92, 2768 bytes) adds it to ObjectiveManager `[game+0x3326DA0]`
   (0x5DEF00, 0x5D0DE0).
5. **Run.** 0x5D2DA0 updates every objective each frame. When a stage's goal is met it sends event `0x4DA07A74` to the
   objective's own entity, and **that entity decides**: `bug_kill_world` completes itself (all steps at once), `gen_collect_samples`
   does nothing. The progress is not cleared between stages.
6. **End.** After the last stage it is done. If a main objective or step fails, the game fails all the unfinished ones.
7. **Extraction.** 0x5D91B0 is the gate. Unfinished classes 0 and 1 hold it (unless the stage allows it); 2 and 3 never do.

### The manager
+0x24 count, +0x50 headers (entity at +8), +0x60 instances (0x1078: +0x1014 stage count, +0x1018 state, +0x1038 class), +0x68
network state (100 bytes: +0 position, +0x18 stage, +0x20 state, +0x24 progress, +0x2C counters, +0x44 1 = not discovered).

States: **0 active, 1 locked, 2 done, 3 failed**. A main objective stays locked until its steps (class 1) are done.

### Functions to call
They write the replicated state, so call them on the **host only**. Check the entity is in the manager first: most of them
do not, and would write out of bounds. `mgr` is the manager, `0` an unused argument.

| Action | Call |
|---|---|
| Next stage (finishes after the last) | 0x5D7CE0 `(mgr, entity)`; only while state is 0 |
| Complete now | 0x5D7E40 `(mgr, entity)` |
| Fail | 0x5D7FD0 `(mgr, entity)` |
| Unlock / lock | 0x5D80F0 / 0x5D81E0 `(0, entity)` |
| Jump to a stage | 0x5D7BB0 `(0, entity, stage)` |
| Add progress (kills and similar) | 0x5DB2F0 `(mgr, 0, entity, float amount, int stage)` |

### Making a new one
There is no spare definition, but **19 real ones are used by no mission row** and can be rewritten. Two placeless ones proven as donors:

| Donor | Id | Entity | Good for |
|---|---|---|---|
| `Objective_bug_kill_world` | `B7199EBD` | `A39C3D37075AD193` | counting kills |
| `Objective_gen_collect_samples` | `DE15642C` | `DE71A7A387F30EF5` | a rule of the mod's own |

Not `Objective_il_purge_illuminates`: the game's config switches it off, and the draw skips it. (This is Arrowhead's own "Kill Illuminate
Overseers" objective, so the Overseer step of 0.2.3 was not a new idea. No mission of this build uses it.)

**Definition** (0x32EF870, 0xA0 each): +0x10 faction (0 any), +0x24 lowest difficulty, **+0x34 and +0x38 title**, +0x3C briefing.

**ObjectiveComponent record** (from the game's lookup 0x4FA880; `component_record` gives nothing for it). Steps of 0x120, the first at +0x50:

| In a step | Meaning |
|---|---|
| +0 | type; 7 = kills. 0 ends the list of steps |
| +8 | up to 8 enemies, 0x18 apart: entity ids. **None = any kill counts** |
| +0xC8 | text id of the step |
| +0x114 | 1 = bigger enemies count for more, 0 = each kill is 1 |

The goal is ten floats at record +0xA88, one per difficulty, **the same for every step**.

**Texts:** `add_entity` a copy of an entity that has a name (the mod uses the Gatling Sentry) with your text as its `title`. Its
`EncyclopediaRecord` +0 is then a text id you can write into these fields.

Recipe **(tested)**:
1. At `HF_EVENT_ENTITIES_READY`: write the steps and goals, the faction and lowest difficulty, and put
   `{id, 1.0f, 0, 2, 1, 1}` (secondary) in a free entry of the mission rows. Primary: `{id, 1.0f, 0, 0, 1, 1}`. Optional: `{id, 1.0f, 1, 3, 1, 1}`.
2. On the ship: write the texts. Secondary and optional only: add 1 to the difficulty budgets, so no normal objective loses its place.
3. **Several steps:** hook complete (0x5D7E40). With steps left, call next stage (0x5D7CE0) instead, then add-progress with minus the
   progress to set the count back to 0.
4. **Your own rule:** give the step an enemy that does not exist, add progress with 0x5DB2F0, and at the goal call 0x5D7CE0 yourself.
5. An optional objective (class 3) starts hidden until found: write 0 to its +0x44 and send field `0x7DF7DCE8` with `QueueFieldWrite`.
   This changed the value; the objective was not seen on the HUD as optional, because the other one was showing.

### Limits
- In these tests the HUD showed **one secondary or optional objective at a time**: with both added, only the first was seen.
- An objective missing from the mission's row gets **class 0 (main)** and would hold up extraction. So list it in the row.
- **16 objectives per mission** at most: the HUD, map and mission-end report have 16-entry lists.
- Every player would need the same edits.

### Alternative: run it entirely in the mod
Hina Boss does this: `planet.h` (are the mains done?), `kb_spawn.h`, `bar.h`, `reward.h`. Simple and proven, but it is not in
the objective list or the mission result.

---------------------------------------------------------------------------------------------------------------------

## Test order
1. Stumble: done, the fix works (section 2). Left: whether cowering or pushes still bother.
2. Objectives: done, primary ones too (section 3). Left: finish a mission started from the war table (results screen, XP), then multiplayer.
3. Weapons: done (section 1). Left: real SEAF drop-offs, multiplayer.
