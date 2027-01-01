/* Hoshino (yui.hoshino): Takanashi Hoshino's kit from Blue Archive, for your own Helldiver (solo or host).
 * Defense mode: her Iron Horus (an SH-20 copy wearing this mod's rig and bands) on her back and a one-handed weapon in
 * hand, so the game holds the shield up. Assault mode: anything else.
 * X: the Iron Horus onto her back (skipped when it is there), her one-handed weapon drawn, then her defense EX: a
 * barrier that takes every hit on her (no damage, stagger or flinch) until it has taken bubble_hits or bubble_seconds
 * pass. It shows as the FX-12 relay's bubble, then shrinks away; it shows again and bursts when it breaks.
 * Z: her magazine refilled, its rounds high explosive (hits and misses) until she reloads, and a barrier of 300 on her.
 * C: her pistol (held two-handed, so the shield stays stowed: assault), then three grenades that wait where
 * they land and go off when she shoots them, or when the enemy they stuck to dies. Passives by mode, from her game. */
#include <math.h>
#include <stdarg.h>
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

#define VERSION "0.5.80"
#define BUILD "25480438"

#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_roster.h"
#include "kitbase/kb_options.h"
/* kb_wield.h and kb_world.h both define ResOf (the same read); kb_wield's is renamed while it is included */
#define ResOf ResOfWield
#include "kitbase/kb_wield.h"
#include "kitbase/kb_act.h"
#undef ResOf
#include "kitbase/kb_offhand.h"

KB_ROSTER_EXPORTS(hoshino)
KB_OPTIONS_EXPORTS(hoshino)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_xCd = 40, s_bubbleSeconds = 15, s_bubbleRadius = 6.5f, s_bubbleShow = 0.8f, s_bubbleFade = 0.5f;
static int s_bubbleHits = 25;
/* bubble_grace: seconds after a hit counts on the barrier before another can (Destroyer's layers' grace): the hits
 * between are taken all the same */
static float s_bubbleGrace = 1;
static float s_zCd = 30, s_zShield = 300, s_zSeconds = 30, s_zDamage = 150, s_zRadius = 1.5f;
static int s_zAp = 5;
static float s_cCd = 40, s_cDamage = 300, s_cRadius = 3, s_cFuse = 30;
/* c_grace: seconds between two of her grenades going off (Yui: one shot set all three off on small enemies) */
static float s_cGrace = 0.15f;
static int s_cAp = 6;
/* passives (Blue Archive's numbers at their top level): Guard's plate, Close-Ranged Combat System, Effective Tactics;
 * Assault's Handgun Rapid Fire, Expanded Tactical Vision, Suppression Attacks */
static float s_plateEvery = 40, s_plateCut = 0.24f, s_crcs = 0.16f, s_etChance = 0.2f, s_etMore = 0.19f, s_etSeconds = 20, s_etEvery = 5;
static float s_hrfDamage = 400, s_tvRange = 25, s_tvMore = 0.21f, s_supMore = 0.14f;
static int s_plateHits = 25, s_supAp = 2, s_oneHand = 1, s_oneHandGrip = 70;
/* two_guns: Assault with her pistol in hand, her primary's model in her left hand (two_guns_fire: it fires too). It is
 * held as her right hand holds her pistol, turned about its own axes (degrees) and moved along them (m). */
static int s_twoGuns = 1;
static float s_twoTurn[3] = {0, 0, 0}, s_twoMove[3] = {0, 0, 0};
/* two_guns_arm: her left arm leaves her pistol and holds the left gun out beside her right while she aims or fires, her
 * hand turned for the left gun to be parallel to her pistol (two_guns_turn_ then turns her hand about the gun). */
static int s_twoArm = 1;
/* two_guns_fire: with the two guns out, the left gun fires too (her primary's rounds, its rate, its magazine): in
 * turns with her pistol, a click each, or both each click */
static int s_twoFire = 1;
static int s_twoFnArm = 1;   /* two_guns_fire_fn: the weapon function cross's arm that switches turns and both: 0 up, 1 down, 2 left, 3 right */
/* where the IK chain (used only when the animation step could not be hooked) puts her left hand: in, forward and up (m)
 * from her left shoulder along her aim */
static const float s_twoReach[3] = {0.05f, 0.40f, -0.10f};
static int s_pistolUnder = 0, s_pistolDrum = 0, s_pistolSight = 0, s_pistolSilencer = 0, s_swapKey = 0x42;
static int s_fpShield = 1;   /* fp_shield: 0 never hidden, 1 its window while she aims in first person, 2 all of it in first person */
static float s_stowDrop = 0.15f;
/* fp_sight_up, fp_sight_back: metres the Iron Horus's look_hole (where the first-person view looks through it) moves from
 * its window's centre */
static float s_fpSightUp = 0, s_fpSightBack = 0;
static int s_shieldTilt = 1;   /* shield_tilt: 1 the Iron Horus on the slant while she aims */
static float s_tiltDeg = 55;   /* shield_tilt_degrees: how far, top towards her right (negative: her left) */
static int s_tiltFp = 0;       /* shield_tilt_fp: 1 slants in first person too (the window then sits off her sights) */   /* stow_drop: metres lower on her back when stowed */
static float s_pistolRpm = 1100;   /* the Beretta 93R's burst rate; 0: the Defender's own */   /* swap_key: B */   /* her pistol's underbarrel (0 none .. 4) and magazine (0 her own, 1 the Liberator's drum) */
static int s_optionsKey = 0x78;   /* options_key: the key that opens the options screen (120: F9; 0: none) */
static const KbSetting kSettings[] = {
    KB_F("x_cooldown", s_xCd, 0, 600), KB_I("bubble_hits", s_bubbleHits, 1, 1000), KB_F("bubble_seconds", s_bubbleSeconds, 1, 120), KB_F("bubble_grace", s_bubbleGrace, 0, 10),
    KB_F("bubble_radius", s_bubbleRadius, 1, 10), KB_F("bubble_show", s_bubbleShow, 0, 5), KB_F("bubble_fade", s_bubbleFade, 0.05f, 5),
    KB_F("z_cooldown", s_zCd, 0, 600), KB_F("z_shield", s_zShield, 0, 100000), KB_F("z_shield_seconds", s_zSeconds, 1, 600),
    KB_F("z_damage", s_zDamage, 0, 100000), KB_F("z_radius", s_zRadius, 0.5f, 10), KB_I("z_ap", s_zAp, 0, 10),
    KB_F("c_cooldown", s_cCd, 0, 600), KB_F("c_damage", s_cDamage, 0, 100000), KB_F("c_radius", s_cRadius, 0.5f, 15), KB_F("c_fuse", s_cFuse, 1, 300), KB_F("c_grace", s_cGrace, 0, 2),
    KB_I("c_ap", s_cAp, 0, 10),
    KB_F("plate_every", s_plateEvery, 1, 600), KB_I("plate_hits", s_plateHits, 1, 1000), KB_F("plate_cut", s_plateCut, 0, 0.95f),
    KB_F("close_combat", s_crcs, 0, 3), KB_F("tactics_chance", s_etChance, 0, 1), KB_F("tactics_more", s_etMore, 0, 3),
    KB_F("tactics_seconds", s_etSeconds, 1, 120), KB_F("tactics_every", s_etEvery, 0, 60),
    KB_F("rapid_fire_damage", s_hrfDamage, 0, 100000), KB_F("vision_range", s_tvRange, 0, 200), KB_F("vision_more", s_tvMore, 0, 3),
    KB_F("suppress_more", s_supMore, 0, 3), KB_I("suppress_ap", s_supAp, 0, 10),
    KB_I("one_handed", s_oneHand, 0, 1), KB_I("one_hand_grip", s_oneHandGrip, 0, 255),
    KB_I("two_guns", s_twoGuns, 0, 1), KB_F("two_guns_turn_x", s_twoTurn[0], -180, 180), KB_F("two_guns_turn_y", s_twoTurn[1], -180, 180),
    KB_F("two_guns_turn_z", s_twoTurn[2], -180, 180), KB_F("two_guns_x", s_twoMove[0], -1, 1), KB_F("two_guns_y", s_twoMove[1], -1, 1),
    KB_F("two_guns_z", s_twoMove[2], -1, 1), KB_I("two_guns_arm", s_twoArm, 0, 1), KB_I("two_guns_fire", s_twoFire, 0, 1), KB_I("two_guns_fire_fn", s_twoFnArm, 0, 3),
    KB_I("pistol_underbarrel", s_pistolUnder, 0, 4), KB_I("pistol_drum", s_pistolDrum, 0, 1), KB_I("pistol_sight", s_pistolSight, 0, 4), KB_I("pistol_silencer", s_pistolSilencer, 0, 1), KB_F("pistol_rpm", s_pistolRpm, 0, 3000), KB_I("fp_shield", s_fpShield, 0, 2), KB_F("stow_drop", s_stowDrop, -0.5f, 0.5f), KB_F("fp_sight_up", s_fpSightUp, -0.5f, 0.5f), KB_F("fp_sight_back", s_fpSightBack, -0.5f, 0.5f), KB_I("shield_tilt", s_shieldTilt, 0, 1), KB_F("shield_tilt_degrees", s_tiltDeg, -180, 180), KB_I("shield_tilt_fp", s_tiltFp, 0, 1), KB_I("swap_key", s_swapKey, 0, 255),
    KB_I("options_key", s_optionsKey, 0, 255),
};

/* The default hoshino.ini: tools/inigen.py writes the file from this text (the mod never writes it) */
static __attribute__((unused)) void DefaultIni(FILE* f)
{
fprintf(f, "; Hoshino %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q), or Shift, Ctrl or Alt alone. The game still sees the keys too, so pick ones it leaves alone.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; X: the Iron Horus onto her back, her one-handed weapon drawn, then her barrier: it takes every hit on her\n"
               "; until it has taken bubble_hits or bubble_seconds s pass. Cooldown x_cooldown s. A hit counts at most once in\n"
               "; bubble_grace s: the hits between are taken all the same.\n"
               "x_cooldown = %g\nbubble_hits = %d\nbubble_seconds = %g\nbubble_grace = %g\n"
               "; How the barrier shows: a bubble of radius bubble_radius m round her, shown bubble_show s, then shrinking away over\n"
               "; bubble_fade s.\n"
               "bubble_radius = %g\nbubble_show = %g\nbubble_fade = %g\n"
               "; Z: her magazine refilled, and every round of it high explosive until she reloads: each lands as a blast\n"
               "; of z_damage damage, z_radius m, and her hits pierce armour z_ap. With it, a shield of z_shield damage on\n"
               "; her for z_shield_seconds s at most. Cooldown z_cooldown s. Not on sidearms.\n"
               "z_cooldown = %g\nz_shield = %g\nz_shield_seconds = %g\nz_damage = %g\nz_radius = %g\nz_ap = %d\n"
               "; C: her pistol in hand, in her support slot (held two-handed, the shield stowed; her support weapon drops), then\n"
               "; three grenades at the living enemy nearest her reticle (none there: no grenades): they stick to it and\n"
               "; goes off (c_damage damage, armour penetration c_ap, c_radius m) when she shoots it or that\n"
               "; enemy dies, or after c_fuse s, one every c_grace s at most. Cooldown c_cooldown s.\n"
               "c_cooldown = %g\nc_damage = %g\nc_radius = %g\nc_fuse = %g\nc_ap = %d\nc_grace = %g\n"
               "; Guard (the Iron Horus held up): Plate Replacement, every plate_every s a plate that cuts the damage she takes by\n"
               "; plate_cut for plate_hits hits; Close-Ranged Combat System, close_combat more damage dealt and less taken;\n"
               "; Effective Tactics, a hit has tactics_chance to mark an enemy (once every tactics_every s) for tactics_seconds s:\n"
               "; it takes tactics_more more damage from her and shows an enemy ping over it.\n"
               "plate_every = %g\nplate_hits = %d\nplate_cut = %g\nclose_combat = %g\ntactics_chance = %g\ntactics_more = %g\n"
               "tactics_seconds = %g\ntactics_every = %g\n"
               "; Assault (the shield stowed or not carried): Handgun Rapid Fire, emptying her magazine sets off a blast of\n"
               "; rapid_fire_damage on her last target (dead: the enemy nearest it); Expanded Tactical Vision, vision_more more damage beyond vision_range m;\n"
               "; Suppression Attacks, suppress_more more damage and suppress_ap more armour penetration, and C reloads her at once.\n"
               "rapid_fire_damage = %g\nvision_range = %g\nvision_more = %g\nsuppress_more = %g\nsuppress_ap = %d\n"
               "; one_handed 1: every weapon held in one hand while she is the kit acting (so the shield comes up with any of them),\n"
               "; in grip one_hand_grip (70: the one-handed SMGs'; 0: each weapon's own).\n"
               "one_handed = %d\none_hand_grip = %d\n"
               "; two_guns 1: in Assault with her pistol in hand, her primary in her left hand (two_guns_fire:\n"
               "; it fires too). It is held as her right hand holds her pistol; two_guns_turn_x, _y, _z turn it about its own axes\n"
               "; (degrees) and two_guns_x, _y, _z move it along them (m).\n"
               "two_guns = %d\ntwo_guns_turn_x = %g\ntwo_guns_turn_y = %g\ntwo_guns_turn_z = %g\ntwo_guns_x = %g\ntwo_guns_y = %g\ntwo_guns_z = %g\n"
               "; two_guns_arm 1: her left arm leaves her pistol and holds the left gun out while she aims or fires,\n"
               "; parallel to her pistol.\n"
               "two_guns_arm = %d\n"
               "; two_guns_fire 1: with the two guns out, the left gun fires too (her primary's rounds, from its magazine,\n"
               "; at its rate): the guns take turns, a click each, or fire together; two_guns_fire_fn is the arm of the weapon\n"
               "; function cross that switches (0 up, 1 down, 2 left, 3 right). Reloading, or Z, fills both.\n"
               "two_guns_fire = %d\ntwo_guns_fire_fn = %d\n"
               "; Her pistol's underbarrel: pistol_underbarrel 0 none, 1 laser sight, 2 the One-Two's grenade launcher,\n"
               "; 3 the Arbitrator's shotgun, 4 the Stoker's flamethrower (2-4 only with that weapon's warbond owned). pistol_drum 1: the\n"
               "; Liberator's drum magazine.\n"
               "; pistol_sight 0 her iron sights, 1 the pistol reflex sight, 2 the reflex sight, 3 the holographic sight,\n"
               "; 4 the 2x tube red dot. pistol_silencer 1: a silencer on her pistol's muzzle, and it fires suppressed.\n"
               "; pistol_rpm: her pistol's rounds a minute, as fast as she can pull the trigger (0: the Defender's own).\n"
               "; fp_shield: in first person, 0 the Iron Horus always shows, 1 its window hides while she aims, 2 all of it hides.\n"
               "; stow_drop: metres the Iron Horus sits lower on her back when stowed (0: the SH-20's place).\n"
               "; fp_sight_up, fp_sight_back: in first person with the Iron Horus up, her view moves this many metres up and\n"
               "; back (negative: down, forward) from behind its window.\n"
               "; shield_tilt 1: while she aims, the Iron Horus on the slant, shield_tilt_degrees (top to her right; negative: her\n"
               "; left). shield_tilt_fp 1:\n"
               "; in first person too (else upright there, for the window).\n"
               "; Both take effect when C next gives her a new pistol.\n"
               "pistol_underbarrel = %d\npistol_drum = %d\npistol_sight = %d\npistol_silencer = %d\npistol_rpm = %g\nfp_shield = %d\nstow_drop = %g\nfp_sight_up = %g\nfp_sight_back = %g\nshield_tilt = %d\nshield_tilt_degrees = %g\nshield_tilt_fp = %d\n"
               "; swap_key: the key (a Windows key code; 66: B, 0: none) that puts the Iron Horus and her pistol away and gives\n"
               "; her own support weapon and backpack back.\nswap_key = %d\n"
               "; The options screen's key (120: F9; 0: none).\noptions_key = %d\n",
        VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label, (double)s_xCd, s_bubbleHits, (double)s_bubbleSeconds, (double)s_bubbleGrace,
        (double)s_bubbleRadius, (double)s_bubbleShow, (double)s_bubbleFade, (double)s_zCd, (double)s_zShield, (double)s_zSeconds,
        (double)s_zDamage, (double)s_zRadius, s_zAp, (double)s_cCd, (double)s_cDamage, (double)s_cRadius, (double)s_cFuse, s_cAp, (double)s_cGrace,
        (double)s_plateEvery, s_plateHits, (double)s_plateCut, (double)s_crcs, (double)s_etChance, (double)s_etMore, (double)s_etSeconds,
        (double)s_etEvery, (double)s_hrfDamage, (double)s_tvRange, (double)s_tvMore, (double)s_supMore, s_supAp, s_oneHand, s_oneHandGrip,
        s_twoGuns, (double)s_twoTurn[0], (double)s_twoTurn[1], (double)s_twoTurn[2], (double)s_twoMove[0], (double)s_twoMove[1], (double)s_twoMove[2],
        s_twoArm, s_twoFire, s_twoFnArm,
        s_pistolUnder, s_pistolDrum, s_pistolSight, s_pistolSilencer, (double)s_pistolRpm, s_fpShield, (double)s_stowDrop, (double)s_fpSightUp, (double)s_fpSightBack, s_shieldTilt, (double)s_tiltDeg, s_tiltFp, s_swapKey, s_optionsKey);
}

/* ---- engine calls (the shield and bubble probes' units) ---------------------------------------------------------- */
#define UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
#define BUBBLE UINT64_C(0x3901ED0190BC7016)      /* "yui/hoshino/bubble": the FX-12 relay's bubble, radius 1 */
static const uint64_t kBand[3] = {UINT64_C(0x70A04AB496651AAD), UINT64_C(0xFEE887635E226D99), UINT64_C(0xF67626C96E76793D)};
static const uint32_t kRide[3] = {0x6D3309E2u, 0x9B115563u, 0x067204DFu};   /* shield_top, boss, shield_bot */
static const char* const kBandName[3] = {"top", "middle", "bottom"};

static HfFn_WorldSpawnUnit s_spawn;
static HfFn_MainWorld s_world;
static HfFn_UnitSetUnitVisibility s_vis;
static HfFn_UnitWorldPose s_wpose;
static HfFn_UnitSetLocalPose s_setPose;
static HfFn_CanGetResource s_can;
static HfFn_UnitNode s_node;
static HfFn_UnitHasNode s_has;
static HfFn_UnitLocalPose s_lpose;
static int s_ready;

static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}

static uint32_t UnitSpawn(uint64_t res, uint32_t at_unit, const char* what)
{
    void* world = s_world();
    const float* at = s_wpose(at_unit, 0);
    if (!world || !at) return 0;
    if (!(s_can(UNIT_TYPE, res) & 1)) { Log("%s is not loaded (this mod's package)", what); return 0; }
    uint64_t r = res, name = 0;
    float pose[16];
    memcpy(pose, at, sizeof pose);
    void* u = s_spawn(world, &r, &name, pose, 0, 0, 1, 0);
    uint32_t h = 0;
    if (!u || !ReadAt((uintptr_t)u + 8, &h, 4) || !h) { Log("%s did not spawn", what); return 0; }
    return h;
}

static uint32_t AvatarUnit(void)
{
    uint8_t d[24];
    uint32_t av = atomic_load(&g_avatar);
    return av && Descriptor(av, d) && Quad(d) == AVATAR ? Word(d + 12) : 0;
}

/* ---- her Iron Horus -------------------------------------------------------------------------------------------- */
static uint64_t g_horus;   /* the SH-20 copy: entity resource */

static uint32_t HorusOnBack(void)
{
    uint32_t me = atomic_load(&g_avatar), bp = 0;
    uintptr_t rec = InventoryRecord(me);
    return g_horus && rec && ReadAt(rec + 0x0C, &bp, 4) && bp && ResOfWield(bp) == g_horus ? bp : 0;
}

/* Held in one hand: the game's Equipment table (Destroyer's research, docs/research/one-handed.md), +0xC4 bit 0.
 * 1 yes, 0 no, -1 not found. Game build 25480438. */
/* the last kind read, and its answer: forgotten when her pistol's hold changes (a stale two-handed answer gave her
 * Assault with the Iron Horus up, played) */
static uint64_t g_oneCached;
static int OneHanded(uint64_t res)
{
    uint64_t cached = g_oneCached;
    static int answer = -1;
    if (!res || !game) return -1;
    if (res == cached) return answer;
    uintptr_t root = Pointer(game + 0x346BF98), table = root ? Pointer(root + 0xF12478 + 8u * 233u) : 0;
    if (!table) return -1;
    for (uint32_t i = 0; i < 688u; i++)
    {
        struct { uint64_t res; uint32_t record, zero; } row;
        uint32_t flags = 0;
        if (!ReadAt(table + 16u * i, &row, sizeof row)) break;
        if (row.res != res || row.record >= 1024u) continue;
        if (!ReadAt(table + 11008u + (uintptr_t)row.record * 232u + 0xC4, &flags, 4) || (flags & ~1u) != 0x00010000u) return -1;
        g_oneCached = res;
        return answer = (int)(flags & 1);
    }
    return -1;
}

/* her pistol: a weapon of hers wearing her own pistol model (the A-Time file's, in this mod's package), as its entity's
 * comment says. Without it, her own sidearm. */
static uint64_t g_heldRes, g_secRes, g_pistolRes;
static uint32_t g_heldEntity;
static atomic_uint g_held;            /* what she holds, for the hit hooks */
static int IsPistol(uint64_t res) { return res && (res == g_pistolRes || (!g_pistolRes && res == g_secRes)); }
/* her pistol one-handed with the Iron Horus up (Defense), or two-handed with it stowed (Assault): the game's backpack
 * function key switches while she holds it with the Iron Horus on her back */
static int g_pistolOne;
static int Defense(void) { return HorusOnBack() && OneHanded(g_heldRes) == 1 && (!IsPistol(g_heldRes) || g_pistolOne); }
/* her pistol in her support slot (the record's +0x08): its entity, or 0 */
static uint32_t PistolOnHer(void)
{
    uint32_t e = 0;
    uintptr_t rec = InventoryRecord(atomic_load(&g_avatar));
    return g_pistolRes && rec && ReadAt(rec + 8, &e, 4) && e && ResOfWield(e) == g_pistolRes ? e : 0;
}

static atomic_uint g_shield;   /* her Iron Horus's entity, for the hit hooks */
static atomic_uint g_zeroHer, g_zeroShield;
static atomic_int g_shieldHits;

/* ---- the bands on her Iron Horus (the shield probe's way: units placed whole every frame move; posed meshes in one
 * unit stay at rest in HellForge 0.5) ----------------------------------------------------------------------------- */
static uint32_t g_bandOf, g_rig, g_ride[3], g_band[3];
static uint32_t g_window;   /* a slot in the top band, a unit of its own riding with it: hidden while she aims in first person */
#define BAND_WINDOW UINT64_C(0xA36022541C4272CC)   /* "yui/hoshino/band_window" */
static int g_shown;

static int g_fpHide;     /* fp_shield 2: her camera in first person, the whole Iron Horus hidden */
static int g_windowOff;  /* fp_shield 1: she aims in first person, its window hidden */
static void ShowBands(int on)
{
    static int windowShown = -1;
    int w = on && !g_windowOff;
    if (g_window && w != windowShown) { s_vis(g_window, (uint8_t)w, 1); windowShown = w; }
    if (on == g_shown) return;
    for (int b = 0; b < 3; b++)
        if (g_band[b]) s_vis(g_band[b], (uint8_t)on, 1);
    g_shown = on;
}

#include "yui_fold.h"

/* how far the Iron Horus clips have folded (shield_top against boss, in degrees) to the time in Yui's fold, 0 to 1:
 * the clips ease and reach 180 degrees at 0.83 s of their 1 s */
static float FoldTime(float deg)
{
    static const float kDeg[6] = {0, 19.3f, 65.1f, 119.2f, 163.5f, 180};
    if (deg <= 0) return 0;
    for (int i = 1; i < 6; i++)
        if (deg <= kDeg[i]) return ((float)(i - 1) + (deg - kDeg[i - 1]) / (kDeg[i] - kDeg[i - 1])) / 5.0f;
    return 1;
}
static double Rel(const float a[16], const float b[16])
{
    double t = 0;
    for (int r = 0; r < 3; r++) t += a[4 * r] * b[4 * r] + a[4 * r + 1] * b[4 * r + 1] + a[4 * r + 2] * b[4 * r + 2];
    double c = (t - 1) / 2;
    return acos(c > 1 ? 1 : c < -1 ? -1 : c) * 57.29578;
}

/* shield_tilt (Yui, after her art: the Iron Horus held on the slant): while she aims with it drawn,
 * it turns about its own forward axis, top towards her right, eased in and out. Its look only: the game's hit shape
 * stays upright. First person keeps it upright (for the window) unless shield_tilt_fp. */
static float g_tiltWant, g_tilt;   /* degrees */
static int g_tiltView;             /* first person: about her line of sight, g_tiltAxis */
static float g_tiltAxis[3];
static double g_tiltAt;
static void TiltRoot(float root[16], float fold)
{
    double dt = g_now - g_tiltAt;
    g_tiltAt = g_now;
    float want = fold < 0.1f ? g_tiltWant : 0, k = dt > 0 && dt < 1 ? (float)fmin(1.0, dt * 8) : 1;
    g_tilt += (want - g_tilt) * k;
    if (fabsf(g_tilt) < 0.05f) return;
    float a = g_tilt * 0.01745329f, c = cosf(a), sn = sinf(a), x[3], z[3];
    if (g_tiltView)
    {
        /* each axis turned about her line of sight k (Rodrigues): v c + (k x v) s + k (k . v)(1 - c); the top goes to
         * her right as in third person */
        const float* k = g_tiltAxis;
        for (int r = 0; r < 3; r++)
        {
            float* v = root + 4 * r, o[3], d = k[0] * v[0] + k[1] * v[1] + k[2] * v[2];
            float cr[3] = {k[1] * v[2] - k[2] * v[1], k[2] * v[0] - k[0] * v[2], k[0] * v[1] - k[1] * v[0]};
            for (int j = 0; j < 3; j++) o[j] = v[j] * c + cr[j] * sn + k[j] * d * (1 - c);
            memcpy(v, o, sizeof o);
        }
        return;
    }
    for (int j = 0; j < 3; j++)
    {
        x[j] = c * root[j] - sn * root[8 + j];
        z[j] = c * root[8 + j] + sn * root[j];
    }
    memcpy(root, x, sizeof x);
    memcpy(root + 8, z, sizeof z);
}

/* The fold without the Iron Horus mod: the SH-20's hinges stay still, so the bands fold by themselves when the shield
 * is stowed (not held up for 0.2 s, so a brief swap does not fold it) and open when it comes up, in FOLD_SECONDS. With
 * the mod, whichever is further folded shows. */
#define FOLD_SECONDS 0.6
static int g_defense;
static float OwnFold(void)
{
    static float fold;
    static double at, since;
    static int last = 1;
    double dt = g_now - at;
    at = g_now;
    if (g_defense != last) { last = g_defense; since = g_now; }
    int stowed = !g_defense && g_now - since >= 0.2;
    float step = dt > 0 && dt < 1 ? (float)(dt / FOLD_SECONDS) : 1;
    fold = stowed ? fminf(1, fold + step) : fmaxf(0, fold - step);
    return fold;
}

static void PlaceBands(void)
{
    float m[3][16], root[16];
    const float* r0 = s_wpose(g_rig, 0);
    if (!r0) return;
    memcpy(root, r0, sizeof root);
    for (int b = 0; b < 3; b++)
    {
        const float* w = s_wpose(g_rig, (int32_t)g_ride[b]);
        if (!w) return;
        memcpy(m[b], w, sizeof m[b]);
    }
    float fold = fmaxf(FoldTime((float)Rel(m[1], m[0])), OwnFold()), f = fold * 24, w = f - floorf(f);
    /* stowed (folded) on her back it sits stow_drop m lower along its own up, eased in with the fold */
    for (int j = 0; j < 3; j++) root[12 + j] -= s_stowDrop * fold * root[8 + j];
    TiltRoot(root, fold);
    int i = (int)f;
    if (i >= 24) { i = 23; w = 1; }
    for (int b = 0; b < 3; b++)
    {
        float l[12], r[9], p[3];
        for (int k = 0; k < 12; k++) l[k] = kFold[b][i][k] * (1 - w) + kFold[b][i + 1][k] * w;
        for (int a = 0; a < 3; a++)
            for (int j = 0; j < 3; j++) r[3 * a + j] = l[3 * a] * root[j] + l[3 * a + 1] * root[4 + j] + l[3 * a + 2] * root[8 + j];
        for (int j = 0; j < 3; j++) p[j] = root[12 + j] + l[9] * root[j] + l[10] * root[4 + j] + l[11] * root[8 + j];
        float pose[16] = {r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], p[0], p[1], p[2], 1, 1, 1, 0};
        s_setPose(g_band[b], 0, pose);
        if (b == 0 && g_window) s_setPose(g_window, 0, pose);
    }
}

static void BandsFrame(void)
{
    uint32_t horus = s_ready ? HorusOnBack() : 0;
    atomic_store(&g_shield, horus);
    if (horus) KbHers(horus);
    if (!horus) { ShowBands(0); return; }
    if (horus != g_bandOf)
    {
        uint8_t d[24];
        if (!Descriptor(horus, d) || !(g_rig = Word(d + 12))) return;
        for (int b = 0; b < 3; b++) g_ride[b] = s_node(g_rig, kRide[b]);
        for (int b = 0; b < 3 && !g_band[b]; b++)
        {
            char what[32];
            snprintf(what, sizeof what, "the %s band", kBandName[b]);
            if (!(g_band[b] = UnitSpawn(kBand[b], g_rig, what))) { memset(g_band, 0, sizeof g_band); return; }
            g_shown = 1;
        }
        if (!g_window) g_window = UnitSpawn(BAND_WINDOW, g_rig, "the top band's window");
        g_bandOf = horus;
        Log("her Iron Horus %u: rig unit %08x, bands %08x %08x %08x, window %08x", horus, g_rig, g_band[0], g_band[1], g_band[2], g_window);
    }
    ShowBands(!g_fpHide);
    PlaceBands();
}

/* ---- her barrier ----------------------------------------------------------------------------------------------- */
static uint32_t g_bubble;
static atomic_int g_up;           /* read by the hit hooks on other threads */
static atomic_int g_soaked;
static atomic_ullong g_soakAt;   /* when a hit last counted on the barrier (GetTickCount64), 0 none yet */
static double g_raisedAt, g_popAt;   /* g_popAt: when it broke (its burst plays), 0 none */
static unsigned g_raises, g_broken;

static void BubblePose(uint32_t me, float radius)
{
    const float* m = s_wpose(me, 0);
    if (!m) return;
    float r = radius > 0.01f ? radius : 0.01f;
    float l[16] = {1, 0, 0, 0, 1, 0, 0, 0, 1, m[12], m[13], m[14] + 1.0f, r, r, r, 0};
    s_setPose(g_bubble, 0, l);
}

static int Raise(void)
{
    uint32_t me = AvatarUnit();
    if (!me) { Log("barrier: her Helldiver's unit was not found"); return 0; }
    if (!g_bubble && !(g_bubble = UnitSpawn(BUBBLE, me, "the barrier's bubble"))) return 0;
    atomic_store(&g_soaked, 0);
    atomic_store(&g_soakAt, 0);
    atomic_store(&g_shieldHits, 0);
    g_raisedAt = g_now;
    g_popAt = 0;
    BubblePose(me, s_bubbleRadius);
    s_vis(g_bubble, 1, 1);
    atomic_store(&g_up, 1);
    g_raises++;
    Log("barrier up: takes %d hits or %.0f s", s_bubbleHits, (double)s_bubbleSeconds);
    return 1;
}

static void Drop(int broke, const char* why)
{
    if (!atomic_exchange(&g_up, 0)) return;
    Log("barrier down (%s): %d hits taken in %.1f s (%d of them on her Iron Horus); results emptied: %u on her, %u on the shield",
        why, atomic_load(&g_soaked), g_now - g_raisedAt, atomic_load(&g_shieldHits), atomic_exchange(&g_zeroHer, 0), atomic_exchange(&g_zeroShield, 0));
    if (broke) { g_popAt = g_now; g_broken++; }
    else if (g_bubble) s_vis(g_bubble, 0, 1);
}

/* shown at full size, then shrinking away while it still holds; when it breaks, shown again growing a little and gone */
static void BubbleFrame(void)
{
    if (!g_bubble) return;
    uint32_t me = AvatarUnit();
    if (g_popAt > 0)
    {
        double t = (g_now - g_popAt) / 0.35;
        if (t >= 1 || !me) { s_vis(g_bubble, 0, 1); g_popAt = 0; return; }
        BubblePose(me, s_bubbleRadius * (float)(1 + 0.2 * t));
        return;
    }
    if (!atomic_load(&g_up)) return;
    if (!me) { Drop(0, "she is gone"); return; }
    if (atomic_load(&g_soaked) >= s_bubbleHits) { Drop(1, "broken"); s_vis(g_bubble, 1, 1); return; }
    if (g_now - g_raisedAt >= s_bubbleSeconds) { Drop(0, "its time ran out"); return; }
    double t = g_now - g_raisedAt - s_bubbleShow;
    if (t < 0) BubblePose(me, s_bubbleRadius);
    else if (t < s_bubbleFade) BubblePose(me, s_bubbleRadius * (float)(1 - t / s_bubbleFade));
    else if (t < s_bubbleFade + 0.1) s_vis(g_bubble, 0, 1);
}

/* Every hit on her or on her Iron Horus while it is up: nothing reaches her. The shield is a target of its own, and
 * a hit on it staggers and pushes her through its result, so its results are emptied too.
 * The damage event is cancelled and counted, once per hit (the hit code sees a hit more than once). */
static void Empty(void* result, const char* on)
{
    uint8_t* r = result;
    float st, pu;
    memcpy(&st, r + 0x0C, 4);
    memcpy(&pu, r + 0x10, 4);
    static atomic_uint told;
    if ((st != 0 || pu != 0 || r[0x1E] || r[0x1F]) && atomic_fetch_add(&told, 1) < 12)
        Log("barrier: a hit on %s emptied (stagger %.1f, push %.1f, knockdown %u, reaction %u)", on, (double)st, (double)pu, r[0x1E], r[0x1F]);
    memset(result, 0, RESULT_SIZE);
}
static int HitTaken(const uint8_t* h, void* result, unsigned long long now)
{
    (void)h; (void)now;
    if (!atomic_load(&g_up)) return 0;
    Empty(result, "her");
    atomic_fetch_add(&g_zeroHer, 1);
    return 1;
}
/* a hit on her Iron Horus (KbHers), at all three hooks: the game sets its knockdown and reaction again at emission */
static void CarriedTaken(const uint8_t* h, void* result, unsigned long long now)
{
    (void)now;
    uint32_t shield = atomic_load(&g_shield);
    if (!atomic_load(&g_up) || !shield || Word(h + 0x20) != shield) return;
    Empty(result, "her Iron Horus");
    atomic_fetch_add(&g_zeroShield, 1);
}
static void ZShieldTakes(HfDamagePreEvent* e, HfDamageEvent* d);
static void GuardTakes(HfDamageEvent* d);
static void HerHit(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me);
/* a hit on the barrier counts unless one counted less than bubble_grace s ago (hits come on the game's threads: the
 * time in milliseconds, kept atomically) */
static void Soak(void)
{
    unsigned long long now = GetTickCount64(), was = atomic_load(&g_soakAt);
    if (was && now - was < (unsigned long long)(s_bubbleGrace * 1000)) return;
    if (atomic_compare_exchange_strong(&g_soakAt, &was, now)) atomic_fetch_add(&g_soaked, 1);
}
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    (void)me;
    if (d->kind == 8 || d->kind == 9) return;   /* drowning and bleeding out are not hits */
    if (atomic_load(&g_up))
    {
        e->cancel = 1;
        d->amount = 0;   /* both: the bubble probe found a cancel alone let hits through */
        Soak();
        return;
    }
    ZShieldTakes(e, d);
    if (e->cancel || d->amount <= 0) return;
    GuardTakes(d);
}
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    uint32_t shield = atomic_load(&g_shield);
    if (!atomic_load(&g_up) || !shield || d->target != shield) { HerHit(e, d, me); return; }
    e->cancel = 1;
    d->amount = 0;
    Soak();
    atomic_fetch_add(&g_shieldHits, 1);
}

/* No harmful status on her while it is up (fire, gas, EMS stuns, acid, slows: Koleda's cleanse list), refused in the
 * game's status add as Alva's and Koleda's EMS immunity (docs/research/game-notes.md). */
typedef void (*AddStatusFn)(void* m, uint32_t e, uint32_t st, uint32_t r9, float buildup, uint32_t from, uint64_t z);
static AddStatusFn original_add;
static atomic_uint g_statusRefused;
static const uint32_t kDebuffs[] = {5, 6, 32, 37, 38, 39, 42, 43, 44, 45, 67};
static void AddStatus(void* m, uint32_t e, uint32_t st, uint32_t r9, float buildup, uint32_t from, uint64_t z)
{
    if (atomic_load(&g_up) && kb_kit_on && e && e == atomic_load(&g_avatar))
    {
        for (unsigned i = 0; i < sizeof kDebuffs / sizeof kDebuffs[0]; i++)
            if (st == kDebuffs[i])
            {
                if (atomic_fetch_add(&g_statusRefused, 1) < 8) Log("barrier: status %u refused on her", st);
                return;
            }
    }
    original_add(m, e, st, r9, buildup, from, z);
}
/* A status already on her when the barrier rises keeps burning: its ticks reach her health outside the hit pipeline
 * (played: fire and gas hurt her through the barrier, no hit or refused status in the log). So the barrier also clears
 * them while it is up, with the game's status has / remove (Koleda's cleanse, pinned the same way). Game thread only. */
typedef uint8_t (*HasStatusFn)(void*, uint32_t, uint32_t, uint32_t);
typedef void (*RemoveStatusFn)(void*, uint32_t, uint32_t);
static HasStatusFn g_hasStatus;
static RemoveStatusFn g_removeStatus;
static int g_cleansed;   /* statuses cleared since the barrier rose */
static void CleanseFrame(void)
{
    static int was;
    int up = atomic_load(&g_up) && kb_kit_on;
    uint32_t me = atomic_load(&g_avatar);
    void* manager = (void*)Pointer(game + 0x3326620);
    if (up && !was) g_cleansed = 0;
    if (!up && was && g_cleansed) Log("barrier: %d statuses cleared off her while it was up", g_cleansed);
    was = up;
    if (!up || !me || !g_hasStatus || !g_removeStatus || !manager) return;
    for (unsigned i = 0; i < sizeof kDebuffs / sizeof kDebuffs[0]; i++)
        if (g_hasStatus(manager, me, kDebuffs[i], 0))
        {
            g_removeStatus(manager, me, kDebuffs[i]);
            if (g_cleansed++ < 8) Log("barrier: status %u cleared off her", kDebuffs[i]);
        }
}
static void StatusInstall(void)
{
    if (!hf->code_matches(game + 0x699E40, "40 55 53 57 41 55 41 57 48 8d 6c 24 d0 48 81 ec 30 01 00 00"))
    { Log("barrier: statuses still land (game.dll+0x699E40 is not the reviewed code)"); return; }
    if (hf->hook(self, game + 0x699E40, (void*)AddStatus, (void**)&original_add)) { Log("barrier: statuses still land (the hook could not be placed)"); return; }
    Log("barrier: refuses fire, gas, EMS stuns and the other harmful statuses on her");
    if (hf->code_matches(game + 0x69B1F0, "48 89 5c 24 10 48 89 6c 24 20 56 57 41 54 41 56 41 57 48 83") &&
        hf->code_matches(game + 0x69AEC0, "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 56 41 57"))
    {
        g_hasStatus = (HasStatusFn)(game + 0x69B1F0);
        g_removeStatus = (RemoveStatusFn)(game + 0x69AEC0);
        Log("barrier: clears the harmful statuses already on her while it is up");
    }
    else Log("barrier: a status already on her keeps going (the game's status has / remove are not the reviewed code)");
}

/* ---- Z: high-explosive rounds and her barrier (Alva's Brumal Barrier, on her alone) ----------------------------------
 * The round her weapon fires gets the blast as its impact explosion, so a miss explodes too: a live edit of its
 * ProjectileSettings row (read at each impact), shared by every gun firing that round until she reloads. A weapon
 * whose round is not found sets off the blast at her hits instead. Her hits with it pierce armour z_ap (the hit's
 * +0x9C, as Faelynn's Shred). */
static uint32_t g_heBlast;               /* the blast: a copy of the Orbital Gatling Barrage shell's, its own damage */
static uint32_t g_grenType;              /* C's grenade (its row is set with Z's rows) */
static atomic_uint g_zWeapon;            /* the weapon Z filled (0: off) */
static uint64_t g_zWeaponRes;            /* its kind, to tell it is still there */
static uint32_t g_zRound;                /* the round whose row carries the blast (0: blasts at her hits) */
static uint32_t g_zRound2;               /* the left gun's round, high explosive with her pistol's (Z with the two guns out) */
static uint32_t g_zRound3;               /* her pistol's BOTH round (the selector's), high explosive with the others */
static atomic_uint g_zImpacts;          /* her blasts, from the explosion event */
static int g_zLast;                      /* its magazine a frame ago: more rounds than this is a reload */
static double g_zLeft, g_zShieldUntil, g_zPool;
static unsigned g_zCasts, g_zBlasts, g_zHits;
#define HEQ 32
static float g_heAt[HEQ][3];
static atomic_uint g_heIn;
static unsigned g_heOut;
static _Atomic unsigned long long g_heLastMs;
static float g_heLast[3];

/* a blast of hers, for the kit base's hit hooks: it does nothing to her */
static void KbOwn(const float at[3])
{
    unsigned k = g_ownNext++ % KB_OWN_SLOTS;
    memcpy(g_ownPos[k], at, 12);
    atomic_store(&g_ownEmp[k], 0);
    atomic_store(&g_ownMs[k], GetTickCount64());
}
static void ZShieldTakes(HfDamagePreEvent* e, HfDamageEvent* d)
{
    if (g_zPool <= 0 || g_now > g_zShieldUntil || d->amount <= 0) return;
    if (d->amount <= g_zPool) { g_zPool -= d->amount; e->cancel = 1; return; }
    d->amount -= (int32_t)g_zPool;
    g_zPool = 0;
    Log("Z: her barrier broke");
}

/* her shots' hits (the weapon she holds or the one Z filled), for the grenades she sets off by shooting them */
#define HITQ 64
static uint32_t g_hitT[HITQ];
static float g_hitP[HITQ][3];
static atomic_uint g_hitIn;
static unsigned g_hitOut;
static atomic_int g_charged, g_assault;
static void HitBefore(KbHitCall* c)
{
    uint32_t z = atomic_load(&g_zWeapon), held = atomic_load(&g_held), me = atomic_load(&g_avatar);
    uint8_t h[0xA8];
    if ((!z && !held) || c->kind != KB_HIT_CALC || !ReadAt((uintptr_t)c->hit, h, sizeof h) || Word(h) == 4) return;   /* (4: a blast, her own too) */
    uint32_t target = Word(h + 0x20), dealer = Word(h + 0x80);
    if (!target || target == me || !dealer || (dealer != z && dealer != held)) return;
    if (atomic_load(&g_charged))
    {
        unsigned i = atomic_load(&g_hitIn);
        g_hitT[i % HITQ] = target;
        memcpy(g_hitP[i % HITQ], h + 0x34, 12);
        atomic_store(&g_hitIn, i + 1);
    }
    float floor = dealer == z ? (float)s_zAp : 0, add = atomic_load(&g_assault) ? (float)s_supAp : 0;
    if (floor <= 0 && add <= 0) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;   /* not the reviewed layout */
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = fminf(10, (c->saved[k] > floor ? c->saved[k] : floor) + add);
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
    if (dealer != z || g_zRound) return;   /* the round's own impact sets the blast off */
    /* one blast a shot: a round's parts are separate hits a moment apart */
    float at[3];
    memcpy(at, h + 0x34, 12);
    unsigned long long now = GetTickCount64();
    if (now - atomic_load(&g_heLastMs) < 40 && Dist2(at, g_heLast) < 1.0f) return;
    memcpy(g_heLast, at, 12);
    atomic_store(&g_heLastMs, now);
    unsigned i = atomic_load(&g_heIn);
    memcpy(g_heAt[i % HEQ], at, 12);
    atomic_store(&g_heIn, i + 1);
}

static HfField ImpactField(void) { HfField f = HF_FIELD(ProjectileSettings, impact_explosion); return f; }
/* a round that has not flown its arming distance, or that glances off, bounces instead of going off: both are off
 * while Z lasts, so every pellet that lands explodes (a shotgun's close ones bounced) */
static HfField ArmingField(void) { HfField f = HF_FIELD(ProjectileSettings, arming_distance); return f; }
static HfField RicochetField(void) { HfField f = HF_FIELD(ProjectileSettings, ricochets); return f; }
static atomic_uint g_zShots;
/* the left gun's high explosive (Z with the two guns out) lasts for its own magazine, whatever her pistol does */
static uint32_t g_zLeftGun;
static uint64_t g_zLeftRes;
static int g_zLeftLast;
static double g_zLeftSpent;   /* when its last round went: the row stays a moment for that round to land */
static void ZOffLeft(const char* why)
{
    if (!g_zRound2) return;
    HfField f = ImpactField(), a = ArmingField(), r = RicochetField();
    hf->set_live(self, g_zRound2, &f, NULL, HF_LIVE_SHARED);
    hf->set_live(self, g_zRound2, &a, NULL, HF_LIVE_SHARED);
    hf->set_live(self, g_zRound2, &r, NULL, HF_LIVE_SHARED);
    Log("Z: the left gun's rounds are its own again (%s), %d left in it", why, g_zLeftLast);
    g_zRound2 = 0;
    g_zLeftGun = 0;
    g_zLeftLast = 0;
}
static int GunRounds(uint32_t w);
static void ZLeftFrame(void)
{
    if (!g_zRound2) return;
    if (g_zLeftSpent > 0)
    {
        if (g_now > g_zLeftSpent + 1.5) ZOffLeft("its magazine is spent");
        else if (ResOfWield(g_zLeftGun) != g_zLeftRes || GunRounds(g_zLeftGun) > 0) ZOffLeft("it was reloaded");
        return;
    }
    int n = ResOfWield(g_zLeftGun) == g_zLeftRes ? GunRounds(g_zLeftGun) : -1;   /* (its kind first: the rounds read crashes on a removed weapon) */
    if (n < 0) { ZOffLeft("the weapon is gone"); return; }
    if (n > g_zLeftLast) { ZOffLeft("it was reloaded"); return; }
    if (n == 0) g_zLeftSpent = g_now;
    g_zLeftLast = n;
}
static void ZOff(const char* why)
{
    if (!atomic_exchange(&g_zWeapon, 0)) return;
    if (g_zRound)
    {
        HfField f = ImpactField();
        HfField a = ArmingField(), r = RicochetField();
        if (!hf->set_live(self, g_zRound, &f, NULL, HF_LIVE_SHARED)) Log("Z: round %u's own impact could not be put back", g_zRound);
        hf->set_live(self, g_zRound, &a, NULL, HF_LIVE_SHARED);
        hf->set_live(self, g_zRound, &r, NULL, HF_LIVE_SHARED);
        g_zRound = 0;
    }
    if (g_zRound3)
    {
        HfField f = ImpactField(), a = ArmingField(), r = RicochetField();
        hf->set_live(self, g_zRound3, &f, NULL, HF_LIVE_SHARED);
        hf->set_live(self, g_zRound3, &a, NULL, HF_LIVE_SHARED);
        hf->set_live(self, g_zRound3, &r, NULL, HF_LIVE_SHARED);
        g_zRound3 = 0;
    }
    Log("Z: her rounds are her own again (%s): %u shots, %u hits, %u blasts set off at hits, %u blasts in all", why, atomic_exchange(&g_zShots, 0), g_zHits, g_zBlasts,
        atomic_exchange(&g_zImpacts, 0));
}

/* Z (Yui: an instant reload): a fresh copy of the gun she holds takes its slot with a full magazine, all of it high
 * explosive, and the old one is removed (the Sweeper's refill and the high-explosive count were off when her own was
 * topped up). The rounds are her own again once that magazine is spent or she reloads. A spawned gun has its kind's
 * default attachments. */
enum { ZS_IDLE, ZS_SPAWNED, ZS_TAKEN };
static int g_zs;
static uint32_t g_zOrig, g_zSlot, g_zCopy;
static uint64_t g_zRes;
static double g_zAt;
static uint64_t g_zFrame;
static void ZOff(const char* why);
/* frames since the mission's start: a spawned weapon is taken two frames after its spawn once it reads as its kind, 1.5 s
 * at most (Hina's way: a flat 0.75 s showed, and a spawn reads the frame it is asked for) */
static uint64_t g_frame;
#define SPAWN_WAIT 1.5
static void Gone(uint32_t e);
static void Own(int k, uint32_t e);
static void ZSpareBack(void);
static uint32_t g_ownE[2];
/* a copy not yet in her hands is removed; one in her hands is hers */
static void ZEnd(const char* why)
{
    ZSpareBack();
    if (g_zs == ZS_SPAWNED && g_zCopy) { Gone(g_zCopy); Log("Z: the copy was not given (%s)", why); }
    g_zs = ZS_IDLE;
    g_zCopy = g_zOrig = 0;
}
static void ZRounds(uint32_t w);
/* A weapon loaded round by round (the Sweeper) keeps its loaded rounds in the WeaponRounds manager
 * (game.dll+0x3326CF0: buckets +0x28, size +0x30, empty key +0x34, multiplier +0x38), not in WeaponMagazines: filled by
 * 0x77A6F0 (unused, weapon, rounds), which reads index -1 for a weapon not in the map (Hina's, played) */
/* its row there, UINT32_MAX when it has none */
static uint32_t RoundsRow(uint32_t w)
{
    uintptr_t m = Pointer(game + 0x3326CF0u), buckets;
    uint32_t size = 0, empty = 0, mult = 0;
    if (!w || !m || !ReadAt(m + 0x30, &size, 4) || !ReadAt(m + 0x34, &empty, 4) || !ReadAt(m + 0x38, &mult, 4) || !size || (size & (size - 1)) ||
        size > (1u << 22) || !(buckets = Pointer(m + 0x28)))
        return UINT32_MAX;
    for (uint32_t k = 0; k < size; k++)
    {
        uint32_t e[2];
        if (!ReadAt(buckets + 8ull * ((k + mult * w) & (size - 1)), e, 8)) return UINT32_MAX;
        if (e[0] == w) return e[1];
        if (e[0] == empty) return UINT32_MAX;
    }
    return UINT32_MAX;
}
static int RoundsIn(uint32_t w) { return RoundsRow(w) != UINT32_MAX; }
/* A gun with two tubes of the same round (the Slugger: 8 and 8). MagazineRounds and MagazineCapacity tell of the tube in
 * use only, and the game goes to the other one by itself (SpendRound, on an empty tube), so the left gun stopped at half
 * its rounds. now: the rounds in each (+8 of the shared row), mine: this machine's own count of them (+4 of its row). */
typedef struct Tubes { int32_t *now, *mine; int full[2]; uint32_t net; } Tubes;
static int TwoTubes(uint32_t w, Tubes* t)
{
    uint32_t row = MagIn(w) ? UINT32_MAX : RoundsRow(w);
    uintptr_t m = Pointer(game + 0x3326CF0u), ds = m ? Pointer(m + 0x40) : 0, mine = m ? Pointer(m + 0x50) : 0, now = m ? Pointer(m + 0x58) : 0;
    uintptr_t d = row != UINT32_MAX && ds ? Pointer(ds + 8ull * row) : 0;
    HfFn_WeaponRoundsRecord of = hf_fn_WeaponRoundsRecord(self);
    const uint8_t* rec = d && of ? (const uint8_t*)of((void*)d) : NULL;
    uint32_t round[2], tubes = 0;
    float cap[2], over[2];
    if (!rec || !mine || !now || !ReadAt((uintptr_t)rec + 0x40, round, 8) || !ReadAt((uintptr_t)rec + 0x48, cap, 8) || !ReadAt((uintptr_t)rec + 0x60, over, 8) ||
        !ReadAt(mine + 0x18ull * row, &tubes, 4) || !ReadAt(d + 0x10, &t->net, 4) || tubes != 2 || !round[0] || round[0] != round[1])
        return 0;
    for (int k = 0; k < 2; k++)
    {
        t->full[k] = over[k] >= 1 && over[k] < 10000 ? (int)over[k] : cap[k] >= 1 && cap[k] < 10000 ? (int)cap[k] : 0;
        if (!t->full[k]) return 0;
    }
    t->now = (int32_t*)(now + 0x14ull * row + 8);
    t->mine = (int32_t*)(mine + 0x18ull * row + 4);
    int32_t check[2];
    return ReadAt((uintptr_t)t->now, check, 8) && ReadAt((uintptr_t)t->mine, check, 8);
}
/* a gun's rounds: both its tubes when it has two of the same, else its magazine's */
static int GunRounds(uint32_t w)
{
    Tubes t;
    if (!w) return -1;
    if (TwoTubes(w, &t)) return (t.now[0] > 0 ? t.now[0] : 0) + (t.now[1] > 0 ? t.now[1] : 0);
    return MagRounds(w);
}
static int RoundsCapacity(uint32_t w)
{
    Tubes t;
    if (TwoTubes(w, &t)) return t.full[0] + t.full[1];
    HfFn_MagazineCapacity capacity = hf_fn_MagazineCapacity(self);
    int32_t c = capacity && RoundsIn(w) ? capacity(NULL, w) : 0;
    return c > 0 ? c : -1;
}
/* filled: both tubes, each to its own capacity, told to the others as the game tells a tube's rounds (0x77A6F0) */
static int RoundsFill(uint32_t w, int32_t rounds)
{
    typedef void (*SetRounds)(void* unused, uint32_t weapon, int32_t rounds);
    static const uint32_t field[2] = {0x4EC5B95u, 0xE525FA9Cu};
    HfFn_QueueFieldWrite tell = hf_fn_QueueFieldWrite(self);
    Tubes t;
    if (!RoundsIn(w) || rounds <= 0) return 0;
    if (TwoTubes(w, &t))
    {
        for (int k = 0; k < 2; k++)
        {
            t.now[k] = t.mine[k] = t.full[k];
            if (tell) tell(t.net, field[k], &t.now[k]);
        }
        return 1;
    }
    ((SetRounds)(game + 0x77A6F0u))(NULL, w, rounds);
    return 1;
}
/* the copy's spares: the old gun's (OwnSpareAmmo: spare magazines, or spare rounds for a round-fed gun), through the
 * record its spawn reads (starting_magazines / starting_rounds, Hina's), set for the spawn and put back once it is in */
static int g_zSpareSet;
static HfField ZSpareField(int rounds)
{
    HfField m = HF_FIELD(WeaponMagazine, starting_magazines), r = HF_FIELD(WeaponRounds, starting_rounds);
    return rounds ? r : m;
}
static void ZSpareBack(void)
{
    if (!g_zSpareSet) return;
    HfField f = ZSpareField(g_zSpareSet == 2);
    hf->set_live(self, g_zRes, &f, NULL, HF_LIVE_SHARED);
    g_zSpareSet = 0;
}
static volatile LONG g_twoOut, g_bothMode, g_modeSaid;
/* the round a weapon fires, from its own records: its ProjectileWeapon's, else its WeaponRounds' (a shotgun loaded
 * shell by shell). get_live on WeaponRounds answered for weapons without one (the Sweeper's round 174 for every gun,
 * 0.5.57 to 0.5.70), so only a record the weapon has counts. 0: none named (its round comes with an attachment). */
static uint32_t RoundOf(uint64_t res, const char** from)
{
    uint32_t s = 0;
    const HfProjectileWeapon* pw = res ? (const HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", res, &s) : NULL;
    if (pw && s >= sizeof *pw && pw->projectile) { if (from) *from = "its ProjectileWeapon"; return pw->projectile; }
    const HfWeaponRounds* wr = res ? (const HfWeaponRounds*)hf->component_record("WeaponRoundsComponentData", res, &s) : NULL;
    if (wr && s >= sizeof *wr && wr->primary_projectile) { if (from) *from = "its WeaponRounds"; return wr->primary_projectile; }
    if (from) *from = "none named";
    return 0;
}
static uint32_t g_bothRound;
static void FillGun(uint32_t w, const char* why);
static void ZPress(void)
{
    if (g_zLeft > 0) { Log("Z: %.0f s of cooldown left", g_zLeft); return; }
    if (g_zs != ZS_IDLE) { Log("Z: her copy is on its way"); return; }
    if (!WieldReady()) { Log("Z: off (the game's code is not the reviewed one)"); return; }
    /* what she holds: the weapon event's (her inventory's selection read 0 in play), and its slot */
    uint32_t w = g_heldEntity, me = atomic_load(&g_avatar), slots[3] = {0};
    uintptr_t rec = me ? InventoryRecord(me) : 0;
    int have = w ? GunRounds(w) : -1, k = -1;
    if (have < 0) { Log("Z: what she holds (%u, %016llx) has no magazine", w, (unsigned long long)g_heldRes); return; }
    if (rec && ReadAt(rec, slots, sizeof slots)) for (int i = 0; i < 3; i++) if (slots[i] == w) k = i;
    if (k < 0) { Log("Z: what she holds is not in her primary or support slot"); return; }
    if (g_twoOut && IsPistol(g_heldRes) && slots[0] && slots[0] != w)
    {
        /* the two guns out: both filled where they are (no copy: a dropped sidearm is gone for good), both high
         * explosive until she reloads */
        ZOff("Z again");
        ZOffLeft("Z again");
        FillGun(w, "Z");
        FillGun(slots[0], "Z");
        ZRounds(w);
        uint64_t pres = ResOfWield(slots[0]);
        HfField pf = HF_FIELD(ProjectileWeapon, projectile), rf = HF_FIELD(WeaponRounds, primary_projectile), f = ImpactField();
        HfLiveValue lv;
        uint32_t r2 = RoundOf(pres, NULL);
        (void)pf; (void)rf; (void)lv;
        HfValue v = HF_U32(g_heBlast);
        if (r2 && r2 != g_zRound && g_heBlast && hf->set_live(self, r2, &f, &v, HF_LIVE_SHARED))
        {
            HfField a = ArmingField(), r = RicochetField();
            HfValue zf = HF_F32(0), zu = HF_U32(0);
            hf->set_live(self, r2, &a, &zf, HF_LIVE_SHARED);
            hf->set_live(self, r2, &r, &zu, HF_LIVE_SHARED);
            g_zRound2 = r2;
            g_zLeftGun = slots[0];
            g_zLeftRes = pres;
            g_zLeftLast = GunRounds(slots[0]);
            g_zLeftSpent = 0;
        }
        /* her pistol's BOTH round (the selector's), high explosive too */
        if (g_bothRound && g_heBlast && hf->set_live(self, g_bothRound, &f, &v, HF_LIVE_SHARED))
        {
            HfField a = ArmingField(), r = RicochetField();
            HfValue zf = HF_F32(0), zu = HF_U32(0);
            hf->set_live(self, g_bothRound, &a, &zf, HF_LIVE_SHARED);
            hf->set_live(self, g_bothRound, &r, &zu, HF_LIVE_SHARED);
            g_zRound3 = g_bothRound;
        }
        g_zPool = s_zShield;
        g_zShieldUntil = g_now + s_zSeconds;
        g_zLeft = s_zCd;
        g_zCasts++;
        Log("Z: both guns filled, high explosive (her pistol's round %u, the left gun's %u), a barrier of %.0f", g_zRound, g_zRound2 ? g_zRound2 : r2, (double)s_zShield);
        return;
    }
    if (k == 1) { Log("Z: not on sidearms (a dropped sidearm is gone for good)"); return; }
    uint64_t res = ResOfWield(w);
    int st = EntityReady(res);
    if (st != HF_PACKAGE_RESIDENT) { Log("Z: her gun's package is not loaded (%d)", st); return; }
    HfFn_OwnSpareAmmo spare = hf_fn_OwnSpareAmmo(self);
    void* wm = hf_global_WeaponManager(self);
    int rounds = RoundsIn(w);
    uint32_t spares = spare && wm ? spare(wm, w) : 0;
    HfField sf = ZSpareField(rounds);
    HfValue sv = HF_U32(spares);
    g_zRes = res;
    g_zSpareSet = spare && wm && hf->set_live(self, res, &sf, &sv, HF_LIVE_SHARED) ? 1 + rounds : 0;
    uint32_t copy = SpawnNear(res, "Z: her gun's copy");
    if (!copy) { ZSpareBack(); return; }
    Log("Z: the copy starts with her %u spare %s%s", spares, rounds ? "rounds" : "magazines", g_zSpareSet ? "" : " (not set: the game's own count)");
    ZOff("Z again");
    ZOffLeft("Z again");
    g_zOrig = w; g_zSlot = (uint32_t)k + 1; g_zRes = res; g_zCopy = copy;
    g_zs = ZS_SPAWNED;
    g_zAt = g_now + SPAWN_WAIT;
    g_zFrame = g_frame;
    g_zPool = s_zShield;
    g_zShieldUntil = g_now + s_zSeconds;
    g_zLeft = s_zCd;
    g_zCasts++;
    Log("Z: a copy (%u) of her gun %016llx for slot %u, a barrier of %.0f", copy, (unsigned long long)res, g_zSlot, (double)s_zShield);
}
static void ZCopyFrame(void)
{
    uint32_t me = atomic_load(&g_avatar), copy = g_zCopy, slots[3] = {0};
    if (g_zs == ZS_IDLE) return;
    if (!g_alive) { ZEnd("she is down"); return; }
    uintptr_t rec = me ? InventoryRecord(me) : 0;
    if (!rec || !ReadAt(rec, slots, sizeof slots)) return;
    if (g_zs == ZS_SPAWNED)
    {
        if (g_frame < g_zFrame + 2 || (ResOfWield(copy) != g_zRes && g_now < g_zAt)) return;
        ZSpareBack();
        if (ResOfWield(copy) != g_zRes) { ZEnd("the copy did not come"); return; }
        int inHand = g_heldEntity == g_zOrig;
        WieldTake(me, copy, g_zSlot);   /* drops the old one, removed below */
        if (slots[g_zSlot - 1] == g_zOrig) Gone(g_zOrig);
        if (g_zOrig == g_ownE[0]) Own(0, copy);   /* her pistol: the copy is the one granted now */
        if (inHand) WieldAsk(g_zSlot, "her gun's copy in hand");
        g_zs = ZS_TAKEN;
        g_zAt = g_now + 3;
        return;
    }
    /* ZS_TAKEN: its magazine filled once the game has it, and its rounds made high explosive */
    if (slots[g_zSlot - 1] != copy) { if (g_now > g_zAt) ZEnd("the copy was not taken"); return; }
    int byRounds = !MagIn(copy) && RoundsIn(copy), cap = byRounds ? RoundsCapacity(copy) : MagCapacity(copy), have = GunRounds(copy);
    if (cap <= 0 || have < 0) { if (g_now > g_zAt) ZEnd("the copy's magazine could not be read"); return; }
    if (cap > have) { if (byRounds) RoundsFill(copy, cap); else MagAdd(copy, cap - have); }
    ZRounds(copy);
    g_zs = ZS_IDLE;
    g_zCopy = g_zOrig = 0;
}
static void ZRounds(uint32_t w)
{
    g_zLast = GunRounds(w);
    g_zHits = g_zBlasts = 0;
    atomic_store(&g_heIn, 0);
    g_heOut = 0;
    /* its round: the weapon's ProjectileWeapon, a revolver's WeaponRounds */
    uint64_t res = ResOfWield(w);
    HfField pf = HF_FIELD(ProjectileWeapon, projectile), rf = HF_FIELD(WeaponRounds, primary_projectile), f = ImpactField();
    HfLiveValue lv;
    uint32_t round = 0;
    if (hf->get_live(self, res, &rf, &lv) && lv.now.number > 0) round = (uint32_t)lv.now.number;
    else if (hf->get_live(self, res, &pf, &lv) && lv.now.number > 0) round = (uint32_t)lv.now.number;
    if (!round)
    {
        /* its record's round; her pistol's names none (its round comes with its ammunition attachment, played): the
         * Defender's, whose parts it fires with */
        uint32_t ps = 0;
        const HfProjectileWeapon* pw = (const HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", res, &ps);
        if (pw && ps >= sizeof *pw && pw->projectile) round = pw->projectile;
        else if (res == g_pistolRes) round = HF_PROJECTILE_SMG37_DEFENDER;
    }
    HfValue v = HF_U32(g_heBlast);
    g_zRound = round && g_heBlast && hf->set_live(self, round, &f, &v, HF_LIVE_SHARED) ? round : 0;
    if (!g_zRound) Log("Z: its round (%u) could not carry the blast: blasts at her hits only", round);
    else
    {
        const HfProjectileSettings* pr = (const HfProjectileSettings*)hf->projectile_row(g_zRound);
        if (pr) Log("Z: round %u: %u pellets a shot, arming distance %.1f m, ricochets %u, lifetime %.2f s", g_zRound, pr->pellet_count,
                    (double)pr->arming_distance, pr->ricochets, (double)pr->lifetime);
        HfField a = ArmingField(), r = RicochetField();
        HfValue zf = HF_F32(0), zu = HF_U32(0);
        if (!hf->set_live(self, g_zRound, &a, &zf, HF_LIVE_SHARED) || !hf->set_live(self, g_zRound, &r, &zu, HF_LIVE_SHARED))
            Log("Z: round %u still bounces (its arming or ricochet could not be set)", g_zRound);
    }
    atomic_store(&g_zShots, 0);
    g_zWeaponRes = ResOfWield(w);
    atomic_store(&g_zWeapon, w);
    Log("Z: %d rounds of high explosive in the copy (weapon %u, round %u)", g_zLast, w, g_zRound);
}

static void ZFrame(void)
{
    uint32_t w = atomic_load(&g_zWeapon);
    unsigned in = atomic_load(&g_heIn);
    for (; g_heOut != in; g_heOut++)
    {
        float* at = g_heAt[g_heOut % HEQ];
        g_zHits++;
        if (!g_heBlast) continue;
        KbOwn(at);   /* her own blasts do nothing to her (the kit base) */
        if (Act("her high-explosive blast", KbBlast(g_heBlast, at))) g_zBlasts++;
    }
    if (g_zPool > 0 && g_now > g_zShieldUntil) { g_zPool = 0; Log("Z: her barrier ran out"); }
    ZLeftFrame();
    if (!w) return;
    /* the game's rounds read crashes on a removed weapon (played: the swap key removed Z's copy of her pistol and the
     * next read crashed at game.dll+0x198B7B1): its kind read first, which only reads memory */
    if (ResOfWield(w) != g_zWeaponRes) { ZOff("the weapon is gone"); return; }
    int n = GunRounds(w);
    if (n < 0) { ZOff("the weapon is gone"); return; }
    if (n > g_zLast) { ZOff("she reloaded"); return; }
    if (n == 0) { ZOff("its magazine is spent"); return; }
    g_zLast = n;
}

/* her shots while Z lasts, for the log (pellets a shot x shots against the blasts) */
static void OnStat(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStatEvent* st = (const HfStatEvent*)info;
    if (st->stat == HF_STAT_SHOTS && st->added > 0 && atomic_load(&g_zWeapon)) atomic_fetch_add(&g_zShots, (unsigned)st->added);
}
/* her round's blasts: the kit base spares her, and they are counted */
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* x = (const HfExplosionEvent*)info;
    if (!g_heBlast || x->type != g_heBlast || !g_inMission) return;
    KbOwn(x->position);
    atomic_fetch_add(&g_zImpacts, 1);
}

/* the blast's damage: z_damage (standard and durable) at armour penetration z_ap, set once the rows are there */
static uint32_t g_heDamage;
static uint32_t g_chargeDamage, g_hrfDamage;
static int SetDamage(uint32_t id, float amount, int ap)
{
    if (!id || !hf->damage_row(id)) return 0;
    HfField sd = HF_FIELD(DamageInfo, standard_damage), dd = HF_FIELD(DamageInfo, durable_damage);
    HfValue v = HF_I32((int32_t)amount);
    int ok = hf->set_live(self, id, &sd, &v, HF_LIVE_SHARED) && hf->set_live(self, id, &dd, &v, HF_LIVE_SHARED);
    for (int i = 0; i < 4; i++)
    {
        HfField f = HF_FIELD_AT(DamageInfo, armor_penetration, i);
        HfValue a = HF_U32((uint32_t)ap);
        ok = hf->set_live(self, id, &f, &a, HF_LIVE_SHARED) && ok;
    }
    return ok;
}
/* The two guns' switch in the weapon function cross: her pistol's free arm takes the game's programmable-ammunition
 * selector (WeaponFunctionType 8; WeaponData +0xB8 left, +0xBC right), whose second round (ProjectileWeapon +0x240) is
 * g_bothRound, a copy of her pistol's round (the same shot). A selector shows the label and icon of the round it fires
 * (ProjectileSettings +0x0C a text id, +0x10 an icon resource; HD2Runtime's weapon-feeds research): her round's TURNS,
 * the copy's BOTH, texts of this mod answered by the game's text function (helldivers2.exe+0x321DA0, which HellForge's
 * own texts pass through too). Which mode is on follows the presses of that arm. */
#define TXT_TURNS 0x484F5401u
#define TXT_BOTH 0x484F5402u
#define ICON_SLUG 0xB7812FA260A5F64Full       /* ammo_slug: one cartridge */
#define ICON_BUCKSHOT 0x8D197BFB4F7E95FCull   /* ammo_buckshot: many */
static int g_fnBound = -1;                    /* the cross arm the selector is on (2 left, 3 right), -1 none */
typedef const char* (*TextFn)(uint32_t id, void* a, void* b, void* c);
static TextFn g_textOrig;
static const char* TextDetour(uint32_t id, void* a, void* b, void* c)
{
    if (id == TXT_TURNS) return "TURNS";
    if (id == TXT_BOTH) return "BOTH";
    return g_textOrig(id, a, b, c);
}
/* the selector's press (game.dll 0x7552D0, WeaponFunctionPress: weapons, weapon, function type), on her pistol: the
 * mode follows the game's own selector, whatever arm or key the player pressed it with */
typedef void (*FnPressFn)(void* weapons, uint32_t weapon, uint32_t function);
static FnPressFn g_fnPressOrig;
static volatile LONG g_fnPressHooked;
static void FnPressDetour(void* weapons, uint32_t weapon, uint32_t function)
{
    g_fnPressOrig(weapons, weapon, function);
    if (function == 8 && weapon && weapon == g_heldEntity && g_twoOut)
    {
        InterlockedExchange(&g_bothMode, !g_bothMode);
        InterlockedExchange(&g_modeSaid, 1);
    }
}
static void TextInstall(void)
{
    if (game && hf->code_matches(game + 0x7552D0, "48 89 5c 24 20 44 89 44 24 18 55 56 57 41 56 41 57 48 83 ec 30") &&
        !hf->hook(self, game + 0x7552D0, (void*)FnPressDetour, (void**)&g_fnPressOrig))
        g_fnPressHooked = 1;
    else Log("two guns: the weapon function press is not the reviewed code: the switch follows the cross's arm only");
    if (!exe || !hf->code_matches(exe + 0x321DA0, "33 d2 e9 99 fe ff ff")) { Log("two guns: the text function is not the reviewed code: the switch shows no words"); return; }
    if (hf->hook(self, exe + 0x321DA0, (void*)TextDetour, (void**)&g_textOrig)) { Log("two guns: the text function could not be hooked: the switch shows no words"); return; }
}
/* the selector's two slots: her pistol's own round (the Defender's, a game row) TURNS, this mod's copy of it BOTH.
 * The game's row comes from its own list, a pointer a type (game.dll 0x37C7670, the list HellForge copies its new
 * rows' bases from); its +0 must name its type before it is written. */
#define ROUND_LIST 0x37C7670u
static int LabelRow(uintptr_t row, uint32_t type, uint32_t text, uint64_t icon, const char* word)
{
    uint32_t named = 0, wasText = 0;
    uint64_t wasIcon = 0;
    if (!row || !ReadAt(row, &named, 4) || named != type || !ReadAt(row + 0x0C, &wasText, 4) || !ReadAt(row + 0x10, &wasIcon, 8))
    {
        Log("two guns: round %u's row was not found (it names %u): no %s in the menu", type, named, word);
        return 0;
    }
    int ok = !hf->write(row + 0x0C, &text, 4) && !hf->write(row + 0x10, &icon, 8);
    Log("two guns: round %u reads %s%s (it had text %08x, icon %016llx)", type, word, ok ? "" : ": NOT written", wasText, (unsigned long long)wasIcon);
    return ok;
}
static void SwitchRows(void)
{
    if (!g_bothRound || !s_twoFire) return;
    LabelRow(game ? Pointer(game + ROUND_LIST + 8u * HF_PROJECTILE_SMG37_DEFENDER) : 0, HF_PROJECTILE_SMG37_DEFENDER, TXT_TURNS, ICON_SLUG, "TURNS");
    LabelRow(hf->projectile_row ? (uintptr_t)hf->projectile_row(g_bothRound) : 0, g_bothRound, TXT_BOTH, ICON_BUCKSHOT, "BOTH");
}
static void RowsReady(HfMod* mod, HfEvent event, void* user)
{
    SwitchRows();
    /* C: her grenade lands quietly and stops where it lands (no blast of its own, no bounce); its blast and Handgun
     * Rapid Fire's deal their own numbers */
    if (g_grenType)
    {
        HfField f = ImpactField(), a = ArmingField(), r = RicochetField(), x = HF_FIELD(ProjectileSettings, expiry_explosion);
        HfValue zu = HF_U32(0), zf = HF_F32(0);
        int ok = hf->set_live(self, g_grenType, &f, &zu, 0) && hf->set_live(self, g_grenType, &x, &zu, 0) && hf->set_live(self, g_grenType, &a, &zf, 0) &&
                 hf->set_live(self, g_grenType, &r, &zu, 0);
        Log(ok ? "C: her grenade %u lands without a blast" : "C: her grenade %u could not all be set (it may blow up or bounce on landing)", g_grenType);
    }
    Log(SetDamage(g_chargeDamage, s_cDamage, s_cAp) ? "C: her grenades deal %.0f at armour penetration %d" : "C: her grenades' damage could not all be set (%.0f, AP %d)", (double)s_cDamage, s_cAp);
    /* (armour penetration 6, as her grenades: at 4 it dealt a Factory Strider's hull nothing) */
    Log(SetDamage(g_hrfDamage, s_hrfDamage, 6) ? "Handgun Rapid Fire: its blast deals %.0f" : "Handgun Rapid Fire: its damage could not all be set (%.0f)", (double)s_hrfDamage);
    if (!g_heDamage || !hf->damage_row(g_heDamage)) { Log("Z: the blast's damage row is not there: its blasts deal the gatling shell's damage"); return; }
    HfField sd = HF_FIELD(DamageInfo, standard_damage), dd = HF_FIELD(DamageInfo, durable_damage);
    HfValue v = HF_I32((int32_t)s_zDamage);
    int ok = hf->set_live(self, g_heDamage, &sd, &v, HF_LIVE_SHARED) && hf->set_live(self, g_heDamage, &dd, &v, HF_LIVE_SHARED);
    for (int i = 0; i < 4; i++)
    {
        HfField f = HF_FIELD_AT(DamageInfo, armor_penetration, i);
        HfValue a = HF_U32((uint32_t)s_zAp);
        ok = hf->set_live(self, g_heDamage, &f, &a, HF_LIVE_SHARED) && ok;
    }
    Log(ok ? "Z: its blast deals %.0f at armour penetration %d" : "Z: its blast's damage could not all be set (%.0f, AP %d)", (double)s_zDamage, s_zAp);
}

/* ---- what X and C replaced, and taking it back (the swap key) ------------------------------------------------------
 * The take drops what she held there; it is removed 0.5 s later (Mostima's wand: removed in the take's frame, the game
 * crashed later). The swap key gives her a new one of each kind back and removes the Iron Horus and her pistol. */
static uint64_t g_oldSupRes, g_oldPackRes;   /* what C and X replaced (0: nothing there) */
static uint32_t g_oldSupE;                    /* the support weapon C dropped, taken back by the swap key while it is there */
static struct { uint32_t e; uint64_t res; double at; } g_gone[6];
static void GoneNow(uint32_t e, uint64_t res)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    if (e && ResOfWield(e) == res && remove && em) remove(em, e);
}
static void Gone(uint32_t e)
{
    uint64_t res = e ? ResOfWield(e) : 0;
    if (!res) return;
    for (int i = 0; i < 6; i++)
        if (!g_gone[i].e) { g_gone[i].e = e; g_gone[i].res = res; g_gone[i].at = g_now + 0.5; return; }
    GoneNow(e, res);
}
/* never what she holds: a removed gun still in her hands crashed the game half a second later (played: B with no
 * sidearm of hers to give back, her pistol dropped from her hands and removed); she is asked to draw her primary and the
 * removal waits, up to 5 s */
static void GoneFrame(void)
{
    for (int i = 0; i < 6; i++)
    {
        if (!g_gone[i].e || g_now < g_gone[i].at) continue;
        uint32_t me = atomic_load(&g_avatar), held = 0;
        uintptr_t rec = me ? InventoryRecord(me) : 0;
        if (!rec || !ReadAt(rec + 0x10, &held, 4)) held = 0;
        if ((g_gone[i].e == g_heldEntity || g_gone[i].e == held) && g_now < g_gone[i].at + 5)
        {
            static double asked;
            if (g_now > asked + 1) { asked = g_now; WieldAsk(KB_SLOT_PRIMARY, "a gun of hers to be removed is in her hands"); }
            continue;
        }
        GoneNow(g_gone[i].e, g_gone[i].res);
        g_gone[i].e = 0;
    }
}

/* Her Iron Horus and pistol are granted: once one leaves her (dropped, swapped for, or left when she goes down) it is
 * removed, as the game's granted weapons go. Checked from a second after the take (the take needs a frame to show). */
/* g_ownE: 0 her pistol, 1 her Iron Horus (declared with Z) */
static double g_ownAt[2];
static void Own(int k, uint32_t e) { g_ownE[k] = e; g_ownAt[k] = g_now + 1; }
static void OwnFrame(void)
{
    uint32_t slots[4] = {0}, me = atomic_load(&g_avatar);
    uintptr_t rec = me ? InventoryRecord(me) : 0;
    int read = rec && ReadAt(rec, slots, sizeof slots);
    for (int k = 0; k < 2; k++)
    {
        uint32_t e = g_ownE[k];
        if (!e || g_now < g_ownAt[k]) continue;
        if (read && (slots[0] == e || slots[1] == e || slots[2] == e || slots[3] == e)) continue;
        Log("%s left her: removed", k ? "her Iron Horus" : "her pistol");
        Gone(e);
        g_ownE[k] = 0;
    }
}
/* In first person the Iron Horus can cover her view. fp_shield 1 (the Iron Horus mod's way, used with Loveablemint's
 * permission, after HAL9000/FAL9000's Immersive First Person View): while she aims down sights in first person its
 * window (a slot in the top band) is hidden. 2: the whole shield is hidden whenever her camera is in first person.
 * Aiming in first person: the newest record of the game's camera queue (game+0x346D560: +0x1F8 head and tail, records
 * at +0x200, 0xE8 each, 32 of them) is of kind 6 and names her. The camera code is checked first, as the mod does. */
static int g_adsReady = -1;
static int AimingFirstPerson(void)
{
    if (g_adsReady < 0)
    {
        g_adsReady = game && hf->code_matches(game + 0x1279190, "40 55 53 41 55 48 8d ac 24 00 ff ff ff 48 81 ec 00 02 00 00 44 0f 29 94 24 90 01 00 00 48 8b 05");
        Log(g_adsReady ? "first person: aiming read from the game's camera queue" : "first person: the camera code is not the reviewed one: no window while aiming");
    }
    uintptr_t context = g_adsReady ? Pointer(game + 0x346D560) : 0;
    uint32_t q[2], rec[2];
    if (!context || !ReadAt(context + 0x1F8, q, sizeof q) || q[0] >= 32 || q[1] >= 32 || q[0] == q[1]) return 0;
    if (!ReadAt(context + 0x200 + ((q[1] + 31) % 32) * 0xE8ull, rec, sizeof rec)) return 0;
    return (rec[0] & 0xFFFF) == 6 && rec[1] == atomic_load(&g_avatar);
}
/* whether she aims down her sights, the game's own state in either camera (Hina's read): avatar state bit 82, bit 18 of
 * the AvatarManager's +0x53E888 + 0x1238 x her index, her index from its map. -1: not read */
static int Aiming(void)
{
    uint32_t me = atomic_load(&g_avatar);
    uintptr_t m = game ? Pointer(game + 0x3326D20u) : 0, buckets;
    uint32_t size = 0, empty = 0, mult = 0, count = 0;
    if (!me || !m || !ReadAt(m + 0x100, &size, 4) || !ReadAt(m + 0x104, &empty, 4) || !ReadAt(m + 0x108, &mult, 4) || !ReadAt(m + 0x70, &count, 4) ||
        !size || (size & (size - 1)) || size > (1u << 16) || !(buckets = Pointer(m + 0xF8)))
        return -1;
    for (uint32_t k = 0; k < size; k++)
    {
        uint32_t e[2], bits = 0;
        if (!ReadAt(buckets + 8ull * ((k + mult * me) & (size - 1)), e, 8)) return -1;
        if (e[0] == me)
        {
            if (e[1] == UINT32_MAX || e[1] >= count || !ReadAt(m + 0x53E888 + 0x1238ull * e[1], &bits, 4)) return -1;
            return (bits >> 18) & 1;
        }
        if (e[0] == empty) return -1;
    }
    return -1;
}
/* The two guns' triggers: the game's per-player input (game.dll 0x12F72B0, once a frame) copies the local player's
 * actions into her slot of the same manager, AvatarManager +0x150 + 0xA7AEC x slot, an action at +0x328 + (group x 97
 * + action) x 32 (the Avatar group 2, from the binding table at 0xAE6360: Fire 9; the weapon function cross 29 up,
 * 30 down, 31 left, 32 right). An action's byte 0 is set while it is held (+4 the value, +8 how long; +0x14 and +0x18
 * are set while it is up). After that copy, with the two guns out: the fire function on the cross switches turns and
 * both; taking turns, a click that is the left gun's is kept from her pistol. */
#define IN_FIRE 9u
#define IN_FN_UP 29u
#define IN_RELOAD 10u
static volatile LONG g_reloadPressed;
typedef void (*InputStepFn)(void* input);
static InputStepFn g_inputStep;
static volatile LONG g_twoOut;        /* the two guns are out (TwoGunsFrame) */
static volatile LONG g_leftHeld;      /* the left gun's trigger: her click, when it is the left gun's */
static volatile LONG g_leftClick;     /* a click of the left gun's began: it fires once even if let go before her arm is out */
static volatile LONG g_bothMode;      /* 1 both guns each click, 0 they take turns */
static volatile LONG g_modeSaid;      /* a switch to log */
static volatile LONG g_firing;        /* her click is down (either gun) */
static uint8_t* InputEntry(uint32_t action)
{
    uint32_t me = atomic_load(&g_avatar);
    uintptr_t m = game ? Pointer(game + 0x3326D20u) : 0, buckets;
    uint32_t size = 0, empty = 0, mult = 0, count = 0;
    if (!me || !m || !ReadAt(m + 0x100, &size, 4) || !ReadAt(m + 0x104, &empty, 4) || !ReadAt(m + 0x108, &mult, 4) || !ReadAt(m + 0x70, &count, 4) ||
        !size || (size & (size - 1)) || size > (1u << 16) || !(buckets = Pointer(m + 0xF8)))
        return NULL;
    for (uint32_t k = 0; k < size; k++)
    {
        uint32_t e[2];
        if (!ReadAt(buckets + 8ull * ((k + mult * me) & (size - 1)), e, 8)) return NULL;
        if (e[0] == me)
        {
            if (e[1] == UINT32_MAX || e[1] >= count || e[1] >= 16) return NULL;
            uintptr_t at = m + 0x150 + 0xA7AECull * e[1] + 0x328 + (2u * 97u + action) * 32u;
            return AddressOk(at, 32) ? (uint8_t*)at : NULL;
        }
        if (e[0] == empty) return NULL;
    }
    return NULL;
}
/* The weapon function menu is up (its click picks, it is not a shot): byte 5 of her row in the inventory's own rows,
 * which the menu sets as it opens (game.dll 0x1828950) and clears as it closes (0x1828A70). The menu's key says less:
 * a player can bind it to open on a press, and it is then not held while the menu is up. */
static int FnMenuUp(void)
{
    uint32_t me = atomic_load(&g_avatar), h[3];
    uintptr_t m = game ? Pointer(game + 0x3326420u) : 0, buckets, rows;
    uint8_t up = 0;
    if (!me || !m || !ReadAt(m + 0x38, h, sizeof h) || !h[0] || (h[0] & (h[0] - 1)) || h[0] > (1u << 16) || !(buckets = Pointer(m + 0x30)) || !(rows = Pointer(m + 0x58))) return 0;
    for (uint32_t k = 0; k < h[0]; k++)
    {
        uint32_t e[2];
        if (!ReadAt(buckets + 8ull * ((k + h[2] * me) & (h[0] - 1)), e, 8)) return 0;
        if (e[0] == me) return e[1] != UINT32_MAX && ReadAt(rows + 0x20ull * e[1] + 5, &up, 1) && up == 1;
        if (e[0] == h[1]) return 0;
    }
    return 0;
}
static void InputStepDetour(void* input)
{
    g_inputStep(input);
    static int wasDown, wasFn[4], turn;   /* turn flips at each click: 1 her pistol's, 0 the left gun's */
    uint8_t* fire = InputEntry(IN_FIRE);
    if (!fire) { g_leftHeld = g_firing = 0; return; }
    /* the cross (logged at first: which of its arms the game reports) */
    for (int d = 0; d < 4; d++)
    {
        uint8_t* fn = InputEntry(IN_FN_UP + (uint32_t)d);
        int on = fn && fn[0];
        if (on && !wasFn[d])
        {
            static unsigned told;
            if (told++ < 12) Log("two guns: the weapon function cross: %s pressed", d == 0 ? "up" : d == 1 ? "down" : d == 2 ? "left" : "right");
            if (g_twoOut && s_twoFire && !(g_fnPressHooked && g_fnBound >= 0) && d == (g_fnBound >= 0 ? g_fnBound : s_twoFnArm)) { InterlockedExchange(&g_bothMode, !g_bothMode); InterlockedExchange(&g_modeSaid, 1); turn = 0; }
        }
        wasFn[d] = on;
    }
    {
        static int wasR;
        uint8_t* rl = InputEntry(IN_RELOAD);
        int r = rl && rl[0];
        if (r && !wasR && g_twoOut && s_twoFire) InterlockedExchange(&g_reloadPressed, 1);
        wasR = r;
    }
    /* a click that began in the menu is not a shot until it is let go, even if the menu closes first */
    static int menuClick;
    int held = fire[0] != 0;
    menuClick = held && (menuClick || FnMenuUp());
    int down = held && !menuClick;
    if (!g_twoOut || !s_twoFire) { wasDown = down; g_leftHeld = g_firing = 0; turn = 0; return; }
    int clicked = down && !wasDown;
    if (clicked && !g_bothMode) turn = !turn;   /* the first click her pistol's */
    if (clicked && (g_bothMode || !turn)) InterlockedExchange(&g_leftClick, 1);
    wasDown = down;
    g_firing = down;
    if (g_bothMode) { g_leftHeld = down; return; }
    g_leftHeld = down && !turn;
    if (down && !turn) memset(fire, 0, 32);   /* the left gun's click: kept from her pistol */
}
static void InputStepInstall(void)
{
    if (!game || !hf->code_matches(game + 0x12F72B0, "40 55 41 55 48 8d 6c 24 98 48 81 ec 68 01 00 00"))
    {
        Log("two guns: the input step is not the reviewed code: the left gun does not fire");
        return;
    }
    if (hf->hook(self, game + 0x12F72B0, (void*)InputStepDetour, (void**)&g_inputStep)) { Log("two guns: the input step could not be hooked: the left gun does not fire"); return; }
    Log("two guns: the guns take turns or fire together (two_guns_fire %d; switched on the weapon function cross, two_guns_fire_fn %d)", s_twoFire, s_twoFnArm);
}

/* The Iron Horus's look_hole (the joint the game's first-person view looks through with the shield up: the camera sat
 * right behind it, played) moved fp_sight_up m up and fp_sight_back m back from where the model puts it, live from the
 * options screen */
#define SIGHT_NODE 0x527C9C73u       /* "sight" */
#define LOOK_HOLE_NODE 0x52F1E4A0u   /* "look_hole" */
static void LookHoleFrame(void)
{
    static uint32_t unit;
    static int32_t node = -1;
    static float base[15], up, back;
    if (!g_rig || !s_has || !s_node || !s_lpose || !s_setPose) return;
    if (g_rig != unit)
    {
        const float* l;
        unit = g_rig;
        node = s_has(g_rig, LOOK_HOLE_NODE) ? (int32_t)s_node(g_rig, LOOK_HOLE_NODE) : -1;
        if (node >= 0 && (l = s_lpose(g_rig, node))) memcpy(base, l, sizeof base);
        else node = -1;
        up = back = 0;
        Log("the Iron Horus: its look_hole joint %d", node);
    }
    if (node < 0 || (up == s_fpSightUp && back == s_fpSightBack)) return;
    up = s_fpSightUp;
    back = s_fpSightBack;
    float pose[16];
    memcpy(pose, base, sizeof base);
    pose[15] = 0;
    for (int j = 0; j < 3; j++) pose[9 + j] += up * base[6 + j] - back * base[3 + j];
    s_setPose(g_rig, node, pose);
}
/* While she aims in first person with the Iron Horus up, once a second per weapon: the camera, the held weapon's sight
 * joint and the Iron Horus's look_hole and window, in the camera's frame (right, forward, up; metres), to compare her
 * pistol with the game's weapons */
static void ViewLog(void)
{
    static double next;
    static uint32_t last;
    static int lines;
    float cam[3], fwd[3];
    int fp = 0;
    if (g_now < next || !AimingFirstPerson() || !HorusOnBack() || !g_heldEntity || !View(cam, fwd, &fp)) return;
    if (g_heldEntity != last) { last = g_heldEntity; lines = 0; }
    if (lines >= 4) return;   /* each weapon: 4 lines, a second apart */
    HfFn_UnitHasNode has = s_has;
    if (!has || !s_node || !s_wpose) return;
    float up[3] = {0, 0, 1}, right[3] = {fwd[1] * up[2] - fwd[2] * up[1], fwd[2] * up[0] - fwd[0] * up[2], fwd[0] * up[1] - fwd[1] * up[0]};
    float rn = sqrtf(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]);
    if (rn < 1e-3f) return;
    for (int j = 0; j < 3; j++) right[j] /= rn;
    float u2[3] = {right[1] * fwd[2] - right[2] * fwd[1], right[2] * fwd[0] - right[0] * fwd[2], right[0] * fwd[1] - right[1] * fwd[0]};
    char line[256] = "";
    struct { const char* what; uint32_t unit, name; } p[3] = {
        {"sight", UnitOf(g_heldEntity), SIGHT_NODE}, {"look_hole", g_rig, LOOK_HOLE_NODE}, {"window", g_window, 0}};
    for (int i = 0; i < 3; i++)
    {
        const float* m = !p[i].unit ? NULL : p[i].name ? (has(p[i].unit, p[i].name) ? s_wpose(p[i].unit, (int32_t)s_node(p[i].unit, p[i].name)) : NULL) : s_wpose(p[i].unit, 0);
        const float* w = m ? m + 12 : NULL;
        if (!w) { snprintf(line + strlen(line), sizeof line - strlen(line), " %s -", p[i].what); continue; }
        float d[3] = {w[0] - cam[0], w[1] - cam[1], w[2] - cam[2]};
        snprintf(line + strlen(line), sizeof line - strlen(line), " %s %.3f %.3f %.3f", p[i].what, (double)(d[0] * right[0] + d[1] * right[1] + d[2] * right[2]),
                 (double)(d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2]), (double)(d[0] * u2[0] + d[1] * u2[1] + d[2] * u2[2]));
    }
    Log("view: %016llx (%s, %s):%s", (unsigned long long)g_heldRes, IsPistol(g_heldRes) ? "her pistol" : "a game weapon",
        Defense() ? "one-handed" : "two-handed", line);
    lines++;
    next = g_now + 1;
}
static void FirstPersonFrame(void)
{
    int on = HorusOnBack() && kb_kit_on;
    float pos[3], fwd[3];
    int fp = 0, view = View(pos, fwd, &fp);
    g_fpHide = on && s_fpShield == 2 && view && fp;
    /* in first person it turns about her line of sight (played: about its own forward it swung aside, upright) */
    float n = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
    g_tiltView = view && fp && n > 0.5f;
    if (g_tiltView) for (int j = 0; j < 3; j++) g_tiltAxis[j] = fwd[j] / n;
    int fpAim = AimingFirstPerson();
    g_windowOff = on && s_fpShield == 1 && fpAim;
    g_tiltWant = on && s_shieldTilt && (s_tiltFp || !fpAim) && Aiming() == 1 ? s_tiltDeg : 0;
    LookHoleFrame();
    ViewLog();
}

/* ---- X: the Iron Horus, defense mode, the EX ------------------------------------------------------------------- */
enum { X_IDLE, X_PACKAGE, X_SPAWNED, X_MODE };
static int g_x, g_asked;
static uint32_t g_xNew;
static double g_xAt, g_xLeft;
static uint64_t g_xFrame;

static void XAbort(const char* why)
{
    if (g_x == X_IDLE) return;
    Log("X: stopped (%s)", why);
    g_x = X_IDLE;
    g_xNew = 0;
}

static void XPress(void)
{
    if (g_x != X_IDLE || atomic_load(&g_up)) return;
    if (g_xLeft > 0) { Log("X: %.0f s of cooldown left", g_xLeft); return; }
    g_asked = 0;
    if (HorusOnBack()) { g_x = X_MODE; g_xAt = g_now + 3; return; }
    if (!g_horus || !WieldReady()) { Log("X: the Iron Horus is off (not added, or the game's code is not the reviewed one)"); return; }
    g_x = X_PACKAGE;
    g_xAt = g_now + 8;
}

static void XFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    if (g_x == X_IDLE) return;
    if (!g_alive || !InventoryRecord(me)) { XAbort("she is down or gone"); return; }
    switch (g_x)
    {
    case X_PACKAGE:
    {
        int st = EntityReady(g_horus);
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_xAt) XAbort("the SH-20's package did not load"); break; }
        if (st != HF_PACKAGE_RESIDENT) { XAbort("the Iron Horus cannot be had (its package was refused)"); break; }
        if (!(g_xNew = SpawnNear(g_horus, "her Iron Horus"))) { XAbort("no Iron Horus came"); break; }
        g_x = X_SPAWNED;
        g_xAt = g_now + SPAWN_WAIT;
        g_xFrame = g_frame;
        break;
    }
    case X_SPAWNED:
    {
        if (g_frame < g_xFrame + 2 || (ResOfWield(g_xNew) != g_horus && g_now < g_xAt)) break;
        if (ResOfWield(g_xNew) != g_horus) { XAbort("the Iron Horus does not read as one"); break; }
        uint32_t old = 0;
        uintptr_t rec = InventoryRecord(me);
        if (rec) ReadAt(rec + 0x0C, &old, 4);
        g_oldPackRes = old ? ResOfWield(old) : 0;
        WieldTake(me, g_xNew, KB_SLOT_BACKPACK);
        Own(1, g_xNew);   /* drops what was on her back: removed, the swap key brings one back */
        Gone(old);
        Log("X: the Iron Horus on her back (%u); her backpack %016llx kept for the swap key", g_xNew, (unsigned long long)g_oldPackRes);
        g_x = X_MODE;
        g_xAt = g_now + 3;
        break;
    }
    case X_MODE:
        if (Defense())
        {
            if (Raise()) g_xLeft = s_xCd;
            g_x = X_IDLE;
            break;
        }
        if (!g_asked && HorusOnBack())
        {
            g_asked = 1;
            /* a one-handed weapon drawn: the secondary, else the primary */
            uint32_t held[2] = {0};
            uintptr_t rec = InventoryRecord(me);
            if (rec) ReadAt(rec, held, sizeof held);
            int sel = OneHanded(ResOfWield(held[1])) == 1 ? 2 : OneHanded(ResOfWield(held[0])) == 1 ? 1 : 0;
            if (!sel) { XAbort("she has no one-handed weapon to hold up the shield with"); break; }
            WieldAsk((uint32_t)sel, "a one-handed weapon in hand");
        }
        if (g_now > g_xAt) XAbort(OneHanded(g_heldRes) < 0 ? "what she holds was not found in the game's equipment" : "she did not take up the shield");
        break;
    default: g_x = X_IDLE;
    }
}

/* ---- the passives: Guard's while the Iron Horus is up, Assault's otherwise ------------------------------------------ */
static int g_defense;
static double g_plateNext, g_plateUp;   /* the next plate; g_plateUp: a plate is on */
static int g_plateLeft;
static void GuardTakes(HfDamageEvent* d)
{
    if (!g_defense) return;
    double m = 1 / (1 + (double)s_crcs);   /* Close-Ranged Combat System: her health up, as damage taken down */
    if (g_plateUp > 0 && g_plateLeft > 0) { m *= 1 - s_plateCut; if (--g_plateLeft <= 0) { g_plateUp = 0; Log("Plate Replacement: the plate is off (%d hits)", s_plateHits); } }
    d->amount = (int32_t)fmax(1, floor(d->amount * m + 0.5));
}
static void PlateFrame(void)
{
    if (!g_defense || g_plateUp > 0 || g_now < g_plateNext) return;
    g_plateUp = g_now;
    g_plateLeft = s_plateHits;
    g_plateNext = g_now + s_plateEvery;
}
/* living: health and a navigation record (Voymastina's test; a corpse keeps health) */
static int FoeLiving(uint32_t e) { return e && Alive(e) && Walks(e); }
/* Effective Tactics' marks: enemy, until. Each shows as the game's enemy ping (AddHudMarker, the Portal Marker Probe's
 * finding: types 5-8 draw it in the world), moved over the enemy every frame. Marks get distinct types in case the
 * game keeps one ping of a type per owner. */
#define MARKS 32
typedef void (*AddHudMarkerFn)(uintptr_t sys, uint64_t peer, uint32_t type, const float* pos, uint32_t entity, uint8_t needsEntity,
    uint32_t owner, uint32_t arg, uint8_t b2, uint8_t b3);
static AddHudMarkerFn s_addMarker;
#define MARK_RING 0x347CE30u
#define MARK_PEER 0x347CEF0u
#define MARK_NONE 0x348478Cu
static struct { uint32_t e, type, slot, readds; int on; double until, retry; float pos[3], up; } g_mark[MARKS];
static double g_markNext;
static int Marked(uint32_t e) { for (int i = 0; i < MARKS; i++) if (g_mark[i].e == e && g_mark[i].until > g_now) return 1; return 0; }
static uintptr_t MarkRing(void) { return game ? Pointer(game + MARK_RING) : 0; }
static uintptr_t MarkEntry(uintptr_t sys, uint32_t i) { return sys + 0x10 + (i & 0x7F) * 0x58u; }
/* still our marker: its type, near where it was put, not expired */
static int MarkLive(uintptr_t e, uint32_t type, const float pos[3])
{
    uint8_t b[0x18];
    float p[3], life, age;
    if (!ReadAt(e, b, sizeof b) || Word(b) != type) return 0;
    memcpy(p, b + 4, 12); memcpy(&life, b + 0x10, 4); memcpy(&age, b + 0x14, 4);
    return life > age && Dist2(p, pos) < 0.04f;
}
/* its ring slot, or -1 */
static int MarkAdd(uint32_t type, const float pos[3])
{
    static int told;
    uintptr_t sys = MarkRing(), root = game ? Pointer(game + MARK_PEER) : 0;
    uint32_t head, tail, tail2, none = 0;
    uint64_t peer = 0;
    if (!s_addMarker || !sys || !ReadAt(sys + 8, &head, 4) || !ReadAt(sys + 0xC, &tail, 4)) return -1;
    if (!root || !ReadAt(root + 0xB398, &peer, 8) || !ReadAt(game + MARK_NONE, &none, 4)) return -1;
    s_addMarker(sys, peer, type, pos, none, 0, atomic_load(&g_avatar), 0, 0, 0);
    if (!ReadAt(sys + 0xC, &tail2, 4) || tail2 == tail) { if (told++ < 10) Log("Effective Tactics: the ping (type %u) was refused", type); return -1; }
    return (int)((tail2 - 1) & 0x7F);
}
static void MarkDrop(int k)
{
    uintptr_t sys = MarkRing();
    float life;
    if (g_mark[k].on && sys)
    {
        uintptr_t e = MarkEntry(sys, g_mark[k].slot);
        if (MarkLive(e, g_mark[k].type, g_mark[k].pos) && ReadAt(e + 0x10, &life, 4)) hf->write(e + 0x14, &life, 4);
    }
    g_mark[k].on = 0;
    g_mark[k].until = 0;
}
static void MarksDrop(void) { for (int k = 0; k < MARKS; k++) MarkDrop(k); }
/* over its head: its root plus its height */
static int MarkPos(uint32_t e, float up, float out[3])
{
    uint8_t d[24];
    if (!Descriptor(e, d) || !UnitNode(Word(d + 12), 0, out)) return 0;
    out[2] += up;
    return 1;
}
static void Mark(uint32_t e)
{
    int k = 0;
    for (int i = 0; i < MARKS; i++) if (g_mark[i].until < g_mark[k].until) k = i;
    MarkDrop(k);
    g_mark[k].e = e;
    g_mark[k].until = g_now + s_etSeconds;
    g_mark[k].readds = 0;
    g_mark[k].retry = 0;
    uint8_t d[24];
    float root[3];
    g_mark[k].up = Descriptor(e, d) && UnitNode(Word(d + 12), 0, root) ? UnitTop(Word(d + 12), root) + 0.4f : 2.0f;
    int used = 0;
    for (int i = 0; i < MARKS; i++) if (g_mark[i].on && g_mark[i].until > g_now) used |= 1 << (g_mark[i].type - 5);
    uint32_t type = 5;
    while (type < 8 && (used & (1 << (type - 5)))) type++;
    g_mark[k].type = type;
}
/* keeps each mark's ping on its enemy; drops it when the mark ends or the enemy dies */
static void MarksFrame(void)
{
    uintptr_t sys = MarkRing();
    for (int k = 0; k < MARKS; k++)
    {
        if (!g_mark[k].e || !g_mark[k].until) continue;
        float p[3];
        if (g_now >= g_mark[k].until || !FoeLiving(g_mark[k].e) || !MarkPos(g_mark[k].e, g_mark[k].up, p))
        {
            MarkDrop(k);
            g_mark[k].e = 0;
            continue;
        }
        if (!sys) continue;
        uintptr_t e = MarkEntry(sys, g_mark[k].slot);
        if (g_mark[k].on && !MarkLive(e, g_mark[k].type, g_mark[k].pos))
        {
            g_mark[k].on = 0;
            for (uint32_t i = 0; i < 128 && !g_mark[k].on; i++)
                if (MarkLive(MarkEntry(sys, i), g_mark[k].type, g_mark[k].pos)) { g_mark[k].slot = i; g_mark[k].on = 1; }
            e = MarkEntry(sys, g_mark[k].slot);
        }
        if (g_mark[k].on)
        {
            if (!hf->write(e + 4, p, 12)) memcpy(g_mark[k].pos, p, 12);
            continue;
        }
        /* gone (a new mark, the ring wrapped, or the game's own rules): add it again, at most once a second */
        if (g_now < g_mark[k].retry || g_mark[k].readds >= 8) continue;
        g_mark[k].retry = g_now + 1;
        int slot = MarkAdd(g_mark[k].type, p);
        if (slot < 0) continue;
        static int told;
        if (g_mark[k].readds++ && told++ < 10) Log("Effective Tactics: ping %u was gone, added again", g_mark[k].type);
        g_mark[k].slot = (uint32_t)slot;
        g_mark[k].on = 1;
        memcpy(g_mark[k].pos, p, 12);
    }
}
static int g_firstShotBlast;   /* Suppression Attacks: the first hit after C sets off a blast */
static uint32_t g_hrfBlast;
static void HerHit(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (e->cancel || d->target == me) return;
    int shot = IsShot(d);
    /* her last target: what her shots hit, a hit its armour stops too (a War Strider's plates); of her other hits only one
     * that deals damage somewhere (a blast's wave reaches enemies 10 m off, and a killing one names no place) */
    int placed = d->position[0] != 0 || d->position[1] != 0 || d->position[2] != 0;
    if (placed && (shot || (d->amount > 0 && MineHit(d) && d->kind != 0))) NoteTarget(d);
    if (d->amount <= 0 || !(shot || (MineHit(d) && d->kind != 0))) return;
    double m = 1;
    if (g_defense)
    {
        m *= 1 + s_crcs;
        static int toldHit, toldMark;
        if (Marked(d->target))
        {
            m *= 1 + s_etMore;
            if (toldHit++ < 20) Log("Effective Tactics: a hit on marked enemy %u, %d damage, %g times (with close combat)", d->target, (int)d->amount, m);
        }
        else if (g_now >= g_markNext && (double)rand() / RAND_MAX < s_etChance)
        {
            Mark(d->target);
            g_markNext = g_now + s_etEvery;
            if (toldMark++ < 20) Log("Effective Tactics: enemy %u marked for %g s", d->target, (double)s_etSeconds);
        }
    }
    else
    {
        m *= 1 + s_supMore;
        float me3[3];
        if (s_tvRange > 0 && PlayerPose(me3, NULL) && Dist2(me3, d->position) >= s_tvRange * s_tvRange) m *= 1 + s_tvMore;
    }
    if (m != 1) ScaleDamage(d, m);
}

/* ---- C: her pistol, then three grenades she sets off with her shots ---------------------------------------------
 * The grenades are a copy of the One-Two's grenade with no blast of its own, followed in the game's shot pool (Mostima's
 * held shots), thrown at the enemies nearest her reticle; where one ends its flight it becomes a charge on its enemy. Her
 * hits on that enemy, or within 2 m, set it off; so does its enemy's death, or c_fuse s. */
static uint32_t g_chargeBlast;
enum { C_IDLE, C_PACKAGE, C_SPAWNED, C_DRAW, C_FIRE };
static uint32_t g_cNew;
static int g_c, g_cFired;
static double g_grenScanUntil;   /* her grenades may reach the pool a frame or two after they are asked for */
static double g_cAt, g_cLeft;
static uint64_t g_cFrame;
static unsigned g_cCasts, g_cBlasts;
#define CHARGES 12
typedef struct Charge { int on; uint32_t foe, unit; int node; float at[3], off[3]; double until, boomAt; const char* why; } Charge;
/* a node's place in the world: its unit object's +0x88 world poses, 64 bytes each, the place at float 12 */
static int NodeAt(uint32_t unit, int node, float out[3])
{
    uintptr_t object = UnitObject(unit), nodes;
    uint32_t count = 0;
    float t[3];
    if (node < 0 || !object || !ReadAt(object + 0x70, &count, 4) || (uint32_t)node >= count || count > 4096 || !(nodes = Pointer(object + 0x88)) ||
        !ReadAt(nodes + 64u * (uint32_t)node + 48, t, 12) || !isfinite(t[0]) || !isfinite(t[1]) || !isfinite(t[2]))
        return 0;
    memcpy(out, t, 12);
    return 1;
}
/* a random node of its body (Yui: the three on one spot went off at once): within 2.5 m across its root, from 0.3 m over
 * it to 3 m, not one already taken; -1 none */
static int RandomNode(uint32_t unit, const float root[3], const int* taken, int ntaken)
{
    uintptr_t object = UnitObject(unit), nodes;
    uint32_t count = 0;
    static float m[256 * 16];
    int pick[256], n = 0;
    if (!object || !ReadAt(object + 0x70, &count, 4) || !count || count > 4096 || !(nodes = Pointer(object + 0x88))) return -1;
    if (count > 256) count = 256;
    if (!ReadAt(nodes, m, (size_t)count * 64)) return -1;
    for (uint32_t i = 0; i < count; i++)
    {
        const float* t = m + 16 * i + 12;
        int dup = 0;
        for (int k = 0; k < ntaken; k++) dup |= taken[k] == (int)i;
        if (dup || !isfinite(t[0]) || fabsf(t[0] - root[0]) > 2.5f || fabsf(t[1] - root[1]) > 2.5f || t[2] < root[2] + 0.3f || t[2] > root[2] + 3) continue;
        pick[n++] = (int)i;
    }
    return n ? pick[rand() % n] : -1;
}
static Charge g_charge[CHARGES];
static void ChargeCount(void)
{
    int n = 0;
    for (int i = 0; i < CHARGES; i++) n += g_charge[i].on;
    atomic_store(&g_charged, n);
}
/* one goes off at most every c_grace s: the next waits its turn where it is (its enemy dead, it stays at its last place) */
static double g_nextBoom;
static void Boom(Charge* ch, const char* why);
static void Detonate(Charge* ch, const char* why)
{
    if (!ch->on || ch->boomAt > 0) return;
    if (g_now < g_nextBoom) { ch->boomAt = g_nextBoom; ch->why = why; g_nextBoom += s_cGrace; return; }
    g_nextBoom = g_now + s_cGrace;
    Boom(ch, why);
}
static void Boom(Charge* ch, const char* why)
{
    if (!ch->on) return;
    ch->on = 0;
    if (g_chargeBlast)
    {
        KbOwn(ch->at);
        if (Act("her grenade", KbBlast(g_chargeBlast, ch->at))) g_cBlasts++;
    }
    static unsigned told;
    if (told++ < 20) Log("C: a grenade goes off (%s)", why);
    ChargeCount();
}
/* a grenade on its enemy: stuck to it at `at` when that is within 2.5 m of its middle, else on its middle; none on a dead
 * one */
static void PlantOn(uint32_t foe, const float at[3])
{
    float p[3];
    if (!FoeLiving(foe) || !TargetPos(foe, 0, p)) return;
    Charge* ch = NULL;
    for (int i = 0; i < CHARGES && !ch; i++) if (!g_charge[i].on) ch = &g_charge[i];
    if (!ch) return;
    memset(ch, 0, sizeof *ch);
    float off[3] = {at[0] - p[0], at[1] - p[1], at[2] - p[2]};
    float far2 = off[0] * off[0] + off[1] * off[1] + (off[2] - 0.8f) * (off[2] - 0.8f);
    if (far2 > 2.5f * 2.5f) { off[0] = off[1] = 0; off[2] = 0.8f; }
    ch->foe = foe;
    memcpy(ch->off, off, 12);
    for (int k = 0; k < 3; k++) ch->at[k] = p[k] + off[k];
    {
        int taken[CHARGES], nt = 0;
        for (int i = 0; i < CHARGES; i++) if (g_charge[i].on && g_charge[i].foe == foe) taken[nt++] = g_charge[i].node;
        ch->unit = UnitOf(foe);
        ch->node = ch->unit ? RandomNode(ch->unit, p, taken, nt) : -1;
        if (ch->node >= 0) NodeAt(ch->unit, ch->node, ch->at);
    }
    ch->until = g_now + s_cFuse;
    ch->on = 1;
    static unsigned told;
    if (told++ < 20) Log("C: a grenade stuck to enemy %u", foe);
    ChargeCount();
}

/* the shot pool (docs/research/shot-freeze.md): her grenades' flights, and her rounds near a charge */
#define SLOTS 2048
#define PFLAGS 0x203C
#define PFLIGHT 0x3040
#define PTYPES 0xE5040
static uintptr_t ShotPool(void)
{
    uintptr_t p = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    return p && ReadAt(p + 0x28, &running, 1) && running == 1 ? p : 0;
}
typedef struct Flight { float pos[3], vel[3], carry, gravity, f20, f24, drag, start, flown, life; } Flight;
static struct { int slot; uint32_t foe; float pos[3], vel[3]; float flown, life; } g_gren[8];
static int g_ngren;
static uint32_t g_herRound;     /* the round of what she holds, read when she changes weapons */
static uint64_t g_herRoundOf;
static float g_prev[SLOTS][3];
static uint8_t g_prevOk[SLOTS];
static float SegDist2(const float a[3], const float b[3], const float p[3])
{
    float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, ap[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
    float l = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2], t = l > 0 ? (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / l : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float q[3] = {a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t};
    return Dist2(q, p);
}
static void PoolFrame(float dt)
{
    uintptr_t pool = ShotPool();
    if (!pool) { g_ngren = 0; memset(g_prevOk, 0, sizeof g_prevOk); return; }
    static uint16_t flags[SLOTS];
    static uint32_t types[SLOTS];
    int ground = 0;
    for (int i = 0; i < CHARGES; i++) ground |= g_charge[i].on && !g_charge[i].foe;
    if (!g_ngren && !ground && g_c != C_FIRE && g_now > g_grenScanUntil) { memset(g_prevOk, 0, sizeof g_prevOk); return; }
    if (!ReadAt(pool + PFLAGS, flags, sizeof flags) || !ReadAt(pool + PTYPES, types, sizeof types)) return;
    /* her grenades: followed until their flight ends */
    for (int k = 0; k < g_ngren; k++)
    {
        int s = g_gren[k].slot;
        Flight f;
        if ((flags[s] & 2) && !(flags[s] & 1) && types[s] == g_grenType && ReadAt(pool + PFLIGHT + 0x70u * s, &f, sizeof f))
        {
            memcpy(g_gren[k].pos, f.pos, 12); memcpy(g_gren[k].vel, f.vel, 12);
            g_gren[k].flown = f.flown; g_gren[k].life = f.life;
            continue;
        }
        g_gren[k--] = g_gren[--g_ngren];
    }
    for (int s = 0; s < SLOTS && g_ngren < 8; s++)
    {
        if (!(flags[s] & 2) || (flags[s] & 1) || types[s] != g_grenType) continue;
        int known = 0;
        for (int k = 0; k < g_ngren && !known; k++) known = g_gren[k].slot == s;
        if (known) continue;
        g_gren[g_ngren].slot = s;
        g_gren[g_ngren].life = 0;
        ReadAt(pool + PFLIGHT + 0x70u * s, g_gren[g_ngren].pos, 12);
        g_ngren++;
    }
    /* her rounds near a charge on the ground: their way this frame, or the last stretch of one that just ended */
    if (!ground || !g_herRound) { memset(g_prevOk, 0, sizeof g_prevOk); return; }
    for (int s = 0; s < SLOTS; s++)
    {
        int live = (flags[s] & 2) && !(flags[s] & 1) && types[s] == g_herRound;
        Flight f;
        if (!live)
        {
            g_prevOk[s] = 0;
            continue;
        }
        if (!ReadAt(pool + PFLIGHT + 0x70u * s, &f, 24)) continue;
        if (g_prevOk[s])
            for (int i = 0; i < CHARGES; i++)
                if (g_charge[i].on && !g_charge[i].foe && SegDist2(g_prev[s], f.pos, g_charge[i].at) < 0.6f * 0.6f) Detonate(&g_charge[i], "she shot it");
        float ahead[3] = {f.pos[0] + f.vel[0] * dt * 1.5f, f.pos[1] + f.vel[1] * dt * 1.5f, f.pos[2] + f.vel[2] * dt * 1.5f};
        for (int i = 0; i < CHARGES; i++)
            if (g_charge[i].on && !g_charge[i].foe && SegDist2(f.pos, ahead, g_charge[i].at) < 0.6f * 0.6f && Dist2(f.pos, g_charge[i].at) < 9) Detonate(&g_charge[i], "she shot it");
        memcpy(g_prev[s], f.pos, 12);
        g_prevOk[s] = 1;
    }
}
static float g_chargeOut[CHARGES][5], g_viewOut[6];
static volatile int g_nChargeOut, g_viewOk;
static void ChargesFrame(void)
{
    /* her hits: on a charge's enemy, or within 2 m of a charge */
    unsigned in = atomic_load(&g_hitIn);
    for (; g_hitOut != in; g_hitOut++)
    {
        uint32_t t = g_hitT[g_hitOut % HITQ];
        float* at = g_hitP[g_hitOut % HITQ];
        if (g_firstShotBlast && g_heBlast) { g_firstShotBlast = 0; KbOwn(at); Act("Suppression Attacks' blast", KbBlast(g_heBlast, at)); }
        /* one hit sets off one: the one nearest it, on the enemy she hit or within 2 m (all three at once on one hit,
         * played) */
        int best = -1;
        float bd = 1e9f;
        for (int i = 0; i < CHARGES; i++)
        {
            float d2 = g_charge[i].on ? Dist2(at, g_charge[i].at) : 1e9f;
            if (g_charge[i].on && ((g_charge[i].foe && g_charge[i].foe == t) || d2 < 4) && d2 < bd) { bd = d2; best = i; }
        }
        /* a grenade's own blast is her hit too: hits for 0.2 s after one goes off set off no other (or one shot chains
         * all three) */
        static double quietUntil;
        if (best >= 0 && g_now >= quietUntil) { Detonate(&g_charge[best], "she shot it"); quietUntil = g_now + 0.2; }
    }
    for (int i = 0; i < CHARGES; i++)
    {
        Charge* ch = &g_charge[i];
        if (!ch->on) continue;
        if (ch->boomAt > 0) { if (g_now >= ch->boomAt) Boom(ch, ch->why); continue; }
        if (ch->foe)
        {
            float p[3];
            if (!(ch->node >= 0 && NodeAt(ch->unit, ch->node, ch->at)) && TargetPos(ch->foe, 0, p)) for (int k = 0; k < 3; k++) ch->at[k] = p[k] + ch->off[k];
            if (!FoeLiving(ch->foe)) { Detonate(ch, "its enemy died"); continue; }
        }
        if (g_now >= ch->until) Detonate(ch, "its fuse ran out");
    }
    /* for the HUD: each waiting grenade's place, its fuse left, stuck to an enemy or not (its round's flight ends where
     * it lands: nothing of it is drawn, played) */
    int n = 0;
    for (int i = 0; i < CHARGES; i++)
        if (g_charge[i].on)
        {
            float* o = g_chargeOut[n++];
            memcpy(o, g_charge[i].at, 12);
            o[3] = (float)fmax(0, g_charge[i].until - g_now);
            o[4] = g_charge[i].foe ? 1.0f : 0.0f;
        }
    g_nChargeOut = n;
    float c[3], f[3];
    int fp = 0;
    if (View(c, f, &fp)) { memcpy(g_viewOut, c, 12); memcpy(g_viewOut + 3, f, 12); g_viewOk = 1; }
    else g_viewOk = 0;
}
static void ChargeFoeDied(uint32_t e)
{
    for (int i = 0; i < CHARGES; i++) if (g_charge[i].on && g_charge[i].foe == e) Detonate(&g_charge[i], "its enemy died");
}

static void CAbort(const char* why)
{
    if (g_c == C_IDLE) return;
    Log("C: stopped (%s)", why);
    g_c = C_IDLE;
    g_cNew = 0;
}
/* ---- her pistol's options (pistol_underbarrel, pistol_drum), set in its own records before C spawns it -----------------
 * An underbarrel weapon is its donor's default underbarrel attachment and underbarrel entity (WeaponCustomization +0xC0,
 * HD2Runtime's research); the laser and the drum are attachment items found by their resources (Hina's optic way). Their
 * models are in their donors' packages, loaded before the spawn. */
static uint32_t g_pistolBase[20];   /* her pistol's kept defaults (ammunition, internals, triggers) */
#define PISTOL_MAG UINT64_C(0x91361164866752CE)   /* "yui/hoshino/pistol_mag" */
static uint32_t g_arsenalWeapon, g_arsenalMag, g_arsenalLaser;   /* the arsenal pistol (loadout id) and its magazine of hers (item id) */
#define PISTOL_UNIT UINT64_C(0xC9CFD24ACF8258B8)        /* "yui/hoshino/pistol" */
#define PISTOL_LASER_UNIT UINT64_C(0x5EE6DE1605353410)  /* "yui/hoshino/pistol_laser": attach_underbarrel further back */
#define PISTOL_FLAMER_UNIT UINT64_C(0x7B3E4D3B7EF870A7) /* "yui/hoshino/pistol_flamer": attach_underbarrel lower */
#define PISTOL_SILENCER UINT64_C(0x1BF78908F3EE9B91)          /* "yui/hoshino/pistol_silencer" */
/* Premium content she borrows (HellForge's rule: none of it for a player who has not bought it): the One-Two's grenade
 * launcher, the Arbitrator's shotgun and the Stoker's flamethrower under her pistol, the AR-59 Suppressor's silenced
 * shot, and the One-Two's grenade as the look of C's in flight. Each is used only when this profile owns the weapon
 * (the game's HasCatalogueItem by mixId, asked each second until it answers, as Hina does); until then, or not owned:
 * no underbarrel, her unsilenced shot, and C's grenades go straight onto their enemy. */
enum { OWN_ONETWO, OWN_ARBITRATOR, OWN_STOKER, OWN_AR59, OWNS };
static const struct { uint32_t mix; const char* name; } kOwn[OWNS] = {
    {0xCC625481u, "AR/GL-21 One-Two"}, {0x57E616A0u, "AR-11 Arbitrator"}, {0x77E1231Du, "SMG/FLAM-34 Stoker"}, {0x9D947EFAu, "AR-59 Suppressor"}};
static int g_own[OWNS] = {-1, -1, -1, -1};   /* -1 not known yet, 0 not owned, 1 owned */
static void PremiumFrame(void)
{
    static double nextAsk;
    static unsigned tries;
    if (g_own[0] >= 0 || g_now < nextAsk) return;
    nextAsk = g_now + 1;
    tries++;
    HfFn_HasCatalogueItem has = hf_fn_HasCatalogueItem(self);
    void* progression = hf_global_Progression(self);
    /* HellForge does not hand it out where it moved the function's fields: the code's shape is compared (Hina's pin) */
    static const uint8_t kHas[36] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x85, 0xd2, 0x74, 0x26, 0x44, 0x8b, 0x81, 0xe0, 0x1c,
                                     0x00, 0x00, 0x33, 0xc0, 0x45, 0x85, 0xc0, 0x74, 0x18, 0x4c, 0x8d, 0x89, 0xe4, 0x9c, 0x0b, 0x00, 0x41, 0x39};
    uint8_t live[36];
    if (!has && game && ReadAt(game + 0x136FB40, live, sizeof live))
    {
        int differs = 0;
        for (int k = 0; k < 36 && !differs; k++)
            if (!(k >= 16 && k <= 19) && !(k >= 30 && k <= 33) && live[k] != kHas[k]) differs = k + 1;
        if (!differs) has = (HfFn_HasCatalogueItem)(game + 0x136FB40);
    }
    if (!has || !progression)
    {
        if (tries == 1 || tries == 30) Log("premium: ownership can't be read yet (asked each second): no premium weapon's parts until it can");
        return;
    }
    for (int i = 0; i < OWNS; i++) g_own[i] = has(progression, kOwn[i].mix) ? 1 : 0;
    Log("premium: owned One-Two %d, Arbitrator %d, Stoker %d, AR-59 Suppressor %d (1 yes); not owned: left out", g_own[0], g_own[1], g_own[2], g_own[3]);
}
static int Owns(int i) { return g_own[i] == 1; }
/* her options screen offers the premium underbarrels only to a profile that owns them (kb_op_choice_off) */
static int ChoiceOff(const char* row, int c)
{
    static const int kUnderOwn[5] = {-1, -1, OWN_ONETWO, OWN_ARBITRATOR, OWN_STOKER};
    return !strcmp(row, "pistol_underbarrel") && c >= 0 && c < 5 && kUnderOwn[c] >= 0 && !Owns(kUnderOwn[c]);
}
static const struct { uint64_t donor, package; const char* name; } kUnder[5] = {
    {0, 0, "none"},
    {HF_ENTITY_AR23_LIBERATOR, UINT64_C(0xDBD9381F9EA9788F), "laser sight"},
    {HF_ENTITY_ARGL21_ONETWO, UINT64_C(0x49F1972458F7CCEC), "the One-Two's grenade launcher"},
    {HF_ENTITY_AR11_ARBITRATOR, UINT64_C(0xF90A06C6E291692D), "the Arbitrator's shotgun"},
    {HF_ENTITY_SMGFLAM34_STOKER, UINT64_C(0xA275324AE43DFD50), "the Stoker's flamethrower"}};
#define LASER_RES UINT64_C(0x7441B048B94491FC)
#define DRUM_RES UINT64_C(0xE8DE5E95B9635C21)
#define LIBERATOR_PACKAGE UINT64_C(0xDBD9381F9EA9788F)
/* her pistol's sights: the optic attachments' units (HD2Runtime's attachment catalogue), found as items the same way */
static const struct { uint64_t unit; const char* name; } kSights[5] = {
    {0, "her iron sights"},
    {UINT64_C(0x5FED2A27977DD783), "the pistol reflex sight"},
    {UINT64_C(0xFA994CD576B2F912), "the reflex sight"},
    {UINT64_C(0xE478A2FB566C818A), "the holographic sight"},
    {UINT64_C(0x3D4D0E14458F4150), "the 2x tube red dot"}};
static uint32_t g_sightItem[5];
static uint64_t g_sightPkg[5];
static uint32_t g_laserItem, g_drumItem;
static int g_itemsLooked;
static void FindItems(void)
{
    uint32_t groups = 0;
    g_itemsLooked = 1;
    if (!game || !ReadAt(game + 0x348DA98, &groups, 4) || groups > 4096) { Log("her pistol: the attachment items can't be read"); return; }
    for (uint32_t g = 0; g < groups; g++)
    {
        uintptr_t gp = Pointer(game + 0x37C5B50 + 8ull * g), items;
        uint32_t count = 0;
        if (!gp || !(items = Pointer(gp)) || !ReadAt(gp + 8, &count, 4) || count > 100000) continue;
        for (uint32_t k = 0; k < count; k++)
        {
            uint8_t rec[0x58];
            if (!ReadAt(items + 0x58ull * k, rec, sizeof rec)) break;
            for (int o = 0; o + 8 <= 0x58; o += 4)
            {
                uint64_t v;
                memcpy(&v, rec + o, 8);
                if (v == LASER_RES && !g_laserItem) memcpy(&g_laserItem, rec + 8, 4);
                if (v == DRUM_RES && !g_drumItem) memcpy(&g_drumItem, rec + 8, 4);
                for (int q = 1; q < 5; q++)
                    if (v == kSights[q].unit && !g_sightItem[q]) memcpy(&g_sightItem[q], rec + 8, 4);
            }
        }
    }
    Log("her pistol: laser sight item %08x, drum item %08x, sight items %08x %08x %08x %08x (0: not found)", g_laserItem, g_drumItem,
        g_sightItem[1], g_sightItem[2], g_sightItem[3], g_sightItem[4]);
}
/* an attachment's model: in the package of a weapon whose default it is (Hina: a weapon's package holds its default
 * attachments' models); the first such weapon whose package HellForge can load */
#define ONE_ROWS 688u   /* the Equipment table's rows */
static uint64_t ItemDonor(uint32_t slot, uint32_t item, const char* what)
{
    uintptr_t root = game ? Pointer(game + 0x346BF98) : 0, table = root ? Pointer(root + 0xF12478 + 8u * 233u) : 0;
    for (uint32_t i = 0; table && item && i < ONE_ROWS; i++)
    {
        struct { uint64_t res; uint32_t record, zero; } row;
        uint32_t stride = 0;
        uint64_t pkg = 0;
        if (!ReadAt(table + 16u * i, &row, sizeof row)) break;
        const HfWeaponCustomization* c = row.res ? (const HfWeaponCustomization*)hf->component_record("WeaponCustomizationComponentData", row.res, &stride) : NULL;
        if (!c || stride < sizeof *c) continue;
        for (int k = 0; k < 10; k++)
            if (c->defaults[2 * k] == slot && c->defaults[2 * k + 1] == item && LoadoutPackage(row.res, &pkg) && hf->load_package(self, pkg))
            {
                Log("her pistol: %s's model from %016llx's package %016llx", what, (unsigned long long)row.res, (unsigned long long)pkg);
                return pkg;
            }
    }
    Log("her pistol: no weapon whose package loads has %s by default%s", what, slot == 1 ? ": the Liberator's package" : ": it may show without its model");
    return slot == 1 ? LIBERATOR_PACKAGE : 0;
}
#define SMG_DEFENDER_PACKAGE UINT64_C(0x0601A2F91EC178A9)
static uint64_t g_laserPkg;
static uint64_t g_kitPkg[10];
static int g_kitPkgs;
static void KitPkg(uint64_t pkg)
{
    for (int i = 0; i < g_kitPkgs; i++) if (g_kitPkg[i] == pkg) return;
    if (pkg && g_kitPkgs < (int)(sizeof g_kitPkg / sizeof g_kitPkg[0])) g_kitPkg[g_kitPkgs++] = pkg;
}
/* The switch to an underbarrel weapon: the weapon menu offers it through the weapon's function binding (the One-Two, the
 * Arbitrator and the Stoker bind function 11 on the left; HD2Runtime's fire-mode research), with a fourth fire-mode slot
 * (+156) and the fire-control block after it (+160), which their underbarrel items set (its attachment catalogue), and
 * WeaponCustomization +4852. A default underbarrel does not set them: the weapon's own data has them. So the donor's
 * WeaponData +156..+187 and +4852 on her pistol's; her own back without one. */
#define WD_FUNC_AT 156u
#define WD_FUNC_LEN 32u
static uint8_t g_wdBase[WD_FUNC_LEN];
static uint32_t g_wc4852Base;
static int g_wdSaved;
static void PistolFunctions(int u)
{
    uint32_t stride = 0, dstride = 0;
    uint8_t* wd = (uint8_t*)hf->component_record("WeaponDataComponentData", g_pistolRes, &stride);
    uint8_t* wc = (uint8_t*)hf->component_record("WeaponCustomizationComponentData", g_pistolRes, &dstride);
    if (!wd || stride < WD_FUNC_AT + WD_FUNC_LEN || !wc || dstride < 4856) { Log("her pistol: its WeaponData record was not found: no underbarrel switch"); return; }
    if (!g_wdSaved++) { memcpy(g_wdBase, wd + WD_FUNC_AT, WD_FUNC_LEN); memcpy(&g_wc4852Base, wc + 4852, 4); }
    memcpy(wd + WD_FUNC_AT, g_wdBase, WD_FUNC_LEN);
    memcpy(wc + 4852, &g_wc4852Base, 4);
    if (u < 2) return;
    const uint8_t* dwd = (const uint8_t*)hf->component_record("WeaponDataComponentData", kUnder[u].donor, &stride);
    const uint8_t* dwc = (const uint8_t*)hf->component_record("WeaponCustomizationComponentData", kUnder[u].donor, &dstride);
    if (!dwd || stride < WD_FUNC_AT + WD_FUNC_LEN || !dwc || dstride < 4856) { Log("her pistol: %s's WeaponData was not found: no underbarrel switch", kUnder[u].name); return; }
    uint32_t w[8], fn[2];
    memcpy(w, dwd + WD_FUNC_AT, sizeof w);
    memcpy(fn, wd + 184, sizeof fn);
    memcpy(wd + WD_FUNC_AT, dwd + WD_FUNC_AT, 184 - WD_FUNC_AT);   /* the fourth mode and the fire-control block */
    memcpy(wd + 184, dwd + 184, 4);                                 /* the left binding: the switch */
    memcpy(wc + 4852, dwc + 4852, 4);
    Log("her pistol: %s's switch: +156..+187 %08x %08x %08x %08x %08x %08x %08x %08x (her bindings were %u %u), +4852 %08x",
        kUnder[u].name, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], fn[0], fn[1], *(const uint32_t*)(dwc + 4852));
}
/* The game has no silencer among its muzzle attachments (HD2Runtime's catalogue: brakes, flash hiders, compensators
 * and chokes), so hers is a unit of this mod drawn as the muzzle unit (spawned at attach_muzzle without a muzzle
 * attachment), with WeaponData's suppressed flag. Her rate in all three rate slots: a single-shot weapon fires as fast
 * as its rate lets the trigger come back. Her own values back when off. */
static uint64_t g_muzzleBase;
static uint8_t g_suppressedBase;
static float g_rpmBase[3];
static int g_handlingSaved;
static void PistolHandling(HfWeaponCustomization* c)
{
    uint32_t ws = 0, ps = 0;
    uint8_t* wd = (uint8_t*)hf->component_record("WeaponDataComponentData", g_pistolRes, &ws);
    HfProjectileWeapon* pw = (HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", g_pistolRes, &ps);
    if (!g_handlingSaved++)
    {
        g_muzzleBase = c->muzzle_unit;
        if (wd && ws > 0x70) g_suppressedBase = wd[0x70];
        if (pw && ps >= sizeof *pw) memcpy(g_rpmBase, pw->fire_rate, sizeof g_rpmBase);
        Log("her pistol: the Defender's rate %.0f / %.0f / %.0f rpm, suppressed %u", (double)g_rpmBase[0], (double)g_rpmBase[1], (double)g_rpmBase[2], g_suppressedBase);
    }
    c->muzzle_unit = s_pistolSilencer ? PISTOL_SILENCER : g_muzzleBase;
    if (wd && ws > 0x70) wd[0x70] = s_pistolSilencer ? 1 : g_suppressedBase;
    if (pw && ps >= sizeof *pw)
        for (int k = 0; k < 3; k++) pw->fire_rate[k] = s_pistolRpm > 0 ? s_pistolRpm : g_rpmBase[k];
    if (pw && ps >= sizeof *pw)
    {
        /* her silencer: a suppressed weapon posts only its silenced firing sounds, and the Defender's record names none:
         * her shots were silent (played). The AR-59 Suppressor's sound (Yui's pick; packages/generated/loadout/
         * assault_rifle_whisper, loaded with hers) when this profile owns it (premium), else her own unsilenced ones (the
         * others' silenced sounds are not heard: the audio resource is the AR-59's or the P-2's) */
        static const struct { uint64_t res, pkg; const char* name; } kQuiet[] = {
            {HF_ENTITY_AR59_SUPPRESSOR, UINT64_C(0x4709331E1A3C3AC9), "the AR-59 Suppressor"}};
        static uint32_t silenced[3];
        static uint64_t quietPkg;
        static int keptFor = -2;
        if (keptFor != g_own[OWN_AR59])
        {
            keptFor = g_own[OWN_AR59];
            memset(silenced, 0, sizeof silenced);
            quietPkg = 0;
            const char* from = Owns(OWN_AR59) ? "none: her own unsilenced sounds" : "none: the AR-59 Suppressor is premium content this profile does not own (or not known yet)";
            for (size_t i = 0; i < 1 && Owns(OWN_AR59) && !silenced[2]; i++)
            {
                uint32_t qs = 0;
                const HfProjectileWeapon* q = (const HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", kQuiet[i].res, &qs);
                if (!q || qs < sizeof *q) continue;
                /* the AR-59 is suppressed through and through: its own firing sounds, where it names no silenced ones */
                int own = i == 0 && !q->silenced_fire_single_audio_event;
                if (!own && !q->silenced_fire_single_audio_event) continue;
                silenced[0] = own ? q->fire_loop_start_audio_event : q->silenced_fire_loop_start_audio_event;
                silenced[1] = own ? q->fire_loop_stop_audio_event : q->silenced_fire_loop_stop_audio_event;
                silenced[2] = own ? q->fire_single_audio_event : q->silenced_fire_single_audio_event;
                if (!silenced[2]) continue;
                quietPkg = kQuiet[i].pkg;
                from = kQuiet[i].name;
            }
            Log("her pistol: firing sounds %08x %08x %08x; silenced %08x %08x %08x (%s)", pw->fire_loop_start_audio_event,
                pw->fire_loop_stop_audio_event, pw->fire_single_audio_event, silenced[0], silenced[1], silenced[2], from);
        }
        if (s_pistolSilencer) KitPkg(quietPkg);
        /* unsilenced, the P-2's firing sounds (Yui's pick; the Defender's were not heard): the members HellForge's
         * sound_from copies, as Mostima's wand takes the Scorcher's (MIDI flag +0xED, +0xF0..+0x11B) */
        {
            static uint8_t p2[2][44];
            static int got = -1;
            if (got < 0)
            {
                uint32_t qs = 0;
                const uint8_t* q = (const uint8_t*)hf->component_record("ProjectileWeaponComponentData", HF_ENTITY_P2_PEACEMAKER, &qs);
                got = q && qs == ps;
                if (got) { p2[0][0] = q[237]; memcpy(p2[1], q + 240, 44); }
                Log("her pistol: the P-2's firing sounds %s", got ? "taken" : "not found: the Defender's stay");
            }
            if (got) { ((uint8_t*)pw)[237] = p2[0][0]; memcpy((uint8_t*)pw + 240, p2[1], 44); }
        }
        int none = !silenced[2];
        pw->silenced_fire_loop_start_audio_event = none ? pw->fire_loop_start_audio_event : silenced[0];
        pw->silenced_fire_loop_stop_audio_event = none ? pw->fire_loop_stop_audio_event : silenced[1];
        pw->silenced_fire_single_audio_event = none ? pw->fire_single_audio_event : silenced[2];
        pw->silenced = s_pistolSilencer ? 1 : 0;
        /* the sounds' banks: the P-2's and the AR-59's are in the mod's own package (loaded all session); the pistol's
         * LoadoutPackage audio resource names the one she fires with (a Stalwart copy's named the Stalwart's, and neither
         * firing sound was heard; with the AR-59's named, its was, played) */
        {
            uint32_t ls = 0, os = 0;
            HfLoadoutPackage* lp = (HfLoadoutPackage*)hf->component_record("LoadoutPackageComponentData", g_pistolRes, &ls);
            const HfLoadoutPackage* from = (const HfLoadoutPackage*)hf->component_record("LoadoutPackageComponentData",
                s_pistolSilencer && quietPkg ? HF_ENTITY_AR59_SUPPRESSOR : HF_ENTITY_P2_PEACEMAKER, &os);
            if (lp && ls >= sizeof *lp && from && os >= sizeof *from)
            {
                Log("her pistol: its audio resource %016llx, now %016llx (the %s's)", (unsigned long long)lp->audio_resource,
                    (unsigned long long)from->audio_resource, s_pistolSilencer && quietPkg ? "AR-59" : "P-2");
                lp->audio_resource = from->audio_resource;
            }
            else Log("her pistol: its or the donor's LoadoutPackage record was not found: its audio resource stays");
        }   /* posts the silenced events: with only WeaponData's flag set, no sound (played) */
    }
    Log("her pistol: %s, %.0f rpm", s_pistolSilencer ? "silenced" : "no silencer", (double)(s_pistolRpm > 0 ? s_pistolRpm : g_rpmBase[1]));
    /* her fire modes: semi-automatic first (her default), then automatic, then the rest the Defender has (its burst).
     * WeaponData +0x90, the mode slots (HD2Runtime's fire-mode research: 1 automatic, 2 semi-automatic) */
    if (wd && ws >= 0x9C)
    {
        static uint32_t base[3];
        static int saved;
        if (!saved++) memcpy(base, wd + 0x90, sizeof base);
        uint32_t m[3] = {2, 1, 0};
        for (int k = 0, n = 2; k < 3 && n < 3; k++) if (base[k] != 1 && base[k] != 2 && base[k]) m[n++] = base[k];
        memcpy(wd + 0x90, m, sizeof m);
        Log("her pistol: fire modes %u %u %u (the Defender's %u %u %u)", m[0], m[1], m[2], base[0], base[1], base[2]);
    }
    /* the two guns' switch on her pistol's free arm of the cross */
    if (wd && ws >= 0xC0 && g_bothRound && s_twoFire)
    {
        uint32_t l = 0, r = 0, ps = 0;
        memcpy(&l, wd + 0xB8, 4);
        memcpy(&r, wd + 0xBC, 4);
        uint8_t* pw = (uint8_t*)hf->component_record("ProjectileWeaponComponentData", g_pistolRes, &ps);
        int arm = l == 8 ? 0 : r == 8 ? 1 : !r ? 1 : !l ? 0 : -1;
        if (arm >= 0 && pw && ps >= 0x244)
        {
            uint32_t eight = 8;
            memcpy(wd + (arm ? 0xBC : 0xB8), &eight, 4);
            memcpy(pw + 0x240, &g_bothRound, 4);
            g_fnBound = arm ? 3 : 2;
            Log("her pistol: the cross's %s arm switches the two guns (its functions were left %u, right %u)", arm ? "right" : "left", l, r);
        }
        else Log("her pistol: no free arm of the cross (left %u, right %u): the two guns' switch stays on two_guns_fire_fn", l, r);
    }
}
static void PistolKit(void)
{
    uint32_t stride = 0;
    HfWeaponCustomization* c = (HfWeaponCustomization*)hf->component_record("WeaponCustomizationComponentData", g_pistolRes, &stride);
    g_kitPkgs = 0;
    if (!c || stride < sizeof *c) { Log("her pistol: its WeaponCustomization record was not found: no options"); return; }
    {
        /* the Defender's package (packages/generated/loadout/smg_defender, in HellForge's catalogue): its sounds. Its
         * LoadoutPackage record names another one, which HellForge does not load (played: silent shots) */
        KitPkg(SMG_DEFENDER_PACKAGE);
        KitPkg(UINT64_C(0x49F1972458F7CCEC));   /* the One-Two's (assault_rifle_grenadier): her grenades' look in flight */
        /* her grenades' blast and Handgun Rapid Fire's are the Eagle Airstrike's and the Orbital Precision Strike's: their
         * looks are in their stratagems' packages (eagle_airstrike, orbital_shell: HD2Runtime's attack catalogue), not loaded unless brought (Rapid
         * Fire's blast hurt and showed nothing, played) */
        KitPkg(UINT64_C(0x1E33CC1600FF38F3));
        KitPkg(UINT64_C(0xDBAE525060F06D70));
    }
    if (!g_itemsLooked && (s_pistolDrum || s_pistolUnder == 1 || s_pistolSight)) FindItems();
    uint32_t d[20];
    memcpy(d, g_pistolBase, sizeof d);
    int n = 0;
    while (n < 10 && (d[2 * n] || d[2 * n + 1])) n++;
    int u = s_pistolUnder < 0 || s_pistolUnder > 4 ? 0 : s_pistolUnder;
    static const int kUnderOwn[5] = {-1, -1, OWN_ONETWO, OWN_ARBITRATOR, OWN_STOKER};
    if (kUnderOwn[u] >= 0 && !Owns(kUnderOwn[u]))
    {
        Log("her pistol: %s is premium content this profile does not own%s: no underbarrel", kUnder[u].name, g_own[0] < 0 ? " (not known yet)" : "");
        u = 0;
    }
    c->underbarrel_entity = 0;
    PistolFunctions(u);
    {
        uint32_t us = 0;
        uint64_t* unit = (uint64_t*)hf->component_record("UnitComponentData", g_pistolRes, &us);
        if (unit && us >= 8) *unit = u == 1 ? PISTOL_LASER_UNIT : u == 4 ? PISTOL_FLAMER_UNIT : PISTOL_UNIT;
    }
    PistolHandling(c);
    if (u == 1 && g_laserItem && n < 10) { d[2 * n] = 1; d[2 * n + 1] = g_laserItem; n++; }
    else if (u >= 2)
    {
        const HfWeaponCustomization* dc = (const HfWeaponCustomization*)hf->component_record("WeaponCustomizationComponentData", kUnder[u].donor, &stride);
        if (dc && stride >= sizeof *dc)
        {
            for (int i = 0; i < 10 && n < 10; i++)
                if (dc->defaults[2 * i] == 1 && dc->defaults[2 * i + 1]) { d[2 * n] = 1; d[2 * n + 1] = dc->defaults[2 * i + 1]; n++; break; }
            c->underbarrel_entity = dc->underbarrel_entity;
        }
        else Log("her pistol: %s's record was not found", kUnder[u].name);
    }
    if (u == 1) { if (!g_laserPkg) g_laserPkg = ItemDonor(1, g_laserItem, "the laser sight"); KitPkg(g_laserPkg); }
    else if (u) KitPkg(kUnder[u].package);
    if (s_pistolDrum && g_drumItem && n < 10)
    {
        d[2 * n] = 5; d[2 * n + 1] = g_drumItem; n++;
        c->magazine_unit = 0;
        KitPkg(LIBERATOR_PACKAGE);
    }
    else c->magazine_unit = PISTOL_MAG;
    int o = s_pistolSight < 0 || s_pistolSight > 4 ? 0 : s_pistolSight;
    if (o && g_sightItem[o] && n < 10)
    {
        d[2 * n] = 2; d[2 * n + 1] = g_sightItem[o]; n++;
        if (!g_sightPkg[o]) g_sightPkg[o] = ItemDonor(2, g_sightItem[o], kSights[o].name);
        KitPkg(g_sightPkg[o]);
    }
    memcpy(c->defaults, d, sizeof d);
    Log("her pistol: underbarrel %s%s, %s magazine, %s%s", kUnder[u].name, c->underbarrel_entity ? " (its entity named)" : "",
        s_pistolDrum && g_drumItem ? "the Liberator's drum" : "her own", kSights[o].name, o && !g_sightItem[o] ? " (its item was not found: her iron sights)" : "");
}
static int KitPackages(void)
{
    int all = HF_PACKAGE_RESIDENT;
    for (int i = 0; i < g_kitPkgs; i++)
    {
        int st = hf->load_package(self, g_kitPkg[i]);
        if (st == HF_PACKAGE_LOADING) all = HF_PACKAGE_LOADING;
        else if (st != HF_PACKAGE_RESIDENT) { Log("her pistol: an attachment's package %016llx was refused: it may show without its model", (unsigned long long)g_kitPkg[i]); g_kitPkg[i--] = g_kitPkg[--g_kitPkgs]; }
    }
    return all;
}

static void CPress(void)
{
    if (g_c != C_IDLE) return;
    if (g_cLeft > 0) { Log("C: %.0f s of cooldown left", g_cLeft); return; }
    if (!WieldReady()) { Log("C: off (the game's code is not the reviewed one)"); return; }
    static int told;
    if (!told++) Log("C: the game has the P-2 %d, her pistol %d, her sidearm (%016llx) %d (1 yes, 0 no, -1 unknown: the kit base's spawn check)",
                     EntityLoaded(HF_ENTITY_P2_PEACEMAKER), EntityLoaded(g_pistolRes), (unsigned long long)g_secRes, EntityLoaded(g_secRes));
    if (IsPistol(g_heldRes)) { g_c = C_FIRE; g_cFired = 0; g_cAt = g_now; return; }
    if (PistolOnHer())
    {
        WieldAsk(KB_SLOT_SUPPORT, "her pistol in hand");
        g_c = C_DRAW;
        g_cAt = g_now + 3;
        return;
    }
    if (!g_pistolRes)
    {
        if (!g_secRes) { Log("C: she has no sidearm"); return; }
        WieldAsk(KB_SLOT_SECONDARY, "her pistol in hand");
        g_c = C_DRAW;
        g_cAt = g_now + 3;
        return;
    }
    PistolKit();
    g_c = C_PACKAGE;
    g_cAt = g_now + 8;
}
/* her grenades' enemy, Vector's Aim: the living enemy whose body the aim ray (the game camera's, where the reticle is)
 * meets first, or, when it meets a part that is no enemy of its own (a big enemy's plate), the living enemy nearest that
 * point; else the living enemy nearest the reticle within 10 degrees and 80 m, in sight. All three go on it (Yui), stuck
 * where the reticle met it, as they are thrown: waiting for their flight to end, nothing stuck (played). Living: health
 * and a navigation record (Voymastina's test: a corpse keeps health). None there, no grenades. */
static uint32_t g_cFoe;
static float g_cFoeAt[3];
static int AimDirect(const float cam[3], const float fwd[3], float range, float at[3], uint32_t* target)
{
    uint32_t id;
    if (!WorldId(&id)) return 0;
    uint32_t me = UnitOf(atomic_load(&g_avatar));
    uint8_t hits[16 * 44];
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, cam, fwd, range, 2, 1, 0, 0x80000009u, me, hits, 16);
    if (n > 16) n = 16;
    uint8_t used[16] = {0};
    float part = -1;
    for (uint32_t step = 0; step < n; step++)
    {
        int b = -1;
        float bd = range + 1;
        for (uint32_t i = 0; i < n; i++)
        {
            float d;
            memcpy(&d, hits + 44u * i + 24, 4);
            if (!used[i] && isfinite(d) && d < bd) { bd = d; b = (int)i; }
        }
        if (b < 0) break;
        used[b] = 1;
        uint32_t hu = Word(hits + 44u * b + 28);
        if (bd < 1.2f || (hu && hu == me)) continue;
        uint32_t filt = ActorFilter(Word(hits + 44u * b + 32), hu);
        if (filt == FILTER_FOLIAGE || (hu && (filt == 0x236122F0u || filt == 0xD5B33D56u))) continue;
        if (!hu) break;                                        /* the world: nothing behind it counts */
        for (int k = 0; k < FOES; k++)
            if (g_foe[k] && UnitOf(g_foe[k]) == hu && FoeLiving(g_foe[k]))
            {
                *target = g_foe[k];
                for (int j = 0; j < 3; j++) at[j] = cam[j] + fwd[j] * bd;
                return 1;
            }
        if (part < 0) part = bd;
    }
    if (part < 0) return 0;
    float p[3], q[3], best = 12.0f * 12.0f;
    for (int j = 0; j < 3; j++) p[j] = cam[j] + fwd[j] * part;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        if (!e || !TargetPos(e, g_foeRes[k], q) || Dist2(q, p) >= best || !FoeLiving(e)) continue;
        best = Dist2(q, p); *target = e;
    }
    if (!*target) return 0;
    memcpy(at, p, 12);
    return 2;
}
static int PickFoe(void)
{
    float cam[3], fwd[3], q[3];
    int fp = 0;
    uint32_t t = 0;
    g_cFoe = 0;
    if (!View(cam, fwd, &fp)) return 0;
    if (AimDirect(cam, fwd, 80, g_cFoeAt, &t)) { g_cFoe = t; return 1; }
    float bestOff = 10;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        float d, o;
        if (!e || !TargetPos(e, g_foeRes[k], q) || (o = Off(cam, fwd, q, &d)) >= bestOff || d > 80) continue;
        if (!FoeLiving(e) || !InSight(cam, fwd, q, e)) continue;
        bestOff = o; t = e; memcpy(g_cFoeAt, q, 12); g_cFoeAt[2] += 0.8f;
    }
    g_cFoe = t;
    return t != 0;
}
static void Throw(int k)
{
    float pos[3], aim[3], cam[3], fwd[3];
    int fp = 0;
    if (!g_grenType || !g_cFoe || !PlayerPose(pos, aim) || !View(cam, fwd, &fp)) return;
    float spread[3] = {0, 0.25f, -0.25f};   /* the three side by side on it */
    float side[3] = {-fwd[1], fwd[0], 0}, sn = sqrtf(side[0] * side[0] + side[1] * side[1]);
    float t[3];
    for (int j = 0; j < 3; j++) t[j] = g_cFoeAt[j] + (sn > 0.1f ? side[j] / sn * spread[k % 3] : 0);
    float at[3] = {pos[0] + fwd[0] * 1.6f, pos[1] + fwd[1] * 1.6f, pos[2] + 1.45f}, dir[3] = {t[0] - at[0], t[1] - at[1], t[2] - at[2]};
    float n = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!(n > 0.5f)) return;
    for (int j = 0; j < 3; j++) dir[j] /= n;
    dir[2] += 0.04f * n / 20;   /* a little over, for its drop */
    if (Owns(OWN_ONETWO)) Act("her grenade", KbShot(g_grenType, at, dir));   /* its look; the charge is set here */
    PlantOn(g_cFoe, t);
}
static void CFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    if (g_c == C_IDLE) return;
    if (!g_alive || !InventoryRecord(me)) { CAbort("she is down or gone"); return; }
    switch (g_c)
    {
    case C_PACKAGE:
    {
        int st = EntityReady(g_pistolRes), kit = KitPackages();
        if (st == HF_PACKAGE_LOADING || kit == HF_PACKAGE_LOADING) { if (g_now > g_cAt) CAbort("her pistol's packages did not load"); break; }
        if (st != HF_PACKAGE_RESIDENT) { CAbort("her pistol cannot be had (its package was refused)"); break; }
        if (!(g_cNew = SpawnNear(g_pistolRes, "her pistol"))) { CAbort("no pistol came"); break; }
        g_c = C_SPAWNED;
        g_cAt = g_now + SPAWN_WAIT;
        g_cFrame = g_frame;
        break;
    }
    case C_SPAWNED:
        if (g_frame < g_cFrame + 2 || (ResOfWield(g_cNew) != g_pistolRes && g_now < g_cAt)) break;
        if (ResOfWield(g_cNew) != g_pistolRes) { CAbort("the pistol does not read as one"); break; }
        {
            uint32_t slots[3] = {0};
            uintptr_t rec = InventoryRecord(me);
            uint32_t old = rec && ReadAt(rec, slots, sizeof slots) ? slots[2] : 0;
            /* in her hands: put away first (her primary drawn), so the game stows the Iron Horus as on any switch; a
             * support weapon dropped while held left the shield up with only its stowing played */
            static uint32_t awayFrom;
            if (old && old == g_heldEntity && slots[0] && awayFrom != old)
            {
                awayFrom = old;
                WieldAsk(KB_SLOT_PRIMARY, "her primary, putting her support weapon away");
                g_cAt = g_now + 1.5;
                break;
            }
            if (old && old == g_heldEntity && g_now < g_cAt) break;
            awayFrom = 0;
            g_oldSupE = old;
            g_oldSupRes = old ? ResOfWield(old) : 0;
            WieldTake(me, g_cNew, KB_SLOT_SUPPORT);   /* drops her support weapon where she stands: it can be picked up */
            Own(0, g_cNew);
            if (old) Log("C: her support weapon %016llx (%u) dropped", (unsigned long long)g_oldSupRes, old);
        }
        WieldAsk(KB_SLOT_SUPPORT, "her pistol in hand");
        Log("C: her pistol in hand (%u)", g_cNew);
        g_c = C_DRAW;
        g_cAt = g_now + 3;
        break;
    case C_DRAW:
        /* a spawned weapon comes with an empty magazine (played): filled once it is in hand, when the magazine map has it */
        if (IsPistol(g_heldRes) && g_cNew && g_heldEntity == g_cNew) { FillUp(g_cNew); Log("C: her pistol filled (%d rounds)", GunRounds(g_cNew)); g_cNew = 0; }
        if (IsPistol(g_heldRes)) { g_c = C_FIRE; g_cFired = 0; g_cAt = g_now + 0.3; break; }
        if (g_now > g_cAt) CAbort("her pistol did not come to hand");
        break;
    case C_FIRE:
        if (g_now < g_cAt) break;
        if (!g_cFired)
        {
            /* Suppression Attacks: C reloads her at once, and her next hit sets off a blast */
            int cap = MagCapacity(g_heldEntity), have = GunRounds(g_heldEntity);
            if (cap > have && have >= 0) MagAdd(g_heldEntity, cap - have);
            g_firstShotBlast = 1;
            g_cLeft = s_cCd;
            g_cCasts++;
            if (!PickFoe()) { Log("C: no living enemy at the reticle: no grenades"); g_c = C_IDLE; break; }
            Log("C: three grenades on enemy %u", g_cFoe);
        }
        Throw(g_cFired++);
        g_grenScanUntil = g_now + 1.5;
        g_cAt = g_now + 0.15;
        if (g_cFired >= 3) g_c = C_IDLE;
        break;
    default: g_c = C_IDLE;
    }
}

/* the swap key: her own support weapon and backpack back, the pistol and the Iron Horus gone. The support weapon C
 * dropped is taken back while it is still there; otherwise a new one comes */
enum { B_IDLE, B_PACKAGE, B_SPAWNED };
static int g_b;
static uint32_t g_bSide, g_bPack;
static int g_bSideNew;
static double g_bAt, g_bUntil, g_bSwitch;
static uint64_t g_bFrame;
static void BPress(void)
{
    if (g_b != B_IDLE || g_c != C_IDLE || (g_x != X_IDLE && g_x != X_MODE)) return;
    if (g_x == X_MODE) XAbort("put away");
    int side = PistolOnHer() != 0, pack = HorusOnBack() != 0;
    if (!side && !pack) { Log("swap: neither her pistol nor the Iron Horus is on her"); return; }
    if (pack) Drop(0, "the Iron Horus is put away");
    g_bSide = g_bPack = 0;
    g_bSideNew = 0;
    g_bSwitch = 0;
    g_b = B_PACKAGE;
    g_bAt = g_now + 8;
}
static void BFrame(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[4] = {0};
    uintptr_t rec = InventoryRecord(me);
    if (g_b == B_IDLE) return;
    if (!g_alive || !rec || !ReadAt(rec, slots, sizeof slots)) { g_b = B_IDLE; Log("swap: stopped (she is down or gone)"); return; }
    uint32_t pistol = PistolOnHer(), horus = HorusOnBack();
    if (g_b == B_PACKAGE)
    {
        int there = pistol && g_oldSupE && g_oldSupRes && ResOfWield(g_oldSupE) == g_oldSupRes;
        int a = pistol && g_oldSupRes && !there ? EntityReady(g_oldSupRes) : HF_PACKAGE_RESIDENT;
        int b = horus && g_oldPackRes ? EntityReady(g_oldPackRes) : HF_PACKAGE_RESIDENT;
        if (a == HF_PACKAGE_LOADING || b == HF_PACKAGE_LOADING) { if (g_now > g_bAt) { g_b = B_IDLE; Log("swap: stopped (a package did not load)"); } return; }
        if (there) g_bSide = g_oldSupE;
        else if (pistol && g_oldSupRes && a == HF_PACKAGE_RESIDENT) { g_bSide = SpawnNear(g_oldSupRes, "her support weapon"); g_bSideNew = 1; }
        else if (pistol && g_oldSupRes) Log("swap: her support weapon %016llx cannot be had (%d)", (unsigned long long)g_oldSupRes, a);
        if (horus && g_oldPackRes && b == HF_PACKAGE_RESIDENT) g_bPack = SpawnNear(g_oldPackRes, "her backpack");
        g_b = B_SPAWNED;
        g_bFrame = g_frame;
        g_bAt = g_now;
        g_bUntil = g_now + SPAWN_WAIT;
        return;
    }
    if (g_frame < g_bFrame + 2) return;
    int sideOk = g_bSide && ResOfWield(g_bSide) == g_oldSupRes, packOk = g_bPack && ResOfWield(g_bPack) == g_oldPackRes;
    if (g_now < g_bUntil && ((pistol && g_bSide && !sideOk) || (horus && g_bPack && !packOk))) return;
    if (pistol)
    {
        /* out of her hands first: a gun removed while in her hand crashes the game (played twice, at game.dll+0x198B7B1,
         * with the weapon-event entity already another's: her grenades). So her primary is always drawn, and the pistol
         * goes once neither the weapon event nor her inventory's held item (+0x10) names it, 0.8 s at least */
        uint32_t held = 0;
        if (!ReadAt(rec + 0x10, &held, 4)) held = 0;
        if (!g_bSwitch)
        {
            g_bSwitch = g_now;
            WieldAsk(KB_SLOT_PRIMARY, "her primary, her pistol put away");
            Log("swap: her pistol %u; in hand by the weapon event %u, by her inventory %u", pistol, g_heldEntity, held);
        }
        int inHand = g_heldEntity == pistol || held == pistol;
        if (g_now < g_bSwitch + 0.8 || (inHand && g_now < g_bSwitch + 3)) return;
        if (inHand) { Log("swap: her pistol stays (still in her hand after 3 s: no primary to draw?)"); pistol = 0; }
    }
    if (pistol)
    {
        if (sideOk) { WieldTake(me, g_bSide, KB_SLOT_SUPPORT); if (g_bSideNew) FillUp(g_bSide); }
        else WieldDrop(me, pistol, 0x8);
        if (atomic_load(&g_zWeapon) == pistol) ZOff("her pistol is put away");
        Log("swap: her pistol (%u) goes; in hand now: %u", pistol, g_heldEntity);
        Gone(pistol);
        g_ownE[0] = 0;
        g_oldSupE = 0;
        if (g_bSide && !sideOk) Log("swap: her support weapon (%u) did not read as one in %.1f s", g_bSide, SPAWN_WAIT);
    }
    if (horus)
    {
        if (packOk) WieldTake(me, g_bPack, KB_SLOT_BACKPACK);
        else WieldDrop(me, horus, 0x0C);
        Log("swap: the Iron Horus (%u) goes", horus);
        Gone(horus);
        g_ownE[1] = 0;
    }
    Log("swap: her %s back%s%s", pistol && horus ? "support weapon and backpack" : pistol ? "support weapon" : "backpack",
        pistol && sideOk && !g_bSideNew ? " (the one she dropped)" : "",
        (pistol && !sideOk) || (horus && !packOk) ? " (one she had none of, or that could not be had, is just gone)" : "");
    g_b = B_IDLE;
}

/* the last enemies killed: a corpse keeps its health record and still takes hits, so a stray round makes it her last target */
#define KILLED 64
static uint32_t g_killed[KILLED];
static unsigned g_killedNext;
static int Killed(uint32_t e) { for (int i = 0; i < KILLED; i++) if (g_killed[i] == e) return 1; return 0; }
/* where on her last target her last hit struck, kept in its body's own frame so that it moves and turns with it. A
 * strider's middle is the air between its legs, and a blast there dealt a War or a Factory Strider nothing. */
static uint32_t g_struckOn;
static float g_struckAt[3], g_struckPos[3];
static void StruckFrame(void)
{
    if (!g_lastTarget || !memcmp(g_struckPos, g_lastPos, 12)) return;
    memcpy(g_struckPos, g_lastPos, 12);
    uint32_t unit = UnitOf(g_lastTarget);
    const float* m = unit && kb_offCopyReady && KbOffLive(unit) ? kb_offWorldPose(unit, 0) : NULL;
    g_struckOn = 0;
    if (!m) return;
    for (int a = 0; a < 3; a++) g_struckAt[a] = (g_struckPos[0] - m[12]) * m[4 * a] + (g_struckPos[1] - m[13]) * m[4 * a + 1] + (g_struckPos[2] - m[14]) * m[4 * a + 2];
    g_struckOn = g_lastTarget;
}
static int StruckPlace(float p[3])
{
    uint32_t unit = g_struckOn && g_struckOn == g_lastTarget ? UnitOf(g_lastTarget) : 0;
    const float* m = unit && kb_offCopyReady && KbOffLive(unit) ? kb_offWorldPose(unit, 0) : NULL;
    if (!m) return 0;
    for (int k = 0; k < 3; k++) p[k] = m[12 + k] + g_struckAt[0] * m[k] + g_struckAt[1] * m[4 + k] + g_struckAt[2] * m[8 + k];
    return isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]);
}
/* where Handgun Rapid Fire's blast goes: where her last hit struck her last target, or, when that one is dead (her last rounds often kill
 * it), the living enemy nearest where she last hit, within 12 m. The enemy, 0 none. */
static uint32_t RapidFireTarget(float p[3])
{
    if (g_lastTarget && !Killed(g_lastTarget) && Alive(g_lastTarget) && (StruckPlace(p) || TargetPos(g_lastTarget, 0, p))) return g_lastTarget;
    uint32_t found = 0;
    float best = 12 * 12, q[3];
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        if (!e || e == g_lastTarget || Killed(e) || !TargetPos(e, g_foeRes[k], q) || Dist2(q, g_lastPos) >= best || !Alive(e)) continue;
        best = Dist2(q, g_lastPos);
        found = e;
        memcpy(p, q, 12);
    }
    return found;
}
/* Handgun Rapid Fire (Assault): her magazine emptied (a reload's too: it throws the rest away) sets off a blast on the
 * enemy above, when she hit one in the last 10 s. What she
 * holds is read from her inventory (the weapon event's entity goes stale after a grenade), its kind first, as a removed
 * gun's rounds read crashes. */
/* what a blast did, for the log: its enemy's health and its parts' (enemies.md, "Instance") before it and 0.4 s after */
static struct { uint32_t on; double at; int32_t health, part[38]; } g_blastWas;
static int BlastRead(uint32_t e, int32_t* health, int32_t part[38])
{
    uintptr_t rec = HealthRec(e);
    return rec && ReadAt(rec + 0x14, health, 4) && ReadAt(rec + 0xF8, part, 38 * 4);
}
static void BlastSaid(void)
{
    int32_t health = 0, part[38];
    char parts[160] = "";
    int at = 0;
    if (!g_blastWas.on || g_now < g_blastWas.at) return;
    uint32_t e = g_blastWas.on;
    g_blastWas.on = 0;
    if (!BlastRead(e, &health, part)) { Log("Handgun Rapid Fire: enemy %u is gone after the blast", e); return; }
    for (int i = 0; i < 38 && at < 130; i++)
        if (part[i] != g_blastWas.part[i]) at += snprintf(parts + at, sizeof parts - (size_t)at, "%s%d: %d to %d", at ? ", " : "; parts ", i, g_blastWas.part[i], part[i]);
    Log("Handgun Rapid Fire: the blast on enemy %u (%016llx): health %d to %d%s", e, (unsigned long long)ResOfWield(e), g_blastWas.health, health, parts);
}
static int g_lastMag = -1;
static uint32_t g_lastMagOf;
static void RapidFireFrame(void)
{
    StruckFrame();
    BlastSaid();
    uint32_t me = atomic_load(&g_avatar), w = 0;
    uintptr_t rec = me ? InventoryRecord(me) : 0;
    if (!rec || !ReadAt(rec + 0x10, &w, 4) || !w || !ResOf(w)) w = g_heldEntity;
    int n = w && ResOf(w) ? GunRounds(w) : -1;
    if (w != g_lastMagOf) { g_lastMagOf = w; g_lastMag = n; return; }
    if (g_lastMag > 0 && n == 0)
    {
        static unsigned told;
        const char* no = g_defense ? "she is in Guard" : !g_hrfBlast ? "no blast made" : !g_lastTarget ? "no enemy hit yet"
                       : g_now - g_lastAt > 10 ? "no hit in the last 10 s" : NULL;
        float p[3];
        uint32_t on = no ? 0 : RapidFireTarget(p);
        if (!no && !on) no = "her last target is dead and no other is near it";
        if (no) { if (told++ < 20) Log("Handgun Rapid Fire: her magazine is empty, no blast (%s)", no); }
        else
        {
            g_blastWas.on = BlastRead(on, &g_blastWas.health, g_blastWas.part) ? on : 0;
            g_blastWas.at = g_now + 0.4;
            KbOwn(p);
            Act("Handgun Rapid Fire", KbBlast(g_hrfBlast, p));
            if (told++ < 60) Log("Handgun Rapid Fire: her magazine is empty: a blast on enemy %u%s", on, on == g_lastTarget ? "" : " (the nearest: her last target is dead)");
        }
    }
    g_lastMag = n;
}

/* the round of what she holds (her charges on the ground go off as one passes them) */
static void HerRound(void)
{
    if (g_heldRes == g_herRoundOf) return;
    g_herRoundOf = g_heldRes;
    g_herRound = 0;
    HfField pf = HF_FIELD(ProjectileWeapon, projectile), rf = HF_FIELD(WeaponRounds, primary_projectile);
    HfLiveValue lv;
    if (!g_heldRes) return;
    if (hf->get_live(self, g_heldRes, &rf, &lv) && lv.now.number > 0) g_herRound = (uint32_t)lv.now.number;
    else if (hf->get_live(self, g_heldRes, &pf, &lv) && lv.now.number > 0) g_herRound = (uint32_t)lv.now.number;
}

/* every weapon in one hand while she acts (Destroyer's way, docs/research/one-handed.md): the Equipment table's
 * two-handed records (+0xC4 0x00010000) become one-handed for the mission, and go back at its end. Her pistol keeps
 * its own record, two-handed. */
#define ONE_RECORDS 1024u
static struct { uint32_t record, grip; } g_oneChanged[ONE_RECORDS];
static int g_oneChangedN;
static int IsWeapon(uint64_t res)
{
    uint32_t stride = 0;
    return hf->component_record("ProjectileWeaponComponentData", res, &stride) || hf->component_record("BeamWeaponComponentData", res, &stride) ||
           hf->component_record("ArcWeaponComponentData", res, &stride) || hf->component_record("SprayWeaponComponentData", res, &stride);
}
static void AllOneHanded(int on)
{
    uintptr_t root = game ? Pointer(game + 0x346BF98) : 0, table = root ? Pointer(root + 0xF12478 + 8u * 233u) : 0;
    if (!table) { if (on) Log("one-handed: the Equipment table is not there"); return; }
    if (!on)
    {
        int back = 0;
        for (int i = 0; i < g_oneChangedN; i++)
        {
            uintptr_t at = table + 11008u + (uintptr_t)g_oneChanged[i].record * 232u;
            uint32_t flags = 0x00010000u, grip = g_oneChanged[i].grip;
            back += !hf->write(at + 0xC4, &flags, 4) && !hf->write(at + 0xC0, &grip, 4);
        }
        if (g_oneChangedN) Log("one-handed: %d weapon record(s) back to two-handed", back);
        g_oneChangedN = 0;
        return;
    }
    static uint8_t seen[ONE_RECORDS];
    int weapons = 0, known = 0, gl = 0;
    memset(seen, 0, sizeof seen);
    for (uint32_t i = 0; i < ONE_ROWS; i++)
    {
        struct { uint64_t res; uint32_t record, zero; } row;
        uint32_t flags = 0, grip = 0;
        if (!ReadAt(table + 16u * i, &row, sizeof row)) break;
        if (!row.res || row.record >= ONE_RECORDS || seen[row.record] || !IsWeapon(row.res)) continue;
        seen[row.record] = 1;
        weapons++;
        uintptr_t at = table + 11008u + (uintptr_t)row.record * 232u;
        int ok = ReadAt(at + 0xC4, &flags, 4) && ReadAt(at + 0xC0, &grip, 4) && (flags == 0x00010000u || flags == 0x00010001u) && grip < 4096;
        known += ok;
        if (row.res == HF_ENTITY_GL21_GRENADE_LAUNCHER) gl = ok;
    }
    if (weapons < 50 || known * 10 < weapons * 7 || !gl)
    {
        Log("one-handed: the Equipment table does not read as the one reviewed (%d weapon rows, %d known): nothing changed", weapons, known);
        return;
    }
    memset(seen, 0, sizeof seen);
    g_oneChangedN = 0;
    for (uint32_t i = 0; i < ONE_ROWS && g_oneChangedN < (int)ONE_RECORDS; i++)
    {
        struct { uint64_t res; uint32_t record, zero; } row;
        if (!ReadAt(table + 16u * i, &row, sizeof row)) break;
        if (!row.res || row.record >= ONE_RECORDS || seen[row.record] || !IsWeapon(row.res)) continue;
        seen[row.record] = 1;
        uintptr_t at = table + 11008u + (uintptr_t)row.record * 232u;
        uint32_t flags = 0, grip = 0, one = 0x00010001u, pose = (uint32_t)s_oneHandGrip;
        if (!ReadAt(at + 0xC4, &flags, 4) || flags != 0x00010000u || !ReadAt(at + 0xC0, &grip, 4)) continue;
        if (!pose) pose = grip;
        if (hf->write(at + 0xC4, &one, 4) || hf->write(at + 0xC0, &pose, 4)) continue;
        g_oneChanged[g_oneChangedN].record = row.record;
        g_oneChanged[g_oneChangedN++].grip = grip;
    }
    Log("one-handed: %d two-handed weapon record(s) made one-handed (grip %d)", g_oneChangedN, s_oneHandGrip);
}
/* an entity's record in the game's Equipment table (every weapon's, its package loaded or not), or 0 */
static uintptr_t EquipmentTableRecord(uint64_t res)
{
    uintptr_t root = game ? Pointer(game + 0x346BF98) : 0, table = root ? Pointer(root + 0xF12478 + 8u * 233u) : 0;
    for (uint32_t i = 0; table && res && i < 688u; i++)
    {
        struct { uint64_t res; uint32_t record, zero; } row;
        if (!ReadAt(table + 16u * i, &row, sizeof row)) break;
        if (row.res == res && row.record < 1024u) return table + 11008u + (uintptr_t)row.record * 232u;
    }
    return 0;
}
/* her sidearm held two-handed for the mission (its Equipment table record, +0xC4 bit 0 off), so the Iron Horus stays
 * stowed while she holds it: Assault. The record is the pistol's own, shared by every copy of it: put back when she
 * changes sidearms and at the mission's end. */
static uint32_t g_secRecord, g_secFlags;
static int g_secChanged;
static void SidearmBack(void)
{
    uintptr_t root = game ? Pointer(game + 0x346BF98) : 0, table = root ? Pointer(root + 0xF12478 + 8u * 233u) : 0;
    if (g_secChanged && table) hf->write(table + 11008u + (uintptr_t)g_secRecord * 232u + 0xC4, &g_secFlags, 4);
    g_secChanged = 0;
    g_oneCached = 0;
}
static void SidearmTwoHanded(uint64_t res)
{
    SidearmBack();
    uintptr_t root = game ? Pointer(game + 0x346BF98) : 0, table = root ? Pointer(root + 0xF12478 + 8u * 233u) : 0;
    for (uint32_t i = 0; table && res && i < ONE_ROWS; i++)
    {
        struct { uint64_t res; uint32_t record, zero; } row;
        uint32_t flags = 0, two = 0x00010000u;
        if (!ReadAt(table + 16u * i, &row, sizeof row)) break;
        if (row.res != res || row.record >= ONE_RECORDS) continue;
        uintptr_t at = table + 11008u + (uintptr_t)row.record * 232u + 0xC4;
        if (!ReadAt(at, &flags, 4) || (flags & ~1u) != 0x00010000u) break;
        if (flags != two && !hf->write(at, &two, 4)) { g_secRecord = row.record; g_secFlags = flags; g_secChanged = 1; }
        g_oneCached = 0;
        Log("C: her sidearm %016llx is held two-handed (the shield stays stowed)", (unsigned long long)res);
        return;
    }
    if (res) Log("C: her sidearm %016llx was not found in the Equipment table: it may raise the shield", (unsigned long long)res);
}
/* her pistol in the P-2's grip (+0xC0), which picks the Helldiver's stance and her run and walk: the Stalwart's
 * record it is a copy of gives the machine gun's. Read from the Equipment table once it holds her pistol: at the
 * pistol's ready event its record is not there yet. The words that differ are logged, to tell what else it decides. */
static int g_gripDone;
static void PistolGripFrame(void)
{
    if (g_gripDone || !g_pistolRes || g_frame % 30) return;
    uintptr_t mine = EquipmentTableRecord(g_pistolRes), p2 = EquipmentTableRecord(HF_ENTITY_P2_PEACEMAKER);
    uint32_t a[58], b[58];
    if (!mine || !p2 || !ReadAt(mine, a, sizeof a) || !ReadAt(p2, b, sizeof b)) return;
    g_gripDone = 1;
    char diff[480] = "";
    for (int i = 0; i < 58; i++)
        if (a[i] != b[i] && strlen(diff) < sizeof diff - 32) snprintf(diff + strlen(diff), sizeof diff - strlen(diff), " +%02X %08x/%08x", i * 4, a[i], b[i]);
    /* the record must be her pistol's own: one shared with the real Stalwart would change every Stalwart's grip */
    if (mine == EquipmentTableRecord(HF_ENTITY_M105_STALWART))
    {
        Log("C: her pistol shares the Stalwart's Equipment record: its grip is left as it is (differs from the P-2's at:%s)", diff[0] ? diff : " nothing");
        return;
    }
    int ok = a[0xC0 / 4] == b[0xC0 / 4] || hf->write(mine + 0xC0, &b[0xC0 / 4], 4) == 0;
    Log("C: her pistol's Equipment record (hers/P-2's):%s; %s", diff[0] ? diff : " the same",
        ok ? "the P-2's grip taken (her stance, run and walk are a pistol's from her next draw)" : "the P-2's grip could not be written");
}
static void SidearmFrame(void)
{
    /* her pistol (in her support slot) while she has it, else her own sidearm */
    uint32_t slots[2] = {0};
    uintptr_t rec = InventoryRecord(atomic_load(&g_avatar));
    uint64_t res = PistolOnHer() ? g_pistolRes : rec && ReadAt(rec, slots, sizeof slots) && slots[1] ? ResOfWield(slots[1]) : 0;
    if (!res || res == g_secRes) return;
    g_secRes = res;
    if (g_pistolRes && res != g_pistolRes) { SidearmBack(); return; }   /* her own sidearm stays one-handed: the shield comes up */
    if (g_pistolOne) { SidearmBack(); Log("C: her pistol one-handed, the Iron Horus up"); return; }
    SidearmTwoHanded(res);
}
/* The game's backpack function key, as the game reads it (whatever the player bound): its input actions are evaluated
 * every frame into [game+0x347CF18] + 0x328 + (group x 97 + action) x 32, byte 0 set when triggered (HD2Runtime's input
 * research). The Avatar group is 2 and BackpackFunction its action 37 (game.dll 0xAED057: the binding table's
 * {2, 0x25}). Pressed with her pistol in hand and the Iron Horus on her back: one-handed and two-handed switch, and she
 * draws it again so the game takes the change. */
#define INPUT_AVATAR 2u
#define INPUT_BACKPACK_FUNCTION 37u
static int BackpackFunctionPressed(void)
{
    uintptr_t base = game ? Pointer(game + 0x347CF18) : 0;
    uint8_t b = 0;
    return base && ReadAt(base + 0x328 + (INPUT_AVATAR * 97u + INPUT_BACKPACK_FUNCTION) * 32u, &b, 1) && b;
}
static double g_redrawAt;
static void PistolModeFrame(void)
{
    static int was;
    int down = BackpackFunctionPressed();
    if (down && !was && g_alive && g_pistolRes && g_heldRes == g_pistolRes && HorusOnBack() && g_redrawAt == 0)
    {
        g_pistolOne = !g_pistolOne;
        g_secRes = 0;   /* SidearmFrame sets the hand again */
        Log("her pistol: %s", g_pistolOne ? "one-handed with the Iron Horus up (Defense)" : "two-handed, the Iron Horus stowed (Assault)");
        WieldAsk(KB_SLOT_PRIMARY, "her pistol drawn again (away)");
        g_redrawAt = g_now + 0.35;
    }
    was = down;
    if (g_redrawAt > 0 && g_now >= g_redrawAt) { g_redrawAt = 0; WieldAsk(KB_SLOT_SUPPORT, "her pistol drawn again"); }
}

/* her pistol: none of the Defender's drawn attachments, her own magazine, and held
 * two-handed when its Equipment record is its own */
static void PistolReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0, flags = 0;
    uintptr_t r = hf->component_record("WeaponCustomizationComponentData", g_pistolRes, &stride);
    if (r && stride >= sizeof(HfWeaponCustomization))
    {
        /* the parts that make it a gun stay: its ammunition (a gun fires what its ammunition attachment names),
         * internals and triggers; the ones drawn on it go (underbarrel, optics, paint, muzzle, magazine). Its magazine
         * is a unit of hers, spawned at attach_mag: the reload took the base's out and stopped without one (played) */
        HfWeaponCustomization* c = (HfWeaponCustomization*)r;
        uint32_t kept[20] = {0};
        int n = 0;
        char seen[160] = "";
        for (int i = 0; i < 10; i++)
        {
            uint32_t slot = c->defaults[2 * i], item = c->defaults[2 * i + 1];
            if (!slot && !item) continue;
            snprintf(seen + strlen(seen), sizeof seen - strlen(seen), " %u:%08x", slot, item);
            if (slot == 6 || slot == 8 || slot == 9) { kept[2 * n] = slot; kept[2 * n + 1] = item; n++; }
        }
        memcpy(c->defaults, kept, sizeof kept);
        memcpy(g_pistolBase, kept, sizeof kept);
        memset(c->slots, 0, sizeof c->slots);
        c->optics_unit = c->magazine_secondary_unit = c->muzzle_unit = c->underbarrel_entity = 0;
        c->magazine_unit = PISTOL_MAG;
        memset(c->magazine_adjusting_nodes, 0, sizeof c->magazine_adjusting_nodes);
        Log("C: her pistol's attachments (slot:item):%s; kept %d (ammunition, internals, triggers), her own magazine", seen, n);
    }
    else Log("C: her pistol's WeaponCustomization record was not found: the P-2's attachments stay (they may not be loaded)");
    r = hf->component_record("EquipmentComponentData", g_pistolRes, &stride);   /* (her grip: PistolGripFrame) */
    if (r && stride >= 0xC8 && ReadAt(r + 0xC4, &flags, 4)) { flags &= ~1u; hf->write(r + 0xC4, &flags, 4); Log("C: her pistol is held two-handed"); }
    /* the arsenal pistol's defaults as hers: her magazine and laser, iron sights, no muzzle; the Defender's ammunition,
     * internals and triggers stay (it fires as the Defender) */
    uint64_t arsenal = g_arsenalWeapon && hf->weapon_entity ? hf->weapon_entity(g_arsenalWeapon) : 0;
    HfWeaponCustomization* ac = arsenal ? (HfWeaponCustomization*)hf->component_record("WeaponCustomizationComponentData", arsenal, &stride) : NULL;
    if (ac && stride >= sizeof *ac)
    {
        uint32_t d[20] = {0};
        int n = 0;
        for (int i = 0; i < 10; i++)
        {
            uint32_t slot = ac->defaults[2 * i], item = ac->defaults[2 * i + 1];
            if (slot == 6 || slot == 8 || slot == 9) { d[2 * n] = slot; d[2 * n + 1] = item; n++; }
        }
        if (g_arsenalMag && n < 10) { d[2 * n] = 5; d[2 * n + 1] = g_arsenalMag; n++; }
        if (g_arsenalLaser && n < 10) { d[2 * n] = 1; d[2 * n + 1] = g_arsenalLaser; n++; }
        memcpy(ac->defaults, d, sizeof d);
        ac->optics_unit = ac->muzzle_unit = 0;
        ac->magazine_unit = PISTOL_MAG;
        Log("arsenal: her pistol's defaults are hers (magazine %08x, laser %08x, %d in all)", g_arsenalMag, g_arsenalLaser, n);
    }
    else if (g_arsenalWeapon) Log("arsenal: her pistol's WeaponCustomization record of its own was not found: the Defender's defaults stay");
    /* the underbarrel weapons' items, for the arsenal pistol's attachments (add_attachment needs them at load) */
    for (int u = 2; u < 5 && g_arsenalWeapon; u++)
    {
        const HfWeaponCustomization* dc = (const HfWeaponCustomization*)hf->component_record("WeaponCustomizationComponentData", kUnder[u].donor, &stride);
        for (int i = 0; dc && stride >= sizeof *dc && i < 10; i++)
            if (dc->defaults[2 * i] == 1) Log("arsenal: %s is item %08x", kUnder[u].name, dc->defaults[2 * i + 1]);
    }
}

/* ---- events ---------------------------------------------------------------------------------------------------- */
static void OnHeld(HfMod* mod, const HfEventInfo* info, void* user)
{
    g_heldRes = ((const HfWeaponEvent*)info)->resource;
    g_heldEntity = ((const HfWeaponEvent*)info)->entity;
    atomic_store(&g_held, g_heldEntity);
    OnWeapon(mod, info, user);
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    for (int i = 0; i < KILLED; i++) if (g_killed[i] == s->entity) g_killed[i] = 0;   /* (an entity id is used again) */
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    if (!g_inMission || !kb_kit_on) return;
    ChargeFoeDied(k->victim);
    DropFoe(k->victim);
    g_killed[g_killedNext++ % KILLED] = k->victim;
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
    else { g_alive = 0; XAbort("she is down"); CAbort("she is down"); Drop(0, "she is down"); }
}

/* ---- Assault with her pistol in hand: her primary in her left hand ------------------------------------------------
 * A look only: a copy of her primary's unit with what hangs on it (kitbase kb_offhand.h), on her left hand's joint,
 * while the one on her back is hidden. Held as her right hand holds her pistol: the pistol's place against
 * attach_hand_r, read once it has settled at the joint (or 1.5 s after it shows), then two_guns_turn_
 * and two_guns_ on top. Her left arm is the game's: its pose is Yui's to make. */
static KbOffCopy g_two;
static float g_twoHold[12];
static int g_twoKnown;
static double g_twoSince;
static const float* TwoHand(uint32_t unit, const char* joint)
{
    uint32_t name = KbOffName(joint);
    return (kb_offHas(unit, name) & 1) ? kb_offWorldPose(unit, (int32_t)kb_offNode(unit, name)) : NULL;
}
/* ---- her left arm posed after the game's animation (two_guns_arm) ------------------------------------------------
 * The game's IK chain replaces the arm's animation (no swing) and is another chain in first person. Instead, right
 * after the scene update's animation step (helldivers2.exe+0x556350, called for a world's animation system at world
 * +0x230050, before the linked units step and the renderer), her left arm is bent to reach a place: her right hand's,
 * mirrored across the plane between her shoulders. Her shoulder keeps the animated pose, the elbow stays on the side
 * the animation put it, and her hand keeps its animated turn; the swing of her body and of her right hand comes
 * through. The same is done to the first-person arms. The scene graph (the unit object's virtual +0xE8): +0x10
 * nodes, +0x20 local poses (16 floats: rotation rows, position, scale), +0x28 world poses (4 rows of 4: axes, then
 * position), +0x38 parents (u32: kind in the low half, 1 a node of this unit; the node in the high half). The new
 * locals go in through the engine's setter, and the world poses of the arm and all below it are written directly,
 * since nothing recomputes them before the frame is drawn. Approach from reading Dual Pistols (endeavourxj, Nexus
 * 19716) as data; none of its code is used. */
typedef void (*AnimStepFn)(void* animation, float dt, void* context);
static AnimStepFn g_animStep;
static int g_solveHooked;
static volatile uint32_t g_solveBody, g_solveArms;
static volatile LONG g_solveOn;
static volatile float g_solveW;   /* 0 the game's arm, 1 the solve's: eased in and out as she starts and stops aiming */
static unsigned g_solveFrames, g_solveSkips;
typedef struct { uint32_t unit; int ok, told; int32_t sh, el, hand, rsh, rhand, aim, att; float target[3], attAt[3]; int attSet; volatile LONG posed;
                 int fing, fingN; int16_t fl[32], fr[32]; float fs[3]; } ArmNodes;
/* from her body's solve each frame, for the first-person arms': her aim's axes (forward, left, up) and where her
 * gun's node sits in her hand (attach_hand_l's local under l_hand) */
static float g_aimAx[9], g_attRel[16];
static int g_aimOk, g_attRelOk;
static ArmNodes g_armNodes[2];
static int ArmNodesOf(uint32_t unit, ArmNodes* a)
{
    if (a->unit == unit && a->ok) return 1;
    memset(a, 0, sizeof *a);
    a->unit = unit;
    const char* names[5] = {"l_shoulder", "l_elbow", "l_hand", "r_shoulder", "r_hand"};
    int32_t* out[5] = {&a->sh, &a->el, &a->hand, &a->rsh, &a->rhand};
    for (int i = 0; i < 5; i++)
    {
        uint32_t h = KbOffName(names[i]);
        if (!(kb_offHas(unit, h) & 1))
        {
            static unsigned told;
            if (told++ < 4) Log("two guns: unit %08x (resource %016llx) has no %s: its left arm stays the game's", unit, (unsigned long long)kb_offRes(unit), names[i]);
            return 0;
        }
        *out[i] = (int32_t)kb_offNode(unit, h);
    }
    a->ok = a->sh > 0 && a->el > a->sh && a->hand > a->el;
    uint32_t an = KbOffName("aim_weapon"), at = KbOffName("attach_hand_l");
    a->aim = (kb_offHas(unit, an) & 1) ? (int32_t)kb_offNode(unit, an) : -1;
    a->att = (kb_offHas(unit, at) & 1) ? (int32_t)kb_offNode(unit, at) : -1;
    return a->ok;
}
static void Inv3(const float m[9], float o[9])
{
    float d = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]);
    float k = fabsf(d) > 1e-9f ? 1.0f / d : 0;
    o[0] = (m[4] * m[8] - m[5] * m[7]) * k; o[1] = (m[2] * m[7] - m[1] * m[8]) * k; o[2] = (m[1] * m[5] - m[2] * m[4]) * k;
    o[3] = (m[5] * m[6] - m[3] * m[8]) * k; o[4] = (m[0] * m[8] - m[2] * m[6]) * k; o[5] = (m[2] * m[3] - m[0] * m[5]) * k;
    o[6] = (m[3] * m[7] - m[4] * m[6]) * k; o[7] = (m[1] * m[6] - m[0] * m[7]) * k; o[8] = (m[0] * m[4] - m[1] * m[3]) * k;
}
/* the rotation taking unit vector a to unit vector b, as a matrix acting on row vectors (v' = v Q) */
static void RotBetween(const float a[3], const float b[3], float q[9])
{
    float c[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2], s = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
    for (int i = 0; i < 9; i++) q[i] = (i % 4) ? 0 : 1;
    if (s < 1e-6f) return;   /* (parallel: left as it is; opposite cannot come from a solve's small turns) */
    float x = c[0] / s, y = c[1] / s, z = c[2] / s, t = 1 - d;
    /* column-vector rotation R about (x,y,z) by acos(d), transposed for row vectors */
    float R[9] = {t * x * x + d, t * x * y - s * z, t * x * z + s * y, t * x * y + s * z, t * y * y + d, t * y * z - s * x, t * x * z - s * y, t * y * z + s * x, t * z * z + d};
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 3; k++) q[3 * r + k] = R[3 * k + r];
}
static void Mul3(const float a[9], const float b[9], float o[9])
{
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 3; k++) o[3 * r + k] = a[3 * r] * b[k] + a[3 * r + 1] * b[3 + k] + a[3 * r + 2] * b[6 + k];
}
/* rows made orthonormal again (after a blend), keeping the first; 0 when they are degenerate */
static int TwoOrtho(float m[9])
{
    float l0 = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
    if (l0 < 1e-4f) return 0;
    for (int k = 0; k < 3; k++) m[k] /= l0;
    float d = m[0] * m[3] + m[1] * m[4] + m[2] * m[5];
    for (int k = 0; k < 3; k++) m[3 + k] -= d * m[k];
    float l1 = sqrtf(m[3] * m[3] + m[4] * m[4] + m[5] * m[5]);
    if (l1 < 1e-4f) return 0;
    for (int k = 0; k < 3; k++) m[3 + k] /= l1;
    float c[3] = {m[1] * m[5] - m[2] * m[4], m[2] * m[3] - m[0] * m[5], m[0] * m[4] - m[1] * m[3]};
    if (c[0] * m[6] + c[1] * m[7] + c[2] * m[8] < 0) return 0;
    memcpy(m + 6, c, sizeof c);
    return 1;
}
static int Finite(const float* v, int n) { for (int i = 0; i < n; i++) if (!isfinite(v[i]) || fabsf(v[i]) > 100000) return 0; return 1; }
/* her left fingers paired with her right ones, once a unit: each hand's nodes below it (not the gun's node), in the
 * unit's order, kept only if both hands have the same shape (same count, matching parents, bones of the same length).
 * fs: the sign of each local axis between a left bone and its right one (all -1: the rig mirrors by behaviour). */
static void FingerMap(ArmNodes* a, uint32_t count, const float* local, const uint32_t* parent)
{
    a->fing = -1;
    a->fingN = 0;
    int32_t ratt = -1;
    uint32_t rn = KbOffName("attach_hand_r");
    if (kb_offHas(a->unit, rn) & 1) ratt = (int32_t)kb_offNode(a->unit, rn);
    static int8_t side[512];
    memset(side, 0, count);
    side[a->hand] = 1; side[a->rhand] = 2;
    int16_t l[64], r[64];
    int nl = 0, nr = 0;
    for (int pass = 0; pass < 6; pass++)
        for (uint32_t i = 0; i < count; i++)
        {
            uint32_t pk = parent[i], pn = pk >> 16;
            if (side[i] || (pk & 0xFFFF) != 1 || pn >= count || !side[pn] || (int32_t)i == a->att || (int32_t)i == ratt) continue;
            side[i] = side[pn];
        }
    for (uint32_t i = 0; i < count; i++)
    {
        if ((int32_t)i == a->hand || (int32_t)i == a->rhand || !side[i]) continue;
        if (side[i] == 1 && nl < 64) l[nl++] = (int16_t)i;
        if (side[i] == 2 && nr < 64) r[nr++] = (int16_t)i;
    }
    const char* why = NULL;
    if (!nl || nl != nr) why = "not the same count";
    else if (nl > 32) why = "too many";
    float dot[3] = {0, 0, 0}, mag[3] = {0, 0, 0};
    for (int j = 0; !why && j < nl; j++)
    {
        uint32_t pl = parent[l[j]] >> 16, pr = parent[r[j]] >> 16;
        int ok = (pl == (uint32_t)a->hand && pr == (uint32_t)a->rhand);
        for (int m = 0; !ok && m < j; m++) ok = (pl == (uint32_t)l[m] && pr == (uint32_t)r[m]);
        if (!ok) { why = "parents differ"; break; }
        const float *Ll = local + 16 * l[j], *Lr = local + 16 * r[j];
        float dl = sqrtf(Ll[9] * Ll[9] + Ll[10] * Ll[10] + Ll[11] * Ll[11]), dr = sqrtf(Lr[9] * Lr[9] + Lr[10] * Lr[10] + Lr[11] * Lr[11]);
        if (fabsf(dl - dr) > 0.1f * (dl > dr ? dl : dr) + 0.002f) { why = "bone lengths differ"; break; }
        for (int k = 0; k < 3; k++) { dot[k] += Ll[9 + k] * Lr[9 + k]; mag[k] += fabsf(Ll[9 + k] * Lr[9 + k]); }
    }
    for (int k = 0; !why && k < 3; k++)
    {
        if (mag[k] < 1e-6f) a->fs[k] = 1;
        else if (fabsf(dot[k]) < 0.8f * mag[k]) why = "no clean mirror";
        else a->fs[k] = dot[k] > 0 ? 1.0f : -1.0f;
    }
    if (!why)
    {
        a->fingN = nl;
        for (int j = 0; j < nl; j++) { a->fl[j] = l[j]; a->fr[j] = r[j]; }
        a->fing = 1;
    }
    Log("two guns: unit %08x: %d left and %d right finger bones: %s (axis signs %.0f %.0f %.0f)", a->unit, nl, nr,
        why ? why : "her left fingers take her right hand's grip", a->fs[0], a->fs[1], a->fs[2]);
}
/* one unit's left arm, in its scene graph; 0 when anything does not read right (then nothing is written) */
static int ArmSolve(uint32_t unit, ArmNodes* a, int fp)
{
    if (!KbOffLive(unit) || !ArmNodesOf(unit, a)) return 0;
    uintptr_t obj = (uintptr_t)kb_offObj(unit), vt = obj ? Pointer(obj) : 0, fn = vt ? Pointer(vt + 0xE8) : 0;
    if (!fn) return 0;
    uintptr_t sg = (uintptr_t)((KbOffGraphFn)fn)((void*)obj);
    uint32_t count = 0;
    if (!sg || !ReadAt(sg + 0x10, &count, 4) || count > 512 || (uint32_t)a->hand >= count || (uint32_t)a->rhand >= count) return 0;
    float* local = (float*)Pointer(sg + 0x20);
    float* world = (float*)Pointer(sg + 0x28);
    uint32_t* parent = (uint32_t*)Pointer(sg + 0x38);
    if (!local || !world || !parent || !AddressOk((uintptr_t)world, 64ull * count) || !AddressOk((uintptr_t)local, 64ull * count)) return 0;
    if (!a->fing) FingerMap(a, count, local, parent);
    float *Ws = world + 16 * a->sh, *We = world + 16 * a->el, *Wh = world + 16 * a->hand;
    const float *Wrs = world + 16 * a->rsh, *Wrh = world + 16 * a->rhand;
    if (!Finite(Ws, 16) || !Finite(We, 16) || !Finite(Wh, 16) || !Finite(Wrs, 16) || !Finite(Wrh, 16)) return 0;
    /* the place: beside her right hand, her shoulders' width to its left less two_guns_reach_in, so the two hands
     * aim side by side (mirrored across her chest, a pistol held in the middle crossed the arms). Eased from where the
     * animation put her hand by the weight. */
    float S[3] = {Ws[12], Ws[13], Ws[14]}, E0[3] = {We[12], We[13], We[14]}, H0[3] = {Wh[12], Wh[13], Wh[14]};
    float n[3] = {Wrs[12] - S[0], Wrs[13] - S[1], Wrs[14] - S[2]};
    float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (!(nl > 0.05f && nl < 1.0f)) return 0;
    float T[3], wgt = g_solveW;
    if (!(wgt > 0)) return 1;
    if (wgt > 1) wgt = 1;
    for (int k = 0; k < 3; k++) n[k] /= nl;
    /* her aim's axes (her body's aim_weapon: forward, left, up), read in her body's solve for both. Along her
     * shoulders the hands barely parted: aiming, her body turns side-on, so that line runs mostly forward. */
    if (!fp)
    {
        g_aimOk = 0;
        if (a->aim >= 0 && (uint32_t)a->aim < count)
        {
            const float* Wa = world + 16 * a->aim;
            float m[9] = {Wa[0], Wa[1], Wa[2], Wa[4], Wa[5], Wa[6], Wa[8], Wa[9], Wa[10]};
            if (Finite(m, 9) && TwoOrtho(m))
            {
                /* (left must point from her right shoulder to her left one) */
                if ((S[0] - Wrs[12]) * m[3] + (S[1] - Wrs[13]) * m[4] + (S[2] - Wrs[14]) * m[5] < 0)
                    for (int k = 3; k < 6; k++) m[k] = -m[k];
                memcpy(g_aimAx, m, sizeof m);
                g_aimOk = 1;
            }
        }
        if (a->att >= 0 && (uint32_t)a->att < count && ((parent[a->att] & 0xFFFF) == 1) && (int32_t)(parent[a->att] >> 16) == a->hand)
        {
            memcpy(g_attRel, local + 16 * a->att, 64);
            g_attRelOk = Finite(g_attRel, 15);
        }
    }
    /* the place: to the left of her right hand along her aim, a little lower and back (Antigravity's review: a rifle
     * level with the pistol juts past it); in first person nearer and lower, to keep the sight clear. (The
     * two_guns_reach settings are the IK chain's, from her shoulder: a player's 0.3 there left the hands 5 cm apart) */
    float lat = fp ? 0.23f : 0.30f, drop = fp ? 0.12f : 0.08f, back = fp ? 0.0f : 0.07f;
    float goal[3];
    if (g_aimOk)
        for (int k = 0; k < 3; k++) goal[k] = Wrh[12 + k] + lat * g_aimAx[3 + k] - drop * g_aimAx[6 + k] - back * g_aimAx[k];
    else
        for (int k = 0; k < 3; k++) goal[k] = Wrh[12 + k] - lat * n[k];
    for (int k = 0; k < 3; k++) T[k] = H0[k] + wgt * (goal[k] - H0[k]);
    /* the two-bone solve: the elbow on the side the animation bent it */
    float SE[3], EH[3], ST[3];
    for (int k = 0; k < 3; k++) { SE[k] = E0[k] - S[k]; EH[k] = H0[k] - E0[k]; ST[k] = T[k] - S[k]; }
    float la = sqrtf(SE[0] * SE[0] + SE[1] * SE[1] + SE[2] * SE[2]), lb = sqrtf(EH[0] * EH[0] + EH[1] * EH[1] + EH[2] * EH[2]);
    float d = sqrtf(ST[0] * ST[0] + ST[1] * ST[1] + ST[2] * ST[2]);
    if (!(la > 0.05f && lb > 0.05f && d > 0.01f)) return 0;
    float dmin = fabsf(la - lb) + 0.01f, dmax = (la + lb) * 0.96f, dc = d < dmin ? dmin : d > dmax ? dmax : d;
    float u[3] = {ST[0] / d, ST[1] / d, ST[2] / d};
    float along = SE[0] * u[0] + SE[1] * u[1] + SE[2] * u[2], pole[3];
    for (int k = 0; k < 3; k++) pole[k] = SE[k] - along * u[k];
    if (g_aimOk && wgt > 0)
    {
        /* the elbow out to the left, down and a little back (the animation's tucked it in to cup the pistol) */
        float want[3], wd;
        for (int k = 0; k < 3; k++) want[k] = 0.65f * g_aimAx[3 + k] - 0.70f * g_aimAx[6 + k] - 0.25f * g_aimAx[k];
        wd = want[0] * u[0] + want[1] * u[1] + want[2] * u[2];
        for (int k = 0; k < 3; k++) want[k] -= wd * u[k];
        float wl = sqrtf(want[0] * want[0] + want[1] * want[1] + want[2] * want[2]), pl0 = sqrtf(pole[0] * pole[0] + pole[1] * pole[1] + pole[2] * pole[2]);
        if (wl > 1e-4f && pl0 > 1e-4f)
            for (int k = 0; k < 3; k++) pole[k] = pole[k] / pl0 + wgt * (want[k] / wl - pole[k] / pl0);
    }
    float pl = sqrtf(pole[0] * pole[0] + pole[1] * pole[1] + pole[2] * pole[2]);
    if (pl < 1e-4f) return 0;
    for (int k = 0; k < 3; k++) pole[k] /= pl;
    float x = (la * la - lb * lb + dc * dc) / (2 * dc), h2 = la * la - x * x, hgt = h2 > 0 ? sqrtf(h2) : 0;
    float E[3], Hn[3];
    for (int k = 0; k < 3; k++) { E[k] = S[k] + u[k] * x + pole[k] * hgt; Hn[k] = S[k] + u[k] * dc; }
    /* the new world rotations: the upper arm turned from its bone to the new one, the forearm the same way after it */
    float a0[3] = {SE[0] / la, SE[1] / la, SE[2] / la}, a1[3], b0[3], b1[3], Q1[9], Q2[9], Q12[9];
    for (int k = 0; k < 3; k++) a1[k] = (E[k] - S[k]) / la;
    RotBetween(a0, a1, Q1);
    float EHr[3] = {EH[0] * Q1[0] + EH[1] * Q1[3] + EH[2] * Q1[6], EH[0] * Q1[1] + EH[1] * Q1[4] + EH[2] * Q1[7], EH[0] * Q1[2] + EH[1] * Q1[5] + EH[2] * Q1[8]};
    for (int k = 0; k < 3; k++) { b0[k] = EHr[k] / lb; b1[k] = (Hn[k] - E[k]) / lb; }
    RotBetween(b0, b1, Q2);
    Mul3(Q1, Q2, Q12);
    float Rs[9], Re[9], rs0[9] = {Ws[0], Ws[1], Ws[2], Ws[4], Ws[5], Ws[6], Ws[8], Ws[9], Ws[10]}, re0[9] = {We[0], We[1], We[2], We[4], We[5], We[6], We[8], We[9], We[10]};
    Mul3(rs0, Q1, Rs);
    Mul3(re0, Q12, Re);
    if (!Finite(Rs, 9) || !Finite(Re, 9) || !Finite(E, 3) || !Finite(Hn, 3)) return 0;
    /* the subtree below the shoulder, in index order (a parent before its children) */
    static uint8_t in[512];
    memset(in, 0, count);
    in[a->sh] = 1;
    float newW[3][16];
    const int32_t set[3] = {a->sh, a->el, a->hand};
    for (int i = 0; i < 3; i++) memcpy(newW[i], world + 16 * set[i], 64);
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 3; k++) { newW[0][4 * r + k] = Rs[3 * r + k]; newW[1][4 * r + k] = Re[3 * r + k]; }
    for (int k = 0; k < 3; k++) { newW[1][12 + k] = E[k]; newW[2][12 + k] = Hn[k]; a->target[k] = Hn[k]; }
    /* her hand turned as her right one is, mirrored across her chest: the reflection of its axes, with the one axis
     * flipped back that leaves them closest to her left hand's own (a reflection alone turns a right hand into a left
     * one inside out); eased in from the animation's turn by the weight */
    {
        float rr[9], best[9], bestScore = -10;
        for (int r = 0; r < 3; r++)
        {
            float dn = Wrh[4 * r] * n[0] + Wrh[4 * r + 1] * n[1] + Wrh[4 * r + 2] * n[2];
            for (int k = 0; k < 3; k++) rr[3 * r + k] = Wrh[4 * r + k] - 2 * dn * n[k];
        }
        for (int f = 0; f < 3; f++)
        {
            float c[9], sc = 0;
            memcpy(c, rr, sizeof c);
            for (int k = 0; k < 3; k++) c[3 * f + k] = -c[3 * f + k];
            for (int r = 0; r < 3; r++) sc += c[3 * r] * Wh[4 * r] + c[3 * r + 1] * Wh[4 * r + 1] + c[3 * r + 2] * Wh[4 * r + 2];
            if (sc > bestScore) { bestScore = sc; memcpy(best, c, sizeof best); }
        }
        float m[9];
        for (int r = 0; r < 3; r++)
            for (int k = 0; k < 3; k++) m[3 * r + k] = Wh[4 * r + k] + wgt * (best[3 * r + k] - Wh[4 * r + k]);
        if (TwoOrtho(m))
            for (int r = 0; r < 3; r++)
                for (int k = 0; k < 3; k++) newW[2][4 * r + k] = m[3 * r + k];
    }
    /* every node under the shoulder, wherever the unit lists it (the first-person arms list attach_hand_l before the
     * arm: left out, the gun stayed where the animation had the hand): passes until no node is added, each node
     * after its parent */
    /* her left fingers: her right hand's grip on the pistol, mirrored (S R S with the rig's axis signs), eased in */
    static float fingL[32][16];
    static int16_t fingAt[512];
    memset(fingAt, -1, sizeof(int16_t) * count);
    for (int j = 0; a->fing > 0 && j < a->fingN; j++)
    {
        const float *Ll = local + 16 * a->fl[j], *Lr = local + 16 * a->fr[j];
        float m[9];
        for (int r = 0; r < 3; r++)
            for (int k = 0; k < 3; k++) m[3 * r + k] = Ll[3 * r + k] + wgt * (a->fs[r] * a->fs[k] * Lr[3 * r + k] - Ll[3 * r + k]);
        if (!Finite(m, 9) || !TwoOrtho(m)) continue;
        memcpy(fingL[j], Ll, 64);
        memcpy(fingL[j], m, sizeof m);
        fingAt[a->fl[j]] = (int16_t)j;
    }
    static uint8_t done[512];
    memset(done, 0, count);
    int added = 1;
    for (int pass = 0; pass < 6 && added; pass++)
    {
    added = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        if (done[i]) continue;
        uint32_t pk = parent[i], kind = pk & 0xFFFF, pn = pk >> 16;
        if (i != (uint32_t)a->sh) { if (kind != 1 || pn >= count || pn == i || !in[pn] || !done[pn]) continue; in[i] = 1; }
        done[i] = 1;
        added = 1;
        float* W = world + 16 * i;
        int which = i == (uint32_t)a->sh ? 0 : i == (uint32_t)a->el ? 1 : i == (uint32_t)a->hand ? 2 : -1;
        if (which >= 0)
        {
            memcpy(W, newW[which], 64);
            if (which == 0) continue;   /* (the shoulder's local: its parent did not move; set below with the others) */
        }
        else
        {
            /* below: its local under its parent's new world */
            const float* L = fingAt[i] >= 0 ? fingL[fingAt[i]] : local + 16 * i;
            const float* P = world + 16 * pn;
            float lr[9], pr[9], wr[9];
            for (int r = 0; r < 3; r++)
                for (int k = 0; k < 3; k++) { lr[3 * r + k] = L[3 * r + k] * L[12 + r]; pr[3 * r + k] = P[4 * r + k]; }
            Mul3(lr, pr, wr);
            for (int r = 0; r < 3; r++)
                for (int k = 0; k < 3; k++) W[4 * r + k] = wr[3 * r + k];
            for (int k = 0; k < 3; k++) W[12 + k] = L[9] * pr[k] + L[10] * pr[3 + k] + L[11] * pr[6 + k] + P[12 + k];
        }
    }
    }
    /* the gun's node when it is not under the arm (the first-person arms hang it on node 5): put where her body's
     * attach_hand_l sits in her hand, under the new hand, its local set under its own parent */
    int carried = 0;
    if (a->att >= 0 && (uint32_t)a->att < count && !in[a->att] && g_attRelOk && (parent[a->att] & 0xFFFF) == 1 && (parent[a->att] >> 16) < count)
    {
        float* W = world + 16 * a->att;
        const float* Hw = world + 16 * a->hand;
        float lr[9], hr[9], wr[9];
        for (int r = 0; r < 3; r++)
            for (int k = 0; k < 3; k++) { lr[3 * r + k] = g_attRel[3 * r + k]; hr[3 * r + k] = Hw[4 * r + k]; }
        Mul3(lr, hr, wr);
        float np[3];
        for (int k = 0; k < 3; k++) np[k] = g_attRel[9] * hr[k] + g_attRel[10] * hr[3 + k] + g_attRel[11] * hr[6 + k] + Hw[12 + k];
        if (Finite(wr, 9) && Finite(np, 3))
        {
            for (int r = 0; r < 3; r++)
                for (int k = 0; k < 3; k++) W[4 * r + k] = wr[3 * r + k];
            for (int k = 0; k < 3; k++) W[12 + k] = np[k];
            const float* P = world + 16 * (parent[a->att] >> 16);
            const float* L0 = local + 16 * a->att;
            float pr[9], pinv[9], lw[9], pose[16];
            for (int r = 0; r < 3; r++)
                for (int k = 0; k < 3; k++) pr[3 * r + k] = P[4 * r + k];
            Inv3(pr, pinv);
            Mul3(wr, pinv, lw);
            float dp[3] = {np[0] - P[12], np[1] - P[13], np[2] - P[14]};
            for (int r = 0; r < 3; r++)
            {
                float sc = L0[12 + r] != 0 ? L0[12 + r] : 1;
                for (int k = 0; k < 3; k++) pose[3 * r + k] = lw[3 * r + k] / sc;
            }
            for (int k = 0; k < 3; k++) pose[9 + k] = dp[0] * pinv[k] + dp[1] * pinv[3 + k] + dp[2] * pinv[6 + k];
            memcpy(pose + 12, L0 + 12, 12);
            pose[15] = L0[15];
            if (Finite(pose, 15)) { kb_offSetPose(unit, a->att, pose); carried = 1; memcpy(a->attAt, np, sizeof np); a->attSet = 1; }
        }
    }
    /* (once a unit: where the gun's node is and whether it was reached) */
    if (!a->told)
    {
        a->told = 1;
        uint32_t an = KbOffName("attach_hand_l");
        int32_t at = (kb_offHas(unit, an) & 1) ? (int32_t)kb_offNode(unit, an) : -1;
        uint32_t pk = at >= 0 && (uint32_t)at < count ? parent[at] : 0;
        Log("two guns: unit %08x: shoulder %d, elbow %d, hand %d; attach_hand_l %d (parent kind %u node %u): %s", unit, a->sh, a->el, a->hand, at, pk & 0xFFFF, pk >> 16,
            at >= 0 && (uint32_t)at < count && in[at] ? "moved with the hand" : carried ? "not under the arm: carried with the hand" : "NOT under the arm: the gun stays");
    }
    InterlockedExchange(&a->posed, 1);
    for (uint32_t i = 0; i < count; i++)
        if (fingAt[i] >= 0 && in[i]) kb_offSetPose(unit, (int32_t)i, fingL[fingAt[i]]);
    /* the three bones' locals under their parents, through the engine's setter */
    for (int j = 0; j < 3; j++)
    {
        uint32_t i = (uint32_t)set[j], pk = parent[i], pn = pk >> 16;
        if ((pk & 0xFFFF) != 1 || pn >= count) return 1;
        const float* P = world + 16 * pn;
        const float* W = world + 16 * i;
        const float* L0 = local + 16 * i;
        float pr[9], pinv[9], wr[9], lr[9], pose[16];
        for (int r = 0; r < 3; r++)
            for (int k = 0; k < 3; k++) { pr[3 * r + k] = P[4 * r + k]; wr[3 * r + k] = W[4 * r + k]; }
        Inv3(pr, pinv);
        Mul3(wr, pinv, lr);
        float dp[3] = {W[12] - P[12], W[13] - P[13], W[14] - P[14]};
        for (int r = 0; r < 3; r++)
        {
            float sc = L0[12 + r] != 0 ? L0[12 + r] : 1;
            for (int k = 0; k < 3; k++) pose[3 * r + k] = lr[3 * r + k] / sc;
        }
        for (int k = 0; k < 3; k++) pose[9 + k] = dp[0] * pinv[k] + dp[1] * pinv[3 + k] + dp[2] * pinv[6 + k];
        memcpy(pose + 12, L0 + 12, 12);
        pose[15] = L0[15];
        if (Finite(pose, 15)) kb_offSetPose(unit, (int32_t)i, pose);
    }
    return 1;
}
static void AnimStepDetour(void* animation, float dt, void* context)
{
    g_animStep(animation, dt, context);
    if (!g_solveOn) return;
    void* w = kb_offWorld ? kb_offWorld() : NULL;
    if (!w || Pointer((uintptr_t)w + 0x230050) != (uintptr_t)animation) return;
    uint32_t body = g_solveBody, arms = g_solveArms;
    int ok = body && ArmSolve(body, &g_armNodes[0], 0);
    if (arms && arms != body) ok &= ArmSolve(arms, &g_armNodes[1], 1);
    if (ok) g_solveFrames++; else g_solveSkips++;
}
static void ArmSolveInstall(void)
{
    if (!exe || !kb_offReady || !kb_offLocalPose) { Log("two guns: her left arm cannot be posed after the animation (the unit calls are not there)"); return; }
    if (!hf->code_matches(exe + 0x556350, "48 8B C4 48 89 58 10 4C 89 40 18 48 89 48 08 55 56 57 41 54 41 55 41 56 41 57") ||
        !hf->code_matches(exe + 0x1B1091, "48 8B 8F 50 00 23 00 4C 8D 44 24 50 0F 28 CE E8"))
    {
        Log("two guns: the animation step is not the reviewed code: her left arm keeps the game's IK chain");
        return;
    }
    if (hf->hook(self, exe + 0x556350, (void*)AnimStepDetour, (void**)&g_animStep)) { Log("two guns: the animation step could not be hooked: her left arm keeps the game's IK chain"); return; }
    g_solveHooked = 1;
    Log("two guns: her left arm is posed after the game's animation (third and first person)");
}

/* ---- her left arm off her pistol (two_guns_arm) ---------------------------------------------------------------------
 * The game holds her left hand on the gun in her right through her left arm's IK chain. While the two guns show, the
 * chain is taken over as the Hoshino Pistol Probe did (0.1.6 to 0.2.2, played in third person): unbound from the gun,
 * on, its weights held at 1 and its target set each frame, a place from her left shoulder along her aim frame
 * (aim_weapon: rows forward, left, up). Layout and checks: docs/research/left-arm-ik.md. Her body only: the
 * first-person arms are another unit and keep the game's hold. Put back when the two guns go. */
#define ARM_L 0x0C92A44Du
typedef void (*IkEnableFn)(uint32_t unit, uint32_t chain, uint8_t on);
typedef void (*IkBindFn)(uint32_t unit, uint32_t chain, uint32_t target, uint32_t node, uint32_t extra);
typedef int32_t (*IkFindFn)(uint32_t unit, uint32_t name);
typedef void (*IkPoseFn)(uint32_t unit, uint32_t chain, const float xf[16], uint32_t flag);
static IkPoseFn s_ikPose;
static IkEnableFn s_ikEnable;
static IkBindFn s_ikBind;
static IkFindFn s_ikFind;
static const uint8_t kArmRecord[22] = {1, 0, 0, 0, 2, 0, 0, 0, 0x4D, 0xA4, 0x92, 0x0C, 5, 0, 0, 0, 0x0B, 0, 0x0F, 0, 0x11, 0};
static struct { uint32_t unit, chain; uintptr_t ctrl, row; uint8_t saved[0x58]; float wrote[2]; int on, fixes, bound; uint32_t bind[3]; } g_arm;
static int g_ikTried;
static void IkResolve(void)
{
    if (s_ikEnable || g_ikTried > 600) return;
    uintptr_t api = Pointer(game + 0x3326308), ut = api ? Pointer(api + 0x18) : 0;
    uintptr_t e = ut ? Pointer(ut + 0x2A0) : 0, b = ut ? Pointer(ut + 0x288) : 0, f = ut ? Pointer(ut + 0x270) : 0, po = ut ? Pointer(ut + 0x280) : 0;
    if (e == exe + 0x203A80 && b == exe + 0x203850 && po == exe + 0x203750 && f >= exe && f < exe + 60719104u)
    {
        s_ikPose = (IkPoseFn)po;
        s_ikEnable = (IkEnableFn)e;
        s_ikBind = (IkBindFn)b;
        s_ikFind = (IkFindFn)f;
    }
    else if (e || b || g_ikTried++ == 600)
        Log("two guns: the engine's IK calls are not where the write-up has them (enable %llx, bind %llx): her left arm stays on her pistol",
            (unsigned long long)(e ? e - exe : 0), (unsigned long long)(b ? b - exe : 0));
}
/* her unit's left-arm row, every step checked; 0 when anything differs */
static int IkFind(uint32_t unit)
{
    if (!s_ikEnable || !s_ikFind || !unit) return 0;
    int32_t chain = s_ikFind(unit, ARM_L);
    uintptr_t u = (uintptr_t)kb_offObj(unit), vt = u ? Pointer(u) : 0, slot = vt ? Pointer(vt + 0x1B0) : 0;
    uint8_t code[8], rec[22];
    static const uint8_t kGet[8] = {0x48, 0x8B, 0x81, 0x78, 0x01, 0x00, 0x00, 0xC3};
    static unsigned told;
    if (chain < 0 || chain >= 8 || !slot || !ReadAt(slot, code, 8) || memcmp(code, kGet, 8)) { if (told++ < 3) Log("two guns: her unit's controller is not as expected (chain %d)", chain); return 0; }
    uintptr_t ctrl = Pointer(u + 0x178), ik = ctrl ? Pointer(ctrl + 0x30) : 0, names = ctrl ? Pointer(ctrl + 0x188) : 0, rows = ik ? Pointer(ik + 0x380) : 0;
    uint32_t count = 0, name = 0;
    if (!ik || !ReadAt(ik + 0x378, &count, 4) || count != 8 || !names || !ReadAt(names + 4ull * chain, &name, 4) || name != ARM_L || !rows)
    {
        if (told++ < 3) Log("two guns: her IK chains are not as expected (count %u, name %08x)", count, name);
        return 0;
    }
    uintptr_t row = rows + 0x58ull * chain, recAt = Pointer(row + 0x10);
    if (!recAt || !ReadAt(recAt, rec, sizeof rec) || memcmp(rec, kArmRecord, sizeof rec)) { if (told++ < 3) Log("two guns: chain %d's record is not the left arm's", chain); return 0; }
    g_arm.unit = unit;
    g_arm.chain = (uint32_t)chain;
    g_arm.ctrl = ctrl;
    g_arm.row = row;
    return ReadAt(row, g_arm.saved, sizeof g_arm.saved);
}
/* the chain's binding: 1 and its {extra, unit, node} when bound */
static int IkBinding(uint32_t out[3])
{
    uint32_t n = 0;
    uintptr_t arr = g_arm.ctrl ? Pointer(g_arm.ctrl + 0x1A0) : 0;
    if (!arr || !ReadAt(g_arm.ctrl + 0x198, &n, 4) || n > 64) return 0;
    for (uint32_t k = 0; k < n; k++)
    {
        uint32_t e[4];
        if (ReadAt(arr + 16ull * k, e, 16) && e[0] == g_arm.chain) { out[0] = e[1]; out[1] = e[2]; out[2] = e[3]; return 1; }
    }
    return 0;
}
static void IkRestore(const char* why)
{
    if (!g_arm.on) return;
    g_arm.on = 0;
    uint8_t row[0x58];
    if (!KbOffLive(g_arm.unit) || g_arm.unit != AvatarUnit() || !ReadAt(g_arm.row, row, sizeof row)) { Log("two guns: her unit changed: her left arm is the game's again (%s)", why); return; }
    if (g_arm.bound && KbOffLive(g_arm.bind[1])) s_ikBind(g_arm.unit, g_arm.chain, g_arm.bind[1], g_arm.bind[2], g_arm.bind[0]);
    s_ikEnable(g_arm.unit, g_arm.chain, g_arm.saved[0x34]);
    if (!memcmp(row + 0x38, g_arm.wrote, 8)) memcpy((void*)(g_arm.row + 0x38), g_arm.saved + 0x38, 16);
    Log("two guns: her left arm put back on her gun (%s; set again by the game %d times meanwhile)", why, g_arm.fixes);
}
/* each frame while the two guns show: the chain kept taken over and its target set. 1: her arm is held out. */
static int IkHold(uint32_t me, const float xf[16])
{
    IkResolve();
    if (!g_arm.on || g_arm.unit != me)
    {
        if (!IkFind(me)) return 0;
        float w[2];
        memcpy(w, g_arm.saved + 0x38, 8);
        g_arm.bound = IkBinding(g_arm.bind);
        Log("two guns: her left arm (chain %u) taken over: it was enabled %u, weights %.2f / %.2f, bound to %s", g_arm.chain, g_arm.saved[0x34], (double)w[0],
            (double)w[1], g_arm.bound ? "her gun" : "nothing");
        s_ikBind(me, g_arm.chain, 0, 0, 0);
        s_ikEnable(me, g_arm.chain, 1);
        g_arm.on = 1;
        g_arm.fixes = 0;
    }
    uint8_t row[0x58];
    uint32_t e[3];
    float w[2];
    if (!ReadAt(g_arm.row, row, sizeof row)) return 0;
    memcpy(w, row + 0x38, 8);
    int rebound = IkBinding(e);
    if (row[0x34] != 1 || w[0] != 1.0f || w[1] != 1.0f || rebound)
    {
        /* (a state the game enters rewrites the weights, and a weapon change binds the chain again). What the game
         * set is what the arm goes back to: the weapon she took out since, not the one held when the arm was taken. */
        float v[2] = {1.0f, 1.0f};
        g_arm.fixes++;
        if (rebound) { memcpy(g_arm.bind, e, sizeof e); g_arm.bound = 1; }
        if (memcmp(row + 0x38, g_arm.wrote, 8)) memcpy(g_arm.saved + 0x38, row + 0x38, 16);
        if (row[0x34] != 1) g_arm.saved[0x34] = row[0x34];
        if (rebound) s_ikBind(me, g_arm.chain, 0, 0, 0);
        if (row[0x34] != 1) s_ikEnable(me, g_arm.chain, 1);
        memcpy((void*)(g_arm.row + 0x38), v, 8);
        memcpy(g_arm.wrote, v, 8);
    }
    s_ikPose(me, g_arm.chain, xf, 0);
    return 1;
}
/* Research for her first-person left arm: whether the arms the game shows in first person have a left-arm IK chain
 * as her body does. Reads only; logged once a unit. */
static void IkProbe(uint32_t arms)
{
    static uint32_t seen[4];
    for (int i = 0; i < 4; i++) if (seen[i] == arms) return;
    memmove(seen + 1, seen, sizeof seen - sizeof seen[0]);
    seen[0] = arms;
    IkResolve();
    if (!s_ikFind || !KbOffLive(arms)) return;
    int32_t chain = s_ikFind(arms, ARM_L);
    uintptr_t u = (uintptr_t)kb_offObj(arms), vt = u ? Pointer(u) : 0, slot = vt ? Pointer(vt + 0x1B0) : 0;
    uint8_t code[8];
    static const uint8_t kGet[8] = {0x48, 0x8B, 0x81, 0x78, 0x01, 0x00, 0x00, 0xC3};
    uintptr_t ctrl = slot && ReadAt(slot, code, 8) && !memcmp(code, kGet, 8) ? Pointer(u + 0x178) : 0, ik = ctrl ? Pointer(ctrl + 0x30) : 0;
    uintptr_t names = ctrl ? Pointer(ctrl + 0x188) : 0;
    uint32_t count = 0, nm[8] = {0};
    if (ik) ReadAt(ik + 0x378, &count, 4);
    if (names && count && count <= 8) ReadAt(names, nm, 4u * count);
    Log("two guns: first-person arms %08x (resource %016llx): left-arm chain %d; its IK has %u chains: %08x %08x %08x %08x %08x %08x %08x %08x", arms,
        (unsigned long long)kb_offRes(arms), chain, count, nm[0], nm[1], nm[2], nm[3], nm[4], nm[5], nm[6], nm[7]);
}
/* Her left arm in first person: the arms the game shows there have a left-arm chain of their own (chain 0 of 2,
 * the same name as her body's). It is taken the same way and given the same target, and put back as the game left it. */
static struct { uint32_t unit, chain; uintptr_t ctrl, row; uint8_t enabled; int on, bound; uint32_t bind[3]; } g_fp;
static int IkBindingOf(uintptr_t ctrl, uint32_t chain, uint32_t out[3])
{
    uint32_t n = 0;
    uintptr_t arr = ctrl ? Pointer(ctrl + 0x1A0) : 0;
    if (!arr || !ReadAt(ctrl + 0x198, &n, 4) || n > 64) return 0;
    for (uint32_t k = 0; k < n; k++)
    {
        uint32_t e[4];
        if (ReadAt(arr + 16ull * k, e, 16) && e[0] == chain) { out[0] = e[1]; out[1] = e[2]; out[2] = e[3]; return 1; }
    }
    return 0;
}
static void FpRestore(const char* why)
{
    if (!g_fp.on) return;
    g_fp.on = 0;
    if (!KbOffLive(g_fp.unit)) return;
    if (g_fp.bound && KbOffLive(g_fp.bind[1])) s_ikBind(g_fp.unit, g_fp.chain, g_fp.bind[1], g_fp.bind[2], g_fp.bind[0]);
    s_ikEnable(g_fp.unit, g_fp.chain, g_fp.enabled);
    Log("two guns: her first-person left arm put back (%s)", why);
}
static int FpHold(uint32_t arms, const float xf[16])
{
    if (!s_ikEnable || !s_ikFind || !KbOffLive(arms)) return 0;
    if (!g_fp.on || g_fp.unit != arms)
    {
        FpRestore("other arms");
        int32_t chain = s_ikFind(arms, ARM_L);
        uintptr_t u = (uintptr_t)kb_offObj(arms), vt = u ? Pointer(u) : 0, slot = vt ? Pointer(vt + 0x1B0) : 0;
        uint8_t code[8];
        static const uint8_t kGet[8] = {0x48, 0x8B, 0x81, 0x78, 0x01, 0x00, 0x00, 0xC3};
        uintptr_t ctrl = slot && ReadAt(slot, code, 8) && !memcmp(code, kGet, 8) ? Pointer(u + 0x178) : 0, ik = ctrl ? Pointer(ctrl + 0x30) : 0;
        uintptr_t rows = ik ? Pointer(ik + 0x380) : 0;
        uint32_t count = 0;
        if (chain < 0 || !ik || !ReadAt(ik + 0x378, &count, 4) || count == 0 || count > 8 || chain >= (int32_t)count || !rows) return 0;
        g_fp.unit = arms;
        g_fp.chain = (uint32_t)chain;
        g_fp.ctrl = ctrl;
        g_fp.row = rows + 0x58ull * chain;
        if (!ReadAt(g_fp.row + 0x34, &g_fp.enabled, 1)) return 0;
        g_fp.bound = IkBindingOf(ctrl, g_fp.chain, g_fp.bind);
        s_ikBind(arms, g_fp.chain, 0, 0, 0);
        s_ikEnable(arms, g_fp.chain, 1);
        g_fp.on = 1;
        Log("two guns: her first-person left arm (chain %u of %u) taken over: it was enabled %u, %s", g_fp.chain, count, g_fp.enabled, g_fp.bound ? "bound to her gun" : "bound to nothing");
    }
    uint32_t e[3];
    uint8_t en = 0;
    if (IkBindingOf(g_fp.ctrl, g_fp.chain, e)) { memcpy(g_fp.bind, e, sizeof e); g_fp.bound = 1; s_ikBind(arms, g_fp.chain, 0, 0, 0); }
    if (ReadAt(g_fp.row + 0x34, &en, 1) && en != 1) { g_fp.enabled = en; s_ikEnable(arms, g_fp.chain, 1); }
    s_ikPose(arms, g_fp.chain, xf, 0);
    return 1;
}
/* 3x3 rotations as rows of axes: a x b, the transpose, and a made clean (0 when it is not nearly one already) */
static void TwoMul(const float a[9], const float b[9], float o[9])
{
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) o[3 * r + c] = a[3 * r] * b[c] + a[3 * r + 1] * b[3 + c] + a[3 * r + 2] * b[6 + c];
}
static void TwoT(const float m[9], float o[9])
{
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) o[3 * r + c] = m[3 * c + r];
}
static int TwoClean(float m[9])
{
    for (int i = 0; i < 9; i++) if (!isfinite(m[i])) return 0;
    float l0 = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
    if (!(l0 > 0.9f && l0 < 1.1f)) return 0;
    for (int k = 0; k < 3; k++) m[k] /= l0;
    float d = m[3] * m[0] + m[4] * m[1] + m[5] * m[2];
    if (fabsf(d) > 0.1f) return 0;
    for (int k = 0; k < 3; k++) m[3 + k] -= d * m[k];
    float l1 = sqrtf(m[3] * m[3] + m[4] * m[4] + m[5] * m[5]);
    if (!(l1 > 0.9f && l1 < 1.1f)) return 0;
    for (int k = 0; k < 3; k++) m[3 + k] /= l1;
    float c[3] = {m[1] * m[5] - m[2] * m[4], m[2] * m[3] - m[0] * m[5], m[0] * m[4] - m[1] * m[3]};
    if (c[0] * m[6] + c[1] * m[7] + c[2] * m[8] < 0.9f) return 0;
    memcpy(m + 6, c, sizeof c);
    return 1;
}
/* where her left hand goes: from her left shoulder along her aim frame; 0 when her joints are not there */
static int TwoReach(uint32_t me, float xf[16])
{
    const float* q = (kb_offHas(me, 0x17CC8A35u) & 1) ? kb_offWorldPose(me, (int32_t)kb_offNode(me, 0x17CC8A35u)) : NULL;   /* aim_weapon */
    float aim[16], sh[16];
    if (!q) return 0;
    memcpy(aim, q, sizeof aim);
    q = (kb_offHas(me, 0x03752C98u) & 1) ? kb_offWorldPose(me, (int32_t)kb_offNode(me, 0x03752C98u)) : NULL;                 /* l_shoulder */
    if (!q) return 0;
    memcpy(sh, q, sizeof sh);
    for (int r = 0; r < 3; r++)
    {
        float len = sqrtf(aim[4 * r] * aim[4 * r] + aim[4 * r + 1] * aim[4 * r + 1] + aim[4 * r + 2] * aim[4 * r + 2]);
        if (!(len > 0.5f && len < 2.0f)) return 0;
        for (int k = 0; k < 3; k++) xf[3 * r + k] = aim[4 * r + k] / len;
    }
    /* (a clean rotation or nothing: a skewed one crashed the game's IK in the probe) */
    float d01 = xf[0] * xf[3] + xf[1] * xf[4] + xf[2] * xf[5], d02 = xf[0] * xf[6] + xf[1] * xf[7] + xf[2] * xf[8], d12 = xf[3] * xf[6] + xf[4] * xf[7] + xf[5] * xf[8];
    if (fabsf(d01) > 0.02f || fabsf(d02) > 0.02f || fabsf(d12) > 0.02f) return 0;
    for (int k = 0; k < 3; k++)
    {
        xf[9 + k] = sh[12 + k] - s_twoReach[0] * xf[3 + k] + s_twoReach[1] * xf[k] + s_twoReach[2] * xf[6 + k];
        if (!isfinite(xf[9 + k])) return 0;
    }
    xf[12] = xf[13] = xf[14] = 1.0f;
    xf[15] = 0;
    return 1;
}

/* the left gun's shots: her primary's round (pellets for a shotgun) from the left gun toward where her pistol points,
 * at her primary's rate, one round of its magazine each */
/* a weapon's magazine (or its loaded rounds) to its capacity, in place */
static void FillGun(uint32_t w, const char* why)
{
    if (!w) return;
    if (MagIn(w)) { int cap = MagCapacity(w), have = GunRounds(w); if (cap > have && have >= 0) MagAdd(w, cap - have); }
    else if (RoundsIn(w)) { int cap = RoundsCapacity(w); if (cap > 0) RoundsFill(w, cap); }
    else { static unsigned told; if (told++ < 3) Log("two guns: %u could not be filled (%s): no magazine or rounds found", w, why); return; }
    static unsigned told2;
    if (told2++ < 40) Log("two guns: her left gun filled (%s): %d rounds", why, GunRounds(w));
}
/* a weapon unit's muzzle and the way it points: the node "muzzle" (the weapon record's fire_node), else
 * "attach_muzzle"; of its axes the one that runs from the unit's root to it (the barrel), so no axis is assumed */
static int MuzzleLine(uint32_t unit, float at[3], float dir[3])
{
    const float* m = unit ? TwoHand(unit, "muzzle") : NULL;
    if (!m) m = unit ? TwoHand(unit, "attach_muzzle") : NULL;
    const float* r = unit && m ? kb_offWorldPose(unit, 0) : NULL;
    if (!m || !r) return 0;
    float v[3] = {m[12] - r[12], m[13] - r[13], m[14] - r[14]};
    float vl = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!(vl > 0.05f)) return 0;
    int best = -1;
    float bd = 0;
    for (int a = 0; a < 3; a++)
    {
        float l = sqrtf(m[4 * a] * m[4 * a] + m[4 * a + 1] * m[4 * a + 1] + m[4 * a + 2] * m[4 * a + 2]);
        if (!(l > 0.1f)) continue;
        float dd = (m[4 * a] * v[0] + m[4 * a + 1] * v[1] + m[4 * a + 2] * v[2]) / (l * vl);
        if (fabsf(dd) > fabsf(bd)) { bd = dd; best = a; }
    }
    if (best < 0 || fabsf(bd) < 0.7f) return 0;
    float l = sqrtf(m[4 * best] * m[4 * best] + m[4 * best + 1] * m[4 * best + 1] + m[4 * best + 2] * m[4 * best + 2]);
    for (int k = 0; k < 3; k++) { at[k] = m[12 + k]; dir[k] = (bd < 0 ? -1 : 1) * m[4 * best + k] / l; }
    return 1;
}
/* The sound source on a unit's root node. The API's "unit source" (+0x590) makes one with every call and it stays until the
 * unit goes: one for every shot filled the unit's list, and after about 1000 the game closed. So one is made and kept, and
 * another only once the game no longer knows it, as the game does for its own weapons (0x614A16). */
static void* UnitSound(HfWwiseApi* api, uintptr_t world, uint64_t unit)
{
    static uintptr_t inWorld;
    static uint64_t ofUnit;
    static uint32_t source;
    void* (*objectOf)(void*, uint32_t) = (void* (*)(void*, uint32_t))api->source_object;
    void* o = ofUnit == unit && inWorld == world ? objectOf((void*)world, source) : NULL;
    if (o && o != (void*)(intptr_t)-1) return o;
    source = ((uint32_t (*)(void*, uint64_t, uint32_t))api->unit_source)((void*)world, unit, 0);
    if (source == UINT32_MAX) { ofUnit = 0; return NULL; }
    ofUnit = unit; inWorld = world;
    o = objectOf((void*)world, source);
    return o == (void*)(intptr_t)-1 ? NULL : o;
}
/* a sound at an entity, posted as the game posts a weapon's shot (HellForge's ability sounds, abilities.c): the Wwise
 * source on its unit's root node (the Wwise API +0x590; the unit from the scene graph's +0x748 by the descriptor's
 * +0xC index, while descriptor +0x14 bit 0 says it has one), its game object (+0x5A0, -1 when gone), posted with +0x338;
 * with no unit, on the world's default source (+0x4148). 0.5.61 asked for the source with the copy's unit handle, not
 * a descriptor's index, and posted nothing. Heard here only. */
static void EntitySound(uint32_t entity, uint32_t event)
{
    HfWwiseApi* api = hf_global_WwiseApi(self);
    HfGame* g = hf_global_Game(self);
    uintptr_t world = g ? (uintptr_t)g->wwise_world : 0;
    static unsigned told;
    if (!api || !world || !event || !api->post) { if (told++ < 2) Log("two guns: no sound: the Wwise API or world is not there"); return; }
    void* object = NULL;
    HfFn_EntityDescriptor desc = hf_fn_EntityDescriptor(self);
    const uint8_t* d = entity && desc ? desc(entity) : NULL;
    uint32_t index = 0, flags = 0;
    uintptr_t eng = game ? Pointer(game + 0x3326308u) : 0, ut = eng ? Pointer(eng + 0x18) : 0, unitOf = ut ? Pointer(ut + 0x748) : 0;
    if (d && ReadAt((uintptr_t)d + 0xC, &index, 4) && ReadAt((uintptr_t)d + 0x14, &flags, 4) && (flags & 1) && unitOf && api->unit_source && api->source_object)
    {
        uint64_t u = ((uint64_t (*)(uint32_t))unitOf)(index);
        if (u) object = UnitSound(api, world, u);
    }
    int at = object != NULL;
    if (!object)
    {
        uint32_t source = 0;
        if (!ReadAt(world + 0x4148, &source, 4) || !source) { if (told++ < 2) Log("two guns: no sound: no source"); return; }
        object = (void*)(uintptr_t)source;
    }
    ((uint64_t (*)(void*, uint32_t, void*, uint64_t))api->post)((void*)world, event, object, 0);
    if (told++ < 2) Log("two guns: the left gun's sound %08x posted %s", event, at ? "at her" : "on the world's default source");
}
/* the left gun's muzzle: on its copy or a part of it */
static int LeftMuzzle(float at[3])
{
    float d[3];
    if (g_two.root.unit && MuzzleLine(g_two.root.unit, at, d)) return 1;
    for (int i = 0; i < g_two.parts; i++) if (g_two.part[i].unit && MuzzleLine(g_two.part[i].unit, at, d)) return 1;
    return 0;
}
/* The left gun's muzzle flash and shot effects, seen here only, both begun by the game's own 0x1779A10:
 *  - the ProjectileWeapon record's flash (+0xE0). The world holds one such effect for each kind of flash, and a shot
 *    moves it to the muzzle and sets off its event F5EACFD8 (0x6128B0): made without the event, it shows nothing.
 *  - the eight shot effects of the WeaponData record (+0x1F8, 0x30 bytes each), begun on the gun's unit at a joint each
 *    names (0x7533C0): begun on her copy of the gun. */
typedef struct ShotEffect { uint64_t effect; float offset[3], turn[3]; uint32_t joint, event, link, flags; } ShotEffect;
_Static_assert(sizeof(ShotEffect) == 0x30, "the game's effect record");
#define START_EFFECT 0x1779A10u
static void MuzzleFlash(uint32_t weapon, uint32_t copy, const float from[3], const float dir[3])
{
    typedef int32_t (*StartEffect)(void* world, uint32_t unit, const void* effect, const float place[4], const float turn[4]);
    static const float place[4] = {0, 0, 0, 0}, turn[4] = {0, 0, 0, 1};
    static int code = -1;
    static uint64_t saidFor;
    if (code < 0)
    {
        code = hf->code_matches(game + START_EFFECT, "4C 8B DC 49 89 5B 10 55 56 57 41 54 41 55 41 56 41 57 49 8D AB C8 FD FF") != 0;
        if (!code) Log("two guns: the game's effects are not the reviewed code: no muzzle flash on the left gun");
    }
    uintptr_t world = Pointer(game + 0x346BFA0u);
    HfFn_EntityDescriptor desc = hf_fn_EntityDescriptor(self);
    HfFn_WeaponDataRecord data = hf_fn_WeaponDataRecord(self);
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    const uint8_t* d = code && desc ? (const uint8_t*)desc(weapon) : NULL;
    const uint8_t* rec = d && data ? (const uint8_t*)data((void*)d) : NULL;
    if (!world || !rec || !can || !copy || !KbOffLive(copy)) return;
    int found = 0, begun = 0, flashed = 0;
    HfFn_ProjectileWeaponRecord shot = hf_fn_ProjectileWeaponRecord(self);
    const uint8_t* pw = shot ? (const uint8_t*)shot((void*)d) : NULL;
    ShotEffect flash = {0, {0, 0.1f, 0}, {0, 0, 0}, 0, 0xF5EACFD8u, 0, 1 | 8 /* turned; at the place given */};
    if (pw && ReadAt((uintptr_t)pw + 0xE0, &flash.effect, 8) && flash.effect && can(UINT64_C(0xA8193123526FAD64) /* particles */, flash.effect))
    {
        float yaw = atan2f(-dir[0], dir[1]) / 2, up = asinf(dir[2] > 1 ? 1 : dir[2] < -1 ? -1 : dir[2]) / 2;
        float at[4] = {from[0], from[1], from[2], 1};
        float q[4] = {cosf(yaw) * sinf(up), sinf(yaw) * sinf(up), sinf(yaw) * cosf(up), cosf(yaw) * cosf(up)};   /* +Y along the shot */
        if (isfinite(q[0] + q[1] + q[2] + q[3] + at[0] + at[1] + at[2]))
            flashed = ((StartEffect)(game + START_EFFECT))((void*)world, copy, &flash, at, q) != 0;
    }
    for (int i = 0; i < 8; i++)
    {
        const uint8_t* e = rec + 0x1F8 + 0x30 * i;
        uint64_t effect = 0;
        if (!ReadAt((uintptr_t)e, &effect, 8) || !effect) continue;
        found++;
        if (can(UINT64_C(0xA8193123526FAD64) /* particles */, effect) && ((StartEffect)(game + START_EFFECT))((void*)world, copy, e, place, turn)) begun++;
        if (saidFor != Quad(d)) Log("two guns: the left gun's shot effect %d is %016llx at joint %08x", i, (unsigned long long)effect, Word(e + 0x20));
    }
    if (saidFor != Quad(d)) { saidFor = Quad(d); Log("two guns: the left gun's muzzle flash %016llx %s; %d shot effects, %d begun on its copy %08x", (unsigned long long)flash.effect, flashed ? "shown" : "NOT shown", found, begun, copy); }
}
/* A carried gun's own round, fired as its Helldiver's. hf->spawn_projectile takes only the rounds whose packages
 * HellForge has listed, a quarter of them: the Slugger's is not one, nor are most primaries'. A gun a Helldiver
 * carries has its packages in, on every machine, so the game's own call is made for it. Solo or host. */
static int FireGunRound(uint32_t helldiver, uint32_t round, const float from[3], const float dir[3])
{
    uintptr_t shots = Pointer(game + 0x347CEA8u);
    uint8_t running = 0;
    HfFn_FireProjectile fire = hf_fn_FireProjectile(self);
    static unsigned told;
    if (!shots || !ReadAt(shots + 0x28, &running, 1) || running != 1 || !fire || !helldiver)
    {
        if (told++ < 3) Log("two guns: the left gun's round %u could not be fired (the game's projectiles %s)", round, fire ? "are not running" : "are not the reviewed code");
        return 0;
    }
    fire((void*)shots, round, from, dir, helldiver, 0, 0);
    return 1;
}
/* a joiner's left gun: the host fires the round, if it is one of a gun that Helldiver carries */
#define MSG_LEFTSHOT 0x4C534854u
static void LeftShotMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    KbAskShot m;
    uint32_t slots[3] = {0};
    memcpy(&m, payload, sizeof m);
    if (!KbFinite(m.at, 3) || !KbFinite(m.dir, 3) || !KbActAllowed(1, peer, caster, m.at)) return;
    float n = sqrtf(m.dir[0] * m.dir[0] + m.dir[1] * m.dir[1] + m.dir[2] * m.dir[2]);
    uintptr_t rec = InventoryRecord(caster);
    int carried = 0;
    if (!(n > 0.1f) || !m.type || !rec || !ReadAt(rec, slots, sizeof slots)) return;
    for (int i = 0; i < 3; i++) if (slots[i] && RoundOf(ResOfWield(slots[i]), NULL) == m.type) carried = 1;
    static unsigned told;
    if (!carried) { if (told++ < 5) Log("co-op: a left gun's round %u refused: no gun that Helldiver carries fires it", m.type); return; }
    for (int i = 0; i < 3; i++) m.dir[i] /= n;
    FireGunRound(caster, m.type, m.at, m.dir);
}
static void LeftShot(uint32_t round, const float from[3], const float dir[3])
{
    if (!KbActJoiner()) { FireGunRound(atomic_load(&g_avatar), round, from, dir); return; }
    KbAskShot a = {round, {from[0], from[1], from[2]}, {dir[0], dir[1], dir[2]}};
    KbSend(HF_TO_HOST, MSG_LEFTSHOT, &a, sizeof a);
}
static void LeftGunFrame(uint32_t primary, uint32_t pistol)
{
    uint32_t pistolUnit = pistol ? UnitOf(pistol) : 0;
    /* her reload fills the left gun as her pistol's magazine goes in (more rounds than a frame ago). A pistol that is
     * full (one short too: the game counts the round in the chamber on top) or has no magazines left does not reload:
     * the left gun is then filled after as long as a reload takes. */
    static int pistolWas = -1;
    static double fillAt;
    static uint32_t pistolOf;
    int pr = pistol ? GunRounds(pistol) : -1;
    if (pistol != pistolOf) { pistolOf = pistol; pistolWas = pr; fillAt = 0; if (InterlockedExchange(&g_bothMode, 0)) InterlockedExchange(&g_modeSaid, 1); }   /* a new pistol's selector starts on its own round: TURNS */
    else { if (pr > pistolWas && pistolWas >= 0) { fillAt = 0; FillGun(primary, "her pistol reloaded"); } pistolWas = pr; }
    if (InterlockedExchange(&g_reloadPressed, 0) && pr >= 0 && fillAt == 0)
    {
        HfFn_OwnSpareAmmo spare = hf_fn_OwnSpareAmmo(self);
        void* sm = hf_global_WeaponManager(self);
        if (pr >= MagCapacity(pistol) - 1 || (spare && sm && spare(sm, pistol) == 0)) fillAt = g_now + 1.6;
    }
    if (fillAt > 0 && g_now >= fillAt) { fillAt = 0; FillGun(primary, "reloaded on its own"); }
    if (InterlockedExchange(&g_modeSaid, 0))
    {
        Log("two guns: %s", g_bothMode ? "both guns fire each click" : "the guns take turns, a click each");
    }

    static uint64_t infoFor;
    static uint32_t round, pellets, sound;
    static float rpm;
    static double next;
    static unsigned shots, told;
    uint64_t res = primary ? ResOfWield(primary) : 0;
    if (!res) return;
    if (res != infoFor)
    {
        infoFor = res;
        HfField pf = HF_FIELD(ProjectileWeapon, projectile), rf = HF_FIELD(WeaponRounds, primary_projectile), pc = HF_FIELD(ProjectileSettings, pellet_count);
        HfField rate = {HfProjectileWeapon_INFO, 0x08, 4, HF_TYPE_F32, __LINE__};
        HfLiveValue lv;
        round = 0; pellets = 1; rpm = 600; sound = 0;
        HfField sf = HF_FIELD(ProjectileWeapon, fire_single_audio_event);
        memset(&lv, 0, sizeof lv);
        if (hf->get_live(self, res, &sf, &lv) && lv.now.number > 0) sound = (uint32_t)lv.now.number;
        const char* from = "";
        round = RoundOf(res, &from);
        (void)pf; (void)rf;
        memset(&lv, 0, sizeof lv);
        if (hf->get_live(self, res, &rate, &lv) && lv.now.number > 0) rpm = (float)lv.now.number;
        memset(&lv, 0, sizeof lv);
        if (round && hf->get_live(self, (HfRef)round, &pc, &lv) && lv.now.number >= 1 && lv.now.number <= 32) pellets = (uint32_t)lv.now.number;
        Log("two guns: the left gun fires %016llx's round %u (%s; %u a shot), %.0f rpm, sound %08x", (unsigned long long)res, round, from, pellets, (double)rpm, sound);
    }
    /* a click waits up to 0.4 s for her arm to come out (75 ms from her side: a quick click was over by then) */
    static double clickUntil;
    if (InterlockedExchange(&g_leftClick, 0)) clickUntil = g_now + 0.4;
    int waiting = g_now < clickUntil;
    if (!g_leftHeld && !waiting) { next = 0; return; }
    if (!round || !g_aimOk || g_solveW < 0.5f) return;
    if (next > 0 && g_now < next) return;
    clickUntil = 0;
    HfFn_SpendRound spend = hf_fn_SpendRound(self);
    void* wm = hf_global_WeaponManager(self);
    int have = GunRounds(primary);
    if (have == 0) { if (told < 20) { told++; Log("two guns: the left gun's magazine is empty (reload her primary)"); } next = g_now + 0.3; return; }
    /* as the game fires a gun (docs/research/aiming.md): from its muzzle, the way the muzzle points. The left gun is
     * kept parallel to her pistol, so its shots go the way her pistol's muzzle points (0.5.59 flew toward a point 40 m
     * down her aim_weapon's line from her right hand: off target) */
    float from[3], d[3], pa[3];
    if (!MuzzleLine(pistolUnit, pa, d)) { static unsigned t2; if (t2++ < 3) Log("two guns: her pistol's muzzle was not found: the left gun waits"); return; }
    if (!LeftMuzzle(from))
    {
        const float* lh = TwoHand(g_solveArms ? g_solveArms : g_solveBody, "attach_hand_l");
        if (!lh) return;
        for (int k = 0; k < 3; k++) from[k] = lh[12 + k] + 0.45f * d[k];
    }
    for (uint32_t p = 0; p < pellets; p++)
    {
        float dir[3];
        memcpy(dir, d, sizeof dir);
        if (pellets > 1)
        {
            for (int k = 0; k < 3; k++) dir[k] += 0.05f * ((float)rand() / RAND_MAX - 0.5f) * 2;
            float l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
            for (int k = 0; k < 3; k++) dir[k] /= l;
        }
        LeftShot(round, from, dir);
    }
    /* the game's own spend (game.dll 0x744690), whatever holds its rounds; it looks the weapon up in the same map as
     * MagazineRounds, so a count read means it is there (AddMagazineRounds looks in the magazines' map, where her
     * shotgun was not: 0.5.57 crashed on its missing row; and below 1 it refills rather than takes) */
    if (spend && wm && have > 0) spend(wm, primary);
    EntitySound(atomic_load(&g_avatar), sound);
    MuzzleFlash(primary, g_two.root.unit, from, d);
    shots++;
    if (shots <= 60 || shots % 100 == 0) Log("two guns: the left gun has fired %u shots (magazine %d before this one)", shots, have);
    double every = 60.0 / (rpm > 30 ? rpm : 600);
    next = (next > 0 && g_now - next < every ? next : g_now) + every;
}

static void TwoGunsFrame(void)
{
    uint32_t me = atomic_load(&g_avatar), sl[8] = {0}, unit = AvatarUnit();
    uintptr_t rec = InventoryRecord(me);
    /* what she holds is the weapon event's (g_heldEntity): the record's held item (+0x10) is often empty with her pistol
     * out, and 0.5.38 to 0.5.40 waited on it (nothing showed, nothing was logged) */
    if (rec && ReadAt(rec, sl, sizeof sl)) sl[4] = g_heldEntity;
    else memset(sl, 0, sizeof sl);
    int on = s_twoGuns && kb_offCopyReady && g_alive && unit && sl[0] && sl[4] && sl[4] != sl[0] && IsPistol(g_heldRes) && !Defense();
    /* (why not, said when it changes while her pistol is out: 0.5.38 showed nothing for a minute of Assault) */
    static int said = -1;
    int pistolOut = g_alive && rec && sl[4] && IsPistol(g_heldRes);
    int why = !pistolOut ? 0 : 1 | (s_twoGuns ? 2 : 0) | (kb_offCopyReady ? 4 : 0) | (unit ? 8 : 0) | (sl[0] ? 16 : 0) | (sl[4] != sl[0] ? 32 : 0) | (!Defense() ? 64 : 0);
    if (why != said)
    {
        said = why;
        if (pistolOut)
            Log("two guns: her pistol is out: setting %d, engine calls %d, her unit %08x, primary %u, held %u, Defense %d (the Iron Horus on her back %u, held one-handed %d, pistol one-handed %d): %s",
                s_twoGuns, kb_offCopyReady, unit, sl[0], sl[4], Defense(), HorusOnBack(), OneHanded(g_heldRes), g_pistolOne, on ? "her primary goes in her left hand" : "nothing shown");
    }
    /* What her pistol hangs on: her body, or in first person the arms the game shows instead (a unit of the
     * Helldiver's rig; played 0.5.41: it changes each time she aims down the sight). Her left gun hangs on the same
     * one, so that it shows in both views. */
    uint32_t arms = unit;
    if (pistolOut && kb_offCopyReady)
    {
        static uint32_t saidOn;
        void* po = kb_offObj(UnitOf(sl[4]));
        uintptr_t parent = po ? Pointer((uintptr_t)po + 0x1D0) : 0;
        uint32_t ph = 0;
        if (parent && ReadAt(parent + 8, &ph, 4) && KbOffLive(ph) && (kb_offHas(ph, KbOffName("attach_hand_l")) & 1))
        {
            arms = ph;
            if (ph != saidOn)
            {
                saidOn = ph;
                Log("two guns: her pistol hangs on unit %08x (%s; resource %016llx)", ph, ph == unit ? "her body" : "the first-person arms", (unsigned long long)kb_offRes(ph));
            }
        }
    }
    InterlockedExchange(&g_twoOut, on && s_twoFire && g_inputStep ? 1 : 0);
    if (on && s_twoFire) LeftGunFrame(sl[0], sl[4]);
    if (!on) { InterlockedExchange(&g_solveOn, 0); g_solveW = 0; FpRestore("the two guns went"); IkRestore("the two guns went"); KbOffCopyLoose(&g_two); g_twoKnown = 0; g_twoSince = 0; return; }
    if (g_twoSince == 0) g_twoSince = g_now;
    uint32_t primary = UnitOf(sl[0]), pistol = UnitOf(sl[4]);
    if (!g_twoKnown)
    {
        const float* hr = TwoHand(unit, "attach_hand_r");
        float r[16], p[16];
        if (hr) memcpy(r, hr, sizeof r);
        const float* pw = hr && pistol ? kb_offWorldPose(pistol, 0) : NULL;
        if (!pw) return;
        memcpy(p, pw, sizeof p);
        for (int a = 0; a < 3; a++)
            for (int k = 0; k < 3; k++) g_twoHold[3 * a + k] = p[4 * a] * r[4 * k] + p[4 * a + 1] * r[4 * k + 1] + p[4 * a + 2] * r[4 * k + 2];
        for (int k = 0; k < 3; k++) g_twoHold[9 + k] = (p[12] - r[12]) * r[4 * k] + (p[13] - r[13]) * r[4 * k + 1] + (p[14] - r[14]) * r[4 * k + 2];
        float off = sqrtf(g_twoHold[9] * g_twoHold[9] + g_twoHold[10] * g_twoHold[10] + g_twoHold[11] * g_twoHold[11]);
        /* settled, her pistol is at the joint itself (0.000 m, played); read while she draws it, it was 4 to 8 cm off
         * and her left gun sat differently from one draw to the next: wait for it, then take the place as the joint's */
        if (off > 0.005f && g_now < g_twoSince + 1.5) return;
        g_twoHold[9] = g_twoHold[10] = g_twoHold[11] = 0;
        g_twoKnown = 1;
        Log("two guns: her right hand holds her pistol at (%.3f %.3f %.3f) in the hand's frame, %.3f m from its joint", (double)g_twoHold[9],
            (double)g_twoHold[10], (double)g_twoHold[11], (double)off);
    }
    /* The hold: the right hand's, turned about the gun's own x, y and z and moved along them. */
    float ax = s_twoTurn[0] * 0.01745329f, ay = s_twoTurn[1] * 0.01745329f, az = s_twoTurn[2] * 0.01745329f;
    float cx = cosf(ax), sx = sinf(ax), cy = cosf(ay), sy = sinf(ay), cz = cosf(az), sz = sinf(az);
    float t[9] = {cy * cz, cy * sz, -sy, sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy, cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy};
    float h[12];
    for (int a = 0; a < 3; a++)
        for (int k = 0; k < 3; k++) h[3 * a + k] = t[3 * a] * g_twoHold[k] + t[3 * a + 1] * g_twoHold[3 + k] + t[3 * a + 2] * g_twoHold[6 + k];
    for (int k = 0; k < 3; k++) h[9 + k] = g_twoHold[9 + k] + s_twoMove[0] * g_twoHold[k] + s_twoMove[1] * g_twoHold[3 + k] + s_twoMove[2] * g_twoHold[6 + k];
    /* Her left arm held out (her body's), and her left gun parallel to her pistol. The gun keeps its hold in her hand,
     * so it is her hand that is turned: the IK target's rotation is chosen for her hand's joint to come out as the
     * hold wants it against the pistol's axes (0.5.44 turned the gun in a hand left as the arm gave it: a wrong grip).
     * Her joint sits at X x target; X is measured once, 10 frames after the takeover (measured every frame it crashed
     * the game's IK in the probe). Until then, and when it cannot be measured, the gun is turned in her hand instead. */
    static int wristFrames;
    static float wrist[9];
    float xf[16], P[9], ppos[3] = {0, 0, 0};
    const float* pw2 = pistol ? kb_offWorldPose(pistol, 0) : NULL;
    int haveP = 0;
    if (pw2)
    {
        float pp[16];
        memcpy(pp, pw2, sizeof pp);
        memcpy(ppos, pp + 12, sizeof ppos);
        for (int a = 0; a < 3; a++)
            for (int k = 0; k < 3; k++) P[3 * a + k] = pp[4 * a + k];
        haveP = TwoClean(P);
    }
    if (g_solveHooked)
    {
        /* her left arm posed after the animation (AnimStepDetour); the gun kept parallel to her pistol in whatever turn
         * her hand has */
        static int told;
        IkRestore("her arm is posed after the game's animation");
        FpRestore("her arm is posed after the game's animation");
        /* only while she aims down her sights: otherwise her left hand moves as the game animates it */
        static double lastAt;
        double step = lastAt > 0 && g_now > lastAt ? g_now - lastAt : 0;
        lastAt = g_now;
        static double firedAt;   /* her arm stays out a moment after a click, for the next one */
        if (g_twoOut && g_firing) firedAt = g_now;
        int aimingNow = s_twoArm && (Aiming() == 1 || (g_twoOut && firedAt > 0 && g_now >= firedAt && g_now < firedAt + 0.5));
        float wv = g_solveW + (float)(aimingNow ? step : -step) / 0.15f;
        g_solveW = wv < 0 ? 0 : wv > 1 ? 1 : wv;
        g_solveBody = unit;
        g_solveArms = arms != unit ? arms : 0;
        InterlockedExchange(&g_solveOn, g_solveW > 0 ? 1 : 0);
        static int wasAim = -1;
        if (aimingNow != wasAim) { wasAim = aimingNow; if (!told++ || aimingNow) Log("two guns: %s", aimingNow ? "aiming: her left arm out beside her right" : "not aiming: her left arm the game's"); }
        /* the gun parallel to her pistol while she aims; otherwise it keeps its grip in her hand and swings with it
         * (turned every frame to the pistol, it swung about in her running hand) */
        const float* jl = haveP && g_solveW > 0.5f ? TwoHand(arms, "attach_hand_l") : NULL;
        if (jl)
        {
            float jj[16];
            memcpy(jj, jl, sizeof jj);
            for (int a = 0; a < 3; a++)
                for (int k = 0; k < 3; k++) h[3 * a + k] = P[3 * a] * jj[4 * k] + P[3 * a + 1] * jj[4 * k + 1] + P[3 * a + 2] * jj[4 * k + 2];
        }
        static int wasS;
        int inS = KbOffCopyPut(&g_two, primary, arms, "attach_hand_l", h);
        if (inS != wasS) Log("two guns: her primary's copy %s", inS ? "is in her left hand" : "could not be put in her left hand");
        wasS = inS;
        /* where each posed hand is at the next tick, against where it was put: far off means something poses it again
         * after the animation step (logged once an aim, a third of a second in) */
        static double aimSince;
        static int checked;
        if (!aimingNow) { aimSince = 0; checked = 0; }
        else if (aimSince == 0) aimSince = g_now;
        if (aimingNow && !checked && g_now - aimSince > 0.33)
        {
            checked = 1;
            for (int i = 0; i < 2; i++)
            {
                ArmNodes* an = &g_armNodes[i];
                if (!an->ok || !an->posed || !KbOffLive(an->unit)) continue;
                const float* hw = kb_offWorldPose(an->unit, an->hand);
                if (!hw) continue;
                float dx = hw[12] - an->target[0], dy = hw[13] - an->target[1], dz = hw[14] - an->target[2];
                Log("two guns: aiming, %s left hand is %.3f m from where it was put (%s)", i ? "the first-person" : "her body's", (double)sqrtf(dx * dx + dy * dy + dz * dz),
                    i ? (arms != unit ? "in first person" : "first person not shown") : (arms != unit ? "her body is hidden in first person" : "third person"));
                /* the gun's node and the gun itself against where they were put (first person: the node is carried) */
                const float* aw = an->att >= 0 ? kb_offWorldPose(an->unit, an->att) : NULL;
                const float* cw = KbOffLive(g_two.root.unit) ? kb_offWorldPose(g_two.root.unit, 0) : NULL;
                if (aw)
                {
                    float ax = an->attSet ? aw[12] - an->attAt[0] : 0, ay = an->attSet ? aw[13] - an->attAt[1] : 0, az = an->attSet ? aw[14] - an->attAt[2] : 0;
                    float hx = aw[12] - hw[12], hy = aw[13] - hw[13], hz = aw[14] - hw[14];
                    Log("two guns:   its attach_hand_l is %.3f m from the hand%s%.3f m from where it was carried; the gun is %s%.3f m from attach_hand_l (gun hangs on unit %08x)",
                        (double)sqrtf(hx * hx + hy * hy + hz * hz), an->attSet ? " and " : " (not carried) ", (double)sqrtf(ax * ax + ay * ay + az * az),
                        cw ? "" : "not there, ", cw ? (double)sqrtf((cw[12] - aw[12]) * (cw[12] - aw[12]) + (cw[13] - aw[13]) * (cw[13] - aw[13]) + (cw[14] - aw[14]) * (cw[14] - aw[14])) : 0.0,
                        g_two.root.unit);
                }
            }
        }
        static unsigned lastF;
        if (g_solveFrames / 600 != lastF) { lastF = g_solveFrames / 600; Log("two guns: her left arm posed %u frames (%u skipped)", g_solveFrames, g_solveSkips); }
        return;
    }
    int reach = s_twoArm && TwoReach(unit, xf);
    if (reach && wristFrames == 11 && haveP && g_arm.on)
    {
        float ht[9], d[9], xt[9], want[9];
        float hr[9] = {h[0], h[1], h[2], h[3], h[4], h[5], h[6], h[7], h[8]};
        TwoT(hr, ht);
        TwoMul(ht, P, d);
        TwoT(wrist, xt);
        TwoMul(xt, d, want);
        if (TwoClean(want)) memcpy(xf, want, sizeof want);
    }
    /* Her left hand where it was against her pistol when her wrist was measured: it moves as the pistol moves (a run's
     * sway, the recoil), so the arm swings with it. Held at her shoulder, only the wrist turned with the pistol. */
    static float rel[3];
    static int relOk;
    if (reach && haveP && wristFrames == 11 && g_arm.on && (relOk || arms == unit))
    {
        if (!relOk)   /* (measured in third person: in first person the pistol is the first-person arms', away from her body) */
        {
            for (int a = 0; a < 3; a++)
                rel[a] = (xf[9] - ppos[0]) * P[3 * a] + (xf[10] - ppos[1]) * P[3 * a + 1] + (xf[11] - ppos[2]) * P[3 * a + 2];
            relOk = 1;
            Log("two guns: her left hand follows her pistol from now on, %.3f %.3f %.3f in the pistol's axes", (double)rel[0], (double)rel[1], (double)rel[2]);
        }
        for (int k = 0; k < 3; k++) xf[9 + k] = ppos[k] + rel[0] * P[k] + rel[1] * P[3 + k] + rel[2] * P[6 + k];
    }
    int armOut = reach && IkHold(unit, xf);
    if (!armOut) { IkRestore(s_twoArm ? "her joints or her IK row are not there" : "two_guns_arm off"); wristFrames = 0; relOk = 0; }
    else if (wristFrames >= 0 && wristFrames < 11)
    {
        const float* jb = TwoHand(unit, "attach_hand_l");
        if (wristFrames < 10) wristFrames++;
        else if (jb)
        {
            float J[9], tt[9], tr[9] = {xf[0], xf[1], xf[2], xf[3], xf[4], xf[5], xf[6], xf[7], xf[8]};
            for (int a = 0; a < 3; a++)
                for (int k = 0; k < 3; k++) J[3 * a + k] = jb[4 * a + k];
            TwoT(tr, tt);
            TwoMul(J, tt, wrist);
            wristFrames = TwoClean(wrist) ? 11 : -1;
            Log(wristFrames > 0 ? "two guns: her wrist measured against the arm's target (rows %.2f %.2f %.2f / %.2f %.2f %.2f / %.2f %.2f %.2f): her hand is turned to the gun from now on"
                                : "two guns: her wrist could not be measured (%.2f %.2f %.2f / %.2f %.2f %.2f / %.2f %.2f %.2f): the gun is turned in her hand instead",
                (double)wrist[0], (double)wrist[1], (double)wrist[2], (double)wrist[3], (double)wrist[4], (double)wrist[5], (double)wrist[6], (double)wrist[7], (double)wrist[8]);
        }
    }
    /* in first person, the arms shown there are given the same target (it follows the pistol they hold) */
    if (armOut && arms != unit && relOk) { if (!FpHold(arms, xf)) FpRestore("their chain is not there"); }
    else FpRestore(arms == unit ? "third person" : "not ready");
    if (armOut && wristFrames != 11 && haveP)
    {
        const float* jl = TwoHand(arms, "attach_hand_l");
        if (jl)
        {
            float jj[16];
            memcpy(jj, jl, sizeof jj);
            for (int a = 0; a < 3; a++)
                for (int k = 0; k < 3; k++) h[3 * a + k] = P[3 * a] * jj[4 * k] + P[3 * a + 1] * jj[4 * k + 1] + P[3 * a + 2] * jj[4 * k + 2];
        }
    }
    static int was;
    if (arms != unit) IkProbe(arms);
    int in = KbOffCopyPut(&g_two, primary, arms, "attach_hand_l", h);
    if (in != was) Log("two guns: her primary's copy %s", in ? "is in her left hand" : "could not be put in her left hand");
    was = in;
}

static void Reset(const char* why)
{
    int start = !strcmp(why, "mission start");
    if (start) KitDecide();
    if (g_raises || g_zCasts || g_cCasts)
        Log("%s: barrier raised %u times, broken %u; Z %u times; C %u times, %u grenades went off", why, g_raises, g_broken, g_zCasts, g_cCasts, g_cBlasts);
    KbOffCopyForget(&g_two, "her primary");
    memset(&g_arm, 0, sizeof g_arm);
    memset(&g_fp, 0, sizeof g_fp);
    InterlockedExchange(&g_solveOn, 0);
    memset(g_armNodes, 0, sizeof g_armNodes);
    g_twoKnown = 0;
    g_twoSince = 0;
    AllOneHanded(0);
    if (start && kb_kit_on && s_oneHand) AllOneHanded(1);
    SidearmBack();
    g_secRes = 0;
    g_gripDone = 0;
    XAbort(why);
    CAbort(why);
    memset(g_charge, 0, sizeof g_charge);
    memset(g_killed, 0, sizeof g_killed);
    ChargeCount();
    g_ngren = 0;
    memset(g_prevOk, 0, sizeof g_prevOk);
    g_herRoundOf = 0;
    g_cLeft = 0;
    g_cCasts = g_cBlasts = 0;
    g_oldSupRes = g_oldPackRes = 0;
    g_oldSupE = 0;
    g_b = B_IDLE;
    memset(g_gone, 0, sizeof g_gone);
    g_plateUp = 0;
    g_plateNext = 0;
    MarksDrop();
    memset(g_mark, 0, sizeof g_mark);
    g_firstShotBlast = 0;
    g_lastMagOf = 0;
    g_lastTarget = 0;
    memset(g_foe, 0, sizeof g_foe);
    memset(g_foeRes, 0, sizeof g_foeRes);
    Drop(0, why);
    /* a mission's units go with it */
    g_bubble = g_bandOf = g_rig = 0;
    memset(g_band, 0, sizeof g_band);
    g_window = 0;
    g_shown = 0;
    g_popAt = 0;
    g_xLeft = g_zLeft = 0;
    ZEnd(why);
    ZOff(why);
    ZOffLeft(why);
    g_zPool = 0;
    g_zCasts = 0;
    g_raises = g_broken = 0;
    g_avatarNet = 0;
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: the game's modules are not build " BUILD "'s: her kit stays off"); return; }
    game = g;
    exe = x;
    HitsInstall("her barrier");
    StatusInstall();
    WieldPins();

    s_spawn = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    s_world = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    s_vis = (HfFn_UnitSetUnitVisibility)Fn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    s_wpose = (HfFn_UnitWorldPose)Fn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    s_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    s_can = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    s_node = (HfFn_UnitNode)Fn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    /* not mapped in every HellForge: found by their code (the pistol probe's) */
    s_has = (HfFn_UnitHasNode)Fn("UnitHasNode", 0x1FE590, "40 53 48 83 EC 20 8B DA E8 23 F3 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10");
    s_lpose = (HfFn_UnitLocalPose)Fn("UnitLocalPose", 0x1FC520, "40 53 48 83 EC 20 48 63 DA E8 92 13 EA FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    KbWorldInstall();   /* the game's raycast: where her grenades land */
    KbOffInstall();
    ArmSolveInstall();
    InputStepInstall();
    TextInstall();
    if (hf->code_matches(game + 0x13D0A90, "4C 89 4C 24 20 44 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 53 41 55 41 56 41 57"))
        s_addMarker = (AddHudMarkerFn)(game + 0x13D0A90);
    else Log("Effective Tactics: the game's ping is not the reviewed code: marks stay unseen");
    s_ready = s_spawn && s_world && s_vis && s_wpose && s_setPose && s_can && s_node;
    Log(s_ready ? "ready: her Iron Horus and barrier on %s" : "off: an engine function is missing (see above); %s does nothing", s_keys[1].label);
}

/* ---- for the HUD (read by the Hoshino HUD addon through LuaJIT's ffi; layout version 1, the same struct in
 * hoshino_hud.lua) ------------------------------------------------------------------------------------------------ */
typedef struct HoshinoHud
{
    uint32_t version, in_mission;
    float cd[3], cd_max[3];               /* seconds left, full: Z, X, C */
    uint32_t z_on, x_on, c_on, defense;
    float z_shield, z_shield_max, x_in;   /* Z's shield left, its most; the barrier's seconds left */
    uint32_t x_hits, x_hits_max, z_rounds;
    uint32_t keys[3];
    char key_label[3][24];
    uint32_t charges, plate_hits;   /* her grenades waiting; the plate's hits left (0: none on) */
} HoshinoHud;
static HoshinoHud g_hud = {1};
HF_MOD_EXPORT HoshinoHud* hoshino_hud_state(void)
{
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    g_hud.cd[0] = (float)fmax(0, g_zLeft);
    g_hud.cd_max[0] = s_zCd > 0 ? s_zCd : 1;
    g_hud.cd[1] = (float)fmax(0, g_xLeft);
    g_hud.cd_max[1] = s_xCd > 0 ? s_xCd : 1;
    g_hud.cd[2] = (float)fmax(0, g_cLeft);
    g_hud.cd_max[2] = s_cCd > 0 ? s_cCd : 1;
    uint32_t w = atomic_load(&g_zWeapon);
    g_hud.z_on = w != 0 || (g_zRound2 && g_zLeftLast > 0);   /* both guns' high-explosive rounds together */
    g_hud.z_rounds = (w && g_zLast > 0 ? (uint32_t)g_zLast : 0) + (g_zRound2 && g_zLeftLast > 0 ? (uint32_t)g_zLeftLast : 0);
    g_hud.z_shield = g_now <= g_zShieldUntil ? (float)fmax(0, g_zPool) : 0;
    g_hud.z_shield_max = s_zShield;
    g_hud.x_on = (uint32_t)atomic_load(&g_up);
    g_hud.x_in = g_hud.x_on ? (float)fmax(0, s_bubbleSeconds - (g_now - g_raisedAt)) : 0;
    int soaked = atomic_load(&g_soaked);
    g_hud.x_hits = g_hud.x_on && soaked < s_bubbleHits ? (uint32_t)(s_bubbleHits - soaked) : 0;
    g_hud.x_hits_max = (uint32_t)s_bubbleHits;
    g_hud.charges = (uint32_t)atomic_load(&g_charged);
    g_hud.c_on = g_hud.charges > 0;
    g_hud.plate_hits = g_defense && g_plateUp > 0 ? (uint32_t)g_plateLeft : 0;
    g_hud.defense = (uint32_t)g_defense;
    for (int i = 0; i < 3; i++)
    {
        g_hud.keys[i] = (uint32_t)s_keys[i].vk;
        memcpy(g_hud.key_label[i], s_keys[i].label, sizeof g_hud.key_label[i]);
    }
    return &g_hud;
}

/* ---- in-game key bindings: the HUD registers her three skills with Mod Bindings Menu and passes each press here ------ */
static atomic_int g_bindPress;
HF_MOD_EXPORT int hoshino_input(unsigned version, int skill)
{
    if (version != 1) return 0;
    if (skill >= 1 && skill <= 3) atomic_fetch_or(&g_bindPress, 1 << (skill - 1));
    return 1;
}
HF_MOD_EXPORT int hoshino_key(unsigned version, int skill, int* vk, int* mods)
{
    if (version != 1 || skill < 1 || skill > 3 || !vk || !mods) return 0;
    *vk = s_keys[skill - 1].vk;
    *mods = s_keys[skill - 1].mods;
    return 1;
}

/* ---- settings read and set by name (the options screen, the Mod Options Menu) ------------------------------------- */
static const KbOption kOptions[] = {
    {"x_cooldown", &s_xCd, NULL}, {"bubble_hits", NULL, &s_bubbleHits}, {"bubble_seconds", &s_bubbleSeconds, NULL}, {"bubble_grace", &s_bubbleGrace, NULL},
    {"bubble_radius", &s_bubbleRadius, NULL}, {"bubble_show", &s_bubbleShow, NULL}, {"bubble_fade", &s_bubbleFade, NULL},
    {"z_cooldown", &s_zCd, NULL}, {"z_shield", &s_zShield, NULL}, {"z_shield_seconds", &s_zSeconds, NULL},
    {"z_damage", &s_zDamage, NULL}, {"z_radius", &s_zRadius, NULL}, {"z_ap", NULL, &s_zAp},
    {"c_cooldown", &s_cCd, NULL}, {"c_damage", &s_cDamage, NULL}, {"c_radius", &s_cRadius, NULL}, {"c_fuse", &s_cFuse, NULL}, {"c_grace", &s_cGrace, NULL}, {"c_ap", NULL, &s_cAp},
    {"plate_every", &s_plateEvery, NULL}, {"plate_hits", NULL, &s_plateHits}, {"plate_cut", &s_plateCut, NULL}, {"close_combat", &s_crcs, NULL},
    {"tactics_chance", &s_etChance, NULL}, {"tactics_more", &s_etMore, NULL}, {"tactics_seconds", &s_etSeconds, NULL}, {"tactics_every", &s_etEvery, NULL},
    {"rapid_fire_damage", &s_hrfDamage, NULL}, {"vision_range", &s_tvRange, NULL}, {"vision_more", &s_tvMore, NULL}, {"suppress_more", &s_supMore, NULL},
    {"suppress_ap", NULL, &s_supAp}, {"one_handed", NULL, &s_oneHand}, {"two_guns", NULL, &s_twoGuns}, {"two_guns_turn_x", &s_twoTurn[0], NULL}, {"two_guns_turn_y", &s_twoTurn[1], NULL}, {"two_guns_turn_z", &s_twoTurn[2], NULL}, {"two_guns_x", &s_twoMove[0], NULL}, {"two_guns_y", &s_twoMove[1], NULL}, {"two_guns_z", &s_twoMove[2], NULL}, {"two_guns_arm", NULL, &s_twoArm}, {"two_guns_fire", NULL, &s_twoFire}, {"two_guns_fire_fn", NULL, &s_twoFnArm}, {"pistol_underbarrel", NULL, &s_pistolUnder}, {"pistol_drum", NULL, &s_pistolDrum}, {"pistol_sight", NULL, &s_pistolSight}, {"pistol_silencer", NULL, &s_pistolSilencer}, {"pistol_rpm", &s_pistolRpm, NULL}, {"fp_shield", NULL, &s_fpShield}, {"stow_drop", &s_stowDrop, NULL}, {"shield_tilt", NULL, &s_shieldTilt}, {"shield_tilt_degrees", &s_tiltDeg, NULL}, {"shield_tilt_fp", NULL, &s_tiltFp}, {"swap_key", NULL, &s_swapKey},
};
/* her waiting grenades, 5 floats each (x, y, z, fuse seconds left, 1 stuck to an enemy / 0 on the ground): how many */
HF_MOD_EXPORT int hoshino_charges(unsigned version, float* out, int max)
{
    if (version != 1 || !out || max <= 0 || !g_inMission || !kb_kit_on) return 0;
    int n = g_nChargeOut;
    if (n > max) n = max;
    memcpy(out, g_chargeOut, (size_t)n * 20);
    return n;
}
/* her view: the camera's place and forward (6 floats), for the HUD to find the game's camera by */
HF_MOD_EXPORT int hoshino_view(unsigned version, float* out)
{
    if (version != 1 || !out || !g_viewOk || !g_inMission) return 0;
    memcpy(out, g_viewOut, 24);
    return 1;
}
HF_MOD_EXPORT int hoshino_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int hoshino_option_set(const char* name, double value) { return OptionSet(name, value); }

static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();   /* the options screen's changes, in a mission or not */
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (game) PremiumFrame();   /* on the ship too: her options screen asks */
    if (!g_inMission || !game || !kb_kit_on) return;   /* (standing by: another kit is picked) */
    MyItems();
    g_defense = s_ready && Defense();
    atomic_store(&g_assault, !g_defense);
    g_xLeft = fmax(0, g_xLeft - dt);
    g_cLeft = fmax(0, g_cLeft - dt);
    g_zLeft = fmax(0, g_zLeft - dt);
    static int prev[3], armed[3];
    static double downAt[3];
    static unsigned long long fired[3];
    int focused = Focused();
    int mods = focused ? ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? KM_SHIFT : 0) | ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? KM_CTRL : 0) |
                         ((GetAsyncKeyState(VK_MENU) & 0x8000) ? KM_ALT : 0) : 0;
    int presses = atomic_exchange(&g_bindPress, 0);
    for (int i = 0; i < 3; i++)
    {
        int own = s_keys[i].vk == VK_SHIFT ? KM_SHIFT : s_keys[i].vk == VK_CONTROL ? KM_CTRL : s_keys[i].vk == VK_MENU ? KM_ALT : 0;
        int down = focused && (GetAsyncKeyState(s_keys[i].vk) & 0x8000) != 0 && (mods & ~own) == s_keys[i].mods;
        int press = presses >> i & 1;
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
        if (press && GetTickCount64() - fired[i] > 300 && g_alive && atomic_load(&g_avatar) && s_ready && (fired[i] = GetTickCount64(), 1))
        {
            if (i == 0) ZPress();
            else if (i == 1) XPress();
            else CPress();
        }
        prev[i] = down;
    }
    g_frame++;
    XFrame();
    ZFrame();
    ZCopyFrame();
    SidearmFrame();
    PistolGripFrame();
    PistolModeFrame();
    TwoGunsFrame();
    OwnFrame();
    GoneFrame();
    FirstPersonFrame();
    {
        static int was;
        int down = s_swapKey && Focused() && (GetAsyncKeyState(s_swapKey) & 0x8000) && !(GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
                   !(GetAsyncKeyState(VK_SHIFT) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000);
        if (down && !was && g_alive) BPress();
        was = down;
    }
    BFrame();
    CFrame();
    HerRound();
    PoolFrame(dt);
    ChargesFrame();
    PlateFrame();
    MarksFrame();
    RapidFireFrame();
    BandsFrame();
    BubbleFrame();
    CleanseFrame();
}

#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
/* the options screen's SKILLS view: {setting} her value, {setting%} as a percentage */
static const KbOpSkill kSkills[] = {
    {0, "TACTICAL SUPPRESSION", "Refills the magazine of the weapon in her hands. Until she reloads, every round of it lands as a "
        "high-explosive blast ({z_damage} damage), hit or miss, and her hits pierce armour {z_ap}. With it, a shield on her that "
        "takes {z_shield} damage, for {z_shield_seconds} s at most. Cooldown {z_cooldown} s."},
    {1, "STRENGTHENED DEFENSIVE STANCE", "Gives her the Iron Horus on her back if she does not have it and draws a weapon, so the "
        "shield comes up, then raises her barrier: no damage, stagger, flinch, knockdown or harmful status reaches her or "
        "her shield until it has taken {bubble_hits} hits (one every {bubble_grace} s at most) or {bubble_seconds} s pass. Cooldown {x_cooldown} s."},
    {2, "CONCENTRATED BREAKTHROUGH", "Her pistol in hand, the shield stowed, then three grenades. Each waits where it lands, stuck "
        "to an enemy it lands on, and goes off ({c_damage} damage) when she shoots it, when that enemy dies, or after "
        "{c_fuse} s. Cooldown {c_cooldown} s."},
    {-1, "GUARD: PLATE REPLACEMENT", "Every {plate_every} s a plate cuts the damage she takes by {plate_cut%} for {plate_hits} hits."},
    {-1, "GUARD: CLOSE-RANGED COMBAT SYSTEM", "She deals {close_combat%} more damage and takes less."},
    {-1, "GUARD: EFFECTIVE TACTICS", "Her hits have a {tactics_chance%} chance to mark an enemy for {tactics_seconds} s: it takes "
        "{tactics_more%} more damage from her."},
    {-1, "ASSAULT: HANDGUN RAPID FIRE", "Emptying her magazine sets off a blast of {rapid_fire_damage} on her last target, or on the enemy nearest it if that one is dead."},
    {-1, "ASSAULT: EXPANDED TACTICAL VISION", "Her hits beyond {vision_range} m deal {vision_more%} more damage."},
    {-1, "ASSAULT: SUPPRESSION ATTACKS", "Her hits deal {suppress_more%} more damage and pierce {suppress_ap} more armour. "
        "Concentrated Breakthrough reloads her at once, and her next hit sets off a blast."},
};
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
/* Her pistol in the arsenal, to look at with its attachments in the armory: on its own unit (her pistol's model; the
 * unit's name is the weapon's identity, so not the one C's pistol entity has), a copy of the SMG-37 Defender, a primary:
 * only primaries have a mastery track in this build, and the customize screen is made from it (no secondary has one).
 * For looking at only: in hand it is the Defender. Its options are the game's
 * items her F9 options use, copied onto it (add_attachment), her silencer as a muzzle and her magazine. Item ids are the
 * game's (found by FindItems and PistolReady in play). Its unit is the laser's (its underbarrel joint 7 cm back), as the
 * P-2's own laser is its default there. Not added for now: it waits for a test in the armory. */
static __attribute__((unused)) void ArsenalPistol(const HfApi* api, HfMod* mod)
{
    static uint32_t weapon[1];
    HfWeapon w = {sizeof w};
    static const char* const kOwn[] = {"WeaponCustomizationComponentData", NULL};
    w.base = HF_ITEM_SMG37_DEFENDER;
    w.own_components = kOwn;   /* its defaults set to hers (PistolReady); else shared with the Defender's */
    w.unit = "yui/hoshino/pistol_arsenal";
    w.designation = "P-2H";
    w.name = "Hoshino's Pistol";
    w.description = "Hoshino's sidearm, to look at in the armory: its attachments are the ones her Concentrated Breakthrough options offer. Fires as the SMG-37 Defender.";
    if (!api->add_weapon || !(weapon[0] = api->add_weapon(mod, &w))) { api->log(mod, "arsenal: her pistol was not added"); return; }
    if (api->size < offsetof(HfApi, add_attachment) + sizeof api->add_attachment || !api->add_attachment)
    { api->log(mod, "arsenal: her pistol %08x added without attachments (HellForge too old for them)", weapon[0]); return; }
    static const struct { uint32_t base; const char* name; const char* text; int ours; } kItems[] = {
        {0xCD55C088u, "yui/hoshino/a_laser", "Laser Sight", 0},
        {0xA051BF6Bu, "yui/hoshino/a_grenadier", "Grenade Launcher (the One-Two's)", 0},
        {0xFC0659C0u, "yui/hoshino/a_shotgun", "Shotgun (the Arbitrator's)", 0},
        {0x3E186F1Fu, "yui/hoshino/a_flamer", "Flamethrower (the Stoker's)", 0},
        {0xDF4F1322u, "yui/hoshino/a_drum", "Drum (the Liberator's)", 0},
        {0x469F34D9u, "yui/hoshino/a_pistol_reflex", "Pistol Reflex Sight", 0},
        {0xB7303DA1u, "yui/hoshino/a_reflex", "Reflex Sight", 0},
        {0x4672A011u, "yui/hoshino/a_holo", "Holographic Sight", 0},
        {0x322A9233u, "yui/hoshino/a_reddot", "2x Tube Red Dot", 0},
        {0x0A702474u, "yui/hoshino/a_silencer", "Silencer", 1},
        {0x116E8A0Fu, "yui/hoshino/a_magazine", "Her Magazine", 2}};   /* a copy of the P-2s magazine with her own model, seated in her grip */
    int added = 0;
    for (unsigned i = 0; i < sizeof kItems / sizeof kItems[0]; i++)
    {
        HfAttachment a = {sizeof a};
        a.base = kItems[i].base;
        a.name = kItems[i].name;
        a.name_text = kItems[i].text;
        a.unit = kItems[i].ours == 1 ? PISTOL_SILENCER : kItems[i].ours == 2 ? PISTOL_MAG : 0;
        a.weapons = weapon;
        a.weapon_count = 1;
        uint32_t id = api->add_attachment(mod, &a);
        if (!id) { api->log(mod, "arsenal: %s was not added to her pistol", kItems[i].text); continue; }
        added++;
        if (kItems[i].ours == 2) g_arsenalMag = id;
        if (kItems[i].base == 0xCD55C088u) g_arsenalLaser = id;
    }
    g_arsenalWeapon = weapon[0];
    api->log(mod, "arsenal: her pistol is loadout item %08x, with %d of %u attachments", weapon[0], added, (unsigned)(sizeof kItems / sizeof kItems[0]));
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    RosterJoin("hoshino", "Hoshino");
    KbActInit();   /* co-op: a joiner's explosions, projectiles and statuses are asked of the host */
    if (!KbMsgOn(MSG_LEFTSHOT, "left gun shot", sizeof(KbAskShot), sizeof(KbAskShot), LeftShotMessage)) Log("co-op: the left gun's shots could not be set up: a joiner's will not fire");
    kb_ini = "hoshino.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    KB_SETTINGS(kSettings);
    kb_damage_taken = DamageTaken;
    kb_hit_taken = HitTaken;
    kb_carried_taken = CarriedTaken;
    kb_hit_before = HitBefore;
    kb_damage_dealt = DamageDealt;
    KB_OPTIONS(kOptions);
    LoadSettings();
    kb_op_skills = kSkills;
    kb_op_choice_off = ChoiceOff;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Blue Archive's Abydos Foreclosure Task Force president: holds the line behind her Iron Horus.";
    kb_op_portrait = kOpIcon;   /* (her icon until a portrait of her own) */
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "hoshino", "Hoshino", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, s_optionsKey);
    api->log(mod, "Hoshino %s: %s gives her the Iron Horus and raises her barrier", VERSION, s_keys[1].label);
    if (s_badKey) api->log(mod, "hoshino.ini: a key could not be read (bits %d: s1, s2, s3); its default stays", s_badKey);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* Z's blast: the Orbital Gatling Barrage's high-explosive shell impact, dealing a copy of its damage set to z_damage
     * at PROJECTILES_READY */
    HfDamage heDamage = {sizeof heDamage};
    heDamage.base = HF_DAMAGE_EAGLE_110MM_ROCKET_PODS_AND_1_OTHER_367;
    heDamage.name = "yui/hoshino/he_damage";
    g_heDamage = api->add_damage(mod, &heDamage);
    HfExplosion he = {sizeof he};
    he.base = HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT;
    he.name = "yui/hoshino/he_blast";
    he.damage = g_heDamage;
    he.inner_radius = s_zRadius * 0.5f;
    he.outer_radius = s_zRadius;
    he.shockwave_radius = s_zRadius;
    g_heBlast = g_heDamage ? api->add_explosion(mod, &he) : 0;
    if (!g_heBlast || api->on(mod, HF_EVENT_PROJECTILES_READY, RowsReady, NULL)) api->log(mod, "Z: its blast was refused: her rounds pierce armour but set nothing off");
    /* her Iron Horus: an SH-20 of her own wearing this mod's rig (the SH-20's joints, collision and animations, nothing
     * to see); the bands are placed on it every frame */
    HfEntity horus = {sizeof horus};
    horus.base = HF_ENTITY_SH20_BALLISTIC_SHIELD_BACKPACK;
    horus.name = "yui/hoshino/iron_horus";
    horus.unit = "yui/hoshino/rig";
    horus.own_all = 1;
    horus.designation = "IH-1";
    horus.title = "Iron Horus";
    horus.description = "Hoshino's folding shield. Held up whenever a one-handed weapon is in hand.";
    g_horus = api->add_entity ? api->add_entity(mod, &horus) : 0;
    /* C's grenades: the One-Two's grenade, harmless in flight, with no blast of its own; their blast and Handgun Rapid
     * Fire's are set at PROJECTILES_READY */
    HfDamage soft = {sizeof soft};
    soft.base = HF_DAMAGE_G12_HIGH_EXPLOSIVE_DETONATION;   /* free content (the GP-31 is premium) */
    soft.name = "yui/hoshino/grenade_flight";
    soft.scale = 0.0001f;
    HfProjectile gren = {sizeof gren};
    gren.base = HF_PROJECTILE_ARGL21_ONETWO;
    gren.name = "yui/hoshino/grenade";
    gren.damage = api->add_damage(mod, &soft);
    g_grenType = gren.damage ? api->add_projectile(mod, &gren) : 0;
    HfProjectile both = {sizeof both};
    both.base = HF_PROJECTILE_SMG37_DEFENDER;
    both.name = "yui/hoshino/two_guns_both";
    g_bothRound = api->add_projectile(mod, &both);
    HfDamage chargeDamage = {sizeof chargeDamage};
    chargeDamage.base = HF_DAMAGE_G12_HIGH_EXPLOSIVE_DETONATION;
    chargeDamage.name = "yui/hoshino/grenade_damage";
    g_chargeDamage = api->add_damage(mod, &chargeDamage);
    HfExplosion cb = {sizeof cb};
    cb.base = HF_EXPLOSION_EAGLE_AIRSTRIKE_PAYLOAD_IMPACT;   /* its look (Yui's pick); its package loads with C's */
    cb.name = "yui/hoshino/grenade_blast";
    cb.damage = g_chargeDamage;
    cb.inner_radius = s_cRadius * 0.5f;
    cb.outer_radius = s_cRadius;
    g_chargeBlast = g_chargeDamage ? api->add_explosion(mod, &cb) : 0;
    HfDamage hrfDamage = {sizeof hrfDamage};
    hrfDamage.base = HF_DAMAGE_EAGLE_110MM_ROCKET_PODS_AND_1_OTHER_367;
    hrfDamage.name = "yui/hoshino/rapid_fire_damage";
    g_hrfDamage = api->add_damage(mod, &hrfDamage);
    HfExplosion hb = {sizeof hb};
    hb.base = HF_EXPLOSION_ORBITAL_PRECISION_STRIKE_SHELL_IMPACT;   /* its look (Yui's pick); its package loads with C's */
    hb.name = "yui/hoshino/rapid_fire_blast";
    hb.damage = g_hrfDamage;
    hb.inner_radius = 1.0f;
    hb.outer_radius = 2.0f;
    g_hrfBlast = g_hrfDamage ? api->add_explosion(mod, &hb) : 0;
    if (!g_grenType || !g_chargeBlast) api->log(mod, "C: its grenades or their blast were refused: C gives her pistol only");
    /* a support weapon (the Stalwart's records: its package loads, and a dropped one can be picked up again; a dropped
     * sidearm cannot) that fires, reloads and is customized as the SMG-37 Defender: the P-2's package, which holds its
     * sounds, is not one HellForge loads (silent shots, played), the Defender's is */
    static const HfEntityPart pistolParts[] = {
        {"WeaponDataComponentData", HF_ENTITY_SMG37_DEFENDER},     {"WeaponMagazineComponentData", HF_ENTITY_SMG37_DEFENDER},
        {"WeaponReloadComponentData", HF_ENTITY_SMG37_DEFENDER},   {"ProjectileWeaponComponentData", HF_ENTITY_SMG37_DEFENDER},
        {"WeaponCustomizationComponentData", HF_ENTITY_SMG37_DEFENDER}, {NULL, 0}};
    HfEntity pistol = {sizeof pistol};
    pistol.base = HF_ENTITY_M105_STALWART;
    pistol.parts = pistolParts;
    pistol.name = "yui/hoshino/pistol";
    pistol.unit = "yui/hoshino/pistol";
    pistol.own_all = 1;
    pistol.designation = "P-2H";
    pistol.title = "Hoshino's Pistol";
    pistol.description = "Hoshino's pistol, for when the Iron Horus is on her back.";
    g_pistolRes = api->add_entity ? api->add_entity(mod, &pistol) : 0;
    if (!g_pistolRes || api->on(mod, HF_EVENT_ENTITIES_READY, PistolReady, NULL)) api->log(mod, "C: her pistol was not added: C draws her own sidearm");
    api->log(mod, g_horus ? "her Iron Horus is entity %016llx" : "her Iron Horus was not added: X does nothing", (unsigned long long)g_horus);
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) && api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) &&
             api->subscribe(mod, HF_ON_STAT, OnStat, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Hoshino stays off");
    return 0;
}
