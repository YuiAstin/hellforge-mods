/* Blaze (yui.blaze): Blaze's kit from Arknights for your own Helldiver (solo or host). Rhodes Island's Elite Operator, a
 * Centurion Guard with a chainsaw. Design: docs/blaze-design.md.
 *
 * 0.1.51 (Yui: the new engine dumps): a root-motion probe: her root mode on for each swing, the engine's wanted root
 *   pose logged against where she stands (root_probe, root_mode).
 * 0.1.50 (Yui: the swing feels slow; DMC's frames are 60 fps, her clip's 30): swing_speed 2 (F9 slider, live) on
 *   attack_speed and the swing's ability speed; the step follows the clip (step_speed back to 1).
 * 0.1.49 (Yui: the push works but small; steps still too small): push 9 m, full strength to 6.75 m; step 1.6 m.
 * 0.1.48 (Yui: the sweep still did nothing, the throw threw a grenade): her source wasn't installed with 0.1.47, so
 *   HellForge rebuilt 0.1.46; the toss stows to selection 0 (empty hands; 4 was her grenade) and never releases a grenade.
 * 0.1.47 (Yui: the sweep did nothing): HellForge would not spawn the added push explosion; a round of hers shot down
 *   at her feet carries it now (the vanilla push if that fails); 6 m wide.
 * 0.1.46 (Yui: the game has its own stagger and stumble; a stun holds them in place): the sweep is a Hellpod landing's
 * push (explosion 123, sweep m wide) at her feet, one of her own blasts (sweep_mode 1).
 * 0.1.45 (Yui: swarms shred her: a hit should stagger the rest): a swing's first hit (and the arc's) staggers every other
 * enemy within sweep m (3.5) and pushes the lighter ones sweep_push m (1.0) away.
 * 0.1.44 (Yui: the toss still bursts at the top a lot): its path skips her own body too (it met her legs).
 * 0.1.43 (Yui: no more throws; the step 30% faster): the toss's direction from her hand scaled to its length (it flew
 * 0.04 m); her step on the curve 1.3 times as fast (step_speed).
 * 0.1.42 (Yui: the dump tells how it chews): the bite is the hit volume's own fields; hers take the CQC-9's (arc_bite),
 * the made-up grind off (arc_grind 0); the probe's log stays.
 * 0.1.41 (Yui: see how the game makes the saw chew): her running swing's ability record logged every frame (a probe).
 * 0.1.40 (Yui: the arc should stop and grind; the toss measured from her arm): the arc's first hit holds her swing
 * arc_grind s (0.35) with her hit volume grinding on; the toss flies along the crosshair's direction from her hand.
 * 0.1.39 (Yui: the saw hits on the wind-up, not the arc: both): her hit volume through her clip's arc (arc_start 0.55
 * to arc_end 0.72 s at her swing speed), the CQC-9's own wind-up hits kept.
 * 0.1.38 (Yui: try 1.0 m, the HD2 scale is odd): step_scale 3.65 (her step 1.0 m).
 * 0.1.37 (Yui: the step only in the animation, she snapped back): the clip's forward travel taken out (boss bone) and
 * her body moved on the same curve for swings started standing.
 * 0.1.36 (Yui: no steps: the legs were isolated): legs free only for a swing started while moving; standing, her clip's
 * own legs and step.
 * 0.1.35: Yui's new swing A (a step into the hit in the clip itself); the code's step off (step 0) until the clip's
 * root travel is taken out and moved by code.
 * 0.1.34 (Yui: the swing while moving is not mine): with her legs free, every walking slot of the swing's body states
 * plays her clip (upper body only; the legs keep the game's walk).
 * 0.1.33 (Yui: if the game just sends walk, do the same): the step sends her walk (jog past step_anim 2.5) and idle
 * after it, when she stood still (step_events); step_input off.
 * 0.1.32 (Yui: still a slide either way: see how the game makes her walk): her action record's direction logged with
 * her velocity while she moves (input_watch); the step writes its direction there too (step_input, a test).
 * 0.1.31 (Yui: she slides, not steps; the standing swing should not lock the legs): while her swings are on, layer 1's
 * swing states take mask 51 (all but the root and legs) and layer 0 no longer enters its swing states (swing_legs): her
 * legs stay in the game's walk and idle; and let the game's walking cycles move her legs): her machine is told move_speed =
 * step_anim during the step, so her swing's walking clips (the game's legs) blend in.
 * 0.1.30 (Yui: the basics: a step forward with each swing, and hit stop): each melee swing steps her forward (step,
 * towards an enemy in front); a swing's first hit holds her and the one hit still hitstop s (a Power Strike's longer).
 * 0.1.29 (Yui: still bursts at the top sometimes): the throw's path skips the thrown one's own body (it stopped steep
 * throws at 1.5 m).
 * 0.1.28 (Yui: nothing stowed, the arms broken): the stow is selection 4 by default (nothing learned that session left
 * her weapon out, and the throw over it broke her arms); no throw animation when nothing was stowed.
 * 0.1.27 (Yui: through the state machine): the draw and holster states play at attack_speed, 1 / toss_switch while the
 * toss runs (their animations faster, not cut).
 * 0.1.26 (Yui: faster stow and draw, stow as she slides): her weapon is stowed as the slide starts (toss_stow_slide;
 * back if it catches nothing), its holster and wield times x toss_switch (0.35) while the toss runs.
 * 0.1.25 (Yui: stow her weapon, catch it in her right hand, the vanilla throw, her weapon back): the slide's grab stows
 * what she holds (the selection the game's own grenade throw uses, learned from one of hers), holds it at her right hand,
 * plays the game's order (arm_grenade, 0xD770D637, throw_far) and asks her old selection back after the throw.
 * 0.1.24: each throw's events logged (40 a throw, with the weapon in hand), to find why the throw does not play on her
 * chainsaw.
 * 0.1.23 (Yui: the apex burst back): lifted as it leaves her hand, she was 6 m over the camera's line, so it flew
 * straight down 1.5 to 3 m; the crosshair's line is now taken from the camera raised as much; the throw is resent on a
 * fall only before the release.
 * 0.1.22: the throw on the ground, the lift as it leaves her hand (toss_lift_late 1; fall cut the throw short); a fall
 * during the throw sends it again.
 * 0.1.21 (Yui: thrown ones went through the ground): collision and its own physics back at toss_collide m (4) from her;
 * toss_lift 6.
 * 0.1.20 (Yui: sometimes no throw, it bursts at the top): the crosshair's line starts past her hand (it met her and the
 * held one: throws of 0.5 m); draw_grenade, then throw_far, then throw_done; every event logged around a throw.
 * 0.1.19 (Yui: lift her, the grenade toss, throw it straight at her crosshair): the toss (toss 1) after toss_after s of the
 * hold; it lands with explosion toss_blast.
 * 0.1.18 (Yui: the grab still shredded: hold only): the held one takes the grab's first tick (grab_damage 1) and nothing
 * else; no execution (grab_kill_cap 0); her grab hit volume stops after that tick. A toss animation will deal damage later.
 * 0.1.17 (Yui: the slide is right now; the grab still killed all it held): she grabs the first enemy she runs into during
 * a slide (grab_contact m), no swing needed (grab_on_swing 0); the held one takes only grab_damage over the hold.
 * 0.1.16 (Yui: the slide still slow; the grab killed all it touched): her slide's speed is the game's own slide speed
 * in her Avatar settings (slide_speed, 7 m/s; the game's 3), not a push; the grab's damage paced over the hold whatever
 * hits the held one (her running chainsaw ground it); no shells as a mission begins.
 * 0.1.15 (Yui: C's blast too small and it hurt her): full heat during Boiling Burst calls nine 380mm barrage shells in
 *   front of her, 3 rows of 3 rippling out a row at a time; never on her (her own blasts, and the damage near them
 *   cancelled); the health cost 0 by default (c_cost); c_heat_bonus heats her saw faster during it (1: off).
 *
 * 0.1.14 (0.1.13's watch: the slide's first push is her speed over 3 m/s, spent in a frame or two, then ~3 m/s): the push
 *   is kept, slide_extra (4) m/s for slide_push (0.35) s of every slide of hers (F9: Dodge).
 *
 * 0.1.13 (Yui: not a cap: the game's slide from a run is faster): slide_hold 0 (the crouch raise off); every slide of
 *   hers is watched (SlideStart hooked): her movement and slide records and her measured speed, every 0.1 s.
 *
 * 0.1.12 (0.1.11 played: no faster; every slide ~3.0 m/s, then slowing; the value set read 1.0, a direction): that
 *   write is gone; for slide_hold s from each game slide her crouched speeds are dodge_speed (their cap on the slide, likely).
 *
 * 0.1.11 (0.1.10 played: the slides ran 2-5 m/s; the held one that lived sank into the ground): the game's slide carries
 *   her moving speed (SlideUpdate reads it each frame and slows it), which the swing's lunge had raised: it is set to
 *   dodge_speed (8) as the slide starts; slide_boost back to 1 (it changed nothing). The held one is never put under the
 *   ground, and one that lives is set down on the ground when let go.
 *
 * 0.1.10 (Yui: keep the faster slide after a swing, it looks right; the held enemy's body moves her about): the swing
 *   cancel is off (cancel_swing 0); each game slide logs her speed every 0.1 s and whether a swing was running, to make
 *   every slide like that one; the held enemy and she no longer collide (kb_nocollide.h).
 *
 * 0.1.9 (Yui: a swing right before the dodge took her further): the dodge interrupts her running swing first (the
 *   game's ability interrupt, 0x7CB610).
 *
 * 0.1.8 (Yui: 0.1.7's slide no faster): the game's slide value (Avatar +0x70, set by SlideStart) read, logged and
 *   multiplied by slide_boost (1.5); every refusal of the game's slide logged.
 *
 * 0.1.7 (0.1.6 played: the game's slide every time, at a set speed, too slow): dodge_speed 15 (was 10).
 *
 * 0.1.6 (Yui: see how the game does the slide): the dodge starts the game's own slide (SlideStart, its own animation,
 *   collision, slopes and end) with her velocity set to dodge_speed the way she moves first; the stepped slide only
 *   when the game will not slide her (game_slide 0: always).
 *
 * 0.1.5 (0.1.4 played: eight slides ended "blocked" on open ground, the game's controller overriding her velocity):
 *   the slide steps her itself each frame, looking ahead for walls, structures and enemies and landing each step on the
 *   ground under it (slopes up and down).
 *
 * 0.1.4 (Yui: 0.1.3's slide looked very off, went into a bot fabricator, could not go down or up a slope): the slide is
 *   velocity alone again, so the game's collision and ground stay; its speed along the path is pulled toward where she
 *   should be by now (the same 4 m from a stand or a sprint), up and down follow how she actually moves, and she stops
 *   when something holds her a metre short.
 *
 * 0.1.3 (0.1.2 played: Z, the swing, X, C, the perfect dodge and the grab work; Yui: the slide's length went by her speed
 *   before it, and a HUD): the slide is a set path (dodge_speed m/s for dodge_time s, short of a wall); her HUD (hud-src,
 *   built into data/ by tools/hudpack.py): her skills beside the stratagem list, the heat bar, Boiling Burst and the
 *   counter at the bottom middle.
 *
 * 0.1.2 (0.1.1 crashed as the chainsaw spawned: its entity copy lacked a component HellForge could not copy): her
 *   chainsaw is a CQC-9 of the game's own, hers by its entity (the one Z spawned); its stats were the kit's hit hooks' anyway.
 *
 * 0.1.1 (0.1.0 crashed the game on Z: the chainsaw spawned before its model was in): Z loads the CQC-9's own package
 *   (at the mission start too) and spawns only once the game has its model.
 *
 * 0.1.0 (untested, 2026-12-12): the whole kit, first build.
 *   Z: her chainsaw (key_s1): a CQC-9 Defoliation Tool (0.1.0: an entity copy; 0.1.2: the game's own, hers by entity) put in
 *     her support slot, her support weapon back on the second press (Mostima's wand). Unlimited fuel. Its hits deal
 *     saw_damage x the CQC-9's and pierce saw_ap more. Heat: it builds while her saw keeps landing hits (full in
 *     heat_fill s), from heat_low to heat_high x damage and up to heat_speed faster swings; it drains heat_wait s after
 *     her last hit, empty in heat_drain s. Yui's swing clip plays on it (swing_swap.h).
 *   Dodge (replaces the dive, dodge 1): the Helldiver's slide (Dodge Probe 0.3.2 mode 3, played), dodge_speed m/s for
 *     dodge_time s the way she moves, iframes s in which hits do nothing. A hit in them is a perfect dodge: a counter
 *     window of counter_window s.
 *   Counter: a melee swing in the counter window grabs the nearest enemy within grab_reach m in front of her: held at
 *     her left hand for grab_time s (placed and frozen: the Grab Probe's way, not played yet) while a hit volume of hers
 *     saws it for grab_damage over the hold; one of grab_kill_cap health or less at the end dies.
 *   Power Strike (passive, S1): every ps_every-th swing's hits deal ps_mult x and stagger (Stun Small).
 *   X Chainsaw Extension Module (key_s2): charges x_charge s from each spawn; pressed once ready, it stays on until she
 *     dies: melee x x_mult, x_taken less damage taken.
 *   C Boiling Burst (key_s3): c_seconds s of melee damage and damage resistance ramping up to +c_ramp; full heat in it
 *     calls nine 380mm shells in front of her, three rows of three rippling outward (0.1.15; c_cost of her health). Cooldown
 *     c_cooldown s.
 *   Emergency Defibrillation (passive): a hit that would take her under defib_below of her health heals her to
 *     defib_to instead, and for defib_hold s her health can't drop under that. Once a life.
 *   Not yet: the wider arc (Centurion) and X's reach (a hit volume of the chainsaw's own: its template not found yet),
 *   Harsh Training (no status-duration hook known).
 *
 * Research credit: the hit-result layout, the hooked functions, the entity reads come from Helldiver Survival Rework 0.3.2
 * by enochlophobianumerophobia (MIT) and Scope of Authority's Apex knockdown notes, whose research used HD2Runtime by
 * SkyeShade's catalogues (https://github.com/SkyeShade/HD2Runtime). See THIRD_PARTY_NOTICES.md. */
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"

#define VERSION "0.1.51"
#define BUILD "25480438"

#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#define KB_OWN_SLOTS 16
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_body.h"
#include "kitbase/kb_nocollide.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_options.h"
#include "kitbase/kb_roster.h"
#define ResOf ResOfWield
#include "kitbase/kb_wield.h"
#undef ResOf

KB_ROSTER_EXPORTS(blaze)
KB_OPTIONS_EXPORTS(blaze)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_sawDamage = 1.5f, s_sawAp = 1, s_heatLow = 0.6f, s_heatHigh = 1.5f, s_heatSpeed = 0.3f, s_swingSpeed = 2.0f, s_heatFill = 4, s_heatWait = 2, s_heatDrain = 3;
static int s_dodge = 1, s_gameSlide = 1;
static float s_slideBoost = 1.0f, s_slideHold = 0, s_slideExtra = 0, s_slidePush = 0.35f, s_slideSpeed = 7, s_slideTime = 1;
static int s_cancelSwing = 0;
static float s_dodgeSpeed = 8, s_dodgeTime = 0.4f, s_iframes = 0.3f, s_counter = 1.0f;
static int s_stepCurve = 1, s_tossFromHand = 1;
static float s_arcGrind = 0, s_sweep = 9.0f, s_sweepPush = 1.0f, s_sweepMaxHp = 1500;
static int s_sweepMode = 1;
static uint32_t g_sweepBlast, g_sweepRound;
static int s_rootProbe = 1, s_rootMode = 1;   /* 0.1.51 */
static int s_arcBite = 1;
static float s_arcStart = 0.55f, s_arcEnd = 0.72f;
static float s_stepScale = 5.84f, s_stepSpeed = 1.0f;   /* 0.1.38 (Yui: try 1.0 m): 0.274 m x 3.65 */
static int s_stepInput = 0, s_inputWatch = 1, s_stepEvents = 1;
static int g_stepSentWalk;
static float s_stepAnim = 3, s_step = 0, s_stepTime = 0.2f, s_stepReach = 3.5f, s_hitstop = 0.05f, s_hitstopPs = 0.1f;
static float s_grabContact = 1.8f, s_tossAfter = 0.35f, s_tossLift = 6, s_tossRelease = 0.25f, s_tossSpeed = 30, s_tossRange = 40;
static int s_toss = 1, s_tossBlast = 59;
static float s_tossCollide = 4;
static int s_tossLiftLate = 1, s_tossStow = 0, s_tossStowSlide = 1;
static float s_tossSwitch = 0.35f;
static int s_grabOnSwing = 0;
static float s_grabReach = 3, s_grabDamage = 1, s_grabTime = 1.5f, s_grabKillCap = 0;
static float s_psEvery = 3, s_psMult = 2.9f;
static float s_xCharge = 60, s_xMult = 2, s_xTaken = 0.35f;
static float s_cCd = 70, s_cSeconds = 10, s_cRamp = 0.8f, s_cCost = 0, s_cHeatBonus = 1, s_cRowFirst = 8, s_cRowStep = 7, s_cSpread = 7, s_cRowDelay = 0.3f;
static int s_cShell = 94;   /* HF_EXPLOSION_ORBITAL_380MM_HE_BARRAGE_SHELL_IMPACT */
static float s_defibBelow = 0.25f, s_defibTo = 0.5f, s_defibHold = 6;
static int s_optionsKey = 0x78;
static int s_swingSwap = 1, s_swingConstraint = 0, s_swingLegs = 1;
#include "swing_swap.h"
static const KbSetting kSettings[] = {
    KB_F("saw_damage", s_sawDamage, 0, 20), KB_F("saw_ap", s_sawAp, 0, 10), KB_F("heat_low", s_heatLow, 0, 5), KB_F("heat_high", s_heatHigh, 0, 10),
    KB_F("heat_speed", s_heatSpeed, 0, 2), KB_F("swing_speed", s_swingSpeed, 0.25f, 4), KB_I("root_probe", s_rootProbe, 0, 1), KB_I("root_mode", s_rootMode, 0, 7), KB_F("heat_fill", s_heatFill, 0.1f, 30), KB_F("heat_wait", s_heatWait, 0, 30), KB_F("heat_drain", s_heatDrain, 0.1f, 30),
    KB_I("swing_swap", s_swingSwap, 0, 1), KB_I("swing_constraint", s_swingConstraint, 0, 1), KB_I("swing_legs", s_swingLegs, 0, 1),
    KB_I("dodge", s_dodge, 0, 1), KB_I("game_slide", s_gameSlide, 0, 1), KB_F("slide_boost", s_slideBoost, 0.1f, 5), KB_I("cancel_swing", s_cancelSwing, 0, 1), KB_F("slide_hold", s_slideHold, 0, 3), KB_F("slide_extra", s_slideExtra, 0, 20), KB_F("slide_push", s_slidePush, 0, 2), KB_F("slide_speed", s_slideSpeed, 0, 30), KB_F("slide_time", s_slideTime, 0.2f, 4), KB_F("dodge_speed", s_dodgeSpeed, 0, 30), KB_F("dodge_time", s_dodgeTime, 0.05f, 2), KB_F("iframes", s_iframes, 0, 2),
    KB_F("counter_window", s_counter, 0, 5),
    KB_F("step", s_step, 0, 3), KB_I("step_curve", s_stepCurve, 0, 1), KB_F("step_speed", s_stepSpeed, 0.1f, 4), KB_F("arc_start", s_arcStart, 0, 3), KB_F("arc_end", s_arcEnd, 0, 3), KB_F("arc_grind", s_arcGrind, 0, 2), KB_F("sweep", s_sweep, 0, 20), KB_I("sweep_mode", s_sweepMode, 0, 1), KB_F("sweep_push", s_sweepPush, 0, 4), KB_F("sweep_max_hp", s_sweepMaxHp, 0, 100000), KB_I("arc_bite", s_arcBite, 0, 1), KB_I("toss_from_hand", s_tossFromHand, 0, 1), KB_F("step_scale", s_stepScale, 0, 12), KB_I("step_input", s_stepInput, 0, 1), KB_I("step_events", s_stepEvents, 0, 1), KB_I("input_watch", s_inputWatch, 0, 1), KB_F("step_anim", s_stepAnim, 0, 8), KB_F("step_time", s_stepTime, 0.03f, 0.5f), KB_F("step_reach", s_stepReach, 0, 8), KB_F("hitstop", s_hitstop, 0, 0.3f), KB_F("hitstop_ps", s_hitstopPs, 0, 0.5f), KB_F("grab_reach", s_grabReach, 0.5f, 10), KB_F("grab_contact", s_grabContact, 0, 5), KB_I("toss", s_toss, 0, 1), KB_F("toss_after", s_tossAfter, 0, 3), KB_F("toss_lift", s_tossLift, 0, 12), KB_F("toss_release", s_tossRelease, 0, 1), KB_F("toss_speed", s_tossSpeed, 2, 100), KB_F("toss_range", s_tossRange, 3, 150), KB_I("toss_blast", s_tossBlast, 0, 200), KB_F("toss_collide", s_tossCollide, 0, 30), KB_I("toss_lift_late", s_tossLiftLate, 0, 1), KB_I("toss_stow", s_tossStow, 0, 16), KB_I("toss_stow_slide", s_tossStowSlide, 0, 1), KB_F("toss_switch", s_tossSwitch, 0.05f, 1), KB_I("grab_on_swing", s_grabOnSwing, 0, 1), KB_F("grab_damage", s_grabDamage, 0, 100000), KB_F("grab_time", s_grabTime, 0.2f, 5), KB_F("grab_kill_cap", s_grabKillCap, 0, 1000000),
    KB_F("ps_every", s_psEvery, 1, 10), KB_F("ps_mult", s_psMult, 1, 20),
    KB_F("x_charge", s_xCharge, 0, 600), KB_F("x_mult", s_xMult, 1, 10), KB_F("x_taken", s_xTaken, 0, 0.95f),
    KB_F("c_cooldown", s_cCd, 0, 600), KB_F("c_seconds", s_cSeconds, 1, 60), KB_F("c_ramp", s_cRamp, 0, 5), KB_F("c_cost", s_cCost, 0, 0.9f),
    KB_F("c_heat_bonus", s_cHeatBonus, 1, 5), KB_F("c_row_first", s_cRowFirst, 0, 50), KB_F("c_row_step", s_cRowStep, 1, 30), KB_F("c_spread", s_cSpread, 1, 30),
    KB_F("c_row_delay", s_cRowDelay, 0, 3), KB_I("c_shell", s_cShell, 0, 4095),
    KB_F("defib_below", s_defibBelow, 0, 0.9f), KB_F("defib_to", s_defibTo, 0.05f, 1), KB_F("defib_hold", s_defibHold, 0, 60),
    KB_F("hp_mult", s_hpMult, 0.1f, 10), KB_F("stamina_mult", s_staminaMult, 0.1f, 20),
    KB_I("options_key", s_optionsKey, 0, 255),
};

/* The default blaze.ini: tools/inigen.py writes the file from this text (the mod never writes it) */
static __attribute__((unused)) void DefaultIni(FILE* f)
{
fprintf(f, "; Blaze %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q), or Shift, Ctrl or Alt alone. The game still sees the keys too, so pick ones it leaves alone.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; Z: her chainsaw in her support slot (Z again gives her support weapon back). Its hits deal saw_damage x the\n"
               "; CQC-9's and pierce saw_ap more armour. Heat builds while it keeps hitting (full in heat_fill s): heat_low to\n"
               "; heat_high x damage, up to heat_speed faster swings; it drains heat_wait s after her last hit, empty in heat_drain s.\n"
               "saw_damage = %g\nsaw_ap = %g\nheat_low = %g\nheat_high = %g\nheat_speed = %g\nswing_speed = %g\nroot_probe = %d\nroot_mode = %d\nheat_fill = %g\nheat_wait = %g\nheat_drain = %g\n"
               "; swing_swap 1: her own swing plays on her chainsaw. swing_constraint 1 keeps the swing states' constraints.\n"
               "swing_swap = %d\nswing_constraint = %d\nswing_legs = %d\n"
               "; The dodge (dodge 1): a slide in place of the dive, dodge_speed m/s for dodge_time s, iframes s in which hits do\n"
               "; nothing. A hit in them opens a counter window of counter_window s: a melee swing in it grabs the enemy in front.\n"
               "; game_slide 1: the game's own slide, started at dodge_speed m/s (0: her own stepped slide).\n"
               "; slide_boost: the game's slide value times this (its slide speed, likely). cancel_swing 1: a dodge cancels her running\n"
               "; swing (0: a swing just before it carries her further, as Yui likes). slide_hold: seconds her crouched speeds are\n"
               "; dodge_speed after a slide starts (0: off). slide_extra: m/s on top of the slide's own ~3, kept slide_push s from its start.\n"
               "; slide_speed: m/s of the game's slide on flat ground for her (the game's 3; 0 leaves it; slopes scale alike).\n"
               "; slide_time: how long the game's slide lasts, times its own.\n"
               "dodge = %d\ngame_slide = %d\nslide_boost = %g\ncancel_swing = %d\nslide_hold = %g\nslide_extra = %g\nslide_push = %g\nslide_speed = %g\nslide_time = %g\ndodge_speed = %g\ndodge_time = %g\niframes = %g\ncounter_window = %g\n"
               "; The grab: held at her left hand grab_time s; one tick of grab_damage as she catches it, nothing else; at the end one\n"
               "; of grab_kill_cap health or less dies (0: none).\n"
               "; grab_contact: metres; the first enemy this close during her slide is grabbed (0: off). grab_on_swing 1: a swing in the counter window grabs too.\n"
               "; toss 1: toss_after s into the hold she is lifted toss_lift m and plays the grenade throw; toss_release s later the held one\n"
               "; flies straight at her crosshair (toss_speed m/s, up to toss_range m) and lands with explosion toss_blast (0: none).\n"
               "; toss_collide: metres from her at which the thrown one collides with her again. toss_lift_late 1: she throws on the\n"
               "; ground and is lifted as it leaves her hand (0: lifted first, then the throw). toss_stow: the selection that stows her\n"
               "; weapon for the throw (4, the game's; one of her own grenades overrides it). toss_stow_slide 1: stowed as her slide starts\n"
               "; (back if it catches nothing). toss_switch: her weapon's stow and draw times, times this, for the toss.\n"
               "; step: metres she steps forward with each melee swing over step_time s (towards the nearest enemy within\n"
               "; step_reach m in front, stopping short of it). hitstop / hitstop_ps: seconds she and the one hit freeze on a\n"
               "; swing's first hit / a Power Strike's (0: off).\n"
               "; step_anim: the move_speed her state machine is told during the step, so her swing's walking clips move her legs (0: off).\n"
               "; step_input 1: the step also writes her move direction into her action record (+0xA7AC8, a test). input_watch 1: her\n"
               "; action record and velocity logged while she moves (to find how the game moves her and plays her walk).\n"
               "; step_events 1: the step sends her the game's own walk (or jog) event, and idle as it ends when she stood still.\n"
               "; step_curve 1: a swing started standing moves her by the clip's own step (taken out of the clip), times step_scale.\n"
               "; arc_start / arc_end: seconds into her swing (at her swing speed) her own hit volume runs, the arc of her clip; the\n"
               "; CQC-9's own hits (its wind-up) stay (arc_end 0: off). arc_grind: seconds her swing stops and grinds on the arc's\n"
               "; first hit (her hit volume running on; 0: off). sweep: metres around her in which a swing's first (and arc's first)\n"
               "; hit makes every enemy around her stumble (sweep_mode 1: the push of a Hellpod's landing, sweep m wide, the game's own\n"
               "; stagger; 0: a stun and her own push of sweep_push m for those of sweep_max_hp health or less; sweep 0: off).\n"
               "; (the arc's grind) arc_bite 1: her hit volume bites as the CQC-9's does (the game's own chew).\n"
               "; toss_from_hand 1: the toss flies along the crosshair's direction from her hand.\n"
               "step = %g\nstep_curve = %d\narc_start = %g\narc_end = %g\narc_grind = %g\nsweep = %g\nsweep_mode = %d\nsweep_push = %g\nsweep_max_hp = %g\narc_bite = %d\ntoss_from_hand = %d\nstep_scale = %g\nstep_speed = %g\nstep_input = %d\nstep_events = %d\ninput_watch = %d\nstep_anim = %g\nstep_time = %g\nstep_reach = %g\nhitstop = %g\nhitstop_ps = %g\ngrab_contact = %g\ngrab_on_swing = %d\ntoss = %d\ntoss_after = %g\ntoss_lift = %g\ntoss_release = %g\ntoss_speed = %g\ntoss_range = %g\ntoss_blast = %d\ntoss_collide = %g\ntoss_lift_late = %d\ntoss_stow = %d\ntoss_stow_slide = %d\ntoss_switch = %g\ngrab_reach = %g\ngrab_damage = %g\ngrab_time = %g\ngrab_kill_cap = %g\n"
               "; Power Strike: every ps_every-th swing's hits deal ps_mult x and stagger.\n"
               "ps_every = %g\nps_mult = %g\n"
               "; X, Chainsaw Extension Module: ready x_charge s after she spawns; on until she dies: melee x x_mult, x_taken less\n"
               "; damage taken (0.35: 35%% less).\n"
               "x_charge = %g\nx_mult = %g\nx_taken = %g\n"
               "; C, Boiling Burst: c_seconds s of melee damage and damage resistance ramping up to +c_ramp (0.8: +80%%); at\n"
               "; full heat in it calls 9 shells in front of her (c_shell: the 380mm barrage's), 3 rows of 3 rippling out: the first\n"
               "; c_row_first m ahead, then every c_row_step m, c_spread m apart, c_row_delay s between rows. They never hurt her.\n"
               "; c_cost: share of her health the shells cost her (0: none). c_heat_bonus: her saw heats this many times faster in it.\n"
               "c_cooldown = %g\nc_seconds = %g\nc_ramp = %g\nc_cost = %g\nc_heat_bonus = %g\nc_row_first = %g\nc_row_step = %g\nc_spread = %g\n"
               "c_row_delay = %g\nc_shell = %d\n"
               "; Emergency Defibrillation: a hit taking her under defib_below of her health heals her to defib_to instead, and for\n"
               "; defib_hold s she can't drop under that. Once a life.\n"
               "defib_below = %g\ndefib_to = %g\ndefib_hold = %g\n"
               "; Her body (Arknights rules): health and sprint times the Helldiver's.\n"
               "hp_mult = %g\nstamina_mult = %g\n"
               "; The options screen's key (120: F9; 0: none).\noptions_key = %d\n",
        VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label, (double)s_sawDamage, (double)s_sawAp, (double)s_heatLow, (double)s_heatHigh,
        (double)s_heatSpeed, (double)s_swingSpeed, s_rootProbe, s_rootMode, (double)s_heatFill, (double)s_heatWait, (double)s_heatDrain, s_swingSwap, s_swingConstraint, s_swingLegs, s_dodge, s_gameSlide, (double)s_slideBoost, s_cancelSwing, (double)s_slideHold, (double)s_slideExtra, (double)s_slidePush, (double)s_slideSpeed, (double)s_slideTime, (double)s_dodgeSpeed,
        (double)s_dodgeTime, (double)s_iframes, (double)s_counter, (double)s_step, s_stepCurve, (double)s_arcStart, (double)s_arcEnd, (double)s_arcGrind, (double)s_sweep, s_sweepMode, (double)s_sweepPush, (double)s_sweepMaxHp, s_arcBite, s_tossFromHand, (double)s_stepScale, (double)s_stepSpeed, s_stepInput, s_stepEvents, s_inputWatch, (double)s_stepAnim, (double)s_stepTime, (double)s_stepReach, (double)s_hitstop, (double)s_hitstopPs, (double)s_grabContact, s_grabOnSwing, s_toss, (double)s_tossAfter, (double)s_tossLift, (double)s_tossRelease, (double)s_tossSpeed, (double)s_tossRange, s_tossBlast, (double)s_tossCollide, s_tossLiftLate, s_tossStow, s_tossStowSlide, (double)s_tossSwitch, (double)s_grabReach, (double)s_grabDamage, (double)s_grabTime, (double)s_grabKillCap,
        (double)s_psEvery, (double)s_psMult, (double)s_xCharge, (double)s_xMult, (double)s_xTaken, (double)s_cCd, (double)s_cSeconds, (double)s_cRamp,
        (double)s_cCost, (double)s_cHeatBonus, (double)s_cRowFirst, (double)s_cRowStep, (double)s_cSpread, (double)s_cRowDelay, s_cShell, (double)s_defibBelow, (double)s_defibTo, (double)s_defibHold,
        (double)s_hpMult, (double)s_staminaMult, s_optionsKey);
}

/* ---- state ---------------------------------------------------------------------------------------------------- */
static uint64_t g_sawEntity;                  /* the CQC-9 (her chainsaw is the one Z spawned: g_saw) */
static atomic_int g_sawHeld;                  /* it is in her hands */
static double g_heat, g_lastSawHit = -100;    /* heat 0 .. 1 */
static atomic_int g_heatPct;                  /* for the hit thread: heat x 1000 */
static atomic_uint g_unit;                    /* her Helldiver's scene unit (the trigger hook's) */
static double g_xReadyAt;                     /* X charges from each spawn */
static int g_xOn;
static double g_cLeft, g_cStart, g_cUntil;
static int g_cBlasted = 1;
static atomic_int g_cRampPct;                 /* C's ramp now x 1000 (for the hit thread) */
static int g_defibUsed;
static double g_defibUntil;
static atomic_int g_defibFloor;               /* her health floor while Defibrillation holds (0: none) */
static atomic_int g_defibPending;             /* the heal to give on the game thread */
static int32_t g_maxHp;
static unsigned g_swings, g_psSwings, g_psHits, g_sawHits, g_dodges, g_perfect, g_grabs, g_grabKills, g_defibs, g_cCasts, g_xCasts;
static atomic_int g_psOn;                     /* the swing now is a Power Strike */
static atomic_int g_hsSwingHit = 1, g_hsPs;
static atomic_uint g_sawHitTick;   /* 0.1.30: the swing's first hit taken for the hit stop; that hit a Power Strike's */
static atomic_uint g_hsTarget;
static atomic_uint g_psTargets[8];            /* staggered this Power Strike */

static int Me(float p[3], float fwd[2])
{
    float aim[3];
    if (!PlayerPose(p, aim)) return 0;
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (fwd) { if (h > 0.01f) { fwd[0] = aim[0] / h; fwd[1] = aim[1] / h; } else { fwd[0] = 1; fwd[1] = 0; } }
    return 1;
}
static int32_t MaxHealth(void)
{
    if (g_maxHp > 0) return g_maxHp;
    HfField f = HF_FIELD(Health, health);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    if (hf->get_live(self, AVATAR, &f, &v) && v.now.number >= 1 && v.now.number < 1000000) return (int32_t)v.now.number;
    return 0;
}

/* ---- the event trigger (the Dodge Probe's): her swings and the dive ---------------------------------------------- */
#define EV_DODGE 0xDA2AA4D7u
#define EV_MELEE_GENERIC 0x1B0C7B25u
#define EV_SLIDE 0x3064EDCCu
#define EV_SLIDE_EXIT 0xB3AB4072u
#define EV_STAND 0xF2F926ABu
#define EV_IDLE 0xFF6F5373u
#define EV_WALK 0xF8B62730u
#define EV_JOG 0x6337D460u
#define EV_SAW_A1 0x3BEEDD43u
#define EV_SAW_A2 0xA8A77297u
typedef uint64_t (*Fn4)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static Fn4 s_trigger;
static atomic_uint g_swingEvents;             /* melee_generic on her, counted by the hook */
/* 0.1.19: every event sent to her, the distinct ones logged (to find the grenade throw's own sequence) */
static atomic_uint g_evN, g_evRing[64];
static double g_tossFarAt, g_tossDoneAt;
static atomic_int g_tossFallSeen;
static int g_tossStowed, g_tossOldSel, g_learnedSel;
/* 1 when g_learnedSel holds the game's stow (see SelWatchFrame) */
static double g_tossBackAt;

static int g_tossLifted;
static double g_evWatchUntil;
static void EventWatch(double s) { g_evWatchUntil = g_now + s; }
static int g_watchOurs, g_learnedHave;
static int ThrowEvent(uint32_t ev)
{
    return ev == 0x8932E7A7u || ev == 0x2E7EF1C2u || ev == 0xF9EABBE1u || ev == 0x845FF9DAu || ev == 0x2FD99085u || ev == 0x3C133D03u ||
           ev == 0x99C13207u || ev == 0x23CA2DA3u || ev == 0xE93D7DB2u || ev == 0xF8F0A272u;
}
static void EventLogFrame(void)
{
    static unsigned seen, logged;
    static uint32_t known[160];
    unsigned n = atomic_load(&g_evN);
    if (n - seen > 64) seen = n - 64;
    for (; seen != n; seen++)
    {
        uint32_t ev = atomic_load(&g_evRing[seen % 64]);
        static unsigned toldW;
        if (ThrowEvent(ev) && g_now >= g_evWatchUntil) { g_evWatchUntil = g_now + 3; g_watchOurs = 0; }   /* a grenade of hers: watch its order */
        if (ev == 0x7ACD1186u && g_tossLifted && !atomic_load(&g_tossFallSeen)) atomic_store(&g_tossFallSeen, 1);   /* fall */
        static double winAt;
        if (g_evWatchUntil != winAt) { winAt = g_evWatchUntil; toldW = 0; Log("her animation events: a throw (weapon in hand: %s)", atomic_load(&g_sawHeld) ? "her chainsaw" : "another"); }
        if (g_now < g_evWatchUntil && toldW < 40) { toldW++; Log("her animation event %08X%s", ev, ThrowEvent(ev) ? " (a throw's)" : ""); }
        int had = 0;
        for (unsigned i = 0; i < logged && i < 160; i++) if (known[i] == ev) { had = 1; break; }
        if (had || logged >= 160) continue;
        known[logged++] = ev;
        Log("her animation event %08X (new; %u so far)", ev, logged);
    }
}
static int SlideRecs(float mv[8], float sl[7]);
static uint64_t TriggerDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t unit = atomic_load(&g_unit);
    if (unit && (uint32_t)a == unit && (uint32_t)b == EV_MELEE_GENERIC) atomic_fetch_add(&g_swingEvents, 1);
    /* 0.1.36: her swing starting: legs free only if she is moving (before the event reaches her machine) */
    if (unit && (uint32_t)a == unit && g_swOn && ((uint32_t)b == EV_SAW_A1 || (uint32_t)b == EV_SAW_A2 || (uint32_t)b == 0x46A591EBu || (uint32_t)b == EV_MELEE_GENERIC))
    {
        float mv[8], sl[7];
        int moving = SlideRecs(mv, sl) && mv[0] * mv[0] + mv[1] * mv[1] > 0.8f * 0.8f;
        atomic_store(&g_legMoving, moving);
        SwLegs(atomic_load(&g_lists), s_swingLegs && moving);
    }
    if (unit && (uint32_t)a == unit) { unsigned n = atomic_fetch_add(&g_evN, 1); atomic_store(&g_evRing[n % 64], (uint32_t)b); }
    return s_trigger(a, b, c, d);
}
static void HookTrigger(void)
{
    static int done;
    static double next;
    if (done || g_now < next) return;
    next = g_now + 2;
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs);
    uintptr_t g = Pointer(game + 0x3326308), unitApi = g ? Pointer(g + 0x18) : 0, t = unitApi ? Pointer(unitApi + 0x370) : 0;
    if (!t || t < x || t >= x + xs) return;
    done = 1;
    if (hf->hook(self, t, (void*)TriggerDetour, (void**)&s_trigger)) Log("her swings can't be counted (the event trigger could not be hooked): no Power Strike, no counter");
}
typedef void (*AnimEventFn)(void* mgr, uint32_t entity, uint32_t event, uint8_t flag, uint32_t one);
static void SendAnim(uint32_t entity, uint32_t event)
{
    static AnimEventFn anim;
    if (!anim && hf->code_matches(game + 0x808810, "48 89 5C 24 18 56 57 41 57 48 83 EC 20 3B 15")) anim = (AnimEventFn)(game + 0x808810);
    void* mgr = (void*)Pointer(game + 0x3326DE8);
    if (anim && mgr && entity) anim(mgr, entity, event, 0, 1);
}

/* ---- the dodge: the dive replaced by a slide, with i-frames (Dodge Probe 0.3.2 mode 3) ---------------------------- */
static atomic_ullong g_iframesUntilMs, g_counterUntilMs;
static atomic_int g_slideGrabAsk;
static atomic_uint g_dodgeAsk, g_perfectHits;
typedef uint64_t (*DiveFn)(uint32_t* ctx, uint64_t b, uint64_t c, uint64_t d);
static DiveFn s_dive;
/* 0.1.6: the game's own slide (Yui: "see how the game does the slide"). The Helldiver's action dispatcher
 * (game.dll+0x1097EE0) starts a slide with SlideStart (0xA722E0) on the action context at +0xD58 of the object whose
 * +0xB84 is the dive's (DiveStart, 0xA50890); CanSlide (0xA71200) and IsSliding (0xA710C0) take the same context, its
 * entity at +0xC. SlideStart takes its direction and speed from her velocity in the movement records
 * ([game+0x3326558]: the entity map at +0x48A0, 0x84-byte records at +0x48C8, the velocity first): that is why the
 * game's slide goes as far as she was going fast. So her velocity there is set first, dodge_speed m/s the way she
 * moves, and the game slides her: its own animation, collision, slopes and end. */
typedef uint64_t (*SlideFn)(void* ctx, uint64_t b);
typedef uint8_t (*SlideAskFn)(void* ctx);
static SlideFn s_slideStart;
static SlideAskFn s_canSlide, s_isSliding;
static atomic_uint g_gameSlides, g_gameRefused;
static atomic_int g_slideV0 = -1, g_slideRaise, g_slidePushAsk;
static void MoveDir(float out[2]);
static int InManager(uintptr_t mgr, uint32_t entity, uint32_t* index);
/* 0.1.13: every slide of hers watched (the dodge's and the game's own, from a run: Yui: those are faster): her movement
 * record (SlideStart reads its first 3 floats as her velocity, +0x14..0x1C another vector) and her slide record
 * ([game+0x3326558]+0x48C0, 0x1C bytes: the direction, its speed, 3 more) at the start and every 0.1 s, beside her
 * measured speed: which of them carries the slide's speed. */
static SlideFn o_slideStart;
static atomic_int g_watchAsk;
/* 0.1.16: where the slide's speed is. SlideUpdate (0xA71390) moves her along the slide record's direction at a speed
 * from her Avatar settings (the record 0x508DB0 gives for her action object, [game+0x3326D20] +0x110, its entity map at
 * +0xF8): +0xD4 on flat ground, +0xDC / +0xE4 on a full slope up / down, blended by the slope; and ends it after +0xD0 s
 * (+0xD8 / +0xE0 on slopes). 0.1.14's push on the slide record was overwritten each frame. slide_speed m/s is now her
 * flat slide speed (the slopes scaled alike), slide_time scales how long it lasts; the game's values come back as the
 * kit stops. */
typedef void* (*AvDataFn)(void*);
static uintptr_t g_slideData;
static float g_slideOrig[6], g_slideSet[6];
static int g_slideState;   /* 0 unread, 1 read and sane, -1 not sane (left alone) */
static atomic_int g_slideTold;
static uintptr_t SlideData(uint32_t me)
{
    uintptr_t mgr = Pointer(game + 0x3326D20), obj;
    uint32_t idx = 0;
    if (!mgr || !InManager(mgr + 0xE0, me, &idx) || !(obj = Pointer(mgr + 0x110 + 8ull * idx))) return 0;
    return (uintptr_t)((AvDataFn)(game + 0x508DB0))((void*)obj);
}
static void SlideTune(uint32_t me)
{
    if (g_slideState < 0) return;
    uintptr_t p = SlideData(me);
    if (!p) return;
    if (!g_slideState || p != g_slideData)
    {
        float v[6];
        if (!ReadAt(p + 0xD0, v, sizeof v)) return;
        int sane = 1;
        for (int i = 0; i < 6; i++)
            if (!isfinite(v[i]) || (i % 2 == 0 ? (v[i] < 0.05f || v[i] > 5) : (v[i] < 0.3f || v[i] > 30))) sane = 0;
        if (g_slideState == 1 && p != g_slideData) hf->write(g_slideData + 0xD0, g_slideOrig, sizeof g_slideOrig);
        g_slideData = p;
        memcpy(g_slideOrig, v, sizeof v);
        g_slideState = sane ? 1 : -1;
        atomic_store(&g_slideTold, sane ? 1 : 2);
        if (!sane) return;
    }
    float w[6];
    for (int i = 0; i < 6; i++)
        w[i] = i % 2 == 0 ? g_slideOrig[i] * s_slideTime : (s_slideSpeed > 0 ? g_slideOrig[i] * s_slideSpeed / g_slideOrig[1] : g_slideOrig[i]);
    if (memcmp(w, g_slideSet, sizeof w)) { hf->write(p + 0xD0, w, sizeof w); memcpy(g_slideSet, w, sizeof w); }
}
static void SlideUntune(void)
{
    if (g_slideState == 1 && g_slideData) hf->write(g_slideData + 0xD0, g_slideOrig, sizeof g_slideOrig);
    memset(g_slideSet, 0, sizeof g_slideSet);
    g_slideState = 0;
    g_slideData = 0;
}
static uint64_t SlideStartDetour(void* ctx, uint64_t b)
{
    uint32_t who0 = 0, me0 = atomic_load(&g_avatar);
    if (me0 && kb_kit_on && ReadAt((uintptr_t)ctx + 0xC, &who0, 4) && who0 == me0) SlideTune(me0);
    uint64_t r = o_slideStart(ctx, b);
    uint32_t who = 0, me = atomic_load(&g_avatar);
    if (me && ReadAt((uintptr_t)ctx + 0xC, &who, 4) && who == me) { atomic_store(&g_watchAsk, 1); atomic_store(&g_slidePushAsk, 1); }
    return r;
}
static int g_watchN;
static double g_watchAt;
static float g_watchLast[3];
static int SlideRecs(float mv[8], float sl[7])
{
    uintptr_t mgr = Pointer(game + 0x3326558), a = mgr ? Pointer(mgr + 0x48C8) : 0, b = mgr ? Pointer(mgr + 0x48C0) : 0;
    uint32_t idx = 0, me = atomic_load(&g_avatar);
    if (!a || !b || !InManager(mgr + 0x4888, me, &idx)) return 0;
    return ReadAt(a + 0x84ull * idx, mv, 32) && ReadAt(b + 0x1Cull * idx, sl, 28);
}
static void WatchFrame(void)
{
    static unsigned told;
    float mv[8], sl[7], at[3];
    if (atomic_exchange(&g_watchAsk, 0) && told < 20)
    {
        g_watchN = 1;
        g_watchAt = g_now;
        PlayerPose(g_watchLast, NULL);
        if (SlideRecs(mv, sl))
            Log("slide watch: start; movement %.2f %.2f %.2f | %.2f %.2f | %.2f %.2f %.2f; slide %.2f %.2f %.2f speed %.2f | %.2f %.2f %.2f", mv[0], mv[1], mv[2],
                mv[3], mv[4], mv[5], mv[6], mv[7], sl[0], sl[1], sl[2], sl[3], sl[4], sl[5], sl[6]);
        told++;
        return;
    }
    if (!g_watchN || g_now - g_watchAt < 0.1) return;
    float sp = 0;
    if (PlayerPose(at, NULL)) { float dx = at[0] - g_watchLast[0], dy = at[1] - g_watchLast[1]; sp = sqrtf(dx * dx + dy * dy) / (float)(g_now - g_watchAt); memcpy(g_watchLast, at, sizeof at); }
    g_watchAt = g_now;
    if (SlideRecs(mv, sl))
        Log("slide watch +%.1f: her speed %.2f m/s; movement %.2f %.2f %.2f | %.2f %.2f %.2f; slide speed %.2f | %.2f %.2f %.2f", g_watchN * 0.1, (double)sp,
            mv[0], mv[1], mv[2], mv[5], mv[6], mv[7], sl[3], sl[4], sl[5], sl[6]);
    if (++g_watchN > 9) g_watchN = 0;
}
static int GameSlide(uint32_t* diveCtx, uint32_t me)
{
    if (!s_gameSlide || !s_slideStart || !s_canSlide || !s_isSliding) return 0;
    uint8_t* ctx = (uint8_t*)diveCtx - 0xB84 + 0xD58;
    uint32_t who = 0, idx = 0;
    if (!ReadAt((uintptr_t)ctx + 0xC, &who, 4) || who != me) return 0;
    uintptr_t mgr = Pointer(game + 0x3326558), recs = mgr ? Pointer(mgr + 0x48C8) : 0;
    float dir[2];
    MoveDir(dir);
    if (recs && InManager(mgr + 0x4888, me, &idx))
    {
        float v[3] = {dir[0] * s_dodgeSpeed, dir[1] * s_dodgeSpeed, 0};
        hf->write(recs + 0x84ull * idx, v, sizeof v);
    }
    if (!s_canSlide(ctx)) { atomic_fetch_add(&g_gameRefused, 1); return 0; }
    s_slideStart(ctx, 0);
    if (!s_isSliding(ctx)) { atomic_fetch_add(&g_gameRefused, 1); return 0; }
    /* 0.1.8: the speed she started at did not change the slide (0.1.7 at 15 m/s went as far as 0.1.6 at 10). SlideStart
     * also sets a value of her own from the Avatar's data (+0x70), through 0x720210 into 20-byte records at +0x40 of
     * [game+0x3326540] (its entity map at +0x20), at +4: what the slide moves her by, likely. It is read, logged and
     * multiplied by slide_boost. */
    uintptr_t sm = Pointer(game + 0x3326540), srec = sm ? Pointer(sm + 0x40) : 0;
    uint32_t si = 0;
    if (srec && InManager(sm + 0x8, me, &si))
    {
        float v0 = 0;
        if (ReadAt(srec + 20ull * si + 4, &v0, 4) && isfinite(v0))
        {
            float v1 = v0 * s_slideBoost;
            hf->write(srec + 20ull * si + 4, &v1, 4);
            atomic_store(&g_slideV0, (int)(v0 * 1000));
        }
    }
    atomic_store(&g_slideRaise, 1);   /* 0.1.12: the crouch speeds raised for the slide (on the game thread) */
    atomic_fetch_add(&g_gameSlides, 1);
    return 1;
}
/* 0.1.9 (Yui: a swing just before the dodge took her further): her running ability (the swing, its lunge) is
 * interrupted as the dodge starts, the game's own way (0x7CB610 on the ability manager [game+0x3326640], entity, 2, 1:
 * as a hit reaction interrupts an enemy's) */
typedef void (*InterruptFn)(void* mgr, uint32_t entity, uint32_t why, uint32_t force);
static InterruptFn s_interrupt;
static atomic_uint g_interrupted;
static void CancelSwing(uint32_t me)
{
    uintptr_t mgr = Pointer(game + 0x3326640), recs;
    uint32_t idx = 0;
    uint8_t active = 0;
    if (!s_interrupt || !mgr || !InManager(mgr, me, &idx) || !(recs = Pointer(mgr + 0x38))) return;
    if (!ReadAt(recs + 0xE0ull * idx + 0x10, &active, 1) || !active) return;
    s_interrupt((void*)mgr, me, 2, 1);
    atomic_fetch_add(&g_interrupted, 1);
}
static uint64_t DiveDetour(uint32_t* ctx, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t me = atomic_load(&g_avatar);
    if (s_dodge && kb_kit_on && me && ctx && *ctx == me)
    {
        unsigned long long now = GetTickCount64();
        if (s_cancelSwing) CancelSwing(me);
        atomic_store(&g_iframesUntilMs, now + (unsigned long long)(s_iframes * 1000));
        int game = GameSlide(ctx, me);
        if (!game) atomic_fetch_add(&g_dodgeAsk, 1);   /* the game would not: her own stepped slide */
        atomic_store(&g_slideGrabAsk, game ? 1 : 2);
        return 0;
    }
    return s_dive(ctx, b, c, d);
}
static int HitTaken(const uint8_t* h, void* result, unsigned long long now)
{
    uint32_t dealer = Word(h + 0x80), owner = Word(h + 0x100), me = atomic_load(&g_avatar);
    if (me && (dealer == me || owner == me)) return 0;   /* her own bleeding is no attack */
    if (now < atomic_load(&g_iframesUntilMs))
    {
        memset(result, 0, RESULT_SIZE);
        atomic_fetch_add(&g_perfectHits, 1);
        atomic_store(&g_counterUntilMs, now + (unsigned long long)(s_counter * 1000));
        return 1;
    }
    return 0;
}
static double g_stepUntil, g_stepStart, g_slideExitAt, g_standAt, g_sampleAt;
static float g_samples[8], g_sampleLast[3];
static int g_sampleN, g_sampleOk, g_sampleSwing;
static float g_stepFrom[3], g_stepGone;
static int g_stepOk;
static float g_stepDir[2];
static float g_hist[8][3];
static double g_histAt[8];
static int g_histN;
static void History(void)
{
    float me[3];
    if (!PlayerPose(me, NULL)) return;
    memmove(&g_hist[1], &g_hist[0], sizeof g_hist[0] * 7);
    memmove(&g_histAt[1], &g_histAt[0], sizeof g_histAt[0] * 7);
    memcpy(g_hist[0], me, sizeof me);
    g_histAt[0] = g_now;
    if (g_histN < 8) g_histN++;
}
static void MoveDir(float out[2])
{
    float me[3], fwd[2];
    out[0] = out[1] = 0;
    if (!Me(me, fwd)) return;
    for (int i = 0; i < g_histN; i++)
    {
        double age = g_now - g_histAt[i];
        if (age < 0.1 || age > 0.5) continue;
        float d[2] = {me[0] - g_hist[i][0], me[1] - g_hist[i][1]};
        float n = sqrtf(d[0] * d[0] + d[1] * d[1]);
        if (n / (float)age >= 1.5f) { out[0] = d[0] / n; out[1] = d[1] / n; return; }
    }
    out[0] = fwd[0];
    out[1] = fwd[1];
}
/* 0.1.12: every game slide ran at about 3.0 m/s and then slowed (0.1.11's log; the value 0.1.11 set read 1.0 each time:
 * a direction, not her speed). Her crouched speeds cap it, likely (sliding is crouched movement; the swing's lunge got
 * past the cap). For slide_hold s from each game slide the Avatar's crouched speeds are dodge_speed, then put back. */
static double g_raisedUntil;
static void CrouchSpeeds(int on)
{
    static const HfField kF[4] = {HF_FIELD(Avatar, crouch_walk), HF_FIELD(Avatar, crouch_jog), HF_FIELD(Avatar, crouch_sprint), HF_FIELD(Avatar, crouch_aim)};
    static int told;
    if (!told++)
    {
        HfLiveValue v[4];
        memset(v, 0, sizeof v);
        for (int i = 0; i < 4; i++) hf->get_live(self, AVATAR, &kF[i], &v[i]);
        Log("the slide: her crouched speeds (walk, jog, sprint, aiming) %.2f %.2f %.2f %.2f m/s; %.1f while she slides", v[0].now.number, v[1].now.number,
            v[2].now.number, v[3].now.number, (double)s_dodgeSpeed);
    }
    HfValue x = HF_F32(s_dodgeSpeed);
    for (int i = 0; i < 4; i++) hf->set_live(self, AVATAR, &kF[i], on ? &x : NULL, HF_LIVE_SHARED);
}
/* 0.1.14: what 0.1.13's watch showed. SlideStart puts her speed over 3 m/s into the slide record (+0xC: 6.1 m/s gave 3.1,
 * 3.8 gave 0.8); the slide spends it in the first frames (it reads 0 by 0.1 s), then runs at ~3 m/s until she stands.
 * A run's or a lunge's speed is that first push. So the push is kept: slide_extra m/s written there every frame for
 * slide_push s of each slide of hers. */
static double g_pushUntil;
static unsigned g_pushFrames;
static void SlidePushFrame(void)
{
    if (!g_pushUntil) return;
    if (g_now >= g_pushUntil || !g_alive) { g_pushUntil = 0; return; }
    uintptr_t mgr = Pointer(game + 0x3326558), b = mgr ? Pointer(mgr + 0x48C0) : 0;
    uint32_t idx = 0, me = atomic_load(&g_avatar);
    if (!b || !InManager(mgr + 0x4888, me, &idx)) return;
    float cur = 0;
    if (ReadAt(b + 0x1Cull * idx + 0xC, &cur, 4) && cur < s_slideExtra) { hf->write(b + 0x1Cull * idx + 0xC, &s_slideExtra, 4); g_pushFrames++; }
}
static void SlideSpeedFrame(void)
{
    int st = atomic_exchange(&g_slideTold, 0);
    static unsigned toldS;
    if (st && toldS++ < 6)
    {
        const float* o = g_slideOrig;
        if (st == 1)
            Log("the slide: the game's own, flat %.2f m/s for %.2f s (on slopes %.2f m/s for %.2f s and %.2f m/s for %.2f s); hers %.2f m/s, time x%.2f",
                o[1], o[0], o[3], o[2], o[5], o[4], (double)(s_slideSpeed > 0 ? s_slideSpeed : o[1]), (double)s_slideTime);
        else
            Log("the slide: her Avatar's slide values do not read as speeds and times (%.2f %.2f %.2f %.2f %.2f %.2f): left alone", o[0], o[1], o[2], o[3], o[4], o[5]);
    }
    if (atomic_exchange(&g_slidePushAsk, 0) && s_slideExtra > 0) { g_pushUntil = g_now + s_slidePush; g_pushFrames = 0; }
    SlidePushFrame();
    if (atomic_exchange(&g_slideRaise, 0) && s_slideHold > 0)
    {
        if (!g_raisedUntil) CrouchSpeeds(1);
        g_raisedUntil = g_now + s_slideHold;
    }
    if (g_raisedUntil && (g_now >= g_raisedUntil || !g_alive || !g_inMission)) { CrouchSpeeds(0); g_raisedUntil = 0; }
}
static void DodgeFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    static unsigned seenAsk, seenPerfect;
    unsigned ask = atomic_load(&g_dodgeAsk);
    if (ask != seenAsk)
    {
        seenAsk = ask;
        g_dodges++;
        MoveDir(g_stepDir);
        g_stepUntil = g_now + s_dodgeTime;
        g_stepStart = g_now;
        SendAnim(me, EV_SLIDE);
        g_slideExitAt = g_now + s_dodgeTime + 0.1;
        /* 0.1.5: the slide moves her itself, a step each frame along a set path (dodge_speed m/s for dodge_time s from
         * where she stands). The game's controller overrides a velocity set on her (0.1.2 went as far as her speed
         * before; 0.1.4, velocity pulled along the path, ended "blocked" on open ground), and 0.1.3's placing had no
         * collision and no ground (into a fabricator, flat on slopes). Each step now looks ahead first (knee and chest
         * height; walls, structures and enemies stop it) and finds the ground under where it lands (up a step of
         * 0.6 m, down 1.5 m). */
        g_stepOk = PlayerPose(g_stepFrom, NULL);
        g_stepGone = 0;
    }
    if (g_now < g_stepUntil && me && g_stepOk && g_setPosition && QueryIdle())
    {
        float at[3];
        uint32_t mu = atomic_load(&g_unit);
        float want = fminf(s_dodgeSpeed * s_dodgeTime, (float)(g_now - g_stepStart) * s_dodgeSpeed), step = want - g_stepGone;
        if (step > 0.001f && PlayerPose(at, NULL))
        {
            float dir[3] = {g_stepDir[0], g_stepDir[1], 0}, clear = 1e9f;
            for (int k = 0; k < 2; k++)
            {
                float from[3] = {at[0], at[1], at[2] + (k ? 1.2f : 0.6f)};
                float d = RayWith(mu, from, dir, step + 0.45f, 0, 0x80000009u, NULL);
                if (d >= 0 && d < clear) clear = d;
            }
            if (clear <= step + 0.45f)
            {
                g_stepUntil = g_now;
                static unsigned told;
                if (told++ < 8) Log("the slide: stopped by something %.1f m ahead after %.1f m", (double)clear, (double)g_stepGone);
            }
            else
            {
                float nx = at[0] + dir[0] * step, ny = at[1] + dir[1] * step, nz = at[2];
                float top[3] = {nx, ny, at[2] + 0.6f}, down[3] = {0, 0, -1};
                float g = RayWith(mu, top, down, 2.1f, 0, 0x80000009u, NULL);
                if (g >= 0 && g <= 2.1f) nz = top[2] - g;   /* the ground there (none in reach: a drop; she keeps her height and falls after) */
                float p[3] = {nx, ny, nz};
                g_setPosition(NULL, me, p);
                if (g_setVelocity) { float v[3] = {dir[0] * s_dodgeSpeed, dir[1] * s_dodgeSpeed, 0}; g_setVelocity(NULL, me, v); }
                g_stepGone = want;
            }
        }
    }
    if (g_slideExitAt && g_now >= g_slideExitAt) { g_slideExitAt = 0; g_standAt = g_now + 0.05; SendAnim(me, EV_SLIDE_EXIT); }
    if (g_standAt && g_now >= g_standAt)
    {
        g_standAt = 0;
        float v = 0;
        if (g_histN >= 2 && g_histAt[0] > g_histAt[1]) v = sqrtf(Dist2(g_hist[0], g_hist[1])) / (float)(g_histAt[0] - g_histAt[1]);
        SendAnim(me, EV_STAND);
        SendAnim(me, v > 1.0f ? EV_WALK : EV_IDLE);
        if (v > 1.0f) SendAnim(me, EV_JOG);
    }
    {
        static unsigned seenGame, seenRefused;
        unsigned gs = atomic_load(&g_gameSlides), gr = atomic_load(&g_gameRefused);
        static unsigned toldG, toldR;
        if (gs != seenGame)
        {
            g_dodges += gs - seenGame;
            /* 0.1.10: her speed through the slide, and whether a swing was running at its start (Yui wants every slide
             * like the one after a swing) */
            uintptr_t am = Pointer(game + 0x3326640), ar;
            uint32_t ai = 0;
            uint8_t act = 0;
            g_sampleSwing = am && InManager(am, me, &ai) && (ar = Pointer(am + 0x38)) && ReadAt(ar + 0xE0ull * ai + 0x10, &act, 1) && act;
            g_sampleN = 0;
            g_sampleAt = g_now;
            g_sampleOk = PlayerPose(g_sampleLast, NULL);
            int v0 = atomic_load(&g_slideV0);
            if (toldG++ < 16) Log("the slide: the game's own; +%.1f m/s kept for %.2f s", (double)s_slideExtra, (double)s_slidePush); (void)v0;
            seenGame = gs;
        }
        static unsigned seenInt;
        unsigned ni = atomic_load(&g_interrupted);
        if (ni != seenInt) { static unsigned toldI; if (toldI++ < 12) Log("the dodge: her running swing interrupted (%u so far)", ni); seenInt = ni; }
        if (gr != seenRefused) { if (toldR++ < 30) Log("the slide: the game would not slide her now (%u so far): her own stepped slide", gr); seenRefused = gr; }
    }
    if (g_sampleOk && g_now - g_sampleAt >= 0.1)
    {
        float at[3];
        if (PlayerPose(at, NULL) && g_sampleN < 8)
        {
            float dx = at[0] - g_sampleLast[0], dy = at[1] - g_sampleLast[1];
            g_samples[g_sampleN++] = sqrtf(dx * dx + dy * dy) / (float)(g_now - g_sampleAt);
            memcpy(g_sampleLast, at, sizeof at);
            g_sampleAt = g_now;
        }
        if (g_sampleN >= 8 || !PlayerPose(at, NULL))
        {
            static unsigned told;
            if (told++ < 24)
                Log("the slide's speed every 0.1 s (m/s)%s: %.1f %.1f %.1f %.1f %.1f %.1f %.1f %.1f", g_sampleSwing ? ", a swing running at its start" : "",
                    (double)g_samples[0], (double)g_samples[1], (double)g_samples[2], (double)g_samples[3], (double)g_samples[4], (double)g_samples[5],
                    (double)g_samples[6], (double)g_samples[7]);
            g_sampleOk = 0;
        }
    }
    unsigned perfect = atomic_load(&g_perfectHits);
    if (perfect != seenPerfect)
    {
        static unsigned told;
        g_perfect++;
        if (told++ < 12) Log("perfect dodge: %u hit(s) dodged; the counter window is open %.1f s", perfect - seenPerfect, (double)s_counter);
        seenPerfect = perfect;
    }
}

/* ---- the grab (Grab Probe 0.1.0's way: placed at her left hand and frozen, a hit volume of hers on) ---------------- */
typedef uint32_t (*NodeFn)(uint32_t unit, uint32_t name);
static NodeFn s_node;
static HfFn_UnitHasNode s_hasNode;
static uint32_t Murmur32(const char* str)
{
    const uint64_t m = UINT64_C(0xC6A4A7935BD1E995);
    size_t len = strlen(str), whole = len / 8 * 8;
    uint64_t h = (uint64_t)len * m;
    for (size_t i = 0; i < whole; i += 8)
    {
        uint64_t k;
        memcpy(&k, str + i, 8);
        k *= m; k ^= k >> 47; k *= m;
        h ^= k; h *= m;
    }
    if (whole != len) { uint64_t t = 0; memcpy(&t, str + whole, len - whole); h ^= t; h *= m; }
    h ^= h >> 47; h *= m; h ^= h >> 47;
    return (uint32_t)(h >> 32);
}
static int Hand(float out[3], int right)
{
    static uint32_t unit[2];
    static int32_t node[2] = {-1, -1};
    uint32_t u = atomic_load(&g_unit);
    right = right ? 1 : 0;
    if (!u || !s_node || !s_hasNode) return 0;
    if (u != unit[right]) { uint32_t h = Murmur32(right ? "attach_hand_r" : "attach_hand_l"); unit[right] = u; node[right] = s_hasNode(u, h) ? (int32_t)s_node(u, h) : -1; }
    return node[right] >= 0 && UnitNode(u, (uint32_t)node[right], out);
}
typedef uint64_t (*AsmUpdateFn)(void* machine, float dt, void* job);
typedef uint64_t (*AsmAfterFn)(void* machine, float dt);
typedef void* (*UnitPtrFn)(uint32_t id);
typedef void (*AbilityUpdateFn)(void* mgr, float dt);
static AsmUpdateFn o_asmUpdate;
static AsmAfterFn o_asmAfter;
static AbilityUpdateFn o_abilityUpdate;
static UnitPtrFn g_unitPtr;
static int g_animReady, g_abilityReady;
static void* _Atomic g_frozenAsm;
static atomic_uint g_frozenEnt, g_frozenPrev;
/* 0.1.30 (Yui: hit stop): up to 4 machines held still until a tick (her and the one hit), and their abilities */
#define HS_N 4
static void* _Atomic g_hsAsm[HS_N];
static atomic_uint g_hsEnt[HS_N];
static atomic_ullong g_hsUntil[HS_N];
static int HitStopped(void* m)
{
    unsigned long long now = GetTickCount64();
    for (int i = 0; i < HS_N; i++)
        if (m == atomic_load_explicit(&g_hsAsm[i], memory_order_relaxed) && now < atomic_load_explicit(&g_hsUntil[i], memory_order_relaxed)) return 1;
    return 0;
}
/* 0.1.31 (Yui: she slides; the game has walking cycles: don't lock the legs): during her step her machine is told
 * move_speed = step_anim right before it updates, so her swing states blend in their walking clips (the game's own
 * legs; her clip is only in the standing slot) */
typedef void (*SetVarFn)(uint32_t unit, int32_t index, float value);
static SetVarFn g_setVar;
static void* _Atomic g_herAsm;
static atomic_uint g_herUnit;
static atomic_int g_moveVar = -1;
static _Atomic float g_stepAnimNow;
static uint64_t DAsmUpdate(void* m, float dt, void* job)
{
    if (m && m == atomic_load_explicit(&g_herAsm, memory_order_relaxed) && g_setVar)
    {
        float v = atomic_load_explicit(&g_stepAnimNow, memory_order_relaxed);
        int idx = atomic_load_explicit(&g_moveVar, memory_order_relaxed);
        if (v > 0 && idx >= 0) g_setVar(atomic_load_explicit(&g_herUnit, memory_order_relaxed), idx, v);
    }
    if (m && (m == atomic_load_explicit(&g_frozenAsm, memory_order_relaxed) || HitStopped(m))) dt = 0;
    return o_asmUpdate(m, dt, job);
}
static uint64_t DAsmAfter(void* m, float dt)
{
    if (m && (m == atomic_load_explicit(&g_frozenAsm, memory_order_relaxed) || HitStopped(m))) dt = 0;
    return o_asmAfter(m, dt);
}
static void AbilitySpeedOf(uintptr_t mgr, uint32_t e, float speed)
{
    uint32_t idx, count = 0;
    uintptr_t recs = Pointer(mgr + 0x38);
    uint8_t r[0x14];
    if (!recs || !ReadAt(mgr + 0xC, &count, 4) || !Lookup(mgr + 0x18, e, 1u << 20, &idx) || idx >= count) return;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, r, sizeof r) || !r[0x10] || !AddressOk(rec + 0xC, 4) || *(float*)(r + 0xC) == speed) return;
    *(volatile float*)(rec + 0xC) = speed;
}
static void DAbilityUpdate(void* mgr, float dt)
{
    uint32_t now = atomic_load_explicit(&g_frozenEnt, memory_order_relaxed), was = atomic_load_explicit(&g_frozenPrev, memory_order_relaxed);
    if (was && was != now) AbilitySpeedOf((uintptr_t)mgr, was, 1.0f);
    if (now) AbilitySpeedOf((uintptr_t)mgr, now, 0.0f);
    atomic_store_explicit(&g_frozenPrev, now, memory_order_relaxed);
    /* hit stop: their running ability (her swing) held, then given its speed back */
    static float back[HS_N];
    static uint32_t held[HS_N];
    unsigned long long t = GetTickCount64();
    for (int i = 0; i < HS_N; i++)
    {
        uint32_t e = atomic_load_explicit(&g_hsEnt[i], memory_order_relaxed);
        int on = e && t < atomic_load_explicit(&g_hsUntil[i], memory_order_relaxed);
        if (on && held[i] != e)
        {
            uint32_t idx, count = 0;
            uintptr_t recs = Pointer((uintptr_t)mgr + 0x38);
            float sp = 1;
            if (recs && ReadAt((uintptr_t)mgr + 0xC, &count, 4) && Lookup((uintptr_t)mgr + 0x18, e, 1u << 20, &idx) && idx < count && ReadAt(recs + 0xE0ull * idx + 0xC, &sp, 4) && sp > 0.01f)
                back[i] = sp;
            else back[i] = 1;
            held[i] = e;
        }
        if (on) AbilitySpeedOf((uintptr_t)mgr, e, 0.0f);
        else if (held[i]) { AbilitySpeedOf((uintptr_t)mgr, held[i], back[i]); held[i] = 0; }
    }
    o_abilityUpdate(mgr, dt);
}
static void FreezeInstall(void)
{
    if (hf->code_matches(exe + 0x5530C0, "48 8b c4 4c 89 40 18 55 41 54 48 8d a8 28 ff ff ff 48 81 ec c8 01 00 00") &&
        hf->code_matches(exe + 0x54DAC0, "48 8b c4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8d a8 b8 f7 ff ff") &&
        hf->code_matches(exe + 0x9D8C0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b 35 ?? ?? ?? ?? 8b d9 48 8d 8e d0 00 00 00 ff 15") &&
        !hf->hook(self, exe + 0x5530C0, (void*)DAsmUpdate, (void**)&o_asmUpdate) && !hf->hook(self, exe + 0x54DAC0, (void*)DAsmAfter, (void**)&o_asmAfter))
    {
        g_unitPtr = (UnitPtrFn)(exe + 0x9D8C0);
        g_animReady = 1;
    }
    if (hf->code_matches(game + 0x7C8840, "40 55 41 55 48 8d ac 24 48 ff ff ff 48 81 ec b8 01 00 00") &&
        hf->code_matches(game + 0x7C8921, "49 8b 7d 38 8b c8 49 8b 45 30 48 69 d9 e0 00 00 00 4c 8b 3c c8 80 7c 3b 10 00") &&
        !hf->hook(self, game + 0x7C8840, (void*)DAbilityUpdate, (void**)&o_abilityUpdate))
        g_abilityReady = 1;
}
static void HitStop(uint32_t e, double seconds)
{
    if (!g_animReady || !e || seconds <= 0) return;
    uint32_t unit = UnitOf(e);
    uintptr_t u = unit ? (uintptr_t)g_unitPtr(unit) : 0;
    void* m = AddressOk(u, 0x180) ? (void*)Pointer(u + 0x178) : NULL;
    if (!m) return;
    unsigned long long now = GetTickCount64(), until = now + (unsigned long long)(seconds * 1000);
    int slot = -1;
    for (int i = 0; i < HS_N; i++) if (atomic_load(&g_hsAsm[i]) == m) { slot = i; break; }
    for (int i = 0; slot < 0 && i < HS_N; i++) if (now >= atomic_load(&g_hsUntil[i])) slot = i;
    if (slot < 0) return;
    atomic_store(&g_hsUntil[slot], 0);
    atomic_store(&g_hsAsm[slot], m);
    atomic_store(&g_hsEnt[slot], g_abilityReady ? e : 0);
    atomic_store(&g_hsUntil[slot], until);
}
static void Freeze(uint32_t e, uint32_t unit, int on)
{
    void* m = NULL;
    if (on && g_animReady && unit) { uintptr_t u = (uintptr_t)g_unitPtr(unit); if (AddressOk(u, 0x180)) m = (void*)Pointer(u + 0x178); }
    atomic_store(&g_frozenAsm, m);
    atomic_store(&g_frozenEnt, on && g_abilityReady ? e : 0);
}
#define SABER_VOLUME 0x3487690u
#define VOLUME_SIZE 248
typedef uint8_t (*VStartFn)(void* unused, uint32_t entity, const void* tmpl);
typedef void (*VStopFn)(void* unused, uint32_t entity, const void* tmpl);
static VStartFn s_vStart;
static VStopFn s_vStop;
static uint8_t g_vol[VOLUME_SIZE];
static uint32_t g_volOn;
static int VolumeReady(void)
{
    static int ready;
    if (ready) return ready > 0;
    ready = -1;
    if (!hf->code_matches(game + 0x7D38D0, "48 89 5C 24 10 48 89 7C 24 18 55 41 56 41 57 48 8D AC 24 40 FC FF FF 48 81 EC C0 04 00 00 4C 8B 15 3B") ||
        !hf->code_matches(game + 0x7D3C50, "4C 8B DC 55 53 56 57 49 8D AB E8 FB FF FF 48 81 EC F8 04 00 00") || !ReadAt(game + SABER_VOLUME, g_vol, sizeof g_vol))
        return 0;
    s_vStart = (VStartFn)(game + 0x7D38D0);
    s_vStop = (VStopFn)(game + 0x7D3C50);
    uint32_t id = 0xB1A2E0B1u;
    memcpy(g_vol, &id, 4);
    for (int i = 0; i < 3; i++) { float s; memcpy(&s, g_vol + 0x28 + 4 * i, 4); s *= 1.5f; memcpy(g_vol + 0x28 + 4 * i, &s, 4); }
    float rep = 0.1f;
    memcpy(g_vol + 0xAC, &rep, 4);
    /* 0.1.42 (Yui: blend the arc's grind with the saw's own chew): the game's bite is the hit volume's own: a hit sets the
     * swing's ability speed and the machine's variable at +0xA8 (attack_speed) to +0xA0/+0xA4 (0.001: held) and lets go
     * after (+0xB4 hits, +0xB8 s), in the hit volume update (0x7D01C0) and its stop (0x7D3C50). The CQC-9's row
     * (game+0x3486C10) gives its bite fields (+0xA0..+0xBB) to hers; the Saber's shape stays. */
    if (s_arcBite)
    {
        uint8_t saw[248];
        uint32_t var = 0;
        if (ReadAt(game + 0x3486C10, saw, sizeof saw) && (memcpy(&var, saw + 0xA8, 4), var == 0x6E1390F5u)) memcpy(g_vol + 0xA0, saw + 0xA0, 0x1C);
        else Log("her hit volume: the CQC-9's bite was not where expected: no bite");
    }
    ready = 1;
    return 1;
}
static atomic_uint g_held;
static uint32_t g_heldUnit;
static double g_grabUntil, g_grabStart;
static float g_heldMid;
static atomic_int g_grabFinish, g_grabDealt;
static atomic_ullong g_grabStartMs;
/* The ground's height under (x, y), looking down from z for 4 m past the held one's own body (NAN: none) */
static float g_heldLast[3];
static float GroundUnder(float x, float y, float z, uint32_t skipEntity)
{
    float from[3] = {x, y, z}, down[3] = {0, 0, -1};
    int bodies = g_rayBodies;
    g_rayBodies = 1;   /* bodies, ragdolls and enemies are no ground */
    float d = RayWith(UnitOf(skipEntity), from, down, 4.0f, 0, 0x80000009u, NULL);
    g_rayBodies = bodies;
    return d >= 0 && d <= 4.0f ? z - d : NAN;
}
static double g_tossAt, g_tossFlyFrom;
static uint32_t g_tossE, g_tossUnit;
static float g_tossS[3], g_tossDir[3], g_tossLen;
static int g_tossCollided;
static void GrabRelease(const char* why)
{
    uint32_t e = atomic_load(&g_held);
    if (!e) return;
    /* one that lives is set down on the ground under where it was held */
    if (Alive(e) && g_setPosition && Walks(e) && QueryIdle())
    {
        float g = GroundUnder(g_heldLast[0], g_heldLast[1], g_heldLast[2] + 1.5f, e), p[3] = {g_heldLast[0], g_heldLast[1], g_heldLast[2]};
        if (isfinite(g)) p[2] = g + 0.05f;
        g_setPosition(NULL, e, p);
    }
    Freeze(0, 0, 0);
    NoCollide(0, 0);
    if (g_volOn) { s_vStop(NULL, g_volOn, g_vol); g_volOn = 0; }
    atomic_store(&g_held, 0);
    g_tossLifted = 0;
    if (g_tossStowed && !g_tossBackAt && !g_tossE) g_tossBackAt = g_now;   /* not thrown: her weapon back now */
    int dead = !Alive(e);
    g_grabKills += dead;
    static unsigned told;
    if (told++ < 16) Log("the grab: let go (%s) after %.1f s, %s", why, g_now - g_grabStart, dead ? "it is dead" : "it lives");
}
/* 0.1.17 (Yui: grab the first enemy she runs into while sliding, not on a swing after the dodge): through each slide of
 * hers, the first live enemy within grab_contact m (not behind her) is grabbed and held at her left hand; no swing. */
static double g_slideGrabUntil;
/* 0.1.25 (Yui: stow her weapon, catch it with her right hand, the vanilla throw, her weapon back from her inventory): the
 * game stows what she holds for a grenade by switching her selection (its value learned from her own grenade throws:
 * she must throw one once a session); the held one is at her right hand while stowed; her old selection is asked back
 * after the throw. The weapon is only stowed, never removed. */
/* 0.1.26 (Yui: faster stow and draw): her weapon's Equipment holster_duration and wield_duration times toss_switch while
 * the toss runs (live, shared by that weapon's kind), the game's back a second after her weapon is back */
static uint64_t g_quickRes;
static double g_quickOffAt;
static void TossQuick(uint64_t res, int on)
{
    static const HfField kF[2] = {HF_FIELD(Equipment, holster_duration), HF_FIELD(Equipment, wield_duration)};
    if (!res) return;
    for (int i = 0; i < 2; i++)
    {
        if (!on) { hf->set_live(self, res, &kF[i], NULL, HF_LIVE_SHARED); continue; }
        HfLiveValue v;
        memset(&v, 0, sizeof v);
        if (!hf->get_live(self, res, &kF[i], &v) || !(v.base.number > 0)) continue;
        HfValue x = HF_F32((float)v.base.number * s_tossSwitch);
        hf->set_live(self, res, &kF[i], &x, HF_LIVE_SHARED);
    }
}
static int TossStow(uint32_t me)
{
    uintptr_t rec = InventoryRecord(me);
    uint32_t sel = 0;
    /* 0.1.48 (Yui: the throw threw a real grenade): selection 4 is the grenade itself, so it is held and thrown; 0, empty
     * hands, by default (toss_stow 4 for the old way) */
    int want = s_tossStow;
    if (!rec || !ReadAt(rec + 0x1C, &sel, 4)) return 0;
    if (want < 0) { static unsigned t; if (t++ < 4) Log("the toss: her weapon not stowed: throw one grenade of your own first (the game's stow is learned from it)"); return 0; }
    if ((int)sel == want) return 0;
    g_tossOldSel = (int)sel;
    uint32_t w = 0;
    if (sel >= 1 && sel <= 3 && ReadAt(rec + 4ull * (sel - 1), &w, 4) && w)
    {
        uint64_t res = ResOf(w);
        if (g_quickRes && g_quickRes != res) TossQuick(g_quickRes, 0);
        g_quickRes = res;
        g_quickOffAt = 0;
        TossQuick(res, 1);
    }
    if (!WieldAsk((uint32_t)want, "the toss: stow")) return 0;
    static unsigned told;
    if (told++ < 16) Log("the toss: her weapon stowed (selection %u -> %d)", sel, want);
    return 1;
}
/* during a throw: her selection and held item as they change; a grenade of her own (not the toss) switching her
 * selection away from 1-3 teaches the toss the stow */
static void SelWatchFrame(void)
{
    static uint32_t lastSel = 0xFFFFFFFF, lastHeld = 0xFFFFFFFF;
    static unsigned told;
    uint32_t me = atomic_load(&g_avatar);
    uintptr_t rec = me ? InventoryRecord(me) : 0;
    uint32_t sel = 0, held = 0;
    if (!rec || !ReadAt(rec + 0x1C, &sel, 4) || !ReadAt(rec + 0x10, &held, 4)) return;
    if (g_now < g_evWatchUntil && (sel != lastSel || held != lastHeld) && told < 60)
    {
        told++;
        Log("her selection %u, held item %u (%s)", sel, held, g_watchOurs ? "the toss" : "a grenade of her own");
        if (!g_watchOurs && (sel < 1 || sel > 3) && (!g_learnedHave || g_learnedSel != (int)sel))
        {
            g_learnedSel = (int)sel;
            g_learnedHave = 1;
            Log("the toss: learned the game's stow: selection %u", sel);
        }
    }
    lastSel = sel;
    lastHeld = held;
}
static void TossBackFrame(void)
{
    if (g_quickOffAt && g_now >= g_quickOffAt) { g_quickOffAt = 0; TossQuick(g_quickRes, 0); g_quickRes = 0; }
    if (!g_tossBackAt || g_now < g_tossBackAt) return;
    g_tossBackAt = 0;
    if (g_tossStowed && g_tossOldSel > 0 && g_alive) WieldAsk((uint32_t)g_tossOldSel, "the toss: her weapon back");
    static unsigned told;
    if (g_tossStowed && told++ < 16) Log("the toss: her weapon back (selection %d)", g_tossOldSel);
    g_tossStowed = 0;
    if (g_quickRes) g_quickOffAt = g_now + 1.0;
}
static int Grab(float reach, float cone, int quiet);
static void SlideGrabFrame(void)
{
    int ask = atomic_exchange(&g_slideGrabAsk, 0);
    if (ask) g_slideGrabUntil = g_now + 0.1 + (ask == 1 ? 0.5 * s_slideTime : s_dodgeTime);
    uint32_t meS = atomic_load(&g_avatar);
    if (ask && s_toss && s_tossStowSlide && s_grabContact > 0 && meS && !g_tossStowed && !atomic_load(&g_held) && !g_tossE)
        g_tossStowed = TossStow(meS);   /* 0.1.26: stowed as the slide starts */
    if (!g_slideGrabUntil) return;
    if (g_now >= g_slideGrabUntil || !g_alive || s_grabContact <= 0)
    {
        g_slideGrabUntil = 0;
        if (g_tossStowed && !atomic_load(&g_held) && !g_tossE && !g_tossBackAt) g_tossBackAt = g_now;   /* caught nothing: back */
        return;
    }
    if (!atomic_load(&g_held) && !g_tossE && Grab(s_grabContact, -0.2f, 1))
    {
        g_slideGrabUntil = 0;
        uint32_t me = atomic_load(&g_avatar);
        if (s_toss && me && !g_tossStowed) g_tossStowed = TossStow(me);
    }
}
static int Grab(float reach, float cone, int quiet)
{
    float me[3], fwd[2];
    if (atomic_load(&g_held) || !Me(me, fwd)) return 0;
    float best = reach * reach + 1;
    uint32_t pick = 0;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        float p[3];
        if (!e || !Alive(e) || !EntityPos(e, p)) continue;
        float dx = p[0] - me[0], dy = p[1] - me[1], d2 = dx * dx + dy * dy;
        if (d2 > reach * reach || fabsf(p[2] - me[2]) > 2.5f) continue;
        float n = sqrtf(d2);
        if (n > 0.3f && (dx * fwd[0] + dy * fwd[1]) / n < cone) continue;
        if (d2 < best) { best = d2; pick = e; }
    }
    if (!pick) { static unsigned told; if (!quiet && told++ < 8) Log("the counter: no enemy within %.1f m in front of her to grab", (double)reach); return 0; }
    float root[3], off[3] = {0, 0, 1};
    g_heldUnit = UnitOf(pick);
    EntityPos(pick, root);
    BodyOffset(g_heldUnit, root, off);
    g_heldMid = off[2];
    g_grabStart = g_now;
    g_grabUntil = g_now + s_grabTime;
    atomic_store(&g_grabFinish, 0);
    atomic_store(&g_grabDealt, 0);
    atomic_store(&g_grabStartMs, GetTickCount64());
    atomic_store(&g_held, pick);
    Freeze(pick, g_heldUnit, 1);
    NoCollide(atomic_load(&g_unit), g_heldUnit);   /* 0.1.10: its body no longer shoves her */
    uint32_t meE = atomic_load(&g_avatar);
    if (VolumeReady() && meE && s_vStart(NULL, meE, g_vol)) g_volOn = meE;
    g_grabs++;
    atomic_store(&g_counterUntilMs, 0);
    static unsigned told;
    if (told++ < 16) Log("the counter: grabbed entity %u, %.1f m in front of her%s", pick, (double)sqrtf(best), g_volOn ? "" : " (her hit volume refused: no damage)");
    return 1;
}
/* 0.1.19 (Yui: lift her up after the grab, play the plain grenade toss, throw the enemy in a straight line at her
 * crosshair): toss_after s into the hold she is set toss_lift m up (short of a ceiling) and the throw event plays;
 * toss_release s later the held one leaves her hand and flies straight at what her crosshair is on (its own bodies and
 * hers skipped; a wall or the ground stops it), placed each frame; where it stops, explosion toss_blast (one of her own
 * blasts: it spares her) and it is set down there. */
static void KbOwn(const float at[3]);
#define EV_THROW_FAR 0x2E7EF1C2u
#define EV_DRAW_GRENADE 0x8932E7A7u
#define EV_ARM_GRENADE 0x2FD99085u
#define EV_THROW_PRE 0xD770D637u   /* unnamed; the game's own throw sends it with arm_grenade */
#define EV_THROW_DONE 0x99C13207u
static void EventWatch(double s);
static void TossLand(const char* why)
{
    uint32_t e = g_tossE;
    g_tossE = 0;
    float p[3] = {g_tossS[0] + g_tossDir[0] * g_tossLen, g_tossS[1] + g_tossDir[1] * g_tossLen, g_tossS[2] + g_tossDir[2] * g_tossLen};
    if (e && Alive(e) && g_setPosition && Walks(e) && QueryIdle())
    {
        float g = GroundUnder(p[0], p[1], p[2] + 1.0f, e);
        float q[3] = {p[0], p[1], isfinite(g) ? g + 0.05f : p[2]};
        g_setPosition(NULL, e, q);
    }
    Freeze(0, 0, 0);
    NoCollide(0, 0);
    int r = -1;
    if (s_tossBlast > 0 && why[0] != 'm') { KbOwn(p); r = hf->spawn_explosion(self, (uint32_t)s_tossBlast, p); }
    static unsigned told;
    if (told++ < 16) Log("the toss: it landed (%s) %.1f m out; explosion %d (%d)", why, (double)g_tossLen, s_tossBlast, r);
}
static void TossFrame(void)
{
    uint32_t meA = atomic_load(&g_avatar);
    if (g_tossFarAt && g_now >= g_tossFarAt)
    {
        g_tossFarAt = 0;
        /* 0.1.48: something in her hand that isn't one of her weapons is a grenade: no throw_far, or it flies too */
        uintptr_t rec = meA ? InventoryRecord(meA) : 0;
        uint32_t held = 0, w[3] = {0};
        int grenade = 0;
        if (rec && ReadAt(rec + 0x10, &held, 4) && held && ReadAt(rec, w, sizeof w)) grenade = held != w[0] && held != w[1] && held != w[2];
        if (grenade) { static unsigned tg; if (tg++ < 8) Log("the toss: a grenade (item %u) was in her hand: no throw animation release", held); }
        else if (meA) SendAnim(meA, EV_THROW_FAR);
        g_tossDoneAt = g_now + s_tossRelease + 0.4;
    }
    if (atomic_exchange(&g_tossFallSeen, 0) == 1 && meA && g_tossLifted && atomic_load(&g_held))   /* only before it leaves her hand */
    {
        SendAnim(meA, EV_THROW_FAR);
        static unsigned toldF;
        if (toldF++ < 8) Log("the toss: she began to fall during the throw: the throw sent again");
    }
    if (g_tossDoneAt && g_now >= g_tossDoneAt) { g_tossDoneAt = 0; if (meA) SendAnim(meA, EV_THROW_DONE); if (g_tossStowed) g_tossBackAt = g_now + 0.1; }
    if (!g_tossE) return;
    if (g_tossFlyFrom == 0) return;
    double t = (g_now - g_tossFlyFrom) * s_tossSpeed / fmax(0.1, (double)g_tossLen);
    if (t >= 1 || !Alive(g_tossE)) { TossLand(Alive(g_tossE) ? "the end of its flight" : "it died"); return; }
    float d = g_tossLen * (float)t;
    float p[3] = {g_tossS[0] + g_tossDir[0] * d, g_tossS[1] + g_tossDir[1] * d, g_tossS[2] + g_tossDir[2] * d};
    /* 0.1.21 (Yui: they went through the ground: the collision never came back): her and its contacts back at
     * toss_collide m from her, and its own physics with them */
    float me[3];
    if (!g_tossCollided && PlayerPose(me, NULL) && Dist2(p, me) >= s_tossCollide * s_tossCollide)
    {
        NoCollide(0, 0);
        Freeze(0, 0, 0);
        g_tossCollided = 1;
    }
    if (g_setPosition && Walks(g_tossE) && QueryIdle()) g_setPosition(NULL, g_tossE, p);
}
/* where her crosshair is, from her hand: the line the held one flies */
static void TossAim(const float from[3], float camUp)
{
    float cam[3], fwd[3], tgt[3];
    int fp = 0;
    if (!View(cam, fwd, &fp)) { float me[3], f2[2]; Me(me, f2); fwd[0] = f2[0]; fwd[1] = f2[1]; fwd[2] = 0; memcpy(cam, from, sizeof cam); }
    cam[2] += camUp;   /* 0.1.23: lifted this frame, her camera not yet: her crosshair's line as it will be once up there */
    /* 0.1.20: the crosshair's ray starts 1.5 m past her hand (0.1.19's from 2 m past the camera met the held one and her,
     * so most throws went 0.5 to 2 m and burst at the top of her jump) */
    float along = (from[0] - cam[0]) * fwd[0] + (from[1] - cam[1]) * fwd[1] + (from[2] - cam[2]) * fwd[2] + 1.5f;
    if (along < 1.5f) along = 1.5f;
    float start[3] = {cam[0] + fwd[0] * along, cam[1] + fwd[1] * along, cam[2] + fwd[2] * along};
    float hit = RayWith(atomic_load(&g_unit), start, fwd, s_tossRange, 0, 0x80000009u, NULL);
    float reach = hit >= 0 && hit <= s_tossRange ? hit : s_tossRange;
    for (int i = 0; i < 3; i++) tgt[i] = start[i] + fwd[i] * reach;
    float v[3] = {tgt[0] - from[0], tgt[1] - from[1], tgt[2] - from[2]}, n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (n < 0.5f) { v[0] = fwd[0]; v[1] = fwd[1]; v[2] = fwd[2]; n = 1; }
    /* 0.1.40 (Yui: measure where it lands from her hand, not the camera): the crosshair's direction from her hand, out to
     * the first thing it meets (toss_from_hand) */
    if (s_tossFromHand) { n = s_tossRange; v[0] = fwd[0] * n; v[1] = fwd[1] * n; v[2] = fwd[2] * n; }   /* 0.1.43: scaled (0.1.40's unit vector over 40 m made it barely move) */
    for (int i = 0; i < 3; i++) g_tossDir[i] = v[i] / n;
    /* a wall or the ground on the way stops it first */
    /* 0.1.29 (Yui: still bursts at the top sometimes): the ray from her hand skipped her but met the held one's own
     * body (taller than the 1 m it started past), so steep throws stopped at 1.5 m. Its own body is skipped now, and a
     * hit within 1 m of the start (her) is stepped past. */
    /* 0.1.44 (Yui: still bursts at the top a lot): the throws of 1.5-2.7 m went down past her own legs, 6 m up beside
     * her (0.1.29 skipped only the thrown one): both her and it are skipped now, and the ground or a wall stops it */
    uint32_t wid = 0;
    float wall = WorldId(&wid) ? FirstWall(wid, from, g_tossDir, n, atomic_load(&g_unit), 0, g_tossUnit, NULL) : n + 1;
    if (wall > n) wall = -1;
    g_tossLen = wall >= 0 && wall < n ? fmaxf(1.5f, wall - 0.4f) : n;
    memcpy(g_tossS, from, sizeof g_tossS);
}
/* 0.1.22 (the throw was likely cut short: the game sent fall 80 ms after throw_far, as she was 6 m up): by default she
 * throws on the ground and is lifted as the held one leaves her hand; a fall during the throw sends throw_far again */
static float TossLift(uint32_t me)
{
    float p[3];
    if (s_tossLift <= 0 || !g_setPosition || !PlayerPose(p, NULL)) return 0;
    float from[3] = {p[0], p[1], p[2] + 1.8f}, up[3] = {0, 0, 1};
    float c = RayWith(atomic_load(&g_unit), from, up, s_tossLift + 0.6f, 0, 0x80000009u, NULL);
    float lift = c >= 0 && c <= s_tossLift + 0.6f ? fmaxf(0, c - 0.6f) : s_tossLift;
    float q[3] = {p[0], p[1], p[2] + lift};
    g_setPosition(NULL, me, q);
    return lift;
}
static void TossStep(void)
{
    uint32_t e = atomic_load(&g_held), me = atomic_load(&g_avatar);
    if (!s_toss || !e || !me) return;
    if (!g_tossLifted && g_now - g_grabStart >= s_tossAfter)
    {
        g_tossLifted = 1;
        g_tossFallSeen = 0;
        if (!s_tossLiftLate) TossLift(me);
        /* 0.1.20: the grenade's own order (draw_grenade, then throw_far; throw_done after): throw_far alone may do nothing
         * without a grenade drawn */
        /* 0.1.25: the game's own order (Yui's grenade: arm_grenade and 0xD770D637, throw_far 0.2 s later) */
        if (g_tossStowed)
        {
            SendAnim(me, EV_ARM_GRENADE);
            SendAnim(me, EV_THROW_PRE);
            g_tossFarAt = g_now + 0.2;
        }
        else { static unsigned t; if (t++ < 4) Log("the toss: her weapon is not stowed: no throw animation (it would break her arms over it)"); }
        g_tossAt = g_now + 0.2 + s_tossRelease;
        EventWatch(3);
        g_watchOurs = 1;
        return;
    }
    if (g_tossLifted && g_now >= g_tossAt)
    {
        /* out of her hand: the hold ends without setting it down; it stays frozen and apart from her until it lands */
        g_tossE = e;
        g_tossUnit = g_heldUnit;
        float from[3] = {g_heldLast[0], g_heldLast[1], g_heldLast[2]}, up = 0;
        if (s_tossLiftLate) from[2] += up = TossLift(me);   /* 0.1.22: up as it leaves her hand */
        TossAim(from, up);
        if (g_volOn) { s_vStop(NULL, g_volOn, g_vol); g_volOn = 0; }
        atomic_store(&g_held, 0);
        g_tossFlyFrom = g_now;
        g_tossCollided = 0;
        g_tossLifted = 0;
        static unsigned told;
        if (told++ < 16) Log("the toss: thrown at her crosshair, %.1f m (dir %.2f %.2f %.2f)", (double)g_tossLen, g_tossDir[0], g_tossDir[1], g_tossDir[2]);
    }
}
static void GrabFrame(void)
{
    uint32_t e = atomic_load(&g_held);
    if (!e) return;
    if (!g_alive) { GrabRelease("she is down"); return; }
    if (!Alive(e)) { GrabRelease("it died"); return; }
    if (g_now >= g_grabUntil && !(s_toss && g_tossLifted)) { GrabRelease("its time is up"); return; }
    if (g_now >= g_grabUntil - 0.25) atomic_store(&g_grabFinish, 1);
    if (g_volOn && (atomic_load(&g_grabDealt) || g_now - g_grabStart > 0.3)) { s_vStop(NULL, g_volOn, g_vol); g_volOn = 0; }   /* one tick only */
    float hand[3], me[3], fwd[2];
    if (!Hand(hand, s_toss && g_tossStowed) || !Me(me, fwd)) { GrabRelease("her hand is not found"); return; }
    float want[3] = {hand[0] + fwd[0] * 0.25f, hand[1] + fwd[1] * 0.25f, hand[2] - g_heldMid};
    /* 0.1.11 (Yui: one that lives sinks into the ground): never under the ground where it is held */
    float g = GroundUnder(want[0], want[1], hand[2] + 0.5f, e);
    if (isfinite(g) && want[2] < g) want[2] = g;
    g_heldLast[0] = want[0]; g_heldLast[1] = want[1]; g_heldLast[2] = want[2];
    static const float zero[3] = {0, 0, 0};
    if (g_setPosition && g_setVelocity && Walks(e) && QueryIdle()) { g_setVelocity(NULL, e, zero); g_setPosition(NULL, e, want); }
    TossStep();
}

/* ---- Z: her chainsaw (Mostima's wand: spawned at her feet, taken into her support slot, her own back after) -------- */
enum { W_IDLE, W_PACKAGE, W_SPAWNED, W_HELD, W_BACKPACKAGE, W_BACKSPAWNED };
static int g_w;
static uint32_t g_saw, g_wOld, g_wNew, g_wSel;
static uint64_t g_wOldRes, g_wPkg;
static double g_wAt, g_wSwapAt;
static struct { uint32_t e; uint64_t res; double at; } g_wGone[4];
static void SawRemoveNow(uint32_t e, uint64_t res)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    if (e && ResOf(e) == res && remove && em) remove(em, e);
}
static void SawRemove(uint32_t e, uint64_t res)
{
    for (int i = 0; i < 4; i++) if (!g_wGone[i].e) { g_wGone[i].e = e; g_wGone[i].res = res; g_wGone[i].at = g_now + 0.5; return; }
    SawRemoveNow(e, res);
}
static void SawAbort(const char* why)
{
    for (int i = 0; i < 4; i++) if (g_wGone[i].e && g_now >= g_wGone[i].at) { SawRemoveNow(g_wGone[i].e, g_wGone[i].res); g_wGone[i].e = 0; }
    if (!why || g_w == W_IDLE) return;
    Log("her chainsaw: stopped (%s)", why);
    if (g_inMission && g_saw) SawRemoveNow(g_saw, g_sawEntity);
    g_saw = g_wNew = 0;
    g_w = W_IDLE;
}
/* the CQC-9's LoadoutPackage (packages/generated/loadout/...), loaded and kept for the session once asked for */
static uint64_t g_sawPkg;
static int SawPackage(void)
{
    if (!g_sawPkg && !LoadoutPackage(HF_ENTITY_CQC9_DEFOLIATION_TOOL, &g_sawPkg)) return 0;
    int st = hf->load_package(self, g_sawPkg);
    static int told;
    if (!told && st == HF_PACKAGE_RESIDENT) { told = 1; Log("her chainsaw: the CQC-9's package %016llx is in", (unsigned long long)g_sawPkg); }
    return st;
}
static void ZPress(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[8] = {0};
    uintptr_t rec;
    if (g_now < g_wSwapAt + 1.5) return;
    if (g_w == W_HELD)
    {
        g_wPkg = 0;
        if (g_wOldRes && !LoadoutPackage(g_wOldRes, &g_wPkg)) g_wPkg = 0;
        g_w = W_BACKPACKAGE;
        g_wAt = g_now + 8;
        Log("her chainsaw: put away (her support weapon %016llx back)", (unsigned long long)g_wOldRes);
        return;
    }
    if (g_w != W_IDLE) return;
    if (!g_sawEntity || !WieldReady()) { Log("her chainsaw: off (no chainsaw, or the game's code is not the reviewed one)"); return; }
    if (!(rec = InventoryRecord(me)) || !ReadAt(rec, slots, sizeof slots)) { Log("her chainsaw: her inventory was not found"); return; }
    g_wSel = slots[7] >= 1 && slots[7] <= 3 ? slots[7] : 1;
    g_wOld = slots[2];
    g_wOldRes = ResOf(g_wOld);
    g_w = W_PACKAGE;
    g_wAt = g_now + 8;
    Log("her chainsaw: out (her selection %u, her support weapon %u, %016llx)", g_wSel, g_wOld, (unsigned long long)g_wOldRes);
}
static void SawFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    SawAbort(NULL);
    if (g_w == W_IDLE) return;
    if (!g_alive || !InventoryRecord(me)) { SawAbort("she is down or gone"); return; }
    switch (g_w)
    {
    case W_PACKAGE:
    {
        /* 0.1.1: the CQC-9's own package, asked for by name and waited for (0.1.0 asked through the copy's record, got
         * nothing, spawned a chainsaw whose model the game did not have, and the game crashed) */
        int st = SawPackage();
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_wAt) SawAbort("the CQC-9's package did not load in 8 s"); break; }
        if (st != HF_PACKAGE_RESIDENT) { SawAbort("the CQC-9's package can't be loaded"); break; }
        if (EntityLoaded(HF_ENTITY_CQC9_DEFOLIATION_TOOL) != 1) { if (g_now > g_wAt) SawAbort("the game does not have the CQC-9's model"); break; }
        if (!(g_saw = SpawnNear(g_sawEntity, "her chainsaw"))) { SawAbort("no chainsaw came"); break; }
        g_w = W_SPAWNED;
        g_wAt = g_now + 0.75;
        break;
    }
    case W_BACKPACKAGE:
    {
        int st = g_wPkg ? hf->load_package(self, g_wPkg) : HF_PACKAGE_RESIDENT;
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_wAt) { g_wOldRes = 0; } else break; }
        if (g_wOldRes && (g_wNew = SpawnNear(g_wOldRes, "a support weapon of her own kind"))) { g_w = W_BACKSPAWNED; g_wAt = g_now + 0.75; break; }
        WieldDrop(me, g_saw, 0x8);
        SawRemove(g_saw, g_sawEntity);
        g_saw = 0;
        WieldAsk(g_wSel == 3 ? 1 : g_wSel, "her own weapon back in hand");
        g_w = W_IDLE;
        g_wSwapAt = g_now;
        Log("her chainsaw: put away (she had no support weapon)");
        break;
    }
    case W_SPAWNED:
        if (g_now < g_wAt) break;
        if (ResOf(g_saw) != g_sawEntity) { SawAbort("the chainsaw does not read as one"); break; }
        WieldTake(me, g_saw, KB_SLOT_SUPPORT);   /* drops her support weapon */
        if (g_wOld) SawRemove(g_wOld, g_wOldRes);
        WieldAsk(KB_SLOT_SUPPORT, "her chainsaw in hand");
        FillUp(g_saw);
        g_w = W_HELD;
        g_wSwapAt = g_now;
        Log("her chainsaw: in her hands (%u)", g_saw);
        break;
    case W_HELD:
    {
        static double next;
        if (ResOf(g_saw) != g_sawEntity) { SawAbort("the chainsaw is gone"); break; }
        if (g_now < next) break;
        next = g_now + 0.2;
        int have = MagRounds(g_saw), cap = MagCapacity(g_saw);   /* unlimited fuel */
        if (have >= 0 && cap > have) MagAdd(g_saw, cap - have);
        break;
    }
    case W_BACKSPAWNED:
        if (g_now < g_wAt) break;
        if (ResOf(g_wNew) != g_wOldRes) { Log("her chainsaw: her new support weapon does not read as one: the chainsaw stays"); g_w = W_HELD; break; }
        WieldTake(me, g_wNew, KB_SLOT_SUPPORT);   /* drops the chainsaw */
        SawRemove(g_saw, g_sawEntity);
        FillUp(g_wNew);
        WieldAsk(g_wSel == 3 ? 3 : g_wSel, "her own weapon back in hand");
        Log("her chainsaw: put away, her support weapon %u back", g_wNew);
        g_wSwapAt = g_now;
        g_saw = g_wNew = 0;
        g_w = W_IDLE;
        break;
    default: g_w = W_IDLE;
    }
}

/* ---- heat, swings, the attack speed ------------------------------------------------------------------------------ */
static int InManager(uintptr_t mgr, uint32_t entity, uint32_t* index)
{
    uintptr_t ents;
    uint32_t cap = 0, empty = 0, mult = 0;
    if (!mgr || !(ents = Pointer(mgr + 0x18)) || !ReadAt(mgr + 0x20, &cap, 4) || !ReadAt(mgr + 0x24, &empty, 4) || !ReadAt(mgr + 0x28, &mult, 4) ||
        !cap || (cap & (cap - 1)) || cap > (1u << 20) || entity == empty) return 0;
    for (uint32_t i = 0; i < cap; i++)
    {
        uint32_t e[2];
        if (!ReadAt(ents + 8ull * ((i + entity * mult) & (cap - 1)), e, 8)) return 0;
        if (e[0] == entity) { if (index) *index = e[1]; return e[1] < (1u << 20); }
        if (e[0] == empty) return 0;
    }
    return 0;
}
typedef void (*AnimSetVariableFn)(void*, uint32_t, uint32_t, float, int, uint8_t);
static AnimSetVariableFn g_animSet;
static float g_animSpeedSet = 1;
/* Ascalon's Penumbral Image: attack_speed in her state machine and the running swing's ability record (only while it
 * runs at the game's 1.0: the chainsaw's bite sets its own) */
/* 0.1.27 (Yui: speed the stow and draw through the state machine, as Mostima's and Ascalon's attack_speed): every draw
 * and holster state's playback speed (the constant 1.0) made attack_speed (its default 1: unchanged until set); while
 * the toss runs, attack_speed is 1 / toss_switch. Checked word by word before each write; the edit is to the loaded
 * machine every Helldiver shares (theirs follow their own attack_speed). */
#include "draw_speed.h"
static int g_drawPatched;
static void DrawSpeedPatch(void)
{
    uintptr_t lists = atomic_load(&g_lists);
    if (g_drawPatched || !lists) return;
    g_drawPatched = 1;
    int n = (int)(sizeof kDrawSpeed / sizeof kDrawSpeed[0]), done = 0, odd = 0;
    for (int i = 0; i < n; i++)
    {
        uint32_t w = 0, var = 0x7F900002u;   /* push variable 2: attack_speed */
        uintptr_t at = lists + (intptr_t)kDrawSpeed[i];
        if (!ReadAt(at, &w, 4)) { odd++; continue; }
        if (w == var) { done++; continue; }
        if (w != 0x3F800000u) { odd++; continue; }
        if (!hf->write(at, &var, 4)) done++; else odd++;
    }
    Log("the toss: %d of %d draw and holster states follow attack_speed (%d not as expected, left alone)", done, n, odd);
}
static int TossBusy(void) { return g_tossStowed || g_tossBackAt || g_quickOffAt; }
static void SpeedFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    float want = 1;
    if (g_alive && me && atomic_load(&g_sawHeld)) want = s_swingSpeed * (1 + s_heatSpeed * (float)g_heat);   /* 0.1.50: swing_speed (DMC's frames are 60 fps, her clip's 30) */
    DrawSpeedPatch();
    if (g_alive && me && TossBusy() && g_drawPatched) want = 1 / fmaxf(0.05f, s_tossSwitch);
    if (g_animSet && me && g_alive && fabsf(want - g_animSpeedSet) > 0.02f && InManager(Pointer(game + 0x3326DE8), me, NULL))
    {
        g_animSet(NULL, me, 0x6E1390F5u, want, 1, 1);
        g_animSpeedSet = want;
    }
    if (!g_alive || !me) { g_animSpeedSet = 1; return; }
    if (fabsf(want - 1) <= 0.001f) return;
    uintptr_t mgr = Pointer(game + 0x3326640), recs;
    uint32_t idx = 0, ability = 0;
    uint8_t active = 0;
    float speed = 0;
    if (!InManager(mgr, me, &idx) || !(recs = Pointer(mgr + 0x38))) return;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, &ability, 4) || !ReadAt(rec + 0x0C, &speed, 4) || !ReadAt(rec + 0x10, &active, 1)) return;
    if (!active || ability < 7 || ability > 11 || fabsf(speed - 1.0f) > 0.001f) return;
    hf->write(rec + 0x0C, &want, 4);
}
static void HeatFrame(float dt)
{
    int held = atomic_load(&g_sawHeld);
    if (held && g_now - g_lastSawHit < 0.4) g_heat = fmin(1, g_heat + dt / s_heatFill * (g_cUntil > g_now ? s_cHeatBonus : 1));
    else if (g_now - g_lastSawHit > s_heatWait || !held) g_heat = fmax(0, g_heat - dt / s_heatDrain);
    atomic_store(&g_heatPct, (int)(g_heat * 1000));
}
static void StepStart(void);
static void SwingFrame(void)
{
    static unsigned seen;
    unsigned n = atomic_load(&g_swingEvents);
    if (n == seen) return;
    seen = n;
    g_swings++;
    /* the counter: a swing in the window grabs */
    if (s_grabOnSwing && GetTickCount64() < atomic_load(&g_counterUntilMs) && !atomic_load(&g_held)) Grab(s_grabReach, 0.5f, 0);
    int every = (int)(s_psEvery + 0.5f);
    int ps = every > 0 && g_swings % (unsigned)every == 0;
    if (ps) { for (int i = 0; i < 8; i++) atomic_store(&g_psTargets[i], 0); g_psSwings++; }
    atomic_store(&g_psOn, ps);
    atomic_store(&g_hsSwingHit, 0);
    StepStart();
}
/* 0.1.30 (Yui: she should step forward a bit with each swing): s_step m along her facing over step_time s, towards the
 * nearest enemy within step_reach m in front and stopping 1.2 m short of it (none: the full step), placed each frame
 * with the ground and walls checked; held still during a hit stop */
static double g_swStepFrom, g_swStepLast;
static float g_swStepDir[2], g_swStepLen, g_swStepDone;
static uintptr_t ActionRec(uint32_t me);
static void StepAnimReady(void)
{
    uint32_t u = atomic_load(&g_unit);
    if (!u || !g_animReady) return;
    if (u != atomic_load(&g_herUnit) || !atomic_load(&g_herAsm))
    {
        uintptr_t up = (uintptr_t)g_unitPtr(u);
        atomic_store(&g_herAsm, AddressOk(up, 0x180) ? (void*)Pointer(up + 0x178) : NULL);
        atomic_store(&g_herUnit, u);
        HfFn_UnitAnimationFindVariable find = hf_fn_UnitAnimationFindVariable(self);
        atomic_store(&g_moveVar, find ? find(u, 0x992619D0u) : -1);   /* move_speed */
        if (!g_setVar) g_setVar = (SetVarFn)hf_fn_UnitAnimationSetVariable(self);
        static unsigned told;
        if (told++ < 4) Log("her step: move_speed is variable %d of her machine%s", atomic_load(&g_moveVar), g_setVar ? "" : " (no setter: her legs stay)");
    }
}
/* 0.1.37 (Yui: the step only in the animation, she snapped back): the forward travel of swing A's boss bone (0.27 m,
 * frames 11-45 of 30 fps, most of it 13-22 into the hit) is taken out of the clip and moves her body instead, on the
 * same curve, scaled by her swing speed (attack_speed), for swings started standing (legs from the clip) */
static const float kStepCurve[46] = {0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0000f, 0.0003f, 0.0022f, 0.0075f, 0.0179f, 0.0349f, 0.0604f, 0.0952f, 0.1357f, 0.1768f, 0.2134f, 0.2403f, 0.2525f, 0.2552f, 0.2573f, 0.2590f, 0.2602f, 0.2611f, 0.2617f, 0.2621f, 0.2625f, 0.2628f, 0.2631f, 0.2637f, 0.2644f, 0.2653f, 0.2663f, 0.2674f, 0.2686f, 0.2697f, 0.2708f, 0.2719f, 0.2727f, 0.2734f, 0.2738f, 0.2740f};   /* her clip's forward travel every 1/30 s (m) */
static double g_curveFrom, g_stepLastFrame;
static float g_curveDone, g_curveDir[2];
static float AbilitySpeedNow(void);
static float StepCurveAt(double t)
{
    int n = (int)(sizeof kStepCurve / sizeof kStepCurve[0]);
    double f = t * 30;
    if (f <= 0) return 0;
    if (f >= n - 1) return kStepCurve[n - 1];
    int i = (int)f;
    return kStepCurve[i] + (kStepCurve[i + 1] - kStepCurve[i]) * (float)(f - i);
}
static void CurveFrame(void)
{
    if (!g_curveFrom || !g_setPosition) return;
    uint32_t me = atomic_load(&g_avatar);
    double t = (g_now - g_curveFrom) * (g_animSpeedSet > 0.1f ? g_animSpeedSet : 1) * fmax(0.1, (double)s_stepSpeed);   /* 0.1.43 (Yui: 30% faster) */
    int n = (int)(sizeof kStepCurve / sizeof kStepCurve[0]);
    if (!me || !g_alive || t > (n - 1) / 30.0 + 0.05 || atomic_load(&g_held)) { g_curveFrom = 0; return; }
    for (int i = 0; i < HS_N; i++) if (atomic_load(&g_hsEnt[i]) == me && GetTickCount64() < atomic_load(&g_hsUntil[i])) { g_curveFrom += g_now - g_stepLastFrame; g_stepLastFrame = g_now; return; }
    if (AbilitySpeedNow() < 0.05f) { g_curveFrom += g_now - g_stepLastFrame; g_stepLastFrame = g_now; return; }   /* held by a bite */
    g_stepLastFrame = g_now;
    float want = StepCurveAt(t) * s_stepScale, d = want - g_curveDone;
    if (d <= 0.0005f) return;
    float p[3];
    if (!PlayerPose(p, NULL)) return;
    float from[3] = {p[0], p[1], p[2] + 1.0f}, dir[3] = {g_curveDir[0], g_curveDir[1], 0};
    float wall = RayWith(atomic_load(&g_unit), from, dir, d + 0.45f, 0, 0x80000009u, NULL);
    if (wall >= 0 && wall <= d + 0.45f) { g_curveDone = want; return; }   /* a wall or an enemy: she plants there */
    float q[3] = {p[0] + dir[0] * d, p[1] + dir[1] * d, p[2]};
    float top[3] = {q[0], q[1], q[2] + 1.0f}, down[3] = {0, 0, -1};
    float g = RayWith(atomic_load(&g_unit), top, down, 2.0f, 0, 0x80000009u, NULL);
    if (g >= 0 && g <= 2.0f) q[2] = top[2] - g;
    g_setPosition(NULL, me, q);
    g_curveDone = want;
}
/* 0.1.39 (Yui: the saw hits mainly on the wind-up, not the arc; both, ideally): the CQC-9's hits come on the game's own
 * swing timing (its wind-up in her clip); her grab's hit volume (the Saber's, 1.5 times) runs again through her clip's
 * arc, arc_start to arc_end s into the swing at her swing speed */
static double g_arcOn, g_arcOff;
/* her running ability's speed (+0x0C), 1 with none: under 0.05 while a bite holds her swing */
static float AbilitySpeedNow(void)
{
    uint32_t me = atomic_load(&g_avatar), idx = 0;
    uintptr_t mgr = Pointer(game + 0x3326640), recs;
    uint8_t act = 0;
    float sp = 1;
    if (!me || !InManager(mgr, me, &idx) || !(recs = Pointer(mgr + 0x38))) return 1;
    if (!ReadAt(recs + 0xE0ull * idx + 0x10, &act, 1) || !act || !ReadAt(recs + 0xE0ull * idx + 0x0C, &sp, 4)) return 1;
    return sp;
}
static void ArcFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    if (!g_arcOff) return;
    if (!me || !g_alive || atomic_load(&g_held) || g_now >= g_arcOff)
    {
        if (g_volOn && !atomic_load(&g_held)) { s_vStop(NULL, g_volOn, g_vol); g_volOn = 0; g_animSpeedSet = -1; /* its bite put attack_speed back to 1: heat's swing speed again */ }
        g_arcOff = 0;
        return;
    }
    static double lastA;
    if (AbilitySpeedNow() < 0.05f && lastA) { g_arcOn += g_now - lastA; g_arcOff += g_now - lastA; }   /* a bite holds her swing: so does the arc */
    lastA = g_now;
    if (g_now >= g_arcOn && !g_volOn && atomic_load(&g_sawHeld) && VolumeReady() && s_vStart(NULL, me, g_vol)) { g_volOn = me; atomic_store(&g_hsSwingHit, 0); }   /* the arc's first hit stops too */
}
static void ArcStart(void)
{
    if (s_arcEnd <= s_arcStart || !atomic_load(&g_sawHeld)) return;
    double sp = g_animSpeedSet > 0.1f ? g_animSpeedSet : 1;
    if (g_volOn && !atomic_load(&g_held)) { s_vStop(NULL, g_volOn, g_vol); g_volOn = 0; }
    g_arcOn = g_now + s_arcStart / sp;
    g_arcOff = g_now + s_arcEnd / sp;
}
/* ---- 0.1.51 root-motion probe (Yui: see if the new engine dumps help): the engine keeps a unit's root motion only when
 * its animation player's root mode (+0x280: 0 ignore, 1 delta_position, 3 position and rotation) isn't 0, and
 * Unit.animation_wanted_root_pose (helldivers2.exe+0x2026E0) returns where the clip wants the unit. The Helldiver's is
 * 0 (why her clip's step never moved her). On a swing: her mode set to root_mode for the clip's length, and the wanted
 * pose against where she stands logged every ~0.1 s. Nothing moves her from it yet. */
typedef float* (*WantedPoseFn)(float* out, uint32_t unit);
static WantedPoseFn g_wantedPose;
static double g_rootUntil, g_rootNext;
static int g_rootOld = -1, g_rootLines;
static uintptr_t g_rootPlayer;
static float g_rootStart[3];
static uintptr_t RootPlayer(uint32_t unit)
{
    uintptr_t u = g_unitPtr ? (uintptr_t)g_unitPtr(unit) : 0, vt = 0, fn = 0;
    if (!AddressOk(u, 8) || !ReadAt(u, &vt, 8) || !AddressOk(vt, 0x1B0) || !ReadAt(vt + 0x1A8, &fn, 8)) return 0;
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs);
    if (fn < x || fn >= x + xs) return 0;
    uintptr_t p = (uintptr_t)((void* (*)(void*))fn)((void*)u);
    return AddressOk(p, 0x290) ? p : 0;
}
static void RootProbeStart(void)
{
    uint32_t unit = atomic_load(&g_unit);
    if (!s_rootProbe || !unit || !g_animReady) return;
    if (!g_wantedPose)
    {
        size_t xs = 0;
        uintptr_t x = hf->module_base("helldivers2.exe", &xs);
        static int told;
        if (x && hf->code_matches(x + 0x2026E0, "48 8b c4 48 89 58 08 48 89 78 10 55 48 8d 68 a1 48 81 ec 00 01 00 00 0f 29 70 e8")) g_wantedPose = (WantedPoseFn)(x + 0x2026E0);
        else { if (!told++) Log("root probe: the engine's wanted root pose isn't where build 25480438 has it: off"); s_rootProbe = 0; return; }
    }
    uintptr_t p = RootPlayer(unit);
    float me[3], fwd[2];
    if (!p || !Me(me, fwd)) { if (g_rootLines++ < 4) Log("root probe: no animation player for her unit %08X", unit); return; }
    int32_t mode = -1;
    ReadAt(p + 0x280, &mode, 4);
    if (g_rootUntil == 0) g_rootOld = mode;
    int32_t want = s_rootMode;
    hf->write(p + 0x280, &want, 4);
    g_rootPlayer = p;
    memcpy(g_rootStart, me, sizeof me);
    double sp = g_animSpeedSet > 0.1f ? g_animSpeedSet : 1;
    g_rootUntil = g_now + 1.5 / sp;
    g_rootNext = 0;
    if (g_rootLines++ < 80) Log("root probe: swing: her root mode %d -> %d (player %p), for %.2f s", mode, want, (void*)p, 1.5 / sp);
}
static void RootProbeFrame(void)
{
    if (!g_rootUntil) return;
    uint32_t unit = atomic_load(&g_unit);
    float me[3], fwd[2];
    if (g_now >= g_rootUntil || !unit || !g_alive)
    {
        if (g_rootPlayer && g_rootOld >= 0 && RootPlayer(unit) == g_rootPlayer) hf->write(g_rootPlayer + 0x280, &g_rootOld, 4);
        if (g_rootLines++ < 80) Log("root probe: done, her root mode back to %d", g_rootOld);
        g_rootUntil = 0; g_rootPlayer = 0;
        return;
    }
    if (g_now < g_rootNext || !Me(me, fwd) || RootPlayer(unit) != g_rootPlayer) return;
    g_rootNext = g_now + 0.1;
    float m[16] = {0};
    g_wantedPose(m, unit);
    int32_t mode = -1;
    ReadAt(g_rootPlayer + 0x280, &mode, 4);
    float dx = m[12] - me[0], dy = m[13] - me[1], dz = m[14] - me[2];
    float fw = dx * fwd[0] + dy * fwd[1];
    float mx = me[0] - g_rootStart[0], my = me[1] - g_rootStart[1];
    if (g_rootLines++ < 80)
        Log("root probe: +%.2f s mode %d: wanted - her %.3f %.3f %.3f (%.3f forward); she has moved %.2f m", g_now - (g_rootUntil - 1.5 / (g_animSpeedSet > 0.1f ? g_animSpeedSet : 1)), mode, (double)dx, (double)dy, (double)dz, (double)fw, (double)sqrtf(mx * mx + my * my));
}
static void StepStart(void)
{
    RootProbeStart();
    ArcStart();
    if (s_stepCurve && !atomic_load(&g_legMoving))
    {
        float me[3], fwd[2];
        if (Me(me, fwd)) { g_curveDir[0] = fwd[0]; g_curveDir[1] = fwd[1]; g_curveDone = 0; g_curveFrom = g_stepLastFrame = g_now; }
    }
    float me[3], fwd[2];
    if (s_step <= 0 || atomic_load(&g_held) || g_tossE || !Me(me, fwd)) return;
    float len = s_step, best = s_stepReach * s_stepReach;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        float p[3];
        if (!e || !Alive(e) || !EntityPos(e, p)) continue;
        float dx = p[0] - me[0], dy = p[1] - me[1], d2 = dx * dx + dy * dy;
        if (d2 > best || fabsf(p[2] - me[2]) > 2.0f) continue;
        float n = sqrtf(d2);
        if (n > 0.3f && (dx * fwd[0] + dy * fwd[1]) / n < 0.7f) continue;
        best = d2;
        len = fminf(s_step * 1.5f, fmaxf(0, n - 1.2f));   /* up to it, a little further than a plain step */
    }
    g_swStepDir[0] = fwd[0]; g_swStepDir[1] = fwd[1];
    g_swStepLen = len;
    g_swStepDone = 0;
    StepAnimReady();
    if (len > 0.05f) atomic_store(&g_stepAnimNow, s_stepAnim);
    /* 0.1.33 (Yui: if the game only sends walk, send it too): her legs into the walk (jog past 2.5 m/s) for the step,
     * and idle after it, when she was standing still */
    g_stepSentWalk = 0;
    float mv[8], sl[7];
    uint32_t meE = atomic_load(&g_avatar);
    if (s_stepEvents && len > 0.05f && meE && SlideRecs(mv, sl) && sqrtf(mv[0] * mv[0] + mv[1] * mv[1]) < 0.5f)
    {
        SendAnim(meE, s_stepAnim > 2.5f ? 0x6337D460u : 0xF8B62730u);   /* jog / walk */
        g_stepSentWalk = 1;
    }
    g_swStepFrom = g_swStepLast = g_now;
}
static void StepFrame(void)
{
    if (!g_swStepFrom || !g_setPosition) return;
    uint32_t me = atomic_load(&g_avatar);
    if (!me || !g_alive || g_swStepDone >= g_swStepLen || g_now - g_swStepFrom > s_stepTime * 3)
    {
        g_swStepFrom = 0;
        atomic_store(&g_stepAnimNow, 0);
        if (g_stepSentWalk && me) SendAnim(me, 0xFF6F5373u);   /* idle */
        g_stepSentWalk = 0;
        return;
    }
    double dt = g_now - g_swStepLast;
    g_swStepLast = g_now;
    if (atomic_load(&g_hsSwingHit) && g_now - g_swStepFrom < s_stepTime * 3)
    {
        /* held still while her hit stop runs */
        unsigned long long t = GetTickCount64();
        int stopped = 0;
        for (int i = 0; i < HS_N; i++) if (atomic_load(&g_hsEnt[i]) == me && t < atomic_load(&g_hsUntil[i])) stopped = 1;
        if (stopped) { g_swStepFrom += dt; return; }
    }
    if (s_stepInput)
    {
        uintptr_t r = ActionRec(me);
        float dir[3] = {g_swStepDir[0], g_swStepDir[1], 0};
        if (r) hf->write(r + 0xA7AC8, dir, sizeof dir);
    }
    float d = fminf(g_swStepLen - g_swStepDone, g_swStepLen * (float)(dt / fmax(0.01, (double)s_stepTime)));
    float p[3];
    if (d <= 0 || !PlayerPose(p, NULL)) return;
    float from[3] = {p[0], p[1], p[2] + 1.0f}, dir[3] = {g_swStepDir[0], g_swStepDir[1], 0};
    float wall = RayWith(atomic_load(&g_unit), from, dir, d + 0.5f, 0, 0x80000009u, NULL);
    if (wall >= 0 && wall <= d + 0.5f)   /* a wall or an enemy right there */
    {
        g_swStepFrom = 0;
        atomic_store(&g_stepAnimNow, 0);
        if (g_stepSentWalk) SendAnim(me, 0xFF6F5373u);
        g_stepSentWalk = 0;
        return;
    }
    float q[3] = {p[0] + dir[0] * d, p[1] + dir[1] * d, p[2]};
    float top[3] = {q[0], q[1], q[2] + 1.0f}, down[3] = {0, 0, -1};
    float g = RayWith(atomic_load(&g_unit), top, down, 2.0f, 0, 0x80000009u, NULL);
    if (g >= 0 && g <= 2.0f) q[2] = top[2] - g;
    g_setPosition(NULL, me, q);
    g_swStepDone += d;
}
/* 0.1.32 (Yui: still a slide: see how the game makes her use the walk): her action record ([game+0x3326D20], 0x1238 a
 * Helldiver, its map at +0xF8) holds a direction at +0xA7AC8 that SlideUpdate and the movement read. Logged with her
 * velocity while she moves (input_watch); step_input writes her step's direction there each frame of the step. */
static uintptr_t ActionRec(uint32_t me)
{
    uintptr_t mgr = Pointer(game + 0x3326D20);
    uint32_t idx = 0;
    if (!mgr || !InManager(mgr + 0xE0, me, &idx)) return 0;
    return mgr + 0x1238ull * idx;
}
static void InputWatchFrame(void)
{
    static double next;
    static unsigned told;
    uint32_t me = atomic_load(&g_avatar);
    if (!s_inputWatch || !me || g_now < next || told >= 120) return;
    next = g_now + 0.25;
    uintptr_t r = ActionRec(me);
    float a[16], mv[8], sl[7];
    if (!r || !ReadAt(r + 0xA7AC0, a, sizeof a)) return;
    int have = SlideRecs(mv, sl);
    float sp = have ? sqrtf(mv[0] * mv[0] + mv[1] * mv[1]) : -1;
    static float lastA[16];
    if (!memcmp(a, lastA, sizeof a) && sp < 0.3f) return;
    memcpy(lastA, a, sizeof a);
    told++;
    Log("input watch: speed %.2f; +A7AC0: %.2f %.2f | %.2f %.2f %.2f | %.2f %.2f %.2f %.2f | %.2f %.2f %.2f %.2f | %.2f %.2f %.2f", (double)sp, a[0], a[1], a[2], a[3], a[4],
        a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15]);
}
/* 0.1.41 (Yui: see how the game makes the saw chew, so the arc's grind blends in): her running swing's ability record
 * (the ability manager [game+0x3326640], 0xE0 a record) logged every frame of a swing (ability_watch), with her saw's
 * hits marked: the bite's own speed, phase and timer fields */
static int s_abilityWatch = 1;
static void AbilityWatchFrame(void)
{
    static unsigned lines;
    static uint8_t last[0x60];
    static unsigned lastHits;
    uint32_t me = atomic_load(&g_avatar);
    if (!s_abilityWatch || !me || lines >= 900) return;
    uintptr_t mgr = Pointer(game + 0x3326640), recs;
    uint32_t idx = 0;
    if (!InManager(mgr, me, &idx) || !(recs = Pointer(mgr + 0x38))) return;
    uint8_t r[0x60];
    if (!ReadAt(recs + 0xE0ull * idx, r, sizeof r)) return;
    if (!r[0x10]) { memset(last, 0, sizeof last); return; }
    unsigned hits = atomic_load(&g_sawHitTick);
    if (!memcmp(r, last, sizeof r) && hits == lastHits) return;
    memcpy(last, r, sizeof r);
    char line[600];
    int k = snprintf(line, sizeof line, "ability %u%s:", *(uint32_t*)r, hits != lastHits ? " HIT" : "");
    lastHits = hits;
    for (int i = 1; i < 0x60 / 4 && k < (int)sizeof line - 24; i++)
    {
        uint32_t w = ((uint32_t*)r)[i];
        float f;
        memcpy(&f, &w, 4);
        if (w == 0) k += snprintf(line + k, sizeof line - k, " 0");
        else if (fabsf(f) > 1e-4f && fabsf(f) < 1e5f) k += snprintf(line + k, sizeof line - k, " %.3f", (double)f);
        else k += snprintf(line + k, sizeof line - k, " #%X", w);
    }
    lines++;
    Log("%s", line);
}
/* 0.1.45 (Yui: swarms like the Terminids shred her: a melee hit should stagger the rest around her and make them
 * stumble back): a swing's first hit (and the arc's) staggers every other living enemy within sweep m of her (the game's
 * small stun) and pushes the lighter ones (sweep_max_hp health or less) sweep_push m straight away from her over
 * 0.2 s, placed each frame on the ground, short of walls */
#define SW_N 24
static struct { uint32_t e; float from[3], dir[2]; double t0; } g_sw[SW_N];
static void SweepFrame(void)
{
    for (int i = 0; i < SW_N; i++)
    {
        uint32_t e = g_sw[i].e;
        if (!e) continue;
        double t = (g_now - g_sw[i].t0) / 0.2;
        if (t >= 1 || !Alive(e) || !g_setPosition || !Walks(e) || !QueryIdle()) { g_sw[i].e = 0; continue; }
        float k = (float)(1 - (1 - t) * (1 - t)) * s_sweepPush;   /* fast, then easing */
        float p[3] = {g_sw[i].from[0] + g_sw[i].dir[0] * k, g_sw[i].from[1] + g_sw[i].dir[1] * k, g_sw[i].from[2]};
        float g = GroundUnder(p[0], p[1], p[2] + 1.0f, e);
        if (isfinite(g)) p[2] = g + 0.02f;
        g_setPosition(NULL, e, p);
    }
}
static void Sweep(uint32_t hit)
{
    float me[3], fwd[2];
    if (s_sweep <= 0 || !Me(me, fwd)) return;
    /* 0.1.46 (Yui: the game has its own stagger and stumble; the stun holds them in place): a Hellpod landing's push
     * (explosion 123, sweep m wide), set off at her feet as one of her own blasts */
    if (s_sweepMode == 1 && g_sweepBlast)
    {
        /* 0.1.47: HellForge won't spawn an added explosion on its own (its packages aren't in the catalogue), so a
         * round of hers carries it: shot straight down at her feet, the push goes off where it lands */
        KbOwn(me);
        int r = 0, how = 0;
        if (g_sweepRound && hf->spawn_projectile)
        {
            float from[3] = {me[0], me[1], me[2] + 0.6f}, down[3] = {0, 0, -1};
            r = hf->spawn_projectile(self, g_sweepRound, from, down);
            how = 1;
        }
        if (!r) { r = hf->spawn_explosion(self, HF_EXPLOSION_REINFORCEMENT_LANDING_PUSH, me); how = 2; }
        static unsigned toldB;
        if (toldB++ < 12) Log("sweep: the landing push around her, %.1f m, by %s (%d)", (double)s_sweep, how == 1 ? "her round" : "the vanilla push", r);
        return;
    }
    int n = 0, pushed = 0;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        float p[3];
        if (!e || e == hit || e == atomic_load(&g_held) || e == g_tossE || !Alive(e) || !EntityPos(e, p)) continue;
        float dx = p[0] - me[0], dy = p[1] - me[1], d2 = dx * dx + dy * dy;
        if (d2 > s_sweep * s_sweep || fabsf(p[2] - me[2]) > 2.5f) continue;
        hf->apply_status(self, e, HF_STATUS_STUN_SMALL, 100);
        n++;
        int32_t hp = 0;
        uint32_t life = 0;
        if (s_sweepPush <= 0 || !HealthOf(e, &hp, &life) || hp > (int32_t)s_sweepMaxHp) continue;
        float len = sqrtf(d2);
        float dir[2] = {len > 0.1f ? dx / len : fwd[0], len > 0.1f ? dy / len : fwd[1]};
        /* short of a wall behind it */
        float from[3] = {p[0], p[1], p[2] + 0.8f}, d3[3] = {dir[0], dir[1], 0};
        float wall = RayWith(UnitOf(e), from, d3, s_sweepPush + 0.4f, 0, 0x80000009u, NULL);
        if (wall >= 0 && wall <= s_sweepPush + 0.4f) continue;
        for (int i = 0; i < SW_N; i++)
            if (!g_sw[i].e || g_sw[i].e == e) { g_sw[i].e = e; memcpy(g_sw[i].from, p, sizeof p); g_sw[i].dir[0] = dir[0]; g_sw[i].dir[1] = dir[1]; g_sw[i].t0 = g_now; pushed++; break; }
    }
    static unsigned told;
    if (n && told++ < 12) Log("sweep: %d staggered around her, %d pushed back", n, pushed);
}
static void HitStopFrame(void)
{
    uint32_t t = atomic_exchange(&g_hsTarget, 0), me = atomic_load(&g_avatar);
    if (!t || !me) return;
    Sweep(t);
    double s = atomic_load(&g_hsPs) ? s_hitstopPs : s_hitstop;
    /* 0.1.40 (Yui: the arc should stop and grind like the saw's own hits): the arc's first hit holds her swing
     * arc_grind s while her hit volume keeps grinding */
    if (g_arcOff && g_volOn && g_now >= g_arcOn && s_arcGrind > s)
    {
        s = s_arcGrind;
        if (g_arcOff < g_now + s_arcGrind + 0.05) g_arcOff = g_now + s_arcGrind + 0.05;
    }
    if (s <= 0) return;
    HitStop(me, s);
    if (Alive(t)) HitStop(t, s * 1.5);   /* the one hit a little longer */
}

/* ---- X and C ------------------------------------------------------------------------------------------------------ */
static void XPress(void)
{
    if (g_xOn) { Log("Chainsaw Extension Module: already on"); return; }
    if (g_now < g_xReadyAt) { Log("Chainsaw Extension Module: %.0f s of charge left", g_xReadyAt - g_now); return; }
    g_xOn = 1;
    g_xCasts++;
    Log("Chainsaw Extension Module: on until she falls (melee x%.1f, %.0f%% less damage taken)", (double)s_xMult, (double)(s_xTaken * 100));
}
static void KbOwn(const float at[3])
{
    unsigned k = g_ownNext++ % KB_OWN_SLOTS;
    memcpy(g_ownPos[k], at, 12);
    atomic_store(&g_ownEmp[k], 0);
    atomic_store(&g_ownMs[k], GetTickCount64());
}
static void Pay(float share)
{
    int32_t hp = 0, max = MaxHealth();
    uint32_t life = 0;
    if (share <= 0 || max <= 0 || !HealthOf(atomic_load(&g_avatar), &hp, &life) || hp <= 1) return;
    int32_t want = hp - (int32_t)floor(max * (double)share + 0.5);
    if (want < 1) want = 1;
    if (want >= hp) return;
    uintptr_t r = HealthRec(atomic_load(&g_avatar));
    int32_t under = want > 1 ? want - 1 : want;
    if (!r || hf->write(r + 20, &under, 4)) { Log("Boiling Burst: her health could not be written: no price"); return; }
    if (want > 1) hf->heal(self, 1.0f);   /* the game's own change, which its HUD follows (Destroyer's) */
}
static void CPress(void)
{
    if (g_cUntil > g_now) { Log("Boiling Burst: still running (%.0f s)", g_cUntil - g_now); return; }
    if (g_cLeft > 0) { Log("Boiling Burst: %.0f s of cooldown left", g_cLeft); return; }
    g_cStart = g_now;
    g_cUntil = g_now + s_cSeconds;
    g_cBlasted = 0;
    g_cLeft = s_cCd;
    g_cCasts++;
    Log("Boiling Burst: %.0f s, up to +%.0f%%; full heat in it calls the shells (heat x%.1f faster)", (double)s_cSeconds, (double)(s_cRamp * 100),
        (double)s_cHeatBonus);
}
/* 0.1.15 (Yui: the blast too small, and it hurt her): nine shells of the 380mm barrage (c_shell) in front of her, three
 * rows of three rippling outward a row at a time, called when her saw reaches full heat while Boiling Burst runs (she is
 * sawing something tougher than the saw); each shell's spot is one of her own blasts (they spare her), and the damage
 * event of an explosion near one of them is cancelled on her too. */
static int g_rowNext = 3;   /* 0.1.16: 3 = none due (0 fired three rows at the world's origin as a mission began) */
static double g_rowAt;
static float g_rowFrom[3], g_rowDir[2];
static void Shells(int row)
{
    float side[2] = {-g_rowDir[1], g_rowDir[0]}, d = s_cRowFirst + s_cRowStep * row;
    for (int k = -1; k <= 1; k++)
    {
        float p[3] = {g_rowFrom[0] + g_rowDir[0] * d + side[0] * s_cSpread * k, g_rowFrom[1] + g_rowDir[1] * d + side[1] * s_cSpread * k, g_rowFrom[2]};
        uint32_t mu = atomic_load(&g_unit);
        float top[3] = {p[0], p[1], p[2] + 6}, down[3] = {0, 0, -1};
        float g = RayWith(mu, top, down, 20, 0, 0x80000009u, NULL);
        if (g >= 0 && g <= 20) p[2] = top[2] - g;   /* on the ground there */
        KbOwn(p);
        int r = hf->spawn_explosion(self, (uint32_t)s_cShell, p);
        static unsigned told;
        if (told++ < 30) Log("Boiling Burst: shell row %d (%d)", row + 1, r);
    }
}
static void CFrame(void)
{
    double ramp = 0;
    if (g_cUntil > g_now)
    {
        ramp = s_cRamp * fmin(1, (g_now - g_cStart) / fmax(0.1, (double)s_cSeconds * 0.9));
        if (!g_cBlasted && g_heat >= 0.999)
        {
            g_cBlasted = 1;
            Pay(s_cCost);
            float fwd[2];
            if (Me(g_rowFrom, fwd))
            {
                g_rowDir[0] = fwd[0];
                g_rowDir[1] = fwd[1];
                g_rowNext = 0;
                g_rowAt = g_now;
                Log("Boiling Burst: full heat: the shells");
            }
        }
    }
    if (g_rowNext < 3 && g_cBlasted && g_now >= g_rowAt)
    {
        Shells(g_rowNext++);
        g_rowAt = g_now + s_cRowDelay;
    }
    atomic_store(&g_cRampPct, (int)(ramp * 1000));
}
/* an explosion's damage on her near one of her own blasts of the last 2 s: none */
static int NearOwnBlast(const float at[3])
{
    unsigned long long now = GetTickCount64();
    for (int i = 0; i < KB_OWN_SLOTS; i++)
    {
        unsigned long long t = atomic_load(&g_ownMs[i]);
        if (t && now - t < 2000 && Dist2(at, g_ownPos[i]) < 30.0f * 30.0f) return 1;
    }
    return 0;
}

/* ---- hits -------------------------------------------------------------------------------------------------------- */
/* her chainsaw pierces saw_ap more (the hit's penetration by angle, +0x9C, put back after: Ascalon's way) */
static void HitBefore(KbHitCall* c)
{
    if (c->kind != KB_HIT_CALC || s_sawAp <= 0 || !atomic_load(&g_sawHeld)) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t h[HIT_SIZE];
    if (!me || !ReadAt((uintptr_t)c->hit, h, sizeof h)) return;
    uint32_t kind = Word(h), target = Word(h + 0x20), dealer = Word(h + 0x80);
    if (kind < 5 || kind > 7 || !target || target == me || dealer != me) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = fminf(10, c->saved[k] + s_sawAp);
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
}
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (d->amount <= 0) return;
    if (d->kind == 4 && NearOwnBlast(d->position)) { e->cancel = 1; return; }   /* her own shells */
    double mult = 1;
    if (g_xOn) mult *= 1 - s_xTaken;
    int ramp = atomic_load(&g_cRampPct);
    if (ramp > 0) mult /= 1 + ramp / 1000.0;
    if (mult < 0.999) ScaleDamage(d, mult);
    /* Emergency Defibrillation: the floor while it holds, or its once-a-life save */
    int32_t hp = 0, max = MaxHealth();
    uint32_t life = 0;
    if (max <= 0 || !HealthOf(me, &hp, &life)) return;
    int floor_ = atomic_load(&g_defibFloor);
    if (floor_ > 0)
    {
        if (hp - d->amount < floor_) { if (hp <= floor_) e->cancel = 1; else d->amount = hp - floor_; }
        return;
    }
    if (!g_defibUsed && hp - d->amount < max * (double)s_defibBelow)
    {
        g_defibUsed = 1;
        int32_t to = (int32_t)(max * (double)s_defibTo);
        e->cancel = 1;
        atomic_store(&g_defibFloor, to);
        atomic_store(&g_defibPending, to > hp ? to - hp : 0);
    }
}
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (e->cancel || d->amount <= 0 || !me || d->target == me) return;
    uint32_t held = atomic_load(&g_held);
    if (held && d->target == held)   /* 0.1.17: every hit on it, whoever's (the saw's first ones were not known as hers) */
    {
        /* 0.1.16 (Yui: the grab killed all it touched): the running chainsaw grinds the held one many times a frame, and
         * its first hits came before her hits were known as hers (the saw's full damage). Now every melee hit on the held
         * one is paced: grab_damage in all over grab_time, the rest cancelled; the end for a small or medium one. */
        /* 0.1.18 (Yui: hold only; a toss animation will deal the damage later): the grab's first hit deals grab_damage
         * (1), every other hit on the held one is cancelled; the end kills only one of grab_kill_cap health or less (0:
         * none) */
        int32_t hp = 0;
        uint32_t life = 0;
        if (s_grabKillCap > 0 && atomic_load(&g_grabFinish) && HealthOf(held, &hp, &life) && hp > 0 && hp <= (int32_t)s_grabKillCap) { d->amount = hp + 1; return; }
        if (atomic_exchange(&g_grabDealt, 1) || s_grabDamage < 1) { e->cancel = 1; return; }
        d->amount = (int32_t)s_grabDamage;
        return;
    }
    if (!MineHit(d)) return;
    float mePos[3];
    int melee = (d->kind == 5 || d->kind == 6 || d->kind == 7) && PlayerPose(mePos, NULL) && Dist2(d->position, mePos) < 6.0f * 6.0f;
    if (!melee) return;
    NoteTarget(d);
    atomic_fetch_add(&g_sawHitTick, 1);
    /* 0.1.30: hit stop on a swing's first hit (and a Power Strike's), from the game thread */
    if (!atomic_exchange(&g_hsSwingHit, 1)) { atomic_store(&g_hsTarget, d->target); atomic_store(&g_hsPs, atomic_load(&g_psOn)); }
    double mult = 1;
    if (atomic_load(&g_sawHeld))
    {
        double heat = atomic_load(&g_heatPct) / 1000.0;
        mult *= s_sawDamage * (s_heatLow + (s_heatHigh - s_heatLow) * heat);
        g_lastSawHit = g_now;   /* (the game thread reads it: a double written whole is fine for a hint) */
        g_sawHits++;
    }
    if (atomic_load(&g_psOn))
    {
        mult *= s_psMult;
        g_psHits++;
        int seen = 0, slot = -1;
        for (int i = 0; i < 8; i++) { uint32_t t = atomic_load(&g_psTargets[i]); if (t == d->target) seen = 1; if (!t && slot < 0) slot = i; }
        if (!seen && slot >= 0) { atomic_store(&g_psTargets[slot], d->target); hf->apply_status(self, d->target, HF_STATUS_STUN_SMALL, 100); }
    }
    if (g_xOn) mult *= s_xMult;
    int ramp = atomic_load(&g_cRampPct);
    if (ramp > 0) mult *= 1 + ramp / 1000.0;
    if (fabs(mult - 1) > 0.001) ScaleDamage(d, mult);
}

/* ---- events ------------------------------------------------------------------------------------------------------ */
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    DropFoe(k->victim);
    if (k->victim == g_lastTarget) g_lastTarget = 0;
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void OnHeld(HfMod* mod, const HfEventInfo* info, void* user)
{
    OnWeapon(mod, info, user);
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar == atomic_load(&g_avatar)) atomic_store(&g_sawHeld, w->entity && g_saw && w->entity == g_saw);
}
static void OnHeal(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfHealEvent* h = (const HfHealEvent*)info;
    if (h->max_health > 0 && h->max_health < 1000000) g_maxHp = h->max_health;
}
static void Reset(const char* why);
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (info->kind == HF_ON_PLAYER_SPAWN)
    {
        if (p->entity && p->entity != atomic_load(&g_avatar)) { atomic_store(&g_avatar, p->entity); g_avatarNet = 0; }
        g_alive = 1;
        g_xOn = 0;
        g_xReadyAt = g_now + s_xCharge;
        g_defibUsed = 0;
        g_maxHp = 0;
        LearnNet();
    }
    else
    {
        g_alive = 0;
        g_xOn = 0;
        g_cUntil = 0;
        atomic_store(&g_defibFloor, 0);
        GrabRelease("she is down");
        SawAbort("she is down");
        atomic_store(&g_sawHeld, 0);
    }
}

static void Reset(const char* why)
{
    int start = !strcmp(why, "mission start");
    if (start) KitDecide();
    Body(start);
    if (g_swings || g_dodges)
        Log("%s: %u swings (%u Power Strikes, %u of their hits), %u saw hits; %u dodges, %u perfect, %u grabs (%u killed); X %u, C %u; Defibrillation %u; her swings on %u times",
            why, g_swings, g_psSwings, g_psHits, g_sawHits, g_dodges, g_perfect, g_grabs, g_grabKills, g_xCasts, g_cCasts, g_defibs, g_swOns);
    if (g_raisedUntil) { CrouchSpeeds(0); g_raisedUntil = 0; }
    SlideUntune();
    if (g_tossE) TossLand("mission over");
    if (g_quickRes) { TossQuick(g_quickRes, 0); g_quickRes = 0; g_quickOffAt = 0; }
    g_tossStowed = 0;
    g_tossBackAt = 0;
    GrabRelease(why);
    SawAbort(why);
    SwingSwap(0);
    memset(g_wGone, 0, sizeof g_wGone);
    g_wSwapAt = 0;
    atomic_store(&g_sawHeld, 0);
    g_heat = 0;
    g_xOn = 0;
    g_xReadyAt = g_now + s_xCharge;
    g_cLeft = g_cUntil = 0;
    g_defibUsed = 0;
    g_defibUntil = 0;
    atomic_store(&g_defibFloor, 0);
    g_swings = g_psSwings = g_psHits = g_sawHits = g_dodges = g_perfect = g_grabs = g_grabKills = g_defibs = g_cCasts = g_xCasts = g_swOns = 0;
    g_lastTarget = 0;
    if (start) { g_avatarNet = 0; if (g_sawEntity && SawPackage() == 0) Log("her chainsaw: the CQC-9's package was not found: Z can't give it"); }
    memset(g_foe, 0, sizeof g_foe);
    memset(g_foeRes, 0, sizeof g_foeRes);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gameSize = 0, exeSize = 0;
    uintptr_t g = hf->module_base("game.dll", &gameSize), x = hf->module_base("helldivers2.exe", &exeSize);
    if (!g || !x || gameSize != 74727424u || exeSize != 60719104u) { Log("REFUSED: the game's modules are not build " BUILD "'s: her kit stays off"); return; }
    game = g;
    exe = x;
    kb_hit_taken = HitTaken;
    kb_hit_before = HitBefore;
    HitsInstall("her i-frames and her chainsaw's bite");
    KbWorldInstall();
    WieldPins();
    FreezeInstall();
    NoCollideInstall();
    VolumeReady();
    if (hf->code_matches(game + 0xA50890, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 54 41 55 41 56 41 57") &&
        !hf->hook(self, game + 0xA50890, (void*)DiveDetour, (void**)&s_dive)) {}
    else Log("the dodge: off (the dive's code is not the reviewed one)");
    if (hf->code_matches(game + 0xA722E0, "48 89 5c 24 10 48 89 6c 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57") &&
        hf->code_matches(game + 0xA71200, "48 83 ec 08 8b 41 0c 3b 05 4f 2a a1 02 0f 84 ce 00 00 00 3b 05 07 2a a1") &&
        hf->code_matches(game + 0xA710C0, "48 83 ec 08 8b 41 0c 3b 05 8f 2b a1 02 75 07 32 c0 48 83 c4 08 c3 3b 05"))
    {
        s_slideStart = (SlideFn)(game + 0xA722E0);
        if (hf->hook(self, game + 0xA722E0, (void*)SlideStartDetour, (void**)&o_slideStart)) Log("slide watch: SlideStart could not be hooked");
        s_canSlide = (SlideAskFn)(game + 0xA71200);
        s_isSliding = (SlideAskFn)(game + 0xA710C0);
    }
    else Log("the game's slide: not the reviewed code: her own stepped slide");
    if (hf->code_matches(game + 0x7CB610, "44 89 4c 24 20 44 89 44 24 18 53 55 56 57 41 55 41 56 41 57 48 81 ec a0")) s_interrupt = (InterruptFn)(game + 0x7CB610);
    else Log("the dodge: the ability interrupt is not the reviewed code: a swing just before a dodge carries on");
    s_node = (NodeFn)hf_fn_UnitNode(self);
    s_hasNode = hf_fn_UnitHasNode(self);
    if (!s_hasNode && hf->code_matches(x + 0x1FE590, "40 53 48 83 EC 20 8B DA E8 23 F3 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10")) s_hasNode = (HfFn_UnitHasNode)(x + 0x1FE590);
    if (!s_node && hf->code_matches(x + 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 D3 F2 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44")) s_node = (NodeFn)(x + 0x1FE5E0);
    if (hf->code_matches(game + 0x808AD0, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 57 48 83 ec 30")) g_animSet = (AnimSetVariableFn)(game + 0x808AD0);
    Log("ready: her chainsaw on %s, Chainsaw Extension Module on %s, Boiling Burst on %s; the dodge %s; the grab %s; heat's swing speed %s",
        s_keys[0].label, s_keys[1].label, s_keys[2].label, s_dodge ? "replaces the dive" : "off (dodge 0)", g_animReady && g_abilityReady && s_node ? "ready" : "partly off",
        g_animSet ? "ready" : "off");
}

/* ---- for a HUD (layout version 1) ------------------------------------------------------------------------------- */
typedef struct BlazeHud
{
    uint32_t version, in_mission;
    float cd[3], cd_max[3];     /* her chainsaw (0), X's charge, Boiling Burst */
    uint32_t saw_held, x_on, c_on;
    float heat, c_in, counter_in;
    uint32_t keys[3];
    char key_label[3][24];
} BlazeHud;
static BlazeHud g_hud = {1};
HF_MOD_EXPORT BlazeHud* blaze_hud_state(void)
{
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    g_hud.cd[0] = 0;
    g_hud.cd_max[0] = 1;
    g_hud.cd[1] = g_xOn ? 0 : (float)fmax(0, g_xReadyAt - g_now);
    g_hud.cd_max[1] = s_xCharge > 0 ? s_xCharge : 1;
    g_hud.cd[2] = (float)fmax(0, g_cLeft);
    g_hud.cd_max[2] = s_cCd > 0 ? s_cCd : 1;
    g_hud.saw_held = (uint32_t)atomic_load(&g_sawHeld);
    g_hud.x_on = (uint32_t)g_xOn;
    g_hud.c_on = g_cUntil > g_now;
    g_hud.heat = (float)g_heat;
    g_hud.c_in = (float)fmax(0, g_cUntil - g_now);
    unsigned long long now = GetTickCount64(), until = atomic_load(&g_counterUntilMs);
    g_hud.counter_in = until > now ? (float)(until - now) / 1000.0f : 0;
    for (int i = 0; i < 3; i++) { g_hud.keys[i] = (uint32_t)s_keys[i].vk; memcpy(g_hud.key_label[i], s_keys[i].label, sizeof g_hud.key_label[i]); }
    return &g_hud;
}
static atomic_int g_bindPress;
HF_MOD_EXPORT int blaze_input(unsigned version, int skill)
{
    if (version != 1) return 0;
    if (skill >= 1 && skill <= 3) atomic_fetch_or(&g_bindPress, 1 << (skill - 1));
    return 1;
}
HF_MOD_EXPORT int blaze_key(unsigned version, int skill, int* vk, int* mods)
{
    if (version != 1 || skill < 1 || skill > 3 || !vk || !mods) return 0;
    *vk = s_keys[skill - 1].vk;
    *mods = s_keys[skill - 1].mods;
    return 1;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission || !game || !kb_kit_on) { if (g_swOn) SwingSwap(0); return; }
    MyItems();
    HookTrigger();
    {
        uint8_t d[24];
        uint32_t av = atomic_load(&g_avatar);
        atomic_store(&g_unit, av && Descriptor(av, d) && Quad(d) == AVATAR ? Word(d + 12) : 0);
    }
    SwFind();
    g_cLeft = fmax(0, g_cLeft - dt);
    /* keys */
    static int prev[3], armed[3];
    static double downAt[3];
    int focused = Focused();
    int mods = focused ? ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? KM_SHIFT : 0) | ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? KM_CTRL : 0) |
                         ((GetAsyncKeyState(VK_MENU) & 0x8000) ? KM_ALT : 0) : 0;
    int presses = atomic_exchange(&g_bindPress, 0);
    for (int i = 0; i < 3; i++)
    {
        int own = s_keys[i].vk == VK_SHIFT ? KM_SHIFT : s_keys[i].vk == VK_CONTROL ? KM_CTRL : s_keys[i].vk == VK_MENU ? KM_ALT : 0;
        int down = focused && (GetAsyncKeyState(s_keys[i].vk) & 0x8000) != 0 && (mods & ~own) == s_keys[i].mods;
        static unsigned long long fired[3];
        int press = (presses >> i & 1);
        if (own)
        {
            if (down && !prev[i]) { armed[i] = 1; downAt[i] = g_now; }
            if (!down && prev[i] && armed[i] && g_now - downAt[i] < 0.6) press = 1;
            if (!down) armed[i] = 0;
        }
        else if (down && !prev[i]) { press = 1; for (int j = 0; j < 3; j++) armed[j] = 0; }
        if (press && GetTickCount64() - fired[i] > 300 && g_alive && atomic_load(&g_avatar) && (fired[i] = GetTickCount64(), 1))
        {
            if (i == 0) ZPress();
            else if (i == 1) XPress();
            else CPress();
        }
        prev[i] = down;
    }
    /* Defibrillation's heal and its hold */
    int heal = atomic_exchange(&g_defibPending, 0);
    if (heal > 0 || (atomic_load(&g_defibFloor) > 0 && !g_defibUntil))
    {
        if (heal > 0) hf->heal(self, (float)heal);
        if (!g_defibUntil) { g_defibUntil = g_now + s_defibHold; g_defibs++; Log("Emergency Defibrillation: healed to %.0f%%, held there %.0f s", (double)(s_defibTo * 100), (double)s_defibHold); }
    }
    if (g_defibUntil && g_now >= g_defibUntil) { g_defibUntil = 0; atomic_store(&g_defibFloor, 0); }
    History();
    if (s_dodge) DodgeFrame();
    SlideSpeedFrame();
    WatchFrame();
    SawFrame();
    SwingSwap(atomic_load(&g_sawHeld) && g_alive);
    SwingFrame();
    StepFrame();
    SweepFrame();
    CurveFrame();
    RootProbeFrame();
    ArcFrame();
    AbilityWatchFrame();
    HitStopFrame();
    InputWatchFrame();
    SlideGrabFrame();
    GrabFrame();
    TossFrame();
    TossBackFrame();
    SelWatchFrame();
    EventLogFrame();
    HeatFrame(dt);
    SpeedFrame();
    CFrame();
}

/* ---- settings read and set by name (the options screen, the Mod Options Menu) ------------------------------------- */
static const KbOption kOptions[] = {
    {"saw_damage", &s_sawDamage, NULL}, {"saw_ap", &s_sawAp, NULL}, {"heat_low", &s_heatLow, NULL}, {"heat_high", &s_heatHigh, NULL},
    {"heat_speed", &s_heatSpeed, NULL}, {"swing_speed", &s_swingSpeed, NULL}, {"heat_fill", &s_heatFill, NULL}, {"heat_wait", &s_heatWait, NULL}, {"heat_drain", &s_heatDrain, NULL},
    {"swing_swap", NULL, &s_swingSwap}, {"swing_legs", NULL, &s_swingLegs}, {"dodge", NULL, &s_dodge}, {"game_slide", NULL, &s_gameSlide}, {"slide_boost", &s_slideBoost, NULL}, {"cancel_swing", NULL, &s_cancelSwing}, {"slide_hold", &s_slideHold, NULL}, {"slide_extra", &s_slideExtra, NULL}, {"slide_push", &s_slidePush, NULL}, {"slide_speed", &s_slideSpeed, NULL}, {"slide_time", &s_slideTime, NULL}, {"dodge_speed", &s_dodgeSpeed, NULL}, {"dodge_time", &s_dodgeTime, NULL},
    {"iframes", &s_iframes, NULL}, {"counter_window", &s_counter, NULL}, {"step", &s_step, NULL}, {"step_curve", NULL, &s_stepCurve}, {"step_speed", &s_stepSpeed, NULL}, {"arc_start", &s_arcStart, NULL}, {"arc_end", &s_arcEnd, NULL}, {"arc_grind", &s_arcGrind, NULL}, {"sweep", &s_sweep, NULL}, {"sweep_mode", NULL, &s_sweepMode}, {"sweep_push", &s_sweepPush, NULL}, {"sweep_max_hp", &s_sweepMaxHp, NULL}, {"arc_bite", NULL, &s_arcBite}, {"toss_from_hand", NULL, &s_tossFromHand}, {"step_scale", &s_stepScale, NULL}, {"step_input", NULL, &s_stepInput}, {"step_events", NULL, &s_stepEvents}, {"input_watch", NULL, &s_inputWatch}, {"step_anim", &s_stepAnim, NULL}, {"step_time", &s_stepTime, NULL}, {"step_reach", &s_stepReach, NULL}, {"hitstop", &s_hitstop, NULL}, {"hitstop_ps", &s_hitstopPs, NULL}, {"grab_reach", &s_grabReach, NULL}, {"grab_contact", &s_grabContact, NULL}, {"toss", NULL, &s_toss}, {"toss_after", &s_tossAfter, NULL}, {"toss_lift", &s_tossLift, NULL}, {"toss_release", &s_tossRelease, NULL}, {"toss_speed", &s_tossSpeed, NULL}, {"toss_range", &s_tossRange, NULL}, {"toss_blast", NULL, &s_tossBlast}, {"toss_collide", &s_tossCollide, NULL}, {"toss_lift_late", NULL, &s_tossLiftLate}, {"toss_stow", NULL, &s_tossStow}, {"toss_stow_slide", NULL, &s_tossStowSlide}, {"toss_switch", &s_tossSwitch, NULL}, {"grab_on_swing", NULL, &s_grabOnSwing}, {"grab_damage", &s_grabDamage, NULL},
    {"grab_time", &s_grabTime, NULL}, {"grab_kill_cap", &s_grabKillCap, NULL}, {"ps_every", &s_psEvery, NULL}, {"ps_mult", &s_psMult, NULL},
    {"x_charge", &s_xCharge, NULL}, {"x_mult", &s_xMult, NULL}, {"x_taken", &s_xTaken, NULL},
    {"c_cooldown", &s_cCd, NULL}, {"c_seconds", &s_cSeconds, NULL}, {"c_ramp", &s_cRamp, NULL}, {"c_cost", &s_cCost, NULL}, {"c_heat_bonus", &s_cHeatBonus, NULL},
    {"c_row_first", &s_cRowFirst, NULL}, {"c_row_step", &s_cRowStep, NULL}, {"c_spread", &s_cSpread, NULL}, {"c_row_delay", &s_cRowDelay, NULL},
    {"defib_below", &s_defibBelow, NULL}, {"defib_to", &s_defibTo, NULL}, {"defib_hold", &s_defibHold, NULL},
    {"hp_mult", &s_hpMult, NULL}, {"stamina_mult", &s_staminaMult, NULL},
};
HF_MOD_EXPORT int blaze_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int blaze_option_set(const char* name, double value) { return OptionSet(name, value); }

#include "kit_options.h"
static const KbOpSkill kSkills[] = {
    {0, "HER CHAINSAW", "Press to take her chainsaw in hand, press again to give her support weapon back. Its hits deal {saw_damage} x the "
        "CQC-9's and pierce more armour. It heats up while it keeps hitting: from {heat_low} x to {heat_high} x damage and up to "
        "{heat_speed%} faster swings in {heat_fill} s, cooling once she stops. Unlimited fuel, and her own swing."},
    {1, "CHAINSAW EXTENSION MODULE", "Ready {x_charge} s after she lands. Once on, it stays on until she falls: her melee deals "
        "{x_mult} x damage and she takes {x_taken%} less."},
    {2, "BOILING BURST", "For {c_seconds} s her melee damage and damage resistance climb up to +{c_ramp%}. If her chainsaw reaches full heat "
        "in it, nine 380mm shells fall in front of her, three rows of three rippling outward; they never hurt her. Cooldown {c_cooldown} s."},
    {-1, "DODGE AND COUNTER", "Her dive is a slide. A hit in its first {iframes} s does nothing and opens a {counter_window} s window: a "
        "melee swing in it grabs the enemy in front of her and saws it, {grab_damage} damage; a small or medium one dies."},
    {-1, "POWER STRIKE", "Every {ps_every}rd swing hits for {ps_mult} x and staggers."},
    {-1, "EMERGENCY DEFIBRILLATION", "Once a life, a hit taking her under {defib_below%} of her health heals her to {defib_to%} instead, "
        "and for {defib_hold} s she can't drop under that."},
};
#include "kit_icon.h"
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    RosterJoin("blaze", "Blaze");
    kb_ini = "blaze.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    /* her body: Arknights rules, no T-Doll Hellbomb (Ascalon's) */
    s_hpMult = 1.0f;
    s_staminaMult = 1.2f;
    s_hellbomb = 0;
    KB_SETTINGS(kSettings);
    KB_OPTIONS(kOptions);
    kb_damage_taken = DamageTaken;
    kb_damage_dealt = DamageDealt;
    LoadSettings();
    {
        HfExplosion sw = {sizeof sw};
        sw.base = HF_EXPLOSION_REINFORCEMENT_LANDING_PUSH;
        sw.name = "yui/blaze/sweep";
        sw.inner_radius = s_sweep * 0.75f;   /* 0.1.49: full strength out to 3/4 of it */
        sw.outer_radius = s_sweep;
        sw.shockwave_radius = s_sweep;
        g_sweepBlast = s_sweep > 0 && api->add_explosion ? api->add_explosion(mod, &sw) : 0;
        if (g_sweepBlast && api->add_projectile)
        {
            HfProjectile pr = {sizeof pr};
            pr.base = HF_PROJECTILE_AR23_LIBERATOR;
            pr.name = "yui/blaze/sweep_round";
            pr.impact_explosion = g_sweepBlast;
            pr.expiry_explosion = g_sweepBlast;
            g_sweepRound = api->add_projectile(mod, &pr);
        }
    }
    kb_op_skills = kSkills;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Arknights' Centurion Guard of Rhodes Island. A chainsaw, and the nerve to stand in front with it.";
    kb_op_portrait = kOpIcon;
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "blaze", "Blaze", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, s_optionsKey);
    api->log(mod, "Blaze %s: keys %s / %s / %s (her chainsaw, Chainsaw Extension Module, Boiling Burst)", VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label);
    if (s_badKey) api->log(mod, "blaze.ini: a key could not be read (bits %d: s1, s2, s3); its default stays", s_badKey);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* her chainsaw: a CQC-9 Defoliation Tool of the game's own, told from any other by its entity (0.1.1's entity copy
     * crashed the game as it spawned: HellForge could not copy one of its components, 54) */
    g_sawEntity = HF_ENTITY_CQC9_DEFOLIATION_TOOL;
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) &&
             api->subscribe(mod, HF_ON_HEAL, OnHeal, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Blaze stays off");
    return 0;
}
