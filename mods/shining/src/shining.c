/* Shining (yui.shining): Shining from Arknights as a companion, not a kit. Call her in with her stratagem and she
 * walks with the squad as another body in the fight, and keeps it alive.
 *
 * What she is: a copy of the SEAF squad's medic (battlefront_seaf_soldier_medic, entity 14453b8fcb040099) with a health
 * record of her own. The medic's own AI walks, fights and stims hurt Helldivers with its stim pistol; the mod tells her
 * where to go, sizes her heals and runs her skills. Until a Shining model pack exists she wears the medic's body.
 *
 * Her heal (Yui: "she only heals via the stim pistol she's carrying ... base healing amount is 42 HP total"): a dart of
 * hers on a Helldiver is the game's own stim status; the mod lets it run until it has given `stim_heal` health (times
 * her skills' bonus) by rewriting that status's own record on the Helldiver as it lands. In exchange she goes to the most hurt Helldiver
 * first, not the nearest.
 *
 * Her skills (`skill` in shining.ini: 1, 2 or 3, or 4 for all three), all used by herself:
 *   1 Creed         +`creed_bonus` healing for `creed_time` s, then `creed_cooldown` s; starts when a Helldiver near her is hurt
 *   2 Auto Protect  charges in `protect_cooldown` s; her next dart also raises a barrier bubble on the Helldiver it heals,
 *                   which takes `protect_pool` damage or lasts `protect_time` s
 *   3 Creed Field   +`field_bonus` healing and +`field_armor` armour rating on Helldivers within `range` m of her (and on
 *                   her) for `field_time` s, then `field_cooldown` s; starts when a Helldiver near her is hurt
 *
 * Herself: `health` health with her body parts' health raised to match (the medic's head has 75: one hit there killed
 * her at 750 in 0.1.0), the Helldiver's own share of a blast (0.50, read from the Helldiver's health record at game
 * start) and an armour rating of `armor` (100: the Helldiver's medium armour, no change). `repair` of her health back each
 * second once `repair_after` s have passed without a hit.
 * Armour rating to damage taken, from the game's code (the dump; Yui: "the armour calc can be looked directly"): a
 * Helldiver's armour value is the average of the worn pieces' weight class (light 0, medium 1, heavy 2: the armory's
 * 50 / 100 / 150) plus the armour passive's bonus (key AFAE3B47, added: Extra Padding 1.0, Unflinching 0.5); a hit adds
 * the body part's own value and clamps the sum to -1 .. 3 (InitHitInfo, game.dll+0x12A15E0), and the damage factor is
 * read off a 5-point line (game.dll+0x129C940, its table at +0x21CEFF0): -1 1.66, 0 1.25, 1 1.00, 2 0.75, 3 0.65.
 * So 50 points of the armory's rating are 1, and the game counts nothing past 200 (3): the mod carries the line on
 * for its own armour (ArmorFactor below), so Creed Field's +600 on medium armour is 0.16 of the damage. Each Helldiver's own value is asked of the game (game.dll+0x878160).
 *
 * She follows the Helldiver she is looking after (a spot beside them, sent every 0.5 s), and more than 40 m behind for
 * 3 s she is put 3 m from them. One Shining at a time: called again while she lives, she is brought to the new beacon.
 *
 * Co-op (built in, not played yet): the beacon is told on the thrower's machine; a joined machine sends it to the host
 * and the host spawns her, walks her and runs her skills, sharing which are on (share_set). The machine that applies a
 * dart's status or a hit to a Helldiver sizes the heal and applies the armour and the barrier.
 *
 * For tests without a throw: %LOCALAPPDATA%\HellForgeMods\shining.txt, one line "<number> call" (3 m in front of you)
 * "<number> remove", or "<number> hurt <health>" (your own Helldiver's health written down, to test her heals); a line
 * is done once, numbers rising. Also "injure <health>", "armor", "beacon <stratagem type>" (that stratagem 25 m in
 * front of you, with no beacon) and "drop <m>" (you, that far up in the air: a death for the Reinforce test).
 *
 * 0.7.0: her own stratagems (stratagems.h): four picks on her screen (F6), Resupply and Reinforce.
 * 0.9.0: her upgrades (upgrades.h): promotion, trust, skill masteries and her stratagems, bought on the ship with
 * requisition and common samples. Test file: "<number> grant" gives everything. */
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
#include "hellforge_globals.h"

#define BUILD "25480438"
#define VERSION "0.34.0"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"
#include "arsenal.h"
#include "kitbase/kb_wallet.h"

#define MEDIC UINT64_C(0x14453B8FCB040099)
#define MAGIC 0x314E4853u    /* "SHN1": a joined player's beacon */
#define MAGIC_S 0x324E4853u  /* "SHN2": the host's skill row */
#define MAGIC_R 0x354E4853u  /* "SHN5": a box of her Supply Pack for a joined Helldiver */
#define MAGIC_P 0x334E4853u  /* "SHN3": a joined machine used the Auto Protect charge */
#define F_CREED 1u
#define F_FIELD 2u
#define F_PROTECT 4u   /* charged */
#define F_SUPPORT 8u   /* shared only: her support weapon is in her hands */

/* settings (shining.ini beside the mod, read at game start) */
static float s_range = 15, s_stimHeal = 42, s_creedBonus = 0.67f, s_creedTime = 20, s_creedCd = 42;
static float s_protectCd = 30, s_protectPool = 150, s_protectTime = 8, s_fieldBonus = 0.4f, s_fieldArmor = 600, s_fieldTime = 30, s_fieldCd = 90;
static float s_armor = 100, s_allyArmor = 100, s_armorStep = 0.8f, s_armorCap = 0.9f, s_bubbleRadius = 1.1f, s_repair = 0.015f, s_repairAfter = 6, s_cooldown = 180;
static int s_health = 900, s_skill = 4;
static int g_foeAsk, g_shotAt;
static uint64_t g_foeRes1 = HF_ENTITY_SCOUT_RAIDER;
static uint32_t g_testFoe[12];
static int g_somOffset;   /* test file "mapoff <m>": her map marker drawn that far east of her, to see it apart from the Helldiver's */
static int i_hud = 1, i_mapIcon = 1;   /* her panel on the HUD and her marker on the map (hud.h) */
static float s_ledgerHidden = 1;   /* wbpay.h */
static float s_bunkerHold = 20;
static float s_bunkerPose = 2.5f, s_bunkerFace = 53, s_bunkerAiPause = 1, s_bunkerWalk = 15, s_bunkerRelease = 0.3f, s_bunkerStand = 0.9f, s_bunkerHands = 2, s_bunkerJab = 1, s_bunkerJabLead = 0.5f;
static float s_resupplyEvery = 300, s_reinforceAfter = 12, s_menuKey = VK_F6, s_beaconLight = 0, s_upgrades = 1, s_thrownBall = 1, s_ballGravity = 13.0f, s_lmdRate = 1, s_autoDrop = 1, s_returnAfter = 180, s_countAsPlayer = 1, s_selfHealAt = 0.5f, s_selfHealEvery = 8, s_menuSounds = 1;
/* her upgrades' levels (upgrades.h): promotion 0..3, trust 0..1, the three skills' masteries 0..3 */
enum { MODE_SHINING, MODE_PLAIN, MODE_OFF, MODE_N };
static atomic_int g_optMode;
static int g_mode;
static int g_up[5], g_upShared, g_hostPromo = 3, g_missionFresh = 1, g_rejoin, g_modeSaid, g_takeOne;
static double g_returnAt, g_podUntil, g_herDownAt;
static unsigned g_selfDarts;
static uint32_t g_podCargoE;
static float g_podAt[3];
static int BareCall(int type, const float at[3]);
static uintptr_t StratRow(uint32_t type);

static uint64_t g_res, g_bubbleRes;
static uint32_t g_type;
static atomic_uint g_she;
static int g_mine;              /* this machine walks her and runs her skills (the host, or solo) */
static float g_shePos[3];
static atomic_int g_sheKnown;
static int32_t g_sheHp, g_sheMax;
static double g_sheHurtAt, g_sheSince;
static unsigned g_sent, g_warps, g_darts, g_repairs, g_barriers, g_creeds, g_fields;
static double g_healed;
static int g_ready;
/* her skills: the host's clocks, and the flags every machine goes by */
static double g_creedUntil, g_creedReady, g_fieldUntil, g_fieldReady, g_protectReady;
static atomic_uint g_flags;
static uint32_t g_flagsShared = 0xFFFFFFFFu;
/* her darts: the stim status's type (learnt from her first dart) and the game's status receivers */
static atomic_uint g_stimType;

typedef struct Diver
{
    atomic_uint e;
    float pos[3];
    int32_t hp;
    int inRange;
    double hurtAt, armorAt;
    float armor;         /* the game's armour value of this Helldiver (1 = the armory's 100) */
    /* a dart's heal being counted */
    atomic_int dart;            /* a dart landed since the last frame */
    int treating, lastTick;
    double treatAt, tickAt, budget, given;
    int fitted;
    /* Auto Protect's barrier */
    double barrierUntil, pool;
    uint32_t bubble;         /* the barrier's ball: a unit of the mod's own shader (shaders/barrier.hlsl) */
    int bubbleShown;
    double fieldSince;       /* Creed Field reached this one then (0: not in it) */
} Diver;
static Diver g_divers[8];
static Diver g_sheBall;      /* her own ball in Creed Field (0.28.0) */
static int32_t g_maxHp;

static uint32_t Role(void)
{
    HfSession s;
    memset(&s, 0, sizeof s);
    hf->session(self, &s);
    return s.role;
}
static int32_t MaxHealth(void)
{
    HfField f = HF_FIELD(Health, health);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    if (hf->get_live(self, AVATAR, &f, &v) && v.now.number >= 1 && v.now.number < 100000) g_maxHp = (int32_t)v.now.number;
    return g_maxHp > 0 ? g_maxHp : 138;
}
static int UnitPos(uint32_t e, float p[3]) { uint32_t u = UnitOf(e); return u && UnitNode(u, 0, p); }
/* a skill is hers once her promotion opens it (Auto Protect at Elite 1, Creed Field at Elite 2), and the .ini lets it */
static int Has(int skill)
{
    int promo = s_upgrades > 0.5f ? g_up[0] : 3;
    if (g_mode == MODE_PLAIN) return 0;   /* "No kit": a plain Helldiver */
    return (s_skill == skill || s_skill == 4) && (skill == 1 || (skill == 2 && promo >= 2) || (skill == 3 && promo >= 3));
}
static float HealBonus(uint32_t flags) { return 1 + (flags & F_CREED ? s_creedBonus : 0) + (flags & F_FIELD ? s_fieldBonus : 0); }
/* damage taken at an armour value (1 = the armory's 100). Up to 3 it is the game's own table. Past 3, where the game
 * stops counting, the mod goes on (Yui: "add more steps with 50 armor point per step with diminishing returns capped at
 * 90% DR"): each further step keeps `armor_step` of what is left above the floor `1 - armor_cap`, so 3 0.65, 4 0.54,
 * 5 0.45, 6 0.38, 8 0.28, 10 0.22, 13 0.16 and never under 0.10. Only the mod's own armour (Creed Field) gets there. */
static float GameArmorFactor(float a)
{
    static const float at[5] = {3, 2, 1, 0, -1}, f[5] = {0.65f, 0.75f, 1.0f, 1.25f, 1.66f};
    if (a >= at[0]) return f[0];
    for (int i = 1; i < 5; i++) if (a >= at[i]) return f[i] + (a - at[i]) / (at[i - 1] - at[i]) * (f[i - 1] - f[i]);
    return f[4];
}
static float ArmorFactor(float a)
{
    float floor_ = 1 - s_armorCap;
    if (a <= 3 || floor_ >= 0.65f) return GameArmorFactor(a);
    return floor_ + (0.65f - floor_) * powf(s_armorStep, a - 3);
}
static float Units(float rating) { return (rating - 50) / 50; }   /* the armory's rating as the game's armour value */
typedef float (*RatingFn)(void*, uint32_t);
static RatingFn g_rating;
/* a Helldiver's armour value now (kit and passive); the setting's when the game cannot be asked */
static float DiverArmor(uint32_t e)
{
    float a = g_rating ? g_rating(NULL, e) : Units(s_allyArmor);
    return isfinite(a) && a >= -1 && a <= 20 ? a : Units(s_allyArmor);
}

/* ---- settings -------------------------------------------------------------------------------------------------- */
static void LoadSettings(void)
{
    char path[MAX_PATH * 2];
    wchar_t wide[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s\\shining.ini", hf->mod_folder(self));
    FILE* f = MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, (int)(sizeof wide / sizeof wide[0])) ? _wfopen(wide, L"r") : NULL;
    if (!f) { Log("no shining.ini: the defaults"); return; }
    char line[160], key[48];
    float v;
    static const struct { const char* key; float* f; int* i; float lo, hi; } rows[] = {
        {"range", &s_range, 0, 3, 60}, {"stim_heal", &s_stimHeal, 0, 1, 1000}, {"creed_bonus", &s_creedBonus, 0, 0, 10}, {"creed_time", &s_creedTime, 0, 1, 600},
        {"creed_cooldown", &s_creedCd, 0, 0, 600}, {"protect_cooldown", &s_protectCd, 0, 1, 600}, {"protect_pool", &s_protectPool, 0, 1, 100000},
        {"protect_time", &s_protectTime, 0, 1, 120}, {"field_bonus", &s_fieldBonus, 0, 0, 10}, {"field_armor", &s_fieldArmor, 0, 0, 5000}, {"field_time", &s_fieldTime, 0, 1, 600},
        {"field_cooldown", &s_fieldCd, 0, 0, 600}, {"armor", &s_armor, 0, 0, 5000}, {"armor_step", &s_armorStep, 0, 0.1f, 1}, {"armor_cap", &s_armorCap, 0, 0.35f, 0.99f}, {"bubble_radius", &s_bubbleRadius, 0, 0.5f, 5}, {"ally_armor", &s_allyArmor, 0, 0, 5000},
        {"repair", &s_repair, 0, 0, 1}, {"repair_after", &s_repairAfter, 0, 0, 120}, {"cooldown", &s_cooldown, 0, 5, 1200},
        {"resupply_every", &s_resupplyEvery, 0, 30, 3600}, {"bunker_pose", &s_bunkerPose, 0, 0, 4}, {"bunker_release", &s_bunkerRelease, 0, 0, 2}, {"bunker_ai_pause", &s_bunkerAiPause, 0, 0, 1}, {"bunker_walk", &s_bunkerWalk, 0, 1, 60}, {"bunker_face", &s_bunkerFace, 0, -180, 180}, {"bunker_hold", &s_bunkerHold, 0, 0, 120}, {"ledger_hidden", &s_ledgerHidden, 0, 0, 1}, {"bunker_stand", &s_bunkerStand, 0, 0.3f, 3}, {"bunker_hands", &s_bunkerHands, 0, 0, 2}, {"bunker_jab", &s_bunkerJab, 0, 0, 1}, {"bunker_jab_lead", &s_bunkerJabLead, 0, 0, 3}, {"reinforce_after", &s_reinforceAfter, 0, 0, 300}, {"menu_key", &s_menuKey, 0, 0, 254}, {"thrown_ball", &s_thrownBall, 0, 0, 1}, {"ball_gravity", &s_ballGravity, 0, 0, 60}, {"lmd_rate", &s_lmdRate, 0, 0, 10}, {"auto_drop", &s_autoDrop, 0, 0, 1}, {"return_after", &s_returnAfter, 0, 0, 3600}, {"self_heal_at", &s_selfHealAt, 0, 0, 1}, {"menu_sounds", &s_menuSounds, 0, 0, 1}, {"self_heal_every", &s_selfHealEvery, 0, 1, 600}, {"count_as_player", &s_countAsPlayer, 0, 0, 1}, {"beacon_light", &s_beaconLight, 0, 0, 2}, {"upgrades", &s_upgrades, 0, 0, 1},
        {"health", 0, &s_health, 50, 20000}, {"hud", 0, &i_hud, 0, 1}, {"map_icon", 0, &i_mapIcon, 0, 1}, {"skill", 0, &s_skill, 1, 4}};
    while (fgets(line, sizeof line, f))
    {
        if (sscanf(line, " %47[a-z_] = %f", key, &v) != 2) continue;
        for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++)
            if (!strcmp(key, rows[i].key))
            {
                v = v < rows[i].lo ? rows[i].lo : v > rows[i].hi ? rows[i].hi : v;
                if (rows[i].f) *rows[i].f = v; else *rows[i].i = (int)v;
            }
    }
    fclose(f);
}

#include "stratagems.h"

/* ---- her arrival ----------------------------------------------------------------------------------------------- */
static float g_callAt[3];
static int g_call;
static double g_callSince;
static void HostCall(const float at[3], const char* whose)
{
    memcpy(g_callAt, at, 12);
    g_call = 1;
    g_callSince = g_now;
    Log("%s beacon at %.1f %.1f %.1f", whose, (double)at[0], (double)at[1], (double)at[2]);
}
static void Fresh(void)
{
    g_sheSince = g_sheHurtAt = g_now;
    g_sheHp = g_sheMax = 0;
    g_creedUntil = g_fieldUntil = 0;
    g_creedReady = g_fieldReady = g_now + 3;
    g_protectReady = g_now + s_protectCd;
    StratReset();
}
/* A hellpod's stratagem names two entities: what it brings and the pod that brings it (the arrival time is read from
 * the second: game.dll+0x6ADED0, rows with the hellpod trait and two or more entities). With her alone the game put
 * her on the ground at once (0.14.0's first test). So her row gets the Machine Gun Sentry's pod behind her. */
static uint64_t g_podCargo[2];
static int PodCargo(void)
{
    static int done;
    uintptr_t mine = StratRow(g_type), theirs = StratRow(HF_STRATAGEM_AMG43_MACHINE_GUN_SENTRY), list = theirs ? Pointer(theirs + 0x98) : 0;
    uint32_t n = 0, two = 2;
    uint64_t have[4] = {0};
    if (done) return done > 0;
    done = -1;
    if (!mine || !list || !ReadAt(theirs + 0xA0, &n, 4) || n < 2 || n > 4 || !ReadAt(list, have, n * 8ull) || !have[1]) { Log("her hellpod: the sentry's row names %u entities: no pod to borrow", n); return 0; }
    g_podCargo[0] = g_res;
    g_podCargo[1] = have[1];
    uint64_t* at = g_podCargo;
    if (hf->write(mine + 0x98, &at, 8) || hf->write(mine + 0xA0, &two, 4)) { Log("her hellpod: her row could not be written"); return 0; }
    Log("her hellpod: the sentry's row names %u entities (%016llx, %016llx); hers now brings her in the second", n, (unsigned long long)have[0], (unsigned long long)have[1]);
    done = 1;
    return 1;
}
static void CallFrame(void)
{
    if (!g_call) return;
    uint32_t she = atomic_load(&g_she);
    float at[3] = {g_callAt[0], g_callAt[1], g_callAt[2] + 0.5f}, zero[3] = {0, 0, 0};
    if (she && Alive(she))
    {
        g_call = 0;
        if (g_setPosition) { g_setPosition(NULL, she, at); if (g_setVelocity) g_setVelocity(NULL, she, zero); }
        Log("she is out already (entity %u): brought to the beacon", she);
        return;
    }
    if (!g_res) { g_call = 0; return; }
    int r = KbLoadFor(MEDIC);
    if (r != HF_PACKAGE_RESIDENT)
    {
        if (!r || g_now - g_callSince > 10) { Log("she cannot come: the medic's package %s", r ? "did not load in 10 s" : "was refused"); g_call = 0; }
        return;
    }
    g_call = 0;
    /* 0.14.0 (Yui: "she should arrive in her own hellpod, no smoke, no voice line, and discard the stratagem route"):
     * her own stratagem type is a hellpod's whose payload is her, called with no beacon and no thrower's voice. She is
     * taken up when the pod sets her down (OnSpawn). Without the pod in 20 s she is put there as before. */
    int direct = g_podUntil < 0;
    if (direct) g_podUntil = 0;
    else if (g_type && PodCargo() && BareCall((int)g_type, g_callAt))
    {
        g_podUntil = g_now + 20;
        memcpy(g_podAt, g_callAt, 12);
        Log("her hellpod is called to %.1f %.1f %.1f", (double)g_callAt[0], (double)g_callAt[1], (double)g_callAt[2]);
        return;
    }
    if (g_type && !direct)
    {
        uintptr_t row = StratRow(g_type);
        uint32_t delivery = 99, n = 0;
        if (row) { ReadAt(row + 0x3C, &delivery, 4); ReadAt(row + 0xA0, &n, 4); }
        Log("her hellpod could not be called (type %u: row %p, delivery %u, %u payload)", g_type, (void*)row, delivery, n);
    }
    g_podUntil = 0;
    uint32_t e = KbSpawnEntity(g_res, at, "Shining");
    if (!e) return;
    atomic_store(&g_she, e);
    g_mine = 1;
    Fresh();
    Log("Shining is out: entity %u at %.1f %.1f %.1f", e, (double)at[0], (double)at[1], (double)at[2]);
}
static void PodFrame(void)
{
    if (g_podCargoE)
    {
        float p[3];
        uint32_t e = g_podCargoE;
        g_podCargoE = 0;
        if (!EntityPos(e, p)) memcpy(p, g_podAt, 12);
        Log("her hellpod is down at %.1f %.1f %.1f (its cargo, entity %u, taken away: %s): she steps out", (double)p[0], (double)p[1], (double)p[2], e, KbRemoveEntity(e, g_res) ? "yes" : "refused");
        memcpy(g_callAt, p, 12);
        g_call = 1;
        g_callSince = g_now;
        g_podUntil = -1;   /* CallFrame: not by pod this time */
        return;
    }
    if (g_podUntil <= 0) return;
    if (atomic_load(&g_she)) { g_podUntil = 0; return; }
    if (g_now < g_podUntil) return;
    Log("her hellpod did not bring her in 20 s: she is put there");
    memcpy(g_callAt, g_podAt, 12);
    g_call = 1;
    g_callSince = g_now;
    g_podUntil = -1;   /* CallFrame: not by pod this time */
}
typedef struct CallMsg { uint32_t magic; float at[3]; } CallMsg;
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (g_ready) StratSeen(e->type, e->position);
    if (g_ready && e->type == HF_STRATAGEM_RESUPPLY && g_arPackOn == PACK_SUPPLY && atomic_load(&g_she) && g_arBoxes < 4)
    {
        uint32_t left = (uint32_t)++g_arBoxes;
        if (g_arDeposit) hf->write(g_arDeposit, &left, 4);
    }
    /* a Reinforce while she is down brings her back with it: her pod 5 m from the beacon */
    if (g_ready && e->type == 124 && g_herDownAt && !atomic_load(&g_she) && !g_call && !g_podUntil && Role() != HF_SESSION_JOINER)
    {
        float at[3] = {e->position[0] + 5, e->position[1], e->position[2]};
        Log("a Reinforce while she is down (%.0f s): she comes back with it", g_now - g_herDownAt);
        g_herDownAt = 0;
        g_returnAt = 0;
        g_rejoin = 0;
        g_takeOne = 1;
        HostCall(at, "the Reinforce's");
    }
    /* her own type is her hellpod now, called by the mod only: nothing to do when it activates */
}
static void OnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)info;
    uint32_t magic = 0;
    if (!g_ready || e->bytes < 4 || Role() != HF_SESSION_HOST) return;
    memcpy(&magic, e->data, 4);
    if (magic == MAGIC_P && e->bytes == 4) { g_protectReady = g_now + s_protectCd; Log("co-op: a joined machine used the Auto Protect charge"); return; }
    CallMsg m;
    if (magic != MAGIC || e->bytes != sizeof m) return;
    memcpy(&m, e->data, sizeof m);
    if (!isfinite(m.at[0]) || !isfinite(m.at[1]) || !isfinite(m.at[2])) return;
    HostCall(m.at, "a joined player's");
}
static atomic_uint g_boxFor;   /* on a joined machine: the Helldiver (network id) her box is for */
static void OnShare(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfShareEvent* s = (const HfShareEvent*)(const void*)info;
    uint32_t w[2] = {0, 0};
    if (s->key == MAGIC_U) { UpShared(s); return; }
    if (s->key == MAGIC_R) { uint32_t r[3]; if (s->bytes == sizeof r) { memcpy(r, s->value, sizeof r); if (r[0] == MAGIC_R) atomic_store(&g_boxFor, r[1]); } return; }
    if (s->key != MAGIC_S || g_mine) return;
    if (s->bytes == sizeof w) memcpy(w, s->value, sizeof w);
    atomic_store(&g_flags, w[0] == MAGIC_S ? w[1] & ~F_SUPPORT : 0);
    atomic_store(&g_arHeld, w[0] == MAGIC_S && (w[1] & F_SUPPORT) ? 3 : 1);
}
/* The game's seats (Koleda's "Let's Go For a Spin!", from Seat Probe and Yui's private dump: offsets only): the seater
 * manager [game+0x3326D78] (hash +0x20, 64-byte entries at [+0x48]: +0 the seat collection, +0x10 the seat), the seat
 * collections [game+0x3326D88] (100-byte entries at [+0x48]). A bunker's button is a seat collection of one seat, and
 * a SEAF trooper is a seater like a Helldiver (0.22.0's run: her entity is among the seaters). */
typedef void (*SetEnteringFn)(void* S, uint32_t index, uint32_t coll, uint32_t entrance, uint8_t instant);
typedef void (*RpcEnteringFn)(int peers, uint32_t seater, uint32_t coll, uint32_t entrance);
typedef uint32_t (*SeatNodeFn)(void* C, uint32_t coll, uint32_t seater, uint32_t entrance);
typedef void (*SetSeatNodeFn)(void* S, uint64_t unused, uint32_t coll, uint32_t seater, uint32_t node);
typedef void (*RpcSeatNodeFn)(int peers, uint32_t coll, uint32_t seater, uint32_t node);
typedef void (*SeaterUpdateFn)(void* S, uint32_t index);
typedef void (*SeaterLeaveFn)(void* S, uint32_t seater);
typedef void (*SeatMarkFn)(void* C, uint64_t index, uint32_t seat);
static SetEnteringFn g_setEntering;
static RpcEnteringFn g_rpcEntering;
static SeatNodeFn g_seatNode;
static SetSeatNodeFn g_setSeatNode;
static RpcSeatNodeFn g_rpcSeatNode;
static SeaterUpdateFn g_seaterUpdate;
static SeaterLeaveFn g_seaterLeave;
static SeatMarkFn g_seatTaken, g_seatFree;   /* the collection's own side: its seat marked taken / free (its bit, sent to the others, and what its kind does about it) */
static void SeatPins(void)
{
    struct { void** slot; uintptr_t at; const char* bytes; } k[] = {
        {(void**)&g_setEntering, 0x63A7B0, "40 53 55 56 57 41 55 41 56 41 57 48 81 ec c0 00 00 00 48 8b 05 47 18 00 02"},
        {(void**)&g_seatNode, 0x636A30, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 48 89 7c 24 20 41 55 41 56 41 57 48 83 ec 20 33 f6"},
        {(void**)&g_setSeatNode, 0x63E1A0, "45 85 c0 0f 84 91 03 00 00 4c 8b dc 53 57 41 54 48 83 ec 70 48 8b 05 55 de ff 01"},
        {(void**)&g_seaterUpdate, 0x639B40, "48 89 5c 24 18 55 56 57 41 54 41 55 41 56 41 57 48 81 ec 00 01 00 00 0f 29 b4 24 f0 00 00 00"},
        {(void**)&g_rpcEntering, 0xBEA400, "48 89 5c 24 10 44 89 4c 24 20 57 48 83 ec 60 48 8b 05 fa 1b a5 01"},
        {(void**)&g_rpcSeatNode, 0xBE22B0, "48 89 5c 24 10 44 89 4c 24 20 57 48 83 ec 60 48 8b 05 4a 9d a5 01"},
        {(void**)&g_seatTaken, 0x6344D0, "48 89 5c 24 08 48 89 6c 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57"},
        {(void**)&g_seatFree, 0x6349B0, "48 89 5c 24 18 55 56 57 41 54 41 55 41 56 41 57 48 83 ec 30 48 8b 41 38"},
        {(void**)&g_seaterLeave, 0x63ADA0, "48 83 ec 28 3b 15 76 8e e4 02 4c 8b 1d c7 bf ce 02 74 6f 45 8b 53 28"}};
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
        if (!hf->code_matches(game + k[i].at, k[i].bytes)) { Log("the seats: game.dll+0x%llX is not the reviewed code: she does not help with bunker doors", (unsigned long long)k[i].at); g_setEntering = NULL; return; }
        else *k[i].slot = (void*)(game + k[i].at);
    Log("the seats are ready (the game's seat code): she can take a bunker's second button");

}
/* seat a seater at once in a collection's seat; 0: not done */
static int SeatIn(uint32_t who, uint32_t coll, uint32_t seat)
{
    uintptr_t S = Pointer(game + 0x3326D78), C = Pointer(game + 0x3326D88), entries;
    uint32_t idx = 0;
    if (!g_setEntering || !who || !coll || !S || !C || !Lookup(S + 0x20, who, 1048576, &idx) || idx >= 65536 || !(entries = Pointer(S + 0x48))) return 0;
    g_setEntering((void*)S, idx, coll, seat, 1);
    g_rpcEntering(-2, who, coll, seat);
    hf->write(entries + 64ull * idx + 0x10, &seat, 4);
    uint32_t node = g_seatNode((void*)C, coll, who, seat);
    g_setSeatNode((void*)S, 0, coll, who, node);
    g_rpcSeatNode(-2, coll, who, node);
    g_seaterUpdate((void*)S, idx);
    return 1;
}
/* a collection's seat marked taken (1) or free (0), as the game does when a seat is asked for or left */
static int SeatMark(uint32_t coll, uint32_t seat, int taken)
{
    uintptr_t C = Pointer(game + 0x3326D88);
    uint32_t idx = 0;
    if (!g_seatTaken || !C || !coll || !Lookup(C + 0x20, coll, 1048576, &idx) || idx >= 256) return 0;
    (taken ? g_seatTaken : g_seatFree)((void*)C, idx, seat);
    return 1;
}
/* the seat collection a seater is in (0: none) */
static uint32_t SeatOf(uint32_t who)
{
    uintptr_t S = Pointer(game + 0x3326D78), entries;
    uint32_t idx = 0, in = 0;
    if (!who || !S || !Lookup(S + 0x20, who, 1048576, &idx) || idx >= 65536 || !(entries = Pointer(S + 0x48)) || !ReadAt(entries + 64ull * idx, &in, 4)) return 0;
    return in;
}
/* the bunker with two buttons (the editor's names: Bunker Cache, Cache Button, Cache Button Left) */
#define BUNKER UINT64_C(0x4A1E3050743501DE)
#define BUNKER_BTN UINT64_C(0x574D028263CB630A)
#define BUNKER_BTN_L UINT64_C(0x81A827B78F077BEC)
static struct { uint32_t e; uint64_t res; } g_bunk[32];
static atomic_int g_bunkN;
static int g_testSafe;
/* 0.22.0 (Yui: "see if we can get the companion to help with the bunker door, it's probably a mounting point like the
 * FRV that Koleda uses and animates the skeleton interacting with it itself"). It is: a Helldiver holding a bunker's
 * button is seated in it (its seat collection is the button), and the door opens with both buttons' seats taken.
 * While a Helldiver holds one button she is seated at the other by the game's seat code, which puts her there with
 * her hand on the panel; when nobody holds the first any more she leaves hers. On the machine that walks her. */
static uint32_t g_herButton;
static float Flat2(const float a[3], const float b[3]) { return (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]); }
static int BunkIndex(uint32_t e) { for (int k = 0; k < atomic_load(&g_bunkN) && k < 32; k++) if (g_bunk[k].e == e && g_bunk[k].res != BUNKER) return k; return -1; }
static int g_bunkHoldLong;   /* the hold in progress was made longer (BunkerFrame) */
static uint32_t g_bunkToldFor;
static int g_bunkPhase, g_bunkDone[32];
static HfFn_UnitCrossfadeAnimation g_crossfade;
static int g_bunkAnimSent, g_bunkJab;
/* 0.27.0: the live build's SEAF soldier presses bunker buttons, with animations this build's does not have. Two of them
 * are played on her with the engine's crossfade (hellforge-data.json brings them from the player's Steam copy): the
 * reach to the button, then the held press, looped. The "idle" event gives her back to her state machine. */
#define CLIP_BUTTON_REACH 0xE7BE25DBFF4DB50Aull
#define CLIP_BUTTON_HOLD 0x306E62D4F1106A69ull
#define ANIM_IDLE 0xFF6F5373u
static int g_bunkClip;
static double g_bunkHoldAt;
static float g_bunkPoseFor = 1.6f;
static double g_bunkAt;
static float g_bunkSpot[3], g_bunkOut[3];
/* 0.25.0 (Yui: "maybe we can look into the live copy to backport the pose"). Nothing needs bringing over: the SEAF
 * soldier's own state machine in this build already has the Helldiver's three interaction events (read from the
 * game's archives on Yui's PC, this build's and the live one's alike: interact, interact_loop, interact_exit among
 * its 434 event names; the live copy has 32 more animations and 21 more states, none needed here). So she is stood in
 * front of her button, turned to it, and sent "interact" by the game's animation event call (Blaze's SendAnim:
 * game.dll+0x808810 on the manager at +0x3326DE8), and "interact_exit" when she is done. */
#define ANIM_INTERACT 0xE4A4586Du
#define ANIM_INTERACT_LOOP 0x8AFC16AAu
#define ANIM_INTERACT_EXIT 0xAF3401F8u
/* 0.25.1 (Yui, with 0.25.0: "the pose kind of broke and only stowed the weapon away, not pressing the button;
 * afterward the weapon stayed stowed but her hand still grips, gripping air"). "interact" is only the hands being
 * freed. The press itself is the Helldiver's seat action for a button (game.dll+0x1187FB0's case 4: the event
 * E86F3C8C), which her state machine has too, and "equip_weapon" is in it for the weapon coming back. */
#define ANIM_BUTTON 0xE86F3C8Cu
/* 0.26.1: what a Helldiver's body is really sent, from 0.26.0's watch in Yui's run: "cache_button_hold" (F56011D9) as
 * the hold begins and "cache_button_release" (DCE1EC3A) as it ends, with "weapon_switch" around them. The SEAF
 * soldier's state machine has neither, in this build or the live one (its 434 and 455 event names read from the
 * archives): there is no button animation for her body to play. And "interact" puts her weapon away for good (0.25.0
 * to 0.26.0: none of equip_weapon, stim_pistol and emote_equip brought it back; Yui: "nothing returns the gun and she
 * just gets stuck in the stim pistol pose without the stim pistol"), so it is off by default. What her body does have
 * is "stim_melee", her stim jab at arm's length: that is her press, weapon in hand. */
#define ANIM_STIM_JAB 0x77370B04u
#define ANIM_EQUIP 0x7B7F267Cu
/* 0.26.0: what a Helldiver's own body is sent while it presses a bunker button, so her press can be the same events
 * and not a guess (0.25.1's guess was a climb: Yui: "she did a weird climbing animation"). The engine's animation
 * event call (its unit table's +0x370, as Blaze hooks it) is watched for the local Helldiver's unit: the last 48
 * events are kept and written to the log when a button is held, and for 4 s after. */
typedef uint64_t (*Fn4)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static Fn4 s_trigger;
static struct { atomic_uint ev, hers; _Atomic unsigned long long ms; } g_evRing[48];
static atomic_uint g_evN, g_evUnit, g_evHerUnit;   /* 0.27.1: hers too, to see what the game sends her at the press */
static uint64_t TriggerDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{

    uint32_t unit = atomic_load(&g_evUnit);
    uint32_t her = atomic_load(&g_evHerUnit);
    if ((unit && (uint32_t)a == unit) || (her && (uint32_t)a == her)) { unsigned n = atomic_fetch_add(&g_evN, 1) % 48; atomic_store(&g_evRing[n].ev, (uint32_t)b); atomic_store(&g_evRing[n].hers, her && (uint32_t)a == her); atomic_store(&g_evRing[n].ms, GetTickCount64()); }
    return s_trigger(a, b, c, d);
}
static void EventWatch(uint32_t me, int holding)
{
    static int hooked;
    static double next, until;
    static unsigned told;
    if (!hooked && g_now >= next)
    {
        size_t xs = 0;
        uintptr_t x = hf->module_base("helldivers2.exe", &xs), g = Pointer(game + 0x3326308), unitApi = g ? Pointer(g + 0x18) : 0, t = unitApi ? Pointer(unitApi + 0x370) : 0;
        next = g_now + 2;
        if (t && t >= x && t < x + xs) { hooked = hf->hook(self, t, (void*)TriggerDetour, (void**)&s_trigger) ? -1 : 1; Log("the Helldiver's animation events %s", hooked > 0 ? "are watched (for the bunker press)" : "could not be watched"); }
    }
    atomic_store(&g_evUnit, me ? UnitOf(me) : 0);

    if (holding && g_now > until) { told = atomic_load(&g_evN) > 48 ? atomic_load(&g_evN) - 48 : 0; Log("a Helldiver holds a bunker button: its body's animation events, the last ones and those to come:"); }
    if (holding) until = g_now + 4;
    if (g_now > until) return;
    unsigned long long now = GetTickCount64();
    for (unsigned n = atomic_load(&g_evN); told < n; told++)
        Log("  %s animation event %08x, %.1f s ago", atomic_load(&g_evRing[told % 48].hers) ? "HER" : "Helldiver", atomic_load(&g_evRing[told % 48].ev), (double)(now - atomic_load(&g_evRing[told % 48].ms)) / 1000);
}
static struct { double at; uint32_t e, event; const char* what; } g_animLater[4];
static void AnimLater(uint32_t e, uint32_t event, double at, const char* what)
{
    for (int i = 0; i < 4; i++) if (!g_animLater[i].at) { g_animLater[i].at = at; g_animLater[i].e = e; g_animLater[i].event = event; g_animLater[i].what = what; return; }
}
typedef void (*AnimEventFn)(void* mgr, uint32_t entity, uint32_t event, uint8_t flag, uint32_t one);
static int SendAnim(uint32_t entity, uint32_t event)
{
    static AnimEventFn anim;
    if (!anim && hf->code_matches(game + 0x808810, "48 89 5C 24 18 56 57 41 57 48 83 EC 20 3B 15")) anim = (AnimEventFn)(game + 0x808810);
    void* mgr = (void*)Pointer(game + 0x3326DE8);
    if (!anim || !mgr || !entity) return 0;
    anim(mgr, entity, event, 0, 1);
    return 1;
}
/* her weapon back in her hands after the press. 0.25.1's "equip_weapon" alone, 0.7 s after "interact_exit", did not
 * bring it (Yui: "she didn't draw her gun afterward"), so the other two of her state machine's events that could are
 * sent after it, a second apart: the log's times against what is seen say which one does it. */
static void BunkArms(uint32_t she)
{
    if (!g_bunkAnimSent) return;
    SendAnim(she, ANIM_INTERACT_EXIT);
    AnimLater(she, ANIM_EQUIP, g_now + 0.8, "her weapon back: equip_weapon");
    AnimLater(she, 0xF163D17Bu, g_now + 1.8, "her weapon back: stim_pistol");
    AnimLater(she, 0x29504328u, g_now + 2.8, "her weapon back: emote_equip");
    g_bunkAnimSent = 0;
}
/* where she stands for a button: bunker_stand m out from it, on the door's side (the way from the bunker's middle to
 * the point between its two buttons), at the bunker's own height */
static int BunkSpot(uint32_t button, uint32_t other, float spot[3], float face[3])
{
    float b[3], o[3], c[3], best = 15 * 15;
    int found = 0;
    if (!UnitPos(button, b) || !UnitPos(other, o)) return 0;
    for (int k = 0; k < atomic_load(&g_bunkN) && k < 32; k++)
    {
        float p[3];
        if (g_bunk[k].res != BUNKER || !UnitPos(g_bunk[k].e, p) || Flat2(p, b) > best) continue;
        best = Flat2(p, b); memcpy(c, p, 12); found = 1;
    }
    if (!found) return 0;
    float fx = (b[0] + o[0]) / 2 - c[0], fy = (b[1] + o[1]) / 2 - c[1], n = sqrtf(fx * fx + fy * fy);
    if (n < 0.3f) return 0;
    spot[0] = b[0] + fx / n * s_bunkerStand; spot[1] = b[1] + fy / n * s_bunkerStand; spot[2] = c[2] + 0.3f;
    face[0] = b[0] + fx / n * (s_bunkerStand + 1.3f); face[1] = b[1] + fy / n * (s_bunkerStand + 1.3f); face[2] = c[2] + 0.3f;   /* the point further out she comes in from */
    return 1;
}

/* her press as a Helldiver's is asked for (0.23.0: the button's own flow event goes to its unit with who did it), then
 * she is seated and her seat marked taken */
static int BunkPress(uint32_t she, uint32_t button)
{
    uintptr_t im = Pointer(game + 0x3326D68);
    uint8_t out[32] = {0};
    /* 0.24.3 (Yui, with 0.24.2: "the door didn't open, prompt is gone still"). The runs side by side: the door
     * answered in 0.23.0 (press, seat, mark taken, from a button nobody had been seated at) and in 0.24.0 (after her
     * pose: let go, seat marked free, then the same), and not in 0.24.1 and 0.24.2, which pressed after her pose
     * without marking the seat free first. A seat she has been put in at once and left stays held on the button's
     * side, and the press then does nothing. So the seat is marked free before every press. */
    SeatMark(button, 0, 0);
    if (im && hf->code_matches(game + 0x979570, "48 89 4C 24 08 53 56 57 41 54 41 55 41 56 48 83 EC 58"))
        ((void* (*)(uintptr_t, void*, uint32_t, uint32_t, uint32_t))(game + 0x979570))(im, out, button, she, 0);
    else Log("the bunker: the interaction request is not the reviewed code: she is seated without a press");
    /* 0.24.1: her seat is no longer marked taken or free by the mod (0.22.0's idea, never shown to be needed): 0.24.0
     * marked it free up to three times for one taken, against the game's own count, and the game then crashed with a
     * damaged heap on the way back to the ship (Yui: "crashed when going back to the ship"). Unproven as the cause. */
    /* 0.24.2 (Yui, with 0.24.1: "button didn't engage ... and the button she interacts with loses the interact
     * prompt"): the mark is needed after all, so it is back, once: taken here, and never freed by the mod (the game
     * frees a seat itself as a seater leaves it, which is what made 0.24.0's count run over). */
    if (!SeatIn(she, button, 0)) return 0;
    SeatMark(button, 0, 1);
    return 1;
}
/* 0.27.2 (Yui: "she turns when pressing the button, might be the AI trying to take control, can we turn that off
 * temporarily?"). Her behaviour (617, the SEAF trooper's) is paused by its stage: the behaviour record's +8 (the
 * BehaviourManager's records, 0x1F8 bytes each) is the stage its update switches on, and stage 0 is "not entered", which
 * runs nothing. The stage she was in is kept and written back, so she carries on where she was: SetBehaviour to
 * another behaviour and back was tried and starts her behaviour over from stage 1, where she stood still.
 * Returns 1 when it did something. */
static uint32_t g_aiStage, g_aiWho;
static int AiPause(uint32_t she, int pause)
{
    uintptr_t bm = Pointer(game + 0x3326740), recs = bm ? Pointer(bm + 0x60) : 0;
    uint32_t idx = 0, w[3] = {0}, zero = 0;
    if (!she || !recs || !Lookup(bm + 0x40, she, 1048576, &idx) || !ReadAt(recs + 0x1F8ull * idx, w, sizeof w)) return 0;
    if (pause)
    {
        if (g_aiWho == she || w[2] == 0 || w[0] == 0 || w[0] > 693) return 0;
        if (hf->write(recs + 0x1F8ull * idx + 8, &zero, 4)) return 0;
        g_aiWho = she; g_aiStage = w[2];
        return 1;
    }
    if (g_aiWho != she) return 0;
    g_aiWho = 0;
    if (w[2] != 0) return 0;   /* something else moved her stage: left as it is */
    return !hf->write(recs + 0x1F8ull * idx + 8, &g_aiStage, 4);
}
/* 0.27.7 (Yui: "her gun is still stowed away"). The seat's own code stows it: a bunker button's seat puts its
 * seater's weapon away when the hold starts (game.dll+0x11A7800, from the seat graph's first node) and a Helldiver's
 * comes back by the player's own weapon switch, which a SEAF soldier has nothing like. The game's "weapon back in
 * hand" for an entity (game.dll+0x11A7900: its last weapon slot switched to and its equipment state set 0) is called
 * for her once she is off the button. */
static void BunkWeaponBack(uint32_t she)
{
    HfFn_EntityDescriptor desc = hf_fn_EntityDescriptor(self);
    uint8_t* d = she && desc ? desc(she) : NULL;
    if (!d || !hf->code_matches(game + 0x11A7900, "40 53 48 83 EC 20 8B 51 08 48 8B D9 E8")) { Log("the bunker: her weapon is NOT taken back out (%s)", d ? "the game's code is not the reviewed one" : "her descriptor does not read"); return; }
    ((void (*)(uint8_t*))(game + 0x11A7900))(d);
    Log("the bunker: her weapon is taken back out");
}
/* her body turned to face a way (radians, seen from above, the way her y axis is to point), by the game's own Rotation
 * component: its manager (game.dll+0x33264A0: a map of entities at +0x38, records of 0x298 bytes at [+0x58]) keeps her
 * turn as a quaternion at the record's +0 (about the upright, by the angle of her x axis) and the way she faces twice
 * as (cos, sin, 0) at +0x10 and +0x1C; the engine's own rotation write on her unit does nothing (the game writes it
 * back from here). Found in game: 0.28.1. */
static int FaceWrite(uint32_t she, float a)
{
    uintptr_t rm = Pointer(game + 0x33264A0), big = rm ? Pointer(rm + 0x58) : 0;
    uint32_t idx = 0;
    float h = (a - 1.5707963f) / 2, rec[10] = {0, 0, sinf(h), cosf(h), cosf(a), sinf(a), 0, cosf(a), sinf(a), 0};
    if (!big || !Lookup(rm + 0x38, she, 1048576, &idx) || idx >= 65536) return 0;
    return !hf->write(big + 0x298ull * idx, rec, sizeof rec);
}
/* how her reach lies against the button, logged as she lets go: the way her body's root faces (its y axis, from the
 * engine's world pose: the Unit table's +0x90), the way to her farthest node at arm's height (the reaching hand), and
 * the way to the button, as angles seen from above (minus: to the right). */
static void BunkReachLog(uint32_t she)
{
    uint32_t u = UnitOf(she);
    uintptr_t api = Pointer(game + 0x3326308), unitApi = api ? Pointer(api + 0x18) : 0, wp = unitApi ? Pointer(unitApi + 0x90) : 0;
    float root[3], b[3], best[3] = {0, 0, 0}, reach2 = 0;
    int node = -1;
    const float* m;
    if (!u || !wp || !UnitNode(u, 0, root) || !UnitPos(g_herButton, b) || !(m = ((const float* (*)(uint32_t, int32_t))wp)(u, 0))) return;
    for (int i = 1; i < 120; i++)
    {
        float p[3];
        if (!UnitNode(u, (uint32_t)i, p)) continue;
        float d = (p[0] - root[0]) * (p[0] - root[0]) + (p[1] - root[1]) * (p[1] - root[1]), up = p[2] - root[2];
        if (d > reach2 && d < 0.95f * 0.95f && up > 0.6f && up < 1.7f) { reach2 = d; memcpy(best, p, 12); node = i; }
    }
    if (node < 0) return;
    float hx = best[0] - root[0], hy = best[1] - root[1], bx = b[0] - root[0], by = b[1] - root[1], fx = m[4], fy = m[5];
    float hand = atan2f(bx * hy - by * hx, bx * hx + by * hy) * 57.29578f, body = atan2f(bx * fy - by * fx, bx * fx + by * fy) * 57.29578f;
    float clip = atan2f(fx * hy - fy * hx, fx * hx + fy * hy) * 57.29578f;
    Log("the bunker: her reach: her body faces %.0f degrees from the button, her hand (node %d, %.2f m out, %.2f m up) is %.0f degrees from the button and %.0f from where her body faces (minus: to the right); the button is %.2f m away; bunker_face %.0f",
        (double)body, node, (double)sqrtf(reach2), (double)(best[2] - root[2]), (double)hand, (double)clip, (double)sqrtf(bx * bx + by * by), (double)s_bunkerFace);
}
static void BunkLetGo(uint32_t she, int done)
{
    if (g_aiWho) Log("the bunker: her AI is given back (stage %u: %s)", g_aiStage, AiPause(g_aiWho, 0) ? "written" : "left as it was");
    int k = BunkIndex(g_herButton);
    if (she && SeatOf(she) == g_herButton && g_seaterLeave) g_seaterLeave((void*)Pointer(game + 0x3326D78), she);
    /* her press shut the button's interaction as a Helldiver's does; a Helldiver's own letting go opens it again, hers
     * is not seen to: it is opened here (game.dll+0x978610: the interactables, the button, its interaction 0, open) */
    {
        uintptr_t im = Pointer(game + 0x3326D68);
        uintptr_t masks = im ? Pointer(im + 0x14078) : 0;
        uint32_t idx = 0;
        uint8_t held = 0, zero = 0;
        /* 0.24.3: the call leaves an interactable alone while its "held" byte is set (the mask's +0xC), which her
         * press sets and nothing of hers clears: cleared first when the door did not answer */
        if (!done && masks && Lookup(im + 0x14050, g_herButton, 1048576, &idx) && idx < 2048 && ReadAt(masks + 0x10ull * idx + 0xC, &held, 1) && held)
            Log("the bunker: button %u was left held by her press: its hold is cleared (%s)", g_herButton, hf->write(masks + 0x10ull * idx + 0xC, &zero, 1) ? "the write was REFUSED" : "written");
        if (im && g_herButton && hf->code_matches(game + 0x978610, "41 56 41 57 48 83 EC 28 3B 15"))
            ((void (*)(uintptr_t, uint32_t, uint32_t, uint8_t))(game + 0x978610))(im, g_herButton, 0, 1);
    }
    if (she) BunkWeaponBack(she);
    if (g_bunkClip && g_bunkClip < 3 && she) { Log("the bunker: her hand comes off the button (the \"idle\" animation event: %s)", SendAnim(she, ANIM_IDLE) ? "sent" : "NOT sent"); }
    g_bunkClip = 0;
    if (done && k >= 0) g_bunkDone[k] = 1;
    g_herButton = 0;
    g_bunkPhase = 0;
}
/* 0.24.0 (Yui, with 0.23.0: "it's open but she wasn't on the button, just staying a few metres away and walking in
 * place, the animation didn't play"; its log: she was off her button a quarter of a second after each press, three
 * times over). The door answering the two presses lets her seat go at once, so there was nothing to see, and the mod
 * kept pressing while the button was held. Now in two steps: she is first seated at her button without a press, where
 * the game stands her with her hand on the panel (0.22.0's run), and after bunker_pose seconds she presses; a bunker
 * she has pressed is left alone after that. */
static void BunkerFrame(void)
{
    static double next;
    uint32_t she = atomic_load(&g_she);
    for (int i = 0; i < 4; i++)
        if (g_animLater[i].at && g_now >= g_animLater[i].at)
        {
            if (g_animLater[i].e == she) Log("the bunker: %s (animation event %08x: %s)", g_animLater[i].what, g_animLater[i].event, SendAnim(she, g_animLater[i].event) ? "sent" : "NOT sent");
            g_animLater[i].at = 0;
        }
    if (g_now < next || !g_setEntering || g_testSafe > 1) return;
    next = g_now + 0.1;
    if (!she || !g_mine) { if (g_herButton) BunkLetGo(0, 0); return; }
    uint32_t held = 0, by = 0;
    for (int i = 0; i < 8 && !held; i++)
    {
        uint32_t e = atomic_load(&g_divers[i].e), c = e ? SeatOf(e) : 0;
        if (c && c != g_herButton && BunkIndex(c) >= 0) { held = c; by = e; }
    }
    atomic_store(&g_evHerUnit, she ? UnitOf(she) : 0);
    { uint32_t me = atomic_load(&g_avatar); EventWatch(me, me && SeatOf(me) && BunkIndex(SeatOf(me)) >= 0); }
    /* 0.27.8 (Yui: "the 5 s doesn't [work]"). What lets a Helldiver go after 5 s is the button's own behaviour (149):
     * its record (the BehaviourManager's, 0x1F8 bytes) is in stage 4 while the button is held, with the time the stage
     * began at +0x180 (the game's clock, game.dll+0x3326348's +0x18, in millionths of a second), and 5 s on it sends
     * every seater of the button "rpc_panic_exit" (found by watching the seat code: the Helldiver leaves by that
     * message's handler 5.0 s after the press, whatever the E key does; behaviours send it through game.dll+0x4C6680).
     * The stage's start is moved bunker_hold - 5 s later, once a press, so the 5 s end bunker_hold s after it. */
    {
        static uint32_t was; static int raised;
        uint32_t me = atomic_load(&g_avatar), b = me ? SeatOf(me) : 0, idx = 0;
        uintptr_t bm = Pointer(game + 0x3326740), recs = bm ? Pointer(bm + 0x60) : 0, clk = Pointer(game + 0x3326348);
        uint32_t w[3] = {0};
        uint64_t began = 0, now = 0;
        if (!b || BunkIndex(b) < 0) { was = 0; g_bunkHoldLong = 0; }
        else
        {
            if (was != b) { was = b; raised = 0; g_bunkToldFor = 0; }
            /* 0.27.9: 0.27.8 asked for behaviour 149 in stage 4, which is what the right-hand button showed in my run;
             * Yui's hold of the other button was not made longer (no line in his log), so its behaviour or stage is
             * another. Now any behaviour of a bunker's button whose stage began in the last 3 s, and what it is is
             * logged either way. */
            int reads = recs && clk && Lookup(bm + 0x40, b, 1048576, &idx) && ReadAt(recs + 0x1F8ull * idx, w, sizeof w) && ReadAt(recs + 0x1F8ull * idx + 0x180, &began, 8) && ReadAt(clk + 0x18, &now, 8);
            if (!raised && !g_bunkToldFor) { g_bunkToldFor = 1; Log("the bunker: the held button %u: %s, behaviour %u, stage %u, its stage began %.2f s ago", b, reads ? "its record reads" : "its record does NOT read", w[0], w[2], reads ? ((double)now - (double)began) / 1e6 : 0.0); }
            if (!raised && s_bunkerHold > 5.5f && reads && w[0] >= 1 && w[0] <= 693 && w[2] != 0 && began && now >= began && now - began < 3000000ull)
            {
                uint64_t later = began + (uint64_t)((double)(s_bunkerHold - 5.0f) * 1e6);
                raised = 1;
                g_bunkHoldLong = !hf->write(recs + 0x1F8ull * idx + 0x180, &later, 8);
                Log("the bunker: the held button %u: its hold began %.2f s ago; its 5 s now end %.0f s after the press (%s)", b, (double)(now - began) / 1e6, (double)s_bunkerHold, g_bunkHoldLong ? "written" : "the write was REFUSED");
            }
        }
    }
    /* 0.26.0 (Yui: "should send her to a point right in front of the button on the navmesh and have her stay there;
     * the AI trying to walk somewhere else probably overrides the animation"): she walks there by the game's own
     * walk order, first to a point bunker_stand + 1.3 m out and then in, so she arrives going toward the panel, and
     * the order is repeated while she is at it so nothing else walks her off. Put there only if she is late. */
    if (g_bunkPhase == 3 || g_bunkPhase == 4)
    {
        /* 0.28.1: she stops 0.2 to 0.6 m short of where she is sent (1.49 m from the button in one run; her reach is
         * 0.94 m), so the walk in is sent 0.4 m past her place along her line, and she is at it when 0.2 m from it or
         * 0.45 m from that point. She is no longer set on it (0.28.1's first try: it turned her right round). */
        float in[3] = {g_bunkSpot[0], g_bunkSpot[1], g_bunkSpot[2]}, hx = g_bunkSpot[0] - g_bunkOut[0], hy = g_bunkSpot[1] - g_bunkOut[1], hn = sqrtf(hx * hx + hy * hy);
        if (hn > 0.1f) { in[0] += hx / hn * 0.4f; in[1] += hy / hn * 0.4f; }
        float d2 = Flat2(g_shePos, g_bunkPhase == 3 ? g_bunkOut : g_bunkSpot);
        double took = g_now - g_bunkAt;
        if (!held) { Log("the bunker: the other button was let go while she walked to hers"); BunkLetGo(she, 0); next = g_now + 1; return; }
        if (g_setDest) g_setDest(NULL, she, g_bunkPhase == 3 ? g_bunkOut : in);
        if (g_bunkPhase == 3 && (d2 < 1.0f * 1.0f || took > s_bunkerWalk))   /* 0.27.2 (Yui: "give her like 15 seconds to walk"): was 1.4 s */ { g_bunkPhase = 4; g_bunkAt = g_now; return; }
        if (g_bunkPhase == 4 && (d2 < 0.2f * 0.2f || Flat2(g_shePos, in) < 0.45f * 0.45f || took > (g_bunkHoldLong ? 4.0 : 2.5)))
        {
            float zero[3] = {0, 0, 0};
            int late = d2 > 1.0f * 1.0f;
            if (late && g_setPosition) { g_setPosition(NULL, she, g_bunkSpot); if (g_setVelocity) g_setVelocity(NULL, she, zero); }
            Log("the bunker: she is at her button (%.1f m from her place%s)", (double)sqrtf(d2), late ? ": late, so put there" : "");
            g_bunkPhase = 1;
            /* 0.27.5: the game lets a Helldiver hold a bunker button for about 5 s and then lets go (the log: 4.1 to
             * 5.1 s from "cache_button_hold" to "cache_button_release"), so her press must come inside that. 0.27.4's
             * fixed 2.5 s after a 3 s walk came too late (Yui: "the button press works inconsistently"). Her time at
             * the button is now what is left of 4.4 s from the hold's start, at most bunker_pose and at least 1 s. */
            g_bunkPoseFor = (float)(g_bunkHoldAt + (g_bunkHoldLong ? (double)s_bunkerHold - 0.6 : 4.4) - g_now);   /* 0.27.6: the longer hold when the button took it */
            if (g_bunkPoseFor > s_bunkerPose) g_bunkPoseFor = s_bunkerPose;
            if (g_bunkPoseFor < 1.0f) g_bunkPoseFor = s_bunkerPose < 1.0f ? s_bunkerPose : 1.0f;
            g_bunkAt = g_now;
            g_bunkAnimSent = 0;
            g_bunkJab = 0;
        }
        return;
    }
    if (g_bunkPhase == 1 && g_setDest && !g_aiWho) g_setDest(NULL, she, g_bunkSpot);   /* 0.28.1: not while her AI is paused: nothing walks her off then, and the order could turn her */
    if (g_bunkPhase == 1)
    {
        if (!held) { Log("the bunker: the other button was let go before her press: she steps back (entity %u)", g_herButton); BunkArms(she); BunkLetGo(she, 0); next = g_now + 1; return; }
        if (s_bunkerHands > 1.5f && g_crossfade && UnitOf(she))
        {
            /* 0.28.1 (Yui: "the button pushing still turns the SEAF to the right; we could lead her there facing left and
             * it turns into the button"). Measured in game: the live reach puts her hand 0.94 m out and 53 degrees to
             * the right of where her body faces, and she stopped up to 0.6 m short of her place. Walking her in on a
             * turned line did not hold (she came in late or turned round), so she walks straight in as before, is set
             * on her place, and is held facing bunker_face degrees to the left of the button through the game's
             * Rotation component (FaceWrite). Checked in game: her body 53 degrees left, her hand 0 degrees from the
             * button, the button 0.90 m from her. */
            if (s_bunkerFace != 0)
            {
                float bp[3], sp[3] = {g_bunkSpot[0], g_bunkSpot[1], g_bunkSpot[2]};
                if (UnitPos(g_herButton, bp))
                {
                    /* she is set on her place once, then held facing bunker_face degrees to the left of the button */
                    if (g_bunkClip == 0 && g_setPosition && Flat2(g_shePos, sp) > 0.08f * 0.08f) { float zero[3] = {0, 0, 0}; g_setPosition(NULL, she, sp); if (g_setVelocity) g_setVelocity(NULL, she, zero); }
                    FaceWrite(she, atan2f(bp[1] - sp[1], bp[0] - sp[0]) + s_bunkerFace * 0.017453293f);
                }
            }
            if (g_bunkClip == 0 && s_bunkerAiPause > 0.5f) Log("the bunker: her AI is paused for the press: %s", AiPause(she, 1) ? "paused" : "NOT paused");
            if (g_bunkClip == 0) { g_bunkClip = 1; g_crossfade(UnitOf(she), CLIP_BUTTON_REACH, 0, 0.15f, 0, 0); Log("the bunker: she reaches for the button (the live build's SEAF animation)"); }
            else if (g_bunkClip == 1 && g_now - g_bunkAt >= 0.6) { g_bunkClip = 2; g_crossfade(UnitOf(she), CLIP_BUTTON_HOLD, 0, 0.15f, 1, 0); }
            /* 0.27.1 (Yui: "weapon not in her hand still but the animation did play, probably due to the tight
             * timing"): 0.27.0 gave her back to her state machine only after the game had seated and unseated her,
             * 0.1 s apart, so whatever the game sends her then to take her weapon up met a body still held in the
             * clip. Now she is given back bunker_release s before the press. */
            /* 0.27.4 (Yui: "the button engages too soon, so it lets go before the hand can fully extend"): 0.27.1 to 0.27.3 took her hand
             * off 1.3 s after the reach began and pressed at 1.6 s. Now 2.35 s and 2.5 s. */
            else if (g_bunkClip == 2 && g_now - g_bunkAt >= g_bunkPoseFor - s_bunkerRelease) { g_bunkClip = 3; BunkReachLog(she); Log("the bunker: her hand comes off the button before the press (the \"idle\" animation event: %s)", SendAnim(she, ANIM_IDLE) ? "sent" : "NOT sent"); }
        }
        if (!g_bunkJab && s_bunkerHands < 0.5f && s_bunkerJab > 0.5f && g_now - g_bunkAt >= g_bunkPoseFor - s_bunkerJabLead) { g_bunkJab = 1; Log("the bunker: her jab at the panel (the \"stim_melee\" animation event: %s)", SendAnim(she, ANIM_STIM_JAB) ? "sent" : "NOT sent"); }
        if (!g_bunkAnimSent && s_bunkerHands > 0.5f && s_bunkerHands < 1.5f && g_now - g_bunkAt >= g_bunkPoseFor * 0.25f) { g_bunkAnimSent = 1; Log("the bunker: her hands are freed (the \"interact\" animation event: %s)", SendAnim(she, ANIM_INTERACT) ? "sent" : "NOT sent"); }
        if (g_now - g_bunkAt < g_bunkPoseFor) return;
        uint32_t button = g_herButton;
        int ok = BunkPress(she, button);
        g_bunkPhase = 2;
        g_bunkAt = g_now;
        Log("the bunker: she presses her button (entity %u) after %.1f s at it: %s", button, (double)g_bunkPoseFor, ok ? "pressed and seated" : "NOT seated");
        return;
    }
    if (g_bunkPhase == 2)
    {
        if (g_now - g_bunkAt < 1.2 && SeatOf(she) == g_herButton) return;
        int answered = SeatOf(she) != g_herButton;
        Log("the bunker: her press is done (%.1f s): %s", g_now - g_bunkAt, answered ? "the game let her go, so the door answered: this bunker is left alone now" : "she is still at her button, so the door did not answer: she lets go and may try again");
        BunkArms(she);
        BunkLetGo(she, answered);
        next = g_now + 2;
        return;
    }
    if (!held || SeatOf(she)) return;
    /* the other button of that bunker: the nearest button within 12 m, with nobody in it */
    float at[3], p[3], best = 12 * 12;
    uint32_t other = 0;
    if (!UnitPos(held, at) || Flat2(at, g_shePos) > 60 * 60) return;
    for (int k = 0; k < atomic_load(&g_bunkN) && k < 32; k++)
    {
        if (g_bunk[k].res == BUNKER || g_bunk[k].e == held || g_bunkDone[k] || !UnitPos(g_bunk[k].e, p)) continue;
        float d2 = Flat2(at, p);
        int taken = 0;
        for (int i = 0; i < 8; i++) { uint32_t e = atomic_load(&g_divers[i].e); if (e && SeatOf(e) == g_bunk[k].e) taken = 1; }
        if (d2 < best && !taken) { best = d2; other = g_bunk[k].e; }
    }
    if (!other) return;
    if (s_bunkerPose < 0.05f)
    {
        int ok = BunkPress(she, other);
        g_herButton = other;
        g_bunkPhase = 2;
        g_bunkAt = g_now;
        Log("the bunker: Helldiver %u holds button %u: she presses the other one (entity %u, %.1f m from it): %s", by, held, other, (double)sqrtf(best), ok ? "pressed and seated" : "NOT seated");
        return;
    }
    {
        int known = BunkSpot(other, held, g_bunkSpot, g_bunkOut);
        g_herButton = other;
        g_bunkPhase = known && g_setDest ? 3 : 1;
        g_bunkAt = g_now;
        g_bunkAnimSent = 0;
        g_bunkJab = 0;
        if (!known) memcpy(g_bunkSpot, g_shePos, 12);
        g_bunkHoldAt = g_now;
        g_bunkPoseFor = s_bunkerPose < 2.0f ? s_bunkerPose : 2.0f;   /* when she does not walk: phase 1 at once */
        Log("the bunker: Helldiver %u holds button %u: she goes to the other one (entity %u, %.1f m from it): %s", by, held, other, (double)sqrtf(best), known ? "walking to her place in front of it" : "its place is unknown: she presses from where she is");
    }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource == BUNKER || s->resource == BUNKER_BTN || s->resource == BUNKER_BTN_L)
    {
        int k = atomic_fetch_add(&g_bunkN, 1);
        if (k < 32) { g_bunk[k].e = s->entity; g_bunk[k].res = s->resource; }
    }
    if (s->resource == AVATAR)
    {
        int at = -1;
        for (int i = 0; i < 8; i++)
        {
            uint32_t e = atomic_load(&g_divers[i].e);
            if (e == s->entity) return;
            if (!e && at < 0) at = i;
        }
        if (at >= 0)
        {
            uint32_t bubble = g_divers[at].bubble;
            memset(&g_divers[at], 0, sizeof g_divers[at]);
            g_divers[at].bubble = bubble;
            atomic_store(&g_divers[at].e, s->entity);
        }
        return;
    }
    if (!g_res || s->resource != g_res) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); else TrustThing(s->entity); return; }
    /* the one her pod sets down stands rooted where it lands (0.14.0's test: 80 orders to walk, not a step): she is
     * only the pod's cargo, and the one who walks takes her place in the next frame (PodFrame) */
    if (g_podUntil > 0 && s->authority) { g_podCargoE = s->entity; return; }
    if (atomic_load(&g_she) != s->entity) Fresh();
    ArArrived(s->entity, s->authority != 0);
    atomic_store(&g_she, s->entity);
    if (s->authority) g_mine = 1;
    Log("Shining spawned here: entity %u, %s", s->entity, s->authority ? "this machine walks her" : "another machine walks her");
}
static void Gone(const char* why)
{
    uint32_t she = atomic_load(&g_she);
    if (!she) return;
    /* 0.16.0 (Yui: "the player has to call in reinforcement to revive her if she's down"): down, she waits for a
     * Reinforce (OnStratagem); return_after is only the net under it, should none come */
    if (g_mine && strstr(why, "down")) { g_herDownAt = g_now; g_returnAt = s_returnAfter > 0.5f ? g_now + s_returnAfter : 0; }
    Log("Shining (entity %u) %s after %.0f s: sent to you %u times, put back %u; %u darts, %.0f health given, %u Creeds, %u Creed Fields, %u barriers, %u repairs", she, why, g_now - g_sheSince, g_sent,
        g_warps, g_darts, g_healed, g_creeds, g_fields, g_barriers, g_repairs);
    atomic_store(&g_she, 0);
    atomic_store(&g_sheKnown, 0);
    if (g_mine) atomic_store(&g_flags, 0);
    g_mine = 0;
    g_sent = g_warps = g_darts = g_repairs = g_barriers = g_creeds = g_fields = g_calls = 0;
    TrustClear();
    g_healed = 0;
    if (hf->set_status) hf->set_status(self, "Shining is not out");
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    if (k->victim && k->victim == atomic_load(&g_she)) Gone("is down");
    TrustKill(k);
    DropFoe(k->victim);
    for (int i = 0; i < 8; i++) if (atomic_load(&g_divers[i].e) == k->victim) atomic_store(&g_divers[i].e, 0);
}

/* ---- her darts ------------------------------------------------------------------------------------------------- */
/* A status's source: her, or one of the things she carries (spawned right after her: the next entity ids) */
static int FromHer(uint32_t from)
{
    uint32_t she = atomic_load(&g_she);
    return she && from && (from == she || from == g_arDrone || ((from & 0x3FFFFF) > (she & 0x3FFFFF) && (from & 0x3FFFFF) <= (she & 0x3FFFFF) + 8 && ResOf(from) != AVATAR && !FoeKind(ResOf(from))));
}
typedef void (*AddStatusFn)(void*, uint32_t, uint32_t, uint32_t, float, uint32_t, uint64_t);
static AddStatusFn original_add;
static void AddStatus(void* m, uint32_t e, uint32_t st, uint32_t r9, float buildup, uint32_t from, uint64_t z)
{
    if (e && from != e && atomic_load(&g_she))
        for (int i = 0; i < 8; i++)
        {
            Diver* d = &g_divers[i];
            if (atomic_load(&d->e) != e) continue;
            int hers = FromHer(from);
            static atomic_uint told;
            if (atomic_fetch_add(&told, 1) < 60) Log("  status %u on Helldiver %u: build-up %.1f, from %u%s", st, e, (double)buildup, from, hers ? ": HERS" : "");
            if (hers)
            {
                atomic_store(&g_stimType, st);
                atomic_store(&d->dart, 1);
            }
            break;
        }
    original_add(m, e, st, r9, buildup, from, z);
}
/* A dart's heal is a status of the game's (Yui: "stim should have its own record in the game we can edit"). From the
 * code dump: each status an entity has is a record of its own in the status receivers (game+0x3326620): the entity's
 * block at [receivers+0x12E0] + 0xDD8 x its index (the map at +0x12C0), a count at +8 and 0x30-byte records from +0x530:
 * +0 type, +0xC seconds run, +0x10 seconds it lasts, +0x18 strength. The healing type (27: the status update's case at
 * game.dll+0x690FB0) adds strength x 0.25 of full health every 0.25 s until its time is up. So her dart's own record is
 * rewritten as it lands: its time cut to the ticks her amount needs and its strength set to give that amount. The
 * game's settings row for the status is not touched, so players' stims and stim pistols stay as they are.
 * 0.2.0 ended the status instead (RemoveStatus) and crashed the game; 0.2.1 took heals back after the fact. */
#define HEAL_STATUS 27u
static int FitDart(Diver* d, uint32_t e)
{
    uintptr_t recv = (uintptr_t)hf_global_StatusReceivers(self), blocks;
    uint32_t idx = 0, count = 0;
    static unsigned told;
    int say = told < 4, done = 0;
    if (!recv || !Lookup(recv + 0x12C0, e, 1048576, &idx) || !(blocks = Pointer(recv + 0x12E0)) || !ReadAt(blocks + 0xDD8ull * idx + 8, &count, 4) || count > 24)
    { if (told++ < 4) Log("her dart: the Helldiver's statuses could not be read: the stim heals its own amount"); return 0; }
    int32_t max = MaxHealth();
    int ticks = (int)lround(d->budget / 8.0);
    if (ticks < 2) ticks = 2;
    for (uint32_t i = 0; i < count; i++)
    {
        uintptr_t r = blocks + 0xDD8ull * idx + 0x530 + 0x30ull * i;
        uint32_t type = 0;
        float run = 0, lasts = 0, strength = 0;
        if (!ReadAt(r, &type, 4) || !ReadAt(r + 0xC, &run, 4) || !ReadAt(r + 0x10, &lasts, 4) || !ReadAt(r + 0x18, &strength, 4)) continue;
        if (say) Log("  her dart: status %u on Helldiver %u: run %.2f of %.2f s, strength %.3f", type, e, (double)run, (double)lasts, (double)strength);
        if (type != HEAL_STATUS || done || !(lasts > 0.2f && lasts < 120) || !(strength > 0 && strength < 10) || !(run >= 0 && run < lasts)) continue;
        float newLasts = run + ticks * 0.25f + 0.1f, newStrength = (float)(d->budget / ticks / (0.25 * max));
        if (!hf->write(r + 0x10, &newLasts, 4) && !hf->write(r + 0x18, &newStrength, 4))
        {
            done = 1;
            if (say) Log("  her dart: its healing set to %.0f health in %d ticks (lasts %.2f -> %.2f s, strength %.3f -> %.3f)", d->budget, ticks, (double)lasts, (double)newLasts, (double)strength, (double)newStrength);
        }
    }
    if (say) told++;
    if (!done) { static unsigned miss; if (miss++ < 4) Log("her dart: no healing status %u on Helldiver %u: the stim heals its own amount", HEAL_STATUS, e); }
    return done;
}
static void EndTreatment(Diver* d, uint32_t e, const char* why)
{
    d->treating = 0;
    double left = d->budget - d->given;
    int32_t hp = 0, max = MaxHealth();
    uint32_t life = 1;
    if (d->fitted && left >= 1 && e == atomic_load(&g_avatar) && hf->heal && HealthOf(e, &hp, &life) && hp > 0 && hp < max)
    {
        float amount = fminf((float)left, (float)(max - hp));
        if (amount >= 1 && Act("her dart's last points", hf->heal(self, amount))) { d->given += amount; g_healed += amount; }
    }
    Log("her dart on Helldiver %u: %.0f of %.0f health given (%s)", e, d->given, d->budget, why);
}
static void OnHeal(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfHealEvent* h = (const HfHealEvent*)info;
    for (int i = 0; i < 8; i++)
    {
        Diver* d = &g_divers[i];
        if (atomic_load(&d->e) != h->entity || !d->treating || h->amount <= 0) continue;
        d->tickAt = g_now;
        d->given += h->amount;
        g_healed += h->amount;
        return;
    }
}
/* the bubble: a unit of the mod's, sized round the Helldiver. The engine's two calls: by name, else at their reviewed
 * addresses in helldivers2.exe (Hoshino's) */
static HfFn_UnitSetUnitVisibility g_show;
static HfFn_UnitSetLocalPose g_pose;
static void* EngineFn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there: the barrier works without its bubble", name);
    return f;
}
static void BubbleFrame(Diver* d, uint32_t e)
{
    /* 0.28.0 (Yui: "player needs to know when S3 is in effect, so maybe reuse the barrier but add some stars that float
     * upward like her reference image"): the ball is also shown on every Helldiver Creed Field reaches (and on her),
     * with the shader's rising stars. The flags are the shared ones, so a joined machine draws it too. */
    int barrier = d->barrierUntil > g_now && d->pool > 0 && e && d->hp > 0;
    int field = (atomic_load(&g_flags) & F_FIELD) && d->inRange && e && d->hp > 0;
    HfFn_UnitSetUnitVisibility show = g_show;
    HfFn_UnitSetLocalPose pose = g_pose;
    if (!barrier && d->barrierUntil)
    {
        Log("barrier on Helldiver %u: over (%s)", e, d->pool <= 0 ? "broken" : "its time ran out");
        d->barrierUntil = 0;
    }
    if (field && !d->fieldSince) d->fieldSince = g_now;
    if (!field) d->fieldSince = 0;
    if (!barrier && !field)
    {
        if (d->bubbleShown) { if (show && d->bubble) show(d->bubble, 0, 1); d->bubbleShown = 0; }
        return;
    }
    if (!d->bubble && g_bubbleRes) d->bubble = KbSpawnUnit(g_bubbleRes, d->pos);
    if (!d->bubble || !show || !pose) return;
    /* Yui: "bubble size should be similar to that of a personal shield pack". The ball is the mod's own, radius 1, drawn
     * by its own shader (Yui: "redraw it with math like macchiato"), which reads what to draw from the ball's turn about
     * its upright: 20 degrees a whole barrier to 170 a spent one; 185 Creed Field alone; 200 to 350 the barrier, whole
     * to spent, inside Creed Field. It grows in over a fifth of a second. */
    float left = s_protectPool > 0 ? (float)(d->pool / s_protectPool) : 1;
    double since = barrier ? d->barrierUntil - s_protectTime : d->fieldSince;
    if (barrier && field && d->fieldSince < since) since = d->fieldSince;
    float in = (float)((g_now - since) / 0.2);
    float deg = !barrier ? 185.0f : (field ? 200.0f : 20.0f) + 150.0f * (1 - fminf(fmaxf(left, 0), 1));
    float turn = deg * 0.017453293f, c = cosf(turn), sn = sinf(turn);
    float r = s_bubbleRadius * (in < 1 ? 0.4f + 0.6f * fmaxf(in, 0) : 1);
    float l[16] = {c, sn, 0, -sn, c, 0, 0, 0, 1, d->pos[0], d->pos[1], d->pos[2] + 1.0f, r, r, r, 0};
    pose(d->bubble, 0, l);
    if (!d->bubbleShown) { show(d->bubble, 1, 1); d->bubbleShown = 1; }
}
/* the Helldivers: where they are, their health, her darts on them; the one she looks after (-1: none) */
static int DiversFrame(void)
{
    int best = -1, hurt = -1;
    float bestD = 1e30f, worst = 0.95f;
    int known = atomic_load(&g_sheKnown);
    uint32_t flags = atomic_load(&g_flags);
    int32_t max = MaxHealth();
    for (int i = 0; i < 8; i++)
    {
        Diver* d = &g_divers[i];
        uint32_t e = atomic_load(&d->e), life = 1;
        int32_t was = d->hp;
        d->inRange = 0;
        if (!e) { BubbleFrame(d, 0); continue; }
        if (ResOf(e) != AVATAR) { atomic_store(&d->e, 0); BubbleFrame(d, 0); continue; }
        if (!HealthOf(e, &d->hp, &life) || d->hp <= 0 || life != 0 || !UnitPos(e, d->pos)) { d->hp = 0; d->treating = 0; BubbleFrame(d, e); continue; }
        if (d->hp < was) d->hurtAt = g_now;
        if (g_now >= d->armorAt) { d->armor = DiverArmor(e); d->armorAt = g_now + 1; }
        if (known)
        {
            float d2 = Dist2(d->pos, g_shePos), part = (float)d->hp / (float)max;
            d->inRange = d2 <= s_range * s_range;
            if (d2 < bestD) { bestD = d2; best = i; }
            if (part < worst && d2 < 60 * 60) { worst = part; hurt = i; }
        }
        if (atomic_exchange(&d->dart, 0) && (!d->treating || g_now - d->treatAt > 0.8))
        {
            d->treating = 1;
            d->treatAt = g_now;
            d->budget = s_stimHeal * HealBonus(flags);
            d->given = 0;
            d->tickAt = g_now;
            if (d->lastTick < 1) d->lastTick = 8;
            g_darts++;
            /* 0.22.0 (Yui: "the stim limit should apply to the kit alone and when the kit is off it should have the
             * regular stim"): with "No kit" her dart is left as the game's own stim */
            d->fitted = g_mode == MODE_PLAIN ? 0 : FitDart(d, e);
            Log("her dart on Helldiver %u (health %d of %d): %.0f health to give (x%.2f)%s", e, d->hp, max, d->budget, (double)HealBonus(flags), d->fitted ? "" : ": NOT sized");
            if (Has(2) && (flags & F_PROTECT))
            {
                d->barrierUntil = g_now + s_protectTime;
                d->pool = s_protectPool;
                g_barriers++;
                if (g_mine) g_protectReady = g_now + s_protectCd;
                else { uint32_t p = MAGIC_P; hf->send(self, HF_TO_HOST, &p, sizeof p); atomic_fetch_and(&g_flags, ~F_PROTECT); }
                Log("Auto Protect: a barrier on Helldiver %u: %.0f damage or %.0f s", e, (double)s_protectPool, (double)s_protectTime);
            }
        }
        if (d->treating && (g_now - d->treatAt > 12 || g_now - d->tickAt > 1.0)) EndTreatment(d, e, g_now - d->treatAt > 12 ? "12 s passed" : "the stim ran out");
        BubbleFrame(d, e);
    }
    {   /* her own ball: Creed Field's armour is on her too */
        uint32_t she = atomic_load(&g_she);
        memcpy(g_sheBall.pos, g_shePos, sizeof g_sheBall.pos);
        g_sheBall.hp = she ? 1 : 0; g_sheBall.inRange = she != 0;
        BubbleFrame(&g_sheBall, she);
    }
    return hurt >= 0 ? hurt : best;
}
/* Her Supply Pack (0.34.0). A medic's AI has no use for one, so she gives its boxes here: to a Helldiver within 6 m who
 * is down to half the spare ammunition she has seen on one of his guns, by the game's own resupply of all he carries
 * (game.dll+0x880E20, what a supply box runs, with NeedsAmmo asked first as the pack does). Four a drop, 12 s apart, and
 * one back with each Resupply. A joined Helldiver's guns are his machine's: the host tells it by a share. */
static int g_boxOk = -1;
static int BoxGive(uint32_t e)
{
    HfFn_NeedsAmmo needs = hf_fn_NeedsAmmo(self);
    if (g_boxOk < 0) { g_boxOk = hf->code_matches(game + 0x880E20, "45 85 C0 0F 84 D2 02 00 00 53 48 83 EC 40"); if (!g_boxOk) Log("her Supply Pack: the game's resupply is not the reviewed code: she gives no boxes"); }
    if (!g_boxOk || !needs || !needs(NULL, e)) return 0;
    ((void (*)(void*, void*, uint32_t))(game + 0x880E20))(NULL, NULL, e);
    return 1;
}
static void BoxFrame(uint32_t she)
{
    static double at, next;
    static struct { uint32_t weapon, most; } seen[32];
    static unsigned seenNext, seq;
    if (!she || !g_mine || g_arPackOn != PACK_SUPPLY || g_now < at) return;
    at = g_now + 0.5;
    HfFn_OwnSpareAmmo spareOf = hf_fn_OwnSpareAmmo(self);
    HfFn_EntityToNetwork net = hf_fn_EntityToNetwork(self);
    void* weapons = hf_global_WeaponManager(self);
    if (!spareOf || !weapons) return;
    for (int i = 0; i < 8; i++)
    {
        Diver* d = &g_divers[i];
        uint32_t e = atomic_load(&d->e), item[3], low = 0;
        uintptr_t inv = e && d->hp > 0 ? ArInv(e) : 0;
        if (!inv || !ReadAt(inv, item, 12)) continue;
        for (int k = 0; k < 3; k++)
        {
            int n = 0;
            if (!item[k] || item[k] >= 0x40000000) continue;
            uint32_t spare = spareOf(weapons, item[k]);
            if (spare > 100000) continue;
            while (n < 32 && seen[n].weapon != item[k]) n++;
            if (n == 32) { n = (int)(seenNext++ % 32); seen[n].weapon = item[k]; seen[n].most = 0; }
            if (spare > seen[n].most) seen[n].most = spare;
            if (seen[n].most && spare * 2 <= seen[n].most) low = item[k];
        }
        if (!low || g_arBoxes <= 0 || g_now < next || Dist2(d->pos, g_shePos) > 36) continue;
        if (e == atomic_load(&g_avatar)) { if (!BoxGive(e)) continue; }
        else
        {
            uint32_t w[3] = {MAGIC_R, net ? net(e) : 0, ++seq};
            if (!w[1] || w[1] >= 0x7FFF || Role() != HF_SESSION_HOST || !hf->share_set || hf->share_set(self, MAGIC_R, w, sizeof w)) continue;
        }
        g_arBoxes--;
        if (g_arDeposit) { uint32_t left = (uint32_t)g_arBoxes; hf->write(g_arDeposit, &left, 4); }
        next = g_now + 12;
        Log("her Supply Pack: a box for Helldiver %u (low on weapon %u), %d left", e, low, g_arBoxes);
    }
}
/* her skills' clocks: the machine that walks her */
static void SkillsFrame(void)
{
    if (!g_mine) return;
    int need = 0;
    for (int i = 0; i < 8; i++) if (atomic_load(&g_divers[i].e) && g_divers[i].inRange && g_divers[i].hp > 0 && (g_divers[i].hp < MaxHealth() * 0.9f || g_now - g_divers[i].hurtAt < 3)) need = 1;
    if (Has(1) && need && g_now >= g_creedReady && g_now >= g_creedUntil)
    {
        g_creedUntil = g_now + s_creedTime;
        g_creedReady = g_creedUntil + s_creedCd;
        g_creeds++;
        Log("Creed: +%.0f%% healing for %.0f s", (double)s_creedBonus * 100, (double)s_creedTime);
    }
    if (Has(3) && need && g_now >= g_fieldReady && g_now >= g_fieldUntil)
    {
        g_fieldUntil = g_now + s_fieldTime;
        g_fieldReady = g_fieldUntil + s_fieldCd;
        g_fields++;
        Log("Creed Field: +%.0f%% healing and +%.0f armour rating within %.0f m for %.0f s", (double)s_fieldBonus * 100, (double)s_fieldArmor, (double)s_range, (double)s_fieldTime);
    }
    uint32_t flags = (g_now < g_creedUntil ? F_CREED : 0) | (g_now < g_fieldUntil ? F_FIELD : 0) | (Has(2) && g_now >= g_protectReady ? F_PROTECT : 0);
    atomic_store(&g_flags, flags);
    if (atomic_load(&g_arHeld) == 3) flags |= F_SUPPORT;
    if (flags != g_flagsShared && hf->share_set)
    {
        uint32_t w[2] = {MAGIC_S, flags};
        if (Role() == HF_SESSION_HOST) hf->share_set(self, MAGIC_S, w, sizeof w);
        g_flagsShared = flags;
    }
    static double next;
    if (hf->set_status && g_now >= next)
    {
        char line[160];
        next = g_now + 1;
        snprintf(line, sizeof line, "Shining %d of %d%s%s%s", g_sheHp, g_sheMax, flags & F_CREED ? ", Creed on" : "", flags & F_FIELD ? ", Creed Field on" : "", flags & F_PROTECT ? ", Auto Protect charged" : "");
        hf->set_status(self, line);
    }
}
static void FollowFrame(int lead)
{
    static double next, farSince;
    static float last[3];
    static int lastLead = -1;
    uint32_t she = atomic_load(&g_she);
    if (!g_mine || lead < 0 || g_now < next) return;
    next = g_now + 0.5;
    const Diver* who = &g_divers[lead];
    const float* me = who->pos;
    float dx = me[0] - last[0], dy = me[1] - last[1], m = sqrtf(dx * dx + dy * dy), d2 = Dist2(me, g_shePos), way[2] = {1, 0};
    if (lead == lastLead && m > 0.4f && m < 10) { way[0] = dx / m; way[1] = dy / m; }
    else { float tx = me[0] - g_shePos[0], ty = me[1] - g_shePos[1], t = sqrtf(tx * tx + ty * ty); if (t > 0.1f) { way[0] = tx / t; way[1] = ty / t; } }
    memcpy(last, me, sizeof last);
    lastLead = lead;
    /* far behind on the ground; not while the one she follows is high above her (0.9.2's run: put beside a Helldiver
     * still in the reinforcement pod, 880 m up, she fell to her death) */
    float flat2 = (me[0] - g_shePos[0]) * (me[0] - g_shePos[0]) + (me[1] - g_shePos[1]) * (me[1] - g_shePos[1]);
    if (me[2] - g_shePos[2] > 20) { farSince = 0; return; }
    if (flat2 > 1600) { if (!farSince) farSince = g_now; } else farSince = 0;
    if (farSince && g_now - farSince > 3 && g_setPosition)
    {
        float d = sqrtf(d2), to[3] = {me[0] + (g_shePos[0] - me[0]) / d * 3, me[1] + (g_shePos[1] - me[1]) / d * 3, me[2] + 0.3f}, zero[3] = {0, 0, 0};
        g_setPosition(NULL, she, to);
        if (g_setVelocity) g_setVelocity(NULL, she, zero);
        farSince = 0;
        g_warps++;
        Log("she was %.0f m behind for 3 s: put 3 m from the Helldiver she looks after", (double)d);
        return;
    }
    /* a hurt Helldiver: she comes within 3 m, where her pistol reaches for sure; otherwise she keeps within 5 m */
    float keep = who->hp < MaxHealth() * 0.95f ? 3 : 5;
    if (d2 < keep * keep || !g_setDest || !Walks(she)) return;
    float to[3] = {me[0] + way[0] * 0.5f - way[1] * 1.5f, me[1] + way[1] * 0.5f + way[0] * 1.5f, me[2]};
    g_setDest(NULL, she, to);
    g_sent++;
}
static void RepairFrame(void)
{
    static double next;
    uint32_t she = atomic_load(&g_she), life = 1;
    int32_t hp = 0;
    if (!HealthOf(she, &hp, &life)) return;
    if (hp <= 0 || life != 0) { g_sheHp = 0; return; }
    /* a hellpod's cargo comes with half as much health again (0.14.0: 1,008 for her 672, with or without the
     * sentry's traits): put back to her own in her first seconds */
    if (g_mine && s_health > 0 && hp > s_health && g_now - g_sheSince < 4)
    {
        uintptr_t rec0 = HealthRec(she);
        int32_t own = s_health;
        if (rec0 && !hf->write(rec0 + 20, &own, 4)) { Log("her health as her pod set her down: %d, put back to %d", hp, own); hp = own; g_sheMax = own; }
    }
    if (hp > g_sheMax) g_sheMax = hp;
    if (hp < g_sheHp) g_sheHurtAt = g_now;
    g_sheHp = hp;
    /* 0.16.0 (Yui: "we need her to be able to heal herself"): under self_heal_at of her health she gives herself a
     * dart, the same health a Helldiver gets from one (her skills' bonus with it), in five parts over 1.4 s, and not
     * again for self_heal_every seconds */
    {
        static double selfNext, tickAt;
        static float left, part;
        static uint32_t who;
        if (who != she) { who = she; left = 0; selfNext = 0; }
        if (g_mine && left <= 0 && s_selfHealAt > 0 && g_sheMax > 0 && hp < s_selfHealAt * (float)g_sheMax && g_now >= selfNext)
        {
            uint32_t flags = (g_now < g_creedUntil ? F_CREED : 0) | (g_now < g_fieldUntil ? F_FIELD : 0);
            /* the share of her own health that a dart is of a Helldiver's (34 of her 810 moved nothing in 0.16.0's test) */
            left = s_stimHeal * HealBonus(flags) * (MaxHealth() > 1 ? (float)g_sheMax / MaxHealth() : 1);
            part = left / 5;
            tickAt = g_now;
            selfNext = g_now + s_selfHealEvery;
            g_selfDarts++;
            Log("she stims herself at %d of %d: %.0f health to give (x%.2f)", hp, g_sheMax, (double)left, (double)HealBonus(flags));
        }
        if (g_mine && left > 0 && g_now >= tickAt)
        {
            uintptr_t rec1 = HealthRec(she);
            float give = left < part ? left : part;
            int32_t to = hp + (int32_t)lroundf(give);
            if (to > g_sheMax) to = g_sheMax;
            tickAt = g_now + 0.28;
            left -= give;
            if (rec1 && to > hp && !hf->write(rec1 + 20, &to, 4)) g_sheHp = hp = to;
            if (hp >= g_sheMax) left = 0;
        }
    }
    if (!g_mine || g_now < next) return;
    next = g_now + 1.0;
    if (hp >= g_sheMax || s_repair <= 0 || g_now - g_sheHurtAt < s_repairAfter) return;
    int32_t to = hp + (int32_t)fmaxf(1, s_repair * (float)g_sheMax);
    if (to > g_sheMax) to = g_sheMax;
    uintptr_t rec = HealthRec(she);
    if (!rec || hf->write(rec + 20, &to, 4)) { static unsigned told; if (told++ < 3) Log("her repair: her health record could not be written"); return; }
    g_sheHp = to;
    g_repairs++;
}
/* the hits this machine applies: her armour, Creed Field's armour on Helldivers near her, and the barrier */
static void OnDamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    HfDamageEvent* d = &e->damage;
    uint32_t she = atomic_load(&g_she), flags = atomic_load(&g_flags);
    if (g_testSafe && d->target && ((d->target == she && g_testSafe != 3) || d->target == atomic_load(&g_avatar))) { e->cancel = 1; return; }   /* the test file's "safe" */
    if (!she || d->amount <= 0 || e->cancel || !d->target) return;
    if (d->target == she)
    {
        /* she is no Helldiver to the game: her whole armour factor is the mod's */
        float f = ArmorFactor(Units(s_armor) + (flags & F_FIELD ? s_fieldArmor / 50 : 0));
        if (f != 1) { int32_t a = (int32_t)lroundf((float)d->amount * f); d->amount = a < 1 ? 1 : a; }
        return;
    }
    for (int i = 0; i < 8; i++)
    {
        Diver* p = &g_divers[i];
        if (atomic_load(&p->e) != d->target) continue;
        if (p->hp <= 0) return;
        if ((flags & F_FIELD) && p->inRange)
        {
            /* the game applies her own armour's factor afterwards: this is the rest of the way to the raised one */
            int32_t a = (int32_t)lroundf((float)d->amount * ArmorFactor(p->armor + s_fieldArmor / 50) / GameArmorFactor(p->armor));
            d->amount = a < 1 ? 1 : a;
        }
        if (p->barrierUntil > g_now && p->pool > 0)
        {
            if (d->amount <= p->pool) { p->pool -= d->amount; d->amount = 0; e->cancel = 1; }
            else { d->amount -= (int32_t)p->pool; p->pool = 0; }
        }
        return;
    }
}

static char g_file[MAX_PATH];
static long long g_fileDone = -1;
static int g_fileArg;
static int FileAsk(void)   /* 1 call, 2 remove, 3 hurt <health>, 4 shot, 5 injure <health> */
{
    static double at;
    if (!g_file[0] || g_now < at) return 0;
    at = g_now + 0.3;
    FILE* f = fopen(g_file, "rb");
    char word[16] = "";
    long long n = -1;
    if (!f) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    int arg = 0;
    int got = fscanf(f, "%lld %15s %d", &n, word, &arg);
    if (got == 3) got = 2;
    g_fileArg = arg;
    fclose(f);
    if (got != 2 || n < 0) { if (g_fileDone < 0) g_fileDone = 0; return 0; }
    if (g_fileDone < 0) { g_fileDone = n; return 0; }
    if (n <= g_fileDone) return 0;
    g_fileDone = n;
    Log("file: %lld %s", n, word);
    if (!strcmp(word, "mapoff")) { g_somOffset = arg; return 0; }
    if (!strcmp(word, "inv"))   /* the inventory records, for the loadout's research */
    {
        static const struct { const char* name; uint64_t res; } who[] = {{"her", 0}, {"medic", MEDIC}, {"specialist", UINT64_C(0xBFB5C88D557595D8)}, {"trooper", UINT64_C(0x75F7E96AF7DCD303)}, {"helldiver", AVATAR}};
        for (int i = 0; i < 5; i++)
        {
            uint32_t n = 0;
            uint8_t b[144];
            char hex[144 * 2 + 40];
            uintptr_t r = hf->component_record("InventoryComponentData", i ? who[i].res : g_res, &n);
            if (!r || n != 144 || !ReadAt(r, b, 144)) { Log("inv %s: none (%u)", who[i].name, n); continue; }
            for (int k = 0; k < 144; k += 48)
            {
                int o = 0;
                for (int j = k; j < k + 48; j++) o += snprintf(hex + o, sizeof hex - (size_t)o, "%02x%s", b[j], (j & 7) == 7 ? " " : "");
                Log("inv %s +%02x: %s", who[i].name, k, hex);
            }
        }
        return 0;
    }
    if (!strcmp(word, "heavy")) { g_foeRes1 = arg == 2 ? HF_ENTITY_CHARGER : HF_ENTITY_HULK; g_foeAsk = 1; return 0; }   /* one Hulk (2: a Charger) there */
    if (!strcmp(word, "own")) { g_testSafe = 3; Log("safe: only the player"); return 0; }   /* she can be hurt, the player not */
    if (!strcmp(word, "at")) { g_shotAt = arg > 0 && arg < 60 ? arg : 1; return 0; }   /* that many Liberator rounds at her, 0.2 s apart, from 6 m */
    if (!strcmp(word, "side")) { g_testSide = arg; Log("test: whoever is on side 16 is on side %d", arg); return 0; }   /* the game's eyes skip side 16 (0x887760) */
    if (!strcmp(word, "wield")) { g_arWield = arg; Log("test: wield %d", arg); return 0; }
    if (!strcmp(word, "foe")) { g_foeRes1 = HF_ENTITY_SCOUT_RAIDER; g_foeAsk = arg > 0 && arg < 12 ? arg : 3; return 0; }   /* that many Scout Raiders 24 m in front of you */
    if (!strcmp(word, "support")) { i_support = arg; g_loTest = 1; Log("test: support %d", arg); return 0; }
    if (!strcmp(word, "pack")) { i_pack = arg; g_loTest = 1; Log("test: pack %d", arg); return 0; }
    if (!strcmp(word, "primary")) { i_primary = arg; g_loTest = 1; Log("test: primary %d", arg); return 0; }   /* her gun for her next drop: a number in guns.h, -1 her own */
    return !strcmp(word, "call") ? 1 : !strcmp(word, "remove") ? 2 : !strcmp(word, "hurt") ? 3 : !strcmp(word, "shot") ? 4 : !strcmp(word, "injure") ? 5 : !strcmp(word, "armor") ? 6 : !strcmp(word, "beacon") ? 7 : !strcmp(word, "drop") ? 8 : !strcmp(word, "ball") ? 9 : !strcmp(word, "grant") ? 10 : !strcmp(word, "buy") ? 11 : !strcmp(word, "balls") ? 12 : !strcmp(word, "throw") ? 13 : !strcmp(word, "ledger") ? 14 : !strcmp(word, "wound") ? 15 : !strcmp(word, "fall") ? 16 : !strcmp(word, "zones") ? 17 : !strcmp(word, "occupy") ? 18 : !strcmp(word, "goto") ? 19 : !strcmp(word, "btn") ? 20 : !strcmp(word, "press") ? 21 : !strcmp(word, "sit") ? 22 : !strcmp(word, "stand") ? 23 : !strcmp(word, "safe") ? 24 : !strcmp(word, "anim") ? 25 : !strcmp(word, "clip") ? 26 : !strcmp(word, "ai") ? 27 : !strcmp(word, "field") ? 28 : !strcmp(word, "face") ? 29 : !strcmp(word, "yaw") ? 30 : !strcmp(word, "rot") ? 31 : 0;
}
/* Research for her own stratagems (0.6.1, test file only: "<number> beacon <stratagem type>"): a stratagem's beacon
 * activated with no beacon thrown. From Yui's code dump (private; offsets only): the game does this itself for the
 * extraction beacon (game.dll+0x6A6600): ActivateStratagemBeacon with element -1 (no beacon element), the first player's
 * entity as the thrower, the place, a record of 0x8A0 zero bytes with the place again at +0x610, and the type. The
 * stratagem manager is system 0x8F in the game's system list (game+0x3326E68: count at +0x5B98, 16-byte entries from
 * +0x5BA0: pointer, id); each type's settings pointer is in the table at game+0x37CB600. */
static void BeaconTest(uint32_t type, uint32_t thrower, const float* at)
{
    HfFn_ActivateStratagemBeacon activate = hf_fn_ActivateStratagemBeacon(self);
    uintptr_t list = Pointer(game + 0x3326E68), manager = 0, row = 0;
    uint32_t count = 0;
    if (!activate || !list || !ReadAt(list + 0x5B98, &count, 4) || count > 4096) { Log("beacon test: no call or no system list (%u)", count); return; }
    for (uint32_t i = 0; i < count && !manager; i++)
    {
        int32_t id = 0;
        if (ReadAt(list + 0x5BA0 + i * 16 + 8, &id, 4) && id == 0x8F) manager = Pointer(list + 0x5BA0 + i * 16);
    }
    if (type && type < 1200) row = Pointer(game + 0x37CB600 + (uintptr_t)type * 8);
    if (!manager || !row) { Log("beacon test: %s", !manager ? "no stratagem manager in the system list" : "no such stratagem type"); return; }
    /* delivery kind 0 (the Eagles) reads the beacon element's entity unasked (element -1: the game crashed at
     * game.dll+0x6ACB71 with Eagle Airstrike, 0.6.1's first run); the other kinds (orbitals, pods) check for -1 */
    int32_t kind = -1;
    if (!ReadAt(row + 0x3C, &kind, 4) || kind == 0) { Log("beacon test: type %u is delivery kind %d: it needs a real beacon, not called", type, kind); return; }
    static uint8_t record[0x1000];
    float place[4] = {at[0], at[1], at[2], 0};
    memset(record, 0, sizeof record);
    memcpy(record + 0x610, place, 12);
    Log("beacon test: type %u (delivery kind %d) at %.1f %.1f %.1f, thrower %u, manager %p: calling", type, kind, (double)at[0], (double)at[1], (double)at[2], thrower, (void*)manager);
    uint64_t r = activate((void*)manager, -1, thrower, place, record, type, 0xFFFFFFFFu, 0, 0, 0);
    Log("beacon test: returned %llx", (unsigned long long)r);
}
#include "trigger.h"
#include "hud.h"
#include "squad.h"
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!game || !g_ready) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    int ask = FileAsk();
    static double learnAt;
    if (!atomic_load(&g_stKnown) && g_now >= learnAt) { learnAt = g_now + 2; StratLearn(); }
    if (atomic_exchange(&g_loadoutDirty, 0)) LoadoutWrite();
    BeamFrame(g_inMission);
    HudFrame(g_inMission);
    LoadoutPicks();
    ArTick(g_res, atomic_load(&g_she), g_inMission, g_now);
    if (g_inMission) TrigFrame(atomic_load(&g_she), g_now);
    if (ask == 10) atomic_store(&g_grantAsk, 1);
    /* the test file's "<number> buy <thing>": 0..4 an upgrade's next level, 1000 + a stratagem's type that stratagem */
    /* the test file's "<number> ledger <currency 1..4>": one unit of it paid through her ledger (common, rare, super, medal) */
    {
        static int testing;
        if (ask == 14 && g_fileArg >= 1 && g_fileArg < CUR_N && !atomic_load(&g_buying))
        {
            uint32_t at = 0;
            long long before = KbBalance(kCurMix[g_fileArg], &at);
            uint32_t sent = WbPaySend(g_fileArg, 1);
            testing = sent != 0;
            Log("ledger test: 1 of %s (you hold %lld): %s", kCurName[g_fileArg], before, sent ? "sent" : "could not be sent");
        }
        if (testing && !atomic_load(&g_buying))
        {
            int answer = WbPayAnswer();
            uint32_t at = 0;
            if (answer) { testing = 0; Log("ledger test: %s; you hold %lld %s now", answer > 0 ? "paid" : "refused", (long long)KbBalance(kCurMix[g_wbCur], &at), kCurName[g_wbCur]); }
        }
    }
    if (ask == 11) atomic_store(&g_buyAsk, (g_fileArg >= 1000 ? (StratIndex(g_fileArg - 1000) >= 0 ? ITEM_STRAT + StratIndex(g_fileArg - 1000) : -1) : g_fileArg) + 1);
    if (ask == 12) BallsLook();
    if (g_inMission) BallsWatch();
    UpTick();
    SfxFrame();
    /* 0.20.0 (Yui: "we should take off a reinforcement when she gets reinforced"). From Yui's private dump (offsets
     * only): the game takes one with game.dll+0x8F3530() (the budget's fraction down by one Helldiver's part, sent to
     * the others; the host's to do), and the number left is game.dll+0x8F3B10(the budget). A Reinforce thrown with
     * nobody dead takes none by itself (0.20.0's run), so hers is taken here. */
    if (g_takeOne)
    {
        g_takeOne = 0;
        uintptr_t budget = Pointer(game + 0x33266A0);
        if (budget && hf->code_matches(game + 0x8F3530, "40 56 48 83 EC 20 48 8B 35") && hf->code_matches(game + 0x8F3B10, "40 53 48 83 EC 20 8B 41 08"))
        {
            uint32_t before = (uint32_t)((uint64_t (*)(uintptr_t))(game + 0x8F3B10))(budget);
            ((void (*)(void))(game + 0x8F3530))();
            Log("her Reinforce took one reinforcement: %u left, %u before", (uint32_t)((uint64_t (*)(uintptr_t))(game + 0x8F3B10))(budget), before);
        }
        else Log("her Reinforce took no reinforcement: the budget's code is not the reviewed one");
    }
    /* 0.18.0 (Yui: "the reinforcement now shows its input when she's dead but doesn't register the player input at
     * all"). From Yui's private dump (offsets only): the stratagem input matcher, game.dll+0x66D8C0, passes over
     * Reinforce when the session has exactly one player (two places: "cmp dword [session+0x84], 1" after "cmp type,
     * 0x7C", at +0x66DAFA and +0x66E046). While she is down that 1 reads 0, which a player count never is, so the
     * solo player's Reinforce is matched like anyone's; it is put back when she stands. */
    {
        static int state = -1;
        int want = g_herDownAt && !atomic_load(&g_she) ? 1 : 0;
        /* 0.19.0: and the ball's landing (game.dll+0x6AAB30) counts the dead Helldivers a Reinforce could bring and
         * fails the ball at none ("je" at +0x6AAD8C after "test r15d, r15d": Yui's "stratagem failed"; 0.19.0's own
         * run: a Reinforce ball thrown with her down and nobody dead never became a beacon). While she is down that
         * jump is two no-ops, so the ball becomes its beacon and the mod brings her with it. */
        if (state < 0) state = hf->code_matches(game + 0x66DAFA, "83 B8 84 00 00 00 01 0F 84") && hf->code_matches(game + 0x66E046, "83 B8 84 00 00 00 01 0F 84") && hf->code_matches(game + 0x6AAD89, "45 85 FF 74 A3 41 83 FF 01 75 21") ? 0 : 2;
        if (state == 2) { static int said; if (!said++) Log("the stratagem input is not the reviewed code: a solo player's Reinforce stays unread"); }
        else if (state != want)
        {
            uint8_t v = want ? 0 : 1;
            static const uint8_t jump[2] = { 0x74, 0xA3 }, none[2] = { 0x90, 0x90 };
            int bad = hf->write(game + 0x66DAFA + 6, &v, 1) | hf->write(game + 0x66E046 + 6, &v, 1) | hf->write(game + 0x6AAD8C, want ? none : jump, 2);
            Log("the stratagem input: a solo player's Reinforce is %s (%s)", want ? "read while she is down" : "as the game has it again", bad ? "the write was REFUSED" : "written");
            state = want;
        }
    }
    UpShare();
    static double iconsAt;
    if (atomic_load(&g_stKnown) && !atomic_load(&g_iconsDone) && g_now >= iconsAt) { iconsAt = g_now + 2; if (IconsLoad()) atomic_store(&g_iconsDone, 1); }
    { static double curAt; static int curDone, curTries; if (!curDone && g_now >= curAt) { curAt = g_now + 2; curTries++; curDone = CurrencyIcons(curTries >= 90) || curTries >= 90; } }
    { static int wasIn; if (wasIn && !g_inMission) { atomic_store(&g_bunkN, 0); g_herButton = 0; g_bunkPhase = 0; memset(g_bunkDone, 0, sizeof g_bunkDone); } wasIn = g_inMission; }   /* a mission's bunkers are seen as it loads, so they are forgotten as one ends */
    if (!g_inMission)
    {
        memset(g_foe, 0, sizeof g_foe);
        for (int i = 0; i < 8; i++) atomic_store(&g_downPeer[i], 0);
        for (int i = 0; i < SLOTS + 2; i++) atomic_store(&g_slotWait[i], -1);
        if (atomic_load(&g_she)) Gone("left with the mission");
        g_missionFresh = 1;
        for (int i = 0; i < 8; i++) { atomic_store(&g_divers[i].e, 0); g_divers[i].bubble = 0; g_divers[i].bubbleShown = 0; g_divers[i].barrierUntil = 0; g_divers[i].treating = 0; }
        g_sheBall.bubble = 0; g_sheBall.bubbleShown = 0; g_sheBall.fieldSince = 0;
        g_call = 0;
        return;
    }
    uint32_t me = atomic_load(&g_avatar);
    if (me) { HfSpawnEvent s; memset(&s, 0, sizeof s); s.entity = me; s.resource = AVATAR; OnSpawn(mod, &s.info, NULL); }
    /* 0.13.0 (Yui: "she should be dropped in with the Helldiver at mission start"): once a mission, when the host's
     * Helldiver has stood on the ground for two seconds, she arrives beside him as her stratagem brings her. */
    {
        static int dropped;
        static double stillSince;
        static float lastZ;
        static uint32_t lastMe;
        float p[3], aim[3];
        if (me != lastMe) { lastMe = me; stillSince = 0; }
        if (g_missionFresh)
        {
            static const char* const modes[MODE_N] = {"Shining with her kit", "a plain Helldiver (no kit)", "nobody (the companion is off)"};
            int m = atomic_load(&g_optMode);
            if (m != g_mode || !g_modeSaid) Log("the companion this mission: %s", modes[m]);
            g_mode = m;
            g_modeSaid = 1;
        }
        if (g_missionFresh) { g_missionFresh = 0; g_herButton = 0; dropped = 0; stillSince = 0; g_rejoin = 0; g_returnAt = 0; g_podUntil = 0; g_herDownAt = 0; }
        if (g_returnAt && g_now >= g_returnAt) { g_returnAt = 0; if (!atomic_load(&g_she)) { g_rejoin = 1; g_herDownAt = 0; Log("no Reinforce came for her in %.0f s: she drops in again", (double)s_returnAfter); } }
        if (g_mode != MODE_OFF && ((s_autoDrop > 0.5f && !dropped) || g_rejoin) && me && Role() != HF_SESSION_JOINER && g_ready && g_res && !atomic_load(&g_she) && !g_call && !g_podUntil && PlayerPose(p, aim))
        {
            if (!stillSince || fabsf(p[2] - lastZ) > 0.6f) { stillSince = g_now; lastZ = p[2]; }
            else if (g_now - stillSince > 2)
            {
                float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]), at[3] = {p[0] - (n > 0.01f ? aim[1] / n : 0) * 6, p[1] + (n > 0.01f ? aim[0] / n : 1) * 6, p[2]};   /* her pod lands 6 m to the side */
                dropped = 1;
                HostCall(at, g_rejoin ? "her return's" : "the drop's");
                g_rejoin = 0;
            }
        }
        else if (atomic_load(&g_she) || g_call || g_podUntil) dropped = 1;
    }
    {
        static int left;
        float p[3], aim[3];
        if (g_foeAsk) { left = g_foeAsk; g_foeAsk = 0; }
        static double foeAt;
        if (g_now >= foeAt && g_testFoe[0])
        {
            int up = 0, all = 0;
            for (int i = 0; i < 12; i++) if (g_testFoe[i]) { all++; up += ArAlive(g_testFoe[i]); }
            foeAt = g_now + 5;
            Log("test: %d of %d foes alive", up, all);
            if (!up) memset(g_testFoe, 0, sizeof g_testFoe);
        }
        if (left && g_inMission)
        {
            int st = KbLoadFor(g_foeRes1);
            if (!st) { Log("test: the foes' package was refused"); left = 0; }
            else if (st == HF_PACKAGE_RESIDENT && PlayerPose(p, aim))
            {
                float dx = 1, dy = 0;
                for (int k = 0; k < 24; k++)   /* the first way round her with 24 m of open ground, from the way you look */
                {
                    float a = atan2f(aim[1], aim[0]) + (float)((k & 1) ? -(k + 1) / 2 : k / 2) * 0.2618f;
                    float to[3] = {p[0] + cosf(a) * 24, p[1] + sinf(a) * 24, p[2]};
                    dx = cosf(a); dy = sinf(a);
                    if (SheSees(to)) break;
                }
                for (int i = 0; i < left; i++)
                {
                    float at[3] = {p[0] + dx * 24 - dy * 3 * (i - left / 2), p[1] + dy * 24 + dx * 3 * (i - left / 2), p[2] + 0.5f};
                    g_testFoe[i] = KbSpawnEntity(g_foeRes1, at, "a test foe");
                    Log("test: foe %d is entity %u", i, g_testFoe[i]);
                }
                left = 0;
            }
        }
    }
    {   /* a box from her pack, told by the host */
        uint32_t want = atomic_load(&g_boxFor), mine = atomic_load(&g_avatar);
        HfFn_EntityToNetwork net = hf_fn_EntityToNetwork(self);
        if (want) { atomic_store(&g_boxFor, 0); if (mine && net && net(mine) == want) Log("her Supply Pack: a box for you: %s", BoxGive(mine) ? "given" : "not needed"); }
    }
    if (g_shotAt)   /* the test word "at" */
    {
        static double shotNext;
        float p[3];
        uint32_t s = atomic_load(&g_she);
        if (!s || !UnitPos(s, p)) g_shotAt = 0;
        else if (g_now >= shotNext)
        {
            float from[3] = {p[0] + 6, p[1], p[2] + 1.2f}, dir[3] = {-1, 0, 0};
            int32_t hp = 0; uint32_t life = 0;
            shotNext = g_now + 0.2;
            HealthOf(s, &hp, &life);
            int r = hf->spawn_projectile ? hf->spawn_projectile(self, HF_PROJECTILE_AR23_LIBERATOR, from, dir) : -1;
            if (g_shotAt % 5 == 0 || g_shotAt == 1) Log("test: a round at her (%d), %d to go, her health %d", r, g_shotAt - 1, hp);
            g_shotAt--;
        }
    }
    if (ask == 1 && Role() != HF_SESSION_JOINER)
    {
        float p[3], aim[3];
        if (PlayerPose(p, aim))
        {
            float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
            float at[3] = {p[0] + (n > 0.01f ? aim[0] / n : 1) * 3, p[1] + (n > 0.01f ? aim[1] / n : 0) * 3, p[2]};
            HostCall(at, "the test file's");
        }
    }
    /* a test's own wound (Yui: enemies are finicky): this machine's Helldiver's health written down, never under 1 */
    if (ask == 3 && me)
    {
        uintptr_t r = HealthRec(me);
        int32_t now = 0;
        if (r && ReadAt(r + 20, &now, 4) && now > 1)
        {
            int32_t want = now - g_fileArg < 1 ? 1 : now - g_fileArg;
            Log("test: your health %d -> %d (%s)", now, want, hf->write(r + 20, &want, 4) ? "the write FAILED" : "written");
        }
    }
    /* a real hit for tests (0.3.1's written-down health drew no dart from her: the medic answers hits, not low health):
     * a Liberator round fired at your chest from 4 m in front of you, or the game's own limb injury */
    if (ask == 4 && me)
    {
        float p[3], aim[3];
        if (PlayerPose(p, aim))
        {
            float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
            float ax = n > 0.01f ? aim[0] / n : 1, ay = n > 0.01f ? aim[1] / n : 0;
            float from[3] = {p[0] + ax * 4, p[1] + ay * 4, p[2] + 1.2f}, dir[3] = {-ax, -ay, 0};
            Log("test: a round at you: %d", hf->spawn_projectile ? hf->spawn_projectile(self, HF_PROJECTILE_AR23_LIBERATOR, from, dir) : -1);
        }
    }
    if (ask == 6 && me)
    {
        float a = DiverArmor(me);
        Log("test: your armour value %.2f (the armory's %.0f): damage x%.2f; in Creed Field x%.2f", (double)a, (double)(a * 50 + 50), (double)ArmorFactor(a), (double)ArmorFactor(a + s_fieldArmor / 50));
    }
    if (ask == 7 && me && Role() != HF_SESSION_JOINER)
    {
        float p[3], aim[3];
        if (PlayerPose(p, aim))
        {
            float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
            float at[3] = {p[0] + (n > 0.01f ? aim[0] / n : 1) * 25, p[1] + (n > 0.01f ? aim[1] / n : 0) * 25, p[2]};
            BeaconTest(g_fileArg > 0 ? (uint32_t)g_fileArg : HF_STRATAGEM_ORBITAL_PRECISION_STRIKE, me, at);
        }
    }
    /* a test's own death (Yui: "teleport the player up and have them take drop damage"): this machine's Helldiver put
     * <m> up in the air */
    if (ask == 8 && me && g_setPosition)
    {
        float p[3];
        if (UnitPos(me, p)) { p[2] += (float)(g_fileArg > 0 ? g_fileArg : 60); g_setPosition(NULL, me, p); Log("test: you are %d m up", g_fileArg > 0 ? g_fileArg : 60); }
    }
    if (ask == 9 && me && Role() != HF_SESSION_JOINER)
    {
        float p[3], aim[3];
        if (PlayerPose(p, aim))
        {
            float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
            g_ballAt[0] = p[0] + (n > 0.01f ? aim[0] / n : 1) * 25; g_ballAt[1] = p[1] + (n > 0.01f ? aim[1] / n : 0) * 25; g_ballAt[2] = p[2] + 0.3f;
            memset(&g_ballSlot, 0, sizeof g_ballSlot);
            g_ballSlot.type = g_fileArg > 0 ? g_fileArg : (int)HF_STRATAGEM_ORBITAL_PRECISION_STRIKE;
            g_ballSlot.loadSince = g_now;
        }
    }
    /* the test file's "<number> throw <stratagem type>": a real ball of it thrown from above your head to 30 m in front */
    if (ask == 13 && me && Role() != HF_SESSION_JOINER)
    {
        float p[3], aim[3];
        if (PlayerPose(p, aim))
        {
            float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]), fx = n > 0.01f ? aim[0] / n : 1, fy = n > 0.01f ? aim[1] / n : 0;
            float from[3] = {p[0] + fx * 1.2f, p[1] + fy * 1.2f, p[2] + 1.9f}, to[3] = {p[0] + fx * 30, p[1] + fy * 30, p[2]};
            if (!BallThrow(g_fileArg > 0 ? g_fileArg : (int)HF_STRATAGEM_ORBITAL_PRECISION_STRIKE, from, to)) Log("ball: could not be made");
        }
    }
    BallThrowFrame();
    BallFrame();
    if (ask == 5 && me && hf->injure) Log("test: an injury of %d to your chest: %d", g_fileArg, hf->injure(self, HF_LIMB_CHEST, g_fileArg));
    uint32_t she = atomic_load(&g_she);
    /* the test file's "<number> wound <health>": her health set to it; "<number> fall": she goes down, as if killed */
    if (ask == 15 && she && g_mine && g_fileArg > 0)
    {
        uintptr_t rec = HealthRec(she);
        int32_t to = g_fileArg;
        Log("test: her health set to %d: %s", to, rec && !hf->write(rec + 20, &to, 4) ? "yes" : "refused");
    }
    /* research (0.22.0; Yui: "see if we can get the companion to help with the bunker door"): the game's occupied
     * interactables (game.dll+0x3326C88: up to 18 entities of 5 places each, a place's occupant a peer id) */
    if (ask == 19 && me && g_setPosition)   /* goto <place + 10 x side + 100 x metres>: the player beside an occupied interactable */
    {
        uintptr_t m = Pointer(game + 0x3326C88), rec = m ? Pointer(m + 0x228 + 8ull * (g_fileArg % 10)) : 0;
        uint32_t e = 0;
        if (g_fileArg % 10 < atomic_load(&g_bunkN)) { static uint32_t hold[4]; hold[2] = g_bunk[g_fileArg % 10].e; rec = (uintptr_t)hold; }
        float p[3] = {0}, zero[3] = {0, 0, 0}, r = (float)(g_fileArg / 100 ? g_fileArg / 100 : 3), a = (float)(g_fileArg / 10 % 10) * 0.7854f;
        if (rec && ReadAt(rec + 8, &e, 4) && UnitPos(e, p))
        {
            p[0] += cosf(a) * r; p[1] += sinf(a) * r; p[2] += 1.0f;
            g_setPosition(NULL, me, p);
            if (g_setVelocity) g_setVelocity(NULL, me, zero);
            Log("goto: the player put at %.1f %.1f %.1f (entity %u's side %d, %.0f m)", (double)p[0], (double)p[1], (double)p[2], e, g_fileArg / 10 % 10, (double)r);
        }
        else Log("goto: no such occupied interactable");
    }
    /* research: the interactables (game.dll+0x3326D68: map at +0x14050, 0x370-byte instances at [+0x14070], their
     * interactions 0x68 bytes each with the kind at +0x44, the count at +0x340, the open ones a bit mask at [+0x14078]) */
    if (ask == 20 || ask == 21)
    {
        uintptr_t im = Pointer(game + 0x3326D68), insts = im ? Pointer(im + 0x14070) : 0, masks = im ? Pointer(im + 0x14078) : 0;
        for (int k = 0; ask == 20 && k < atomic_load(&g_bunkN) && k < 32; k++)
        {
            uint32_t idx = 0, count = 0, mask[4] = {0};
            uint8_t raw[0x68];
            if (!im || !Lookup(im + 0x14050, g_bunk[k].e, 1048576, &idx) || idx > 2048) { Log("  btn %d: entity %u is no interactable", k, g_bunk[k].e); continue; }
            uintptr_t in = insts + 0x370ull * idx;
            ReadAt(in + 0x340, &count, 4);
            ReadAt(masks + 0x10ull * idx, mask, 16);
            Log("  btn %d: entity %u, instance %u, %u interactions, open mask %x %x %x %x", k, g_bunk[k].e, idx, count, mask[0], mask[1], mask[2], mask[3]);
            for (uint32_t i = 0; i < count && i < 8; i++)
            {
                char hex[0x68 * 3 + 1];
                if (!ReadAt(in + 0x68ull * i, raw, 0x68)) continue;
                for (int b = 0; b < 0x68; b++) snprintf(hex + b * 3, 4, "%02x ", raw[b]);
                Log("    %u: %s", i, hex);
            }
            {
                uint8_t tail[0x30];
                char hex[0x30 * 3 + 1];
                if (ReadAt(in + 0x340, tail, 0x30)) { for (int b = 0; b < 0x30; b++) snprintf(hex + b * 3, 4, "%02x ", tail[b]); Log("    +340: %s", hex); }
            }
        }
        if (ask == 21 && g_fileArg % 10 < atomic_load(&g_bunkN) && im && hf->code_matches(game + 0x979570, "48 89 4C 24 08 53 56 57 41 54 41 55 41 56 48 83 EC 58"))
        {
            uint8_t out[32] = {0};
            uint32_t who = g_fileArg / 10 % 10 ? she : me, btn = g_bunk[g_fileArg % 10].e;
            ((void* (*)(uint64_t, void*, uint32_t, uint32_t, uint32_t))(game + 0x979570))(im, out, btn, who, (uint32_t)(g_fileArg / 100));
            Log("press: interaction %d of entity %u asked for entity %u (%s)", g_fileArg / 100, btn, who, g_fileArg / 10 % 10 ? "her" : "the player");
        }
    }
    if (ask == 22 && g_fileArg % 10 < atomic_load(&g_bunkN))
    {
        uint32_t who = g_fileArg / 10 % 10 ? she : me, btn = g_bunk[g_fileArg % 10].e;
        int way = g_fileArg / 100;
        if (way == 3) Log("sit: entity %u into entity %u: %s, its seat marked taken: %s; now in %u", who, btn, SeatIn(who, btn, 0) ? "done" : "NOT done", SeatMark(btn, 0, 1) ? "yes" : "NO", SeatOf(who));
        else if (way && hf->code_matches(game + 0x637360, "45 85 c0 0f 84 58 01 00 00 53 56 57 41 57 48 83 ec 38 41 8b d8"))
        {
            ((void (*)(uintptr_t, uint64_t, uint32_t, uint32_t, uint32_t, int32_t))(game + 0x637360))(Pointer(game + 0x3326D88), 0, btn, who, 0, way - 1);
            Log("sit: the game's seat request for entity %u into entity %u (flag %d); now in %u", who, btn, way - 1, SeatOf(who));
        }
        else
        Log("sit: entity %u (%s) into entity %u: %s; now in %u", who, g_fileArg / 10 % 10 ? "her" : "the player", btn, SeatIn(who, btn, 0) ? "done" : "NOT done", SeatOf(who));
    }
    if (ask == 23 && g_seaterLeave)
    {
        uint32_t who = g_fileArg ? she : me;
        g_seaterLeave((void*)Pointer(game + 0x3326D78), who);
        Log("stand: entity %u asked to leave its seat; now in %u", who, SeatOf(who));
    }
    {   /* test: "yaw <degrees>": her root turned by the engine's rotation write; where her y axis points is logged then and 1 s on */
        static double logAt[3]; static int yawWas;
        uintptr_t api = Pointer(game + 0x3326308), unitApi = api ? Pointer(api + 0x18) : 0, wp = unitApi ? Pointer(unitApi + 0x90) : 0;
        if (ask == 30 && she && exe)
        {
            float yaw = (float)g_fileArg * 0.017453293f, q[4] = {0, 0, sinf(yaw / 2), cosf(yaw / 2)};
            ((void (*)(uint32_t, int32_t, const float*))(exe + 0x1FD570))(UnitOf(she), 0, q);
            yawWas = g_fileArg; logAt[0] = g_now + 0.05; logAt[1] = g_now + 0.5; logAt[2] = g_now + 1.5;
        }
        for (int i = 0; i < 3; i++) if (logAt[i] && g_now >= logAt[i] && she && wp)
        {
            const float* m = ((const float* (*)(uint32_t, int32_t))wp)(UnitOf(she), 0);
            logAt[i] = 0;
            if (m) Log("test: yaw %d written: her y axis points %.0f degrees, her x axis %.0f (%.2f s on)", yawWas, (double)(atan2f(m[5], m[4]) * 57.29578f), (double)(atan2f(m[1], m[0]) * 57.29578f), i == 0 ? 0.05 : i == 1 ? 0.5 : 1.5);
        }
    }
    if (ask == 31 && she)   /* test: "rot 0": her Rotation component's records; "rot <degrees>": that way written into its 12-byte record */
    {
        uintptr_t rm = Pointer(game + 0x33264A0), big = rm ? Pointer(rm + 0x58) : 0, dirs = rm ? Pointer(rm + 0x60) : 0, eights = rm ? Pointer(rm + 0x68) : 0;
        uint32_t idx = 0;
        float d[3] = {0}, e8[2] = {0}, bigf[48] = {0};
        if (!rm || !Lookup(rm + 0x38, she, 1048576, &idx)) Log("rot: she has no Rotation record");
        else
        {
            char line[900]; int at = 0;
            ReadAt(dirs + 0xCull * idx, d, 12); ReadAt(eights + 8ull * idx, e8, 8); ReadAt(big + 0x298ull * idx, bigf, sizeof bigf);
            for (int k = 0; k < 48 && at < 850; k++) at += snprintf(line + at, sizeof line - (size_t)at, "%.2f ", (double)(fabsf(bigf[k]) < 100000 ? bigf[k] : -999));
            Log("rot: record %u: the 12-byte one %.3f %.3f %.3f, the 8-byte one %.3f %.3f; the big one: %s", idx, (double)d[0], (double)d[1], (double)d[2], (double)e8[0], (double)e8[1], line);
            if (g_fileArg != 0)
            {
                if (g_fileArg >= 3000) Log("rot: %d degrees by FaceWrite: %d", g_fileArg - 3000, FaceWrite(she, (float)(g_fileArg - 3000) * 0.017453293f));
                else if (g_fileArg >= 2000)
                {   /* "rot 2000 + degrees": that way written as the big record's two direction pairs (+0x10 and +0x1C) */
                    float a2 = (float)(g_fileArg - 2000) * 0.017453293f, v[2] = {cosf(a2), sinf(a2)};
                    int r1 = hf->write(big + 0x298ull * idx + 0x10, v, 8), r2 = hf->write(big + 0x298ull * idx + 0x1C, v, 8);
                    Log("rot: %d degrees written as the big record's directions (%d %d)", g_fileArg - 2000, r1, r2);
                }
                else
                {
                float a = (float)(g_fileArg % 1000) * 0.017453293f;
                Log("rot: %d degrees written as the record's %s float (%s)", g_fileArg % 1000, g_fileArg >= 1000 ? "second" : "first", hf->write(dirs + 0xCull * idx + (g_fileArg >= 1000 ? 4 : 0), &a, 4) ? "REFUSED" : "written");
                }
            }
        }
    }
    if (ask == 29) { s_bunkerFace = (float)g_fileArg; Log("test: bunker_face %d", g_fileArg); }   /* test: "face <degrees>" */
    if (ask == 28)   /* test: "field": Creed Field on now, for field_time s (whatever her promotion) */
    {
        g_fieldUntil = g_now + s_fieldTime; g_fieldReady = g_fieldUntil + s_fieldCd;
        Log("test: Creed Field on for %.0f s", (double)s_fieldTime);
    }
    if (ask == 27 && she)   /* research: "ai 0": her behaviour record's first words; "ai <n>": SetBehaviour(she, n - 1) */
    {
        uintptr_t bm = Pointer(game + 0x3326740), recs = bm ? Pointer(bm + 0x60) : 0;
        uint32_t idx = 0, w[24] = {0};
        HfFn_SetBehaviour set = hf_fn_SetBehaviour(self);
        int found = bm && Lookup(bm + 0x40, she, 1048576, &idx);
        if (found && recs && ReadAt(recs + 0x1F8ull * idx, w, sizeof w))
            Log("ai: her behaviour record %u: %u %u %u %u | %u %u %u %u | %u %u %u %u | %u %u %u %u | %u %u %u %u", idx, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]);
        else Log("ai: her behaviour record does not read (found %d)", found);
        if (g_fileArg >= 1000 && g_fileArg < 1100 && found && recs) { uint32_t st = (uint32_t)(g_fileArg - 1000); Log("ai: her stage written %u (%s)", st, hf->write(recs + 0x1F8ull * idx + 8, &st, 4) ? "REFUSED" : "written"); }
        else if (g_fileArg == 1100) Log("ai: paused: %d", AiPause(she, 1));
        else if (g_fileArg == 1101) Log("ai: resumed: %d", AiPause(she, 0));
        else if (g_fileArg >= 2000 && set) { set((void*)bm, she, (uint32_t)(g_fileArg - 2000)); set((void*)bm, she, w[0]); Log("ai: SetBehaviour(she, %d) and back to %u", g_fileArg - 2000, w[0]); }
        else if (g_fileArg > 0 && set) { set((void*)bm, she, (uint32_t)(g_fileArg - 1)); Log("ai: SetBehaviour(she, %d) called", g_fileArg - 1); }
        else if (g_fileArg > 0) Log("ai: SetBehaviour is not here");
    }
    if (ask == 26 && she && g_crossfade)   /* research: "clip <n + 100*loop + 1000*layer>": one of the live build's 32 SEAF animations played on her */
    {
        static const uint64_t k[] = { 0x09794C2CE4D09013ull, 0x1878A11DC7F18818ull, 0x1CA8C51A48A9C7F8ull, 0x21CA337B3B591478ull, 0x227C1143582696A3ull, 0x2DDD84FD077AB921ull, 0x306E62D4F1106A69ull, 0x33A63F79D6C8C6EBull, 0x3B4B782EBB4C6424ull, 0x3E4C734F7CAC24DEull, 0x3E713DB9BD8860AEull, 0x4797927D1D9FD7B6ull, 0x65615CE8A5C2EDE5ull, 0x6EAC03D18FDC1B59ull, 0x70357F6CB251C8F8ull, 0x72FD3FD58CB9628Eull, 0x77EAF199A572D0B4ull, 0x7E2085E39672EF48ull, 0x8C875611397F9D7Bull, 0x9AE0C8EFF8E45603ull, 0xA2496EC5906702D0ull, 0xB0EB3862ED8C04F7ull, 0xB2674D4147CB5004ull, 0xB396E6AA2C30BE96ull, 0xBD7A64EF9310F111ull, 0xC8610631FF64226Aull, 0xD69EF81C036A25D3ull, 0xD7C6464F3E05C97Cull, 0xE7BE25DBFF4DB50Aull, 0xE9B79BC56B423AC7ull, 0xF6AEF313CF6C467Aull, 0xFA09232E100F3F32ull };
        int n = g_fileArg % 100; if (n < 0 || n >= (int)(sizeof k / sizeof k[0])) n = 0;
        int loop = (g_fileArg / 100) % 10, layer = (g_fileArg / 1000) % 10;
        int32_t id = g_crossfade(UnitOf(she), k[n], layer, 0.15f, (uint32_t)loop, 0);
        Log("clip %d: animation %016llx on her (layer %d, loop %d): id %d", n, (unsigned long long)k[n], layer, loop, id);
    }
    if (ask == 25 && she)   /* research: "anim <n>": one of her state machine's events sent to her */
    {
        static const struct { const char* name; uint32_t hash; } k[] = {
    {"interact", 0xE4A4586Du},
    {"interact_loop", 0x8AFC16AAu},
    {"interact_exit", 0xAF3401F8u},
    {"equip_weapon", 0x7B7F267Cu},
    {"emote_equip", 0x29504328u},
    {"emote_exit", 0x8871D658u},
    {"exit_emote", 0xD9FED16Bu},
    {"emote_unequip", 0x437CB552u},
    {"emote_draw", 0x11DB7E96u},
    {"draw_done", 0x2A113A48u},
    {"stim_pistol", 0xF163D17Bu},
    {"idle", 0xFF6F5373u},
    {"stim_pistol_idle", 0x6497FF52u},
    {"stim_pistol_unequip", 0x2767D42Au},
    {"start_end", 0x51AFEA7Cu},
    {"helldiver seat action 4", 0xE86F3C8Cu},
    {"helldiver seat exit 6", 0xDEC1BC5Du},
    {"d55a4144", 0xD55A4144u},
    {"15bcea4e", 0x15BCEA4Eu},
    {"4ed5082e", 0x4ED5082Eu},
    {"d429c3f4", 0xD429C3F4u},
    {"live 1dcc375e", 0x1DCC375Eu},
    {"live 24146408", 0x24146408u},
    {"live 2f33d563", 0x2F33D563u},
    {"live 34c169dd", 0x34C169DDu},
    {"live 39a0d63d", 0x39A0D63Du},
    {"live 3c976868", 0x3C976868u},
    {"live 3ece8fe2", 0x3ECE8FE2u},
    {"live 53b8b092", 0x53B8B092u},
    {"live 5ad99be3", 0x5AD99BE3u},
    {"live 5cbef71e", 0x5CBEF71Eu},
    {"live 6bc9952a", 0x6BC9952Au},
    {"live 7aa90e3e", 0x7AA90E3Eu},
    {"live 7af20ea7", 0x7AF20EA7u},
    {"live 7b96366e", 0x7B96366Eu},
    {"live 7bd2c8b0", 0x7BD2C8B0u},
    {"live a94c5e7f", 0xA94C5E7Fu},
    {"live c122281b", 0xC122281Bu},
    {"live d73d680f", 0xD73D680Fu},
    {"live de772a15", 0xDE772A15u},
    {"live fe19f9a6", 0xFE19F9A6u},
    {"live feba7e9a", 0xFEBA7E9Au}};
        int n = (int)(sizeof k / sizeof k[0]);
        if (g_fileArg >= 0 && g_fileArg < n) Log("anim %d: \"%s\" (%08x) to her: %s", g_fileArg, k[g_fileArg].name, k[g_fileArg].hash, SendAnim(she, k[g_fileArg].hash) ? "sent" : "NOT sent");
        else Log("anim: 0 to %d", n - 1);
    }
    if (ask == 24 && g_fileArg == 2) g_testSafe = 2;   /* safe 2: and her bunker help off, for tests by hand */
    else if (ask == 24) { g_testSafe = !g_testSafe; Log("safe: %s", g_testSafe ? "the player and she take no damage (test)" : "off"); }
    if (ask == 17 || ask == 18)
    {
        uintptr_t m = Pointer(game + 0x3326C88);
        uint32_t n[4] = {0};
        float me3[3] = {0}, aim3[3];
        PlayerPose(me3, aim3);
        if (m) ReadAt(m, n, 16);
        Log("zones: manager %p, counts %u %u %u %u; %d bunker things seen", (void*)m, n[0], n[1], n[2], n[3], atomic_load(&g_bunkN));
        for (int k = 0; k < atomic_load(&g_bunkN) && k < 32; k++)
        {
            float p[3] = {0};
            int ok = UnitPos(g_bunk[k].e, p);
            Log("  bunker thing %d: entity %u, %s, %s at %.1f %.1f %.1f (%.0f m away)", k, g_bunk[k].e, g_bunk[k].res == BUNKER ? "the bunker" : g_bunk[k].res == BUNKER_BTN ? "button" : "left button", ok ? "placed" : "NO place", (double)p[0], (double)p[1], (double)p[2],
                (double)sqrtf((p[0] - me3[0]) * (p[0] - me3[0]) + (p[1] - me3[1]) * (p[1] - me3[1])));
        }
        int best = -1; float bestD = 1e9f; uint32_t bestE = 0;
        for (uint32_t i = 0; m && i < 18 && i < (n[1] > n[2] ? n[1] : n[2]); i++)
        {
            uintptr_t rec = Pointer(m + 0x228 + 8ull * i);
            uint32_t e = 0, flags = 0;
            uint64_t occ[5] = {0};
            uint8_t fr[5] = {0};
            float p[3] = {0};
            if (!rec || !ReadAt(rec + 8, &e, 4)) continue;
            ReadAt(rec + 0x14, &flags, 4);
            ReadAt(m + 0x318 + 0x28ull * i, occ, 40);
            ReadAt(m + 0x2B8 + 5ull * i, fr, 5);
            UnitPos(e, p);
            float d = sqrtf((p[0] - me3[0]) * (p[0] - me3[0]) + (p[1] - me3[1]) * (p[1] - me3[1]));
            if (d < bestD) { bestD = d; best = (int)i; bestE = e; }
            Log("  zone entity %u: entity %u (resource %016llx, flags %x) %.1f m away at %.1f %.1f %.1f; occupants %llx %llx %llx %llx %llx; marks %u %u %u %u %u", i, e, (unsigned long long)ResOf(e), flags, (double)d, (double)p[0], (double)p[1], (double)p[2],
                (unsigned long long)occ[0], (unsigned long long)occ[1], (unsigned long long)occ[2], (unsigned long long)occ[3], (unsigned long long)occ[4], fr[0], fr[1], fr[2], fr[3], fr[4]);
        }
        if (ask == 18 && best >= 0 && hf->code_matches(game + 0x5EF5E0, "48 89 5C 24 20 41 56 41 57 3B 15"))
        {
            ((void (*)(uintptr_t, uint32_t, uint32_t, uint64_t))(game + 0x5EF5E0))(m, bestE, (uint32_t)(g_fileArg & 7), g_fileArg >= 100 ? 0 : 0x5348494E494E47ull);
            Log("zones: entity %u place %d given an occupant", bestE, g_fileArg & 7);
        }
    }
    if (ask == 16 && she && g_mine) { Log("test: she falls: %s", KbRemoveEntity(she, g_res) ? "yes" : "refused"); Gone("is down (the test's)"); she = 0; }
    if (ask == 2 && she && g_mine) { Log("taken away: %s", KbRemoveEntity(she, g_res) ? "yes" : "refused"); Gone("was taken away"); she = 0; }
    CallFrame();
    PodFrame();
    she = atomic_load(&g_she);
    /* 0.13.0: she is gone when her entity is no longer her. Her place not reading is not that: on 27 Dec it stopped
     * reading while the only Helldiver came back down in a pod 745 m up, and she was written off though nothing had
     * killed her (Yui: "Shining got despawned at one point"). Now she is kept, and written off only after 30 s of it. */
    if (she && ResOf(she) != g_res)
    {
        /* the game takes her away, alive, when the only Helldiver comes back down in a pod (seen again in 0.13.0's
         * test, 7 s after her Reinforce): she comes back beside him when he stands (the mission-start drop, again) */
        int alive = g_sheHp > 0 && g_mine;
        Gone("is gone (her entity is no longer hers)");
        if (alive) { g_rejoin = 1; Log("she was taken away alive: she comes back when a Helldiver stands"); }
        she = 0;
    }
    if (she)
    {
        static double lostAt;
        static uint32_t lostWho;
        if (UnitPos(she, g_shePos)) { if (lostAt && lostWho == she) Log("her place reads again after %.1f s", g_now - lostAt); lostAt = 0; }
        else
        {
            if (!lostAt || lostWho != she) { lostAt = g_now; lostWho = she; Log("her place does not read (entity %u, unit %08x): kept, waiting", she, UnitOf(she)); }
            if (g_now - lostAt > 30) { lostAt = 0; Gone("is gone (her place has not read for 30 s)"); }
            atomic_store(&g_sheKnown, atomic_load(&g_she) != 0);
            DiversFrame();
            return;
        }
    }
    atomic_store(&g_sheKnown, she != 0);
    int lead = DiversFrame();
    BoxFrame(she);
    if (!she) return;
    RepairFrame();
    if (g_sheHp <= 0 && g_now - g_sheSince > 2) { Gone("is down"); return; }
    SkillsFrame();
    BunkerFrame();
    if (!g_herButton) FollowFrame(lead);
    if (g_mine) StratFrame(lead);
    static double line;
    if (g_now >= line)
    {
        uint32_t flags = atomic_load(&g_flags);
        line = g_now + 5;
        Log("she: health %d of %d, %.1f m from the Helldiver she looks after (health %d); sent %u, put back %u; %u darts, %.0f health given; %s%s%s", g_sheHp, g_sheMax,
            lead >= 0 ? sqrt(Dist2(g_divers[lead].pos, g_shePos)) : -1.0, lead >= 0 ? g_divers[lead].hp : 0, g_sent, g_warps, g_darts, g_healed, flags & F_CREED ? "Creed " : "",
            flags & F_FIELD ? "Field " : "", flags & F_PROTECT ? "Protect-charged" : "");
    }
}
/* a health record's numbers: parts every 0x228 bytes from +0x208 (name +0x60, armour +0xD8, health +0xE8) */
static void HerNumbers(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0;
    uintptr_t h = g_res && hf->component_record ? hf->component_record("HealthComponentData", g_res, &stride) : 0;
    uintptr_t base = hf->component_record ? hf->component_record("HealthComponentData", MEDIC, &stride) : 0;
    uintptr_t diver = hf->component_record ? hf->component_record("HealthComponentData", AVATAR, &stride) : 0;
    if (!h || h == base) { Log("her own health record is not there: the medic's numbers"); return; }
    int32_t hp = 0, top = s_health;
    float share = 0, was = 0;
    ReadAt(h, &hp, 4);
    hf->write(h, &top, 4);
    int parts = 0;
    for (int z = 0; z < 38 && hp > 0; z++)
    {
        uintptr_t zr = h + 0x208 + 0x228ull * z;
        uint32_t name = 0;
        int32_t zh = 0;
        if (!ReadAt(zr + 0x60, &name, 4) || !name || !ReadAt(zr + 0xE8, &zh, 4) || zh <= 0 || zh > 100000) continue;
        int32_t to = (int32_t)((long long)zh * top / hp);
        hf->write(zr + 0xE8, &to, 4);
        if (parts++ < 8) Log("  her part %d (%08x): health %d -> %d", z, name, zh, to);
    }
    ReadAt(h + 0x184, &was, 4);
    if (diver && ReadAt(diver + 0x184, &share, 4) && share > 0 && share <= 1) hf->write(h + 0x184, &share, 4);
    else share = was;
    Log("her health: %d -> %d, %d parts raised with it; her share of a blast: %.2f (the Helldiver's; the medic's was %s)", hp, top, parts, (double)share, was > 1 ? "not set" : "set");
}
/* 0.14.0 (Yui: "see if the game checks how many players are present and make it +1; a blanket +1 to the director is
 * fine"). From Yui's private dump (offsets only): the enemy director is set up by game.dll+0x94C9C0 (hivemind, its
 * settings, two budgets, tech level, the number of players, ...), which picks the 1 to 4 player column of every
 * per-player number (patrol clock, batch sizes, cooldowns) and clamps the number to 4. Its callers read the number
 * from the session's own count, which also bounds loops over the players, so that count is left alone and the
 * director is told one more. On the host; count_as_player = 0 leaves it. */
typedef float (*DirectorSetupFn)(void* hivemind, void* settings, float encounter, float guard, uint32_t tech, uint32_t players, float g, int32_t kind);
static DirectorSetupFn o_directorSetup;
static float DirectorSetup(void* hivemind, void* settings, float encounter, float guard, uint32_t tech, uint32_t players, float g, int32_t kind)
{
    static uint32_t said;
    uint32_t told = players;
    if (atomic_load(&g_optMode) != MODE_OFF && s_countAsPlayer > 0.5f && s_autoDrop > 0.5f && Role() != HF_SESSION_JOINER && players < 4) told = (players ? players : 1) + 1;
    if (told != players && said != players + 1) { said = players + 1; Log("the director: %u Helldiver%s, told %u (she counts as one)", players, players == 1 ? "" : "s", told); }
    return o_directorSetup(hivemind, settings, encounter, guard, tech, told, g, kind);
}
/* 0.15.0: the squad's reinforcements too (Yui: "the editor can change the counts, could trace from there"). Traced from
 * the Increased Reinforcement Budget booster, in Yui's private dump (offsets only): game.dll+0x8F3A20 answers the
 * reinforcements one Helldiver brings (5, plus the booster's, then the mission's modifiers), and its two callers
 * multiply that by the session's player count (the whole budget, and what is left of it). The count itself bounds
 * loops over the players and is left alone: the answer per Helldiver is raised so that the product is one Helldiver
 * more (5 for one becomes 10; for two, 8 each: 16 for the 15 of three). On every machine, since each works the number
 * out for its own HUD. */
typedef uint32_t (*PerDiverFn)(void* manager);
static PerDiverFn o_perDiver;
static uint32_t PerDiver(void* manager)
{
    static uint32_t said;
    uint32_t each = o_perDiver(manager), players = 0;
    uintptr_t session = Pointer(game + 0x3326468);
    if (atomic_load(&g_optMode) == MODE_OFF || s_countAsPlayer < 0.5f || s_autoDrop < 0.5f || !each || !session || !ReadAt(session + 0x84, &players, 4) || !players || players > 8) return each;
    uint32_t more = (each * (players + 1) + players - 1) / players;
    if (said != each * 16 + players) { said = each * 16 + players; Log("reinforcements: %u for each of %u Helldiver%s (%u), answered %u each (%u): she counts as one", each, players, players == 1 ? "" : "s", each * players, more, more * players); }
    return more;
}
/* 0.17.0 (Yui: "the reinforcement stratagem didn't get enabled when she died, so reinforcement was impossible; the
 * game probably checks the dead player count"). From Yui's private dump (offsets only): the HUD's stratagem entry is
 * lit or dimmed by game.dll+0x1839310 (the entry), which for a ready Reinforce (entry +0x374C the type, +0x3758 its
 * state 1) shows it only when there is more than one player and one of them is dead, and fades it out otherwise,
 * through game.dll+0x1451100 (a widget, 0, 1.0, shown or not, 0.2 s, 0, sixteen zero bytes) on the entry's +0x2870 and
 * +0x24A8. While she is down the entry is shown as the game shows it for a dead Helldiver. Nothing in the code that
 * takes the stratagem's input was found to ask for a dead player, so this may be all that kept it from use; if the
 * game still refuses the code, return_after is the net. On the machine that walks her. */
/* 0.19.0 (Yui, with 0.18.0's input fix in: "the reinforcement says stratagem failed probably it because of the same
 * reason"). From Yui's private dump (offsets only): whether a Reinforce in hand can be used is asked at
 * game.dll+0x66CDB0, which for type 124 wants a dead Helldiver in the session: game.dll+0x60B8E0(session), a loop
 * over the players' states for a 1. Nothing else calls it. While she is down it answers yes. */
typedef uint64_t (*AnyDeadFn)(void* session);
static AnyDeadFn o_anyDead;
static uint64_t AnyDead(void* session)
{
    if (g_herDownAt && !atomic_load(&g_she)) { static int said; if (!said++) Log("the game asked for a dead Helldiver to reinforce: she is one"); return 1; }
    return o_anyDead(session);
}
typedef void (*HudEntryFn)(void* entry);
typedef uint64_t (*WidgetFadeFn)(void* widget, float a, float to, char flag, float seconds, float b, void* zero);
static HudEntryFn o_hudEntry;
static void HudEntry(void* entry)
{
    uintptr_t e = (uintptr_t)entry;
    uint32_t state = 0, type = 0, f1 = 0, f2 = 0;
    float alpha = 0;
    if (!g_herDownAt || atomic_load(&g_she) || !ReadAt(e + 0x3758, &state, 4) || !ReadAt(e + 0x374C, &type, 4) || state != 1 || type != 124
        || !ReadAt(e + 0x2870, &f1, 4) || !ReadAt(e + 0x2920, &f2, 4) || !ReadAt(e + 0x28B4, &alpha, 4)) { o_hudEntry(entry); return; }
    if ((f1 & 0x8000000u) && ((f2 >> 11) & 0x7FF)) return;
    if (alpha >= 1.0f) return;
    uint64_t zero[2] = {0, 0};
    WidgetFadeFn fade = (WidgetFadeFn)(game + 0x1451100);
    fade((void*)(e + 0x2870), 0, 1.0f, 1, 0.2f, 0, zero);
    zero[0] = zero[1] = 0;
    fade((void*)(e + 0x24A8), 0, 1.0f, 0, 0.2f, 0, zero);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    HudInstall();
    SquadInstall();
    MapTagInstall();
    ArInstall();
    if (hf->code_matches(game + 0x94C9C0, "40 53 55 56 57 41 55 41 56 41 57 48 81 EC 00 01 00 00") && !hf->hook(self, game + 0x94C9C0, (void*)DirectorSetup, (void**)&o_directorSetup)) Log("the director's set-up is hooked: she counts as a player");
    else Log("the director's set-up is not the reviewed code: she does not count as a player");
    if (hf->code_matches(game + 0x1839310, "41 56 41 57 48 81 EC 88 00 00 00 F7 81 70 28 00 00 00 00 00 08") && hf->code_matches(game + 0x1451100, "40 56 48 81 EC 90 00 00 00 0F 28 E9 0F 28 DA") && !hf->hook(self, game + 0x1839310, (void*)HudEntry, (void**)&o_hudEntry)) Log("the HUD's stratagem entry is hooked: Reinforce is lit while she is down");
    else Log("the HUD's stratagem entry is not the reviewed code: Reinforce stays as the game shows it");
    SeatPins();
    WbHideInstall();
    g_crossfade = hf_fn_UnitCrossfadeAnimation(self);
    if (!g_crossfade && hf->code_matches(exe + 0x200D80, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 81 EC 90 00 00")) g_crossfade = (HfFn_UnitCrossfadeAnimation)(exe + 0x200D80);
    if (!g_crossfade) Log("the engine's crossfade is not here: no live animations on her");
    if (hf->code_matches(game + 0x60B8E0, "44 8B 81 84 00 00 00 33 D2 45 85 C0 74 17 48 8D 81 E0 02 00 00 83 38 01") && !hf->hook(self, game + 0x60B8E0, (void*)AnyDead, (void**)&o_anyDead)) Log("the dead-Helldiver question is hooked: a Reinforce can be used while she is down");
    else Log("the dead-Helldiver question is NOT hooked: a solo player's Reinforce will be refused");
    if (hf->code_matches(game + 0x8F3A20, "48 89 6C 24 18 57 48 83 EC 20 48 8B 05") && !hf->hook(self, game + 0x8F3A20, (void*)PerDiver, (void**)&o_perDiver)) Log("the reinforcement budget is hooked: she brings her share");
    else Log("the reinforcement budget is not the reviewed code: it stays as it is");
    KbSpawnInstall();
    if (hf->code_matches(game + 0x699E40, "40 55 53 57 41 55 41 57 48 8d 6c 24 d0 48 81 ec 30 01 00 00") && !hf->hook(self, game + 0x699E40, (void*)AddStatus, (void**)&original_add))
        Log("status hook placed");
    else Log("the status hook could not be placed: her darts heal the stim's full amount, no barrier");
    g_bubbleRes = hf->resource_hash("yui/shining/barrier");
    g_show = (HfFn_UnitSetUnitVisibility)EngineFn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    g_pose = (HfFn_UnitSetLocalPose)EngineFn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    if (hf->code_matches(game + 0x878160, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 3B 15 ?? ?? ?? ?? 4C 8B 15")) g_rating = (RatingFn)(game + 0x878160);
    else Log("armour: the game's armour value function is not the reviewed code: Helldivers are counted at rating %.0f", (double)s_allyArmor);
    Log(KbWalletInit() ? "upgrades: the wallet is in reach: buying is open on the ship" : "upgrades: the game's payment code is not the reviewed one: nothing can be bought");
    g_ready = 1;
    Log("ready: her stratagem is %u; skill %d; a dart gives %.0f health; Creed +%.0f%% %.0f s / %.0f s; Auto Protect %.0f damage, %.0f s charge; Creed Field +%.0f%% and +%.0f armour (to x%.2f damage) %.0f s / %.0f s",
        g_type, s_skill, (double)s_stimHeal, (double)s_creedBonus * 100, (double)s_creedTime, (double)s_creedCd, (double)s_protectPool, (double)s_protectCd, (double)s_fieldBonus * 100,
        (double)s_fieldArmor, (double)ArmorFactor(Units(s_allyArmor) + s_fieldArmor / 50), (double)s_fieldTime, (double)s_fieldCd);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Shining " VERSION);
    LoadSettings();
    static const char* const own[] = {"HealthComponentData", "InventoryComponentData", NULL};
    HfEntity she = {sizeof she};
    she.base = MEDIC;
    she.name = "yui/shining/shining";
    she.own_components = own;
    /* 0.27.0 (Yui: "the live version has the animation on SEAF and it's a feature too"). It has: the live build's SEAF
     * soldier has 32 more animations than this build's, on the same skeleton. hellforge-data.json brings them over
     * from the player's own Steam copy, and they are played on her with the engine's crossfade. Her unit stays the
     * base's own: a copy of the SEAF unit under another name crashed the engine when she spawned (helldivers2.exe
     * +0x7FE9C5, a table keyed by the unit's name that a copy is not in). */
    g_res = api->add_entity(mod, &she);
    if (!g_res) { Log("her entity was refused: nothing to call"); return 1; }
    if (api->on(mod, HF_EVENT_ENTITIES_READY, HerNumbers, NULL)) Log("her health can't be set (no ENTITIES_READY)");
    HfStratagem st = {sizeof st};
    /* her hellpod: a sentry's pod (delivery 2) that sets her down. Under Mission, so it is in no loadout section;
     * nobody throws it: the mod calls it with no beacon. */
    static uint64_t cargo[1];
    cargo[0] = g_res;
    st.base = HF_STRATAGEM_AMG43_MACHINE_GUN_SENTRY;
    st.name = "yui/shining/call";
    st.title = "Shining's Hellpod";
    st.description = "Shining drops in with the squad by herself. This is not called by hand.";
    st.code = "LLRRUUDDL";
    st.cooldown = 5;
    st.uses = -1;
    st.payload = cargo;
    st.payload_count = 1;
    st.category = HF_CATEGORY_MISSION;
    st.flags = HF_TRAIT_HELLPOD;   /* not a sentry's traits: with them she came with the ship's sentry upgrades (1,008 health for 672) */
    g_type = api->add_stratagem(mod, &st);
    Log(g_type ? "her hellpod is stratagem type %u" : "her hellpod was not added (%u): she is put down without one", g_type);
    char local[MAX_PATH - 64];
    DWORD len = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (len && len < sizeof local) snprintf(g_file, sizeof g_file, "%s\\HellForgeMods\\shining.txt", local);
    if (len && len < sizeof local) snprintf(g_loadoutFile, sizeof g_loadoutFile, "%s\\HellForgeMods\\shining-loadout.txt", local);
    if (len && len < sizeof local) snprintf(g_upFile, sizeof g_upFile, "%s\\HellForgeMods\\shining-upgrades.txt", local);
    UpStart();
    LoadoutRead();
    if (s_menuKey >= 1) MenuStart();
    if (hf_on_player_down(mod, OnPlayerDown, NULL, 0) || hf_on_player_spawn(mod, OnPlayerSpawn, NULL, 0)) Log("player events are unavailable: she will not reinforce");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) && api->subscribe(mod, HF_ON_SHARE, OnShare, NULL, 0) &&
             api->subscribe(mod, HF_ON_HEAL, OnHeal, NULL, 0) && !hf_on_damage_pre(mod, OnDamagePre, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
