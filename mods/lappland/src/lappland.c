/* Lappland (yui.lappland): Lappland the Decadenza's kit from Arknights (a Lord Guard) for your own Helldiver (solo or
 * host), built on the kit base (kitbase/, docs/kit-base.md, docs/lappland-design.md). Her trait, her talent and her
 * two skills' effects with any melee weapon, and her own two swords from Z. Wolf's Path and her parry come later.
 *
 *   Lord (trait): each melee swing also sends a slash forward: a plasma shot along her aim for now (slash_shot 1, a
 *     stand-in for its look), dealing slash_share of the swing's damage to the first enemy it meets within slash_reach
 *     m that the swing itself did not hit. slash_shot 0: unseen, to the first slash_targets enemies ahead.
 *   Spiritual Destruction (talent): an enemy her swing or slash hits is silenced for silence_seconds s: its special
 *     abilities (calls, summons, leaps, charges, spit) cannot be used, its plain attacks stay.
 *   Sundial (key_s1, default Z): Z puts her two swords in her hands (a copy of the CQC-2 Saber with her sword's model
 *     in her right hand, in her sidearm's place; the same model at her left hand) and puts them away. Charged by her
 *     hits; at s1_hits it turns on by itself until she dies: s1_mult more melee and slash damage, s1_resist of the hits
 *     on her cancelled.
 *   Wolf Spirit (key_s2, default X): charged by her hits (s2_hits); X starts s2_seconds s of s2_mult more damage,
 *     slashes at full damage on s2_targets enemies, and her hits through armour (s2_ap).
 *   Wolf's Path (key_s3, default C): a later build.
 *
 * Research credit: the kit base's (Helldiver Survival Rework by enochlophobianumerophobia, MIT; HD2Runtime by
 * SkyeShade). See THIRD_PARTY_NOTICES.md. */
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

#define VERSION "0.8.3"
#define BUILD "25480438"

#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_body.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_fit.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_options.h"
#include "kitbase/kb_roster.h"
#include "kitbase/kb_coop.h"
/* kb_wield.h and kb_world.h both define ResOf (the same read); kb_wield's is renamed while it is included */
#define ResOf ResOfWield
#include "kitbase/kb_wield.h"
#include "kitbase/kb_offhand.h"
#undef ResOf

KB_ROSTER_EXPORTS(lappland)
KB_OPTIONS_EXPORTS(lappland)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_slashReach = 15, s_slashAngle = 8, s_slashShare = 0.8f, s_slashDelay = 0.2f, s_slashBase = 110, s_slashAp = 3;
static float s_slashDamage = 554;   /* her slash's own damage before her bonuses (0: a share of the swing's, as before 0.6.2) */
static int s_dashSound = 1;         /* Wolf's Path plays sounds/dash.wav (Yui's recording) */
static int s_parrySound = 1;        /* a parry plays sounds/deflect.wav */
static float s_parryVolume = 1;
static float s_dashVolume = 1;      /* x the game's Master and SFX volumes */
static float s_s3Ap = 10;           /* Wolf's Path's cuts go through armour up to this (Yui: the dash did not damage War Striders) */
static float s_s3Radius = 10;       /* Wolf's Path (the step) cuts every enemy within this far of her way, in every direction */
static int s_slashTargets = 1;
static int s_slashCrescent = 1;  /* her slash is drawn as a black crescent with a white glow, and the bolt's own look is hidden (read at start-up) */
static float s_crescentSize = 3.5f, s_crescentSpeed = 45;   /* the card's width in metres; how fast the crescent flies to slash_reach (m/s) */
static float s_crescentTilt = 25, s_crescentLean = 40;      /* degrees: its slant to a side; how far it leans back toward the camera */
static int s_silenceMark = 1;    /* a black bolt with an X over a silenced enemy */
static float s_markSize = 0.9f, s_sparkSize = 1.6f;   /* metres across: the mark; the white burst where her slash lands (0: none) */
static int s_slashShot = 1;      /* with the crescent off: her slash as a plasma shot along her aim (a stand-in for its look); 0: unseen */
static int s_shotEnds = 0;       /* 1: the bolt ends at her reach; 0: it flies on, and past the reach it does nothing (the default: Yui plays it off) */
static float s_shotSpeed = 80;   /* the bolt's speed while it ends at her reach (m/s): slow enough for a frame's step to be short */
static unsigned g_frames;        /* frames so far: a spawn's wait is counted in frames */
static float g_frame = 0.017f;   /* a frame's length, the longest of the last moments */
/* her left sword against her left hand: degrees about the sword's own axes and metres along them, on top of how her
 * right hand holds its sword */
static float s_leftTurn[3] = {0, 0, 0}, s_leftMove[3] = {0, 0, 0};
static int s_leftSword = 1;
static float s_silenceSeconds = 5;
static int s_silenceCalls = 1;   /* a silenced enemy's call for reinforcements comes to nothing */
static int s_s1Hits = 30;
static float s_s1Mult = 0.7f, s_s1Resist = 0.4f;
static int s_s2Hits = 17, s_s2Targets = 2;
static float s_s2Seconds = 20, s_s2Mult = 1.2f, s_s2Ap = 10;
static float s_s3Speed = 20, s_s3Time = 0.5f, s_s3Damage = 600, s_s3Cooldown = 12, s_s3Width = 2.5f;
static int s_dashTeleport = 1;   /* Wolf's Path sets her down s3_distance m on at once, as Ascalon's dash (0: she slides) */
static float s_s3Distance = 10, s_dashBefore = 0.33f, s_dashAfter = 0.4f;
static int s_parryClip = 2;      /* her deflect clip: 2 on the right-click, 1 on a parry that lands, 0 never */
static int s_dashAim = 1;        /* Wolf's Path goes the way the camera looks (0: the way she is moving) */
static int s_dashHold = 1;       /* she is kept in place while her dash clip and her recovery play */
static int s_gameFit = 1;        /* where she lands, the game itself is asked whether she fits (0: the mod's own looks) */
static int s_dashPose = 1;       /* her own pose for Wolf's Path (0: none with the step, the game's slide with the slide) */
static int s_dashGameSlide = 1;  /* Wolf's Path moves her by the game's own slide, as Blaze's dodge (0: stepped along a line) */
static int s_dashSlash = 1;      /* she attacks where Wolf's Path ends (0: the rest of her clip plays there) */
static int s_dashSlashTurn = 0;  /* 1: the game's own turn of her body in a swing stays on her slash */
static int s_dashSlashBase = 1;  /* her slash's body plays in the slide's own state (0: in the swing's body states) */
static int s_dashSlashLegs = 1;  /* her legs' IK is off while her slash plays (0: the game's foot placement stays on) */
static int s_dashSlashBody = 1;  /* her slash clip poses all of her (0: the sword arm's layer keeps the game's share of her spine) */
/* Her slash clip moves for its first dash_slash_frames frames and is still after (Yui's second export: 14 of 45).
 * The swing's states are ended that long after the start plus dash_slash_linger s, and she is kept in place until then. */
static int s_dashSlashFrames = 14;
static float s_dashSlashLinger = 0.15f;
#define s_slashTime fmaxf((float)s_dashSlashFrames / 30.0f + s_dashSlashLinger, 0.2f)
/* Her clip (45 frames at 30 a second) in two parts: frames 0 to dash_pose_frame play while she moves, fitted to the
 * move; the rest is for a dash that ends without her attack (dash_slash 0, or the game refusing one): it plays where she stops, dash_pose_after times as fast as made, and its last frame stays for
 * dash_pose_linger s. Yui's clip: she starts to stand up at frame 37 and is fully posed at 45. She is kept in place for
 * dash_pose_hold s from the stop; then moving on cuts it. */
static int s_dashPoseFrame = 37;
static float s_dashPoseAfter = 1.0f, s_dashPoseHold = 0.35f, s_dashPoseLinger = 0.3f;
#define s_dashPoseSplit ((float)s_dashPoseFrame / 30.0f)
static int s_shroud = 1;         /* Wolf's Shroud: her parry and the smoke it leaves */
static float s_parryWindow = 0.3f, s_parryInvuln = 0.5f, s_parryStun = 300, s_trailSeconds = 6, s_trailEvery = 1, s_cloudSeconds = 8, s_cloudRadius = 4,
             s_smokeStealth = 85, s_forgetEvery = 1, s_forgetRange = 80;
static int s_coop = 1;           /* co-op handling (0: every machine acts as if alone, as 0.2.9 did) */
static int s_optionsKey = 0x78;   /* options_key: the key that opens the options screen (120: F9; 0: none) */
static const KbSetting kSettings[] = {
    KB_F("slash_reach", s_slashReach, 0, 60), KB_F("slash_angle", s_slashAngle, 1, 45), KB_F("slash_share", s_slashShare, 0, 5),
    KB_I("slash_targets", s_slashTargets, 1, 8), KB_F("slash_delay", s_slashDelay, 0, 2), KB_F("slash_damage", s_slashDamage, 0, 100000), KB_F("s3_radius", s_s3Radius, 1, 40), KB_F("s3_ap", s_s3Ap, 0, 12), KB_I("dash_sound", s_dashSound, 0, 1), KB_F("dash_volume", s_dashVolume, 0, 2), KB_I("parry_sound", s_parrySound, 0, 1), KB_F("parry_volume", s_parryVolume, 0, 2), KB_F("slash_base", s_slashBase, 1, 100000),
    KB_F("slash_ap", s_slashAp, 0, 12), KB_I("slash_shot", s_slashShot, 0, 1), KB_I("silence_mark", s_silenceMark, 0, 1), KB_F("mark_size", s_markSize, 0.2, 5), KB_F("spark_size", s_sparkSize, 0, 6), KB_I("slash_crescent", s_slashCrescent, 0, 1), KB_F("crescent_size", s_crescentSize, 0.5, 10), KB_F("crescent_speed", s_crescentSpeed, 5, 200), KB_F("crescent_tilt", s_crescentTilt, 0, 80), KB_F("crescent_lean", s_crescentLean, 0, 85), KB_I("shot_ends", s_shotEnds, 0, 1), KB_F("shot_speed", s_shotSpeed, 20, 600),
    KB_I("left_sword", s_leftSword, 0, 2), KB_F("left_turn_x", s_leftTurn[0], -180, 180), KB_F("left_turn_y", s_leftTurn[1], -180, 180),
    KB_F("left_turn_z", s_leftTurn[2], -180, 180), KB_F("left_x", s_leftMove[0], -1, 1), KB_F("left_y", s_leftMove[1], -1, 1), KB_F("left_z", s_leftMove[2], -1, 1),
    KB_F("silence_seconds", s_silenceSeconds, 0, 60), KB_I("silence_calls", s_silenceCalls, 0, 1),
    KB_I("s1_hits", s_s1Hits, 1, 1000), KB_F("s1_mult", s_s1Mult, 0, 10), KB_F("s1_resist", s_s1Resist, 0, 1),
    KB_I("s2_hits", s_s2Hits, 1, 1000), KB_F("s2_seconds", s_s2Seconds, 1, 600), KB_F("s2_mult", s_s2Mult, 0, 10),
    KB_I("s2_targets", s_s2Targets, 1, 8), KB_F("s2_ap", s_s2Ap, 0, 12),
    KB_F("s3_speed", s_s3Speed, 5, 60), KB_F("s3_time", s_s3Time, 0.1, 2), KB_F("s3_damage", s_s3Damage, 0, 100000), KB_F("s3_cooldown", s_s3Cooldown, 0, 300),
    KB_F("s3_width", s_s3Width, 0.5, 8), KB_I("dash_teleport", s_dashTeleport, 0, 1), KB_F("s3_distance", s_s3Distance, 2, 30), KB_F("dash_before", s_dashBefore, 0, 1.2),
    KB_F("dash_after", s_dashAfter, 0, 1.2), KB_I("game_fit", s_gameFit, 0, 1), KB_I("dash_hold", s_dashHold, 0, 1), KB_I("dash_aim", s_dashAim, 0, 1), KB_I("parry_clip", s_parryClip, 0, 2), KB_I("dash_pose", s_dashPose, 0, 1), KB_I("dash_game_slide", s_dashGameSlide, 0, 1), KB_I("dash_slash", s_dashSlash, 0, 1), KB_I("dash_slash_turn", s_dashSlashTurn, 0, 1), KB_I("dash_slash_body", s_dashSlashBody, 0, 1), KB_I("dash_slash_base", s_dashSlashBase, 0, 1), KB_I("dash_slash_legs", s_dashSlashLegs, 0, 1), KB_I("dash_slash_frames", s_dashSlashFrames, 1, 45), KB_F("dash_slash_linger", s_dashSlashLinger, 0, 3), KB_I("dash_pose_frame", s_dashPoseFrame, 1, 45), KB_F("dash_pose_after", s_dashPoseAfter, 0.2, 5), KB_F("dash_pose_hold", s_dashPoseHold, 0, 2),
    KB_F("dash_pose_linger", s_dashPoseLinger, 0, 3), KB_I("shroud", s_shroud, 0, 1), KB_F("parry_window", s_parryWindow, 0.05, 2), KB_F("parry_invuln", s_parryInvuln, 0, 5), KB_F("parry_stun", s_parryStun, 0, 1000),
    KB_F("trail_seconds", s_trailSeconds, 0, 60), KB_F("trail_every", s_trailEvery, 0.2, 10), KB_F("cloud_seconds", s_cloudSeconds, 1, 60), KB_F("cloud_radius", s_cloudRadius, 1, 20),
    KB_F("smoke_stealth", s_smokeStealth, 0, 99), KB_F("forget_every", s_forgetEvery, 0.2, 10), KB_F("forget_range", s_forgetRange, 10, 300), KB_I("coop", s_coop, 0, 1),
    KB_I("options_key", s_optionsKey, 0, 255),
    KB_F("hp_mult", s_hpMult, 0.1, 10), KB_F("stamina_mult", s_staminaMult, 0.1, 20), KB_I("hellbomb_on_exhaustion", s_hellbomb, 0, 1),
};

/* The default lappland.ini: tools/inigen.py writes the file from this text (the mod never writes it) */
static __attribute__((unused)) void DefaultIni(FILE* f)
{
fprintf(f, "; Lappland %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q), or Shift, Ctrl or Alt alone. The game still sees the keys too, so pick ones it leaves alone.\n"
               "; key_s1: her two swords in hand, and away again. key_s2: Wolf Spirit. key_s3: Wolf's Path.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; Lord: each melee swing also sends a slash forward, when the blade lands or slash_delay s into a swing that\n"
               "; hits nothing: slash_share of the swing's damage (0.8: 80%%) within slash_reach m of her, to an enemy the swing\n"
               "; itself did not hit. With slash_crescent 0 only, slash_shot 1: a plasma shot along her aim, to the first\n"
               "; enemy it meets. slash_shot 0: unseen, to the first slash_targets enemies within slash_angle degrees of the\n"
               "; way you look. slash_base: the swing's damage until a hit has shown it. slash_ap: the slash's armour\n"
               "; penetration (3: medium; 0: light). shot_ends 1: the plasma shot ends at slash_reach; 0: it flies on, and\n"
               "; what it meets past the reach takes nothing. shot_speed: the ending shot's speed in m/s (it ends between\n"
               "; frames, so a fast one ends well short of the reach or well past it).\n"
               "; slash_crescent 1: the slash is drawn as a black brush-stroke crescent with a white glow, crescent_size m\n"
               "; across, flying crescent_speed m/s to slash_reach with its curve ahead, and the plasma shot's own look is\n"
               "; hidden (0: the plasma shot's look; changing this one needs a restart of the game). crescent_tilt: its\n"
               "; slant to a side, in degrees. crescent_lean: how far it leans back so it is seen from behind her (0: flat\n"
               "; along its way).\n"
               "slash_crescent = %d\ncrescent_size = %g\ncrescent_speed = %g\ncrescent_tilt = %g\ncrescent_lean = %g\n"
               "; slash_damage: the slash's damage before her bonuses (0: slash_share of the swing's). It hits across the\n"
               "; crescent's whole length, each enemy once.\n"
               "slash_damage = %g\n"
               "; spark_size: with the crescent, a white burst this many metres across where the slash lands on an enemy,\n"
               "; in place of the plasma shot's own blast (0: none). silence_mark 1: a black bolt with an X, mark_size m\n"
               "; across, over every silenced enemy.\n"
               "spark_size = %g\nsilence_mark = %d\nmark_size = %g\n"
               "slash_shot = %d\nshot_ends = %d\nshot_speed = %g\nslash_reach = %g\nslash_angle = %g\nslash_share = %g\nslash_targets = %d\nslash_delay = %g\nslash_base = %g\nslash_ap = %g\n"
               "; Her swords (key_s1): left_sword 1 shows the second one at her left hand (2: set there each frame, as before\n"
               "; 0.8.3, a frame behind the hand). It is held as her right hand holds its own; left_turn_x, _y, _z turn it\n"
               "; about its own axes (degrees) and left_x, _y, _z move it along them (m).\n"
               "left_sword = %d\nleft_turn_x = %g\nleft_turn_y = %g\nleft_turn_z = %g\nleft_x = %g\nleft_y = %g\nleft_z = %g\n"
               "; Spiritual Destruction: an enemy her swing or slash hits is silenced for silence_seconds s: its special\n"
               "; abilities cannot be used, its plain attacks stay. silence_calls (1): a silenced enemy's call brings no\n"
               "; reinforcements either.\n"
               "silence_seconds = %g\nsilence_calls = %d\n"
               "; Sundial: each of her melee or slash hits charges it; at s1_hits it turns on by itself and stays until she\n"
               "; dies: s1_mult more melee and slash damage (0.7: +70%%), and s1_resist of the hits on her cancelled (0.4: 40%%;\n"
               "; not fire, gas or acid over time).\n"
               "s1_hits = %d\ns1_mult = %g\ns1_resist = %g\n"
               "; Wolf Spirit: charged by s2_hits of her hits, started with key_s2 for s2_seconds s: s2_mult more damage\n"
               "; (1.2: +120%%), each slash at the swing's full damage on s2_targets enemies, and her melee and slash hits\n"
               "; with the armour penetration s2_ap (10: through any armour; 0: as they are).\n"
               "s2_hits = %d\ns2_seconds = %g\ns2_mult = %g\ns2_targets = %d\ns2_ap = %g\n"
               "; Wolf's Path (key_s3): she is set down s3_distance m on, the way she moves (standing: the way you look),\n"
               "; past enemies, and no hit lands on her meanwhile. Every enemy within s3_width m of the way takes s3_damage\n"
               "; with her bonuses and is silenced. s3_cooldown s between two. Her dash clip plays for dash_before s where\n"
               "; she starts and her recovery for dash_after s where she lands (dash_pose 0: neither), and she is kept in\n"
               "; place meanwhile.\n"
               "; She lands only where there is ground, a clear way and room for her; a nearer spot is taken when the far\n"
               "; one is not safe. game_fit 1: the game itself is asked whether she fits there (0: the mod's own looks).\n"
               "; s3_radius: with the step, every enemy within this many metres of her way is cut, above and below too (the\n"
               "; slide keeps s3_width).\n"
               "s3_radius = %g\n"
               "; s3_ap: the armour its cuts go through (0 to 12; a War Strider's is 4 to 5). The slash keeps slash_ap.\n"
               "s3_ap = %g\n"
               "; dash_sound 1: her step plays sounds\\dash.wav of the mod's folder (put your own there), at dash_volume times the\n"
               "; game's Master and SFX volumes.\n"
               "dash_sound = %d\ndash_volume = %g\n"
               "; parry_sound 1: a parry plays sounds\\deflect.wav, at parry_volume times the game's volumes.\n"
               "parry_sound = %d\nparry_volume = %g\n"
               "s3_distance = %g\ndash_before = %g\ndash_after = %g\ngame_fit = %d\n"
               "; dash_hold 0: she is not kept in place while the two clips play.\n"
               "dash_hold = %d\n"
               "; dash_aim 1: she goes the way the camera looks. 0: the way she is moving, and the camera's way standing still.\n"
               "dash_aim = %d\n"
               "; dash_teleport 0: she slides s3_speed m/s for s3_time s instead, and the rest of this block applies.\n"
               "dash_teleport = %d\n"
               "; dash_game_slide 1: the game's own slide moves her, at s3_speed, with its collision and slopes; where an\n"
               "; enemy holds her, or the game ends its slide, she is moved the rest of the way herself (0: always that).\n"
               "; dash_pose 1: her own pose while she slides (0: the game's slide). Its clip is 45 frames: frames 0 to\n"
               "; dash_pose_frame play while she moves, fitted to the move.\n"
               "; dash_slash 1: where the slide ends she attacks, as the melee key would; on a sword with dash_pose 1 the\n"
               "; swing is her own slash: the first dash_slash_frames frames of its clip, then its last pose for\n"
               "; dash_slash_linger s, and she is kept in place until then. dash_slash_turn 1: the game's own turn of her\n"
               "; body in a swing stays on top of her slash (0: the slash plays as made). dash_slash_body 1: her slash clip\n"
               "; poses all of her (0: the game's aiming stance stays mixed into her lower spine).\n"
               "; dash_slash_base 1: her slash's body plays where her dash pose does and the swing's own body animation is\n"
               "; held back (0: it plays in the swing's body animation). dash_slash_legs 1: the game's foot placement is\n"
               "; off for her while the slash plays, and while her dash pose shows, so her legs are the clip's.\n"
               "; dash_slash 0: the rest of the dash clip plays where she stops, dash_pose_after times as fast as made, and\n"
               "; its last frame stays for dash_pose_linger s; she is kept in place for dash_pose_hold s, then moving on\n"
               "; cuts it short.\n"
               "s3_speed = %g\ns3_time = %g\ns3_damage = %g\ns3_cooldown = %g\ns3_width = %g\ndash_pose = %d\ndash_game_slide = %d\ndash_slash = %d\ndash_slash_turn = %d\ndash_slash_body = %d\ndash_slash_base = %d\ndash_slash_legs = %d\ndash_slash_frames = %d\ndash_slash_linger = %g\ndash_pose_frame = %d\ndash_pose_after = %g\ndash_pose_hold = %g\ndash_pose_linger = %g\n"
               "; Wolf's Shroud (shroud 1): with a melee weapon in hand, right-click within parry_window s before a hit lands:\n"
               "; the hit does nothing, nothing hits her for parry_invuln s and the attacker is stunned (parry_stun). For\n"
               "; trail_seconds s after it she leaves a smoke cloud at her feet every trail_every s. Within cloud_radius m of\n"
               "; one, for cloud_seconds s from its start, enemies see her smoke_stealth percent less far, and every\n"
               "; forget_every s the enemies within forget_range m that are after her lose her. parry_clip: her left sword's\n"
               "; deflect plays on the right-click (2), only on a parry that lands (1), or never (0).\n"
               "parry_clip = %d\n"
               "shroud = %d\nparry_window = %g\nparry_invuln = %g\nparry_stun = %g\ntrail_seconds = %g\ntrail_every = %g\ncloud_seconds = %g\ncloud_radius = %g\n"
               "smoke_stealth = %g\nforget_every = %g\nforget_range = %g\n"
               "; Co-op (coop 1): the host deals the hits, silences and slashes of every player who plays her, and every\n"
               "; machine draws her swords. Every player needs the same value. 0: each machine acts as if alone.\n"
               "coop = %d\n"
               "; The options screen's key (120: F9; 0: none).\noptions_key = %d\n"
               "; Her body: hp_mult times a Helldiver's health, stamina_mult times her sprint.\n"
               "hp_mult = 1\nstamina_mult = 1\nhellbomb_on_exhaustion = 0\n",
        VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label,
        s_slashCrescent, (double)s_crescentSize, (double)s_crescentSpeed, (double)s_crescentTilt, (double)s_crescentLean,
        (double)s_slashDamage,
        (double)s_sparkSize, s_silenceMark, (double)s_markSize,
        s_slashShot, s_shotEnds, (double)s_shotSpeed, (double)s_slashReach, (double)s_slashAngle, (double)s_slashShare, s_slashTargets, (double)s_slashDelay, (double)s_slashBase, (double)s_slashAp,
        s_leftSword, (double)s_leftTurn[0], (double)s_leftTurn[1], (double)s_leftTurn[2], (double)s_leftMove[0], (double)s_leftMove[1], (double)s_leftMove[2],
        (double)s_silenceSeconds, s_silenceCalls,
        s_s1Hits, (double)s_s1Mult, (double)s_s1Resist,
        s_s2Hits, (double)s_s2Seconds, (double)s_s2Mult, s_s2Targets, (double)s_s2Ap,
        (double)s_s3Radius, (double)s_s3Ap, s_dashSound, (double)s_dashVolume, s_parrySound, (double)s_parryVolume,
        (double)s_s3Distance, (double)s_dashBefore, (double)s_dashAfter, s_gameFit, s_dashHold, s_dashAim, s_dashTeleport,
        (double)s_s3Speed, (double)s_s3Time, (double)s_s3Damage, (double)s_s3Cooldown, (double)s_s3Width, s_dashPose, s_dashGameSlide, s_dashSlash, s_dashSlashTurn, s_dashSlashBody, s_dashSlashBase, s_dashSlashLegs, s_dashSlashFrames, (double)s_dashSlashLinger, s_dashPoseFrame, (double)s_dashPoseAfter, (double)s_dashPoseHold, (double)s_dashPoseLinger,
        s_parryClip,
        s_shroud, (double)s_parryWindow, (double)s_parryInvuln, (double)s_parryStun, (double)s_trailSeconds, (double)s_trailEvery, (double)s_cloudSeconds, (double)s_cloudRadius,
        (double)s_smokeStealth, (double)s_forgetEvery, (double)s_forgetRange, s_coop, s_optionsKey);
}

/* ---- state ---------------------------------------------------------------------------------------------------- */
static uint64_t g_heldRes;
static uint32_t g_tickType;        /* her damage round (a Liberator round copy): the unseen slash's damage */
static uint32_t g_shotType, g_shotDamage;   /* her slash as a plasma shot, and the damage row that marks its hits */
static uint64_t g_swordEntity;     /* her sword: an entity copy of the CQC-2 Saber with her model (its unit has the same name) */
static uint64_t g_leftUnit;        /* her left hand's sword: the same model as a unit of its own, without the Saber's physics */
static int g_s1Charge, g_s2Charge;
static atomic_int g_sundialOn, g_wolfOn;   /* read by the damage and hit code (other threads) */
static double g_wolfUntil;
static unsigned g_swings, g_meleeHits, g_slashes, g_slashHits, g_ticks, g_tickHits, g_silences, g_cuts, g_resisted, g_wolves, g_pierced;
static unsigned g_shots, g_shotHits, g_shotPassed, g_shotWhy[3];   /* why a shot's hit did nothing: no enemy, the swing's own, past the reach */
static atomic_uint g_callsRefused;
static uint32_t g_role = ~0u, g_players = ~0u;
static _Atomic unsigned long long g_hudMs;   /* when her HUD addon last read her state: its tiles then stand in for the mod's own bars */
static atomic_int g_bindPress;               /* her keys pressed through the game's own bindings (her HUD passes them) */
static int Wolf(void) { return atomic_load(&g_wolfOn); }
/* her damage bonus: Sundial's and Wolf Spirit's add up, as attack bonuses do in Arknights */
static double Mult(void) { return 1 + (atomic_load(&g_sundialOn) ? s_s1Mult : 0) + (Wolf() ? s_s2Mult : 0); }
static uint64_t FoeRes(uint32_t e) { for (int k = 0; k < FOES; k++) if (e && g_foe[k] == e) return g_foeRes[k]; return 0; }
static int Pos(uint32_t e, float p[3]) { uint8_t d[24]; return e && Descriptor(e, d) && UnitNode(Word(d + 12), 0, p); }
/* ---- co-op (docs/lappland-design.md, "Co-op: which machine does what") ---------------------------------------------
 * A hit is applied, and its damage event raised, on the machine that owns its target: an enemy's on the host. So the
 * host's copy of this mod acts for every player who plays her, whether its own kit is picked or not:
 *   - each of her machines tells the others she is played, her bonus and whether her swords are in hand (LP_STATE);
 *   - the host gives her melee hits their bonus, silences what she hits and tells her of each hit (LP_HIT): that is
 *     what charges her skills on her own machine;
 *   - a joiner cannot fire a round, so she asks the host for her slash's bolts (LP_SLASH) and Wolf's Path's cuts (LP_CUT);
 *   - every machine draws her two swords at her hands (units are each machine's own);
 *   - her machine tells the others of each step of Wolf's Path, and each shows her dash pose itself (LP_POSE).
 * Not yet played by two players. coop 0 turns all of it off. */
#define LP_STATE 0x4C505354u
#define LP_SLASH 0x4C50534Cu
#define LP_CUT 0x4C504354u
#define LP_HIT 0x4C504854u
#define LP_PLAYING 1u
#define LP_HELD 2u
#define LP_WOLF 4u
#define LP_SMOKE 8u            /* she stands in her own smoke (Wolf's Shroud) */
#define LP_PUFF 0x4C505046u
#define LP_PARRY 0x4C505052u
#define SLASH_HITS 24   /* enemies one slash can hit: its bolts fly side by side, and each enemy takes it once */
#define LP_POSE 0x4C50504Fu
#define LP_DEFLECT 0x4C504446u
#define LP_ARC 0x4C504152u
#define LP_MARK 0x4C504D4Bu
#define CUT_MAX 16
typedef struct LpState { uint32_t flags; float mult, ap, turn[3], move[3]; } LpState;
typedef struct LpSlash { float from[3], dir[3]; uint32_t count; int32_t amount; float ap, side[3], width; } LpSlash;
typedef struct LpCut { uint32_t count; int32_t amount; uint32_t net[CUT_MAX]; } LpCut;
typedef struct LpHit { uint32_t target; int32_t base; uint32_t slash; } LpHit;
typedef struct LpPuff { float at[3]; } LpPuff;          /* a joiner, to the host: a smoke cloud here */
typedef struct LpParry { uint32_t attacker; } LpParry;   /* a joiner, to the host: stun what she parried (its network id) */
typedef struct LpMark { uint32_t net; float seconds, at[3]; uint32_t spark; } LpMark;   /* the host, to all: this enemy is silenced for so long (its mark); spark 1: her slash landed at `at` */
typedef struct LpArc { float from[3], dir[3]; uint32_t count, turn; } LpArc;   /* her machine, to all: her slash's crescents fly from here */
typedef struct LpDeflect { uint32_t one; } LpDeflect;   /* her machine, to all: her deflect clip plays now */
typedef struct LpPose { float before, after; } LpPose;  /* her machine, to all: her dash clip for `before` s from now, then her recovery for `after` s */
/* a Helldiver's visibility row while it is cut (Wolf's Shroud): what was there and what was written */
typedef struct Vis { uint32_t entity; int cut; float oldBase, wroteBase, oldFloor, wroteFloor; } Vis;
/* her swords drawn on a Helldiver of this machine's world (DrawnFrame) */
typedef struct Drawn { uint32_t avatar, body, unit[2], hid; int32_t node[2]; int shown; } Drawn;
typedef struct Other
{
    uint64_t peer;
    uint32_t avatar, net;
    double seen, slashAt, cutAt;
    LpState st;
    struct { double until; int32_t amount; float from[3], dir[3]; uint32_t hit[SLASH_HITS]; int nhit; } shot;   /* the bolts last fired here for her, and whom they hit */
    Drawn drawn;
    Vis vis;
    double forgetAt, puffAt, parryAt, poseSwapAt, poseOutAt, deflectOutAt;
    uint32_t poseUnit;   /* her unit here whose legs' IK is off for her dash pose */
} Other;
static Other g_others[KB_PEERS];
static int g_inSmoke;              /* she stands in her own smoke */
static unsigned g_hides;
static void ShroudOther(Other* o);
static Drawn g_selfDrawn;
static int g_cosmetic;             /* a joiner's swords: a look over the sidearm she holds (ZPress) */
static unsigned g_served[4];       /* for other players this mission: melee hits, bolts, cuts, hits told */
static unsigned g_fromHost;        /* her hits the host told her of */
/* the role now, kept for the damage event's thread (KbRole asks HellForge: the game thread's to call) */
static atomic_uint g_roleA = HF_SESSION_SOLO;
static int Hosting(void) { return kb_coopOn && atomic_load(&g_roleA) == HF_SESSION_HOST; }
/* a joiner whose co-op is handled: the host acts for her */
static int Asks(void) { return kb_coopOn && atomic_load(&g_roleA) == HF_SESSION_JOINER; }
static int Joiner(void) { return atomic_load(&g_roleA) == HF_SESSION_JOINER; }
static Other* OtherOfPeer(uint64_t peer, int make)
{
    for (int i = 0; i < KB_PEERS; i++) if (g_others[i].peer == peer) return &g_others[i];
    if (!make) return NULL;
    for (int i = 0; i < KB_PEERS; i++)
        if (!g_others[i].peer) { memset(&g_others[i], 0, sizeof g_others[i]); g_others[i].peer = peer; return &g_others[i]; }
    return NULL;
}
static int Plays(const Other* o) { return o->peer && (o->st.flags & LP_PLAYING) && g_now - o->seen < 6; }
static int AnyPlays(void) { for (int i = 0; i < KB_PEERS; i++) if (Plays(&g_others[i])) return 1; return 0; }
/* the player whose hit this is, if she plays her (the event's dealer and owner are network ids) */
static Other* OtherOfHit(const HfDamageEvent* d)
{
    for (int i = 0; i < KB_PEERS; i++)
    {
        Other* o = &g_others[i];
        if (Plays(o) && NetOk(o->net) && (d->dealer == o->net || (d->owner == o->net && !NetOk(d->dealer)))) return o;
    }
    return NULL;
}

/* ---- her damage: a round of hers spawned over an enemy, its hit set to the amount (HellForge has no call that deals
 * damage: Mostima's, Ascalon's and Loreley's way) ------------------------------------------------------------------- */
#define TICKS 64
/* (owner: 0 hers; else the player it was fired for, g_others[owner - 1]) */
static struct { uint32_t e; int left; double until; int32_t amount; int owner; float ap; } g_tick[TICKS];
static float g_hurtAp;   /* the armour the next rounds go through (0: the slash's) */
static unsigned g_tickTurned;
static int Hurt(uint32_t e, double amount, int owner)
{
    float q[3];
    if (!g_tickType || amount < 1 || !TargetPos(e, 0, q)) return 0;
    float from[3] = {q[0], q[1], q[2] + 1.5f}, dir[3] = {0, 0, -1}, root[3];
    uint8_t dsc[24];
    int slot = -1;
    /* (a tall enemy: from over its top, or the round starts inside its hull and meets nothing) */
    if (Descriptor(e, dsc) && UnitNode(Word(dsc + 12), 0, root))
    {
        float top = UnitTop(Word(dsc + 12), root);
        if (isfinite(top) && top > 0.3f && top < 40 && root[2] + top + 0.5f > from[2]) from[2] = root[2] + top + 0.5f;
    }
    for (int j = 0; j < TICKS; j++) if (g_tick[j].e == e) { slot = j; break; }
    for (int j = 0; j < TICKS && slot < 0; j++) if (!g_tick[j].e || g_tick[j].until < g_now) slot = j;
    if (slot < 0) return 0;
    if (g_tick[slot].e != e) { g_tick[slot].e = e; g_tick[slot].left = 0; }
    int r = hf->spawn_projectile(self, g_tickType, from, dir);
    if (r != HF_ACT_DONE && r != HF_ACT_REQUESTED && r != HF_ACT_QUEUED) return 0;
    g_tick[slot].left++;
    g_tick[slot].until = g_now + 2;
    g_tick[slot].amount = (int32_t)fmin(amount, 2e9);
    g_tick[slot].owner = owner;
    g_tick[slot].ap = g_hurtAp;
    g_ticks++;
    return 1;
}

/* ---- abilities: the ability manager's record of an entity (game.dll+0x3326640: a map at +0x18 of 8-byte slots
 * {entity, index}, +0x20 slots, +0x24 the empty key, +0x28 the hash's multiplier; records at +0x38, 0xE0 bytes each:
 * +0 the ability, +8 its time so far, +0x10 whether it runs) ----------------------------------------------------- */
#define ABILITIES 0x3326640u
static int AbilityIndex(uintptr_t mgr, uint32_t e, uint32_t* index)
{
    uint32_t head[3]; /* slots, empty key, multiplier */
    uintptr_t table = mgr ? Pointer(mgr + 0x18) : 0;
    if (!table || !ReadAt(mgr + 0x20, head, sizeof head) || !head[0] || (head[0] & (head[0] - 1)) || head[0] > (1u << 20) || e == head[1]) return 0;
    for (uint32_t i = 0; i < head[0]; i++)
    {
        uint32_t slot[2];
        if (!ReadAt(table + (uintptr_t)((i + e * head[2]) & (head[0] - 1)) * 8, slot, sizeof slot)) return 0;
        if (slot[0] == e) { if (index) *index = slot[1]; return slot[1] < (1u << 20); }
        if (slot[0] == head[1]) return 0;
    }
    return 0;
}
static int RunningAbility(uint32_t e, uint32_t* id, float* elapsed)
{
    uintptr_t mgr = Pointer(game + ABILITIES), recs;
    uint32_t idx = 0;
    uint8_t active = 0;
    if (!e || !AbilityIndex(mgr, e, &idx) || !(recs = Pointer(mgr + 0x38))) return 0;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, id, 4) || !ReadAt(rec + 8, elapsed, 4) || !ReadAt(rec + 0x10, &active, 1)) return 0;
    return active != 0;
}
/* The game's interrupt, as a stagger uses it. It reads the entity's record without checking that there is one, so it is
 * only called for an entity the manager holds (Silence Probe 0.1.0 crashed on an enemy without abilities). */
typedef void (*InterruptFn)(void* mgr, uint32_t entity, int a, int b);
static InterruptFn g_interrupt;
static int Interrupt(uint32_t e)
{
    uintptr_t mgr = Pointer(game + ABILITIES);
    if (!g_interrupt || !mgr || !e || !AbilityIndex(mgr, e, NULL)) return 0;
    g_interrupt((void*)mgr, e, 2, 1);
    return 1;
}
/* a Helldiver's melee swings (Ascalon's list: the melee weapons' swing sets, the rifle butt, the bayonet) */
static int MeleeAbility(uint32_t a)
{
    return (a >= 1 && a <= 6) || a == 12 || a == 13 || a == 16 || a == 17 || a == 18 || a == 19 || (a >= 22 && a <= 31) || (a >= 39 && a <= 49) ||
           a == 74 || (a >= 81 && a <= 84);
}

/* ---- Spiritual Destruction: silence -----------------------------------------------------------------------------
 * An enemy's own ability options, per entity (the combat behaviour's update, game.dll+0xAA42D0; Silence Probe 0.6 to
 * 0.7). The behaviour manager [game+0x33266C8] maps entities to an index (+0x2330 a map of 8-byte slots, +0x2338 slots,
 * +0x233C the empty key, +0x2340 the hash's multiplier) and keeps 0xA50 bytes of combat state per index (+0x2350):
 *   +0x50 its option rows (0x60 bytes each, the kind's shared table), +0x58 how many, +0x9C a cooldown per option in
 *   seconds, counted down each frame.
 * The behaviour only chooses an option whose cooldown is at 0, so an option held above 0 is one this enemy cannot use:
 * nothing starts, nothing is refused, and no other enemy of its kind is touched. */
#define BEHAVIOURS 0x33266C8u
static uintptr_t CombatState(uint32_t e)
{
    uintptr_t mgr = Pointer(game + BEHAVIOURS), table = mgr ? Pointer(mgr + 0x2330) : 0, states = mgr ? Pointer(mgr + 0x2350) : 0;
    uint32_t head[3]; /* slots, empty key, multiplier */
    if (!table || !states || !ReadAt(mgr + 0x2338, head, sizeof head) || !head[0] || (head[0] & (head[0] - 1)) || head[0] > (1u << 20)) return 0;
    for (uint32_t i = 0; i < head[0]; i++)
    {
        uint32_t slot[2];
        if (!ReadAt(table + (uintptr_t)((i + e * head[2]) & (head[0] - 1)) * 8, slot, sizeof slot)) return 0;
        if (slot[0] == e) return slot[1] < (1u << 20) ? states + (uintptr_t)slot[1] * 0xA50 : 0;
        if (slot[0] == head[1]) return 0;
    }
    return 0;
}
/* Which options are special abilities, from their own rows (Yui: whatever has a timer). A plain attack comes back
 * within a few seconds and is its enemy's alone. A special has a long cooldown (4 s or more at its longest,
 * +0x24..+0x30), or shares a slot with the others of its group (+0x44: one caller at a time), or locks an area for a
 * while (+0x54): calls, summons, leaps, charges and spit carry at least one of these in every table read so far. */
static int SpecialRow(const uint32_t w[24])
{
    float f[24];
    memcpy(f, w, sizeof f);
    float longest = f[9];
    for (int k = 10; k <= 12; k++) if (f[k] > longest) longest = f[k];
    return w[17] != 0 || w[21] != 0 || longest >= 4.0f;
}
/* each enemy kind's options, read once: its abilities and which of them are special */
#define KINDS 96
#define OPTIONS 24
typedef struct KindOptions { uint64_t res; uint32_t n, special; uint32_t id[OPTIONS]; } KindOptions;
static KindOptions g_kind[KINDS];
static KindOptions* KindOf(uint64_t res, uintptr_t state)
{
    KindOptions* k = NULL;
    for (int i = 0; i < KINDS; i++)
    {
        if (g_kind[i].res == res) return &g_kind[i];
        if (!g_kind[i].res) { k = &g_kind[i]; break; }
    }
    uint32_t count = 0;
    uintptr_t rows = state ? Pointer(state + 0x50) : 0;
    if (!k || !rows || !ReadAt(state + 0x58, &count, 4) || !count || count > OPTIONS) return NULL;
    KindOptions o = {res, count, 0, {0}};
    char text[400];
    int at = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t w[24];
        if (!ReadAt(rows + (uintptr_t)i * 0x60, w, sizeof w)) return NULL;
        o.id[i] = w[0];
        if (SpecialRow(w)) o.special |= 1u << i;
        if (at < (int)sizeof text - 16) at += snprintf(text + at, sizeof text - at, " %u%s", w[0], SpecialRow(w) ? "*" : "");
    }
    *k = o;
    Log("silence: enemy kind %016llx has %u ability options (* special, held while silenced):%s%s", (unsigned long long)res, count, text,
        count > 16 ? "; the ones past 16 have no cooldown to hold and are interrupted instead" : "");
    return k;
}

#define SILENT 64
static _Atomic uint32_t g_silent[SILENT];
static uint64_t g_silentRes[SILENT];
static double g_silentUntil[SILENT], g_silentCutAt[SILENT];
static float g_silentAt[SILENT][3];   /* where each silenced enemy stands, for the request hook (another thread) */
/* Her options held on cooldown: the kind's specials (all 16 until its table has been read), from the moment the enemy
 * has a combat state: it chooses in the same update that sets its options (Probe 0.6.1: held later, each enemy's first
 * ability got through). hf->write is heavy, so a cooldown is put to 2 s and rewritten when it falls under 1 s; near the
 * silence's end it is left to run out with it. */
static void HoldOptions(int k)
{
    uint32_t e = atomic_load(&g_silent[k]);
    uintptr_t st = CombatState(e);
    if (!st) return;
    KindOptions* kind = KindOf(g_silentRes[k], st);
    uint32_t mask = kind ? kind->special : 0xFFFFFFFFu, slots = kind && kind->n < 16 ? kind->n : 16;
    float left = (float)(g_silentUntil[k] - g_now), want = left < 2.0f ? left : 2.0f, floor_ = left < 1.0f ? left : 1.0f;
    for (uint32_t i = 0; i < slots && want > 0.05f; i++)
    {
        float cd = 0;
        if (!(mask >> i & 1) || !ReadAt(st + 0x9C + i * 4, &cd, 4) || cd >= floor_) continue;
        hf->write(st + 0x9C + i * 4, &want, 4);
    }
    /* a special that runs all the same (started before her hit, or an option past the 16 cooldowns): interrupted, as a
     * stagger would, at most twice a second */
    uint32_t id = 0;
    float el = 0;
    if (!kind || g_now - g_silentCutAt[k] < 0.5 || !RunningAbility(e, &id, &el)) return;
    for (uint32_t i = 0; i < kind->n; i++)
        if ((kind->special >> i & 1) && (kind->id[i] == id || kind->id[i] == (id & 0xFFF)))
        {
            g_silentCutAt[k] = g_now;
            if (Interrupt(e) && g_cuts++ < 30) Log("silence: ability %u of entity %u (kind %016llx) was running: interrupted", id, e, (unsigned long long)g_silentRes[k]);
            return;
        }
}
static void MarkAdd(uint32_t e, float seconds);
static void SparkAt(const float at[3]);
/* The enemy a part belongs to. A War Strider's legs and turrets, a Hulk's or a tank's parts are entities of their own
 * with no abilities, and the game does not say whose they are: the nearest living enemy the part is within the reach
 * of (1.3 times its height, 3.5 to 14 m). Yui: no silence mark on a War Strider. */
static uint32_t BodyOfPart(uint32_t part)
{
    float at[3], p[3], best = 1e9f;
    uint32_t body = 0;
    if (!part || !Pos(part, at)) return 0;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        if (!e || e == part || !Pos(e, p)) continue;
        float dx = p[0] - at[0], dy = p[1] - at[1], dz = at[2] - p[2], d2 = dx * dx + dy * dy;
        if (d2 > 14.0f * 14.0f || d2 >= best || dz < -6 || dz > 18 || !Alive(e)) continue;
        uint32_t u = UnitOf(e);
        float top = u ? UnitTop(u, p) : 0, reach = fminf(fmaxf(isfinite(top) ? top * 1.3f : 0, 3.5f), 14.0f);
        if (d2 > reach * reach) continue;
        best = d2; body = e;
    }
    return body;
}
static void Silence(uint32_t e)
{
    uint64_t res = FoeRes(e);
    if (!res && s_silenceSeconds > 0 && !Joiner())
    {
        static unsigned told;
        uint32_t body = BodyOfPart(e);
        if (told++ < 24) Log("Spiritual Destruction: entity %u is no enemy the kit knows (a part): %s %u", e, body ? "its silence goes to the enemy it stands by, entity" : "no enemy near it,", body);
        if (!body) return;
        e = body;
        res = FoeRes(e);
    }
    if (!res || s_silenceSeconds <= 0 || Joiner()) return;
    int slot = -1;
    for (int k = 0; k < SILENT; k++) if (atomic_load(&g_silent[k]) == e) { slot = k; break; }
    for (int k = 0; k < SILENT && slot < 0; k++) if (!atomic_load(&g_silent[k])) slot = k;
    if (slot < 0) return;
    int fresh = atomic_load(&g_silent[slot]) != e;
    g_silentRes[slot] = res;
    g_silentUntil[slot] = g_now + s_silenceSeconds;
    MarkAdd(e, s_silenceSeconds);
    if (Hosting()) { LpMark m = {NetOf(e), s_silenceSeconds, {0, 0, 0}, 0}; if (m.net) KbSend(HF_TO_ALL, LP_MARK, &m, sizeof m); }
    if (fresh) { g_silentCutAt[slot] = 0; Pos(e, g_silentAt[slot]); }
    atomic_store(&g_silent[slot], e);
    HoldOptions(slot);
    /* (its entity, to set beside other mods' logs of the same moment) */
    if (fresh && g_silences++ < 60) Log("Spiritual Destruction: entity %u (kind %016llx) silenced for %.0f s", e, (unsigned long long)res, (double)s_silenceSeconds);
}
static void SilenceFrame(void)
{
    for (int k = 0; k < SILENT; k++)
    {
        uint32_t e = atomic_load(&g_silent[k]);
        uint8_t d[24];
        if (!e) continue;
        if (g_now >= g_silentUntil[k] || !Descriptor(e, d) || Quad(d) != g_silentRes[k]) { atomic_store(&g_silent[k], 0); continue; }
        UnitNode(Word(d + 12), 0, g_silentAt[k]);
        HoldOptions(k);
    }
}
/* A silenced enemy's call brings nothing: an alerted enemy's behaviour asks the director for an encounter
 * (game.dll+0x957390, docs/research/game-director.md), and the breach or drop comes from that; the call it plays is
 * only its look. The request comes from where its caller stands (Probe 0.4.0: 0.0 m, three cases), so one from within
 * 2 m of a silenced enemy is refused the game's own way: its "no entity" id in *out, out returned (0x957BB8). */
typedef uint32_t* (*EncounterRequestFn)(void* director, uint32_t* out, const float* position, void* params);
static EncounterRequestFn o_request;
static uint32_t* DRequest(void* director, uint32_t* out, const float* position, void* params)
{
    int refuse = 0;
    for (int k = 0; k < SILENT && !refuse && position && s_silenceCalls && (kb_kit_on || Hosting()); k++)
    {
        if (!atomic_load_explicit(&g_silent[k], memory_order_relaxed)) continue;
        float dx = g_silentAt[k][0] - position[0], dy = g_silentAt[k][1] - position[1], dz = g_silentAt[k][2] - position[2];
        refuse = dx * dx + dy * dy + dz * dz < 2.0f * 2.0f;
    }
    if (!refuse) return o_request(director, out, position, params);
    atomic_fetch_add(&g_callsRefused, 1);
    uint32_t none = 0;
    ReadAt(game + 0x3483C4C, &none, 4);
    if (out) *out = none;
    return out;
}

/* ---- her hits, from the damage event to the game thread --------------------------------------------------------- */
#define HITQ 64
typedef struct HerHit { uint32_t e; int32_t base; int slash, owner; } HerHit;
static HerHit g_hitQ[HITQ];
static atomic_uint g_hitIn, g_hitOut;
/* owner: 0 her own hit; else another player's, dealt here for her (g_others[owner - 1]) */
static void QueueHit(uint32_t e, int32_t base, int slash, int owner)
{
    HerHit* h = &g_hitQ[atomic_fetch_add(&g_hitIn, 1) % HITQ];
    h->e = e;
    h->base = base;
    h->slash = slash;
    h->owner = owner;
}
/* each hit charges Sundial until it is on, and Wolf Spirit while it is off */
static void Charge(void)
{
    if (!atomic_load(&g_sundialOn) && ++g_s1Charge >= s_s1Hits)
    {
        atomic_store(&g_sundialOn, 1);
        Log("Sundial: on until she dies (%d hits): +%.0f%% damage, %.0f%% of the hits on her cancelled", s_s1Hits, (double)s_s1Mult * 100, (double)s_s1Resist * 100);
    }
    if (!Wolf() && g_s2Charge < s_s2Hits && ++g_s2Charge >= s_s2Hits) Log("Wolf Spirit: charged (%d hits): %s starts it", s_s2Hits, s_keys[1].label);
    static unsigned told;
    if (told++ < 120) Log("charge: Sundial %d of %d%s, Wolf Spirit %d of %d%s", g_s1Charge, s_s1Hits, atomic_load(&g_sundialOn) ? " (on)" : "", g_s2Charge, s_s2Hits,
                          Wolf() ? " (on: no charge while it runs)" : "");
}
static void WolfSpirit(void)
{
    if (Wolf()) return;
    if (g_s2Charge < s_s2Hits) { Log("Wolf Spirit: %d of %d hits", g_s2Charge, s_s2Hits); return; }
    g_s2Charge = 0;
    g_wolfUntil = g_now + s_s2Seconds;
    atomic_store(&g_wolfOn, 1);
    g_wolves++;
    Log("Wolf Spirit: on for %.0f s: +%.0f%% damage, slashes at full damage on %d enemies, armour penetration %.0f", (double)s_s2Seconds,
        (double)s_s2Mult * 100, s_s2Targets, (double)s_s2Ap);
}

/* ---- Lord: the swing and its slash -------------------------------------------------------------------------------
 * A swing is told from her ability record: a melee ability that starts, or starts over. Its slash goes out when the
 * blade lands, or slash_delay s into a swing that hits nothing, to the enemies ahead of her the swing itself has not
 * hit. A melee hit with no swing known (a weapon whose swing is not in the list) starts one of its own, so every
 * weapon's hits send slashes. */
#define SWING_HITS 12
static struct { int active, pending; uint32_t id; float elapsed; double at; int32_t base; uint32_t hit[SWING_HITS]; int nhit; } g_swing;
static int32_t g_swingDamage;   /* her held weapon's last melee hit, before her bonuses */
static double g_slashAt = -100;   /* when her attack after a dash began: its first hit's time is logged against it */

/* Her slash as a plasma shot (Yui: a placeholder along her aim): the PLAS-1 Scorcher's bolt, its blast a look with no
 * damage, fired along the camera's own line from beside her. HellForge's damage event does not say
 * which projectile hit, so the bolt deals a damage row of its own of SHOT_MARK: a projectile hit of hers of 1 to
 * SHOT_MARK within a few seconds of a shot is the bolt's, and takes the slash's damage. A mark that is missed deals
 * next to nothing.
 *
 * The game itself draws no line to the crosshair when a gun fires: a shot leaves the muzzle the way the muzzle points
 * (ProjectileFire, game.dll+0x6128B0), and the body's animation is what turns the gun to the crosshair's point
 * (docs/research/aiming.md). A shot with no gun has no muzzle to leave, so it takes the camera's line itself. */
#define SCORCHER_BOLT 142u
#define SCORCHER_PACKAGE UINT64_C(0xC51F160470B34AE3)   /* packages/generated/loadout/plasma_rifle: the bolt's look */
#define SHOT_MARK 4
static struct { double until; int32_t amount; float from[3], dir[3]; uint32_t hit[SLASH_HITS]; int nhit; } g_shot;
static uint32_t g_left;   /* her left sword's unit (0: not spawned this mission) */
/* How far along the camera's line her crosshair's point is (len + 1: nothing within len), for the shot's log. Her
 * target is beyond her, so whatever the line meets before it has passed her is passed over, as are her own unit and
 * what she holds, leaves, and the zone faces some 2 m over the ground (0.2.0 aimed with the sight check's ray, which
 * stops on those: most shots flew at a point beside her head). Enemies stop it: they are what she aims at. */
static float CrosshairStop(const float cam[3], const float look[3], const float chest[3], float len, uint32_t* filt, uint32_t* unit, unsigned passed[3])
{
    uint32_t id, me = atomic_load(&g_avatar), mine[6] = {UnitOf(me), g_left, 0, 0, 0, 0}, slots[8] = {0};
    uintptr_t rec = InventoryRecord(me);
    *filt = *unit = 0;
    passed[0] = passed[1] = passed[2] = 0;
    if (!WorldId(&id)) return len + 1;
    if (rec && ReadAt(rec, slots, sizeof slots)) for (int k = 0; k < 4; k++) mine[2 + k] = UnitOf(slots[k]);   /* (the fifth, her held item, shares a slot's unit) */
    uint8_t hits[32 * 44];
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, cam, look, len, 2, 1, 0, 0x80000009u, mine[0], hits, 32);
    if (n > 32) n = 32;
    float before = (chest[0] - cam[0]) * look[0] + (chest[1] - cam[1]) * look[1] + (chest[2] - cam[2]) * look[2] + 0.5f, best = len + 1;
    for (uint32_t i = 0; i < n; i++)
    {
        float d;
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t hu = Word(hits + 44u * i + 28), f = ActorFilter(Word(hits + 44u * i + 32), hu);
        int hers = 0;
        for (int k = 0; k < 6; k++) hers |= hu && hu == mine[k];
        if (!isfinite(d)) continue;
        if (hers) { passed[0]++; continue; }
        if (f == FILTER_ZONE || f == FILTER_FOLIAGE) { passed[1]++; continue; }
        if (d < before) { passed[2]++; continue; }
        if (d < best) { best = d; *filt = f; *unit = hu; }
    }
    return best;
}
/* The bolt's rows before each shot: its armour penetration (Wolf Spirit's while it is on), and a life that ends at the
 * slash's reach, where its blast's look shows how far the slash went (0.2.2: it flew on and met enemies it then did
 * nothing to). The life is the reach over the bolt's own speed; the hit's own check of the reach stays, since a round
 * is only ended between frames. */
static float g_shotSpeed, g_shotLife;
static void ShotRows(float ap)
{
    HfDamageInfo* d = g_shotDamage && hf->damage_row ? (HfDamageInfo*)hf->damage_row(g_shotDamage) : NULL;
    if (d) for (int i = 0; i < 4; i++) d->armor_penetration[i] = (uint32_t)(ap + 0.5f);
    HfProjectileSettings* p = g_shotType && g_shotSpeed > 0 && hf->projectile_row ? (HfProjectileSettings*)hf->projectile_row(g_shotType) : NULL;
    if (!p) return;
    /* A round is ended between frames: at the Scorcher's 550 m/s a frame's step is 9 m and more, and the bolt ended
     * well short of a War Strider 12 m away (0.2.8, played). So the ending bolt is slow, and lives one frame longer
     * than the reach takes: it ends at the reach or up to two steps past it, never short. What it hits counts. */
    float speed = s_shotEnds ? fminf(s_shotSpeed, g_shotSpeed) : g_shotSpeed;
    p->velocity = speed;
    p->lifetime = s_shotEnds ? s_slashReach / speed + g_frame : g_shotLife;
    p->lifetime_variance = 0;
    /* under the crescent the bolt ends in nothing (Yui: it still left a blue blast); the mod's own white burst shows
     * where it lands */
    if (s_slashCrescent)
    {
        /* a straight line to the reach, no bounce: the crescent it stands for flies so */
        p->impact_explosion = p->expiry_explosion = 0;
        p->gravity = 0;
        p->drag = 0;
        p->ricochets = 0;
    }
}
static void ShotReady(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* d = g_shotDamage && hf->damage_row ? (HfDamageInfo*)hf->damage_row(g_shotDamage) : NULL;
    if (!d) { Log("her slash's shot: its damage row was not found: slash_shot is off"); g_shotType = 0; return; }
    d->standard_damage = d->durable_damage = SHOT_MARK;
    d->demolition = 0;
    d->push_force = 0;
    HfProjectileSettings* p = hf->projectile_row ? (HfProjectileSettings*)hf->projectile_row(g_shotType) : NULL;
    float speed = p ? p->velocity : 0, life = p ? p->lifetime : 0;
    /* (the game's spawn reads the row's speed and life where HellForge's layout names them; the Scorcher bolt's own
     * life is 0, so only the speed is asked to read as a bolt's) */
    g_shotSpeed = p && speed > 20 && speed < 3000 && life >= 0 && life < 120 ? speed : 0;
    g_shotLife = life;
    ShotRows(s_slashAp);
    Log("her slash's shot: its damage row marks its hits (%d standard and durable, armour penetration %u); the bolt flies %.0f m/s and lived %.2f s: %s", d->standard_damage,
        d->armor_penetration[0], (double)speed, (double)life, !g_shotSpeed ? "not a bolt's numbers, so its life stays and it flies on past the reach" : s_shotEnds ? "its life now ends at the slash's reach" : "shot_ends 0: it flies on");
    if (p) Log("her slash's shot: now %.0f m/s for %.3f s, its blast at the end is type %u", (double)p->velocity, (double)p->lifetime, p->expiry_explosion);
}
static int ShotPackage(void)
{
    static double next;
    static int state;
    if (g_now < next) return state;
    state = hf->load_package(self, SCORCHER_PACKAGE);
    next = g_now + (state == HF_PACKAGE_RESIDENT ? 10 : 0.5);
    return state;
}
/* count bolts from a point along a line, fanned 5 degrees apart (Wolf Spirit's); how many were fired. The host's or
 * a solo player's to call: HellForge fires no round for a joiner. */
/* (`side` and `width`: the crescent's length. Its bolts fly side by side along it, 0.7 m apart at most, so the slash
 * hits as wide as it is drawn. Yui: "scale the hitboxes to fit the crescent".)
 * They start along the crescent's curve too (0.7.8; Yui: the slash's hits did not curve with its look): the middle
 * ones ahead of the ends by the arc's bend (tools/lappland/slash_card.py's BEND, in half lengths), the way the card
 * bulges (CardPose: the way it flies, leant back by crescent_lean). */
#define CRESCENT_BEND 0.52f
static int FireBolts(const float from[3], const float dir[3], int count, float ap, const float side[3], float width)
{
    int sent = 0, rows = width > 0.7f ? (int)ceilf(width / 0.7f) + 1 : 1;
    if (rows > 9) rows = 9;
    ShotRows(ap);
    float up2[3] = {side[1] * dir[2] - side[2] * dir[1], side[2] * dir[0] - side[0] * dir[2], side[0] * dir[1] - side[1] * dir[0]};
    if (up2[2] < 0) for (int k = 0; k < 3; k++) up2[k] = -up2[k];
    float lean = fminf(fmaxf(s_crescentLean, 0), 85) * 0.01745329f, half = fminf(fmaxf(s_crescentSize, 0.5f), 10) * 0.5f, bulge[3];
    for (int k = 0; k < 3; k++) bulge[k] = cosf(lean) * dir[k] + sinf(lean) * up2[k];
    for (int i = 0; i < count; i++)
    {
        float a = ((float)i - (float)(count - 1) / 2) * 5.0f * 0.01745329f, c = cosf(a), sn = sinf(a);
        float d[3] = {dir[0] * c - dir[1] * sn, dir[0] * sn + dir[1] * c, dir[2]};
        for (int j = 0; j < rows; j++)
        {
            float u = rows > 1 ? (float)j / (float)(rows - 1) * 2 - 1 : 0, off = u * 0.5f * width;
            float ahead = rows > 1 ? CRESCENT_BEND * (1 - u * u) * half : 0;
            float f[3] = {from[0] + side[0] * off + bulge[0] * ahead, from[1] + side[1] * off + bulge[1] * ahead, from[2] + side[2] * off + bulge[2] * ahead};
            int r = hf->spawn_projectile(self, g_shotType, f, d);
            sent += r == HF_ACT_DONE || r == HF_ACT_REQUESTED || r == HF_ACT_QUEUED;
        }
    }
    return sent;
}
/* the crescent's length: across the way it flies, slanted up to a side by turns (as its card, CardPose) */
static void CrescentSide(const float dir[3], unsigned turn, float a[3])
{
    float h[3] = {dir[1], -dir[0], 0}, n = sqrtf(h[0] * h[0] + h[1] * h[1]);
    if (!(n > 0.01f)) { a[0] = 1; a[1] = a[2] = 0; return; }
    h[0] /= n; h[1] /= n;
    float u[3] = {h[1] * dir[2] - h[2] * dir[1], h[2] * dir[0] - h[0] * dir[2], h[0] * dir[1] - h[1] * dir[0]};
    float tilt = fminf(fmaxf(s_crescentTilt, 0), 80) * 0.01745329f, sd = (turn & 1) ? 1.0f : -1.0f;
    for (int k = 0; k < 3; k++) a[k] = sd * cosf(tilt) * h[k] + sinf(tilt) * u[k];
}

static unsigned g_cardTurn;
static void CardFan(const float from[3], const float dir[3], int count, unsigned turn);
static void Shot(void)
{
    float me[3], aim[3], cam[3], look[3];
    if (!PlayerPose(me, aim)) return;
    if (!View(cam, look, NULL))
    {
        memcpy(look, aim, sizeof look);
        cam[0] = me[0]; cam[1] = me[1]; cam[2] = me[2] + 1.5f;
    }
    /* It starts on the camera's own line, 0.7 m past the point of that line nearest her chest (beside her sword
     * shoulder), and flies along it: what the screen's centre is on is what it meets, at any distance. 0.2.1 started at
     * her chest and flew to the crosshair's point: right for a far point, but she stands left of the screen's centre,
     * so the shot crossed the screen to the right, up to 32 degrees off the camera's line for a point 2 m from her. */
    float chest[3] = {me[0], me[1], me[2] + 1.25f};
    float beside = (chest[0] - cam[0]) * look[0] + (chest[1] - cam[1]) * look[1] + (chest[2] - cam[2]) * look[2];
    if (beside < 0) beside = 0;
    float from[3] = {cam[0] + look[0] * (beside + 0.7f), cam[1] + look[1] * (beside + 0.7f), cam[2] + look[2] * (beside + 0.7f)};
    float dir[3] = {look[0], look[1], look[2]};
    float off = sqrtf(Dist2(from, chest));
    /* (what the line first meets beyond her, for the log: what the shot should hit) */
    uint32_t filt = 0, stopUnit = 0;
    unsigned passed[3];
    float stop = CrosshairStop(cam, look, chest, 150, &filt, &stopUnit, passed);
    int wolf = Wolf(), count = wolf ? s_s2Targets : 1, sent = 0;
    double base = g_swing.base > 0 ? g_swing.base : g_swingDamage > 0 ? g_swingDamage : s_slashBase;
    double amount = (s_slashDamage > 0 ? s_slashDamage : base * (wolf ? 1.0 : s_slashShare)) * Mult();
    float ap = wolf && s_s2Ap > s_slashAp ? s_s2Ap : s_slashAp;
    float side[3], width = s_slashCrescent ? fminf(fmaxf(s_crescentSize, 0.5f), 10) * 0.9f : 0;
    CrescentSide(dir, g_cardTurn, side);
    if (Asks())
    {
        /* a joiner: the host fires them for her (SlashMessage) */
        LpSlash ask = {{from[0], from[1], from[2]}, {dir[0], dir[1], dir[2]}, (uint32_t)count, (int32_t)fmin(amount, 1e7), ap, {side[0], side[1], side[2]}, width};
        sent = KbSend(HF_TO_HOST, LP_SLASH, &ask, sizeof ask) ? count : 0;
    }
    else sent = FireBolts(from, dir, count, ap, side, width);
    if (!sent) { static unsigned told; if (told++ < 5) Log("Lord: her slash's shot was refused%s", Asks() ? " (the host could not be asked)" : ""); return; }
    g_shot.until = g_now + 3;
    g_shot.amount = (int32_t)fmin(amount, 2e9);
    memcpy(g_shot.from, from, sizeof from);
    memcpy(g_shot.dir, dir, sizeof dir);
    g_shot.nhit = 0;
    g_shots += (unsigned)sent;
    if (s_slashCrescent)
    {
        LpArc arc = {{from[0], from[1], from[2]}, {dir[0], dir[1], dir[2]}, (uint32_t)count, g_cardTurn};
        CardFan(from, dir, count, g_cardTurn++);
        KbSend(HF_TO_ALL, LP_ARC, &arc, sizeof arc);
    }
    if (g_slashes++ < 60)
    {
        char on[80];
        if (stop < 150) snprintf(on, sizeof on, "first meets unit %08x (filter %08x) %.1f m past her", stopUnit, filt, (double)(stop - beside));
        else snprintf(on, sizeof on, "meets nothing within 150 m");
        Log("Lord: %d plasma shot%s for %.0f each (the swing's damage %.0f%s) along the camera's line, %.0f degrees %s the level, from %.2f m off her chest; the "
            "line %s (passed over: %u of hers, %u zone faces or leaves, %u before her); the camera is %.1f m behind her%s", sent,
            sent == 1 ? "" : "s", amount, base, wolf ? ", Wolf Spirit" : "", fabs(asin(dir[2])) * 57.29578, dir[2] < 0 ? "below" : "above", (double)off, on,
            passed[0], passed[1], passed[2], (double)beside, ShotPackage() == HF_PACKAGE_RESIDENT ? "" : " (the bolt's look is still loading)");
    }
}
static void Slash(void)
{
    g_swing.pending = 0;
    /* (a joiner fires no round of her own, so her slash is always the shot the host fires for her) */
    /* (the crescent flies on a hidden shot of its own, whatever slash_shot says) */
    if ((s_slashShot || s_slashCrescent || Asks()) && g_shotType && s_slashReach > 0) { Shot(); return; }
    if (Asks()) return;
    float me[3], aim[3], cam[3], look[3];
    if (s_slashReach <= 0 || !PlayerPose(me, aim)) return;
    if (!View(cam, look, NULL))
    {
        memcpy(look, aim, sizeof look);
        cam[0] = me[0]; cam[1] = me[1]; cam[2] = me[2] + 1.5f;
    }
    /* The slash runs along the ground the way the camera looks: its heading only. A swing is not aimed, and the camera of
     * a Helldiver who is not aiming looks down at the ground a few metres ahead, so a cone about its own line passed
     * over every enemy further out (0.1.0: no slash past 5 m). */
    float hx = look[0], hy = look[1], hn = sqrtf(hx * hx + hy * hy);
    if (!(hn > 0.05f)) { hx = aim[0]; hy = aim[1]; hn = sqrtf(hx * hx + hy * hy); }
    if (!(hn > 0.05f)) return;
    hx /= hn;
    hy /= hn;
    float chest[3] = {me[0], me[1], me[2] + 1.2f};
    struct { uint32_t e; float d; } c[8];
    int nc = 0, known = 0, reach = 0, ahead = 0, blocked = 0, refused = 0;
    float nearD = 1e30f, nearOff = 0, nearSide = 0, nearUp = 0;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        float q[3];
        int swung = 0;
        for (int j = 0; j < g_swing.nhit; j++) swung |= g_swing.hit[j] == e;
        if (!e || swung || !TargetPos(e, g_foeRes[k], q)) continue;
        known++;
        float vx = q[0] - chest[0], vy = q[1] - chest[1], vz = q[2] - chest[2], flat2 = vx * vx + vy * vy, d2 = flat2 + vz * vz;
        if (d2 > s_slashReach * s_slashReach) continue;
        reach++;
        float along = vx * hx + vy * hy, side = fabsf(vx * hy - vy * hx), off = along > 0 ? atan2f(side, along) * 57.29578f : 180;
        if (d2 < nearD) { nearD = d2; nearOff = off; nearSide = side; nearUp = vz; }
        /* ahead of her: within slash_angle of the heading, or within a metre of its line (a big enemy up close), and
         * not far above or below the ground the slash runs on */
        if (along <= 0 || (off > s_slashAngle && side > 1.0f) || fabsf(vz) > 2.0f + 0.25f * sqrtf(flat2) || !Alive(e)) continue;
        ahead++;
        if (nc == 8 && d2 >= c[7].d) continue;
        int at = nc < 8 ? nc++ : 7;
        while (at > 0 && c[at - 1].d > d2) { c[at] = c[at - 1]; at--; }
        c[at].e = e;
        c[at].d = d2;
    }
    int wolf = Wolf(), want = wolf ? s_s2Targets : s_slashTargets, sent = 0;
    double base = g_swing.base > 0 ? g_swing.base : g_swingDamage > 0 ? g_swingDamage : s_slashBase;
    double amount = base * (wolf ? 1.0 : s_slashShare) * Mult();
    for (int i = 0; i < nc && sent < want; i++)
    {
        float root[3];
        if (!Pos(c[i].e, root) || !InSight(cam, look, root, c[i].e)) { blocked++; continue; }
        if (!Hurt(c[i].e, amount, 0)) { refused++; continue; }
        sent++;
        if (g_slashes++ < 40) Log("Lord: a slash of %.0f to an enemy %.1f m away (the swing's damage %.0f%s)", amount, sqrt(c[i].d), base, wolf ? ", Wolf Spirit" : "");
    }
    /* a slash that reached nobody says why (a log of what was hit alone cannot show what was passed over) */
    static unsigned told;
    if (sent || told++ >= 40) return;
    if (!reach) Log("Lord: a slash reached nobody: %d enemies known, none within %.0f m (the swing hit %d)", known, (double)s_slashReach, g_swing.nhit);
    else
        Log("Lord: a slash reached nobody: %d enemies known, %d within %.0f m, %d of them ahead (%d out of sight, %d refused); the nearest is %.1f m away, "
            "%.0f degrees off her heading, %.1f m to its side, %.1f m %s her chest (the swing hit %d)",
            known, reach, (double)s_slashReach, ahead, blocked, refused, sqrt(nearD), (double)nearOff, (double)nearSide, fabs(nearUp), nearUp < 0 ? "below" : "above", g_swing.nhit);
}
static void SwingFrame(void)
{
    uint32_t me = atomic_load(&g_avatar), id = 0;
    float el = 0;
    int act = g_alive && RunningAbility(me, &id, &el) && MeleeAbility(id);
    if (act && (!g_swing.active || id != g_swing.id || el + 0.05f < g_swing.elapsed))
    {
        if (g_swing.pending) Slash();   /* the swing before, cut short by this one */
        g_swing.at = g_now;
        g_swing.pending = 1;
        g_swing.nhit = 0;
        g_swing.base = 0;
        if (g_swings++ < 200)
        {
            uint32_t sl[8] = {0};
            uintptr_t inv = InventoryRecord(me);
            uint32_t sel = inv && ReadAt(inv, sl, sizeof sl) ? sl[7] : 0, held = sel >= 1 && sel <= 3 ? sl[sel - 1] : 0;
            Log("Lord: a swing (melee ability %u; in hand: slot %u, %016llx)", id, sel, (unsigned long long)ResOf(held));
        }
    }
    g_swing.active = act;
    g_swing.id = id;
    g_swing.elapsed = el;
    if (g_swing.pending && g_now - g_swing.at >= s_slashDelay) Slash();
}
static void HitsFrame(void)
{
    unsigned in = atomic_load(&g_hitIn), out = atomic_load(&g_hitOut);
    if (in - out > HITQ) out = in - HITQ;
    for (; out != in; out++)
    {
        HerHit h = g_hitQ[out % HITQ];
        if (h.owner)
        {
            /* another player's hit, dealt here: its target silenced here, and she is told (her charge is her machine's) */
            Other* o = &g_others[h.owner - 1];
            LpHit m = {NetOf(h.e), h.base, (uint32_t)h.slash};
            float at[3];
            Silence(h.e);
            if (h.slash && TargetPos(h.e, ResOf(h.e), at))
            {
                LpMark sp = {0, 0, {at[0], at[1], at[2]}, 1};
                SparkAt(at);
                KbSend(HF_TO_ALL, LP_MARK, &sp, sizeof sp);
            }
            if (o->peer && KbSend(o->peer, LP_HIT, &m, sizeof m)) g_served[3]++;
            continue;
        }
        if (h.slash)
        {
            float at[3];
            g_slashHits++;
            if (TargetPos(h.e, ResOf(h.e), at)) SparkAt(at);
        }
        else
        {
            g_meleeHits++;
            g_swingDamage = h.base;
            if (g_slashAt > 0 && g_now - g_slashAt < 3)
            {
                static unsigned told;
                if (told++ < 12) Log("Wolf's Path: her attack landed %.2f s after it began (her slash moves for %.2f s)", g_now - g_slashAt, (double)s_dashSlashFrames / 30.0);
                g_slashAt = -100;
            }
            if (!g_swing.active && g_now - g_swing.at > 0.6)
            {
                /* no swing of hers is known for this hit: one of its own, its slash at once */
                uint32_t id = 0;
                float el = 0;
                static unsigned told;
                if (RunningAbility(atomic_load(&g_avatar), &id, &el) && told++ < 8) Log("Lord: a melee hit while ability %u runs, which is not in the swing list", id);
                g_swing.at = g_now;
                g_swing.pending = 1;
                g_swing.nhit = 0;
                g_swing.base = 0;
            }
            if (h.base > g_swing.base) g_swing.base = h.base;
            if (g_swing.nhit < SWING_HITS) g_swing.hit[g_swing.nhit++] = h.e;
        }
        Charge();
        Silence(h.e);
    }
    atomic_store(&g_hitOut, in);
    /* the blade has landed: its slash goes out with it, past the enemies it hit */
    if (g_swing.pending && g_swing.nhit) Slash();
}

/* ---- Z: her two swords ---------------------------------------------------------------------------------------------
 * Her right hand's is a weapon: an entity copy of the CQC-2 Saber with her sword's model (hellforge-data.json), taken
 * into her sidearm's slot and given back as Mostima's wand is (kitbase wield: spawned at her feet, 0.75 s for its
 * spawn, the inventory's take, her switch request; back: a new sidearm of her own kind the same way).
 * Her left hand's is only a model: a unit of the same model with no physics of the Saber's (a body of its own would
 * fall and be dragged back each frame), spawned once a mission and set at her left hand each frame while the right
 * one is in her hand (as Hoshino's shield bands ride her shield), hidden otherwise. It is held as
 * her right hand holds its own: the right sword's pose against attach_hand_r, read once, on attach_hand_l, then
 * turned and moved by left_turn_ and left_ (the two hands' frames need not mirror: the numbers are for Yui to set). */
#define UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
static HfFn_WorldSpawnUnit s_spawnUnit;
static HfFn_MainWorld s_mainWorld;
static HfFn_UnitSetUnitVisibility s_unitShow;
static HfFn_UnitWorldPose s_worldPose;
static HfFn_UnitSetLocalPose s_setPose;
static HfFn_CanGetResource s_canGet;
static HfFn_UnitNode s_unitNode;
static HfFn_UnitHasNode s_unitHasNode;
static int g_unitsReady;
static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static void UnitsInstall(void)
{
    s_spawnUnit = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    s_mainWorld = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    s_unitShow = (HfFn_UnitSetUnitVisibility)Fn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    s_worldPose = (HfFn_UnitWorldPose)Fn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    s_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    s_canGet = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    s_unitNode = (HfFn_UnitNode)Fn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    s_unitHasNode = (HfFn_UnitHasNode)Fn("UnitHasNode", 0x1FE590, "40 53 48 83 EC 20 8B DA E8 23 F3 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10");
    g_unitsReady = s_spawnUnit && s_mainWorld && s_unitShow && s_worldPose && s_setPose && s_canGet && s_unitNode && s_unitHasNode;
}
/* the engine's name hash (the upper half of its 64-bit murmur), as a unit's joints are named */
static uint32_t NameHash(const char* str)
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
/* one of her hands' attach joints in the world (16 floats: its x, y and z axes and its place, 4 each); NULL: not there */
static const float* HandPose(uint32_t unit, int right)
{
    static uint32_t of[2];
    static int32_t node[2] = {-1, -1};
    right = right ? 1 : 0;
    if (!unit || !g_unitsReady) return NULL;
    if (unit != of[right])
    {
        uint32_t h = NameHash(right ? "attach_hand_r" : "attach_hand_l");
        of[right] = unit;
        node[right] = s_unitHasNode(unit, h) ? (int32_t)s_unitNode(unit, h) : -1;
        if (node[right] < 0) Log("her swords: her %s hand's attach joint is not on her unit %08x", right ? "right" : "left", unit);
    }
    return node[right] >= 0 ? s_worldPose(unit, node[right]) : NULL;
}

enum { W_IDLE, W_PACKAGE, W_SPAWNED, W_HELD, W_BACKPUT, W_BACKPACKAGE, W_BACKSPAWNED };
static int g_w;
static uint32_t g_sword, g_wOld, g_wNew, g_wSel;
static uint64_t g_wOldRes, g_wPkg;
static double g_wAt, g_wSwapAt;
/* A weapon leaves her hand by the game's own switch before it is taken from her slot (as Hoshino and Hina do it).
 * Played (0.4.2): her sword, taken from her hand as her sidearm came back, left her holding her gun as a sword: its
 * own putting away never ran. So her primary is asked for first, and the take waits 0.8 s and for her inventory's
 * held item to be another (3 s at most). */
static double g_wPutAt;
static int InHand(uint32_t me, uint32_t item, uint32_t* selection)
{
    uint32_t sl[8] = {0};
    uintptr_t rec = InventoryRecord(me);
    if (!rec || !ReadAt(rec, sl, sizeof sl)) return 0;
    if (selection) *selection = sl[7];
    return item && sl[4] == item;
}
/* a weapon the take dropped is removed 0.5 s later (Mostima 0.3.2 removed it in the take's frame and the game crashed
 * a minute after quick toggles) */
static struct { uint32_t e; uint64_t res; double at; } g_wGone[4];
static void SwordRemoveNow(uint32_t e, uint64_t res)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    if (e && ResOf(e) == res && remove && em) remove(em, e);
}
static void SwordRemove(uint32_t e, uint64_t res)
{
    for (int i = 0; i < 4; i++)
        if (!g_wGone[i].e) { g_wGone[i].e = e; g_wGone[i].res = res; g_wGone[i].at = g_now + 0.5; return; }
    SwordRemoveNow(e, res);
}
static void SwordAbort(const char* why)
{
    if (g_w == W_IDLE) return;
    Log("her swords: stopped (%s)", why);
    if (g_inMission && g_sword) SwordRemoveNow(g_sword, g_swordEntity);
    g_sword = g_wNew = 0;
    g_w = W_IDLE;
}
/* A weapon with a scabbard: its Equipment type record names a second unit (+0xC8), made with the weapon (the instance's
 * +8, 48 bytes per index in the Equipment manager) and linked to her holster node for as long as she carries it. A
 * "?" sat on her hip while her sword was out: a scabbard whose unit the game does not have. Her sword has none, so
 * its own is hidden, and her sidearm's before the sidearm goes. */
static uint32_t ScabbardUnit(uint32_t e)
{
    uintptr_t m = (uintptr_t)hf_global_EquipmentManager(self), arr;
    uint32_t i, u = 0;
    if (!e || !m || !Lookup(m + 0x20, e, 1048576, &i) || i >= 0x10000 || !(arr = Pointer(m + 0x40))) return 0;
    return ReadAt(arr + 48u * i + 8, &u, 4) ? u : 0;
}
/* the scabbard unit a kind's record names, and whether the game has it: 1, 0, or -1 for none or unknown */
static int ScabbardKind(uint64_t res, uint64_t* unit)
{
    HfFn_EquipmentTypeRecord type = hf_fn_EquipmentTypeRecord(self);
    uintptr_t r = type && res ? (uintptr_t)type(res) : 0;
    *unit = 0;
    if (!r || !ReadAt(r + 0xC8, unit, 8) || !*unit) return -1;
    return s_canGet ? (int)(s_canGet(UNIT_TYPE, *unit) & 1) : -1;
}
static void ScabbardHide(uint32_t e, const char* whose)
{
    static uint32_t told[4];
    uint32_t u = ScabbardUnit(e);
    if (!u || !s_unitShow) return;
    s_unitShow(u, 0, 1);
    for (int i = 0; i < 4; i++)
    {
        if (told[i] == u) return;
        if (!told[i]) { told[i] = u; Log("her swords: %s scabbard is unit %08x: hidden", whose, u); return; }
    }
}
/* Her swap's two waits, as Hina's gun (Yui: "see how hina does it"; a flat 0.75 s and 0.8 s showed):
 * - a spawned weapon is taken two frames after its spawn once it reads as its kind, 1.5 s at most. Taken in its spawn
 *   frame it stays where it was made; it reads the frame it is asked for.
 * - a weapon in her hand is put away until her selection reads the primary and it has left her hand, 0.1 s at least;
 *   else 0.8 s and out of her hand, 3 s at most. */
static unsigned g_wFrame;
static int SpawnTaken(uint32_t e, uint64_t res) { return g_frames >= g_wFrame + 2 && (ResOf(e) == res || g_now >= g_wAt); }
static int PutDone(uint32_t me, uint32_t item)
{
    uint32_t sel = 0;
    double t = g_now - g_wPutAt;
    int held = InHand(me, item, &sel);
    if (t < 0.1) return 0;
    if (sel == KB_SLOT_PRIMARY && !held) return 1;
    return t >= 0.8 && (!held || t >= 3);
}
static void ZPress(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[8] = {0};
    uintptr_t rec;
    if (g_now < g_wSwapAt + 0.9) return;   /* a swap a moment ago: let it settle */
    if (Asks() && g_w == W_IDLE)
    {
        /* a joiner: an entity she spawned would be this machine's alone, and her sidearm is not hers to remove, so
         * her swords are drawn over the sidearm she holds (DrawnFrame) and her swings are that sidearm's */
        g_cosmetic = !g_cosmetic;
        g_wSwapAt = g_now - 1.0;
        Log("her swords: %s (a joiner's: drawn over her sidearm while it is in her hand)", g_cosmetic ? "out" : "away");
        return;
    }
    if (g_w == W_HELD)
    {
        uint32_t sel = 0;
        int held = InHand(me, g_sword, &sel) || sel == KB_SLOT_SECONDARY;
        if (held) WieldAsk(KB_SLOT_PRIMARY, "her sword put away before it goes");
        g_wPutAt = held ? g_now : g_now - 1;
        g_w = W_BACKPUT;
        Log("her swords: away (her sidearm %016llx back)%s", (unsigned long long)g_wOldRes, held ? "; put away first, her primary drawn" : "; not in her hand");
        return;
    }
    if (g_w != W_IDLE) return;
    if (!g_swordEntity || !WieldReady()) { Log("her swords: off (no sword was added, or the game's code is not the reviewed one)"); return; }
    if (!(rec = InventoryRecord(me)) || !ReadAt(rec, slots, sizeof slots)) { Log("her swords: her inventory was not found"); return; }
    g_wSel = slots[7] >= 1 && slots[7] <= 3 ? slots[7] : 1;
    g_wOld = slots[1];
    g_wOldRes = ResOf(g_wOld);
    g_wPkg = 0;
    {
        uint64_t a = 0, b = 0;
        int la = ScabbardKind(HF_ENTITY_CQC2_SABER, &a), lb = ScabbardKind(g_wOldRes, &b);
        Log("her swords: scabbards: the Saber's kind names unit %016llx (%s); her sidearm's kind names %016llx (%s), its own is unit %08x", (unsigned long long)a,
            la < 0 ? "none" : la ? "loaded" : "not loaded", (unsigned long long)b, lb < 0 ? "none" : lb ? "loaded" : "not loaded", ScabbardUnit(g_wOld));
    }
    if (!LoadoutPackage(HF_ENTITY_CQC2_SABER, &g_wPkg)) g_wPkg = 0;   /* the Saber's sounds and swings (her model is in the mod's own package) */
    g_wPutAt = g_now - 1;
    if (g_wSel == KB_SLOT_SECONDARY && g_wOld) { WieldAsk(KB_SLOT_PRIMARY, "her sidearm put away before it goes"); g_wPutAt = g_now; }
    g_w = W_PACKAGE;
    g_wAt = g_now + 8;
    Log("her swords: out (her selection %u, her sidearm %u, %016llx; the Saber's package %016llx)", g_wSel, g_wOld, (unsigned long long)g_wOldRes, (unsigned long long)g_wPkg);
}
static void SwordFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    for (int i = 0; i < 4; i++)
        if (g_wGone[i].e && g_now >= g_wGone[i].at) { SwordRemoveNow(g_wGone[i].e, g_wGone[i].res); g_wGone[i].e = 0; }
    if (g_w == W_IDLE) return;
    if (!g_alive || !InventoryRecord(me)) { SwordAbort("she is down or gone"); return; }
    if (g_w >= W_BACKPUT && ResOf(g_sword) == g_swordEntity) ScabbardHide(g_sword, "her sword's");   /* (on her hip meanwhile) */
    switch (g_w)
    {
    case W_BACKPUT:
        if (!PutDone(me, g_sword)) break;
        if (InHand(me, g_sword, NULL)) Log("her swords: still in her hand after 3 s (no primary to draw?): taken from it");
        g_wPkg = 0;
        if (g_wOldRes && !LoadoutPackage(g_wOldRes, &g_wPkg)) g_wPkg = 0;
        g_w = W_BACKPACKAGE;
        g_wAt = g_now + 8;
        break;
    case W_PACKAGE:
    case W_BACKPACKAGE:
    {
        int st = g_wPkg ? hf->load_package(self, g_wPkg) : HF_PACKAGE_RESIDENT;
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_wAt) SwordAbort("a package did not load in 8 s"); break; }
        if (g_w == W_PACKAGE)
        {
            /* (Mostima 0.3.1 crashed the game drawing a wand whose model was not loaded) */
            if (s_canGet && !(s_canGet(UNIT_TYPE, g_swordEntity) & 1)) { SwordAbort("her sword's model is not loaded (this mod's data did not build: see the session's log)"); break; }
            if (!(g_sword = SpawnNear(g_swordEntity, "her sword"))) { SwordAbort("no sword came"); break; }
            g_w = W_SPAWNED;
        }
        else if (g_wOldRes)
        {
            if (!(g_wNew = SpawnNear(g_wOldRes, "a sidearm of her own kind"))) { g_wOldRes = 0; break; }
            g_w = W_BACKSPAWNED;
        }
        else
        {
            WieldDrop(me, g_sword, 0x4);
            SwordRemove(g_sword, g_swordEntity);
            g_sword = 0;
            WieldAsk(g_wSel == 2 ? 1 : g_wSel, "her own weapon back in hand");
            g_w = W_IDLE;
            g_wSwapAt = g_now;
            Log("her swords: away (she had no sidearm)");
            break;
        }
        g_wAt = g_now + 1.5;   /* the latest (SpawnTaken) */
        g_wFrame = g_frames;
        break;
    }
    case W_SPAWNED:
        /* (not seen at her feet while it waits to be taken) */
        if (s_unitShow && UnitOf(g_sword)) s_unitShow(UnitOf(g_sword), 0, 1);
        if (!SpawnTaken(g_sword, g_swordEntity) || !PutDone(me, g_wOld)) break;
        if (ResOf(g_sword) != g_swordEntity) { SwordAbort("the sword does not read as one"); break; }
        ScabbardHide(g_wOld, "her sidearm's");   /* before it goes: an orphan of it would stay on her hip */
        WieldTake(me, g_sword, KB_SLOT_SECONDARY);   /* drops her sidearm */
        if (s_unitShow && UnitOf(g_sword)) s_unitShow(UnitOf(g_sword), 1, 1);
        if (g_wOld) SwordRemove(g_wOld, g_wOldRes);
        WieldAsk(KB_SLOT_SECONDARY, "her sword in hand");
        g_w = W_HELD;
        g_wSwapAt = g_now;
        Log("her swords: in her hands (entity %u)", g_sword);
        break;
    case W_HELD:
        if (ResOf(g_sword) != g_swordEntity) SwordAbort("the sword is gone");
        else ScabbardHide(g_sword, "her sword's");   /* each frame, should the game show it again */
        break;
    case W_BACKSPAWNED:
        if (s_unitShow && UnitOf(g_wNew)) s_unitShow(UnitOf(g_wNew), 0, 1);
        if (!SpawnTaken(g_wNew, g_wOldRes)) break;
        if (ResOf(g_wNew) != g_wOldRes) { Log("her swords: her new sidearm does not read as one: the sword stays"); g_w = W_HELD; break; }
        WieldTake(me, g_wNew, KB_SLOT_SECONDARY);   /* drops the sword */
        if (s_unitShow && UnitOf(g_wNew)) s_unitShow(UnitOf(g_wNew), 1, 1);
        if (s_unitShow && UnitOf(g_sword)) s_unitShow(UnitOf(g_sword), 0, 1);   /* (the dropped sword, until it is removed) */
        SwordRemove(g_sword, g_swordEntity);
        FillUp(g_wNew);
        {
            uint32_t sel = 0;
            InHand(me, 0, &sel);
            if (sel != g_wSel) WieldAsk(g_wSel, "her own weapon back in hand");
            Log("her swords: away, her sidearm %u back (slot %u in her hand, %u wanted)", g_wNew, sel, g_wSel);
        }
        g_wSwapAt = g_now;
        g_sword = g_wNew = 0;
        g_w = W_IDLE;
        break;
    default: g_w = W_IDLE;
    }
}

/* ---- her slash's look: a crescent on a card ------------------------------------------------------------------------
 * Yui: "a black crescent with bottom side longer than the top and a white glow", drawn "the brush drawing method we
 * use on the client's mod", and "the curve should face the enemies". A card cut to the arc from a 2 x 1 rectangle
 * (tools/lappland/slash_card.py: a whole rectangle showed over an explosion), whose shader paints the arc as brush
 * strokes (shaders/, HellForge's "refract" host: black over the finished scene). The arc bulges the way the slash
 * flies. The card lies along that way, slanted to a side as a swing is and leant back so it is seen from behind her.
 * It flies the slash's line to slash_reach and thins at the end, which the shader reads as its fade. */
#define CARDS 8
static struct { uint32_t unit; int shown, turn; double start; float from[3], dir[3]; } g_card[CARDS];
static uint64_t g_cardRes;
static unsigned g_cardsThrown;
static void CardHide(int i) { if (g_card[i].unit && g_card[i].shown) { s_unitShow(g_card[i].unit, 0, 1); g_card[i].shown = 0; } }
/* the card's pose `p` of the way along (0 to 1); 0 for a line straight up or down */
static int CardPose(int i, float p, float out[16])
{
    const float* dir = g_card[i].dir;
    float h[3] = {dir[1], -dir[0], 0}, n = sqrtf(h[0] * h[0] + h[1] * h[1]);
    if (!(n > 0.01f)) return 0;
    h[0] /= n; h[1] /= n;   /* level, to the right of the way it flies */
    float u[3] = {h[1] * dir[2] - h[2] * dir[1], h[2] * dir[0] - h[0] * dir[2], h[0] * dir[1] - h[1] * dir[0]};   /* up, square to both */
    /* its length: across the way, slanted up to a side by turns, the long horn's end the low one */
    float tilt = fminf(fmaxf(s_crescentTilt, 0), 80) * 0.01745329f, side = (g_card[i].turn & 1) ? 1.0f : -1.0f;
    float a[3], up2[3], b[3], nn[3];
    for (int k = 0; k < 3; k++) a[k] = side * cosf(tilt) * h[k] + sinf(tilt) * u[k];
    /* the way it bulges: the way it flies, leant back by crescent_lean so the arc is seen from behind and above */
    up2[0] = a[1] * dir[2] - a[2] * dir[1]; up2[1] = a[2] * dir[0] - a[0] * dir[2]; up2[2] = a[0] * dir[1] - a[1] * dir[0];
    if (up2[2] < 0) for (int k = 0; k < 3; k++) up2[k] = -up2[k];
    float lean = fminf(fmaxf(s_crescentLean, 0), 85) * 0.01745329f;
    for (int k = 0; k < 3; k++) b[k] = cosf(lean) * dir[k] + sinf(lean) * up2[k];
    nn[0] = b[1] * a[2] - b[2] * a[1]; nn[1] = b[2] * a[0] - b[0] * a[2]; nn[2] = b[0] * a[1] - b[1] * a[0];
    float reach = fmaxf(s_slashReach, 2), d = 1.0f + (reach - 1.0f) * p;
    /* (taller than built while it starts: the shader holds its white back by that) */
    float grow = p < 0.2f ? 0.5f + 0.5f * (p / 0.2f) : 1, thin = p < 0.2f ? 1.3f - 0.3f * (p / 0.2f) : p < 0.55f ? 1 : 1 - 0.65f * (p - 0.55f) / 0.45f;
    float w = fminf(fmaxf(s_crescentSize, 0.5f), 10) * grow * 0.5f;   /* (the card is 2 wide) */
    float pose[16] = {a[0], a[1], a[2], nn[0], nn[1], nn[2], b[0], b[1], b[2], g_card[i].from[0] + dir[0] * d, g_card[i].from[1] + dir[1] * d, g_card[i].from[2] + dir[2] * d, w, 1, w * thin, 0};
    memcpy(out, pose, sizeof pose);
    return 1;
}
static void CardThrow(const float from[3], const float dir[3], int turn)
{
    static unsigned told;
    int slot = 0;
    float l[16];
    if (!s_slashCrescent || !g_unitsReady || !g_cardRes) return;
    if (!(s_canGet(UNIT_TYPE, g_cardRes) & 1)) { if (told++ < 3) Log("her slash's crescent: its card is not loaded (the mod's data did not build: the session's log says why)"); return; }
    slot = -1;
    for (int i = 0; i < CARDS && slot < 0; i++) if (g_card[i].unit && !g_card[i].shown) slot = i;
    for (int i = 0; i < CARDS && slot < 0; i++) if (!g_card[i].unit) slot = i;
    if (slot < 0) { slot = 0; for (int i = 1; i < CARDS; i++) if (g_card[i].start < g_card[slot].start) slot = i; }   /* all flying: the oldest */
    memcpy(g_card[slot].from, from, 12);
    memcpy(g_card[slot].dir, dir, 12);
    g_card[slot].turn = turn;
    g_card[slot].start = g_now;
    if (!CardPose(slot, 0, l)) return;
    if (!g_card[slot].unit)
    {
        void* world = s_mainWorld();
        float at[16] = {l[0], l[1], l[2], 0, l[3], l[4], l[5], 0, l[6], l[7], l[8], 0, l[9], l[10], l[11], 1};
        uint64_t res = g_cardRes, name = 0;
        void* u = world ? s_spawnUnit(world, &res, &name, at, 0, 0, 1, 0) : NULL;
        if (!u || !ReadAt((uintptr_t)u + 8, &g_card[slot].unit, 4) || !g_card[slot].unit) { g_card[slot].unit = 0; if (told++ < 3) Log("her slash's crescent: its card did not spawn"); return; }
        g_card[slot].shown = 1;
    }
    s_setPose(g_card[slot].unit, 0, l);
    if (!g_card[slot].shown) { s_unitShow(g_card[slot].unit, 1, 1); g_card[slot].shown = 1; }
    if (g_cardsThrown++ < 6) Log("her slash's crescent: card %d (unit %08x) flies from %.1f %.1f %.1f", slot, g_card[slot].unit, (double)from[0], (double)from[1], (double)from[2]);
}
/* `count` crescents fanned as her bolts are (FireBolts) */
static void CardFan(const float from[3], const float dir[3], int count, unsigned turn)
{
    for (int i = 0; i < count && i < CARDS; i++)
    {
        float a = ((float)i - (float)(count - 1) / 2) * 5.0f * 0.01745329f, c = cosf(a), sn = sinf(a);
        float d[3] = {dir[0] * c - dir[1] * sn, dir[0] * sn + dir[1] * c, dir[2]};
        CardThrow(from, d, (int)(turn + (unsigned)i));
    }
}
static void CardFrame(void)
{
    float l[16];
    for (int i = 0; i < CARDS; i++)
    {
        if (!g_card[i].unit || !g_card[i].shown) continue;
        double life = fmaxf(s_slashReach, 2) / fminf(fmaxf(s_crescentSpeed, 5), 200);
        float p = (float)((g_now - g_card[i].start) / life);
        if (p >= 1 || p < 0) { CardHide(i); continue; }
        if (CardPose(i, p, l)) s_setPose(g_card[i].unit, 0, l);
    }
}
static void ArcMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    LpArc m;
    float at[3];
    memcpy(&m, payload, sizeof m);
    Other* o = OtherOfPeer(peer, 0);
    if (!o || !Plays(o) || !caster || caster != o->avatar || !EntityPos(caster, at)) return;
    for (int k = 0; k < 3; k++) if (!isfinite(m.from[k]) || !isfinite(m.dir[k])) return;
    float n = sqrtf(m.dir[0] * m.dir[0] + m.dir[1] * m.dir[1] + m.dir[2] * m.dir[2]);
    if (n < 0.9f || n > 1.1f || Dist2(m.from, at) > 8.0f * 8.0f || m.count < 1 || m.count > CARDS) return;
    CardFan(m.from, m.dir, (int)m.count, m.turn);
}
/* ---- the white burst where her slash lands, and the mark over a silenced enemy -------------------------------------
 * Two more cards painted by shaders (shaders/, the "refract" host), facing this machine's camera. The burst grows and
 * thins in 0.2 s, which its shader reads as its fade. The mark (Yui's picture: a black lightning bolt with an X over
 * it, both outlined in white) stays over the enemy's top while it is silenced. */
#define SPARKS 8
#define MARKS 24
static struct { uint32_t unit; int shown; double start; float at[3]; } g_spark[SPARKS];
static struct { uint32_t unit, ent; int shown; double since, until; float top; } g_mark[MARKS];
static uint64_t g_sparkRes, g_markRes;
static unsigned g_sparksShown, g_marksShown;
/* a card at `at` facing the camera, `w` wide and `w * thin` tall; 0 when the camera is not known */
static int FacePose(const float at[3], float w, float thin, float out[16])
{
    float cam[3], fwd[3];
    if (!View(cam, fwd, NULL)) return 0;
    float right[3] = {fwd[1], -fwd[0], 0}, h = sqrtf(right[0] * right[0] + right[1] * right[1]);
    if (!(h > 0.01f)) return 0;
    right[0] /= h; right[1] /= h;
    float up[3] = {right[1] * fwd[2] - right[2] * fwd[1], right[2] * fwd[0] - right[0] * fwd[2], right[0] * fwd[1] - right[1] * fwd[0]};
    float pose[16] = {right[0], right[1], right[2], fwd[0], fwd[1], fwd[2], up[0], up[1], up[2], at[0], at[1], at[2], w, 1, w * thin, 0};
    memcpy(out, pose, sizeof pose);
    return 1;
}
/* a card unit of `res` spawned at a pose; 0 when it cannot be */
static uint32_t FxSpawn(uint64_t res, const float l[16])
{
    void* world = g_unitsReady && res && (s_canGet(UNIT_TYPE, res) & 1) ? s_mainWorld() : NULL;
    float at[16] = {l[0], l[1], l[2], 0, l[3], l[4], l[5], 0, l[6], l[7], l[8], 0, l[9], l[10], l[11], 1};
    uint64_t r = res, name = 0;
    uint32_t unit = 0;
    void* u = world ? s_spawnUnit(world, &r, &name, at, 0, 0, 1, 0) : NULL;
    if (!u || !ReadAt((uintptr_t)u + 8, &unit, 4)) return 0;
    return unit;
}
static void SparkAt(const float at[3])
{
    float l[16];
    int slot = -1;
    if (!s_slashCrescent || !(s_sparkSize > 0) || !g_unitsReady || !FacePose(at, 0.1f, 1, l)) return;
    for (int i = 0; i < SPARKS && slot < 0; i++) if (g_spark[i].unit && !g_spark[i].shown) slot = i;
    for (int i = 0; i < SPARKS && slot < 0; i++) if (!g_spark[i].unit) slot = i;
    if (slot < 0) { slot = 0; for (int i = 1; i < SPARKS; i++) if (g_spark[i].start < g_spark[slot].start) slot = i; }
    if (!g_spark[slot].unit && !(g_spark[slot].unit = FxSpawn(g_sparkRes, l)))
    {
        static unsigned told;
        if (told++ < 3) Log("her slash's burst: its card did not spawn (the mod's data did not build: the session's log says why)");
        return;
    }
    memcpy(g_spark[slot].at, at, 12);
    g_spark[slot].start = g_now;
    s_setPose(g_spark[slot].unit, 0, l);
    if (!g_spark[slot].shown) { s_unitShow(g_spark[slot].unit, 1, 1); g_spark[slot].shown = 1; }
    if (g_sparksShown++ < 4) Log("her slash's burst: card %d at %.1f %.1f %.1f", slot, (double)at[0], (double)at[1], (double)at[2]);
}
static void MarkAdd(uint32_t e, float seconds)
{
    int slot = -1;
    if (!e || !(seconds > 0)) return;
    for (int i = 0; i < MARKS && slot < 0; i++) if (g_mark[i].ent == e) slot = i;
    for (int i = 0; i < MARKS && slot < 0; i++) if (!g_mark[i].ent) slot = i;
    if (slot < 0) return;
    if (g_mark[slot].ent != e) { g_mark[slot].since = g_now; g_mark[slot].top = 0; }
    g_mark[slot].ent = e;
    g_mark[slot].until = g_now + fminf(seconds, 120);
}
static void MarkMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    LpMark m;
    memcpy(&m, payload, sizeof m);
    if (Hosting() || !KbFinite(m.at, 3) || !isfinite(m.seconds)) return;   /* (the host's word only) */
    if (m.spark) { SparkAt(m.at); return; }
    uint32_t e = NetOk(m.net) ? EntityOfNet(m.net) : 0;
    if (e && FoeKind(ResOf(e))) MarkAdd(e, m.seconds);
}
static void FxFrame(void)
{
    float l[16];
    for (int i = 0; i < SPARKS; i++)
    {
        if (!g_spark[i].unit || !g_spark[i].shown) continue;
        float p = (float)((g_now - g_spark[i].start) / 0.2);
        if (p >= 1 || p < 0) { s_unitShow(g_spark[i].unit, 0, 1); g_spark[i].shown = 0; continue; }
        if (FacePose(g_spark[i].at, s_sparkSize * (0.45f + 0.55f * p), 1 - 0.6f * p, l)) s_setPose(g_spark[i].unit, 0, l);
    }
    for (int i = 0; i < MARKS; i++)
    {
        uint8_t d[24];
        float root[3];
        uint32_t e = g_mark[i].ent;
        if (!e) continue;
        int on = s_silenceMark && g_unitsReady && g_now < g_mark[i].until && Alive(e) && Descriptor(e, d) && UnitNode(Word(d + 12), 0, root);
        /* (her HUD draws the mark on the screen where it runs: Yui, "do it on the hud". The card is for a player without it.) */
        if (on && GetTickCount64() - atomic_load(&g_hudMs) < 1500) on = 0;
        if (!on)
        {
            if (g_mark[i].unit && g_mark[i].shown) { s_unitShow(g_mark[i].unit, 0, 1); g_mark[i].shown = 0; }
            if (!(g_now < g_mark[i].until) || !Alive(e)) g_mark[i].ent = 0;
            continue;
        }
        if (!(g_mark[i].top > 0)) { g_mark[i].top = UnitTop(Word(d + 12), root); if (!(g_mark[i].top > 0.3f)) g_mark[i].top = 2.0f; }
        float size = fminf(fmaxf(s_markSize, 0.2f), 5), pop = (float)fmin((g_now - g_mark[i].since) / 0.15, 1.0);
        float at[3] = {root[0], root[1], root[2] + g_mark[i].top + 0.35f + size * 0.5f};
        if (!FacePose(at, size * (0.4f + 0.6f * pop), 1, l)) continue;
        if (!g_mark[i].unit && !(g_mark[i].unit = FxSpawn(g_markRes, l)))
        {
            static unsigned told;
            if (told++ < 3) Log("her silence mark: its card did not spawn (the mod's data did not build: the session's log says why)");
            g_mark[i].ent = 0;
            continue;
        }
        s_setPose(g_mark[i].unit, 0, l);
        if (!g_mark[i].shown)
        {
            s_unitShow(g_mark[i].unit, 1, 1); g_mark[i].shown = 1;
            if (g_marksShown++ < 6) Log("her silence mark: over entity %u (its top %.1f m over its root)", e, (double)g_mark[i].top);
        }
    }
}
/* her left hand's sword (g_left: its unit). g_off: it hung on her left hand's joint (kitbase), so that it moves with
 * the hand; set each frame instead where the engine's link is not there, or with left_sword 2. */
static KbOff g_off;
static int g_leftShown;
static float g_hold[12];         /* how her right hand holds its sword: the sword's axes (9) and place (3) in the hand's frame */
static int g_holdKnown;
static void LeftShow(int on)
{
    if (g_left && on != g_leftShown) { s_unitShow(g_left, (uint8_t)on, 1); g_leftShown = on; }
}
static void LeftFrame(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[8] = {0};
    uintptr_t rec = InventoryRecord(me);
    uint8_t d[24];
    /* shown while the right one is the weapon in her hand */
    int held = s_leftSword && g_unitsReady && g_w == W_HELD && g_alive && g_now > g_wSwapAt + 0.3 && rec && ReadAt(rec, slots, sizeof slots) &&
               slots[1] == g_sword && slots[7] == 2 && Descriptor(me, d) && Quad(d) == AVATAR;
    if (!held) { KbOffLoose(&g_off); LeftShow(0); return; }
    uint32_t unit = Word(d + 12), swordUnit = UnitOf(g_sword);
    const float* hr = HandPose(unit, 1);
    float r[16], l[16];
    if (hr) memcpy(r, hr, sizeof r);
    const float* hl = HandPose(unit, 0);
    if (!hr || !hl) { LeftShow(0); return; }
    memcpy(l, hl, sizeof l);
    if (!g_holdKnown && swordUnit)
    {
        const float* sw = s_worldPose(swordUnit, 0);
        if (sw)
        {
            float s[16];
            memcpy(s, sw, sizeof s);
            for (int a = 0; a < 3; a++)
                for (int k = 0; k < 3; k++) g_hold[3 * a + k] = s[4 * a] * r[4 * k] + s[4 * a + 1] * r[4 * k + 1] + s[4 * a + 2] * r[4 * k + 2];
            for (int k = 0; k < 3; k++) g_hold[9 + k] = (s[12] - r[12]) * r[4 * k] + (s[13] - r[13]) * r[4 * k + 1] + (s[14] - r[14]) * r[4 * k + 2];
            /* Read once the sword is in her hand: while she draws it, it is still on its way there (0.7.6 read it
             * 0.4 s after the take, 0.36 m off, and her left sword sat that far from her hand). In her hand it is
             * within 5 cm of the hand's node; 1.5 s after the swap it is taken as it is. */
            float off = sqrtf(g_hold[9] * g_hold[9] + g_hold[10] * g_hold[10] + g_hold[11] * g_hold[11]);
            if (off > 0.05f && g_now < g_wSwapAt + 1.5) { LeftShow(0); return; }
            g_holdKnown = 1;
            Log("her swords: her right hand holds its sword with x (%.2f %.2f %.2f), y (%.2f %.2f %.2f), z (%.2f %.2f %.2f) at (%.3f %.3f %.3f) in the hand's frame",
                (double)g_hold[0], (double)g_hold[1], (double)g_hold[2], (double)g_hold[3], (double)g_hold[4], (double)g_hold[5], (double)g_hold[6],
                (double)g_hold[7], (double)g_hold[8], (double)g_hold[9], (double)g_hold[10], (double)g_hold[11]);
        }
    }
    if (!g_holdKnown) { LeftShow(0); return; }
    int hang = kb_offReady && s_leftSword == 1;
    if (!g_left && !hang)
    {
        void* world = s_mainWorld();
        if (!world || !g_leftUnit || !(s_canGet(UNIT_TYPE, g_leftUnit) & 1)) return;
        uint64_t res = g_leftUnit, name = 0;
        float pose[16];
        memcpy(pose, l, sizeof pose);
        void* u = s_spawnUnit(world, &res, &name, pose, 0, 0, 1, 0);
        if (!u || !ReadAt((uintptr_t)u + 8, &g_left, 4) || !g_left) { static unsigned told; if (told++ < 3) Log("her swords: her left sword did not spawn"); g_left = 0; return; }
        g_leftShown = 1;
        Log("her swords: her left sword is unit %08x", g_left);
    }
    /* the sword in the hand's frame: the right hand's hold, turned about the sword's own x, y and z and moved along them */
    float ax = s_leftTurn[0] * 0.01745329f, ay = s_leftTurn[1] * 0.01745329f, az = s_leftTurn[2] * 0.01745329f;
    float cx = cosf(ax), sx = sinf(ax), cy = cosf(ay), sy = sinf(ay), cz = cosf(az), sz = sinf(az);
    float t[9] = {cy * cz, cy * sz, -sy, sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy, cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy};
    float h[12];
    for (int a = 0; a < 3; a++)
        for (int k = 0; k < 3; k++) h[3 * a + k] = t[3 * a] * g_hold[k] + t[3 * a + 1] * g_hold[3 + k] + t[3 * a + 2] * g_hold[6 + k];
    for (int k = 0; k < 3; k++) h[9 + k] = g_hold[9 + k] + s_leftMove[0] * g_hold[k] + s_leftMove[1] * g_hold[3 + k] + s_leftMove[2] * g_hold[6 + k];
    if (hang)
    {
        if (!g_leftUnit || !KbOffPut(&g_off, g_leftUnit, unit, "attach_hand_l", h)) { LeftShow(0); return; }
        if (g_left != g_off.unit) { if (g_left) s_unitShow(g_left, 0, 1); g_left = g_off.unit; g_leftShown = 1; Log("her swords: her left sword is unit %08x, hung on her left hand", g_left); }
        LeftShow(1);
        return;
    }
    KbOffLoose(&g_off);
    float pose[16];
    for (int a = 0; a < 3; a++)
        for (int j = 0; j < 3; j++) pose[3 * a + j] = h[3 * a] * l[j] + h[3 * a + 1] * l[4 + j] + h[3 * a + 2] * l[8 + j];
    for (int j = 0; j < 3; j++) pose[9 + j] = l[12 + j] + h[9] * l[j] + h[10] * l[4 + j] + h[11] * l[8 + j];
    pose[12] = pose[13] = pose[14] = 1;
    pose[15] = 0;
    s_setPose(g_left, 0, pose);
    LeftShow(1);
}

/* ---- co-op: her swords on every machine ----------------------------------------------------------------------------
 * Her two swords drawn on a Helldiver of this machine's world: units of the sword's model with no physics, set at the
 * hands' attach joints each frame, as her own left one is. For another player who plays her, and for herself as a
 * joiner: her sword's entity would be this machine's alone, so there her swords are a look over the sidearm she holds
 * and her swings are that sidearm's. What that Helldiver holds as its sidearm is hidden meanwhile. */
static int32_t HandNode(uint32_t unit, int right)
{
    uint32_t h = NameHash(right ? "attach_hand_r" : "attach_hand_l");
    return s_unitHasNode(unit, h) ? (int32_t)s_unitNode(unit, h) : -1;
}
/* a sword at a hand's joint (l: the joint's world pose), turned about its own x, y and z and moved along them */
static void HandSet(uint32_t sword, const float l[16], const float turn[3], const float move[3])
{
    float ax = turn[0] * 0.01745329f, ay = turn[1] * 0.01745329f, az = turn[2] * 0.01745329f;
    float cx = cosf(ax), sx = sinf(ax), cy = cosf(ay), sy = sinf(ay), cz = cosf(az), sz = sinf(az);
    float t[9] = {cy * cz, cy * sz, -sy, sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy, cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy};
    float pose[16];
    for (int a = 0; a < 3; a++)
        for (int j = 0; j < 3; j++) pose[3 * a + j] = t[3 * a] * l[j] + t[3 * a + 1] * l[4 + j] + t[3 * a + 2] * l[8 + j];
    for (int j = 0; j < 3; j++) pose[9 + j] = l[12 + j] + move[0] * l[j] + move[1] * l[4 + j] + move[2] * l[8 + j];
    pose[12] = pose[13] = pose[14] = 1;
    pose[15] = 0;
    s_setPose(sword, 0, pose);
}
static void DrawnShow(Drawn* w, int on)
{
    if (w->shown == on) return;
    for (int k = 0; k < 2; k++) if (w->unit[k]) s_unitShow(w->unit[k], (uint8_t)on, 1);
    w->shown = on;
}
static void DrawnFrame(Drawn* w, uint32_t avatar, int want, const float turn[3], const float move[3])
{
    static const float none[3] = {0, 0, 0};
    uint8_t d[24];
    uint32_t slots[8] = {0};
    uintptr_t rec;
    if (!g_unitsReady || !g_leftUnit) return;
    if (!want || !avatar || !Descriptor(avatar, d) || Quad(d) != AVATAR)
    {
        DrawnShow(w, 0);
        if (w->hid)
        {
            /* what was hidden shows again, if that Helldiver still has it */
            if ((rec = InventoryRecord(w->avatar)) && ReadAt(rec, slots, sizeof slots) && slots[1] && UnitOf(slots[1]) == w->hid) s_unitShow(w->hid, 1, 1);
            w->hid = 0;
        }
        return;
    }
    uint32_t body = Word(d + 12);
    if (avatar != w->avatar || body != w->body)
    {
        w->avatar = avatar;
        w->body = body;
        w->node[0] = HandNode(body, 0);
        w->node[1] = HandNode(body, 1);
        if (w->node[0] < 0 || w->node[1] < 0) Log("co-op: entity %u's unit %08x has no hand joints: her swords are not drawn on it", avatar, body);
    }
    if (w->node[0] < 0 || w->node[1] < 0) { DrawnShow(w, 0); return; }
    for (int k = 0; k < 2; k++)
    {
        const float* l = s_worldPose(body, w->node[k]);
        float hand[16];
        if (!l) { DrawnShow(w, 0); return; }
        memcpy(hand, l, sizeof hand);
        if (!w->unit[k])
        {
            void* world = s_mainWorld();
            if (!world || !(s_canGet(UNIT_TYPE, g_leftUnit) & 1)) return;
            uint64_t res = g_leftUnit, name = 0;
            float pose[16];
            memcpy(pose, hand, sizeof pose);
            void* u = s_spawnUnit(world, &res, &name, pose, 0, 0, 1, 0);
            if (!u || !ReadAt((uintptr_t)u + 8, &w->unit[k], 4) || !w->unit[k]) { w->unit[k] = 0; return; }
            w->shown = -1;   /* (a new unit: shown or hidden again below) */
            Log("co-op: her %s sword drawn on entity %u is unit %08x", k ? "right" : "left", avatar, w->unit[k]);
        }
        HandSet(w->unit[k], hand, k ? none : turn, k ? none : move);
    }
    DrawnShow(w, 1);
    uint32_t held = (rec = InventoryRecord(avatar)) && ReadAt(rec, slots, sizeof slots) && slots[7] == 2 && slots[1] ? UnitOf(slots[1]) : 0;
    if (held && held != w->hid) { s_unitShow(held, 0, 1); w->hid = held; }
}
/* her swords are what she holds now (for the other machines, and a joiner's own look) */
static int SwordsHeld(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[8] = {0};
    uintptr_t rec = InventoryRecord(me);
    if (!g_alive || !rec || !ReadAt(rec, slots, sizeof slots) || slots[7] != 2 || !slots[1]) return 0;
    return g_cosmetic ? 1 : g_w == W_HELD && slots[1] == g_sword && g_now > g_wSwapAt + 0.3;
}

/* ---- co-op: the messages ------------------------------------------------------------------------------------------- */
static void NetFromPlayers(void);
static void StateMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    LpState s;
    memcpy(&s, payload, sizeof s);
    Other* o = OtherOfPeer(peer, 1);
    if (!o || !KbFinite(&s.mult, 8)) return;
    s.mult = fminf(fmaxf(s.mult, 1), 30);
    s.ap = fminf(fmaxf(s.ap, 0), 12);
    for (int k = 0; k < 3; k++) { s.turn[k] = fminf(fmaxf(s.turn[k], -180), 180); s.move[k] = fminf(fmaxf(s.move[k], -1), 1); }
    int was = Plays(o);
    o->st = s;
    o->seen = g_now;
    if (caster) { o->avatar = caster; o->net = NetOf(caster); }
    if (!was && Plays(o))
        Log("co-op: player %016llx plays Lappland (their Helldiver is entity %u, network %u)%s", (unsigned long long)peer, o->avatar, o->net,
            Hosting() ? ": this machine deals her hits' bonus, her silences, her slashes and her cuts" : "");
}
/* a joiner's slash: its bolts are fired here, on the host */
static void SlashMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    static unsigned told;
    LpSlash s;
    memcpy(&s, payload, sizeof s);
    Other* o = OtherOfPeer(peer, 0);
    float at[3], n = s.dir[0] * s.dir[0] + s.dir[1] * s.dir[1] + s.dir[2] * s.dir[2];
    const char* why = NULL;
    if (!Hosting()) why = "this machine is not the host";
    else if (!o || !Plays(o) || !caster || caster != o->avatar) why = "its sender is not known to play her";
    else if (!KbFinite(s.from, 6) || !isfinite(s.ap) || fabsf(n - 1) > 0.05f) why = "numbers that are not a point and a direction";
    else if (s.count < 1 || s.count > 5 || s.amount < 1 || s.amount > 10000000) why = "a count or a damage out of range";
    else if (!EntityPos(caster, at) || Dist2(at, s.from) > 8.0f * 8.0f) why = "it does not start beside her";
    else if (g_now - o->slashAt < 0.12) why = "too soon after her last";
    else if (!g_shotType) why = "the plasma shot is off here";
    if (why) { if (told++ < 20) Log("co-op: a slash another player asked for was refused: %s", why); return; }
    o->slashAt = g_now;
    float sl = sqrtf(s.side[0] * s.side[0] + s.side[1] * s.side[1] + s.side[2] * s.side[2]);
    int wide = KbFinite(s.side, 3) && isfinite(s.width) && fabsf(sl - 1) < 0.05f && s.width > 0 && s.width <= 12;
    int sent = FireBolts(s.from, s.dir, (int)s.count, fminf(fmaxf(s.ap, 0), 12), s.side, wide ? s.width : 0);
    if (!sent) { if (told++ < 20) Log("co-op: a slash another player asked for could not be fired"); return; }
    o->shot.until = g_now + 3;
    o->shot.amount = s.amount;
    memcpy(o->shot.from, s.from, sizeof s.from);
    memcpy(o->shot.dir, s.dir, sizeof s.dir);
    o->shot.nhit = 0;
    if (g_served[1] < 20) Log("co-op: %d plasma shot%s fired for player %016llx, %d each", sent, sent == 1 ? "" : "s", (unsigned long long)peer, s.amount);
    g_served[1] += (unsigned)sent;
}
/* a joiner's Wolf's Path: what she passed is cut here, on the host */
static void CutMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    static unsigned told;
    LpCut c;
    memset(&c, 0, sizeof c);
    memcpy(&c, payload, bytes < sizeof c ? bytes : sizeof c);
    Other* o = OtherOfPeer(peer, 0);
    float at[3];
    const char* why = NULL;
    if (!Hosting()) why = "this machine is not the host";
    else if (!o || !Plays(o) || !caster || caster != o->avatar) why = "its sender is not known to play her";
    else if (c.count < 1 || c.count > CUT_MAX || bytes != 8 + 4 * c.count) why = "a bad list";
    else if (c.amount < 1 || c.amount > 10000000) why = "a damage out of range";
    else if (!EntityPos(caster, at)) why = "her Helldiver is not known here";
    else if (g_now - o->cutAt < 0.01) why = "too soon after her last";
    if (why) { if (told++ < 20) Log("co-op: cuts another player asked for were refused: %s", why); return; }
    o->cutAt = g_now;
    int cut = 0;
    for (uint32_t i = 0; i < c.count; i++)
    {
        uint32_t e = EntityOfNet(c.net[i]);
        uint64_t res = e ? ResOf(e) : 0;
        float p[3];
        if (!e || !FoeKind(res) || !Alive(e) || !TargetPos(e, res, p) || Dist2(p, at) > (52.0f + s_s3Distance) * (52.0f + s_s3Distance)) continue;
        AddFoe(e, res);
        g_hurtAp = s_s3Ap;
        cut += Hurt(e, c.amount, (int)(o - g_others) + 1);
        g_hurtAp = 0;
    }
    if (g_served[2] < 20) Log("co-op: %d of %u enemies cut for player %016llx's Wolf's Path, %d each", cut, c.count, (unsigned long long)peer, c.amount);
    g_served[2] += (unsigned)cut;
}
/* one of her hits, told by the host: it charges her skills as a hit seen here would */
static void HitMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    LpHit h;
    memcpy(&h, payload, sizeof h);
    if (!Asks() || !kb_kit_on || h.base < 0 || h.base > 100000000) return;
    QueueHit(EntityOfNet(h.target), h.base, h.slash != 0, 0);
    if (g_fromHost++ < 10) Log("co-op: the host told of her %s hit (%u so far)", h.slash ? "slash's" : "melee", g_fromHost);
}
/* Each frame, the kit picked or not: the role, her state told to the others, the others' swords, and on a host that
 * stands by what is done for the others */
static void CoopFrame(void)
{
    static double stateAt;
    static LpState last;
    kb_coopOn = s_coop != 0;
    atomic_store(&g_roleA, KbRole());
    if (!KbInCoop()) return;
    LpState s;
    memset(&s, 0, sizeof s);
    s.mult = 1;
    if (kb_kit_on && g_alive)
    {
        s.flags = LP_PLAYING | (SwordsHeld() ? LP_HELD : 0) | (Wolf() ? LP_WOLF : 0) | (g_inSmoke ? LP_SMOKE : 0);
        s.mult = (float)Mult();
        s.ap = Wolf() ? s_s2Ap : 0;
        memcpy(s.turn, s_leftTurn, sizeof s.turn);
        memcpy(s.move, s_leftMove, sizeof s.move);
    }
    /* on a change at once, else once a second while she is played */
    int changed = memcmp(&s, &last, sizeof s) != 0;
    if ((changed && g_now - stateAt > 0.1) || (s.flags && g_now - stateAt > 1.0))
    {
        KbSend(HF_TO_ALL, LP_STATE, &s, sizeof s);
        last = s;
        stateAt = g_now;
    }
    for (int i = 0; i < KB_PEERS; i++)
    {
        Other* o = &g_others[i];
        if (!o->peer) continue;
        DrawnFrame(&o->drawn, o->avatar, Plays(o) && (o->st.flags & LP_HELD), o->st.turn, o->st.move);
        ShroudOther(o);
    }
    if (kb_kit_on || !Hosting()) return;
    if (!NetOk(g_avatarNet)) NetFromPlayers();
    if (g_shotType && AnyPlays()) ShotPackage();
    HitsFrame();
    SilenceFrame();
}

/* ---- Wolf's Path (key_s3): Blaze's stepped slide, further and faster, cutting and silencing what it passes -----------
 * The Helldiver's slide animation (the Dodge Probe's events), with her moved a step each frame along a set path by the
 * Warp Pack's setters: each step looks ahead at knee and chest height (walls and structures stop it; bodies and enemies
 * do not: she goes through what she cuts) and finds the ground where it lands. No hit lands on her while she slides. */
#define EV_SLIDE 0x3064EDCCu
#define EV_SLIDE_EXIT 0xB3AB4072u
#define EV_STAND 0xF2F926ABu
#define EV_IDLE 0xFF6F5373u
#define EV_WALK 0xF8B62730u
#define EV_JOG 0x6337D460u
typedef void (*AnimEventFn)(void* mgr, uint32_t entity, uint32_t event, uint8_t flag, uint32_t one);
static AnimEventFn g_anim;
static void SendAnim(uint32_t entity, uint32_t event)
{
    void* mgr = (void*)Pointer(game + 0x3326DE8);
    if (g_anim && mgr && entity) g_anim(mgr, entity, event, 0, 1);
}
/* Her dash pose: a clip of Yui's own (yui/lappland/dash, in data/) in place of the slide's, while she dashes only. The
 * slide is three states of layer 1 of the Helldiver's state machine, once for crouching and once for standing; its
 * start and loop states each blend 5 clips by horizontal aim (docs/research/helldiver-state-machine.md, section 8).
 * As Blaze's swing: the loaded machine is found by the engine's own lookup, its lists checked against the game's
 * before any write, and the game's ids go back when the dash is over. Every Helldiver of this machine shares the
 * machine: one that slides during her dash slides in her pose. */
#define SM_TYPE UINT64_C(0xA486D4045106165C)
#define SM_NAME UINT64_C(0x4D1C334D294DFA97)
#define ANIM_TYPE UINT64_C(0x931E336D7646CC26)
#define DASH_CLIP UINT64_C(0xE78558878EEB5D1F)
#define DEFLECT_CLIP UINT64_C(0xE78558878EEB5D21)   /* her left sword's deflect, 0.33 s (Wolf's Shroud) */
#define REC_CLIP UINT64_C(0xE78558878EEB5D20)    /* her recovery where Wolf's Path lands (the step only) */
#define DASH_CLIP_LEN 1.5f   /* her clip's length (its header) */
#define SLIDE_START {UINT64_C(0xBC025188D79C20AB), UINT64_C(0x82C85FF630D9FD77), UINT64_C(0xCE22CF85EAA34D2F), UINT64_C(0xCF2D0ABA3CB5644C), UINT64_C(0x990B5EEDBA847A5E)}
#define SLIDE_LOOP {UINT64_C(0x7380A307A54C695D), UINT64_C(0x309C1905E90B67E2), UINT64_C(0x312B718358E16687), UINT64_C(0x5D06C7E788411215), UINT64_C(0x7380A307A54C695D)}
/* (the clip list's, the playback speed's and the event entries' place in the file; how many entries and the first
 * one's event; the game's five clips) */
static const struct { uint32_t clips, speed, events, nev, first; uint64_t game[5]; } kDash[4] = {
    {0x257F8, 0x25C08, 0x25820, 29, 0xC3B52186u, SLIDE_START}, {0x311F0, 0x31648, 0x31218, 32, 0xC3B52186u, SLIDE_START},
    {0x25298, 0x25690, 0x252C0, 28, 0xB3AB4072u, SLIDE_LOOP}, {0x30C48, 0x31088, 0x30C70, 31, 0xB3AB4072u, SLIDE_LOOP}};
/* What takes a slide state to another while she dashes, and so drops her pose part of the way (0.3.2, played: "weird
 * sometimes"): the start state's own end (it goes to the loop, which starts her clip over), the game's sprint and jog,
 * a fall and its landings (a step she is moved over), and the steep-ground slide (rocks). For her dash these entries'
 * events are made ones nobody sends (the event plus 1, as Blaze's legs are freed), so the state holds her pose until
 * the dash's own exit. Death, prone, the dive, jumps and melee stay. */
static const uint32_t kQuiet[] = {0xC3B52186u, 0x2113EA75u, 0x6337D460u, 0x7ACD1186u, 0xAD3636B0u, 0x75E9ADA3u, 0xCD95BCD1u, 0xFE265687u,
                                  0xF10CCEE4u, 0x47F619C5u, 0x68896BABu, 0xABA8202Eu, 0x9409F835u, 0x8BE3CDC7u};
static uint32_t g_evGame[4][64];   /* each state's event entries as the game has them (event, target) */
static int Quiet(uint32_t ev) { for (size_t i = 0; i < sizeof kQuiet / sizeof kQuiet[0]; i++) if (kQuiet[i] == ev) return 1; return 0; }
typedef void* (*SmGetFn)(void* manager, const uint64_t* type, const uint64_t* name, uint64_t* resolved);
static uintptr_t g_sm;        /* the loaded machine (its file's first byte); 0 not found */
static int g_smState;         /* 0 not looked for, 1 found, -1 not to be had */
static int g_poseOn;
static double g_poseOffAt;
static unsigned g_poses;
static int PoseWrite(uintptr_t at, const void* v, size_t n)
{
    uint8_t got[256];
    return n <= sizeof got && !hf->write(at, v, n) && !hf->read(at, got, n) && !memcmp(got, v, n);
}
static int PoseFind(void)
{
    if (g_smState) return g_smState > 0;
    g_smState = -1;
    if (!s_canGet || !hf->code_matches(exe + 0x5F2290, "4C 89 44 24 18 48 89 54 24 10 53 55 56 57 41 55 41 56 41 57 48 83 EC 30 44 8B 99 C0 02 00 00 33 F6"))
    {
        Log("her dash pose: off (the engine's resource lookup is not the reviewed code)");
        return 0;
    }
    uintptr_t core = Pointer(exe + 0x1A10208), manager = core ? Pointer(core + 0x3F8) : 0;
    if (!manager || !(s_canGet(SM_TYPE, SM_NAME) & 1)) { g_smState = 0; return 0; }   /* not loaded yet: asked again */
    uint64_t type = SM_TYPE, name = SM_NAME, resolved = 0;
    uintptr_t data = (uintptr_t)((SmGetFn)(exe + 0x5F2290))((void*)manager, &type, &name, &resolved);
    for (int i = 0; data && i < 4; i++)
    {
        uint64_t got[5];
        float speed = 0;
        int ours = 1, games = 1;
        if (hf->read(data + kDash[i].clips, got, sizeof got) || hf->read(data + kDash[i].speed, &speed, 4)) { data = 0; break; }
        for (int k = 0; k < 5; k++) { ours &= got[k] == DASH_CLIP; games &= got[k] == kDash[i].game[k]; }
        /* the game's own, or hers from an earlier write the game did not reload */
        if (!(games || ours) || !(speed > 0.05f && speed < 20)) { data = 0; break; }
        /* its events: the game's, or quieted ones from an earlier write (put back as the game's) */
        uint32_t* ev = g_evGame[i];
        if (hf->read(data + kDash[i].events, ev, 8 * kDash[i].nev)) { data = 0; break; }
        for (uint32_t k = 0; k < kDash[i].nev; k++) if (Quiet(ev[2 * k] - 1)) ev[2 * k]--;
        if (ev[0] != kDash[i].first) data = 0;
    }
    if (!data) { Log("her dash pose: off (the Helldiver's state machine is not as the game ships it there: another mod's?)"); return 0; }
    g_sm = data;
    g_smState = 1;
    Log("her dash pose: the Helldiver's state machine found; her clip %s", s_canGet(ANIM_TYPE, DASH_CLIP) & 1 ? "is loaded" : "is NOT loaded (the mod's data/ patch)");
    return 1;
}
static void PoseSet(int on)
{
    if (on && (!s_dashPose || !PoseFind())) on = 0;
    if (on && !(s_canGet(ANIM_TYPE, DASH_CLIP) & 1))
    {
        static unsigned told;
        if (told++ < 3) Log("her dash pose: her clip is not loaded: the game's slide plays");
        on = 0;
    }
    if (on) g_poseOffAt = 0;
    if (on == g_poseOn || !g_sm) return;
    int bad = 0;
    for (int i = 0; i < 4; i++)
    {
        uint64_t want[5];
        /* (while she moves: the clip's first part in the move's time) */
        float speed = on ? fminf(s_dashPoseSplit, DASH_CLIP_LEN) / fmaxf(s_s3Time, 0.05f) : 1.0f;
        for (int k = 0; k < 5; k++) want[k] = on ? DASH_CLIP : kDash[i].game[k];
        bad += !PoseWrite(g_sm + kDash[i].clips, want, sizeof want);
        bad += !PoseWrite(g_sm + kDash[i].speed, &speed, 4);
        uint32_t ev[64];
        memcpy(ev, g_evGame[i], 8 * kDash[i].nev);
        for (uint32_t k = 0; on && k < kDash[i].nev; k++) if (Quiet(ev[2 * k])) ev[2 * k]++;
        bad += !PoseWrite(g_sm + kDash[i].events, ev, 8 * kDash[i].nev);
    }
    g_poseOn = on;
    if (on) g_poses++;
    if (g_poses <= 4 || bad) Log("her dash pose: %s%s", on ? "hers for this dash" : "the game's slide back", bad ? " (some writes failed)" : "");
}
/* The animation events her unit is sent during a dash, for the log (the Dodge Probe's and Blaze's hook on the engine's
 * event trigger): what the game itself asks of her while she is moved. The first dozen dashes of a mission. */
typedef uint64_t (*TrigFn)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static TrigFn o_trigger;
static atomic_uint g_myUnit, g_evN;
/* while the pose after plays: an event that takes her elsewhere (a dive, a jump, a swing, death) ends it without the
 * dash's own exit, which would cut into what she now does */
static atomic_int g_afterOn, g_afterTook, g_afterSword;   /* (g_afterSword: one of a sword's three swings) */
static int Takes(uint32_t e)
{
    static const uint32_t k[] = {0xDA2AA4D7u, 0x13AEB16Bu, 0x02888514u, 0xA8FBD3CDu, 0xAF687FD6u, 0x45FA1230u, 0x5188A4E4u, 0xB65540ABu,
                                 0xA8A77297u, 0x46A591EBu, 0x8DEF4609u, 0xEEC0DD8Du, 0x27854699u, 0x1946A255u, 0x47D8E74Bu};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (k[i] == e) return 1;
    return 0;
}
static atomic_ullong g_evStartMs, g_evUntilMs;
static struct { _Atomic uint32_t ev, ms; } g_evLog[40];
/* Her slash's body in the slide's own state (0.4.6; Yui: "replace a base temporarily and play that instead of the
 * slash"): played in the swing's states her legs were not the clip's (0.4.5, played), and in the slide's state her
 * dash pose shows whole. The swing still runs for its hit, and its body events are held back from her machine
 * meanwhile: the seven that take layers 0 and 1 into a swing state, the left arm's pose (layer 18) and aim_hip. Its
 * arm events pass: the sword arm's layer sits over the slide's state and holds her clip as before. */
#define EV_AIM_HIP 0x6BD9C5E3u
#define EV_EXIT_AIM_HIP 0x8BCD9161u
static atomic_int g_baseOn, g_baseAim;
static atomic_uint g_baseHeld;
static int SwingEvent(uint32_t e)
{
    static const uint32_t k[] = {
        0x27854699u, 0x8DEF4609u, 0xEEC0DD8Du, 0x46A591EBu, 0xA8A77297u, 0x1946A255u, 0x47D8E74Bu, 0x1B0C7B25u, 0x2338E02Eu, 0x371E78ADu, EV_AIM_HIP};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (k[i] == e) return 1;
    return 0;
}
static uint64_t TrigDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t unit = atomic_load_explicit(&g_myUnit, memory_order_relaxed);
    if (unit && (uint32_t)a == unit)
    {
        unsigned long long now = GetTickCount64();
        if (atomic_load_explicit(&g_afterOn, memory_order_relaxed) && Takes((uint32_t)b))
        {
            atomic_store(&g_afterTook, 1);
            if ((uint32_t)b == 0x8DEF4609u || (uint32_t)b == 0xEEC0DD8Du || (uint32_t)b == 0x27854699u) atomic_store(&g_afterSword, 1);
        }
        if (now < atomic_load(&g_evUntilMs))
        {
            unsigned n = atomic_fetch_add(&g_evN, 1);
            if (n < 40) { atomic_store(&g_evLog[n].ev, (uint32_t)b); atomic_store(&g_evLog[n].ms, (uint32_t)(now - atomic_load(&g_evStartMs))); }
        }
        if ((uint32_t)b == EV_EXIT_AIM_HIP) atomic_store(&g_baseAim, 0);
        if (atomic_load_explicit(&g_baseOn, memory_order_relaxed) && SwingEvent((uint32_t)b))
        {
            if ((uint32_t)b == EV_AIM_HIP) atomic_store(&g_baseAim, 1);
            atomic_fetch_add(&g_baseHeld, 1);
            return 0;
        }
    }
    return o_trigger(a, b, c, d);
}
static void TrigHook(void)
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
    if (hf->hook(self, t, (void*)TrigDetour, (void**)&o_trigger) || !o_trigger) { o_trigger = NULL; Log("Wolf's Path: the animation events sent to her cannot be listed (the trigger could not be hooked)"); }
}
static const char* EvName(uint32_t e)
{
    static const struct { uint32_t e; const char* n; } k[] = {{0x3064EDCCu, "action_slide"}, {0xB3AB4072u, "action_slide_exit"}, {0xF2F926ABu, "stand"},
        {0xFF6F5373u, "idle"}, {0xF8B62730u, "walk"}, {0x6337D460u, "jog"}, {0x2113EA75u, "sprint"}, {0xB65540ABu, "crouch"}, {0x7ACD1186u, "fall"},
        {0xAD3636B0u, "jump_done"}, {0xA8FBD3CDu, "jump_generic"}, {0xAF687FD6u, "jump_loco"}, {0x75E9ADA3u, "sliding_exit"}, {0xABA8202Eu, "sliding_forward"},
        {0x9409F835u, "sliding_backwards"}, {0xCD95BCD1u, "land_done"}, {0xFE265687u, "land_light"}, {0xF10CCEE4u, "land_roll"}, {0x47F619C5u, "land_medium"},
        {0x68896BABu, "land_heavy"}, {0xDA2AA4D7u, "dodge"}, {0x13AEB16Bu, "prone"}, {0x02888514u, "dead"}, {0x45FA1230u, "brace"}, {0x8BE3CDC7u, "melee_move_done"}};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (k[i].e == e) return k[i].n;
    return NULL;
}
static void TrigLogFrame(void)
{
    unsigned long long until = atomic_load(&g_evUntilMs);
    if (!until || GetTickCount64() < until) return;
    atomic_store(&g_evUntilMs, 0);
    unsigned n = atomic_load(&g_evN);
    char line[900];
    size_t at = 0;
    line[0] = 0;
    for (unsigned i = 0; i < n && i < 40 && at + 40 < sizeof line; i++)
    {
        uint32_t e = atomic_load(&g_evLog[i].ev);
        const char* name = EvName(e);
        if (name) at += (size_t)snprintf(line + at, sizeof line - at, " +%u %s", atomic_load(&g_evLog[i].ms), name);
        else at += (size_t)snprintf(line + at, sizeof line - at, " +%u %08x", atomic_load(&g_evLog[i].ms), e);
    }
    Log("Wolf's Path: animation events sent to her in the 1.3 s from the press (%u):%s", n, n ? line : " none");
}
/* her clip's speed from now on (the start states'; the loop is never reached while her pose is in) */
/* the clip the slide's states hold while her pose is in: her dash, or her slash where the dash ends */
static void PoseClip(uint64_t clip)
{
    uint64_t want[5] = {clip, clip, clip, clip, clip};
    if (!g_poseOn || !g_sm) return;
    for (int i = 0; i < 4; i++) PoseWrite(g_sm + kDash[i].clips, want, sizeof want);
}
static void PoseSpeed(float speed)
{
    if (!g_poseOn || !g_sm) return;
    speed = fminf(fmaxf(speed, 0.05f), 19);
    for (int i = 0; i < 2; i++) PoseWrite(g_sm + kDash[i].speed, &speed, 4);
}
/* The attack where her dash ends (0.3.6; Yui: "after dashing make her do the regular attack and replace it animation
 * with that"). She attacks as the melee key would (the game's own melee start, on her action record), and for that one
 * swing the states a sword's three swings play hold a clip of Yui's (yui/lappland/dash_slash, in data/): the body's
 * (layers 0 and 1), the sword arm's (layer 9) and the left arm's pose (layer 18). All three: the game goes on with
 * the set's next swing when she swung just before the dash (0.3.7, played: ability 2).
 * A swing state sends its end 0.2 s before its clip ends: for her clip the end goes to the clip's end, and the mod
 * sends the states' ends itself when her slash is over (SlashEnd). Layer 1 plays by a variable and layer 18 holds
 * its pose still: both get the speed 1, so every layer shows the same frame of her clip.
 * A layer-1 swing state goes to its moving or its still twin on walk and idle, which starts her clip over in the
 * body alone (0.3.7's logs: idle 0.4 s into a swing): those entries are quieted while her clip is in (kSlashQuiet).
 * 0.3.6, played: her body twisted to the left in the slash, her clip's spine being right. The slide's states, where
 * her pose showed as made, name no constraint; a swing's body states name one (3) and its arm states another (0).
 * Those lists are emptied for her swing (dash_slash_turn 1 keeps them). Played (0.3.7): no word that it helped.
 * The clip itself: the game's swing clips keep three aim bones (boss_aim, aim_weapon, weapon_aim) at fixed places 2 m
 * ahead of her, whatever her body and sword hand do, and the constraints turn her trunk by them. An export leaves
 * them riding on their parents: weapon_aim, on her sword hand, ended under her feet and her spine bent to an L
 * (0.4.4, played). data/ holds her clip with the three at the game's places (tools/lappland/slash_aim_bones.py). */
#define SLASH_CLIP UINT64_C(0x078514B820406C95)
#define SLASH_END 0.02f
#define SPEED_ONE 0x3F800000u
/* (the clip list's place in the file and its length; the end time's place, 0 for none; the speed's place and the
 * game's word there, 0 for none; the place of the count of its one constraint, 0 for none; the game's clips) */
#define SLASH_GENERIC {UINT64_C(0xC3E1A362BB7510B3), UINT64_C(0xE9B286B4E68EBE26), UINT64_C(0x68C8B07069CDDEE8), UINT64_C(0xE9F72B52EEC5036B), UINT64_C(0xC3E1A362BB7510B3)}
static const struct { uint32_t clips, n, end, speed, speedGame, con; uint64_t game[10]; } kSlash[] = {
    /* swing 1. Layer 1: standing still (S60), moving (S62); crouching still (S22), moving (S24) */
    {0x38078, 1, 0x3801C, 0x384A0, 0x7F90001Du, 0x38040, {UINT64_C(0x20730EDC49A22000)}},
    {0x38A78, 10, 0x38A1C, 0x38EE4, 0x7F90001Du, 0x38A40,
     {UINT64_C(0x20730EDC49A22000), UINT64_C(0x3C6C069F9F0C95B6), UINT64_C(0x8D713FD2400ADB78), UINT64_C(0x9839DD3CC7855CB7), UINT64_C(0x3BE9DFAE8429EFCA),
      UINT64_C(0x9D72691F1CE97EB1), UINT64_C(0xCBC29826CE9E30FC), UINT64_C(0x9A7AD84CF3E58771), UINT64_C(0x1E4814DF9608DC5B), UINT64_C(0x3C6C069F9F0C95B6)}},
    {0x2C140, 1, 0x2C0E4, 0x2C538, 0x7F90001Du, 0x2C108, {UINT64_C(0x62180269CC46E4A3)}},
    {0x2CAE0, 10, 0x2CA84, 0x2CF1C, 0x7F90001Du, 0x2CAA8,
     {UINT64_C(0x62180269CC46E4A3), UINT64_C(0x41A661A3C8A1EB4E), UINT64_C(0xC0C90A3C57F6C51F), UINT64_C(0x69CC2250A78AAC0E), UINT64_C(0xF19507A6F8B1B84A),
      UINT64_C(0x065B0B6C2BBEB4AC), UINT64_C(0xD105A028EB59E7FA), UINT64_C(0xFAA8D0A45B67B85F), UINT64_C(0xB1B456F74AAA528E), UINT64_C(0x41A661A3C8A1EB4E)}},
    /* layer 0 (S53) */
    {0x103C0, 5, 0x10364, 0, 0, 0,
     {UINT64_C(0xB62588A8DDC4B13F), UINT64_C(0x8BE6A7F1CD53572B), UINT64_C(0xF3F24358840AA5FA), UINT64_C(0x9E3DAF105292EA10), UINT64_C(0xB62588A8DDC4B13F)}},
    /* layer 9, the sword arm (S156, S169, S316, S329) */
    {0x26DFA0, 1, 0x26DF44, 0, 0, 0x26DF68, {UINT64_C(0x0A4F3DFD8A4CBCC5)}},
    {0x2715D8, 1, 0x27157C, 0, 0, 0x2715A0, {UINT64_C(0x0A4F3DFD8A4CBCC5)}},
    {0x295080, 1, 0x295024, 0, 0, 0x295048, {UINT64_C(0x0A4F3DFD8A4CBCC5)}},
    {0x2984D8, 1, 0x29847C, 0, 0, 0x2984A0, {UINT64_C(0x0A4F3DFD8A4CBCC5)}},
    /* swing 2. Layer 1: S61 (its speed is 1 already), S63, S23, S25 */
    {0x38578, 1, 0x3851C, 0, 0, 0x38540, {UINT64_C(0x8F19EB31CC77C4DB)}},
    {0x39178, 10, 0x3911C, 0x395E4, 0x7F90001Du, 0x39140,
     {UINT64_C(0x8F19EB31CC77C4DB), UINT64_C(0x4A34B085B0872C45), UINT64_C(0xA91DE350100D59F5), UINT64_C(0xB5E20F3AF7AE90BA), UINT64_C(0xFD4F4F8DF4F90350),
      UINT64_C(0x65ADD057C30D9F1E), UINT64_C(0x372F94E479B929F1), UINT64_C(0xD67D531E122A4315), UINT64_C(0x5765BAE6C193E5B4), UINT64_C(0x4A34B085B0872C45)}},
    {0x2C610, 1, 0x2C5B4, 0x2CA08, 0x7F90001Du, 0x2C5D8, {UINT64_C(0x3137A315502D32D5)}},
    {0x2D1B0, 10, 0x2D154, 0x2D5EC, 0x7F90001Du, 0x2D178,
     {UINT64_C(0x3137A315502D32D5), UINT64_C(0xC664DA16B41A5FFE), UINT64_C(0xEEDEFB3AFE53260F), UINT64_C(0x8192DA59CB5BA539), UINT64_C(0x8F6A128677E87213),
      UINT64_C(0xA669AF4EAF4FF9FE), UINT64_C(0x2A554612C2FE46B5), UINT64_C(0xA829C8A0448518B0), UINT64_C(0xC302FCDF3C9F5F15), UINT64_C(0xC664DA16B41A5FFE)}},
    /* layer 0 (S54) */
    {0x10910, 5, 0x108B4, 0, 0, 0,
     {UINT64_C(0x48D919EF4664FB20), UINT64_C(0x5F66CF2EEDC13869), UINT64_C(0xABE26F7D7BF720F8), UINT64_C(0x5D865CF0BBBBEDE5), UINT64_C(0x48D919EF4664FB20)}},
    /* layer 9 (S157, S170, S317, S330) */
    {0x26E3F8, 1, 0x26E39C, 0, 0, 0x26E3C0, {UINT64_C(0x60CED4E251C4BBA2)}},
    {0x271A30, 1, 0x2719D4, 0, 0, 0x2719F8, {UINT64_C(0x60CED4E251C4BBA2)}},
    {0x2954A8, 1, 0x29544C, 0, 0, 0x295470, {UINT64_C(0x60CED4E251C4BBA2)}},
    {0x298900, 1, 0x2988A4, 0, 0, 0x2988C8, {UINT64_C(0x60CED4E251C4BBA2)}},
    /* swing 3. Layer 1: S66, S67, S28, S29 */
    {0x3A678, 3, 0x3A61C, 0x3AAAC, 0x7F90001Du, 0x3A640, {UINT64_C(0x404C0F777953567C), UINT64_C(0x2691EC1DBE14727F), UINT64_C(0x6DADD49B07D0158D)}},
    {0x3ABD8, 10, 0x3AB7C, 0x3B044, 0x7F90001Du, 0x3ABA0,
     {UINT64_C(0x2691EC1DBE14727F), UINT64_C(0x586AA6A2978DBC99), UINT64_C(0xB2932A761C673E8B), UINT64_C(0x89FDE0D47DA62BDE), UINT64_C(0x1907D8049B8A097F),
      UINT64_C(0x12A2100292EBD25E), UINT64_C(0x0A5E8F9248456E1D), UINT64_C(0x07ABADB931A8B2C9), UINT64_C(0x63ED3550FD5B7855), UINT64_C(0x586AA6A2978DBC99)}},
    {0x2E620, 3, 0x2E5C4, 0x2EA24, 0x7F90001Du, 0x2E5E8, {UINT64_C(0xDE30ED154699C76F), UINT64_C(0x62A01139F44A0872), UINT64_C(0x59AA716256640996)}},
    {0x2EB50, 10, 0x2EAF4, 0x2EF8C, 0x7F90001Du, 0x2EB18,
     {UINT64_C(0x62A01139F44A0872), UINT64_C(0xFF01DCED066C25C0), UINT64_C(0xE3D74D1B37B82515), UINT64_C(0xD62D2379CF4955F4), UINT64_C(0xBA0A2E6DA265EBF9),
      UINT64_C(0x7566273FD93483BA), UINT64_C(0x3A136557563D1E85), UINT64_C(0x584C548FFE20C17D), UINT64_C(0x420B11A76DACF664), UINT64_C(0xFF01DCED066C25C0)}},
    /* layer 0 (S55) */
    {0x10E60, 5, 0x10E04, 0, 0, 0,
     {UINT64_C(0x94219E91AE613798), UINT64_C(0x7DA9C08FDABA6807), UINT64_C(0x66783AF741A800F3), UINT64_C(0x06555C65EC280909), UINT64_C(0x2A8E0697C8AD9AC5)}},
    /* layer 9 (S158, S171, S318, S331) */
    {0x26E850, 1, 0x26E7F4, 0, 0, 0x26E818, {UINT64_C(0x57AF70F1ABAC3F2D)}},
    {0x271E88, 1, 0x271E2C, 0, 0, 0x271E50, {UINT64_C(0x57AF70F1ABAC3F2D)}},
    {0x2958D0, 1, 0x295874, 0, 0, 0x295898, {UINT64_C(0x57AF70F1ABAC3F2D)}},
    {0x298D28, 1, 0x298CCC, 0, 0, 0x298CF0, {UINT64_C(0x57AF70F1ABAC3F2D)}},
    /* every swing. Layer 18: melee_generic (S4, S20, S32, S42, S46, S62) */
    {0xAA7598, 5, 0, 0xAA7788, 0, 0, SLASH_GENERIC},
    {0xAAA3E8, 5, 0, 0xAAA5D8, 0, 0, SLASH_GENERIC},
    {0xAAC1D0, 1, 0, 0xAAC374, 0, 0, {UINT64_C(0xACBA7052F11802C8)}},
    {0xAAD858, 1, 0, 0xAAD9FC, 0, 0, {UINT64_C(0xACBA7052F11802C8)}},
    {0xAAE2B0, 5, 0, 0xAAE4A0, 0, 0, SLASH_GENERIC},
    {0xAB1118, 5, 0, 0xAB1308, 0, 0, SLASH_GENERIC},
};
#define NSLASH (int)(sizeof kSlash / sizeof kSlash[0])
/* (an event entry's place in the file and its event: walk, walk_back and idle of the 12 layer-1 swing states) */
static const struct { uint32_t at, ev; } kSlashQuiet[] = {
    {0x38088, 0xF8B62730u}, {0x38090, 0xED5708CAu}, {0x38AD4, 0xED5708CAu}, {0x38ADC, 0xFF6F5373u}, {0x2C150, 0xF8B62730u}, {0x2C158, 0xED5708CAu},
    {0x2CB3C, 0xED5708CAu}, {0x2CB44, 0xFF6F5373u}, {0x38588, 0xED5708CAu}, {0x38590, 0xF8B62730u}, {0x391D4, 0xED5708CAu}, {0x391DC, 0xFF6F5373u},
    {0x2C620, 0xED5708CAu}, {0x2C628, 0xF8B62730u}, {0x2D20C, 0xED5708CAu}, {0x2D214, 0xFF6F5373u}, {0x3A694, 0xF8B62730u}, {0x3A69C, 0xED5708CAu},
    {0x3AC2C, 0xED5708CAu}, {0x3AC34, 0xFF6F5373u}, {0x2E63C, 0xF8B62730u}, {0x2E644, 0xED5708CAu}, {0x2EBA4, 0xED5708CAu}, {0x2EBAC, 0xFF6F5373u},
};
#define NSLASHQ (int)(sizeof kSlashQuiet / sizeof kSlashQuiet[0])
/* A swing also sends aim_hip: the aim layer (3) takes her second spine bone, chest, sword arm and head for its
 * stance, and the sword arm's layer (9) puts her clip over it through mask 40, which gives her clip a fifth of the
 * first spine bone and two fifths of the second. So her lower spine was mostly the stance's, 25 degrees from her
 * clip's, under a chest that was hers (0.4.0 played: "the body still twist oddly"). While her clip is in, layer
 * 9's swing states have no mask: all of her is her clip. (The mask index's place in each of the 12 states.) */
static const uint32_t kSlashMask[] = {0x26DF64, 0x27159C, 0x295044, 0x29849C, 0x26E3BC, 0x2719F4, 0x29546C, 0x2988C4, 0x26E814, 0x271E4C, 0x295894, 0x298CEC};
#define NSLASHM (int)(sizeof kSlashMask / sizeof kSlashMask[0])
#define SLASH_MASK 40
#define EV_MELEE_MOVE_DONE 0x8BE3CDC7u
#define EV_MELEE_DONE 0x937E0968u
static int g_slashState;      /* 0 not looked at, 1 as the game ships it, -1 not */
static int g_slashOn;
static double g_slashOffAt;
static unsigned g_slashSwaps;
static void SlashSwap(int on)
{
    if (on == g_slashOn || !g_sm || g_slashState <= 0) return;
    LARGE_INTEGER t0, t1, hz;
    int bad = 0;
    QueryPerformanceCounter(&t0);
    for (int i = 0; i < NSLASH; i++)
    {
        uint64_t want[10];
        for (uint32_t k = 0; k < kSlash[i].n; k++) want[k] = on ? SLASH_CLIP : kSlash[i].game[k];
        bad += !PoseWrite(g_sm + kSlash[i].clips, want, 8 * kSlash[i].n);
        if (kSlash[i].end) { float e = on ? SLASH_END : 0.2f; bad += !PoseWrite(g_sm + kSlash[i].end, &e, 4); }
        if (kSlash[i].speed) { uint32_t w = on ? SPEED_ONE : kSlash[i].speedGame; bad += !PoseWrite(g_sm + kSlash[i].speed, &w, 4); }
        if (kSlash[i].con) { uint32_t c = on && !s_dashSlashTurn ? 0 : 1; bad += !PoseWrite(g_sm + kSlash[i].con, &c, 4); }
    }
    for (int i = 0; i < NSLASHQ; i++) { uint32_t e = kSlashQuiet[i].ev + (on ? 1u : 0u); bad += !PoseWrite(g_sm + kSlashQuiet[i].at, &e, 4); }
    for (int i = 0; i < NSLASHM; i++) { int32_t m = on && s_dashSlashBody ? -1 : SLASH_MASK; bad += !PoseWrite(g_sm + kSlashMask[i], &m, 4); }
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&hz);
    g_slashOn = on;
    if (on) g_slashSwaps++;
    if (g_slashSwaps <= 4 || bad)
        Log("her slash after the dash: %s%s (%.2f ms)%s", on ? s_dashSlashTurn ? "her clip in the sword swing's states, their constraints kept" : "her clip in the sword swing's states, their constraints off" : "the game's swing back",
            !on ? "" : s_dashSlashBody ? ", all of her from the clip" : ", the sword arm's mask kept", (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)(hz.QuadPart ? hz.QuadPart : 1), bad ? " (some writes failed)" : "");
}
static int SlashFind(void)
{
    if (g_slashState) return g_slashState > 0;
    if (!PoseFind()) return 0;
    int stale = 0;
    g_slashState = -1;
    for (int i = 0; i < NSLASH; i++)
    {
        uint64_t got[10] = {0};
        uint32_t sp[2] = {0, 0}, con = 1;
        float end = 0;
        int ours = 1, games = 1;
        if (hf->read(g_sm + kSlash[i].clips, got, 8 * kSlash[i].n)) games = ours = 0;
        for (uint32_t k = 0; k < kSlash[i].n; k++) { ours &= got[k] == SLASH_CLIP; games &= got[k] == kSlash[i].game[k]; }
        /* the game's own, or hers from an earlier write the game did not reload */
        if (kSlash[i].end && (hf->read(g_sm + kSlash[i].end, &end, 4) || !(fabsf(end - 0.2f) < 1e-4f || fabsf(end - SLASH_END) < 1e-4f))) games = ours = 0;
        if (kSlash[i].speed && (hf->read(g_sm + kSlash[i].speed, sp, 8) || (sp[0] != kSlash[i].speedGame && sp[0] != SPEED_ONE) || sp[1] != 0x7FA00000u)) games = ours = 0;
        if (kSlash[i].con && (hf->read(g_sm + kSlash[i].con, &con, 4) || con > 1)) games = ours = 0;
        if (!(games || ours))
        {
            Log("her slash after the dash: the game's swing plays (the sword swing's states are not as the game ships them at list %d: another mod's?)", i);
            return 0;
        }
        stale |= ours || (kSlash[i].end && fabsf(end - SLASH_END) < 1e-4f) || (kSlash[i].speed && sp[0] != kSlash[i].speedGame) || !con;
    }
    for (int i = 0; i < NSLASHQ; i++)
    {
        uint32_t e = 0;
        if (hf->read(g_sm + kSlashQuiet[i].at, &e, 4) || (e != kSlashQuiet[i].ev && e != kSlashQuiet[i].ev + 1))
        {
            Log("her slash after the dash: the game's swing plays (a sword swing state's events are not as the game ships them: another mod's?)");
            return 0;
        }
        stale |= e != kSlashQuiet[i].ev;
    }
    for (int i = 0; i < NSLASHM; i++)
    {
        int32_t m = 0;
        if (hf->read(g_sm + kSlashMask[i], &m, 4) || (m != SLASH_MASK && m != -1))
        {
            Log("her slash after the dash: the game's swing plays (a sword arm state's mask is not as the game ships it: another mod's?)");
            return 0;
        }
        stale |= m != SLASH_MASK;
    }
    g_slashState = 1;
    if (stale) { g_slashOn = 1; SlashSwap(0); }
    return 1;
}
/* The game's own melee, on her record in the action manager (game.dll+0x3326D20: her index from its map at +0xF8, the
 * records 0x1238 apart, as HellForge's resupply finds its action context at +0x53E170). The melee's functions take a
 * pointer to her entity inside it (+0x53E118 where the game calls them; they read nothing else of it):
 * TryMelee (game.dll+0xA690D0), the melee key's own: not already swinging, free to, then the start;
 * EndMelee (game.dll+0xA69A00), with 1 as the game cancels a swing: its flags cleared and its ability interrupted.
 * A swing is on while bit 25 of the record's flags at +0x53E888 is set (TryMelee's own test). */
typedef uint8_t (*TryMeleeFn)(uint32_t* context);
typedef void (*EndMeleeFn)(uint32_t* context, uint8_t interrupt);
static TryMeleeFn g_tryMelee;
static EndMeleeFn g_endMelee;
static uint64_t g_meleeWords[3];   /* her record's state words (+0x53E880, 88, 90): what the game's "may she swing" reads */
static uint32_t* MeleeContext(uint32_t me, int* swinging)
{
    uint32_t ai = 0, named = 0;
    uint64_t flags = 0;
    uintptr_t actions = Pointer(game + 0x3326D20), rec;
    if (!me || !actions || !HashFind(actions + 0xF8, me, &ai) || ai >= 64) return NULL;
    rec = actions + (uintptr_t)ai * 0x1238;
    if (!ReadAt(rec + 0x53E170, &named, 4) || named != me || !ReadAt(rec + 0x53E888, &flags, 8)) return NULL;
    *swinging = (int)(flags >> 25 & 1);
    if (!ReadAt(rec + 0x53E880, g_meleeWords, sizeof g_meleeWords)) memset(g_meleeWords, 0, sizeof g_meleeWords);
    return ReadAt(rec + 0x53E118, &named, 4) && named == me ? (uint32_t*)(rec + 0x53E118) : (uint32_t*)(rec + 0x53E170);
}
/* Wolf's Path on the game's own slide, as Blaze's dodge has it (played there). SlideStart (game.dll+0xA722E0) works
 * on her record's slide context (+0xD58 of the record the action dispatcher is given, her entity at its +0xC) and
 * takes its direction from her velocity in the movement records. SlideUpdate then moves her at her Avatar settings'
 * slide speed (+0xD4 flat, +0xDC / +0xE4 on slopes) until their time is up (+0xD0, +0xD8 / +0xE0), and SlideEnd
 * (0xA72C50) ends it. For a dash the speeds are s3_speed's and the times longer than s3_time, so the dash ends it;
 * the game's values go back then. The game's slide does not pass an enemy, as her path must. */
typedef uint64_t (*SlideFn)(void* ctx, uint64_t b);
typedef uint8_t (*SlideAskFn)(void* ctx);
typedef void (*SlideEndFn)(void* ctx);
typedef void* (*AvatarDataFn)(void* object);
static SlideFn s_slideStart;
static SlideAskFn s_canSlide, s_isSliding;
static SlideEndFn s_slideEnd;
static AvatarDataFn s_avatarData;
static uintptr_t g_slideData;
static float g_slideOrig[6];
static unsigned g_gameSlides, g_gameRefused;
static void* SlideContext(uint32_t me, uintptr_t* object)
{
    uint32_t ai = 0, who = 0;
    uintptr_t actions = Pointer(game + 0x3326D20), ctx;
    if (!s_slideStart || !me || !actions || !HashFind(actions + 0xF8, me, &ai) || ai >= 64) return NULL;
    ctx = actions + (uintptr_t)ai * 0x1238 + 0x53D900 + 0xD58;
    if (!ReadAt(ctx + 0xC, &who, 4) || who != me) return NULL;
    if (object) *object = Pointer(actions + 0x110 + 8ull * ai);
    return (void*)ctx;
}
static void SlideUntune(void)
{
    if (g_slideData) hf->write(g_slideData + 0xD0, g_slideOrig, sizeof g_slideOrig);
    g_slideData = 0;
}
static int SlideTune(uintptr_t object)
{
    float v[6], w[6];
    SlideUntune();
    uintptr_t p = object ? (uintptr_t)s_avatarData((void*)object) : 0;
    if (!p || !ReadAt(p + 0xD0, v, sizeof v)) return 0;
    for (int i = 0; i < 6; i++)
        if (!isfinite(v[i]) || (i % 2 == 0 ? (v[i] < 0.05f || v[i] > 5) : (v[i] < 0.3f || v[i] > 30))) return 0;
    for (int i = 0; i < 6; i++) w[i] = i % 2 == 0 ? v[i] * (s_s3Time + 1.0f) / v[0] : v[i] * s_s3Speed / v[1];
    if (hf->write(p + 0xD0, w, sizeof w)) return 0;
    memcpy(g_slideOrig, v, sizeof v);
    g_slideData = p;
    return 1;
}
/* 1: the game slides her along dir from now */
static int GameSlide(uint32_t me, const float dir[2], const char** why)
{
    uintptr_t object = 0, moves = Pointer(game + 0x3326558), recs = moves ? Pointer(moves + 0x48C8) : 0;
    uint32_t mi = 0;
    void* ctx = SlideContext(me, &object);
    *why = "her slide record was not found";
    if (!ctx || !recs || !HashFind(moves + 0x48A0, me, &mi) || mi >= 4096) return 0;
    if (s_isSliding(ctx)) s_slideEnd(ctx);   /* (a slide of the game's own, from a run: hers takes over) */
    *why = "the game does not let her slide now";
    if (!s_canSlide(ctx)) return 0;
    *why = "her slide speeds are not where they were read";
    if (!SlideTune(object)) return 0;
    float v[3] = {dir[0] * s_s3Speed, dir[1] * s_s3Speed, 0};
    hf->write(recs + 0x84ull * mi, v, sizeof v);
    s_slideStart(ctx, 0);
    *why = "the game's slide did not start";
    if (!s_isSliding(ctx)) { SlideUntune(); return 0; }
    return 1;
}
/* The game's slide of her dash is ended. Its end sends the slide's exit, which would take layer 1 out of her pose
 * before the attack or the pose's last part: that entry is quieted for the call, so layer 1 stays as on the stepped move. */
static void SlideStop(uint32_t me)
{
    void* ctx = SlideContext(me, NULL);
    if (ctx && s_isSliding(ctx))
    {
        for (int on = 1; on >= 0; on--)
        {
            for (int i = 0; g_poseOn && g_sm && i < 4; i++)
                for (uint32_t k = 0; k < kDash[i].nev; k++)
                    if (g_evGame[i][2 * k] == EV_SLIDE_EXIT) { uint32_t e = EV_SLIDE_EXIT + (uint32_t)on; PoseWrite(g_sm + kDash[i].events + 8 * k, &e, 4); }
            if (on) s_slideEnd(ctx);
        }
    }
    SlideUntune();
}
/* A spawner structure (Commando Plus's list: HD2Runtime's catalogue, kind "structure") runs abilities, so it is an
 * enemy to the kit: hurt, silenced, and passed by the dash's rays as any enemy. Played (0.4.2): she dashed through a
 * fabricator. The dash's rays look for these apart, and one ahead stops her as a wall does. */
static const uint64_t kSpawner[] = {
    0x0DF874E208040D2Full, 0x8C31B749759CBD61ull, 0xBC2AF8548C6D5E06ull, 0x9B58C95349D051F9ull, 0x97DD3178E9F0AB70ull, 0x8901F188DB366B4Bull, 0xF78BF0FF5C62140Dull,
    0x36CC8EAD2BB18D78ull, 0xB6A181ADCF547AEBull, 0x4776A1CF3F19A13Bull, 0x3A2CEF12ED32A088ull, 0x095686275A113614ull, 0xA36F5938D78A0349ull, 0xAFC719AF96F10DC3ull,
    0xF0B98FB953B13960ull, 0x4FB8EB356AC8553Eull, 0x22CC0ED4CEB9CB68ull, 0x5158E582FBEB26BDull, 0xA1A7B76B29088843ull, 0x4232EE48E2CFD24Eull, 0xA8AE6952B375EF6Cull,
    0x5336583C1F8BA745ull, 0x7DF314C744F0D935ull, 0xA8B999A49716BF41ull, 0xB3C9CDB79DC17937ull};
static int Spawner(uint64_t res) { for (size_t i = 0; i < sizeof kSpawner / sizeof kSpawner[0]; i++) if (kSpawner[i] == res) return 1; return 0; }
/* how far along dir a ray first meets a spawner structure (more than len: none) */
static float SpawnerAhead(uint32_t unit, const float from[3], const float dir[3], float len)
{
    uint32_t id, units[8];
    uint8_t hits[16 * 44];
    float best = len + 1;
    int nu = 0;
    for (int k = 0; k < FOES && nu < 8; k++) if (g_foe[k] && Spawner(g_foeRes[k]) && (units[nu] = UnitOf(g_foe[k]))) nu++;
    if (!nu || !g_raycast || !WorldId(&id)) return best;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, from, dir, len, 2, 1, 0, 0x80000009u, unit, hits, 16);
    for (uint32_t i = 0; i < n && n <= 16; i++)
    {
        float d;
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t hu = Word(hits + 44u * i + 28);
        for (int k = 0; k < nu; k++) if (hu == units[k] && isfinite(d) && d < best) best = d;
    }
    return best;
}
#define PATH_CUTS 64
static struct { double until, start, readyAt, exitAt, standAt; float dir[2], gone; uint32_t cut[PATH_CUTS]; int ncut, told, ended, after, slash, slashSeen, slashHers, game, spawner, base, measured; float top, end[3], from[3]; double afterFrom; } g_path;
static unsigned g_dashSlashes;
/* Her legs' IK chains (0 to 3, 5 and 6 of her machine's eight) off while her slash plays, by the engine's own
 * per-unit switch, the one the game's helper (game.dll+0x823C80) calls for every chain around some actions: her
 * machine's standing states ask for foot placement at full weight, and her legs were not her clip's. */
typedef void (*IkEnableFn)(uint32_t unit, uint32_t chain, uint8_t on);
typedef uint32_t (*IkCountFn)(uint32_t unit);
typedef uint8_t (*UnitAskFn)(uint32_t unit);
static uint32_t g_legsUnit;
static int LegIk(uint32_t unit, int on)
{
    static const uint32_t k[] = {0, 1, 2, 3, 5, 6};
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs), api = Pointer(game + 0x3326308), ut = api ? Pointer(api + 0x18) : 0;
    uintptr_t en = ut ? Pointer(ut + 0x2A0) : 0, cn = ut ? Pointer(ut + 0x268) : 0, has = ut ? Pointer(ut + 0x720) : 0;
    static unsigned told;
    if (!unit || !x || en != x + 0x203A80 || cn < x || cn >= x + xs || has < x || has >= x + xs ||
        !hf->code_matches(en, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F8 8B F2 E8"))
    {
        if (told++ < 2) Log("her slash: her legs' IK stays (the engine's switch is not where it was read)");
        return 0;
    }
    if (!((UnitAskFn)has)(unit) || ((IkCountFn)cn)(unit) != 8) return 0;
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) ((IkEnableFn)en)(unit, k[i], on ? 1 : 0);
    return 1;
}
static void LegsBack(uint32_t me)
{
    uint8_t d[24];
    if (!g_legsUnit) return;
    if (me && Descriptor(me, d) && Word(d + 12) == g_legsUnit) LegIk(g_legsUnit, 1);   /* (another unit since: its own, untouched) */
    g_legsUnit = 0;
}
/* Where her body is, in her own frame (x right, y ahead, z up, from her unit's root), for the log: set beside the
 * clip's own places it tells whether a layer, her legs' IK or nothing stands between the clip and what shows. */
static unsigned g_measures;
static void PoseMeasure(uint32_t unit, const char* what, double t)
{
    static const char* kBone[] = {"boss", "chest", "head", "r_hand", "l_knee", "l_foot", "r_knee", "r_foot"};
    char line[420];
    int at = 0;
    float root[16];
    const float* p;
    if (!unit || !g_unitsReady || g_measures >= 60 || !(p = s_worldPose(unit, 0))) return;
    memcpy(root, p, sizeof root);
    for (size_t i = 0; i < sizeof kBone / sizeof kBone[0]; i++)
    {
        uint32_t h = NameHash(kBone[i]);
        const float* b = s_unitHasNode(unit, h) ? s_worldPose(unit, (int32_t)s_unitNode(unit, h)) : NULL;
        if (!b) continue;
        float v[3] = {b[12] - root[12], b[13] - root[13], b[14] - root[14]};
        at += snprintf(line + at, sizeof line - (size_t)at, " %s (%.2f %.2f %.2f)", kBone[i], (double)(v[0] * root[0] + v[1] * root[1] + v[2] * root[2]),
                       (double)(v[0] * root[4] + v[1] * root[5] + v[2] * root[6]), (double)(v[0] * root[8] + v[1] * root[9] + v[2] * root[10]));
        if (at > 380) break;
    }
    g_measures++;
    Log("pose (%s, %.2f s in):%s", what, t, line);
}
#define PATH_LOGS 200u   /* dashes of a mission the log follows (12 hid what a later one did) */
static atomic_ullong g_pathSafeMs;   /* no hit lands on her before this (the damage event's thread reads it) */
/* Not from a dive, and no dive from it: moved while she dives, she is thrown as a ragdoll (0.3.0, played). Her dive is
 * told from the game's DiveStart (game.dll+0xA50890, its first argument's first word her entity: Blaze's dodge hooks
 * it the same way); one asked for during the slide is not started. */
typedef uint64_t (*DiveFn)(uint32_t* ctx, uint64_t b, uint64_t c, uint64_t d);
static DiveFn o_dive;
static atomic_ullong g_diveMs, g_pathEndMs;
static atomic_uint g_divesHeld;
static uint64_t DiveDetour(uint32_t* ctx, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t me = atomic_load(&g_avatar);
    if (kb_kit_on && me && ctx && *ctx == me)
    {
        unsigned long long now = GetTickCount64();
        if (now < atomic_load(&g_pathEndMs)) { atomic_fetch_add(&g_divesHeld, 1); return 0; }
        atomic_store(&g_diveMs, now);
    }
    return o_dive(ctx, b, c, d);
}
static unsigned g_paths, g_pathCuts;
static atomic_uint g_pathSaved;
static float g_was[8][3];
static double g_wasAt[8];
static int g_wasN;
/* The way she goes: the way the camera looks along the ground, else the way she faces. Her own movement decided it
 * before (dash_aim 0 still does): backing off or pushed by a hit, she went backward (Yui). */
static int PathDir(float out[2])
{
    float me[3], aim[3], cam[3], look[3];
    if (!PlayerPose(me, aim)) return 0;
    for (int i = 0; !s_dashAim && i < g_wasN; i++)
    {
        double age = g_now - g_wasAt[i];
        if (age < 0.1 || age > 0.5) continue;
        float dx = me[0] - g_was[i][0], dy = me[1] - g_was[i][1], n = sqrtf(dx * dx + dy * dy);
        if (n / (float)age >= 1.5f) { out[0] = dx / n; out[1] = dy / n; return 1; }
    }
    if (!View(cam, look, NULL)) memcpy(look, aim, sizeof look);
    float n = sqrtf(look[0] * look[0] + look[1] * look[1]);
    if (!(n > 0.05f)) { memcpy(look, aim, sizeof look); n = sqrtf(look[0] * look[0] + look[1] * look[1]); }
    if (!(n > 0.05f)) return 0;
    out[0] = look[0] / n;
    out[1] = look[1] / n;
    return 1;
}
/* ---- Wolf's Path as a step (dash_teleport 1; Yui: "make her dash like Ascalon where she teleport between 2 points") --
 * Where she may be set down: Ascalon's landing checks on the kit base. The ground at the spot (no body, leaf or
 * enemy's back; no ground that is underground), within a rise and a drop, a clear way to it at waist and head height
 * both ways, the ground under her head there, and her room by the game's own fit test (kitbase/kb_fit.h; the mod's
 * looks where it cannot be asked). An enemy is no wall on the way: she goes through what she cuts. A spawner
 * structure is one, though the kit counts it among her enemies. */
#define TP_CLIMB 12.0f
#define TP_DROP 13.0f
static uint32_t g_tpSpawner[64];
static int g_tpSpawners, g_tpPhantoms, g_tpUnder;
static float g_tpPhantom[8];
static unsigned g_tpBuried;
static int TpSpawnerUnit(uint32_t hu) { for (int i = 0; i < g_tpSpawners; i++) if (g_tpSpawner[i] == hu) return 1; return 0; }
static int TpBody(uint32_t hu) { return hu && FoeUnit(hu) && !TpSpawnerUnit(hu); }
/* A big enemy is many units (plates, turrets, legs) and the kit knows only its first, and not every enemy is on the
 * kit's list. So a unit met within 3.5 m of a known enemy that is no spawner is taken for a part of it. Yui: the
 * skill did not trigger "because it think the enemy is a wall". */
static unsigned g_tpParts, g_tpFull, g_tpAbove, g_tpNoHit;
static struct { float at[3], reach; } g_tpNear[96];
static int g_tpNears;
/* (a War Strider or a Factory Strider is far wider than 3.5 m: an enemy's reach is 1.3 times its height, 14 m at most) */
static void TpNearFoes(const float pos[3])
{
    float p[3];
    g_tpNears = 0;
    for (int k = 0; k < FOES && g_tpNears < 96; k++)
    {
        if (!g_foe[k] || Spawner(g_foeRes[k]) || !Pos(g_foe[k], p)) continue;
        float dx = p[0] - pos[0], dy = p[1] - pos[1];
        if (dx * dx + dy * dy > 40.0f * 40.0f) continue;
        uint32_t fu = UnitOf(g_foe[k]);
        float top = fu ? UnitTop(fu, p) : 0;
        memcpy(g_tpNear[g_tpNears].at, p, sizeof p);
        g_tpNear[g_tpNears].reach = fminf(fmaxf(isfinite(top) ? top * 1.3f : 0, 3.5f), 14.0f);
        g_tpNears++;
    }
}
static int TpPartAt(const float at[3])
{
    for (int k = 0; k < g_tpNears; k++)
    {
        float dx = g_tpNear[k].at[0] - at[0], dy = g_tpNear[k].at[1] - at[1], dz = at[2] - g_tpNear[k].at[2], r = g_tpNear[k].reach;
        if (dx * dx + dy * dy <= r * r && dz > -6 && dz < r + 4) return 1;
    }
    return 0;
}
/* What a look meets is not always a wall. A spawner structure has a flat sheet 5 m long across open ground, a big
 * enemy has parts and wide zones the kit does not know, and her step stopped short at them or found no spot at all
 * (Yui: before War Striders, Hulks and Factory Striders, and under them). So a unit's face is a wall only where the
 * game says so: her shape set around the point a look met does not fit there. Where it fits, that kind of face of
 * that unit is open for the rest of this step. Ground and level geometry (no unit) are not asked. */
static struct { uint32_t unit, filt; } g_tpFace[16];
static struct { uint32_t unit, filt; float at[3]; } g_tpSolid[12];
static int g_tpFaces, g_tpSolids;
static uint32_t g_tpEnt, g_tpUnit;
static unsigned g_tpOpenTold;
static int TpOpenFace(uint32_t hu, uint32_t filt, const float met[3])
{
    for (int i = 0; i < g_tpFaces; i++) if (g_tpFace[i].unit == hu && g_tpFace[i].filt == filt) return 1;
    for (int i = 0; i < g_tpSolids; i++)
        if (g_tpSolid[i].unit == hu && g_tpSolid[i].filt == filt && fabsf(g_tpSolid[i].at[0] - met[0]) + fabsf(g_tpSolid[i].at[1] - met[1]) + fabsf(g_tpSolid[i].at[2] - met[2]) < 0.4f) return 0;
    for (int k = 0; k < 3; k++)
    {
        float at[3] = {met[0], met[1], met[2] - 0.5f - 0.4f * (float)k};
        int fit = KbGameFits(g_tpEnt, g_tpUnit, at);
        if (fit < 0) return 0;
        if (!fit) continue;
        if (g_tpFaces < 16) { g_tpFace[g_tpFaces].unit = hu; g_tpFace[g_tpFaces].filt = filt; g_tpFaces++; }
        if (g_tpOpenTold++ < 40)
            Log("Wolf's Path: a face of unit %u (filter %08x%s) at %.1f %.1f %.2f is no wall: she fits there by the game's test", hu, filt, TpSpawnerUnit(hu) ? ", a spawner structure" : "",
                (double)met[0], (double)met[1], (double)met[2]);
        return 1;
    }
    int s = g_tpSolids < 12 ? g_tpSolids++ : 11;
    g_tpSolid[s].unit = hu; g_tpSolid[s].filt = filt; memcpy(g_tpSolid[s].at, met, sizeof g_tpSolid[s].at);
    return 0;
}
/* every surface under (x, y) from TP_CLIMB m over `ref` to TP_DROP m under it, highest first; how many */
static int TpSurfaces(uint32_t unit, float x, float y, float ref, float* z, int max)
{
    float top[3] = {x, y, ref + TP_CLIMB}, down[3] = {0, 0, -1}, len = TP_CLIMB + TP_DROP;
    uint32_t id;
    uint8_t hits[48 * 44];
    int k = 0;
    if (!WorldId(&id)) return 0;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, top, down, len, 2, 1, 0, 0x80000009u, unit, hits, 48);
    /* (more met than fit: what was written is read. 0.5.3's 25 m look met over 16 things in a busy place and read as no
     * surface at all, so nearly every spot was refused.) */
    if (n > 48) { n = 48; g_tpFull++; }
    for (uint32_t i = 0; i < n && k < max; i++)
    {
        float d;
        int phantom = 0;
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t hu = Word(hits + 44u * i + 28);
        if (hu == unit || !isfinite(d) || d < 0.02f || d > len) continue;
        uint32_t filt = ActorFilter(Word(hits + 44u * i + 32), hu);
        if (filt == FILTER_FOLIAGE || filt == FILTER_ZONE || (hu && (filt == FILTER_BODY || filt == FILTER_RAGDOLL))) continue;
        if (TpBody(hu)) { g_tpUnder = 1; continue; }
        /* (a big enemy's hull over a spot is no roof and no floor) */
        float met[3] = {x, y, top[2] - d};
        if (hu && !TpSpawnerUnit(hu) && TpPartAt(met)) { g_tpUnder = 1; continue; }
        if (hu && TpOpenFace(hu, filt, met)) continue;
        for (int q = 0; q < g_tpPhantoms; q++) phantom |= fabsf(top[2] - d - g_tpPhantom[q]) < 0.35f;
        if (!phantom) z[k++] = top[2] - d;
    }
    for (int i = 1; i < k; i++)
        for (int j = i; j > 0 && z[j] > z[j - 1]; j--) { float t = z[j]; z[j] = z[j - 1]; z[j - 1] = t; }
    if (!n) g_tpNoHit++;
    return k;
}
static uint32_t g_tpAboveUnit;
/* her room by the mod's own looks (where the game's test cannot be asked): nothing within 1.8 m over her feet,
 * nothing within 0.4 m around her at knee and chest height, no enemy standing within 1.5 m */
static int TpFitsLooks(uint32_t unit, const float at[3])
{
    float up[3] = {0, 0, 1}, foot[3] = {at[0], at[1], at[2] + 0.1f}, p[3];
    int bodies = g_rayBodies, fits = 1;
    g_rayBodies = 1;
    float r = RayWith(unit, foot, up, 1.8f, 0, 0x80000009u, NULL);
    if (r < 0 || r <= 1.8f) fits = 0;
    for (int h = 0; fits && h < 2; h++)
        for (int k = 0; fits && k < 4; k++)
        {
            float a = 1.5708f * (float)k + 0.785f, c[3] = {at[0], at[1], at[2] + (h ? 1.3f : 0.6f)}, dir[3] = {cosf(a), sinf(a), 0};
            float w = RayWith(unit, c, dir, 0.4f, 0, 0x80000009u, NULL);
            if (w < 0 || w <= 0.4f) fits = 0;
        }
    g_rayBodies = bodies;
    for (int k = 0; fits && k < FOES; k++)
    {
        if (!g_foe[k] || !Pos(g_foe[k], p)) continue;
        float dx = p[0] - at[0], dy = p[1] - at[1], dz = p[2] - at[2];
        if (dx * dx + dy * dy <= 1.5f * 1.5f && dz > -2 && dz < 2.5f) fits = 0;
    }
    return fits;
}
/* A surface with another `gap` m over it is a real floor under a real roof when a look up from it meets that roof.
 * Terrain and many rocks are solid only from above: under them the look up meets nothing, and that floor is
 * underground. */
static int TpRoofed(uint32_t unit, float x, float y, float z, float gap)
{
    float up[3] = {0, 0, 1}, foot[3] = {x, y, z + 0.1f};
    float r = RayWith(unit, foot, up, gap + 0.5f, 0, 0x80000009u, NULL);
    return r >= 0 && r <= gap + 0.5f && fabsf(r - (gap - 0.1f)) < 0.6f;
}
/* the surface `dist` m along her way that is nearest her own height, is not underground and has no huge enemy over it */
static int TpSpotAt(uint32_t unit, const float pos[3], const float dir[2], float dist, float out[3])
{
    float z[16], high[16], x = pos[0] + dir[0] * dist, y = pos[1] + dir[1] * dist;
    int n = TpSurfaces(unit, x, y, pos[2], z, 16);
    memcpy(high, z, sizeof(float) * (size_t)(n > 0 ? n : 0));
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && fabsf(z[j] - pos[2]) < fabsf(z[j - 1] - pos[2]); j--) { float t = z[j]; z[j] = z[j - 1]; z[j - 1] = t; }
    for (int i = 0; i < n; i++)
    {
        float above = 1e9f;
        for (int j = 0; j < n; j++) if (high[j] > z[i] + 0.3f && high[j] < above) above = high[j];
        if (above < 1e8f && !TpRoofed(unit, x, y, z[i], above - z[i]))
        {
            /* under something a look up does not meet: underground, unless it lies open before her (the top of
             * foliage is such a thing too): near her own height, and a look from her waist to a waist over it
             * meets nothing */
            int open = 0;
            if (fabsf(z[i] - pos[2]) < 1.5f)
            {
                float a[3] = {pos[0], pos[1], pos[2] + 0.9f}, b[3] = {x - a[0], y - a[1], z[i] + 0.9f - a[2]};
                float len = sqrtf(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
                if (len > 0.1f)
                {
                    int bodies = g_rayBodies;
                    for (int k = 0; k < 3; k++) b[k] /= len;
                    g_rayBodies = 1;
                    open = RayWith(unit, a, b, len, 0, 0x80000009u, NULL) > len;
                    g_rayBodies = bodies;
                }
            }
            if (!open) { g_tpBuried++; continue; }
        }
        out[0] = x; out[1] = y; out[2] = z[i];
        return 1;
    }
    return 0;
}
/* Nothing solid between two points. The stretch within `skipA` m of `a` or `skipB` m of `b` is left out where she
 * stands there: a ray that starts inside her meets her own gear. */
static int TpClear(uint32_t unit, const float a[3], const float b[3], float skipA, float skipB)
{
    static unsigned told;
    float v[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    uint32_t id;
    uint8_t hits[16 * 44];
    if (len < skipA + skipB + 0.1f) return 1;
    for (int k = 0; k < 3; k++) v[k] /= len;
    float from[3] = {a[0] + v[0] * skipA, a[1] + v[1] * skipA, a[2] + v[2] * skipA};
    len -= skipA + skipB;
    if (!WorldId(&id)) return 0;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, from, v, len, 2, 1, 0, 0x80000009u, unit, hits, 16);
    for (uint32_t i = 0; i < n && i < 16; i++)
    {
        float d;
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t hu = Word(hits + 44u * i + 28);
        if (hu == unit || !isfinite(d) || d < 0.02f || d > len || TpBody(hu)) continue;
        uint32_t filt = ActorFilter(Word(hits + 44u * i + 32), hu);
        /* no walls: leaves, bodies, and the zone faces a look meets wherever she stands. The ground has no unit
         * and always counts. */
        if (filt == FILTER_FOLIAGE || (hu && (filt == FILTER_BODY || filt == FILTER_RAGDOLL || filt == FILTER_ZONE))) continue;
        float met[3] = {from[0] + v[0] * d, from[1] + v[1] * d, from[2] + v[2] * d};
        if (hu && !TpSpawnerUnit(hu) && TpPartAt(met))
        {
            if (g_tpParts++ < 24) Log("Wolf's Path: unit %u (filter %08x) %.2f m along a look is beside an enemy: a part of it, no wall", hu, filt, (double)d);
            continue;
        }
        if (hu && TpOpenFace(hu, filt, met)) continue;
        if (told++ < 48)
            Log("Wolf's Path: in the way %.2f m along a %.1f m look: unit %u, filter %08x%s", (double)d, (double)len, hu, filt, TpSpawnerUnit(hu) ? " (a spawner structure)" : "");
        return 0;
    }
    return 1;
}
/* what is over her where she stands and is no roof is no ground anywhere on this dash (a level sheet some maps have
 * 2 m over a flat road: the road under it read as buried) */
static void TpPhantoms(uint32_t unit, const float pos[3])
{
    float zs[16];
    g_tpPhantoms = 0;
    int n = TpSurfaces(unit, pos[0], pos[1], pos[2], zs, 16), k = 0;
    for (int i = 0; i < n && k < 8; i++)
        if (zs[i] > pos[2] + 1.0f && !TpRoofed(unit, pos[0], pos[1], pos[2], zs[i] - pos[2])) g_tpPhantom[k++] = zs[i];
    g_tpPhantoms = k;
}
/* *why: 1 no surface there, 2 too high or too low, 3 something in the way, 4 not the ground she would stand on,
 * 5 she does not fit (the game's test), 6 she does not fit (the mod's looks) */
static int TpSafeSpot(uint32_t entity, uint32_t unit, const float pos[3], const float dir[2], float dist, float rise, float out[3], int* why)
{
    float down[3] = {0, 0, -1};
    if (!TpSpotAt(unit, pos, dir, dist, out)) { *why = 1; return 0; }
    if (out[2] - pos[2] > rise || pos[2] - out[2] > 12) { *why = 2; return 0; }
    for (int h = 0; h < 2; h++)
    {
        float up = h ? 1.6f : 0.9f, a[3] = {pos[0], pos[1], pos[2] + up}, b[3] = {out[0], out[1], out[2] + up};
        if (!TpClear(unit, a, b, 0.7f, 0) || !TpClear(unit, b, a, 0, 0.7f)) { *why = 3; return 0; }
    }
    float head[3] = {out[0], out[1], out[2] + 1.7f};
    int bodies = g_rayBodies;
    g_rayBodies = 1;   /* (an enemy standing there is not the ground) */
    float g = RayWith(unit, head, down, 2.2f, 0, 0x80000009u, NULL);
    g_rayBodies = bodies;
    if (g < 0 || fabsf(g - 1.7f) > 0.35f) { *why = 4; return 0; }
    int fit = KbFitsOn(entity, unit, out);
    if (fit < 0) fit = TpFitsLooks(unit, out) ? 1 : -1;
    if (fit <= 0) { *why = fit ? 6 : 5; return 0; }
    return 1;
}
/* Her pose for the step: Yui's dash clip, one still pose, before and after it and nothing else. It plays in a state of
 * layer 14 of the Helldiver's machine (docs/research/helldiver-state-machine.md, section 10): a looping one-clip
 * state with no mask, over the weapon arm's layer, which only its own two events enter and leave, and which nothing
 * else in the machine listens to. So all of her is the clip, arms and legs, and no other layer changes state. As her
 * slide pose: the game's clip id goes back when the dash is over; any Helldiver of this machine playing that emote
 * meanwhile shows her pose. */
#define SLOT_CLIP 0xA9CC08u        /* the state's one clip */
#define SLOT_GAME UINT64_C(0xB5085AB1F219FFE3)
#define SLOT_BLEND 0xA9A6C4u       /* the blend time of the default state's link to it */
#define SLOT_BLEND_GAME 0.2f
#define EV_SLOT_IN 0xAAB42C3Au
#define EV_SLOT_OUT 0xED0F0CCEu
/* her recovery has the state's twin (state 17, its own event in): a state entered anew starts its clip at the start */
#define SLOT2_CLIP 0xA9E9E8u
#define SLOT2_GAME UINT64_C(0x6DE20894049C8D3C)
#define SLOT2_BLEND 0xA9CD50u      /* the blend time of the first state's link to the twin */
#define EV_SLOT2_IN 0xA8AFB7FBu
static int g_slotState;            /* 0 not looked at, 1 as the game ships it, -1 not */
static int g_slotOn;
static double g_slotOffAt;
static unsigned g_slotSets;
static int SlotFind(void)
{
    uint64_t clip = 0, clip2 = 0;
    float blend = 0, blend2 = 0;
    if (g_slotState) return g_slotState > 0;
    if (!PoseFind()) return 0;
    g_slotState = -1;
    /* (the game's own, or hers from an earlier write the game did not reload) */
    if (hf->read(g_sm + SLOT_CLIP, &clip, 8) || hf->read(g_sm + SLOT_BLEND, &blend, 4) || (clip != SLOT_GAME && clip != DASH_CLIP) || !(blend > 0.01f && blend < 1) ||
        hf->read(g_sm + SLOT2_CLIP, &clip2, 8) || hf->read(g_sm + SLOT2_BLEND, &blend2, 4) || (clip2 != SLOT2_GAME && clip2 != REC_CLIP) || !(blend2 > 0.01f && blend2 < 1))
    {
        Log("her dash pose: off (its state of the Helldiver's machine is not as the game ships it)");
        return 0;
    }
    g_slotState = 1;
    return 1;
}
static void SlotSet(int on)
{
    if (on && (!s_dashPose || !SlotFind() || !(s_canGet(ANIM_TYPE, DASH_CLIP) & 1) || !(s_canGet(ANIM_TYPE, REC_CLIP) & 1)))
    {
        static unsigned told;
        if (s_dashPose && g_slotState > 0 && told++ < 3) Log("her dash pose: her clips are not loaded (the mod's data/ patch)");
        on = 0;
    }
    if (on) g_slotOffAt = 0;
    if (on == g_slotOn || !g_sm || g_slotState <= 0) return;
    uint64_t clip = on ? DASH_CLIP : SLOT_GAME, clip2 = on ? REC_CLIP : SLOT2_GAME;
    float blend = on ? 0.1f : SLOT_BLEND_GAME, blend2 = on ? 0.03f : SLOT_BLEND_GAME;   /* (the recovery starts as she lands) */
    int bad = !PoseWrite(g_sm + SLOT_CLIP, &clip, 8) + !PoseWrite(g_sm + SLOT_BLEND, &blend, 4) + !PoseWrite(g_sm + SLOT2_CLIP, &clip2, 8) + !PoseWrite(g_sm + SLOT2_BLEND, &blend2, 4);
    g_slotOn = on;
    if (on) g_slotSets++;
    if (g_slotSets <= 3 || bad) Log("her dash pose: %s%s", on ? "her two clips are in their states" : "the game's clips are back", bad ? " (a write failed)" : "");
}
/* Co-op: her machine tells the others of each dash (LP_POSE: how long the pose stays). A machine with the kit puts
 * her clip in the state and sends her Helldiver there the state's events itself, so it does not rest on the game
 * passing them on. */
static void PoseMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    static unsigned told;
    LpPose m;
    memcpy(&m, payload, sizeof m);
    Other* o = OtherOfPeer(peer, 0);
    if (!o || !Plays(o) || !caster || caster != o->avatar || !isfinite(m.before) || !isfinite(m.after)) return;
    SlotSet(1);
    if (!g_slotOn) return;
    o->poseSwapAt = g_now + fminf(fmaxf(m.before, 0), 1.2f);
    o->poseOutAt = o->poseSwapAt + fminf(fmaxf(m.after, 0.05f), 1.2f);
    o->poseUnit = s_dashSlashLegs && LegIk(UnitOf(caster), 0) ? UnitOf(caster) : 0;
    SendAnim(caster, EV_SLOT_IN);
    if (told++ < 6) Log("co-op: player %016llx's Wolf's Path: her dash clip for %.2f s, her recovery for %.2f s", (unsigned long long)peer, (double)m.before, (double)m.after);
}
static struct { int phase, measured, fixes; double wantUntil, at, moveAt, outAt, watchUntil, fixWant; uint32_t me; float dir[2], from[3], to[3], dist, top, last[3]; } g_tp;
static unsigned g_tpBacks;
static unsigned g_tpNone;
static void PathCuts(const float at[3]);
/* Her step's sound: sounds/dash.wav of the mod's folder (Yui's recording), played through Windows as Ascalon's parry
 * clash is (winmm's PlaySound, found at run time; a sound bank of a mod's own does not reach the game's sound engine:
 * docs/ascalon-design.md). Read into memory once and scaled at each play by the game's Master and SFX volumes
 * (audio_volume, sfx_volume of the profile's user_settings.config) times dash_volume. Her own machine only. */
static BOOL (WINAPI* g_playSound)(LPCSTR, HMODULE, DWORD);
static struct { uint8_t* file; uint8_t* play; uint32_t size, data, bytes; } g_wav[2];   /* 0 her step, 1 her parry */
#define g_dashWav g_wav[0]
static const char* const kWavName[2] = {"dash", "deflect"};
static char g_userSettings[MAX_PATH];
static float GameVolume(void)
{
    static char text[16384];
    float master = 1, sfx = 1;
    FILE* f = g_userSettings[0] ? fopen(g_userSettings, "rb") : NULL;
    if (!f) return 1;
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    for (char* line = text; line && *line; line = strchr(line, '\n'), line = line ? line + 1 : NULL)
    {
        float v;
        if (sscanf(line, "audio_volume = %f", &v) == 1) master = v;
        else if (sscanf(line, "sfx_volume = %f", &v) == 1) sfx = v;
    }
    if (master > 1.5f) master /= 100;
    if (sfx > 1.5f) sfx /= 100;
    float v = master * sfx;
    return v < 0 ? 0 : v > 1 ? 1 : v;
}
static void DashSoundInit(void)
{
    char path[MAX_PATH], pattern[MAX_PATH];
    HMODULE winmm = LoadLibraryA("winmm.dll");
    g_playSound = winmm ? (BOOL (WINAPI*)(LPCSTR, HMODULE, DWORD))(void*)GetProcAddress(winmm, "PlaySoundA") : NULL;
    for (int w = 0; w < 2; w++)
    {
        snprintf(path, sizeof path, "%s\\sounds\\%s.wav", hf->mod_folder(self), kWavName[w]);
        FILE* f = fopen(path, "rb");
        if (f)
        {
            fseek(f, 0, SEEK_END);
            long size = ftell(f);
            fseek(f, 0, SEEK_SET);
            uint8_t* buf = size > 44 && size < (16 << 20) ? malloc((size_t)size) : NULL;
            uint8_t* play = buf ? malloc((size_t)size) : NULL;
            if (play && fread(buf, 1, (size_t)size, f) == (size_t)size && !memcmp(buf, "RIFF", 4) && !memcmp(buf + 8, "WAVE", 4))
            {
                uint32_t at = 12, data = 0, bytes = 0, pcm16 = 0;
                while (at + 8 <= (uint32_t)size)
                {
                    uint32_t len = Word(buf + at + 4);
                    if (!memcmp(buf + at, "fmt ", 4) && len >= 16) pcm16 = buf[at + 8] == 1 && buf[at + 9] == 0 && buf[at + 22] == 16;
                    if (!memcmp(buf + at, "data", 4)) { data = at + 8; bytes = len <= (uint32_t)size - data ? len : (uint32_t)size - data; break; }
                    at += 8 + len + (len & 1);
                }
                if (pcm16 && bytes) { g_wav[w].file = buf; g_wav[w].play = play; g_wav[w].size = (uint32_t)size; g_wav[w].data = data; g_wav[w].bytes = bytes; buf = play = NULL; }
            }
            free(buf); free(play);
            fclose(f);
        }
    }
    /* the newest user_settings.config of HellForge's profiles */
    FILETIME newest = {0, 0};
    WIN32_FIND_DATAA fd;
    snprintf(pattern, sizeof pattern, "%s\\..\\..\\userdata\\profiles\\*", hf->mod_folder(self));
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
            WIN32_FILE_ATTRIBUTE_DATA a;
            snprintf(path, sizeof path, "%s\\..\\..\\userdata\\profiles\\%s\\user_settings.config", hf->mod_folder(self), fd.cFileName);
            if (GetFileAttributesExA(path, GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &newest) > 0) { newest = a.ftLastWriteTime; memcpy(g_userSettings, path, sizeof path); }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    Log("her sounds: her step's %s, her parry's %s, %s; the game's volume (Master x SFX) reads %.2f", g_wav[0].file ? "read (sounds\\dash.wav)" : "not there (no 16-bit sounds\\dash.wav)",
        g_wav[1].file ? "read (sounds\\deflect.wav)" : "not there (no 16-bit sounds\\deflect.wav)",
        g_playSound ? "played through Windows" : "winmm's PlaySound not found: no sound", (double)GameVolume());
}
static void WavPlay(int w, float volume)
{
    static unsigned told;
    if (!g_playSound || !g_wav[w].file) return;
    float game = GameVolume(), vol = game * fminf(fmaxf(volume, 0), 2);
    vol *= vol;   /* (loudness, not amplitude, as Ascalon's) */
    if (told++ < 8) Log("her %s sound: at amplitude %.2f (the game's %.2f x its volume %.2f, squared)", kWavName[w], (double)vol, (double)game, (double)volume);
    if (vol <= 0.001f) return;
    memcpy(g_wav[w].play, g_wav[w].file, g_wav[w].size);
    int16_t* smp = (int16_t*)(void*)(g_wav[w].play + g_wav[w].data);
    int scale = (int)(vol * 4096.0f + 0.5f);
    for (uint32_t i = 0, n = g_wav[w].bytes / 2; i < n; i++)
    {
        int v = smp[i] * scale / 4096;
        smp[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    g_playSound((LPCSTR)g_wav[w].play, NULL, 0x0004 | 0x0001 | 0x0002);   /* SND_MEMORY | SND_ASYNC | SND_NODEFAULT */
}
static void DashSound(void) { if (s_dashSound) WavPlay(0, s_dashVolume); }
static uint64_t TpKindOf(uint32_t hu)
{
    for (int k = 0; hu && k < FOES; k++) if (g_foe[k] && UnitOf(g_foe[k]) == hu) return g_foeRes[k];
    return 0;
}
/* her two state words (the watch for a set-back tells them, and each step, to compare) */
static void TpStateWords(uint32_t me, uint64_t flags[2])
{
    uintptr_t rec = Pointer(game + 0x3326D20);
    flags[0] = flags[1] = 0;
    for (int i = 0; rec && i < 4; i++)
    {
        uint32_t named = 0;
        uintptr_t r = rec + 0x1238u * (unsigned)i;
        if (ReadAt(r + 0x53E170, &named, 4) && named == me) { ReadAt(r + 0x53E888, flags, 16); break; }
    }
}
static void TpEnd(uint32_t me)
{
    if (g_tp.phase && g_slotOn)
    {
        if (me && me == g_tp.me) SendAnim(me, EV_SLOT_OUT);
        g_slotOffAt = g_now + 0.35;   /* (once the state has blended out) */
    }
    LegsBack(me);
    g_tp.phase = 0;
    g_tp.wantUntil = 0;
}
static void TpBegin(uint32_t me)
{
    uint32_t unit = UnitOf(me);
    float pos[3], dest[3] = {0, 0, 0}, dist = 0;
    int found = 0, why = 0, whys[7] = {0};
    g_tp.wantUntil = 0;
    if (!unit || !PlayerPose(pos, NULL)) return;
    g_tpSpawners = 0;
    for (int k = 0; k < FOES && g_tpSpawners < 64; k++)
        if (g_foe[k] && Spawner(g_foeRes[k]) && (g_tpSpawner[g_tpSpawners] = UnitOf(g_foe[k]))) g_tpSpawners++;
    g_tpBuried = 0;
    g_tpFaces = g_tpSolids = 0;
    TpNearFoes(pos);
    g_tpEnt = me;
    g_tpUnit = unit;
    g_tpAboveUnit = 0;
    g_tpUnder = 0;
    g_tpFull = g_tpNoHit = g_tpAbove = 0;
    kb_gameFit = s_gameFit;
    TpPhantoms(unit, pos);
    for (float d = s_s3Distance; !found && d >= 2.0f; d -= 0.5f)
    {
        if (TpSafeSpot(me, unit, pos, g_tp.dir, d, fmaxf(d * 0.6f, 1.0f), dest, &why)) { found = 1; dist = d; }
        else whys[why]++;
    }
    if (!found)
    {
        if (g_tpNone++ < 60)
            Log("Wolf's Path: nowhere to set her down ahead from %.1f %.1f %.1f, heading %.2f %.2f (spots refused: %d no surface, %d too high or too low, %d something in the way, %d not the "
                "ground she would stand on, %d she does not fit by the game's test, %d by the mod's looks; %u underground, %d spawner structures near, %u looks down met more than they could hold, %u met nothing, %u spots under an enemy, the last unit %u of kind %016llx)",
                (double)pos[0], (double)pos[1], (double)pos[2], (double)g_tp.dir[0], (double)g_tp.dir[1], whys[1], whys[2], whys[3], whys[4], whys[5], whys[6], g_tpBuried, g_tpSpawners, g_tpFull, g_tpNoHit, g_tpAbove,
                g_tpAboveUnit, (unsigned long long)TpKindOf(g_tpAboveUnit));
        return;
    }
    float before = fminf(fmaxf(s_dashBefore, 0), 1.2f), after = fminf(fmaxf(s_dashAfter, 0), 1.2f);   /* (each clip is 1.5 s and loops) */
    unsigned long long ms = GetTickCount64();
    g_path.readyAt = g_now + s_s3Cooldown;
    g_path.ncut = 0;
    atomic_store(&g_pathSafeMs, ms + (unsigned long long)((before + after + 0.15f) * 1000));
    atomic_store(&g_pathEndMs, ms + (unsigned long long)((before + after + 0.1f) * 1000));
    atomic_store(&g_myUnit, unit);
    if (o_trigger && g_paths < 12)
    {
        atomic_store(&g_evN, 0);
        atomic_store(&g_evStartMs, ms);
        atomic_store(&g_evUntilMs, ms + 1300);
    }
    g_tp.phase = 1;
    g_tp.measured = 0;
    g_tp.me = me;
    g_tp.at = g_now;
    g_tp.moveAt = g_now + before;
    g_tp.dist = dist;
    memcpy(g_tp.from, pos, sizeof pos);
    memcpy(g_tp.to, dest, sizeof dest);
    DashSound();
    SlotSet(1);
    if (g_slotOn)
    {
        LpPose m = {before, after};
        if (s_dashSlashLegs && LegIk(unit, 0)) g_legsUnit = unit;
        SendAnim(me, EV_SLOT_IN);
        KbSend(HF_TO_ALL, LP_POSE, &m, sizeof m);
    }
    g_tp.fixes = 0;
    if (g_paths++ < PATH_LOGS)
    {
        uint64_t flags[2];
        TpStateWords(me, flags);
        Log("Wolf's Path: a step of %.1f m, from %.1f %.1f %.2f to %.1f %.1f %.2f (%s: %d no surface, %d too high or too low, %d something in the way, %d not the ground she would stand on, %d no "
            "room by the game's test, %d by the mod's looks; %u underground, %u under an enemy, %d spawner structures near); her clips %s, her legs' IK %s; her state words %016llx %016llx",
            (double)dist, (double)pos[0], (double)pos[1], (double)pos[2], (double)dest[0], (double)dest[1], (double)dest[2],
            dist + 0.01f < s_s3Distance ? "the spots further on were refused" : "the full distance", whys[1], whys[2], whys[3], whys[4], whys[5], whys[6], g_tpBuried, g_tpAbove, g_tpSpawners,
            g_slotOn ? "are in" : "are not to be had", g_legsUnit ? "off" : "on", (unsigned long long)flags[0], (unsigned long long)flags[1]);
    }
}
static void TpFrame(uint32_t me)
{
    float zero[3] = {0, 0, 0}, at[3];
    int posing = g_tp.phase != 0;
    for (int i = 0; i < KB_PEERS; i++)
    {
        Other* o = &g_others[i];
        if (!o->poseOutAt) continue;
        if (o->poseSwapAt && g_now >= o->poseSwapAt && o->peer && o->avatar) { o->poseSwapAt = 0; SendAnim(o->avatar, EV_SLOT2_IN); }
        if (g_now < o->poseOutAt && o->peer) { posing = 1; continue; }
        o->poseOutAt = o->poseSwapAt = 0;
        if (o->avatar) SendAnim(o->avatar, EV_SLOT_OUT);
        if (o->poseUnit && UnitOf(o->avatar) == o->poseUnit) LegIk(o->poseUnit, 1);
        o->poseUnit = 0;
        if (g_slotOn) g_slotOffAt = g_now + 0.35;
    }
    if (g_slotOffAt && g_now >= g_slotOffAt && !posing) { g_slotOffAt = 0; SlotSet(0); }
    if (g_tp.wantUntil && !g_tp.phase)
    {
        if (g_now > g_tp.wantUntil || !g_alive || !me) g_tp.wantUntil = 0;
        else if (QueryIdle()) TpBegin(me);
    }
    /* Yui: she was set back after a step. For 4 s after one, a move of over 3 m between two frames is told. */
    if (g_tp.watchUntil && (g_tp.phase == 0 || g_tp.phase == 2) && me && me == g_tp.me && PlayerPose(at, NULL))
    {
        float dx = at[0] - g_tp.last[0], dy = at[1] - g_tp.last[1], dz = at[2] - g_tp.last[2], jump = sqrtf(dx * dx + dy * dy + dz * dz);
        if (jump > 3)
        {
            float bx = at[0] - g_tp.from[0], by = at[1] - g_tp.from[1];
            uint64_t flags[2];
            TpStateWords(me, flags);
            g_tpBacks++;
            Log("Wolf's Path: %.2f s after the step something moved her %.1f m in one frame, from %.1f %.1f %.2f to %.1f %.1f %.2f (%.1f m from where she pressed; her landing was %.1f %.1f %.2f; kept in "
                "place just then: %s; her state words %016llx %016llx)", g_now - g_tp.moveAt, (double)jump, (double)g_tp.last[0], (double)g_tp.last[1], (double)g_tp.last[2], (double)at[0], (double)at[1],
                (double)at[2], (double)sqrtf(bx * bx + by * by), (double)g_tp.to[0], (double)g_tp.to[1], (double)g_tp.to[2], g_tp.phase == 2 && s_dashHold ? "yes" : "no",
                (unsigned long long)flags[0], (unsigned long long)flags[1]);
            /* Back by where she pressed within 2 s of the step: a move of the game's that began before it (the one seen
             * started 1.2 m before her press, where the ground rose) ended and put her at its own start. She is set
             * down where she landed again. */
            if (g_tp.fixes < 3 && g_now - g_tp.moveAt < 2.0 && bx * bx + by * by < 3.0f * 3.0f) g_tp.fixWant = g_now + 0.3;
        }
        if (g_tp.fixWant && g_now > g_tp.fixWant) g_tp.fixWant = 0;
        if (g_tp.fixWant && QueryIdle())
        {
            float to[3] = {g_tp.to[0], g_tp.to[1], g_tp.to[2] + 0.05f};
            g_setPosition(NULL, me, to);
            if (g_setVelocity) g_setVelocity(NULL, me, zero);
            memcpy(at, to, sizeof at);
            g_tp.fixWant = 0;
            g_tp.fixes++;
            Log("Wolf's Path: set down at her landing again (%d of 3 for this step)", g_tp.fixes);
        }
        memcpy(g_tp.last, at, sizeof at);
        if (g_now > g_tp.watchUntil) g_tp.watchUntil = 0;
    }
    if (!g_tp.phase) return;
    if (!g_alive || !me || me != g_tp.me) { TpEnd(me); return; }
    if (g_tp.phase == 1)
    {
        int idle = QueryIdle();
        if (g_now < g_tp.moveAt)
        {
            /* kept where she pressed, so her pose is seen before she goes */
            if (s_dashHold && idle && PlayerPose(at, NULL)) { float p[3] = {g_tp.from[0], g_tp.from[1], at[2]}; g_setPosition(NULL, me, p); if (g_setVelocity) g_setVelocity(NULL, me, zero); }
            if (!(g_tp.measured & 1) && g_paths <= 6 && g_slotOn && g_now >= g_tp.moveAt - 0.05)
            {
                g_tp.measured |= 1;
                PoseMeasure(atomic_load(&g_myUnit), g_legsUnit ? "her dash clip before the step, legs' IK off" : "her dash clip before the step, legs' IK on", g_now - g_tp.at);
            }
            return;
        }
        if (!idle) { if (g_now > g_tp.moveAt + 0.5) { Log("Wolf's Path: the game's physics queries never came to rest: no step"); TpEnd(me); } return; }
        float to[3] = {g_tp.to[0], g_tp.to[1], g_tp.to[2] + 0.05f};
        g_setPosition(NULL, me, to);
        if (g_setVelocity) g_setVelocity(NULL, me, zero);
        if (g_slotOn) SendAnim(me, EV_SLOT2_IN);
        memcpy(g_tp.last, to, sizeof to);
        g_tp.watchUntil = g_now + 4;
        /* what stood on her way is cut as she passes: every metre of it */
        int steps = (int)ceilf(g_tp.dist);
        for (int i = 0; i <= steps; i++)
        {
            float t = steps ? (float)i / (float)steps : 1, p[3];
            for (int k = 0; k < 3; k++) p[k] = g_tp.from[k] + (g_tp.to[k] - g_tp.from[k]) * t;
            PathCuts(p);
        }
        g_tp.phase = 2;
        g_tp.outAt = g_now + fminf(fmaxf(s_dashAfter, 0), 1.2f);
        g_tp.moveAt = g_now;
        if (g_paths <= PATH_LOGS)
            Log("Wolf's Path: %.1f m, %d enem%s cut for %.0f each%s; %u hits on her came to nothing and %u dives were held so far; her damage rounds so far: %u sent, %u landed, %u turned by armour", (double)g_tp.dist, g_path.ncut, g_path.ncut == 1 ? "y" : "ies",
                s_s3Damage * Mult(), Asks() ? " (asked of the host)" : "", atomic_load(&g_pathSaved), atomic_load(&g_divesHeld), g_ticks, g_tickHits, g_tickTurned);
        return;
    }
    if (g_now < g_tp.outAt)
    {
        /* kept where she landed, so her pose is seen before she runs on (her height is the game's: she settles) */
        if (s_dashHold && QueryIdle() && PlayerPose(at, NULL)) { float p[3] = {g_tp.to[0], g_tp.to[1], at[2]}; g_setPosition(NULL, me, p); if (g_setVelocity) g_setVelocity(NULL, me, zero); }
        if (!(g_tp.measured & 2) && g_paths <= 6 && g_now >= g_tp.moveAt + 0.15)
        {
            g_tp.measured |= 2;
            PoseMeasure(atomic_load(&g_myUnit), !g_slotOn ? "after her step, her clips not in" : g_legsUnit ? "her recovery 0.15 s after the step, legs' IK off" : "her recovery 0.15 s after the step, legs' IK on", g_now - g_tp.at);
        }
        return;
    }
    TpEnd(me);
}
static void PathPress(void)
{
    static unsigned told;
    uint32_t me = atomic_load(&g_avatar);
    if (g_now < g_path.until) return;
    if (g_now < g_path.readyAt) { if (told++ < 6) Log("Wolf's Path: %.0f s to go", g_path.readyAt - g_now); return; }
    if (!g_setPosition || !g_raycast) { if (told++ < 6) Log("Wolf's Path: off (the game's movement or ray code is not the reviewed one)"); return; }
    /* not while she dives, lies prone or is thrown: her body's top is then under a crouch's height over her root */
    uint8_t d[24];
    float root[3], top = Descriptor(me, d) && PlayerPose(root, NULL) ? UnitTop(Word(d + 12), root) : 0;
    int diving = GetTickCount64() - atomic_load(&g_diveMs) < 1500;
    if (diving || (top > 0 && top < 0.9f))
    {
        static unsigned no;
        if (no++ < 12) Log("Wolf's Path: not now (%s; her body's top is %.2f m over her feet)", diving ? "she is diving" : "she is down", (double)top);
        return;
    }
    if (s_dashTeleport)
    {
        /* (the spot is looked for at the next frame the game's physics queries rest) */
        if (g_tp.phase || g_tp.wantUntil || !PathDir(g_tp.dir)) return;
        g_tp.top = top;
        g_tp.wantUntil = g_now + 0.25;
        return;
    }
    if (!PathDir(g_path.dir)) return;
    g_path.start = g_now;
    g_path.until = g_now + s_s3Time;
    g_path.exitAt = 0;
    g_path.ended = g_path.after = g_path.slash = 0;
    g_path.readyAt = g_now + s_s3Cooldown;
    g_path.gone = 0;
    g_path.ncut = 0;
    g_path.told = 0;
    g_path.spawner = g_path.measured = 0;
    atomic_store(&g_pathSafeMs, GetTickCount64() + (unsigned long long)((s_s3Time + 0.15f) * 1000));
    atomic_store(&g_pathEndMs, GetTickCount64() + (unsigned long long)((s_s3Time + 0.1f) * 1000));
    g_path.top = top;
    uint8_t my[24];
    atomic_store(&g_myUnit, Descriptor(me, my) ? Word(my + 12) : 0);
    atomic_store(&g_afterOn, 0);
    if (o_trigger && g_paths < 12)
    {
        atomic_store(&g_evN, 0);
        atomic_store(&g_evStartMs, GetTickCount64());
        atomic_store(&g_evUntilMs, GetTickCount64() + 1300);
    }
    PoseSet(1);
    PoseClip(DASH_CLIP);   /* (her slash may still be in from the dash before) */
    PoseSpeed(fminf(s_dashPoseSplit, DASH_CLIP_LEN) / fmaxf(s_s3Time, 0.05f));   /* (a pose still in from the dash before) */
    const char* why = "dash_game_slide 0";
    g_path.game = s_dashGameSlide && s_slideStart && PlayerPose(g_path.from, NULL) && GameSlide(me, g_path.dir, &why);
    if (g_path.game) g_gameSlides++;
    else
    {
        if (s_dashGameSlide) g_gameRefused++;
        SendAnim(me, EV_SLIDE);
    }
    if (g_paths < PATH_LOGS) Log("Wolf's Path: %s%s", g_path.game ? "the game's own slide moves her" : "she is moved along her line: ", g_path.game ? "" : s_slideStart ? why : "the game's slide is not the reviewed code");
    g_paths++;
}
/* every enemy within s3_width of her as she passes is cut once: s3_damage with her bonuses, and silenced as any hit of
 * hers. A joiner asks the host for the cuts. */
static void PathCuts(const float at[3])
{
    LpCut ask;
    double amount = s_s3Damage * Mult();
    /* the step: a ball of s3_radius about each point of her way, so a tall enemy's high parts count (Yui: "about 10m
     * radius in sphere so it could hit tall enemies"); the slide: s3_width to either side */
    float reach = s_dashTeleport ? fminf(fmaxf(s_s3Radius, 1), 40) : s_s3Width, near2 = (reach + 8) * (reach + 8);
    memset(&ask, 0, sizeof ask);
    for (int k = 0; k < FOES && g_path.ncut < PATH_CUTS; k++)
    {
        uint32_t e = g_foe[k];
        float q[3];
        int had = 0;
        if (!e || !Pos(e, q) || Dist2(q, at) > near2 || !TargetPos(e, g_foeRes[k], q) || !Alive(e)) continue;
        float dx = q[0] - at[0], dy = q[1] - at[1], dz = q[2] - (at[2] + 1.0f);
        if (s_dashTeleport ? dx * dx + dy * dy + dz * dz > reach * reach : (dx * dx + dy * dy > reach * reach || fabsf(dz) > 3.0f)) continue;
        for (int j = 0; j < g_path.ncut; j++) had |= g_path.cut[j] == e;
        if (had) continue;
        g_path.cut[g_path.ncut++] = e;
        if (Asks()) { uint32_t net = NetOf(e); if (net && ask.count < CUT_MAX) ask.net[ask.count++] = net; }
        else { g_hurtAp = s_s3Ap; if (Hurt(e, amount, 0)) g_pathCuts++; g_hurtAp = 0; }
    }
    if (!ask.count) return;
    ask.amount = (int32_t)fmin(amount, 1e7);
    if (KbSend(HF_TO_HOST, LP_CUT, &ask, 8 + 4 * ask.count)) g_pathCuts += ask.count;
}
static void PathFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    float at[3] = {0, 0, 0};
    if (PlayerPose(at, NULL))
    {
        memmove(&g_was[1], &g_was[0], sizeof g_was[0] * 7);
        memmove(&g_wasAt[1], &g_wasAt[0], sizeof g_wasAt[0] * 7);
        memcpy(g_was[0], at, sizeof at);
        g_wasAt[0] = g_now;
        if (g_wasN < 8) g_wasN++;
    }
    if (!g_alive) { atomic_store(&g_baseOn, 0); g_path.base = 0; LegsBack(me); if (g_path.game) { g_path.game = 0; SlideUntune(); } if (g_now < g_path.until) g_path.until = g_now; g_path.exitAt = g_path.standAt = 0; g_path.after = g_path.slash = 0; g_path.ended = 1; atomic_store(&g_afterOn, 0); if (g_poseOn) PoseSet(0); g_slashOffAt = 0; SlashSwap(0); }
    if (g_poseOffAt && g_now >= g_poseOffAt) { g_poseOffAt = 0; PoseSet(0); }
    TpFrame(me);
    TrigHook();
    TrigLogFrame();
    if (g_path.game && g_now < g_path.until && me)
    {
        void* ctx = SlideContext(me, NULL);
        int sliding = ctx && s_isSliding(ctx);
        float dt = (float)(g_wasAt[0] - g_wasAt[1]), dx = g_was[0][0] - g_was[1][0], dy = g_was[0][1] - g_was[1][1];
        float speed = g_wasN >= 2 && dt > 0.001f ? sqrtf(dx * dx + dy * dy) / dt : s_s3Speed;
        if (g_paths <= 3 && !g_path.measured && g_now - g_path.start > 0.3) { g_path.measured = 1; PoseMeasure(atomic_load(&g_myUnit), "her dash pose", g_now - g_path.start); }
        if (PlayerPose(at, NULL))
        {
            float gx = at[0] - g_path.from[0], gy = at[1] - g_path.from[1];
            g_path.gone = fmaxf(g_path.gone, sqrtf(gx * gx + gy * gy));
            PathCuts(at);
        }
        /* the game ended its slide, or something holds her (an enemy: its slide does not pass one): the rest of the
         * way she is moved as before, through enemies and short of a wall */
        if (!sliding || (g_now - g_path.start > 0.12 && speed < 0.3f * s_s3Speed))
        {
            uint8_t d[24];
            uint32_t mu = Descriptor(me, d) ? Word(d + 12) : 0;
            float dir[3] = {g_path.dir[0], g_path.dir[1], 0}, near_ = 9;
            for (int k = 0; mu && k < 2; k++)
            {
                float from[3] = {at[0], at[1], at[2] + (k ? 1.2f : 0.6f)};
                near_ = fminf(near_, SpawnerAhead(mu, from, dir, 2.0f));
            }
            if (near_ <= 2.0f)
            {
                g_path.until = g_now;   /* (the move's end takes the slide down) */
                g_path.spawner = 1;
                if (g_paths <= PATH_LOGS) Log("Wolf's Path: stopped by a spawner structure %.1f m ahead after %.1f m", (double)near_, (double)g_path.gone);
            }
            else
            {
                if (g_paths <= PATH_LOGS)
                    Log("Wolf's Path: the game's slide took her %.1f m in %.2f s (%s at %.1f m/s): moved along her line from here", (double)g_path.gone, g_now - g_path.start,
                        sliding ? "held by something" : "ended by the game", (double)speed);
                SlideStop(me);
                if (!sliding || !g_poseOn) SendAnim(me, EV_SLIDE);   /* (the game's exit reached layer 1: the slide's states again) */
                g_path.game = 0;
                g_path.gone = fminf(s_s3Speed * s_s3Time, (float)(g_now - g_path.start) * s_s3Speed);   /* (no catching up) */
            }
        }
    }
    else if (g_now < g_path.until && me && QueryIdle())
    {
        uint8_t d[24];
        uint32_t mu = Descriptor(me, d) ? Word(d + 12) : 0;
        float want = fminf(s_s3Speed * s_s3Time, (float)(g_now - g_path.start) * s_s3Speed), step = want - g_path.gone;
        if (mu && step > 0.001f && PlayerPose(at, NULL))
        {
            float dir[3] = {g_path.dir[0], g_path.dir[1], 0}, clear = 1e9f;
            int bodies = g_rayBodies;
            g_rayBodies = 1;
            for (int k = 0; k < 2; k++)
            {
                float from[3] = {at[0], at[1], at[2] + (k ? 1.2f : 0.6f)};
                float hit = RayWith(mu, from, dir, step + 0.45f, 0, 0x80000009u, NULL), spawner = SpawnerAhead(mu, from, dir, step + 0.45f);
                if (hit >= 0 && hit < clear) clear = hit;
                if (spawner < clear) { clear = spawner; g_path.spawner = 1; }
            }
            if (clear <= step + 0.45f)
            {
                g_path.until = g_now;
                if (g_paths <= PATH_LOGS) Log("Wolf's Path: stopped by %s %.1f m ahead after %.1f m", g_path.spawner ? "a spawner structure" : "something", (double)clear, (double)g_path.gone);
            }
            else
            {
                float nx = at[0] + dir[0] * step, ny = at[1] + dir[1] * step, nz = at[2];
                float top[3] = {nx, ny, at[2] + 0.6f}, down[3] = {0, 0, -1};
                float g = RayWith(mu, top, down, 2.1f, 0, 0x80000009u, NULL);
                if (g >= 0 && g <= 2.1f) nz = top[2] - g;   /* the ground there (none in reach: a drop; she falls after) */
                float p[3] = {nx, ny, nz};
                g_setPosition(NULL, me, p);
                if (g_setVelocity) { float v[3] = {dir[0] * s_s3Speed, dir[1] * s_s3Speed, 0}; g_setVelocity(NULL, me, v); }
                g_path.gone = want;
                memcpy(at, p, sizeof p);
            }
            g_rayBodies = bodies;
            PathCuts(at);
        }
    }
    /* The move is over. With her pose in, the rest of her clip plays where she stands: its after part, at a speed that
     * ends it in that part's own time (a move cut short by a wall has more of the clip left). Without it, the exit. */
    if (g_path.start && !g_path.ended && g_now >= g_path.until)
    {
        g_path.ended = 1;
        if (g_path.game)
        {
            if (g_paths <= PATH_LOGS) Log("Wolf's Path: the game's slide took her %.1f m in %.2f s", (double)g_path.gone, g_now - g_path.start);
            SlideStop(me);   /* (before the attack: the game starts no swing in a slide) */
            g_path.game = 0;
        }
        float len = DASH_CLIP_LEN, split = fminf(s_dashPoseSplit, len), full = s_s3Speed * s_s3Time;
        float done = full > 0 ? split * fminf(g_path.gone / full, 1) : split, afterTime = (len - split) / fmaxf(s_dashPoseAfter, 0.2f);
        if (g_setVelocity && me) { float v[3] = {0, 0, 0}; g_setVelocity(NULL, me, v); }
        int slashed = 0;
        if (s_dashSlash && g_alive && me && g_tryMelee && PlayerPose(g_path.end, NULL))
        {
            int swinging = 0;
            uint32_t* ctx = MeleeContext(me, &swinging);
            int base = s_dashSlashBase && o_trigger && g_poseOn && (s_canGet(ANIM_TYPE, SLASH_CLIP) & 1) && (SwordsHeld() || g_heldRes == HF_ENTITY_CQC2_SABER) && SlashFind();
            g_path.measured = 0;
            if (base)
            {
                atomic_store(&g_baseAim, 0);
                atomic_store(&g_baseHeld, 0);
                atomic_store(&g_baseOn, 1);   /* (before the swing starts: its events are held back from here) */
                SlashSwap(1);                 /* (the sword arm's states hold her clip, as on the swing's own body) */
                if (s_dashSlashLegs && LegIk(atomic_load(&g_myUnit), 0)) g_legsUnit = atomic_load(&g_myUnit);
                PoseClip(SLASH_CLIP);
                PoseSpeed(1.0f);
                SendAnim(me, EV_SLIDE);       /* the slide's start state again, now on her slash */
                if (ctx && swinging && g_endMelee) g_endMelee(ctx, AbilityIndex(Pointer(game + ABILITIES), me, NULL) ? 1 : 0);
                int hit = ctx && g_tryMelee(ctx);
                slashed = 1;
                g_path.slash = g_path.slashSeen = g_path.slashHers = g_path.base = 1;
                g_path.afterFrom = g_slashAt = g_now;
                g_slashOffAt = g_poseOffAt = 0;
                if (g_dashSlashes++ < PATH_LOGS)
                    Log("Wolf's Path: her slash's body plays where her dash pose does, her legs' IK %s; %s (her state words %016llx %016llx %016llx)%s", g_legsUnit ? "off" : "on",
                        hit ? "the swing runs under it for its hit" : ctx ? "the game does not let her swing now: the slash is a pose only" : "her action record was not found: a pose only",
                        (unsigned long long)g_meleeWords[0], (unsigned long long)g_meleeWords[1], (unsigned long long)g_meleeWords[2], swinging ? "; a swing still on from before the dash was ended for it" : "");
            }
            int hers = !base && g_poseOn && SlashFind() && (s_canGet(ANIM_TYPE, SLASH_CLIP) & 1);
            if (hers) SlashSwap(1);
            if (!base) {
            atomic_store(&g_afterTook, 0);
            atomic_store(&g_afterSword, 0);
            atomic_store(&g_afterOn, 1);   /* (the trigger hook notes the swing's events) */
            SendAnim(me, EV_STAND);        /* the body layer out of the slide's crouch; the slide's own states do not take it */
            /* (a swing from before the dash still counts as on: ended, so this one starts; the interrupt reads her
             * ability record unchecked, so only with one) */
            if (ctx && swinging && g_endMelee) g_endMelee(ctx, AbilityIndex(Pointer(game + ABILITIES), me, NULL) ? 1 : 0);
            slashed = ctx && g_tryMelee(ctx);
            if (slashed)
            {
                g_path.slash = 1;
                g_path.slashSeen = 0;
                g_path.slashHers = hers;
                if (hers && s_dashSlashLegs && LegIk(atomic_load(&g_myUnit), 0)) g_legsUnit = atomic_load(&g_myUnit);
                g_path.afterFrom = g_slashAt = g_now;
                g_slashOffAt = hers ? g_now + s_slashTime + 0.35 : 0;   /* (once her clip has blended out) */
                if (g_poseOn) g_poseOffAt = g_now + 0.3;   /* (the swing takes her out of the slide's states) */
                if (g_dashSlashes++ < PATH_LOGS)
                    Log("Wolf's Path: she attacks where it ends (%s)%s", hers ? "her own slash on a sword's swing" : "the game's swing: her clip or the swing's states are not to be had",
                        swinging ? "; a swing still on from before the dash was ended for it" : "");
            }
            else
            {
                static unsigned told;
                atomic_store(&g_afterOn, 0);
                if (hers) SlashSwap(0);
                if (told++ < PATH_LOGS)
                    Log("Wolf's Path: no attack where it ends (%s; her state words %016llx %016llx %016llx, a swing %s)", ctx ? "the game does not let her swing now" : "her action record was not found",
                        (unsigned long long)g_meleeWords[0], (unsigned long long)g_meleeWords[1], (unsigned long long)g_meleeWords[2], swinging ? "was on" : "was not on");
            }
            }
        }
        if (slashed) g_path.exitAt = 0;
        else if (g_poseOn && g_alive && afterTime + s_dashPoseLinger > 0.05f && PlayerPose(g_path.end, NULL))
        {
            PoseSpeed((len - done) / fmaxf(afterTime, 0.03f));
            g_path.after = 1;
            g_path.afterFrom = g_now;
            g_path.exitAt = g_now + afterTime + s_dashPoseLinger;   /* (the state holds the clip's last frame meanwhile) */
            atomic_store(&g_afterTook, 0);
            atomic_store(&g_afterOn, 1);
        }
        else g_path.exitAt = g_now + 0.1;
    }
    if (g_path.slash && me)
    {
        float v[3] = {0, 0, 0};
        /* kept where the move ended while her slash plays (the game's swing: for dash_pose_hold) */
        float keep = g_path.slashHers ? s_slashTime : fmaxf(s_dashPoseHold, 0.2f);
        if (g_now < g_path.afterFrom + keep && g_setPosition && QueryIdle()) { g_setPosition(NULL, me, g_path.end); if (g_setVelocity) g_setVelocity(NULL, me, v); }
        static const float kAt[] = {0.10f, 0.25f, 0.40f, 0.55f};
        if (g_path.slashHers && g_path.measured < 4 && g_now >= g_path.afterFrom + kAt[g_path.measured])
        {
            g_path.measured++;
            PoseMeasure(atomic_load(&g_myUnit), g_path.base ? g_legsUnit ? "her slash in the slide's state, legs' IK off" : "her slash in the slide's state, legs' IK on"
                                                             : g_legsUnit ? "her slash in the swing's states, legs' IK off" : "her slash in the swing's states, legs' IK on", g_now - g_path.afterFrom);
        }
        if (!g_path.slashSeen && g_now >= g_path.afterFrom + 0.15)
        {
            /* A swing's events take her out of the slide's states. One that sent none (a weapon whose swing the slide
             * does not know) would leave her in her dash pose: the slide's own exit then. A swing state ignores it. */
            uint32_t id = 0;
            float el = 0;
            int runs = RunningAbility(me, &id, &el), took = atomic_load(&g_afterTook);
            /* her clip plays only on a sword's swing: another weapon's swing is the game's, left to end by itself */
            int sword = o_trigger ? atomic_load(&g_afterSword) : runs && id >= 1 && id <= 3;
            if (g_path.slashHers && !sword) { g_path.slashHers = 0; g_slashOffAt = g_now; }
            g_path.slashSeen = 1;
            atomic_store(&g_afterOn, 0);
            if (!(o_trigger && took)) { SendAnim(me, EV_SLIDE_EXIT); g_path.standAt = g_now + 0.05; }
            if (g_dashSlashes <= PATH_LOGS)
                Log("Wolf's Path: her attack is ability %u (%.2f s in, %s), %s; %s", runs ? id : 0, (double)el, runs ? "running" : "not running", sword ? "a sword's swing: her slash" : "not a sword's swing: the game's own",
                    !o_trigger ? "the slide's exit sent as well (the events sent to her cannot be seen)" : took ? "a swing's events reached her" : "no swing event reached her: the slide's exit sent");
        }
        if (g_now >= g_path.afterFrom + keep)
        {
            if (g_path.base)
            {
                /* her slash is over: the slide's own exit, as the dash pose ends; the swing's events reach her again */
                g_path.base = 0;
                atomic_store(&g_baseOn, 0);
                SendAnim(me, EV_MELEE_DONE);   /* (the sword arm's state's end) */
                SendAnim(me, EV_SLIDE_EXIT);
                g_path.standAt = g_now + 0.05;
                g_poseOffAt = g_now + 0.4;
                g_slashOffAt = g_now + 0.35;
                /* (the game holds her weapon raised from the swing's aim_hip, which never reached her machine) */
                if (atomic_exchange(&g_baseAim, 0)) SendAnim(me, EV_AIM_HIP);
                if (g_dashSlashes <= PATH_LOGS) Log("Wolf's Path: her slash is over; %u of the swing's events were held back", atomic_load(&g_baseHeld));
            }
            /* her slash is over: the ends its states would send (the body's, then the arm's, which layers 12 and 18 take too) */
            else if (g_path.slashHers) { SendAnim(me, EV_MELEE_MOVE_DONE); SendAnim(me, EV_MELEE_DONE); }
            LegsBack(me);
            g_path.slash = 0;
        }
    }
    if (g_slashOffAt && g_now >= g_slashOffAt) { g_slashOffAt = 0; SlashSwap(0); }
    if (g_path.after && atomic_load(&g_afterTook))
    {
        /* something else took her (a dive, a jump, a swing): no exit of the dash's, only the game's clips back */
        g_path.after = 0;
        g_path.exitAt = 0;
        atomic_store(&g_afterOn, 0);
        if (g_poseOn) g_poseOffAt = g_now + 0.3;
    }
    if (g_path.after && g_path.exitAt && me)
    {
        if (g_now < g_path.afterFrom + s_dashPoseHold)
        {
            /* kept where the move ended, so the pose is seen before she runs on */
            float v[3] = {0, 0, 0};
            if (g_setPosition && QueryIdle()) { g_setPosition(NULL, me, g_path.end); if (g_setVelocity) g_setVelocity(NULL, me, v); }
        }
        else if (g_wasN >= 2 && g_wasAt[0] > g_wasAt[1] && sqrtf(Dist2(g_was[0], g_was[1])) / (float)(g_wasAt[0] - g_wasAt[1]) > 2.0f)
            g_path.exitAt = g_now;   /* she moves on: the rest of the pose is cut */
    }
    if (g_path.exitAt && g_now >= g_path.exitAt)
    {
        g_path.exitAt = 0;
        g_path.after = 0;
        atomic_store(&g_afterOn, 0);
        g_path.standAt = g_now + 0.05;
        SendAnim(me, EV_SLIDE_EXIT);
        if (g_poseOn) g_poseOffAt = g_now + 0.4;   /* once the exit has blended her pose out */
    }
    if (g_path.standAt && g_now >= g_path.standAt)
    {
        g_path.standAt = 0;
        /* (standing, then the walk or the idle by how fast she goes now, as Blaze's slide ends) */
        float v = g_wasN >= 2 && g_wasAt[0] > g_wasAt[1] ? sqrtf(Dist2(g_was[0], g_was[1])) / (float)(g_wasAt[0] - g_wasAt[1]) : 0;
        SendAnim(me, EV_STAND);
        SendAnim(me, v > 1.0f ? EV_WALK : EV_IDLE);
        if (v > 1.0f) SendAnim(me, EV_JOG);
    }
    if (g_path.start && !g_path.told && g_now >= g_path.until)
    {
        g_path.told = 1;
        if (g_paths <= 30)
            Log("Wolf's Path: %.1f m, %d enem%s cut for %.0f each%s; %u hits on her came to nothing and %u dives were held so far; her body's top was %.2f m over her feet at the start",
                (double)g_path.gone, g_path.ncut, g_path.ncut == 1 ? "y" : "ies", s_s3Damage * Mult(), Asks() ? " (asked of the host)" : "", atomic_load(&g_pathSaved),
                atomic_load(&g_divesHeld), (double)g_path.top);
    }
}

/* ---- Wolf's Shroud: her parry, and the smoke it leaves (docs/lappland-design.md) ------------------------------------
 * The parry is Ascalon's: a right-click press within parry_window s before a hit, a melee weapon in hand: the hit does
 * nothing and the attacker is stunned. Its reward is hers: for trail_seconds s a smoke cloud (the G-3 Smoke's blast)
 * is left at her feet every trail_every s. Within cloud_radius m of one, for cloud_seconds s from its start, enemies
 * see her smoke_stealth percent less far (Ascalon's visibility row) and whoever is after her loses her every
 * forget_every s (Lost Contact's records).
 * Co-op: the hit is cancelled on her own machine, where it is applied. The stun, the clouds and what enemies sense are
 * the host's: a joiner asks for the stun and each cloud, and her state says when she is in her smoke. */
static uintptr_t VisRow(uint32_t e)
{
    uint32_t i;
    uintptr_t m = Pointer(game + 0x3326540), rows;
    if (!e || !m || !Lookup(m + 0x20, e, 1048576, &i) || i >= 262144 || !(rows = Pointer(m + 0x40))) return 0;
    return rows + 20ull * i;
}
/* a Helldiver's visibility row (base +0, floor +12) cut or given back; a row another value was written to since is left */
static void VisCut(Vis* v, uint32_t e, int on)
{
    if (v->cut && v->entity != e) v->cut = 0;   /* a new Helldiver: the old one's row went with it */
    if (!on && !v->cut) return;
    uintptr_t row = VisRow(e);
    float base, floor, mult = 1 - fminf(fmaxf(s_smokeStealth, 0), 99) / 100;
    if (!row || !ReadAt(row, &base, 4) || !ReadAt(row + 12, &floor, 4)) { v->cut = 0; return; }
    if (on)
    {
        if (!(base >= 0 && base <= 10) || !(floor >= 0 && floor <= 10)) return;
        if (!v->cut && !(base >= 0.1f)) return;   /* not a row the research knows */
        if (!v->cut || fabsf(base - v->wroteBase) > 1e-6f) { v->oldBase = base; v->wroteBase = base * mult; hf->write(row, &v->wroteBase, 4); }
        if (!v->cut || fabsf(floor - v->wroteFloor) > 1e-6f) { v->oldFloor = floor; v->wroteFloor = floor * mult; hf->write(row + 12, &v->wroteFloor, 4); }
        if (!v->cut && g_hides++ < 12) Log("Wolf's Shroud: Helldiver %u in her smoke: enemies see her %.0f%% less far", e, (double)s_smokeStealth);
        v->cut = 1;
        v->entity = e;
        return;
    }
    if (fabsf(base - v->wroteBase) <= 1e-6f) hf->write(row, &v->oldBase, 4);
    if (fabsf(floor - v->wroteFloor) <= 1e-6f) hf->write(row + 12, &v->oldFloor, 4);
    v->cut = 0;
}
/* forgetting her (Lost Contact's records, as Ascalon reads them: behaviour game+0x3326740, perception game+0x3326548) */
static uintptr_t Behaviour(uint32_t e)
{
    uintptr_t m = Pointer(game + 0x3326740), recs;
    uint32_t i, count;
    if (!m || !Lookup(m + 0x40, e, 1048576, &i) || !ReadAt(m + 0x20, &count, 4) || i >= count || i >= 16384 || !(recs = Pointer(m + 0x60))) return 0;
    return recs + 0x1F8ull * i;
}
static uintptr_t Perception(uint32_t e)
{
    uintptr_t m = Pointer(game + 0x3326548), recs;
    uint32_t i;
    if (!m || !Lookup(m + 0x30, e, 1048576, &i) || i >= 16384 || !(recs = Pointer(m + 0x50))) return 0;
    return recs + 0x13F8ull * i;
}
static const struct { uint32_t count, entries; } kSenseLists[3] = {{0x310, 0x318}, {0x818, 0x820}, {0xD20, 0xD28}};
static const uint32_t kSenseSingles[3] = {0x1228, 0x1278, 0x12C8};
/* her entries taken out of a perception record: how many */
static int ForgetIn(uintptr_t pr, uint32_t her)
{
    int n = 0;
    for (int l = 0; l < 3; l++)
    {
        uint32_t c = 0;
        if (!ReadAt(pr + kSenseLists[l].count, &c, 4) || c > 16 || !c) continue;
        uint8_t list[16 * 0x50];
        if (!ReadAt(pr + kSenseLists[l].entries, list, 0x50u * c)) continue;
        uint32_t keep = 0;
        for (uint32_t k = 0; k < c; k++)
            if (Word(list + 0x50u * k) != her) { if (keep != k) memmove(list + 0x50u * keep, list + 0x50u * k, 0x50); keep++; }
        if (keep == c) continue;
        if (keep && hf->write(pr + kSenseLists[l].entries, list, 0x50u * keep)) continue;
        if (hf->write(pr + kSenseLists[l].count, &keep, 4)) continue;
        n += (int)(c - keep);
    }
    for (int s = 0; s < 3; s++)
    {
        uintptr_t at = pr + kSenseSingles[s];
        uint32_t id = 0, used = 0;
        static const uint32_t zero = 0;
        if (ReadAt(at, &id, 4) && id == her && ReadAt(at + 0x48, &used, 4) && used && !hf->write(at + 0x48, &zero, 4)) n++;
    }
    return n;
}
/* every enemy within forget_range m of her drops her as its target and loses what it sensed of her: how many did */
static int ForgetHer(uint32_t her, const float at[3])
{
    int n = 0;
    for (int j = 0; j < FOES; j++)
    {
        uint32_t id = g_foe[j];
        uint8_t d[24], b[0xA0];
        float p[3];
        if (!id || !Descriptor(id, d) || Quad(d) != g_foeRes[j] || !UnitNode(Word(d + 12), 0, p) || Dist2(p, at) > s_forgetRange * s_forgetRange) continue;
        uintptr_t br = Behaviour(id), pr = Perception(id), sq = 0;
        uint32_t perceiver = 0;
        int had = 0;
        if (br && ReadAt(br, b, sizeof b))
        {
            perceiver = Word(b + 0x68);
            if (Word(b + 0x18) == her)
            {
                static const uint32_t z = 0;
                static const uint64_t z8 = 0;
                hf->write(br + 0x18, &z, 4); hf->write(br + 0x78, &z, 4); hf->write(br + 0x98, &z8, 8);
                had = 1;
            }
        }
        if (perceiver && perceiver != id) sq = Perception(perceiver);
        if (pr && ForgetIn(pr, her)) had = 1;
        if (sq && ForgetIn(sq, her)) had = 1;
        n += had;
    }
    return n;
}
static uint64_t g_smokePackage;   /* the G-3 Smoke's (its LoadoutPackage record +0x08); all ones: not to be had */
static void SmokePackage(void)
{
    static double next;
    if (!g_smokePackage)
    {
        uint32_t stride = 0;
        uintptr_t p = hf->component_record("LoadoutPackageComponentData", HF_ENTITY_G3_SMOKE, &stride);
        if (!p || !ReadAt(p + 8, &g_smokePackage, 8) || !g_smokePackage) { g_smokePackage = ~0ull; Log("Wolf's Shroud: the G-3 Smoke's package is not known: her clouds may show no smoke"); }
    }
    if (g_smokePackage == ~0ull || g_now < next) return;
    next = g_now + (hf->load_package(self, g_smokePackage) == HF_PACKAGE_RESIDENT ? 10 : 0.5);
}
#define CLOUDS 32
static struct { float at[3]; double until; } g_cloud[CLOUDS];
static double g_trailUntil, g_trailNext, g_forgetAt;
static Vis g_selfVis;
static atomic_ullong g_pressMs, g_parrySafeMs;   /* her last right-click press; no hit lands on her before the second */
static atomic_int g_meleeHeld;
static atomic_uint g_parrySeq, g_parryDealer, g_parryOwner;
static _Atomic int32_t g_parryAmount;
static unsigned g_parries, g_puffs, g_forgot;
static int MeleeRes(uint64_t res)
{
    static const uint64_t k[] = {HF_ENTITY_CQC20_BREACHING_HAMMER, HF_ENTITY_CQC72_ENTRENCHMENT_TOOL, HF_ENTITY_CQC9_DEFOLIATION_TOOL, HF_ENTITY_CQC1_ONE_TRUE_FLAG,
                                 HF_ENTITY_CQC19_STUN_LANCE, HF_ENTITY_CQC2_SABER, HF_ENTITY_CQC30_STUN_BATON, HF_ENTITY_CQC42_MACHETE, HF_ENTITY_CQC5_COMBAT_HATCHET};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (res == k[i]) return 1;
    return 0;
}
static int InSmoke(const float at[3])
{
    for (int i = 0; i < CLOUDS; i++)
        if (g_now < g_cloud[i].until && Dist2(g_cloud[i].at, at) <= s_cloudRadius * s_cloudRadius) return 1;
    return 0;
}
/* a cloud where she stands: counted here for cloud_seconds, and made by the host */
static void Puff(const float feet[3])
{
    int slot = 0;
    LpPuff m = {{feet[0], feet[1], feet[2] + 0.3f}};
    for (int i = 1; i < CLOUDS; i++) if (g_cloud[i].until < g_cloud[slot].until) slot = i;
    memcpy(g_cloud[slot].at, feet, sizeof g_cloud[slot].at);
    g_cloud[slot].until = g_now + s_cloudSeconds;
    g_puffs++;
    if (Asks()) KbSend(HF_TO_HOST, LP_PUFF, &m, sizeof m);
    else KbExplosion(HF_EXPLOSION_G3_SMOKE_DETONATION, m.at, atomic_load(&g_avatar));
}
/* Her deflect (Yui's clip: her left sword swept up in 0.33 s, nothing else of her moves). It plays in the third of
 * layer 14's one-clip states (state 20, its own event in), with the left arm's mask (41) in place of the state's
 * none, so she walks, aims and swings under it. As her dash clips: the game's clip and mask go back after. */
#define SLOT3_CLIP 0xA9F6D8u
#define SLOT3_GAME UINT64_C(0x7583BBE5C70C42FE)
#define SLOT3_MASK 0xA9F69Cu       /* the state's mask index: -1 as shipped */
#define SLOT3_BLEND 0xA9A704u      /* the blend time of the default state's link to it */
#define EV_SLOT3_IN 0xF25A0312u
#define MASK_LEFT_ARM 41
#define DEFLECT_LEN 0.30           /* (out before the clip's 0.33 s loop around) */
static int g_defState, g_defOn;
static double g_defOutAt, g_defOffAt;
static unsigned g_deflects;
static void DeflectSet(int on)
{
    if (on && !g_defState)
    {
        uint64_t clip = 0;
        int32_t mask = 0;
        float blend = 0;
        if (!PoseFind()) return;
        g_defState = -1;
        if (hf->read(g_sm + SLOT3_CLIP, &clip, 8) || hf->read(g_sm + SLOT3_MASK, &mask, 4) || hf->read(g_sm + SLOT3_BLEND, &blend, 4) || (clip != SLOT3_GAME && clip != DEFLECT_CLIP) ||
            (mask != -1 && mask != MASK_LEFT_ARM) || !(blend > 0.01f && blend < 1))
        {
            Log("her deflect: off (its state of the Helldiver's machine is not as the game ships it)");
            return;
        }
        g_defState = 1;
    }
    if (on && (g_defState <= 0 || !(s_canGet(ANIM_TYPE, DEFLECT_CLIP) & 1)))
    {
        static unsigned told;
        if (g_defState > 0 && told++ < 3) Log("her deflect: her clip is not loaded (the mod's data/ patch)");
        return;
    }
    if (on) g_defOffAt = 0;
    if (on == g_defOn || !g_sm || g_defState <= 0) return;
    uint64_t clip = on ? DEFLECT_CLIP : SLOT3_GAME;
    int32_t mask = on ? MASK_LEFT_ARM : -1;
    float blend = on ? 0.05f : SLOT_BLEND_GAME;
    int bad = !PoseWrite(g_sm + SLOT3_CLIP, &clip, 8) + !PoseWrite(g_sm + SLOT3_MASK, &mask, 4) + !PoseWrite(g_sm + SLOT3_BLEND, &blend, 4);
    g_defOn = on;
    if (g_deflects < 3 || bad) Log("her deflect: %s%s", on ? "her clip and the left arm's mask are in its state" : "the game's clip and mask are back", bad ? " (a write failed)" : "");
}
static void DeflectStart(uint32_t me, const char* why)
{
    LpDeflect m = {1};
    if (!s_dashPose || !me || g_tp.phase || g_now < g_defOutAt) return;   /* (not over her dash clips, which have the layer) */
    DeflectSet(1);
    if (!g_defOn) return;
    SendAnim(me, EV_SLOT3_IN);
    g_defOutAt = g_now + DEFLECT_LEN;
    KbSend(HF_TO_ALL, LP_DEFLECT, &m, sizeof m);
    if (g_deflects++ < 12) Log("her deflect: plays (%s)", why);
}
static void DeflectMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    Other* o = OtherOfPeer(peer, 0);
    if (!o || !Plays(o) || !caster || caster != o->avatar || g_now < o->deflectOutAt) return;
    DeflectSet(1);
    if (!g_defOn) return;
    SendAnim(caster, EV_SLOT3_IN);
    o->deflectOutAt = g_now + DEFLECT_LEN;
}
static void DeflectFrame(uint32_t me)
{
    int playing = 0;
    if (g_defOutAt)
    {
        if (g_now < g_defOutAt) playing = 1;
        else { g_defOutAt = 0; if (me && !g_tp.phase) SendAnim(me, EV_SLOT_OUT); g_defOffAt = g_now + 0.3; }
    }
    for (int i = 0; i < KB_PEERS; i++)
    {
        Other* o = &g_others[i];
        if (!o->deflectOutAt) continue;
        if (g_now < o->deflectOutAt && o->peer) { playing = 1; continue; }
        o->deflectOutAt = 0;
        if (o->avatar && !o->poseOutAt) SendAnim(o->avatar, EV_SLOT_OUT);
        g_defOffAt = g_now + 0.3;
    }
    if (g_defOffAt && g_now >= g_defOffAt && !playing) { g_defOffAt = 0; DeflectSet(0); }
}
/* the enemy behind a hit: its owner if that is an enemy, else what dealt it */
static uint32_t Attacker(uint32_t dealerNet, uint32_t ownerNet)
{
    uint32_t o = NetOk(ownerNet) ? EntityOfNet(ownerNet) : 0, d = NetOk(dealerNet) ? EntityOfNet(dealerNet) : 0;
    if (o && FoeKind(ResOf(o))) return o;
    return d && FoeKind(ResOf(d)) ? d : 0;
}
static void ShroudFrame(void)
{
    static int prevR;
    static unsigned seen;
    uint32_t me = atomic_load(&g_avatar);
    float at[3];
    int rdown = Focused() && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    if (rdown && !prevR)
    {
        atomic_store(&g_pressMs, GetTickCount64());
        if (s_parryClip == 2 && s_shroud && g_alive && (SwordsHeld() || MeleeRes(g_heldRes))) DeflectStart(me, "the right-click");
    }
    prevR = rdown;
    DeflectFrame(me);
    atomic_store(&g_meleeHeld, s_shroud && g_alive && (SwordsHeld() || MeleeRes(g_heldRes)));
    if (s_shroud) SmokePackage();
    unsigned seq = atomic_load(&g_parrySeq);
    if (seq != seen)
    {
        seen = seq;
        uint32_t foe = Attacker(atomic_load(&g_parryDealer), atomic_load(&g_parryOwner));
        g_parries++;
        Charge();   /* the parry counts as a hit of hers */
        if (s_parrySound) WavPlay(1, s_parryVolume);
        if (s_parryClip == 1) DeflectStart(me, "a parry");
        if (foe && s_parryStun > 0)
        {
            LpParry m = {NetOf(foe)};
            if (Asks()) { if (m.attacker) KbSend(HF_TO_HOST, LP_PARRY, &m, sizeof m); }
            else if (hf->apply_status) hf->apply_status(self, foe, HF_STATUS_STUN_MEDIUM, s_parryStun);
        }
        g_trailUntil = g_now + s_trailSeconds;
        g_trailNext = g_now;
        if (g_parries <= 20)
            Log("Wolf's Shroud: a parry: a hit of %d came to nothing; %s; her smoke trails for %.0f s", atomic_load(&g_parryAmount),
                !foe ? "its attacker is not an enemy known here" : Asks() ? "the host is asked to stun its attacker" : "its attacker is stunned", (double)s_trailSeconds);
    }
    int have = g_alive && me && PlayerPose(at, NULL);
    if (have && g_now < g_trailUntil && g_now >= g_trailNext) { g_trailNext = g_now + fmaxf(s_trailEvery, 0.2f); Puff(at); }
    g_inSmoke = s_shroud && have && InSmoke(at);
    if (Asks()) return;   /* (the host cuts what enemies sense of a joiner, from her state) */
    VisCut(&g_selfVis, me, g_inSmoke);
    if (g_inSmoke && g_now >= g_forgetAt) { g_forgetAt = g_now + fmaxf(s_forgetEvery, 0.2f); g_forgot += (unsigned)ForgetHer(me, at); }
}
/* on the host, another player who plays her: in her smoke by her own word */
static void ShroudOther(Other* o)
{
    float at[3];
    if (!Hosting()) return;
    int in = s_shroud && Plays(o) && (o->st.flags & LP_SMOKE) != 0;
    if (Plays(o)) SmokePackage();
    VisCut(&o->vis, o->avatar, in);
    if (in && g_now >= o->forgetAt && EntityPos(o->avatar, at)) { o->forgetAt = g_now + fmaxf(s_forgetEvery, 0.2f); g_forgot += (unsigned)ForgetHer(o->avatar, at); }
}
/* a joiner's cloud and a joiner's parry, done here on the host */
static void PuffMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    static unsigned told;
    LpPuff m;
    memcpy(&m, payload, sizeof m);
    Other* o = OtherOfPeer(peer, 0);
    float at[3];
    const char* why = NULL;
    if (!Hosting()) why = "this machine is not the host";
    else if (!o || !Plays(o) || !caster || caster != o->avatar) why = "its sender is not known to play her";
    else if (!KbFinite(m.at, 3) || !EntityPos(caster, at) || Dist2(at, m.at) > 8.0f * 8.0f) why = "it is not where she is";
    else if (g_now - o->puffAt < 0.15) why = "too soon after her last";
    if (why) { if (told++ < 20) Log("co-op: a smoke cloud another player asked for was refused: %s", why); return; }
    o->puffAt = g_now;
    KbExplosion(HF_EXPLOSION_G3_SMOKE_DETONATION, m.at, caster);
}
static void ParryMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    static unsigned told;
    LpParry m;
    memcpy(&m, payload, sizeof m);
    Other* o = OtherOfPeer(peer, 0);
    uint32_t foe = NetOk(m.attacker) ? EntityOfNet(m.attacker) : 0;
    float at[3], p[3];
    const char* why = NULL;
    if (!Hosting()) why = "this machine is not the host";
    else if (!o || !Plays(o) || !caster || caster != o->avatar) why = "its sender is not known to play her";
    else if (!foe || !FoeKind(ResOf(foe)) || !Alive(foe)) why = "its attacker is not a living enemy here";
    else if (!EntityPos(caster, at) || !EntityPos(foe, p) || Dist2(at, p) > 40.0f * 40.0f) why = "its attacker is not near her";
    else if (g_now - o->parryAt < 0.2) why = "too soon after her last";
    if (why) { if (told++ < 20) Log("co-op: a parry's stun another player asked for was refused: %s", why); return; }
    o->parryAt = g_now;
    if (hf->apply_status && s_parryStun > 0) hf->apply_status(self, foe, HF_STATUS_STUN_MEDIUM, s_parryStun);
}
static void ShroudReset(void)
{
    VisCut(&g_selfVis, g_selfVis.entity, 0);
    for (int i = 0; i < KB_PEERS; i++) VisCut(&g_others[i].vis, g_others[i].vis.entity, 0);
    memset(g_cloud, 0, sizeof g_cloud);
    g_trailUntil = g_trailNext = g_forgetAt = 0;
    g_inSmoke = 0;
    atomic_store(&g_parrySafeMs, 0);
    atomic_store(&g_pressMs, 0);
    g_parries = g_puffs = g_forgot = g_hides = 0;
}

/* ---- her readout: Sundial's and Wolf Spirit's charge over the game, until she has a HUD (0.1.0: nothing said Wolf
 * Spirit was charged, so it was never started). A screen of HellForge's overlay host that is always open and takes no
 * input, as Portals' minimap icons are; drawn on the render thread from the game thread's numbers. ---------------- */
static void ReadoutBar(const HfDraw* d, float x, float y, float w, const char* name, const char* value, float f, HfColour c)
{
    d->text(x, y - 15, name, 13, HF_FACE_TITLE, HF_ALIGN_LEFT, c);
    d->text(x + w, y - 15, value, 13, HF_FACE_TITLE, HF_ALIGN_RIGHT, c);
    d->rect(x, y - 3, x + w, y + 3, HF_RGBA(10, 12, 16, 170), 0, 0);
    if (f > 0) d->rect(x, y - 3, x + w * (f > 1 ? 1 : f), y + 3, c, 0, 0);
}
static int ReadoutDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    if (!g_inMission || !kb_kit_on || !g_alive || !game) return 1;
    if (GetTickCount64() - atomic_load(&g_hudMs) < 1500) return 1;   /* (her HUD addon shows them) */
    static float t;
    t += dt > 0 && dt < 1 ? dt : 0;
    const HfColour steel = HF_RGBA(206, 214, 226, 230), hot = HF_RGBA(240, 110, 70, 240);
    float w = 200, gap = 28, x = d->width / 2 - w * 1.5f - gap, y = 1012;
    char text[40];
    int s1 = g_s1Charge, s2 = g_s2Charge, n1 = s_s1Hits, n2 = s_s2Hits;
    if (atomic_load(&g_sundialOn)) ReadoutBar(d, x, y, w, "SUNDIAL", "ON", 1, hot);
    else { snprintf(text, sizeof text, "%d / %d", s1, n1); ReadoutBar(d, x, y, w, "SUNDIAL", text, n1 > 0 ? (float)s1 / (float)n1 : 0, steel); }
    x += w + gap;
    if (Wolf())
    {
        double left = g_wolfUntil - g_now;
        snprintf(text, sizeof text, "%.0f s", left > 0 ? left : 0);
        ReadoutBar(d, x, y, w, "WOLF SPIRIT", text, s_s2Seconds > 0 ? (float)(left / s_s2Seconds) : 0, hot);
    }
    else if (s2 >= n2)
    {
        /* charged: her key, pulsing */
        snprintf(text, sizeof text, "PRESS %s", s_keys[1].label);
        ReadoutBar(d, x, y, w, "WOLF SPIRIT", text, 1, HF_RGBA(240, 110, 70, (int)(150 + 90 * sinf(t * 6))));
    }
    else { snprintf(text, sizeof text, "%d / %d", s2, n2); ReadoutBar(d, x, y, w, "WOLF SPIRIT", text, n2 > 0 ? (float)s2 / (float)n2 : 0, steel); }
    x += w + gap;
    double wait = g_path.readyAt - g_now;
    if (wait > 0) { snprintf(text, sizeof text, "%.0f s", wait); ReadoutBar(d, x, y, w, "WOLF'S PATH", text, s_s3Cooldown > 0 ? 1 - (float)(wait / s_s3Cooldown) : 1, steel); }
    else { snprintf(text, sizeof text, "PRESS %s", s_keys[2].label); ReadoutBar(d, x, y, w, "WOLF'S PATH", text, 1, steel); }
    return 1;
}
static void ReadoutInstall(void)
{
    static int once;
    if (once++) return;
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || !hf->add_screen || !hf->screen_show) { Log("readout: this HellForge has no screens: her charges show in the log only"); return; }
    HfScreen screen = {sizeof screen, "Lappland's charges", 0, 0, NULL, ReadoutDraw, NULL, NULL};
    int id = hf->add_screen(self, &screen);
    if (!id) { Log("readout: the screen was refused: her charges show in the log only"); return; }
    hf->screen_show(self, id, 1);
}

/* ---- the hit code (another thread): her armour penetration --------------------------------------------------------
 * A slash is no bullet: its round has slash_ap for the game's calculation of its hit, put back after (the kit base
 * restores it): the hit's penetration by impact angle (+0x9C, +0xA0, +0xA4), as Ascalon's mark raises its ticks'. In
 * Wolf Spirit her melee and slash hits have s2_ap (Arts damage: armour does not turn it). */
static void HitBefore(KbHitCall* c)
{
    int wolf = Wolf();
    if (c->kind != KB_HIT_CALC || (s_slashAp <= 0 && s_s3Ap <= 0 && !(wolf && s_s2Ap > 0))) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t h[HIT_SIZE];
    if (!me || !ReadAt((uintptr_t)c->hit, h, sizeof h)) return;
    uint32_t kind = Word(h), target = Word(h + 0x20), dealer = Word(h + 0x80), owner = Word(h + 0x100);
    if (!target || target == me || !(dealer == me || (owner == me && (!dealer || Mine(dealer))))) return;
    float ap = 0;
    if (kind == 0)
    {
        int owed = 0;
        float own = 0;
        for (int i = 0; i < TICKS && !owed; i++) if (g_tick[i].e == target && g_tick[i].left > 0) { owed = 1; own = g_tick[i].ap; }
        if (!owed) return;
        ap = wolf && s_s2Ap > s_slashAp ? s_s2Ap : s_slashAp;
        if (own > ap) ap = own;
    }
    else if ((kind == 5 || kind == 6 || kind == 7) && wolf) ap = s_s2Ap;
    if (ap <= 0) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;   /* not the reviewed layout */
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = c->saved[k] > ap ? c->saved[k] : ap;
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
    g_pierced++;
}

/* ---- the damage event ------------------------------------------------------------------------------------------- */
static uint32_t g_rng = 0x9E3779B9u;
static float Chance(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (float)(g_rng >> 8) * (1.0f / 16777216.0f); }
/* Sundial: a share of the hits on her cancelled (her chance to resist Physical damage): hits, not damage over time
 * (kind 2: fire, gas, acid) */
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    (void)me;
    unsigned long long now = GetTickCount64();
    /* Wolf's Path: no hit lands on her while she slides */
    if (now < atomic_load(&g_pathSafeMs)) { e->cancel = 1; atomic_fetch_add(&g_pathSaved, 1); return; }
    /* Wolf's Shroud: a right-click press just before a hit of something else's, a melee weapon in hand (not fire,
     * gas or acid over time); then nothing lands for parry_invuln s */
    if (now < atomic_load(&g_parrySafeMs) && d->amount > 0) { e->cancel = 1; return; }
    if (atomic_load(&g_meleeHeld) && d->amount > 0 && d->kind != 2 && !MineHit(d))
    {
        unsigned long long press = atomic_load(&g_pressMs);
        if (press && now >= press && now - press <= (unsigned long long)(s_parryWindow * 1000))
        {
            e->cancel = 1;
            atomic_store(&g_parryDealer, d->dealer);
            atomic_store(&g_parryOwner, d->owner);
            atomic_store(&g_parryAmount, d->amount);
            atomic_store(&g_parrySafeMs, now + (unsigned long long)(s_parryInvuln * 1000));
            atomic_store(&g_pressMs, 0);   /* one press, one parry */
            atomic_fetch_add(&g_parrySeq, 1);
            return;
        }
    }
    /* her own slash's shot never hurts her (a joiner's is the host's round, fired for her) */
    if (d->kind == 0 && d->amount > 0 && d->amount <= SHOT_MARK && g_now < g_shot.until && (Asks() || MineHit(d))) { e->cancel = 1; return; }
    if (!atomic_load(&g_sundialOn) || d->kind == 2 || d->amount <= 0 || Chance() >= s_s1Resist) return;
    e->cancel = 1;
    if (g_resisted++ < 20) Log("Sundial: a hit of %d on her cancelled", d->amount);
}
/* Whose plasma shot a marked hit at this point is: hers (0) or one fired here for another player (her place in
 * g_others, plus 1), by the line it flew along; -1 none in flight. Its damage and where it started are given back. */
static int ShotOwner(const float at[3], int32_t* amount, float from[3])
{
    int best = -1;
    float bestOff = 1e30f;
    for (int i = -1; i < KB_PEERS; i++)
    {
        const float* f = i < 0 ? g_shot.from : g_others[i].shot.from;
        const float* dr = i < 0 ? g_shot.dir : g_others[i].shot.dir;
        double until = i < 0 ? g_shot.until : g_others[i].shot.until;
        if (!(g_now < until)) continue;
        float v[3] = {at[0] - f[0], at[1] - f[1], at[2] - f[2]}, along = v[0] * dr[0] + v[1] * dr[1] + v[2] * dr[2];
        float off = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] - along * along;
        if (along < -2 || off >= bestOff) continue;
        bestOff = off;
        best = i + 1;
        *amount = i < 0 ? g_shot.amount : g_others[i].shot.amount;
        memcpy(from, f, 3 * sizeof(float));
    }
    return best;
}
/* An enemy to her hits: the kit base's, or a turret that is a part of one. A War Strider's turrets are entities of
 * their own with health and a turret record, no behaviour and no holder, so the kit base's test passes them over.
 * Sentries and emplacements are friends, and what a Helldiver rides has seats: neither is asked here. */
static int HitFoe(uint32_t e, uint64_t res, uint32_t* of)
{
    static unsigned told, part;
    uint32_t stride, by = 0;
    if (FoeEntity(e, res, of)) return 1;
    int turret = hf->component_record("TurretComponentData", res, &stride) != 0, health = hf->component_record("HealthComponentData", res, &stride) != 0;
    int seats = hf->component_record("SeatCollectionComponentData", res, &stride) != 0, behaviour = hf->component_record("BehaviorComponentData", res, &stride) != 0;
    int held = WielderOf(e, &by) && by && by != e;
    int foe = turret && health && !seats && !held && !FriendRes(res) && res != AVATAR;
    if (foe ? part++ < 12 : told++ < 40)
        Log("her hit met entity %u, kind %016llx: %s (turret record %d, health %d, behaviour %d, seats %d, held by entity %u)", e, (unsigned long long)res,
            foe ? "a turret that is a part of an enemy: it counts" : "not an enemy: nothing charged", turret, health, behaviour, seats, held ? by : 0);
    return foe;
}
/* A hit on anything but her. With the kit picked: her own. On a host: also the hits of the other players who play her,
 * and of the rounds fired here for them (docs/lappland-design.md, "Co-op"). */
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    /* (a damage round that armour turned is told: Yui, "it didnt damage the warstriders") */
    if (!e->cancel && d->amount <= 0 && d->target != me && d->kind == 0 && MineHit(d))
        for (int j = 0; j < TICKS; j++)
            if (g_tick[j].e == d->target && g_tick[j].left > 0 && g_tick[j].until >= g_now)
            {
                g_tick[j].left--;
                if (g_tickTurned++ < 16) Log("her damage round on entity %u dealt nothing (the game's amount %d; its armour penetration %.0f): armour turned it", d->target, d->amount, (double)g_tick[j].ap);
                break;
            }
    if (e->cancel || d->amount <= 0 || d->target == me) return;
    /* a damage round landing on an enemy it was spawned over: her slash or Wolf's Path, or another player's */
    if (d->kind == 0 && MineHit(d))
        for (int j = 0; j < TICKS; j++)
            if (g_tick[j].e == d->target && g_tick[j].left > 0 && g_tick[j].until >= g_now)
            {
                g_tick[j].left--;
                d->amount = g_tick[j].amount > 0 ? g_tick[j].amount : 1;
                g_tickHits++;
                QueueHit(d->target, 0, 1, g_tick[j].owner);
                return;
            }
    /* a plasma shot landing (its mark, see Shot): the slash's damage on an enemy the swing has not hit; nothing on
     * anyone else */
    int32_t shotAmount = 0;
    float shotFrom[3];
    int owner = d->kind == 0 && d->amount <= SHOT_MARK && MineHit(d) ? ShotOwner(d->position, &shotAmount, shotFrom) : -1;
    if (owner >= 0)
    {
        uint8_t id[24];
        uint32_t of = d->target;   /* the enemy itself, when the bolt met something it wears */
        int swung = 0, foe = Descriptor(d->target, id) && HitFoe(d->target, Quad(id), &of);
        for (int j = 0; j < g_swing.nhit && !owner; j++) swung |= g_swing.hit[j] == d->target || g_swing.hit[j] == of;
        /* its bolts fly side by side: an enemy one of them has hit takes nothing from the next */
        uint32_t* had = owner ? g_others[owner - 1].shot.hit : g_shot.hit;
        int* nhad = owner ? &g_others[owner - 1].shot.nhit : &g_shot.nhit;
        if (foe && !swung)
        {
            int twice = 0;
            for (int j = 0; j < *nhad; j++) twice |= had[j] == of;
            if (twice) { e->cancel = 1; return; }
        }
        /* (an ending bolt's own life is the reach: whatever it lands on counts) */
        float reach = s_shotEnds && g_shotSpeed > 0 ? 1000 : s_slashReach + 1.5f;
        if (!foe || swung || Dist2(d->position, shotFrom) > reach * reach)
        {
            e->cancel = 1;
            g_shotWhy[!foe ? 0 : swung ? 1 : 2]++;
            uint32_t by = 0;
            if (!WielderOf(d->target, &by)) by = 0;
            if (g_shotPassed++ < 40)
                Log("Lord: a plasma shot met entity %u (kind %016llx, held by entity %u) %.1f m out and did nothing (%s)", d->target, (unsigned long long)Quad(id), by,
                    sqrt(Dist2(d->position, shotFrom)), !foe ? "not an enemy" : swung ? "the swing itself hit it" : "beyond slash_reach");
            return;
        }
        d->amount = shotAmount > 0 ? shotAmount : 1;
        if (*nhad < SLASH_HITS) had[(*nhad)++] = of;
        if (g_shotHits++ < 30 || of != d->target)
            Log("Lord: a plasma shot hit entity %u %.1f m out for %d%s%s", d->target, sqrt(Dist2(d->position, shotFrom)), d->amount,
                of != d->target ? " (what an enemy wears: the hit is on its wearer)" : FoeKind(Quad(id)) ? "" : " (an enemy's gear, its wearer not known)",
                owner ? " (another player's)" : "");
        if (FoeKind(Quad(id))) AddFoe(d->target, Quad(id));
        QueueHit(of, 0, 1, owner);
        return;
    }
    int melee = d->kind == 5 || d->kind == 6 || d->kind == 7;
    uint8_t tid[24];
    /* another player's melee, dealt here: her bonus, and the hit queued for its silence and for telling her */
    Other* o = melee && Hosting() ? OtherOfHit(d) : NULL;
    if (o)
    {
        float at[3];
        uint32_t of = d->target;
        if (!EntityPos(o->avatar, at) || Dist2(d->position, at) >= 7.0f * 7.0f || !Descriptor(d->target, tid) || !HitFoe(d->target, Quad(tid), &of)) return;
        int32_t base = d->amount;
        if (o->st.mult > 1) ScaleDamage(d, o->st.mult);
        if (FoeKind(Quad(tid))) AddFoe(d->target, Quad(tid));
        QueueHit(of, base, 0, (int)(o - g_others) + 1);
        if (g_served[0]++ < 10) Log("co-op: a melee hit of player %016llx's on entity %u: %d, x%.2f", (unsigned long long)o->peer, d->target, base, (double)o->st.mult);
        return;
    }
    if (!kb_kit_on) return;   /* standing by: only what is done for the others */
    /* her melee, told as Voymastina and Ascalon tell it: a hit of hers of kind 5, 6 or 7 (impact, ability, flat) that
     * lands within 6 m of her, on anything but a Helldiver or a friend */
    float mePos[3];
    if (!melee || !MineHit(d) || !PlayerPose(mePos, NULL) || Dist2(d->position, mePos) >= 6.0f * 6.0f) return;
    if (Asks())
    {
        /* a joiner: the host sees this hit and deals with it; one raised here too would count twice */
        static unsigned told;
        if (told++ < 5) Log("co-op: a melee hit of hers was raised on this machine too (left to the host)");
        return;
    }
    if (!Descriptor(d->target, tid) || Quad(tid) == AVATAR || FriendRes(Quad(tid))) return;
    int32_t base = d->amount;
    double mult = Mult();
    if (mult != 1) ScaleDamage(d, mult);
    /* only an enemy charges her skills, is silenced and is passed over by the swing's slash (not a crate or a fence) */
    uint32_t of = d->target;
    if (!HitFoe(d->target, Quad(tid), &of)) return;
    if (FoeKind(Quad(tid))) AddFoe(d->target, Quad(tid));
    QueueHit(of, base, 0, 0);
}
/* HF_ON_DAMAGE_PRE: the kit base's routing while the kit is picked; on a host that stands by, only the hits of the
 * other players who play her */
static void OnDamage(HfMod* mod, const HfEventInfo* info, void* user)
{
    if (kb_kit_on) { OnDamagePre(mod, info, user); return; }
    HfDamagePreEvent* e = (HfDamagePreEvent*)(void*)info;
    if (!g_inMission || e->cancel || !Hosting()) return;
    DamageDealt(e, &e->damage, atomic_load(&g_avatar));
}

/* ---- events ------------------------------------------------------------------------------------------------------ */
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    DropFoe(k->victim);
    for (int i = 0; i < SILENT; i++) { uint32_t v = k->victim; atomic_compare_exchange_strong(&g_silent[i], &v, 0); }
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
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar == atomic_load(&g_avatar) && w->resource != g_heldRes) { g_heldRes = w->resource; g_swingDamage = 0; }
    OnWeapon(mod, info, user);
}
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (info->kind == HF_ON_PLAYER_SPAWN)
    {
        if (p->entity && p->entity != atomic_load(&g_avatar)) { atomic_store(&g_avatar, p->entity); g_avatarNet = 0; }
        g_alive = 1;
        LearnNet();
        return;
    }
    g_alive = 0;
    /* Sundial lasts until she dies; her charges start again with her */
    if (atomic_exchange(&g_sundialOn, 0)) Log("Sundial: off (she is down)");
    atomic_store(&g_wolfOn, 0);
    g_s1Charge = g_s2Charge = 0;
    g_swing.pending = 0;   /* (her swords are let go on the game thread: SwordFrame) */
}
/* Co-op, for bug reports: whether this machine is solo, the host or a joiner. Enemies' abilities run on the host, so
 * her silence works solo and as the host; a joiner's does not reach it yet. */
static const char* RoleName(uint32_t r) { return r == HF_SESSION_HOST ? "host" : r == HF_SESSION_JOINER ? "joiner" : "solo"; }
static void SessionFrame(int force)
{
    static double at;
    if (!force && g_now < at) return;
    at = g_now + 2;
    HfSession ses;
    memset(&ses, 0, sizeof ses);
    if (hf->session) hf->session(self, &ses);
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(self);
    uint32_t n = 0;
    if (!pm || !ReadAt(pm + 0x84, &n, 4) || n > 4) n = 0;
    if (force || ses.role != g_role || n != g_players)
        Log("co-op: %s, %u player%s in the lobby%s%s", RoleName(ses.role), n, n == 1 ? "" : "s", hf->session ? "" : " (no session API: read as solo)",
            ses.role != HF_SESSION_JOINER ? "" : s_coop ? ": the host deals her hits' bonus, her silences, her slashes and her cuts" : ": coop 0, so her silence does not reach the host");
    g_role = ses.role;
    g_players = n;
}
/* her Helldiver's network id from the player list (Hina 0.1.4: no spawn event of hers may name it) */
static void NetFromPlayers(void)
{
    static double at;
    if (g_now < at) return;
    at = g_now + 1;
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(self), lu = (uintptr_t)hf_global_LocalUser(self);
    uint64_t mine = 0, peer = 0;
    uint32_t count = 0, net = 0;
    if (!pm || !lu || !ReadAt(lu + 0xB398, &mine, 8) || !mine || !ReadAt(pm + 0x84, &count, 4) || count > 4) return;
    for (uint32_t i = 0; i < count; i++)
        if (ReadAt(pm + 0x2C8 + 0x38u * i, &peer, 8) && peer == mine && ReadAt(pm + 0x3A8 + 0x20u * i, &net, 4) && NetOk(net))
        {
            g_avatarNet = net;
            return;
        }
}

static void Reset(const char* why)
{
    int start = !strcmp(why, "mission start");
    if (start) KitDecide();
    if (start) g_role = g_players = ~0u;   /* logged again at the mission's first frame */
    if (g_swings || g_meleeHits || g_slashes)
        Log("%s (%s, %u players): %u swings, %u melee hits; %u slashes sent, %u landed (%u plasma shots, %u landed, %u met something and did nothing: %u no "
            "enemy, %u the swing's own, %u past the reach; %u damage rounds, %u landed); %u silences, %u running abilities interrupted, %u calls for reinforcements refused; Wolf Spirit %u times; %u hits on her cancelled by "
            "Sundial; %u hits given her armour penetration",
            why, RoleName(g_role), g_players == ~0u ? 0 : g_players, g_swings, g_meleeHits, g_slashes, g_slashHits, g_shots, g_shotHits, g_shotPassed, g_shotWhy[0],
            g_shotWhy[1], g_shotWhy[2], g_ticks,
            g_tickHits, g_silences, g_cuts, atomic_load(&g_callsRefused), g_wolves, g_resisted, g_pierced);
    if (g_parries || g_puffs || g_forgot)
        Log("%s: Wolf's Shroud: %u parries, %u smoke clouds, enemies lost a Helldiver in her smoke %u times", why, g_parries, g_puffs, g_forgot);
    ShroudReset();
    if (g_paths || g_served[0] || g_served[1] || g_served[2] || g_fromHost)
        Log("%s: Wolf's Path %u times, %u cuts, %u hits on her came to nothing; for other players: %u melee hits, %u plasma shots, %u cuts, %u hits told; %u of her hits told by the host",
            why, g_paths, g_pathCuts, atomic_load(&g_pathSaved), g_served[0], g_served[1], g_served[2], g_served[3], g_fromHost);
    if (g_gameSlides || g_gameRefused) Log("%s: Wolf's Path on the game's own slide %u times, moved along her line from the start %u times", why, g_gameSlides, g_gameRefused);
    g_gameSlides = g_gameRefused = 0;
    if (!start) KbCoopEnd();
    SlideUntune();              /* her slide speeds are the game's again */
    g_path.game = g_path.base = 0;
    atomic_store(&g_baseOn, 0);
    LegsBack(atomic_load(&g_avatar));
    g_measures = 0;
    if (g_poseOn) PoseSet(0);   /* the machine outlives the mission: the game's slide goes back */
    memset(&g_tp, 0, sizeof g_tp);
    for (int i = 0; i < KB_PEERS; i++) { g_others[i].poseOutAt = g_others[i].poseSwapAt = 0; g_others[i].poseUnit = 0; }
    g_slotOffAt = 0;
    if (g_slotOn) SlotSet(0);   /* (and the emote her dash pose borrows) */
    g_defOutAt = g_defOffAt = 0;
    for (int i = 0; i < KB_PEERS; i++) g_others[i].deflectOutAt = 0;
    if (g_defOn) DeflectSet(0);
    if (g_fitAsked || g_tpNone)
        Log("%s: the game's fit test was asked %u times and said no %u times (%u not asked); no spot for Wolf's Path %u times; %u units taken for parts of enemies; she was moved after a step %u times", why,
            g_fitAsked, g_fitNo, g_fitSkipped, g_tpNone, g_tpParts, g_tpBacks);
    g_fitAsked = g_fitNo = g_fitSkipped = g_tpNone = g_tpParts = g_tpBacks = 0;
    g_poseOffAt = 0;
    g_poses = 0;
    g_slashOffAt = 0;
    SlashSwap(0);               /* and the game's swing */
    g_slashSwaps = g_dashSlashes = 0;
    g_slashAt = -100;
    Body(start);
    g_paths = g_pathCuts = g_fromHost = 0;
    atomic_store(&g_pathSaved, 0);
    atomic_store(&g_pathSafeMs, 0);
    atomic_store(&g_pathEndMs, 0);
    atomic_store(&g_divesHeld, 0);
    memset(&g_path, 0, sizeof g_path);
    memset(g_served, 0, sizeof g_served);
    g_wasN = 0;
    /* the units drawn for her swords go with the mission's world; the players are told of again */
    memset(g_others, 0, sizeof g_others);
    memset(&g_selfDrawn, 0, sizeof g_selfDrawn);
    g_cosmetic = 0;
    g_swings = g_meleeHits = g_slashes = g_slashHits = g_ticks = g_tickHits = g_silences = g_cuts = g_resisted = g_wolves = g_pierced = 0;
    g_shots = g_shotHits = g_shotPassed = 0;
    memset(g_shotWhy, 0, sizeof g_shotWhy);
    memset(&g_shot, 0, sizeof g_shot);
    /* her swords go with the mission's world: the weapon's entity, and the left one's unit */
    g_w = W_IDLE;
    g_sword = g_wNew = g_left = 0;
    KbOffForget(&g_off, "her left sword");
    memset(g_card, 0, sizeof g_card);   /* (the old world took the cards) */
    memset(g_spark, 0, sizeof g_spark);
    memset(g_mark, 0, sizeof g_mark);
    g_leftShown = g_holdKnown = 0;
    g_wSwapAt = 0;
    memset(g_wGone, 0, sizeof g_wGone);
    atomic_store(&g_callsRefused, 0);
    g_s1Charge = g_s2Charge = 0;
    atomic_store(&g_sundialOn, 0);
    atomic_store(&g_wolfOn, 0);
    g_wolfUntil = 0;
    g_swingDamage = 0;
    memset(&g_swing, 0, sizeof g_swing);
    memset(g_tick, 0, sizeof g_tick);
    for (int k = 0; k < SILENT; k++) atomic_store(&g_silent[k], 0);
    atomic_store(&g_hitOut, atomic_load(&g_hitIn));
    if (start) g_avatarNet = 0;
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
    HitsInstall("her hits");
    KbWorldInstall();
    KbFitInit();
    WieldPins();
    UnitsInstall();
    KbOffInstall();
    g_staminaOk = hf->code_matches(game + 0xA50E2D, "f3 42 0f 11 8c 11 54 78 54 00");
    /* the interrupt and its one caller, as reviewed (Silence Probe) */
    if (hf->code_matches(game + 0x7CB610, "44 89 4c 24 20 44 89 44 24 18 53 55 56 57 41 55 41 56 41 57 48 81 ec a0 00 00 00 33 f6 8b da 3b 15") &&
        hf->code_matches(game + 0x941FAC, "48 8b 0d 8d 46 9e 02 41 b9 01 00 00 00 8b d3 45 8d 41 01 e8"))
        g_interrupt = (InterruptFn)(game + 0x7CB610);
    if (!hf->code_matches(game + 0x957390, "40 55 53 41 55 41 56 41 57 48 8d ac 24 a0 f6 ff ff 48 81 ec 60 0a 00 00") ||
        hf->hook_ex(self, game + 0x957390, (void*)DRequest, (void**)&o_request, 0) || !o_request)
    {
        o_request = NULL;
        Log("silence: the call for reinforcements could not be reached: a silenced enemy's call still brings them");
    }
    if (hf->code_matches(game + 0x808810, "48 89 5C 24 18 56 57 41 57 48 83 EC 20 3B 15")) g_anim = (AnimEventFn)(game + 0x808810);
    else Log("Wolf's Path: the animation event is not the reviewed code: she moves without the slide's look");
    /* the melee key's own start, and the start it calls */
    if (hf->code_matches(game + 0xA690D0, "40 53 48 83 EC 20 48 8B D9 E8 22 FF FF FF 84 C0 75 1C 48 8B CB E8 56 00 00 00 84 C0 74 10 48 8B CB E8 7A 05 00 00 B0 01 48 83 C4 20 5B C3") &&
        hf->code_matches(game + 0xA69670, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 40"))
        g_tryMelee = (TryMeleeFn)(game + 0xA690D0);
    else Log("Wolf's Path: the game's melee start is not the reviewed code: no attack where it ends");
    if (g_interrupt && hf->code_matches(game + 0xA69A00, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 60 48 8B 05 ?? ?? ?? ?? 48 33 C4"))
        g_endMelee = (EndMeleeFn)(game + 0xA69A00);
    if (!hf->code_matches(game + 0xA50890, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 54 41 55 41 56 41 57") ||
        hf->hook_ex(self, game + 0xA50890, (void*)DiveDetour, (void**)&o_dive, 0) || !o_dive)
    {
        o_dive = NULL;
        Log("Wolf's Path: her dive could not be reached: only her body's height tells a dive from standing");
    }
    if (hf->code_matches(game + 0xA722E0, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 81 EC D0 00 00 00") &&
        hf->code_matches(game + 0xA71200, "48 83 EC 08 8B 41 0C 3B 05 ?? ?? ?? ?? 0F 84 CE 00 00 00 3B 05") &&
        hf->code_matches(game + 0xA710C0, "48 83 EC 08 8B 41 0C 3B 05 ?? ?? ?? ?? 75 07 32 C0 48 83 C4 08 C3 3B 05") &&
        hf->code_matches(game + 0xA72C50, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 50 48 8B 05 ?? ?? ?? ?? 48 33 C4") &&
        hf->code_matches(game + 0x508DB0, "48 83 EC 28 4C 8B D1 48 85 C9 75 07 33 C0 48 83 C4 28 C3 8B 41 08 3B 05"))
    {
        s_canSlide = (SlideAskFn)(game + 0xA71200);
        s_isSliding = (SlideAskFn)(game + 0xA710C0);
        s_slideEnd = (SlideEndFn)(game + 0xA72C50);
        s_avatarData = (AvatarDataFn)(game + 0x508DB0);
        s_slideStart = (SlideFn)(game + 0xA722E0);
    }
    else Log("Wolf's Path: the game's slide is not the reviewed code: she is moved along her line");
    ReadoutInstall();
    Log("ready: silence %s, a running special %s; her swords on %s (%s, her left one %s); Wolf Spirit on %s",
        o_request ? "stops calls for reinforcements" : "leaves calls for reinforcements", g_interrupt ? "is interrupted" : "runs out (the interrupt is not the reviewed code)",
        s_keys[0].label, g_swordEntity && WieldReady() ? "ready" : "off", g_unitsReady ? "ready" : "off: an engine function is missing", s_keys[1].label);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();   /* the options screen's changes, in a mission or not */
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    g_frames++;
    g_frame = dt > g_frame ? fminf(dt, 0.1f) : g_frame + (dt - g_frame) * 0.02f;   /* up at once, down slowly */
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission || !game) return;
    CoopFrame();
    if (!kb_kit_on) return;   /* (standing by: another kit is picked) */
    MyItems();
    SessionFrame(0);
    if (!NetOk(g_avatarNet)) NetFromPlayers();
    if (Wolf() && g_now >= g_wolfUntil) { atomic_store(&g_wolfOn, 0); Log("Wolf Spirit: over; its charge starts again"); }
    if ((s_slashShot || s_slashCrescent) && g_shotType) ShotPackage();   /* the bolt's look, kept in while she plays */
    static int prev[3], armed[3];
    static double downAt[3];
    int focused = Focused();
    int mods = focused ? ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? KM_SHIFT : 0) | ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? KM_CTRL : 0) |
                         ((GetAsyncKeyState(VK_MENU) & 0x8000) ? KM_ALT : 0) : 0;
    for (int i = 0; i < 3; i++)
    {
        int own = s_keys[i].vk == VK_SHIFT ? KM_SHIFT : s_keys[i].vk == VK_CONTROL ? KM_CTRL : s_keys[i].vk == VK_MENU ? KM_ALT : 0;
        int down = focused && (GetAsyncKeyState(s_keys[i].vk) & 0x8000) != 0 && (mods & ~own) == s_keys[i].mods;
        static unsigned long long fired[3];
        int press = 0;
        if (own)
        {
            /* a modifier alone (Ctrl): on its release, unless a combo of it went off meanwhile */
            if (down && !prev[i]) { armed[i] = 1; downAt[i] = g_now; }
            if (!down && prev[i] && armed[i] && g_now - downAt[i] < 0.6) press = 1;
            if (!down) armed[i] = 0;
        }
        else if (down && !prev[i])
        {
            press = 1;
            for (int j = 0; j < 3; j++) armed[j] = 0;
        }
        if (atomic_fetch_and(&g_bindPress, ~(1 << i)) & (1 << i)) press = 1;   /* (the game's own binding, from her HUD) */
        if (press && GetTickCount64() - fired[i] > 300 && g_alive && atomic_load(&g_avatar) && (fired[i] = GetTickCount64(), 1))
        {
            if (i == 0) ZPress();
            else if (i == 1) WolfSpirit();
            else PathPress();
        }
        prev[i] = down;
    }
    SwordFrame();
    LeftFrame();
    CardFrame();
    FxFrame();
    if (Asks() || g_selfDrawn.shown > 0 || g_selfDrawn.hid) DrawnFrame(&g_selfDrawn, atomic_load(&g_avatar), Asks() && g_cosmetic && SwordsHeld(), s_leftTurn, s_leftMove);
    PathFrame();
    ShroudFrame();
    SwingFrame();
    HitsFrame();
    SilenceFrame();
    Exhaustion();
    static unsigned refusedTold;
    unsigned refused = atomic_load(&g_callsRefused);
    if (refused != refusedTold) { refusedTold = refused; if (refused && refused <= 30) Log("silence: a silenced enemy's call for reinforcements came to nothing (%u this mission)", refused); }
}

/* ---- settings read and set by name (the options screen) ----------------------------------------------------------- */
static const KbOption kOptions[] = {
    {"slash_reach", &s_slashReach, NULL}, {"slash_angle", &s_slashAngle, NULL}, {"slash_share", &s_slashShare, NULL}, {"slash_targets", NULL, &s_slashTargets},
    {"slash_delay", &s_slashDelay, NULL}, {"slash_damage", &s_slashDamage, NULL}, {"s3_radius", &s_s3Radius, NULL}, {"s3_ap", &s_s3Ap, NULL}, {"dash_sound", NULL, &s_dashSound}, {"dash_volume", &s_dashVolume, NULL}, {"parry_sound", NULL, &s_parrySound}, {"parry_volume", &s_parryVolume, NULL}, {"slash_base", &s_slashBase, NULL}, {"slash_ap", &s_slashAp, NULL}, {"slash_shot", NULL, &s_slashShot}, {"silence_mark", NULL, &s_silenceMark}, {"mark_size", &s_markSize, NULL}, {"spark_size", &s_sparkSize, NULL}, {"slash_crescent", NULL, &s_slashCrescent}, {"crescent_size", &s_crescentSize, NULL}, {"crescent_speed", &s_crescentSpeed, NULL}, {"crescent_tilt", &s_crescentTilt, NULL}, {"crescent_lean", &s_crescentLean, NULL}, {"shot_ends", NULL, &s_shotEnds}, {"shot_speed", &s_shotSpeed, NULL},
    {"left_sword", NULL, &s_leftSword}, {"left_turn_x", &s_leftTurn[0], NULL}, {"left_turn_y", &s_leftTurn[1], NULL}, {"left_turn_z", &s_leftTurn[2], NULL},
    {"left_x", &s_leftMove[0], NULL}, {"left_y", &s_leftMove[1], NULL}, {"left_z", &s_leftMove[2], NULL},
    {"silence_seconds", &s_silenceSeconds, NULL}, {"silence_calls", NULL, &s_silenceCalls},
    {"s1_hits", NULL, &s_s1Hits}, {"s1_mult", &s_s1Mult, NULL}, {"s1_resist", &s_s1Resist, NULL},
    {"s2_hits", NULL, &s_s2Hits}, {"s2_seconds", &s_s2Seconds, NULL}, {"s2_mult", &s_s2Mult, NULL}, {"s2_targets", NULL, &s_s2Targets}, {"s2_ap", &s_s2Ap, NULL},
    {"s3_speed", &s_s3Speed, NULL}, {"s3_time", &s_s3Time, NULL}, {"s3_damage", &s_s3Damage, NULL}, {"s3_cooldown", &s_s3Cooldown, NULL}, {"s3_width", &s_s3Width, NULL},
    {"dash_teleport", NULL, &s_dashTeleport}, {"s3_distance", &s_s3Distance, NULL}, {"dash_before", &s_dashBefore, NULL}, {"dash_after", &s_dashAfter, NULL}, {"game_fit", NULL, &s_gameFit}, {"dash_hold", NULL, &s_dashHold}, {"dash_aim", NULL, &s_dashAim}, {"parry_clip", NULL, &s_parryClip},
    {"dash_pose", NULL, &s_dashPose}, {"dash_game_slide", NULL, &s_dashGameSlide}, {"dash_slash", NULL, &s_dashSlash}, {"dash_slash_turn", NULL, &s_dashSlashTurn}, {"dash_slash_body", NULL, &s_dashSlashBody}, {"dash_slash_base", NULL, &s_dashSlashBase}, {"dash_slash_legs", NULL, &s_dashSlashLegs}, {"dash_slash_frames", NULL, &s_dashSlashFrames}, {"dash_slash_linger", &s_dashSlashLinger, NULL}, {"dash_pose_frame", NULL, &s_dashPoseFrame}, {"dash_pose_after", &s_dashPoseAfter, NULL}, {"dash_pose_hold", &s_dashPoseHold, NULL},
    {"dash_pose_linger", &s_dashPoseLinger, NULL},
    {"shroud", NULL, &s_shroud}, {"parry_window", &s_parryWindow, NULL}, {"parry_invuln", &s_parryInvuln, NULL}, {"parry_stun", &s_parryStun, NULL},
    {"trail_seconds", &s_trailSeconds, NULL}, {"trail_every", &s_trailEvery, NULL}, {"cloud_seconds", &s_cloudSeconds, NULL}, {"cloud_radius", &s_cloudRadius, NULL},
    {"smoke_stealth", &s_smokeStealth, NULL}, {"forget_every", &s_forgetEvery, NULL}, {"forget_range", &s_forgetRange, NULL},
    {"coop", NULL, &s_coop},
    {"hp_mult", &s_hpMult, NULL}, {"stamina_mult", &s_staminaMult, NULL},
};
/* ---- for the HUD (read by the Lappland HUD addon through LuaJIT's ffi; layout version 1, the same struct in
 * lappland_hud.lua) ------------------------------------------------------------------------------------------------- */
typedef struct LapplandHud
{
    uint32_t version, in_mission;
    float cd[3], cd_max[3];     /* what is left and the whole: Sundial and Wolf Spirit in hits to go, Wolf's Path in seconds */
    uint32_t on[3];             /* Sundial is on; Wolf Spirit runs; a step of Wolf's Path is under way */
    float wolf_left, wolf_max;  /* Wolf Spirit: seconds left, its whole time */
    uint32_t swords;            /* her swords are in hand */
    uint32_t keys[3];
    char key_label[3][24];
} LapplandHud;
static LapplandHud g_hud = {1};
HF_MOD_EXPORT LapplandHud* lappland_hud_state(void)
{
    atomic_store(&g_hudMs, GetTickCount64());
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    g_hud.on[0] = (uint32_t)atomic_load(&g_sundialOn);
    g_hud.cd[0] = g_hud.on[0] ? 0 : (float)(s_s1Hits > g_s1Charge ? s_s1Hits - g_s1Charge : 0);
    g_hud.cd_max[0] = (float)(s_s1Hits > 0 ? s_s1Hits : 1);
    g_hud.on[1] = (uint32_t)Wolf();
    g_hud.cd[1] = g_hud.on[1] ? 0 : (float)(s_s2Hits > g_s2Charge ? s_s2Hits - g_s2Charge : 0);
    g_hud.cd_max[1] = (float)(s_s2Hits > 0 ? s_s2Hits : 1);
    g_hud.wolf_left = g_hud.on[1] ? (float)fmax(0, g_wolfUntil - g_now) : 0;
    g_hud.wolf_max = s_s2Seconds > 0 ? s_s2Seconds : 1;
    g_hud.on[2] = (uint32_t)(g_tp.phase != 0);
    g_hud.cd[2] = (float)fmax(0, g_path.readyAt - g_now);
    g_hud.cd_max[2] = s_s3Cooldown > 0 ? s_s3Cooldown : 1;
    g_hud.swords = (uint32_t)SwordsHeld();
    for (int i = 0; i < 3; i++)
    {
        g_hud.keys[i] = (uint32_t)s_keys[i].vk;
        memcpy(g_hud.key_label[i], s_keys[i].label, sizeof g_hud.key_label[i]);
    }
    return &g_hud;
}
/* in-game key bindings: the HUD registers her three keys with Mod Bindings Menu and passes each press here */
/* her silence marks for the HUD: 5 floats each (the point over the enemy, the mark's age in seconds, its size in
 * metres); how many */
HF_MOD_EXPORT int lappland_marks(unsigned version, float* out, int max)
{
    int n = 0;
    if (version != 1 || !out || !g_inMission || !s_silenceMark) return 0;
    for (int i = 0; i < MARKS && n < max; i++)
    {
        uint8_t d[24];
        float root[3];
        uint32_t e = g_mark[i].ent;
        if (!e || !(g_now < g_mark[i].until) || !Alive(e) || !Descriptor(e, d) || !UnitNode(Word(d + 12), 0, root)) continue;
        if (!(g_mark[i].top > 0)) { g_mark[i].top = UnitTop(Word(d + 12), root); if (!(g_mark[i].top > 0.3f)) g_mark[i].top = 2.0f; }
        float size = fminf(fmaxf(s_markSize, 0.2f), 5);
        out[n * 5] = root[0]; out[n * 5 + 1] = root[1]; out[n * 5 + 2] = root[2] + g_mark[i].top + 0.35f + size * 0.5f;
        out[n * 5 + 3] = (float)(g_now - g_mark[i].since); out[n * 5 + 4] = size;
        n++;
    }
    return n;
}
/* where her head is, about: the HUD takes the camera nearest it for hers */
HF_MOD_EXPORT int lappland_view(unsigned version, float* out)
{
    if (version != 1 || !out || !g_inMission || !PlayerPose(out, NULL)) return 0;
    out[2] += 1.6f;
    return 1;
}
HF_MOD_EXPORT int lappland_input(unsigned version, int skill)
{
    if (version != 1) return 0;
    if (skill >= 1 && skill <= 3) atomic_fetch_or(&g_bindPress, 1 << (skill - 1));
    return 1;
}
HF_MOD_EXPORT int lappland_key(unsigned version, int skill, int* vk, int* mods)
{
    if (version != 1 || skill < 1 || skill > 3 || !vk || !mods) return 0;
    *vk = s_keys[skill - 1].vk;
    *mods = s_keys[skill - 1].mods;
    return 1;
}
HF_MOD_EXPORT int lappland_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int lappland_option_set(const char* name, double value) { return OptionSet(name, value); }

#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
/* the options screen's SKILLS view: {setting} her value, {setting%} as a percentage */
static const KbOpSkill kSkills[] = {
    {-1, "LORD", "Each melee swing also sends a black crescent along her aim: {slash_damage} damage to each enemy it sweeps "
        "within {slash_reach} m that the swing itself did not hit. Any melee weapon will do.", NULL},
    {-1, "SPIRITUAL DESTRUCTION", "An enemy her swing or slash hits is silenced for {silence_seconds} s: no call for reinforcements, "
        "summon, leap, charge or spit. Its plain attacks stay.", NULL},
    {-1, "WOLF'S SHROUD", "With a melee weapon in hand, right-click within {parry_window} s before a hit lands: the hit does nothing and the "
        "attacker is stunned. For {trail_seconds} s after it she leaves smoke where she goes. In her smoke enemies see her {smoke_stealth}% less far "
        "and those after her lose her.", NULL},
    {0, "SUNDIAL", "Press to take her two swords in hand, in her sidearm's place; press again to put them away. Each of her melee "
        "and slash hits charges Sundial. At {s1_hits} hits it turns on by itself and stays until she dies: {s1_mult%} more melee and "
        "slash damage, and {s1_resist%} of the hits on her are cancelled.", NULL},
    {1, "WOLF SPIRIT", "Charged by {s2_hits} of her hits. Press to start {s2_seconds} s of {s2_mult%} more damage: each slash deals "
        "the swing's full damage to {s2_targets} enemies, and her hits go through armour. Its charge starts again when it ends.", NULL},
    {2, "WOLF'S PATH", "She slides {s3_speed} m/s for {s3_time} s the way she moves, through enemies, and no hit lands on her "
        "meanwhile. Every enemy on her path takes {s3_damage} damage with her bonuses and is silenced, and she attacks where it ends. "
        "{s3_cooldown} s between two.", NULL},
};
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    RosterJoin("lappland", "Lappland");
    kb_ini = "lappland.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    KB_SETTINGS(kSettings);
    KB_OPTIONS(kOptions);
    kb_damage_taken = DamageTaken;
    kb_damage_dealt = DamageDealt;
    kb_hit_before = HitBefore;
    /* her body: Arknights rules, a Helldiver's own, no T-Doll Hellbomb */
    s_hpMult = 1.0f;
    s_staminaMult = 1.0f;
    s_hellbomb = 0;
    LoadSettings();
    kb_op_skills = kSkills;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Arknights. A Lord whose swings reach out, and whose hits silence what they touch.";
    kb_op_portrait = kOpIcon;   /* (her icon until a portrait of her own) */
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "lappland", "Lappland", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, s_optionsKey);
    api->log(mod, "Lappland %s: her swings send slashes and silence; her swords on %s, Wolf Spirit on %s, Wolf's Path on %s; co-op handling %s", VERSION, s_keys[0].label,
             s_keys[1].label, s_keys[2].label, s_coop ? "on" : "off (coop 0)");
    if (s_badKey) api->log(mod, "lappland.ini: a key could not be read (bits %d: s1, s2, s3); its default stays", s_badKey);
    DashSoundInit();
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* her damage round: a copy of the Liberator's */
    HfProjectile tick = {sizeof tick};
    tick.base = 7;
    tick.name = "yui/lappland/slash";
    g_tickType = api->add_projectile(mod, &tick);
    if (!g_tickType) api->log(mod, "her damage round was refused: her unseen slashes deal no damage");
    /* her slash as a plasma shot: the Scorcher's bolt with a marked damage row of its own (ShotReady) and a blast that
     * is only a look */
    HfDamage none = {sizeof none};
    none.base = HF_DAMAGE_PLAS1_SCORCHER_IMPACT;
    none.name = "yui/lappland/shot_look_damage";
    none.scale = 0.0001f;
    uint32_t noDamage = api->add_damage ? api->add_damage(mod, &none) : 0;
    HfExplosion look = {sizeof look};
    look.base = s_slashCrescent ? HF_EXPLOSION_DUMMY : HF_EXPLOSION_PLAS1_SCORCHER_IMPACT;   /* (under the crescent: no blast to see) */
    look.name = "yui/lappland/shot_look";
    look.damage = noDamage;
    look.shockwave_radius = 0.05f;
    uint32_t lookBlast = noDamage && api->add_explosion ? api->add_explosion(mod, &look) : 0;
    HfDamage mark = {sizeof mark};
    mark.base = HF_DAMAGE_PLAS1_SCORCHER_AND_1_OTHER;
    mark.name = "yui/lappland/shot_damage";
    g_shotDamage = api->add_damage ? api->add_damage(mod, &mark) : 0;
    HfProjectile shot = {sizeof shot};
    /* Under the crescent the round is a copy of the Liberator's: a plasma bolt bursts blue where it lands whatever
     * its explosions are set to (played: still blue with both at none). */
    shot.base = s_slashCrescent ? 7 : SCORCHER_BOLT;
    shot.name = "yui/lappland/shot";
    shot.damage = g_shotDamage;
    shot.impact_explosion = shot.expiry_explosion = lookBlast;
    g_cardRes = api->resource_hash ? api->resource_hash("yui/lappland/slash_card") : 0;
    g_sparkRes = api->resource_hash ? api->resource_hash("yui/lappland/spark_card") : 0;
    g_markRes = api->resource_hash ? api->resource_hash("yui/lappland/silence_card") : 0;
    g_shotType = g_shotDamage && lookBlast ? api->add_projectile(mod, &shot) : 0;
    if (!g_shotType || api->on(mod, HF_EVENT_PROJECTILES_READY, ShotReady, NULL)) { g_shotType = 0; api->log(mod, "her slash's plasma shot was refused: her slashes stay unseen"); }
    /* her sword: an entity copy of the CQC-2 Saber with her model, not an arsenal weapon (no armory entry, in no
     * loadout). Its unit has the entity's name, so the unit's id is the entity's. */
    HfEntity sword = {sizeof sword};
    sword.base = HF_ENTITY_CQC2_SABER;
    sword.name = "yui/lappland/sword";
    sword.unit = "yui/lappland/sword";
    sword.own_all = 1;
    sword.designation = "LPD-1";
    sword.title = "Lappland's Sword";
    sword.description = "One of Lappland's two swords: a long straight blade with a crescent guard.";
    g_swordEntity = api->add_entity ? api->add_entity(mod, &sword) : 0;
    g_leftUnit = api->resource_hash ? api->resource_hash("yui/lappland/sword_left") : 0;
    api->log(mod, g_swordEntity ? "her sword is entity %016llx" : "her sword was not added: Z gives nothing", (unsigned long long)g_swordEntity);
    kb_coopOn = s_coop != 0;
    if (!KbMsgOn(LP_STATE, "state", sizeof(LpState), sizeof(LpState), StateMessage) || !KbMsgOn(LP_SLASH, "slash", sizeof(LpSlash), sizeof(LpSlash), SlashMessage) ||
        !KbMsgOn(LP_CUT, "cut", 12, sizeof(LpCut), CutMessage) || !KbMsgOn(LP_HIT, "hit", sizeof(LpHit), sizeof(LpHit), HitMessage) ||
        !KbMsgOn(LP_PUFF, "smoke cloud", sizeof(LpPuff), sizeof(LpPuff), PuffMessage) || !KbMsgOn(LP_PARRY, "parry", sizeof(LpParry), sizeof(LpParry), ParryMessage) || !KbMsgOn(LP_POSE, "dash pose", sizeof(LpPose), sizeof(LpPose), PoseMessage) || !KbMsgOn(LP_DEFLECT, "deflect", sizeof(LpDeflect), sizeof(LpDeflect), DeflectMessage) || !KbMsgOn(LP_ARC, "slash crescent", sizeof(LpArc), sizeof(LpArc), ArcMessage) || !KbMsgOn(LP_MARK, "silence mark", sizeof(LpMark), sizeof(LpMark), MarkMessage) || !KbCoopInit())
        api->log(mod, "co-op: the message or player events are unavailable: other players will not see or share her kit");
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamage, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Lappland stays off");
    return 0;
}
