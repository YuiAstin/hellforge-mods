/* Mostima (yui.mostima): Mostima's kit from Arknights as abilities on keys, for your own Helldiver (solo or host). The
 * Fallen messenger, keeper of the Black Lock and the White Key: she slows time around her. Design: docs/mostima-design.md.
 *
 * 0.1.0 (untested, 2026-11-30): the whole kit, first build.
 *   ATK Up (key_s1, default Z): z_mult more damage on her hits (1: +100%) for z_seconds s. Cooldown z_cooldown s.
 *   Lock of Shattered Time (key_s2, default X): a battery, toggled. On, a square x_size m wide in front of her (set where
 *     she stands and faces as it opens): the enemies in it are slowed by x_slow and take x_dps damage a second; the shots
 *     in it (hers, other Helldivers', the enemies') are held where they are and fly on when it closes. It drains 1 s of
 *     charge a second while on and charges 1 s a second while off, up to x_charge s.
 *   Key of Chronology (key_s3, default C): for c_seconds s, a wave every c_every s: blasts of c_explosion rippling out from
 *     her in a 180-degree fan to c_reach m (rings c_spacing m apart); an enemy a ring reaches is slowed by c_slow for
 *     c_slow_for s (the waves keep it slowed while it stays in reach). Cooldown c_cooldown s.
 *   Subjective Time Dilation (passive): enemies within p_radius m of her slowed by p_slow.
 *   Skill Aura (passive): her cooldowns run aura faster (0.5: 50%). (Her allies' kits: later.)
 *
 * 0.1.1 (0.1.0 played 2026-11-30: X held shots, its grenades flew through; C's blasts threw her about; a key that is a
 *   modifier alone (Ctrl) went off with every combo of it (Ctrl+Space); the game crashed about 12 s into a second C, cause
 *   not found): X holds thrown grenades and knives too (their physics actor pinned, their countdown and fuse held: the
 *   Shot Freeze Probe's way) and shows itself as it opens (x_effect: 1 the Hellpod's landing, 2 the Hive Lord's debris
 *   burst, as copies with no reach); C's blasts are a copy of the Frag's with a small shockwave (c_shockwave m) and
 *   rings from c_spacing m out; a modifier-alone key goes off when let go, unless a combo of it went off meanwhile; C
 *   can't be cast again while its waves run.
 *
 * 0.1.2 (0.1.1 played: grenades still not held, no look, C still knocked her down): the engine's actor table is read when
 *   first needed (at the game's load it is not filled yet: "held grenades: off"); her blasts are told to the kit base's
 *   hit hooks (g_ownMs), which zero their hits on her (knockdown, push, stagger, damage) as for the other kits' blasts;
 *   the looks keep their size (only their damage scaled to nothing, their shockwave 5 cm: shrunk, they showed nothing)
 *   and Look is on the options screen's main rows.
 *
 * 0.1.3 (0.1.2 played: grenades still flew through, no look seen): logs to find out why: each throwable in flight while
 *   X is on (where it is, whether in the square, its flags), and what spawn_explosion answered for each look.
 *
 * 0.1.4 (0.1.3 played: grenades held, the look refused: spawn_explosion answered 0, "not one HellForge's catalogue knows
 *   the packages of": the Hellpod's impact and the Hive Lord's burst are not in its catalogue): the looks are copies of
 *   stratagem impacts, whose packages HellForge knows and loads (x_effect 1 the Eagle 110mm Rocket Pods' impact, 2 the
 *   SEAF artillery shell's, 3 the Orbital 380mm HE Barrage shell's, 4 the Hellpod's), each with a copy of the Frag's
 *   damage scaled to nothing and a 5 cm shockwave; a look still waiting for its packages is set off once they are in.
 *
 * 0.1.5 (0.1.4 played: the rocket pods' look kept; Yui: Lock of Shattered Time is a 98% slow, near a stop, as S2's
 *   stun): x_slow 0.98 (up to 0.99).
 *
 * 0.1.6: a SKILLS button on the options screen (ElectroDasher's idea): her portrait and what each skill does, with the
 *   player's numbers (kitbase/kb_options.h, kb_op_skills).
 *
 * 0.1.7: her wand, first look: a new sidearm, a copy of the P-4 Senator with Yui's wand model (models/wand.glb, built by
 *   HellForge from hellforge-data.json into the Senator's archive 94b554570b12c088, drawn with two of the Senator's
 *   materials for now, the Senator's collision). It handles exactly like the Senator; its own shots come later.
 *
 * 0.1.8 (0.1.7 seen in the armory: the wand shows, with a box at its butt: the Senator's attachments drawn at joints the
 *   model does not have): the wand's own WeaponCustomization record has no default attachments, no slots to change, and
 *   no optic, magazine or muzzle units.
 *
 * 0.1.9: how she holds her wand (Yui: right before her own cast): its own Equipment record (EquipmentComponentData,
 *   docs/research/one-handed.md: +0xC0 the grip pose, +0xC4 bit 0 one-handed), with wand_grip's pose: 1 the pistols',
 *   42 the blades', 70 the one-handed SMGs'. Changed on the options screen, it is taken at her next equip of it.
 *
 * 0.2.0 (test: an animation on her as she casts; the Senator plays no body clip when it fires): her wand's shots are
 *   counted (HF_ON_STAT shots fired while she holds it) and passed to her HUD (the HUD state's wand_casts), which plays
 *   on her Helldiver, by wand_test: 1 an animation event her state machine has (the first of a melee-like list the
 *   scan found), 2 the Stim Pistol's one-handed fire clip played directly (Unit.crossfade_animation, outside her state
 *   machine: may be overridden or not show). 0 nothing.
 *
 * 0.2.1 (0.2.0: her wand was not added: "can't give it a record of its own in EquipmentComponentData (HellForge does
 *   not know that component)"): the wand owns its WeaponCustomization record as before and asks for its own copy of
 *   every component it can (own_all); the grip is written only if its Equipment record is its own (component_record
 *   finds no shared record), else she holds it as the Senator and the log says so.
 *
 * 0.2.2 (the wand's rig played 2026-12-01: black and blue, no wave): her HUD checks the wand's animation (the wand
 *   units' state machine, events and joints logged once; each cast, how far the swing joint turned in 0.6 s; after 3
 *   casts with no turn it sends "fire" to the wand itself, to tell the game not sending it from the rig not playing).
 *
 * 0.2.3 (0.2.2 played: the swing joint turns 27-60 degrees a cast, the wand does not wave): her HUD also logs each
 *   wand joint's scene graph parent and how far the tip moves against her hand each cast; the band's spin is about the
 *   wand's own axis (Z in the model file), not Y.
 *
 * 0.2.4 (Yui: no recoil, to isolate the variables): her wand has no recoil (its own WeaponData record: both recoil
 *   blocks and their multipliers at 0), so nothing but its own animation moves it on screen.
 *
 * 0.3.0: Z toggles her wand in her hands (only from Z now: her sidearm goes back after), with ATK Up each time it comes
 *   out; the wand fires the PLAS-1 Scorcher's plasma bolt (armour penetration 10) at 40 rounds a minute and
 *   never runs dry. 0.3.1: 0.3.0 did not compile
 *   (kb_wield.h and kb_world.h both define ResOf). 0.3.2 (0.3.1 played: the game crashed as she drew the wand
 *   in a mission she had another sidearm, and the bolt had no look): the wand's data is a package of the mod's own,
 *   loaded all session (the Senator's archive held it, which HellForge cannot load on request), with the Senator's three
 *   textures its material still uses; Z loads the Scorcher's package first, for the bolt's look. 0.3.3 (0.3.2 played:
 *   a normal round, and a crash a minute after quick toggles): the bolt in its rounds record (the Senator fires from
 *   that), a dropped weapon removed 0.5 s after the take, and Z waits 1.5 s after a swap. 0.3.4 (Yui: the blast is
 *   small): the bolt's blast is the plasma overcharge blast's look with the Scorcher impact's damage, twice its radii.
 *   0.3.5: the wand fires with the Scorcher's sound. 0.3.6 (Yui: the overcharge blast is not blue): the Epoch's blue
 *   plasma blast instead, its package loaded on Z with the Scorcher's. 0.3.7 logs the two blast rows whole.
 *   0.3.8 (Yui: the blast barely hurts): the 834 is on the blast, the bolt keeps the Scorcher's; both pierce at 10.
 *   0.3.11: the blast's look is the Scorcher impact at the Epoch's size. 0.3.12: the hand-point test (IK_left's idle
 *   rise) is gone; her skills' icons and her mod icon. 0.3.13: the wand is no armory weapon (an entity copy).
 *
 * 0.2.5 (0.2.4 played: the tip joint moves 0.3-0.4 m against her hand each cast, the wand on screen does not, and her
 *   arm still kicks): the wand's meshes are skinned to its joints (models/src/mostima_wand_skin.py; HellForge draws a
 *   rigid mesh where its node rests), and its fire ability (the firing motion every shot starts) is 0.
 *
 * The slow (Slow Probe 0.2.2, played 2026-11-30: a breach call slowed to a third): a slowed enemy (a share s) is held in
 * place s of every slow_pulse s (the game's own SetPosition and SetVelocity, the Warp Pack's; only this machine's walking
 * enemies), its animation plays at 1 - s (helldivers2.exe's per-unit state machine update 0x5530C0 and 0x54DAC0, hooked:
 * the frame's time scaled for its instance), and its abilities too (game.dll's AbilityManager update 0x7C8840, hooked:
 * each running ability's speed set). Its AI still decides on the game's clock. The held shots: the Shot Freeze Probe's
 * method (docs/research/shot-freeze.md): velocity and starting speed x 1e-6, gravity 0, lifetime and position written back
 * each frame, all given back on release. X's damage: a round of her own (a copy of the Liberator's, never held) spawned
 * over each enemy in the square, its hit set to the tick's damage (HellForge has no call that deals damage: Ascalon's way).
 *
 * Research credit: the hit-result layout, the hooked functions, the entity and scene-graph reads come from Helldiver
 * Survival Rework 0.3.2 by enochlophobianumerophobia (MIT) and Scope of Authority's Apex knockdown notes, whose research
 * used HD2Runtime by SkyeShade's catalogues (https://github.com/SkyeShade/HD2Runtime). See THIRD_PARTY_NOTICES.md. */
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

#define VERSION "0.3.15"
#define BUILD "25480438"

#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_options.h"
#include "kitbase/kb_roster.h"
/* kb_wield.h and kb_world.h both define ResOf (the same read); kb_wield's is renamed while it is included */
#define ResOf ResOfWield
#include "kitbase/kb_wield.h"
#include "kitbase/kb_act.h"
#undef ResOf

KB_ROSTER_EXPORTS(mostima)
KB_OPTIONS_EXPORTS(mostima)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_zCd = 60, s_zMult = 1, s_zSeconds = 30;
static float s_xCharge = 7, s_xSize = 25, s_xDps = 500, s_xSlow = 0.98f, s_xEvery = 0.5f;
static int s_xHoldShots = 1;
static float s_cCd = 120, s_cSeconds = 27, s_cEvery = 1.5f, s_cReach = 30, s_cSpacing = 10, s_cSlow = 0.7f, s_cSlowFor = 1.75f, s_cRingGap = 0.12f;
static int s_cExplosion = 257;
static float s_cShock = 1.5f;
static int s_xEffect = 1;
static int s_wandGrip = 42;
static int s_wandTest = 1;    /* 0.2.0: what plays on her as she casts (0 nothing, 1 an event, 2 a clip directly) */
static uint64_t g_heldRes;
static uint64_t g_wandEntity;
static unsigned g_wandCasts;   /* her wand's grip pose (1 pistols, 42 blades, 70 one-handed SMGs) */   /* the G-6 Frag's blast (Grenade Probe: the Frag's ExplosiveComponentData +0x24) */
static float s_pRadius = 15, s_pSlow = 0.15f, s_aura = 0.5f, s_pulse = 0.1f;
static int s_optionsKey = 0x78;   /* options_key: the key that opens the options screen (120: F9; 0: none) */
static const KbSetting kSettings[] = {
    KB_F("z_cooldown", s_zCd, 0, 600), KB_F("z_mult", s_zMult, 0, 10), KB_F("z_seconds", s_zSeconds, 0, 300),
    KB_F("x_charge", s_xCharge, 1, 60), KB_F("x_size", s_xSize, 5, 60), KB_F("x_dps", s_xDps, 0, 100000), KB_F("x_slow", s_xSlow, 0, 0.99f),
    KB_F("x_every", s_xEvery, 0.1f, 5), KB_I("x_hold_shots", s_xHoldShots, 0, 1),
    KB_F("c_cooldown", s_cCd, 0, 600), KB_F("c_seconds", s_cSeconds, 1, 120), KB_F("c_every", s_cEvery, 0.3f, 10), KB_F("c_reach", s_cReach, 5, 80),
    KB_F("c_spacing", s_cSpacing, 3, 30), KB_F("c_slow", s_cSlow, 0, 0.95f), KB_F("c_slow_for", s_cSlowFor, 0, 30), KB_F("c_ring_gap", s_cRingGap, 0, 1),
    KB_I("c_explosion", s_cExplosion, 0, 100000), KB_F("c_shockwave", s_cShock, 0, 30), KB_I("x_effect", s_xEffect, 0, 4), KB_I("wand_grip", s_wandGrip, 0, 255), KB_I("wand_test", s_wandTest, 0, 2),
    KB_F("p_radius", s_pRadius, 0, 60), KB_F("p_slow", s_pSlow, 0, 0.95f), KB_F("aura", s_aura, 0, 3), KB_F("slow_pulse", s_pulse, 0.05f, 0.5f),
    KB_I("options_key", s_optionsKey, 0, 255),
};

/* The default mostima.ini: tools/inigen.py writes the file from this text (the mod never writes it) */
static __attribute__((unused)) void DefaultIni(FILE* f)
{
fprintf(f, "; Mostima %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q), or Shift, Ctrl or Alt alone. The game still sees the keys too, so pick ones it leaves alone.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; Z: her wand in hand (Z again puts it away); each time it comes out, ATK Up: z_mult more damage on her hits\n"
               "; (1: +100%%) for z_seconds s, cooldown z_cooldown s.\n"
               "z_cooldown = %g\nz_mult = %g\nz_seconds = %g\n"
               "; Lock of Shattered Time: a square x_size m wide in front of her, toggled; it drains while on and charges while off,\n"
               "; x_charge s at most. Enemies in it are slowed by x_slow (0.98: to 2%% speed) and take x_dps damage a second (dealt\n"
               "; every x_every s); with x_hold_shots 1 the shots in it are held and fly on when it closes.\n"
               "x_charge = %g\nx_size = %g\nx_dps = %g\nx_slow = %g\nx_every = %g\nx_hold_shots = %d\n"
               "; Key of Chronology: for c_seconds s, a wave every c_every s: blasts of c_explosion (257: the Frag's) in a 180-degree\n"
               "; fan in front of her, rings c_spacing m apart out to c_reach m, c_ring_gap s between rings; an enemy a ring reaches\n"
               "; is slowed by c_slow for c_slow_for s. Cooldown c_cooldown s.\n"
               "c_cooldown = %g\nc_seconds = %g\nc_every = %g\nc_reach = %g\nc_spacing = %g\nc_slow = %g\nc_slow_for = %g\nc_ring_gap = %g\nc_explosion = %d\n"
               "; c_shockwave: the blasts' shockwave in metres (a copy of c_explosion with it: 0 keeps the blast's own).\n"
               "c_shockwave = %g\n"
               "; x_effect: how the square shows as it opens, no damage and no push (0 nothing, 1 rocket pod impacts, 2 artillery shells, 3 380mm shells, 4 Hellpod landings).\n"
               "x_effect = %d\n"
               "; wand_grip: how she holds her wand, a grip pose of the game's (1 the pistols', 42 the blades', 70 the one-handed\n"
               "; SMGs'); taken the next time she takes it in hand.\n"
               "wand_grip = %d\n"
               "; wand_test (a test): what plays on her as she casts: 0 nothing, 1 a move her body has (a melee-like one),\n"
               "; 2 the Stim Pistol's one-handed fire clip played directly.\n"
               "wand_test = %d\n"
               "; Subjective Time Dilation: enemies within p_radius m of her slowed by p_slow. Skill Aura: her cooldowns run aura\n"
               "; faster (0.5: 50%%). slow_pulse: the slow's beat in seconds (a slowed enemy is held a share of each).\n"
               "p_radius = %g\np_slow = %g\naura = %g\nslow_pulse = %g\n"
               "; The options screen's key (120: F9; 0: none).\noptions_key = %d\n",
        VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label, (double)s_zCd, (double)s_zMult, (double)s_zSeconds,
        (double)s_xCharge, (double)s_xSize, (double)s_xDps, (double)s_xSlow, (double)s_xEvery, s_xHoldShots,
        (double)s_cCd, (double)s_cSeconds, (double)s_cEvery, (double)s_cReach, (double)s_cSpacing, (double)s_cSlow, (double)s_cSlowFor, (double)s_cRingGap, s_cExplosion, (double)s_cShock, s_xEffect, s_wandGrip, s_wandTest,
        (double)s_pRadius, (double)s_pSlow, (double)s_aura, (double)s_pulse, s_optionsKey);
}

/* ---- state ---------------------------------------------------------------------------------------------------- */
static double g_zLeft, g_cLeft;             /* cooldowns left (they run 1 + aura faster) */
static double g_zUntil, g_cUntil, g_cNextWave;
static int g_xOn;
static double g_xCharge = 7;                /* seconds of charge */
static float g_xAt[3], g_xFwd[2];           /* the square's centre and facing */
static unsigned g_casts[3], g_ticks, g_tickHits, g_waves, g_blasts, g_spared, g_heldShots, g_cSlowed;
static uint32_t g_tickType;                 /* her tick round (add_projectile) */

static int Me(float p[3], float fwd[2])
{
    float aim[3];
    if (!PlayerPose(p, aim)) return 0;
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (fwd) { if (h > 0.01f) { fwd[0] = aim[0] / h; fwd[1] = aim[1] / h; } else { fwd[0] = 1; fwd[1] = 0; } }
    return 1;
}
static int InSquare(const float p[3])
{
    float dx = p[0] - g_xAt[0], dy = p[1] - g_xAt[1], dz = p[2] - g_xAt[2];
    float along = dx * g_xFwd[0] + dy * g_xFwd[1], side = -dx * g_xFwd[1] + dy * g_xFwd[0], half = s_xSize / 2;
    return fabsf(along) <= half && fabsf(side) <= half && dz > -8 && dz < 25;
}

/* ---- the slow: per enemy, set every frame ---------------------------------------------------------------------- */
#define SLOWN 64
typedef struct Slowed { uint32_t entity, unit; uint64_t res; float share, pos[3]; double cUntil; int seen; } Slowed;
static Slowed g_sl[SLOWN];
static Slowed* SlowOf(uint32_t e, int add)
{
    Slowed* free_ = NULL;
    for (int i = 0; i < SLOWN; i++)
    {
        if (g_sl[i].entity == e) return &g_sl[i];
        if (!free_ && !g_sl[i].entity) free_ = &g_sl[i];
    }
    if (!add || !free_) return NULL;
    memset(free_, 0, sizeof *free_);
    free_->entity = e;
    return free_;
}

/* the hooks' view: instance (animation) and entity (abilities) with their speed, written on the game thread */
typedef uint64_t (*AsmUpdateFn)(void* machine, float dt, void* job);
typedef uint64_t (*AsmAfterFn)(void* machine, float dt);
typedef void* (*UnitPtrFn)(uint32_t id);
typedef void (*AbilityUpdateFn)(void* mgr, float dt);
static AsmUpdateFn o_asmUpdate;
static AsmAfterFn o_asmAfter;
static AbilityUpdateFn o_abilityUpdate;
static UnitPtrFn g_unitPtr;
static int g_animReady, g_abilityReady;
static void* _Atomic g_hAsm[SLOWN];
static _Atomic uint32_t g_hEnt[SLOWN];
static _Atomic float g_hSpeed[SLOWN];
static uint32_t g_prevEnt[SLOWN];
static _Atomic unsigned g_animSlowed, g_abilSlowed;

static float AsmSpeed(void* m)
{
    if (!m) return 1;
    for (int k = 0; k < SLOWN; k++)
        if (atomic_load_explicit(&g_hAsm[k], memory_order_relaxed) == m) return atomic_load_explicit(&g_hSpeed[k], memory_order_relaxed);
    return 1;
}
static uint64_t DAsmUpdate(void* m, float dt, void* job)
{
    float s = AsmSpeed(m);
    if (s < 1) { dt *= s; atomic_fetch_add_explicit(&g_animSlowed, 1, memory_order_relaxed); }
    return o_asmUpdate(m, dt, job);
}
static uint64_t DAsmAfter(void* m, float dt)
{
    float s = AsmSpeed(m);
    if (s < 1) dt *= s;
    return o_asmAfter(m, dt);
}
static void AbilitySpeed(uintptr_t mgr, uint32_t e, float speed)
{
    uint32_t idx, count = 0;
    uintptr_t recs = Pointer(mgr + 0x38);
    uint8_t r[0x14];
    if (!recs || !ReadAt(mgr + 0xC, &count, 4) || !Lookup(mgr + 0x18, e, 1u << 20, &idx) || idx >= count) return;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, r, sizeof r) || !r[0x10] || !AddressOk(rec + 0xC, 4) || *(float*)(r + 0xC) == speed) return;
    *(volatile float*)(rec + 0xC) = speed;
    if (speed < 1) atomic_fetch_add_explicit(&g_abilSlowed, 1, memory_order_relaxed);
}
static void DAbilityUpdate(void* mgr, float dt)
{
    uint32_t now[SLOWN];
    float sp[SLOWN];
    for (int k = 0; k < SLOWN; k++) { now[k] = atomic_load_explicit(&g_hEnt[k], memory_order_relaxed); sp[k] = atomic_load_explicit(&g_hSpeed[k], memory_order_relaxed); }
    for (int k = 0; k < SLOWN; k++)
    {
        uint32_t was = g_prevEnt[k];
        int still = 0;
        for (int j = 0; j < SLOWN && was && !still; j++) still = now[j] == was;
        if (was && !still) AbilitySpeed((uintptr_t)mgr, was, 1.0f);
    }
    for (int k = 0; k < SLOWN; k++) { if (now[k]) AbilitySpeed((uintptr_t)mgr, now[k], sp[k]); g_prevEnt[k] = now[k]; }
    o_abilityUpdate(mgr, dt);
}
static void SlowInstall(void)
{
    if (hf->code_matches(exe + 0x5530C0, "48 8b c4 4c 89 40 18 55 41 54 48 8d a8 28 ff ff ff 48 81 ec c8 01 00 00") &&
        hf->code_matches(exe + 0x54DAC0, "48 8b c4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8d a8 b8 f7 ff ff") &&
        hf->code_matches(exe + 0x5545A7, "0f 28 ce 48 8b 0c f1 e8 ?? ?? ?? ?? 48 8b 4f 18 0f 28 ce 48 8b 0c f1 e8") &&
        hf->code_matches(exe + 0x9D8C0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b 35 ?? ?? ?? ?? 8b d9 48 8d 8e d0 00 00 00 ff 15") &&
        !hf->hook(self, exe + 0x5530C0, (void*)DAsmUpdate, (void**)&o_asmUpdate) && !hf->hook(self, exe + 0x54DAC0, (void*)DAsmAfter, (void**)&o_asmAfter))
    {
        g_unitPtr = (UnitPtrFn)(exe + 0x9D8C0);
        g_animReady = 1;
    }
    if (hf->code_matches(game + 0x7C8840, "40 55 41 55 48 8d ac 24 48 ff ff ff 48 81 ec b8 01 00 00") &&
        hf->code_matches(game + 0x7C8921, "49 8b 7d 38 8b c8 49 8b 45 30 48 69 d9 e0 00 00 00 4c 8b 3c c8 80 7c 3b 10 00") &&
        hf->code_matches(game + 0x7C894C, "f3 0f 10 74 3b 08 41 0f 28 c3 f3 0f 59 44 3b 0c f3 0f 58 c6 f3 0f 11 44 3b 08") &&
        !hf->hook(self, game + 0x7C8840, (void*)DAbilityUpdate, (void**)&o_abilityUpdate))
        g_abilityReady = 1;
    Log("the slow: place %s, animation %s, abilities %s", g_setPosition ? "ready" : "off", g_animReady ? "ready" : "off (not the reviewed code)",
        g_abilityReady ? "ready" : "off (not the reviewed code)");
}

/* every frame: each enemy's share of slow (the most of X's square, C's waves, her passive), then the place, the hooks */
static unsigned g_pins;
static void SlowFrame(void)
{
    float me[3];
    int haveMe = Me(me, NULL);
    for (int i = 0; i < SLOWN; i++) g_sl[i].seen = 0;
    /* the candidates: every enemy known near enough to matter */
    float reach = fmaxf(fmaxf(s_pRadius, s_cReach + 10), g_xOn ? s_xSize + 10 : 0);
    for (int k = 0; k < FOES && haveMe; k++)
    {
        uint32_t e = g_foe[k];
        uint8_t d[24];
        float p[3];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[k] || !UnitNode(Word(d + 12), 0, p) || Dist2(p, me) > reach * reach) continue;
        Slowed* s = SlowOf(e, 0);
        float share = 0;
        if (s_pSlow > 0 && Dist2(p, me) <= s_pRadius * s_pRadius) share = s_pSlow;
        if (g_xOn && InSquare(p)) share = fmaxf(share, s_xSlow);
        if (s && s->cUntil > g_now) share = fmaxf(share, s_cSlow);
        if (share <= 0) continue;
        if (!s && !(s = SlowOf(e, 1))) continue;
        if (!s->seen && s->share <= 0) memcpy(s->pos, p, 12);
        s->unit = Word(d + 12);
        s->res = g_foeRes[k];
        s->share = share;
        s->seen = 1;
    }
    /* the place, held share of each beat; the hooks' list */
    static const float zero[3] = {0, 0, 0};
    int idle = g_setPosition && g_setVelocity && QueryIdle();
    double beat = fmod(g_now, (double)s_pulse);
    for (int i = 0; i < SLOWN; i++)
    {
        Slowed* s = &g_sl[i];
        void* m = NULL;
        uint32_t ent = 0;
        float speed = 1;
        if (s->entity && !s->seen)
        {
            /* not slowed this frame: forgotten, unless a wave's slow on it still runs (kept for when it is back in reach) */
            if (s->cUntil <= g_now || !Alive(s->entity)) memset(s, 0, sizeof *s);
            else s->share = 0;
        }
        if (s->entity && s->seen && s->share > 0)
        {
            uint8_t d[24];
            float p[3];
            speed = 1 - s->share;
            ent = s->entity;
            if (g_animReady && s->unit)
            {
                uintptr_t u = (uintptr_t)g_unitPtr(s->unit);
                if (AddressOk(u, 0x180)) m = (void*)Pointer(u + 0x178);
            }
            if (idle && Descriptor(s->entity, d) && (Word(d + 20) & 1) && UnitNode(Word(d + 12), 0, p) && Walks(s->entity))
            {
                if (beat < s->share * s_pulse)
                {
                    g_setVelocity(NULL, s->entity, zero);
                    if (Dist2(p, s->pos) > 0.02f * 0.02f) { g_setPosition(NULL, s->entity, s->pos); g_pins++; }
                }
                else memcpy(s->pos, p, 12);
            }
        }
        atomic_store_explicit(&g_hSpeed[i], speed, memory_order_relaxed);
        atomic_store_explicit(&g_hAsm[i], m, memory_order_relaxed);
        atomic_store_explicit(&g_hEnt[i], g_abilityReady ? ent : 0, memory_order_relaxed);
    }
}
static int SlowedCount(void) { int n = 0; for (int i = 0; i < SLOWN; i++) n += g_sl[i].entity && g_sl[i].seen && g_sl[i].share > 0; return n; }

/* ---- X: the held shots (the shot pool, docs/research/shot-freeze.md) ------------------------------------------- */
#define SLOTS 2048
#define FLAGS 0x203C
#define FLIGHT 0x3040
#define TYPES 0xE5040
#define SCALE 1e-6f
typedef struct Flight { float pos[3], vel[3], carry, gravity, f20, f24, drag, start, flown, life; } Flight;
_Static_assert(sizeof(Flight) == 0x38, "flight head");
#define HELD 256
typedef struct Shot { int slot; uint32_t type; Flight saved; } Shot;
static Shot g_shot[HELD];
static int g_nshot;
static void PutShot(uintptr_t pool, int slot, size_t off, const void* v, size_t n) { hf->write(pool + FLIGHT + 0x70u * slot + off, v, n); }
static uintptr_t ShotPool(void)
{
    uintptr_t p = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    return p && ReadAt(p + 0x28, &running, 1) && running == 1 ? p : 0;
}
static int ShotLive(uintptr_t pool, int slot, uint32_t* type)
{
    uint16_t f = 0;
    return ReadAt(pool + FLAGS + 2u * slot, &f, 2) && (f & 2) && !(f & 1) && ReadAt(pool + TYPES + 4u * slot, type, 4);
}
static void ShotsFrame(void)
{
    uintptr_t pool = ShotPool();
    if (!pool) { g_nshot = 0; return; }
    /* hold what is held */
    for (int i = 0; i < g_nshot; i++)
    {
        Shot* h = &g_shot[i];
        uint32_t type;
        if (!ShotLive(pool, h->slot, &type) || type != h->type) { g_shot[i--] = g_shot[--g_nshot]; continue; }
        float v[3] = {h->saved.vel[0] * SCALE, h->saved.vel[1] * SCALE, h->saved.vel[2] * SCALE};
        PutShot(pool, h->slot, 0x00, h->saved.pos, 12);
        PutShot(pool, h->slot, 0x0C, v, 12);
        PutShot(pool, h->slot, 0x34, &h->saved.life, 4);
    }
    if (!g_xOn || !s_xHoldShots) return;
    /* and take the new ones in the square */
    static uint16_t flags[SLOTS];
    if (!ReadAt(pool + FLAGS, flags, sizeof flags)) return;
    for (int s = 0; s < SLOTS && g_nshot < HELD; s++)
    {
        if (!(flags[s] & 2) || (flags[s] & 1)) continue;
        int held = 0;
        for (int i = 0; i < g_nshot && !held; i++) held = g_shot[i].slot == s;
        uint32_t type, rides = 1;
        Flight f;
        if (held || !ShotLive(pool, s, &type) || type == g_tickType || !ReadAt(pool + FLIGHT + 0x70u * s + 0x50, &rides, 4) || rides ||
            !ReadAt(pool + FLIGHT + 0x70u * s, &f, sizeof f) || !InSquare(f.pos))
            continue;
        Shot* h = &g_shot[g_nshot++];
        h->slot = s; h->type = type; h->saved = f;
        float v[3] = {f.vel[0] * SCALE, f.vel[1] * SCALE, f.vel[2] * SCALE}, g = 0, start = f.start * SCALE;
        PutShot(pool, s, 0x0C, v, 12);
        PutShot(pool, s, 0x1C, &g, 4);
        PutShot(pool, s, 0x2C, &start, 4);
        g_heldShots++;
    }
}
static void ShotsRelease(void)
{
    uintptr_t pool = ShotPool();
    int n = 0;
    for (int i = 0; pool && i < g_nshot; i++)
    {
        Shot* h = &g_shot[i];
        uint32_t type;
        if (!ShotLive(pool, h->slot, &type) || type != h->type) continue;
        PutShot(pool, h->slot, 0x0C, h->saved.vel, 12);
        PutShot(pool, h->slot, 0x1C, &h->saved.gravity, 4);
        PutShot(pool, h->slot, 0x2C, &h->saved.start, 4);
        PutShot(pool, h->slot, 0x34, &h->saved.life, 4);
        n++;
    }
    if (g_nshot) Log("Lock of Shattered Time: %d held shots fly on", n);
    g_nshot = 0;
}

/* a blast of hers, for the kit base's hit hooks (another thread): its hits on her are zeroed (kb_hits.h OwnBlast) */
static void KbOwn(const float at[3])
{
    unsigned k = g_ownNext++ % KB_OWN_SLOTS;
    memcpy(g_ownPos[k], at, 12);
    atomic_store(&g_ownEmp[k], 0);
    atomic_store(&g_ownMs[k], GetTickCount64());
}

/* ---- X: thrown grenades and knives held (Throwables [game+0x33264C0], the engine's actor table [game+0x3326338], the
 * explosives' countdowns [game+0x3326728]: docs/research/shot-freeze.md) ---------------------------------------------- */
typedef void* (*ActorGetPos)(uint32_t actor, float* out);
typedef void (*ActorSetPos)(uint32_t actor, const float* pos);
typedef void (*ActorSetVel)(uint32_t actor, const float* linear, const float* angular);
typedef void (*ActorGetVel)(uint32_t actor, float* linear, float* angular);
static ActorGetPos a_getPos;
static ActorSetPos a_setPos;
static ActorSetVel a_setVel;
static ActorGetVel a_getVel;
static int g_thrOk, g_fuseOk;
static size_t g_exeSize;
#define LOOKS 5
static uint32_t g_waveType, g_effect[LOOKS];   /* C's blast copy; X's looks (copies with no reach) */
typedef struct Thrown { uint32_t entity, actor; float pos[3], lin[3], ang[3], timer, t4, t8, fuse; int fused; } Thrown;
#define THROWN 32
static Thrown g_thr[THROWN];
static int g_nthr;
static unsigned g_heldThrown;
static int ActorApi(size_t exeSize)
{
    uintptr_t t = Pointer(game + 0x3326338), f[4];
    static const int slot[4] = {0x50, 0x60, 0xA0, 0xA8};
    if (!t) return 0;
    for (int i = 0; i < 4; i++) if (!ReadAt(t + slot[i], &f[i], 8) || f[i] <= exe + 0x1000 || f[i] >= exe + exeSize) return 0;
    a_getPos = (ActorGetPos)f[0]; a_setPos = (ActorSetPos)f[1]; a_setVel = (ActorSetVel)f[2]; a_getVel = (ActorGetVel)f[3];
    return 1;
}
static void ThrownInstall(size_t exeSize)
{
    g_thrOk = hf->code_matches(game + 0x6C3B90, "4c 8b 5b 60") && hf->code_matches(game + 0x6C3B97, "48 8b 43 48") &&
              hf->code_matches(game + 0x6C3C77, "ff 90 a8 00 00 00") && hf->code_matches(game + 0x6C4803, "ff 50 60") &&
              hf->code_matches(game + 0x6C4819, "ff 90 a0 00 00 00") && hf->code_matches(game + 0x5A0C7E, "ff 50 50") &&
              hf->code_matches(game + 0x6C3BD5, "47 38 24 1e") && hf->code_matches(game + 0x6C40F5, "f3 41 0f 5c c3 f3 41 0f 11 45 04");
    g_fuseOk = hf->code_matches(game + 0x573612, "48 8d 9f 90 59 eb 00") && hf->code_matches(game + 0x8CB03F, "48 8b 47 50") &&
               hf->code_matches(game + 0x8CB047, "4c 8b 6f 60") && hf->code_matches(game + 0x8CB0B0, "43 80 7c 2c 0c 00") &&
               hf->code_matches(game + 0x8CB0C0, "f3 43 0f 10 4c 2c 10") && hf->code_matches(game + 0x8CB2BB, "f3 43 0f 10 44 2c 04");
    g_exeSize = exeSize;
    Log("held grenades: %s, their fuses: %s", g_thrOk ? "ready (the actor table read when first needed)" : "off (not the reviewed code)", g_fuseOk ? "ready" : "off (not the reviewed code)");
}
static Thrown* FindThrown(uint32_t e) { for (int i = 0; i < g_nthr; i++) if (g_thr[i].entity == e) return &g_thr[i]; return NULL; }
/* every frame while X is on: new throwables in flight in the square are taken; the taken are pinned, their countdowns held */
static void ThrownFrame(void)
{
    uintptr_t m = Pointer(game + 0x33264C0), heads, inst, flags, h;
    uint32_t n = 0;
    static const float zero[3] = {0, 0, 0};
    if (g_thrOk && !a_setVel)
    {
        static double nextTry;
        if (g_now < nextTry) return;
        nextTry = g_now + 1;
        if (!ActorApi(g_exeSize)) { static int told; if (!told++) Log("held grenades: the engine's actor table is not readable yet"); return; }
        Log("held grenades: the engine's actor table read");
    }
    if (!g_thrOk || !a_setVel || !m || !(heads = Pointer(m + 0x48)) || !(inst = Pointer(m + 0x50)) || !(flags = Pointer(m + 0x60)) || !ReadAt(m + 0x20, &n, 4) || n > 4096) return;
    for (int i = 0; i < g_nthr; i++) g_thr[i].fused |= 2;   /* (cleared when seen below) */
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t e, actor;
        uint8_t fl[2];
        if (!(h = Pointer(heads + 8u * i)) || !ReadAt(h + 8, &e, 4) || !ReadAt(inst + 0x78u * i, &actor, 4) || actor == UINT32_MAX) continue;
        Thrown* t = FindThrown(e);
        if (!t)
        {
            float p[3];
            static uint32_t told[16];
            static unsigned toldN;
            if (!g_xOn || g_nthr >= THROWN || !ReadAt(flags + 0x2Cu * i, fl, 2)) continue;
            a_getPos(actor, p);
            int known = 0;
            for (unsigned k = 0; k < 16 && !known; k++) known = told[k] == e;
            if (!known && toldN < 400)
            {
                told[toldN++ % 16] = e;
                float dx = p[0] - g_xAt[0], dy = p[1] - g_xAt[1];
                Log("throwable %u (actor %u) at %.1f %.1f %.1f: %.1f m along, %.1f m aside, %.1f m up from the square's centre; flags %u %u; %s", e, actor,
                    p[0], p[1], p[2], dx * g_xFwd[0] + dy * g_xFwd[1], -dx * g_xFwd[1] + dy * g_xFwd[0], p[2] - g_xAt[2], fl[0], fl[1], InSquare(p) ? "in the square" : "outside");
            }
            /* ThrowableUpdate (0x6C3BD5) moves only one whose two flag bytes are both set: out of the hand and flying */
            if (!fl[0] || !fl[1]) continue;
            if (!InSquare(p)) continue;
            Log("throwable %u held", e);
            t = &g_thr[g_nthr++];
            memset(t, 0, sizeof *t);
            t->entity = e;
            memcpy(t->pos, p, 12);
            a_getVel(actor, t->lin, t->ang);
            ReadAt(inst + 0x78u * i + 4, &t->timer, 4);
            g_heldThrown++;
        }
        t->fused &= ~2;
        t->actor = actor;
        hf->write(inst + 0x78u * i + 4, &t->timer, 4);   /* its own countdown (0x6C40F5) */
        a_setVel(actor, zero, zero);
        a_setPos(actor, t->pos);
    }
    for (int i = 0; i < g_nthr; i++) if (g_thr[i].fused & 2) { g_thr[i--] = g_thr[--g_nthr]; }   /* gone (went off, picked up) */
    /* their fuses (an Impact's, a Frag's countdown): the Explosive records of the held ones */
    uintptr_t x = Pointer(game + 0x3326728), xh, xi;
    if (!g_fuseOk || !g_nthr || !x || !(xh = Pointer(x + 0x50)) || !(xi = Pointer(x + 0x60)) || !ReadAt(x + 0x28, &n, 4) || n > 8192) return;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t e;
        uint8_t rec[0x14];
        if (!(h = Pointer(xh + 8u * i)) || !ReadAt(h + 8, &e, 4)) continue;
        Thrown* t = FindThrown(e);
        if (!t || !ReadAt(xi + 0x40u * i, rec, sizeof rec) || rec[0]) continue;
        if (!(t->fused & 1)) { memcpy(&t->t4, rec + 4, 4); memcpy(&t->t8, rec + 8, 4); memcpy(&t->fuse, rec + 0x10, 4); t->fused |= 1; }
        hf->write(xi + 0x40u * i + 4, &t->t4, 4);
        hf->write(xi + 0x40u * i + 8, &t->t8, 4);
        hf->write(xi + 0x40u * i + 0x10, &t->fuse, 4);
    }
}
static void ThrownRelease(void)
{
    int k = 0;
    for (int i = 0; i < g_nthr; i++) if (a_setVel) { a_setVel(g_thr[i].actor, g_thr[i].lin, g_thr[i].ang); k++; }
    if (k) Log("Lock of Shattered Time: %d held grenades fly on", k);
    g_nthr = 0;
}
/* X's look as it opens: copies of a blast with no reach, at its centre and the middle of each side */
static int g_lookNext = 5;   /* the next of its five points (5: done) */
static double g_lookUntil;
static void XEffect(void)
{
    if (s_xEffect < 1 || s_xEffect >= LOOKS || !g_effect[s_xEffect] || g_lookNext >= 5) return;
    if (g_now > g_lookUntil) { g_lookNext = 5; return; }
    float h = s_xSize / 2;
    float pts[5][2] = {{0, 0}, {h, 0}, {-h, 0}, {0, h}, {0, -h}};
    for (int i = g_lookNext; i < 5; i++)
    {
        float p[3] = {g_xAt[0] + g_xFwd[0] * pts[i][0] - g_xFwd[1] * pts[i][1], g_xAt[1] + g_xFwd[1] * pts[i][0] + g_xFwd[0] * pts[i][1], g_xAt[2]};
        int r = KbBlast(g_effect[s_xEffect], p);
        if (i == 0 && r != HF_ACT_WAITING) Log("Lock of Shattered Time: its look (explosion %u): spawn_explosion answered %d", g_effect[s_xEffect], r);
        if (r == HF_ACT_WAITING) return;   /* (again next frame, its packages loading) */
        KbOwn(p);
        g_lookNext = i + 1;
    }
}

/* ---- her blasts (C), with a retry while their packages load; where and when, so they spare the Helldivers ------- */
typedef struct Blast_ { float p[3]; double at; } Blast_;
#define OWNB 64
static Blast_ g_own[OWNB];
static unsigned g_ownN;
static struct { float p[3]; double until; } g_retry[32];
static int g_retryN;
static uint32_t WaveType(void) { return g_waveType && s_cExplosion == 257 && s_cShock > 0 ? g_waveType : (uint32_t)s_cExplosion; }
static void BlastAt(const float at[3])
{
    if (s_cExplosion <= 0) return;
    int r = KbBlast(WaveType(), at);
    if (r == HF_ACT_WAITING) { if (g_retryN < 32) { memcpy(g_retry[g_retryN].p, at, 12); g_retry[g_retryN++].until = g_now + 2; } return; }
    if (r != HF_ACT_DONE && r != HF_ACT_REQUESTED && r != HF_ACT_QUEUED) return;
    Blast_* o = &g_own[g_ownN++ % OWNB];
    memcpy(o->p, at, 12);
    o->at = g_now;
    g_blasts++;
    KbOwn(at);
}
static void RetryFrame(void)
{
    for (int i = 0; i < g_retryN; i++)
    {
        int r = KbBlast(WaveType(), g_retry[i].p);
        if (r != HF_ACT_WAITING || g_now > g_retry[i].until)
        {
            if (r == HF_ACT_DONE || r == HF_ACT_REQUESTED || r == HF_ACT_QUEUED) { Blast_* o = &g_own[g_ownN++ % OWNB]; memcpy(o->p, g_retry[i].p, 12); o->at = g_now; g_blasts++; KbOwn(g_retry[i].p); }
            g_retry[i] = g_retry[--g_retryN];
            i--;
        }
    }
}
static int NearOwnBlast(const float at[3])
{
    for (int i = 0; i < OWNB; i++) if (g_own[i].at > 0 && g_now - g_own[i].at <= 1.5 && Dist2(at, g_own[i].p) <= 12.0f * 12.0f) return 1;
    return 0;
}

/* ---- C: Key of Chronology's waves ------------------------------------------------------------------------------ */
#define RINGS 16
typedef struct Wave { float at[3], fwd[2]; double start; int ring; } Wave;
static Wave g_wave[4];
static void WaveRing(Wave* w, int k)
{
    float r = s_cSpacing * (k + 1);
    if (r > s_cReach + 0.01f) return;
    /* blasts along the half circle, about c_spacing m apart */
    int n = (int)ceilf(3.14159265f * r / s_cSpacing) + 1;
    if (n < 2) n = 2;
    if (n > 24) n = 24;
    float base = atan2f(w->fwd[1], w->fwd[0]);
    for (int j = 0; j < n; j++)
    {
        float a = base - 1.5707963f + 3.14159265f * j / (n - 1);
        float p[3] = {w->at[0] + cosf(a) * r, w->at[1] + sinf(a) * r, w->at[2]};
        BlastAt(p);   /* (at her height: the ground under each blast is not looked for yet) */
    }
    /* the enemies this ring reaches: in the fan, between the last ring and this one */
    float lo = r - s_cSpacing;
    for (int kk = 0; kk < FOES; kk++)
    {
        uint32_t e = g_foe[kk];
        uint8_t d[24];
        float p[3];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[kk] || !UnitNode(Word(d + 12), 0, p)) continue;
        float dx = p[0] - w->at[0], dy = p[1] - w->at[1], dist = sqrtf(dx * dx + dy * dy);
        if (dist > r + 1 || dist < lo - 1 || dx * w->fwd[0] + dy * w->fwd[1] < -1) continue;
        Slowed* s = SlowOf(e, 1);
        if (!s) continue;
        if (s->cUntil <= g_now) g_cSlowed++;
        s->cUntil = g_now + s_cSlowFor;
    }
}
static void WavesFrame(void)
{
    if (g_cUntil > g_now && g_now >= g_cNextWave)
    {
        g_cNextWave = g_now + s_cEvery;
        Wave* w = NULL;
        for (int i = 0; i < 4 && !w; i++) if (g_wave[i].start <= 0) w = &g_wave[i];
        if (w && Me(w->at, w->fwd)) { w->start = g_now; w->ring = 0; g_waves++; }
    }
    for (int i = 0; i < 4; i++)
    {
        Wave* w = &g_wave[i];
        if (w->start <= 0) continue;
        while (w->ring < RINGS && g_now >= w->start + w->ring * s_cRingGap)
        {
            if (s_cSpacing * (w->ring + 1) > s_cReach + 0.01f) { w->ring = RINGS; break; }
            WaveRing(w, w->ring);
            w->ring++;
        }
        if (w->ring >= RINGS) w->start = 0;
    }
}

/* ---- X: its damage, a round of hers over each enemy in the square every x_every s -------------------------------- */
#define TICKS 64
static struct { uint32_t e; int left; double until; } g_tick[TICKS];
static void TickFrame(void)
{
    static double next;
    if (!g_xOn || s_xDps <= 0 || !g_tickType || g_now < next) return;
    next = g_now + s_xEvery;
    for (int i = 0; i < SLOWN; i++)
    {
        Slowed* s = &g_sl[i];
        uint8_t d[24];
        float p[3];
        if (!s->entity || !s->seen || !Descriptor(s->entity, d) || !UnitNode(Word(d + 12), 0, p) || !InSquare(p)) continue;
        float q[3] = {p[0], p[1], p[2] + 1}, off[3];
        if (BodyOffset(Word(d + 12), p, off)) { q[0] = p[0] + off[0]; q[1] = p[1] + off[1]; q[2] = p[2] + off[2]; }
        float from[3] = {q[0], q[1], q[2] + 1.5f}, dir[3] = {0, 0, -1};
        int slot = -1;
        for (int j = 0; j < TICKS; j++) if (g_tick[j].e == s->entity) { slot = j; break; }
        for (int j = 0; j < TICKS && slot < 0; j++) if (!g_tick[j].e || g_tick[j].until < g_now) slot = j;
        if (slot < 0) continue;
        if (g_tick[slot].e != s->entity) { g_tick[slot].e = s->entity; g_tick[slot].left = 0; }
        g_tick[slot].left++;
        g_tick[slot].until = g_now + 2;
        int r = KbShot(g_tickType, from, dir);
        if (r == HF_ACT_WAITING || (r != HF_ACT_DONE && r != HF_ACT_REQUESTED && r != HF_ACT_QUEUED)) { g_tick[slot].left--; continue; }
        g_ticks++;
    }
}

/* ---- the skills ------------------------------------------------------------------------------------------------- */
static void AtkUp(void)
{
    if (g_zLeft > 0) { Log("ATK Up: %.0f s of cooldown left", g_zLeft); return; }
    g_zUntil = g_now + s_zSeconds;
    g_zLeft = s_zCd;
    g_casts[0]++;
    Log("ATK Up: +%.0f%% for %.0f s", (double)(s_zMult * 100), (double)s_zSeconds);
}
/* Z: her wand in her hands (in the secondary slot, her own sidearm put back after), with ATK Up each time it comes
 * out. The swap is kitbase wield's (W's King of Hearts, Hina's fresh gun): the wand spawned at her feet with its
 * package loaded, 0.75 s for its spawn, the inventory's take into the slot (it drops what the slot held, removed after)
 * and her switch request. Back: a new sidearm of her own kind the same way, or, without one, the wand dropped. */
#define SCORCHER_PACKAGE UINT64_C(0xC51F160470B34AE3)   /* packages/generated/loadout/plasma_rifle */
#define EPOCH_PACKAGE UINT64_C(0xA7B23B55209766AE)      /* packages/generated/loadout/plasma_blaster (the PLAS-45 Epoch) */
#define UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
enum { W_IDLE, W_PACKAGE, W_SPAWNED, W_HELD, W_BACKPACKAGE, W_BACKSPAWNED };
static int g_w;
static uint32_t g_wand, g_wOld, g_wNew, g_wSel;
static uint64_t g_wOldRes, g_wPkg;
static double g_wAt;
/* a weapon the take dropped is removed 0.5 s later, as W's King of Hearts lets go before it removes (0.3.2 removed it
 * in the take's frame and the game crashed a minute after quick toggles) */
static struct { uint32_t e; uint64_t res; double at; } g_wGone[4];
static void WandRemoveNow(uint32_t e, uint64_t res)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    if (e && ResOf(e) == res && remove && em) remove(em, e);
}
static void WandRemove(uint32_t e, uint64_t res)
{
    for (int i = 0; i < 4; i++)
        if (!g_wGone[i].e) { g_wGone[i].e = e; g_wGone[i].res = res; g_wGone[i].at = g_now + 0.5; return; }
    WandRemoveNow(e, res);
}
static void WandGoneFrame(void)
{
    for (int i = 0; i < 4; i++)
        if (g_wGone[i].e && g_now >= g_wGone[i].at) { WandRemoveNow(g_wGone[i].e, g_wGone[i].res); g_wGone[i].e = 0; }
}
static double g_wSwapAt;
static void WandAbort(const char* why)
{
    if (g_w == W_IDLE) return;
    Log("her wand: stopped (%s)", why);
    if (g_inMission && g_wand) WandRemoveNow(g_wand, g_wandEntity);
    g_wand = g_wNew = 0;
    g_w = W_IDLE;
}
static void WandOut(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[8] = {0};
    uintptr_t rec;
    if (!g_wandEntity || !WieldReady()) { Log("her wand: the swap is off (no wand, or the game's code is not the reviewed one)"); return; }
    if (!(rec = InventoryRecord(me)) || !ReadAt(rec, slots, sizeof slots)) { Log("her wand: her inventory was not found"); return; }
    g_wSel = slots[7] >= 1 && slots[7] <= 3 ? slots[7] : 1;
    g_wOld = slots[1];
    g_wOldRes = ResOf(g_wOld);
    g_wPkg = SCORCHER_PACKAGE;   /* its bolt's look (the wand itself is in the mod's own package, loaded all session) */
    g_w = W_PACKAGE;
    g_wAt = g_now + 8;
    Log("her wand: out (her selection %u, her sidearm %u, %016llx)", g_wSel, g_wOld, (unsigned long long)g_wOldRes);
}
static void WandBack(void)
{
    g_wPkg = 0;
    if (g_wOldRes && !LoadoutPackage(g_wOldRes, &g_wPkg)) g_wPkg = 0;
    g_w = W_BACKPACKAGE;
    g_wAt = g_now + 8;
    Log("her wand: back (her sidearm %016llx)", (unsigned long long)g_wOldRes);
}
static void ZPress(void)
{
    if (g_now < g_wSwapAt + 1.5) return;   /* a swap a moment ago: let it settle */
    if (g_w == W_IDLE) { AtkUp(); WandOut(); }
    else if (g_w == W_HELD) WandBack();
}
static void WandFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    WandGoneFrame();
    if (g_w == W_IDLE) return;
    if (!g_alive || !InventoryRecord(me)) { WandAbort("she is down or gone"); return; }
    switch (g_w)
    {
    case W_PACKAGE:
    case W_BACKPACKAGE:
    {
        int st = g_wPkg ? hf->load_package(self, g_wPkg) : HF_PACKAGE_RESIDENT;
        /* the Epoch's package: its blast's look (asked each time; once in, it answers at once) */
        int st2 = g_w == W_PACKAGE ? hf->load_package(self, EPOCH_PACKAGE) : HF_PACKAGE_RESIDENT;
        if (st == HF_PACKAGE_LOADING || st2 == HF_PACKAGE_LOADING) { if (g_now > g_wAt) WandAbort("a package did not load"); break; }
        if (g_w == W_PACKAGE)
        {
            /* 0.3.1 crashed the game drawing a wand whose model was not loaded (the Senator's archive held it) */
            HfFn_CanGetResource can = hf_fn_CanGetResource(self);
            if (!can && exe && hf->code_matches(exe + 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00"))
                can = (HfFn_CanGetResource)(exe + 0x321930);
            if (can && !(can(UNIT_TYPE, g_wandEntity) & 1)) { WandAbort("its model is not loaded"); break; }
            if (!(g_wand = SpawnNear(g_wandEntity, "her wand"))) { WandAbort("no wand came"); break; }
            g_w = W_SPAWNED;
        }
        else if (g_wOldRes)
        {
            if (!(g_wNew = SpawnNear(g_wOldRes, "a sidearm of her own kind"))) { g_wOldRes = 0; break; }
            g_w = W_BACKSPAWNED;
        }
        else
        {
            WieldDrop(me, g_wand, 0x4);
            WandRemove(g_wand, g_wandEntity);
            g_wand = 0;
            WieldAsk(g_wSel == 2 ? 1 : g_wSel, "her own weapon back in hand");
            g_w = W_IDLE;
            Log("her wand: put away (she had no sidearm)");
            break;
        }
        g_wAt = g_now + 0.75;   /* its spawn has to finish before it is taken */
        break;
    }
    case W_SPAWNED:
        if (g_now < g_wAt) break;
        if (ResOf(g_wand) != g_wandEntity) { WandAbort("the wand does not read as one"); break; }
        WieldTake(me, g_wand, KB_SLOT_SECONDARY);   /* drops her sidearm */
        if (g_wOld) WandRemove(g_wOld, g_wOldRes);
        WieldAsk(KB_SLOT_SECONDARY, "her wand in hand");
        FillUp(g_wand);
        g_w = W_HELD;
        g_wSwapAt = g_now;
        Log("her wand: in her hands (%u), %d rounds", g_wand, MagRounds(g_wand));
        break;
    case W_HELD:
    {
        static double next;
        if (ResOf(g_wand) != g_wandEntity) { WandAbort("the wand is gone"); break; }
        if (g_now < next) break;
        next = g_now + 0.1;
        int have = MagRounds(g_wand), cap = MagCapacity(g_wand);   /* unlimited: the magazine kept full */
        if (have >= 0 && cap > have) MagAdd(g_wand, cap - have);
        break;
    }
    case W_BACKSPAWNED:
        if (g_now < g_wAt) break;
        if (ResOf(g_wNew) != g_wOldRes) { Log("her wand: her new sidearm does not read as one: the wand stays"); g_w = W_HELD; break; }
        WieldTake(me, g_wNew, KB_SLOT_SECONDARY);   /* drops the wand */
        WandRemove(g_wand, g_wandEntity);
        FillUp(g_wNew);
        WieldAsk(g_wSel, "her own weapon back in hand");
        Log("her wand: put away, her sidearm %u back", g_wNew);
        g_wSwapAt = g_now;
        g_wand = g_wNew = 0;
        g_w = W_IDLE;
        break;
    default: g_w = W_IDLE;
    }
}

static void XOpen(void)
{
    if (!Me(g_xAt, g_xFwd)) return;
    g_xAt[0] += g_xFwd[0] * s_xSize / 2;
    g_xAt[1] += g_xFwd[1] * s_xSize / 2;
    g_xOn = 1;
    g_casts[1]++;
    g_lookNext = 0;
    g_lookUntil = g_now + 3;
    XEffect();
    Log("Lock of Shattered Time: on (%.1f s of charge), %.0f m square at %.1f %.1f", g_xCharge, (double)s_xSize, g_xAt[0], g_xAt[1]);
}
static void XClose(const char* why)
{
    if (!g_xOn) return;
    g_xOn = 0;
    ShotsRelease();
    ThrownRelease();
    Log("Lock of Shattered Time: off (%s), %.1f s of charge left", why, g_xCharge);
}
static void LockOfShatteredTime(void)
{
    if (g_xOn) { XClose("her key"); return; }
    if (g_xCharge < 0.5) { Log("Lock of Shattered Time: only %.1f s of charge", g_xCharge); return; }
    XOpen();
}
static void KeyOfChronology(void)
{
    if (g_cUntil > g_now) { Log("Key of Chronology: its waves still run (%.0f s)", g_cUntil - g_now); return; }
    if (g_cLeft > 0) { Log("Key of Chronology: %.0f s of cooldown left", g_cLeft); return; }
    g_cUntil = g_now + s_cSeconds;
    g_cNextWave = g_now;
    g_cLeft = s_cCd;
    g_casts[2]++;
    Log("Key of Chronology: %.0f s of waves, one every %.1f s", (double)s_cSeconds, (double)s_cEvery);
}

/* ---- events ------------------------------------------------------------------------------------------------------ */
/* every hit, first: her blasts spare the Helldivers (any of them: the Frag's blast is no friend of anyone's) */
static void DamageSeen(HfDamagePreEvent* e, HfDamageEvent* d)
{
    if (d->kind == 0 || d->amount == 0) return;
    uint8_t t[24];
    if (!(d->target == atomic_load(&g_avatar) || (Descriptor(d->target, t) && (Quad(t) == AVATAR || FriendRes(Quad(t)))))) return;
    if (NearOwnBlast(d->position)) { e->cancel = 1; g_spared++; }
}
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me) { (void)e; (void)d; (void)me; }
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (e->cancel || d->amount <= 0 || d->target == me) return;
    /* X's tick: her round on an enemy it was spawned over (projectile hits of hers) */
    if (d->kind == 0 && MineHit(d))
        for (int j = 0; j < TICKS; j++)
            if (g_tick[j].e == d->target && g_tick[j].left > 0 && g_tick[j].until >= g_now)
            {
                g_tick[j].left--;
                d->amount = (int32_t)fmax(1, s_xDps * s_xEvery);
                g_tickHits++;
                return;   /* (ATK Up does not raise the square's damage) */
            }
    int mine = IsShot(d) || (MineHit(d) && d->kind != 0);
    if (!mine) return;
    NoteTarget(d);
    if (g_zUntil > g_now && s_zMult > 0) ScaleDamage(d, 1 + s_zMult);
}

static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    DropFoe(k->victim);
    Slowed* s = SlowOf(k->victim, 0);
    if (s) s->seen = 0;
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
    g_heldRes = ((const HfWeaponEvent*)info)->resource;
    OnWeapon(mod, info, user);
}
static void OnStat(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStatEvent* st = (const HfStatEvent*)info;
    if (st->stat == HF_STAT_SHOTS && st->added > 0 && g_wandEntity && g_heldRes == g_wandEntity) g_wandCasts += (unsigned)st->added;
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
    }
    else { g_alive = 0; XClose("she is down"); WandAbort("she is down"); }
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
    if (g_casts[0] || g_casts[1] || g_casts[2])
    {
        Log("%s: ATK Up %u; Lock of Shattered Time %u (%u shots and %u grenades held, %u damage rounds, %u landed); Key of Chronology %u (%u waves, %u blasts, %u enemies slowed)",
            why, g_casts[0], g_casts[1], g_heldShots, g_heldThrown, g_ticks, g_tickHits, g_casts[2], g_waves, g_blasts, g_cSlowed);
        Log("%s: %u hits of her blasts on Helldivers cancelled; %u place pins; the animation slowed %u times, abilities %u", why, g_spared, g_pins,
            atomic_exchange(&g_animSlowed, 0), atomic_exchange(&g_abilSlowed, 0));
    }
    XClose(why);
    WandAbort(why);
    memset(g_wGone, 0, sizeof g_wGone);   /* a new mission's entities are not the last one's */
    g_wSwapAt = 0;
    g_nshot = 0;
    memset(g_casts, 0, sizeof g_casts);
    g_nthr = 0;
    g_heldThrown = 0;
    g_heldShots = g_ticks = g_tickHits = g_waves = g_blasts = g_cSlowed = g_spared = g_pins = 0;
    g_zLeft = g_cLeft = g_zUntil = g_cUntil = g_cNextWave = 0;
    g_xCharge = s_xCharge;
    memset(g_wave, 0, sizeof g_wave);
    memset(g_sl, 0, sizeof g_sl);
    memset(g_tick, 0, sizeof g_tick);
    memset(g_own, 0, sizeof g_own);
    g_retryN = 0;
    for (int i = 0; i < SLOWN; i++) { atomic_store(&g_hAsm[i], NULL); atomic_store(&g_hEnt[i], 0); atomic_store(&g_hSpeed[i], 1.0f); }
    /* the Frag's package (its blast plays its sound and look only once that is in) */
    if (start && s_cExplosion == 257 && !hf->load_package(self, UINT64_C(0x7580E5AE368440AE))) Log("the Frag's package could not be loaded ahead: Key of Chronology's blasts may be silent at first");
    g_lastTarget = 0;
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
    SlowInstall();
    ThrownInstall(exeSize);
    WieldPins();
    Log("ready: her wand and ATK Up on %s, Lock of Shattered Time on %s, Key of Chronology on %s", s_keys[0].label, s_keys[1].label, s_keys[2].label);
}

/* ---- for the HUD (read by the Mostima HUD addon through LuaJIT's ffi; layout version 1, the same struct in mostima_hud.lua) */
typedef struct MostimaHud
{
    uint32_t version, in_mission;
    float cd[3], cd_max[3];            /* seconds left, full: ATK Up, X's charge to full, Key of Chronology */
    uint32_t z_on, x_on, c_on;
    float z_in, x_charge, x_max, c_in;
    uint32_t slowed, held;
    uint32_t keys[3];
    char key_label[3][24];
    uint32_t wand_casts, wand_held, wand_test;   /* 0.2.0 (appended) */
} MostimaHud;
static MostimaHud g_hud = {1};
HF_MOD_EXPORT MostimaHud* mostima_hud_state(void)
{
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    g_hud.cd[0] = (float)fmax(0, g_zLeft);
    g_hud.cd_max[0] = s_zCd > 0 ? s_zCd : 1;
    g_hud.cd[1] = g_xOn ? 0 : (float)fmax(0, s_xCharge - g_xCharge);
    g_hud.cd_max[1] = s_xCharge;
    g_hud.cd[2] = (float)fmax(0, g_cLeft);
    g_hud.cd_max[2] = s_cCd > 0 ? s_cCd : 1;
    g_hud.z_on = g_zUntil > g_now;
    g_hud.z_in = (float)fmax(0, g_zUntil - g_now);
    g_hud.x_on = (uint32_t)g_xOn;
    g_hud.x_charge = (float)g_xCharge;
    g_hud.x_max = s_xCharge;
    g_hud.c_on = g_cUntil > g_now;
    g_hud.c_in = (float)fmax(0, g_cUntil - g_now);
    g_hud.slowed = (uint32_t)SlowedCount();
    g_hud.held = (uint32_t)g_nshot;
    g_hud.wand_casts = g_wandCasts;
    g_hud.wand_held = g_wandEntity && g_heldRes == g_wandEntity;
    g_hud.wand_test = (uint32_t)s_wandTest;
    for (int i = 0; i < 3; i++)
    {
        g_hud.keys[i] = (uint32_t)s_keys[i].vk;
        memcpy(g_hud.key_label[i], s_keys[i].label, sizeof g_hud.key_label[i]);
    }
    return &g_hud;
}

/* ---- in-game key bindings: the HUD registers her three skills with Mod Bindings Menu and passes each press here ------ */
static atomic_int g_bindPress;
HF_MOD_EXPORT int mostima_input(unsigned version, int skill)
{
    if (version != 1) return 0;
    if (skill >= 1 && skill <= 3) atomic_fetch_or(&g_bindPress, 1 << (skill - 1));
    return 1;
}
HF_MOD_EXPORT int mostima_key(unsigned version, int skill, int* vk, int* mods)
{
    if (version != 1 || skill < 1 || skill > 3 || !vk || !mods) return 0;
    *vk = s_keys[skill - 1].vk;
    *mods = s_keys[skill - 1].mods;
    return 1;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();   /* the options screen's changes, in a mission or not */
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission || !game || !kb_kit_on) return;   /* (standing by: another kit is picked) */
    MyItems();
    if (!NetOk(g_avatarNet)) NetFromPlayers();
    /* her cooldowns, faster by the Skill Aura; X's battery */
    double rate = 1 + s_aura;
    g_zLeft = fmax(0, g_zLeft - dt * rate);
    g_cLeft = fmax(0, g_cLeft - dt * rate);
    if (g_xOn) { g_xCharge -= dt; if (g_xCharge <= 0) { g_xCharge = 0; XClose("its charge ran out"); } }
    else g_xCharge = fmin(s_xCharge, g_xCharge + dt);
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
            /* a modifier alone (Ctrl): on its release, unless a combo of it went off meanwhile (Ctrl+Space was both) */
            if (down && !prev[i]) { armed[i] = 1; downAt[i] = g_now; }
            if (!down && prev[i] && armed[i] && g_now - downAt[i] < 0.6) press = 1;
            if (!down) armed[i] = 0;
        }
        else if (down && !prev[i])
        {
            press = 1;
            for (int j = 0; j < 3; j++) armed[j] = 0;   /* a combo went off: the modifier alone stands down */
        }
        if (press && GetTickCount64() - fired[i] > 300 && g_alive && atomic_load(&g_avatar) && (fired[i] = GetTickCount64(), 1))
        {
            if (i == 0) ZPress();
            else if (i == 1) LockOfShatteredTime();
            else KeyOfChronology();
        }
        prev[i] = down;
    }
    RetryFrame();
    WandFrame();
    WavesFrame();
    SlowFrame();
    TickFrame();
    ShotsFrame();
    if (g_xOn || g_nthr) ThrownFrame();
    if (g_lookNext < 5) XEffect();
}

/* ---- settings read and set by name (the options screen, the Mod Options Menu) ------------------------------------- */
static const KbOption kOptions[] = {
    {"z_cooldown", &s_zCd, NULL}, {"z_mult", &s_zMult, NULL}, {"z_seconds", &s_zSeconds, NULL},
    {"x_charge", &s_xCharge, NULL}, {"x_size", &s_xSize, NULL}, {"x_dps", &s_xDps, NULL}, {"x_slow", &s_xSlow, NULL}, {"x_every", &s_xEvery, NULL},
    {"x_hold_shots", NULL, &s_xHoldShots},
    {"c_cooldown", &s_cCd, NULL}, {"c_seconds", &s_cSeconds, NULL}, {"c_every", &s_cEvery, NULL}, {"c_reach", &s_cReach, NULL}, {"c_spacing", &s_cSpacing, NULL},
    {"c_slow", &s_cSlow, NULL}, {"c_slow_for", &s_cSlowFor, NULL}, {"c_ring_gap", &s_cRingGap, NULL},
    {"c_shockwave", &s_cShock, NULL}, {"x_effect", NULL, &s_xEffect}, {"wand_grip", NULL, &s_wandGrip}, {"wand_test", NULL, &s_wandTest},
    {"p_radius", &s_pRadius, NULL}, {"p_slow", &s_pSlow, NULL}, {"aura", &s_aura, NULL}, {"slow_pulse", &s_pulse, NULL},
};
static void WandGrip(void);
static void OptionAfter(const char* name, int changed)
{
    if (changed && name && !strcmp(name, "wand_grip") && g_wandEntity) WandGrip();
    if (g_xCharge > s_xCharge) g_xCharge = s_xCharge;
}
HF_MOD_EXPORT int mostima_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int mostima_option_set(const char* name, double value) { return OptionSet(name, value); }

/* her wand's own WeaponCustomization record: no attachments at all (its model has none of their joints) */
/* its grip: its own Equipment record's pose (+0xC0) and one-handed bit (+0xC4 bit 0) */
static void WandGrip(void)
{
    uint32_t stride = 0, was = 0, flags = 0;
    uintptr_t r = g_wandEntity ? hf->component_record("EquipmentComponentData", g_wandEntity, &stride) : 0;
    if (!r || stride < 0xC8) { Log("her wand: no Equipment record of its own (shared with the Senator, or not found): she holds it as the Senator"); return; }
    ReadAt(r + 0xC0, &was, 4);
    ReadAt(r + 0xC4, &flags, 4);
    *(volatile uint32_t*)(r + 0xC0) = (uint32_t)s_wandGrip;
    *(volatile uint32_t*)(r + 0xC4) = flags | 1;
    Log("her wand: grip pose %d (the Senator's: %u), one-handed (flags %08X)", s_wandGrip, was, flags | 1);
}
#define SCORCHER_BOLT 142u   /* the PLAS-1 Scorcher's projectile (shared with an AA turret's) */
#define WAND_DAMAGE 834
#define WAND_AP 10u
#define WAND_RPM 40.0f       /* a bolt every 1.5 s */
static uint32_t g_boltDamage, g_boltType, g_blast, g_blastRef, g_blastDamage;
#define WAND_BLAST 2.0f      /* the blast's radii against the Scorcher impact's */
/* The blast's look (row +0x38, a particles resource): the Scorcher impact's own effect at the Epoch blast's size and
 * spread (a copy in hellforge-data.json; its 0x28 channel is the size, 0x30 the speed), so it reads like the Epoch's
 * without the Epoch's own effect. */
#define WAND_BLAST_FX UINT64_C(0xDA42577A1EA9ECC5)   /* yui/mostima/wand_blast_epoch_spread */
static void BoltReady(HfMod* mod, HfEvent event, void* user)
{
    /* the bolt keeps the Scorcher's direct damage; its blast deals WAND_DAMAGE (0.3.7 had it on the bolt, and the blast
     * barely hurt: Yui); both pierce at WAND_AP */
    HfDamageInfo* d = g_boltDamage && hf->damage_row ? (HfDamageInfo*)hf->damage_row(g_boltDamage) : NULL;
    if (d)
    {
        for (int i = 0; i < 4; i++) d->armor_penetration[i] = WAND_AP;
        Log("her wand: its bolt deals %d (durable %d), armour penetration %u", d->standard_damage, d->durable_damage, WAND_AP);
    }
    else Log("her wand: its bolt's damage row was not found: it deals the Scorcher's damage");
    HfDamageInfo* bd = g_blastDamage && hf->damage_row ? (HfDamageInfo*)hf->damage_row(g_blastDamage) : NULL;
    if (bd)
    {
        int standard = bd->standard_damage;
        /* durable damage kept in the Scorcher impact's proportion to standard */
        bd->durable_damage = standard > 0 ? (int32_t)((int64_t)WAND_DAMAGE * bd->durable_damage / standard) : WAND_DAMAGE;
        bd->standard_damage = WAND_DAMAGE;
        for (int i = 0; i < 4; i++) bd->armor_penetration[i] = WAND_AP;
        Log("her wand: its blast deals %d (durable %d), armour penetration %u", bd->standard_damage, bd->durable_damage, WAND_AP);
    }
    else Log("her wand: its blast's damage row was not found: it deals the Scorcher impact's damage");
    HfExplosionSettings* b = g_blast && hf->explosion_row ? (HfExplosionSettings*)hf->explosion_row(g_blast) : NULL;
    HfExplosionSettings* r = g_blastRef && hf->explosion_row ? (HfExplosionSettings*)hf->explosion_row(g_blastRef) : NULL;
    if (b && r)
    {
        b->inner_radius = r->inner_radius * WAND_BLAST;
        b->outer_radius = r->outer_radius * WAND_BLAST;
        b->shockwave_radius = r->shockwave_radius * WAND_BLAST;
        Log("her wand: its blast %.1f / %.1f m (shockwave %.1f m), %.0fx the Scorcher's", (double)b->inner_radius, (double)b->outer_radius,
            (double)b->shockwave_radius, (double)WAND_BLAST);
    }
    else Log("her wand: its blast's rows were not found: the Epoch's blast at its own size");
    /* the rows whole, to find where a row names its look (a particles resource) for a recoloured copy of our own */
    for (int k = 0; k < 2; k++)
    {
        const uint8_t* row = (const uint8_t*)(k ? r : b);
        if (!row) continue;
        char hex[2 * 152 + 1];
        for (int i = 0; i < 152; i++) snprintf(hex + 2 * i, 3, "%02x", row[i]);
        Log("her wand: %s row: %s", k ? "the Scorcher impact's" : "the blast's (the Epoch's)", hex);
    }
    if (b)
    {
        uint64_t fx = WAND_BLAST_FX;
        memcpy((uint8_t*)b + 0x38, &fx, 8);
        Log("her wand: its blast looks like the Scorcher's at the Epoch blast's size and spread");
    }
}
static void WandReady(HfMod* mod, HfEvent event, void* user)
{
    WandGrip();
    {
        uint32_t st = 0;
        HfProjectileWeapon* pw = (HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", g_wandEntity, &st);
        if (pw && st >= sizeof *pw)
        {
            for (int i = 0; i < 3; i++) pw->fire_rate[i] = WAND_RPM;
            pw->infinite_ammo = 1;
            if (g_boltType) pw->projectile = g_boltType;
            /* the Scorcher's firing sounds: the members HellForge's sound_from copies (MIDI flag and timing, loop,
             * single shot, fire modes, silenced events and flag); its banks load with the Scorcher's package on Z */
            uint32_t ss = 0;
            const uint8_t* sc = (const uint8_t*)hf->component_record("ProjectileWeaponComponentData", HF_ENTITY_PLAS1_SCORCHER, &ss);
            if (sc && ss == st)
            {
                static const uint16_t blocks[4][2] = {{237, 1}, {240, 44}, {528, 12}, {556, 1}};
                for (int k = 0; k < 4; k++) memcpy((uint8_t*)pw + blocks[k][0], sc + blocks[k][0], blocks[k][1]);
                Log("her wand: the Scorcher's firing sounds");
            }
            else Log("her wand: the Scorcher's ProjectileWeapon record was not found: the Senator's sounds");
            Log("her wand: %.0f rounds a minute, never runs dry", (double)WAND_RPM);
        }
        else Log("her wand: its ProjectileWeapon record is not its own: it fires at the Senator's rate");
        /* the Senator fires what its rounds record names (+0x40), not its ProjectileWeapon's: a revolver's "rounds"
         * mechanism (mappings/references.json) */
        HfWeaponRounds* wr = g_boltType ? (HfWeaponRounds*)hf->component_record("WeaponRoundsComponentData", g_wandEntity, &st) : NULL;
        if (wr && st >= sizeof *wr)
        {
            wr->primary_projectile = wr->alternate_projectile = g_boltType;
            Log("her wand: its rounds fire the plasma bolt (projectile %u)", g_boltType);
        }
        else Log("her wand: its WeaponRounds record is not its own: it fires the Senator's round");
    }
    uint32_t stride = 0;
    uintptr_t r = hf->component_record("WeaponCustomizationComponentData", g_wandEntity, &stride);
    if (!r || stride < sizeof(HfWeaponCustomization)) { Log("her wand: its WeaponCustomization record was not found: the Senator's attachments stay"); return; }
    HfWeaponCustomization* c = (HfWeaponCustomization*)r;
    memset(c->defaults, 0, sizeof c->defaults);
    memset(c->slots, 0, sizeof c->slots);
    c->optics_unit = c->magazine_unit = c->magazine_secondary_unit = c->muzzle_unit = c->underbarrel_entity = 0;
    Log("her wand: no attachments");
}
#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
/* the options screen's SKILLS view: {setting} her value, {setting%} as a percentage */
static const KbOpSkill kSkills[] = {
    {0, "FALLEN MESSENGER'S WAND", "Press to take her wand in hand, press again to put it away. The wand fires a plasma bolt every "
        "1.5 s that bursts for 834 damage, piercing any armour, and never runs dry. Each time it comes out, ATK Up: her hits deal "
        "{z_mult%} more damage for {z_seconds} s (cooldown {z_cooldown} s)."},
    {1, "LOCK OF SHATTERED TIME", "Press to open a {x_size} m square in front of her, press again to close it. Enemies inside are slowed by "
        "{x_slow%} (movement, animation and abilities) and take {x_dps} damage a second. Every shot and grenade inside, "
        "yours, your allies' and the enemies', is held in the air and flies on when it closes. It runs on a battery: "
        "{x_charge} s of charge, draining while open and recharging while closed."},
    {2, "KEY OF CHRONOLOGY", "For {c_seconds} s, a wave of blasts ripples out from her every {c_every} s in a half circle in front of "
        "her, {c_reach} m out. Each enemy a wave reaches is slowed by {c_slow%} for {c_slow_for} s, so the waves keep it slowed "
        "while it stays in reach. Her own blasts never hurt or knock down the Helldivers. Cooldown {c_cooldown} s."},
    {-1, "SUBJECTIVE TIME DILATION", "Enemies within {p_radius} m of her are slowed by {p_slow%}."},
    {-1, "SKILL AURA", "Her cooldowns run {aura%} faster."},
};
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    RosterJoin("mostima", "Mostima");
    KbActInit();   /* co-op: a joiner's explosions, projectiles and statuses are asked of the host */
    kb_ini = "mostima.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    KB_SETTINGS(kSettings);
    KB_OPTIONS(kOptions);
    kb_option_after = OptionAfter;
    kb_damage_seen = DamageSeen;
    kb_damage_taken = DamageTaken;
    kb_damage_dealt = DamageDealt;
    LoadSettings();
    g_xCharge = s_xCharge;
    kb_op_skills = kSkills;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Arknights' Fallen messenger, keeper of the Black Lock and the White Key. Controls the field by slowing time.";
    kb_op_portrait = kOpIcon;   /* (her icon until a portrait of her own) */
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "mostima", "Mostima", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, s_optionsKey);
    api->log(mod, "Mostima %s: keys %s / %s / %s (her wand and ATK Up, Lock of Shattered Time, Key of Chronology)", VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label);
    if (s_badKey) api->log(mod, "mostima.ini: a key could not be read (bits %d: s1, s2, s3); its default stays", s_badKey);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* C's blast: the Frag's with a small shockwave (it threw her about); X's looks: copies with no reach */
    HfExplosion wave = {sizeof wave};
    wave.base = 257;
    wave.name = "yui/mostima/wave";
    wave.shockwave_radius = s_cShock > 0 ? s_cShock : 0;
    if (s_cShock > 0) g_waveType = api->add_explosion(mod, &wave);
    /* X's looks: stratagem impacts (their packages in HellForge's catalogue), with no damage and no push */
    static const uint32_t looks[LOOKS] = {0, HF_EXPLOSION_EAGLE_110MM_ROCKET_PODS_IMPACT, HF_EXPLOSION_SEAF_GUN_IMPACT,
                                          HF_EXPLOSION_ORBITAL_380MM_HE_BARRAGE_SHELL_IMPACT, HF_EXPLOSION_HELLPODIMPACT};
    static const char* const lookNames[LOOKS] = {NULL, "yui/mostima/look_rocket_pod", "yui/mostima/look_artillery", "yui/mostima/look_380mm", "yui/mostima/look_hellpod"};
    HfDamage none = {sizeof none};
    none.base = 335;   /* the Frag's damage (the wave's row: HellForge's log), scaled to nothing */
    none.name = "yui/mostima/look_damage";
    none.scale = 0.0001f;
    uint32_t noDamage = api->add_damage ? api->add_damage(mod, &none) : 0;
    for (int k = 1; k < LOOKS && noDamage; k++)
    {
        HfExplosion look = {sizeof look};
        look.base = looks[k];
        look.name = lookNames[k];
        look.damage = noDamage;
        look.shockwave_radius = 0.05f;
        g_effect[k] = api->add_explosion(mod, &look);
    }
    /* her wand's shot: the PLAS-1 Scorcher's plasma bolt (projectile 142) dealing a copy of its damage, set at
     * PROJECTILES_READY to WAND_DAMAGE with armour penetration WAND_AP; its impact blast stays the Scorcher's */
    HfDamage boltDamage = {sizeof boltDamage};
    boltDamage.base = HF_DAMAGE_PLAS1_SCORCHER_AND_1_OTHER;
    boltDamage.name = "yui/mostima/wand_bolt_damage";
    g_boltDamage = api->add_damage(mod, &boltDamage);
    HfProjectile bolt = {sizeof bolt};
    bolt.base = SCORCHER_BOLT;
    bolt.name = "yui/mostima/wand_bolt";
    bolt.damage = g_boltDamage;
    /* its blast: the PLAS-45 Epoch's blue plasma blast (a bigger look than the Scorcher's impact; its package loaded on
     * Z) dealing the Scorcher impact's damage, its radii WAND_BLAST x the Scorcher impact's (read from a copy of that,
     * at PROJECTILES_READY). 0.3.4's overcharge blast was not blue. */
    HfDamage blastDamage = {sizeof blastDamage};
    blastDamage.base = HF_DAMAGE_PLAS1_SCORCHER_IMPACT;
    blastDamage.name = "yui/mostima/wand_blast_damage";
    HfExplosion blast = {sizeof blast};
    blast.base = HF_EXPLOSION_PLAS45_EPOCH_IMPACT;
    blast.name = "yui/mostima/wand_blast";
    blast.damage = g_blastDamage = api->add_damage(mod, &blastDamage);
    HfExplosion scorcherBlast = {sizeof scorcherBlast};
    scorcherBlast.base = HF_EXPLOSION_PLAS1_SCORCHER_IMPACT;
    scorcherBlast.name = "yui/mostima/scorcher_blast_reference";
    g_blast = blast.damage ? api->add_explosion(mod, &blast) : 0;
    g_blastRef = g_blast ? api->add_explosion(mod, &scorcherBlast) : 0;
    bolt.impact_explosion = g_blast;
    uint32_t boltType = g_boltDamage ? api->add_projectile(mod, &bolt) : 0;
    g_boltType = boltType;
    if (!boltType || api->on(mod, HF_EVENT_PROJECTILES_READY, BoltReady, NULL)) api->log(mod, "her wand: its plasma bolt was refused: it fires the Senator's round");
    /* her wand: an entity copy of the Senator with her model, not an arsenal weapon, so it has no armory entry and is
     * in no loadout; its rounds, sounds and attachments are set in its own records at ENTITIES_READY (WandReady). The
     * name keeps the entity id the arsenal weapon had (the unit's hash). */
    HfEntity wand = {sizeof wand};
    wand.base = HF_ENTITY_P4_SENATOR;
    wand.name = "yui/mostima/wand";
    wand.unit = "yui/mostima/wand";
    wand.own_all = 1;
    wand.designation = "MST-1";
    wand.title = "Fallen Messenger's Wand";
    wand.description = "Mostima's wand, a black rod with a blue ring. It fires a heavy plasma bolt every 1.5 s and never runs dry.";
    g_wandEntity = api->add_entity ? api->add_entity(mod, &wand) : 0;
    if (g_wandEntity && api->on(mod, HF_EVENT_ENTITIES_READY, WandReady, NULL)) api->log(mod, "her wand: its attachments can't be taken off (no ENTITIES_READY)");
    api->log(mod, g_wandEntity ? "her wand is entity %016llx" : "her wand was not added", (unsigned long long)g_wandEntity);
    if (g_wandEntity && api->edit_entity)
    {
        static const HfSet noRecoil[] = {
            {HF_FIELD(WeaponData, recoil_drift_horizontal), HF_F32(0)}, {HF_FIELD(WeaponData, recoil_drift_vertical), HF_F32(0)},
            {HF_FIELD(WeaponData, recoil_climb_horizontal), HF_F32(0)}, {HF_FIELD(WeaponData, recoil_climb_vertical), HF_F32(0)},
            {HF_FIELD(WeaponData, recoil_multiplier_horizontal), HF_F32(0)}, {HF_FIELD(WeaponData, recoil_multiplier_vertical), HF_F32(0)},
            {HF_FIELD(WeaponData, fire_ability), HF_U32(0)},
            {0}};
        HfEditDef edit = {sizeof edit};
        edit.entity = g_wandEntity;
        edit.set = noRecoil;
        api->log(mod, api->edit_entity(mod, &edit) == 0 ? "her wand: no recoil (queued for when the entity data loads)" : "her wand: its recoil could not be taken off (the log above says why)");
    }
    /* X's damage round: a copy of the Liberator's (its own type, so the square never holds it) */
    HfProjectile tick = {sizeof tick};
    tick.base = 7;
    tick.name = "yui/mostima/tick";
    g_tickType = api->add_projectile(mod, &tick);
    if (!g_tickType) api->log(mod, "Lock of Shattered Time: its damage round was refused: the square slows but deals no damage");
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) &&
             api->subscribe(mod, HF_ON_STAT, OnStat, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Mostima stays off");
    return 0;
}
