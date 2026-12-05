/* Hoshino (yui.hoshino): Takanashi Hoshino's kit from Blue Archive, for your own Helldiver (solo or host).
 * Defense mode: her Iron Horus (an SH-20 copy wearing this mod's rig and bands) on her back and a one-handed weapon in
 * hand, so the game holds the shield up. Assault mode: anything else.
 * X: the Iron Horus onto her back (skipped when it is there), her one-handed weapon drawn, then her defense EX: a
 * barrier that takes every hit on her (no damage, stagger or flinch) until it has taken bubble_hits or bubble_seconds
 * pass. It shows as the FX-12 relay's bubble, then shrinks away; it shows again and bursts when it breaks.
 * Z: her magazine refilled, its rounds high explosive (hits and misses) until she reloads, and a barrier of 300 on her.
 * C (the pistol and its grenades) comes in a later build. */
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

#define VERSION "0.2.1"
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
#undef ResOf

KB_ROSTER_EXPORTS(hoshino)
KB_OPTIONS_EXPORTS(hoshino)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_xCd = 40, s_bubbleSeconds = 15, s_bubbleRadius = 6.5f, s_bubbleShow = 0.8f, s_bubbleFade = 0.5f;
static int s_bubbleHits = 25;
static float s_zCd = 30, s_zShield = 300, s_zSeconds = 30, s_zDamage = 150, s_zRadius = 1.5f;
static int s_zAp = 5;
static int s_optionsKey = 0x78;   /* options_key: the key that opens the options screen (120: F9; 0: none) */
static const KbSetting kSettings[] = {
    KB_F("x_cooldown", s_xCd, 0, 600), KB_I("bubble_hits", s_bubbleHits, 1, 1000), KB_F("bubble_seconds", s_bubbleSeconds, 1, 120),
    KB_F("bubble_radius", s_bubbleRadius, 1, 10), KB_F("bubble_show", s_bubbleShow, 0, 5), KB_F("bubble_fade", s_bubbleFade, 0.05f, 5),
    KB_F("z_cooldown", s_zCd, 0, 600), KB_F("z_shield", s_zShield, 0, 100000), KB_F("z_shield_seconds", s_zSeconds, 1, 600),
    KB_F("z_damage", s_zDamage, 0, 100000), KB_F("z_radius", s_zRadius, 0.5f, 10), KB_I("z_ap", s_zAp, 0, 10),
    KB_I("options_key", s_optionsKey, 0, 255),
};

/* The default hoshino.ini: tools/inigen.py writes the file from this text (the mod never writes it) */
static __attribute__((unused)) void DefaultIni(FILE* f)
{
fprintf(f, "; Hoshino %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q), or Shift, Ctrl or Alt alone. The game still sees the keys too, so pick ones it leaves alone.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; X: the Iron Horus onto her back, her one-handed weapon drawn, then her barrier: it takes every hit on her\n"
               "; until it has taken bubble_hits or bubble_seconds s pass. Cooldown x_cooldown s.\n"
               "x_cooldown = %g\nbubble_hits = %d\nbubble_seconds = %g\n"
               "; How the barrier shows: a bubble of radius bubble_radius m round her, shown bubble_show s, then shrinking away over\n"
               "; bubble_fade s.\n"
               "bubble_radius = %g\nbubble_show = %g\nbubble_fade = %g\n"
               "; Z: her magazine refilled, and every round of it high explosive until she reloads: each lands as a blast\n"
               "; of z_damage damage, z_radius m, and her hits pierce armour z_ap. With it, a shield of z_shield damage on\n"
               "; her for z_shield_seconds s at most. Cooldown z_cooldown s.\n"
               "z_cooldown = %g\nz_shield = %g\nz_shield_seconds = %g\nz_damage = %g\nz_radius = %g\nz_ap = %d\n"
               "; The options screen's key (120: F9; 0: none).\noptions_key = %d\n",
        VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label, (double)s_xCd, s_bubbleHits, (double)s_bubbleSeconds,
        (double)s_bubbleRadius, (double)s_bubbleShow, (double)s_bubbleFade, (double)s_zCd, (double)s_zShield, (double)s_zSeconds,
        (double)s_zDamage, (double)s_zRadius, s_zAp, s_optionsKey);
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
static int OneHanded(uint64_t res)
{
    static uint64_t cached;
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
        cached = res;
        return answer = (int)(flags & 1);
    }
    return -1;
}

static uint64_t g_heldRes;
static uint32_t g_heldEntity;
static int Defense(void) { return HorusOnBack() && OneHanded(g_heldRes) == 1; }

static atomic_uint g_shield;   /* her Iron Horus's entity, for the hit hooks */
static atomic_uint g_zeroHer, g_zeroShield;
static atomic_int g_shieldHits;

/* ---- the bands on her Iron Horus (the shield probe's way: units placed whole every frame move; posed meshes in one
 * unit stay at rest in HellForge 0.5) ----------------------------------------------------------------------------- */
static uint32_t g_bandOf, g_rig, g_ride[3], g_band[3];
static int g_shown;

static void ShowBands(int on)
{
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
    float f = FoldTime((float)Rel(m[1], m[0])) * 24, w = f - floorf(f);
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
        g_bandOf = horus;
        Log("her Iron Horus %u: rig unit %08x, bands %08x %08x %08x", horus, g_rig, g_band[0], g_band[1], g_band[2]);
    }
    ShowBands(1);
    PlaceBands();
}

/* ---- her barrier ----------------------------------------------------------------------------------------------- */
static uint32_t g_bubble;
static atomic_int g_up;           /* read by the hit hooks on other threads */
static atomic_int g_soaked;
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
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    (void)me;
    if (d->kind == 8 || d->kind == 9) return;   /* drowning and bleeding out are not hits */
    if (atomic_load(&g_up))
    {
        e->cancel = 1;
        d->amount = 0;   /* both: the bubble probe found a cancel alone let hits through */
        atomic_fetch_add(&g_soaked, 1);
        return;
    }
    ZShieldTakes(e, d);
}
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    (void)me;
    uint32_t shield = atomic_load(&g_shield);
    if (!atomic_load(&g_up) || !shield || d->target != shield) return;
    e->cancel = 1;
    d->amount = 0;
    atomic_fetch_add(&g_soaked, 1);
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
static void StatusInstall(void)
{
    if (!hf->code_matches(game + 0x699E40, "40 55 53 57 41 55 41 57 48 8d 6c 24 d0 48 81 ec 30 01 00 00"))
    { Log("barrier: statuses still land (game.dll+0x699E40 is not the reviewed code)"); return; }
    if (hf->hook(self, game + 0x699E40, (void*)AddStatus, (void**)&original_add)) { Log("barrier: statuses still land (the hook could not be placed)"); return; }
    Log("barrier: refuses fire, gas, EMS stuns and the other harmful statuses on her");
}

/* ---- Z: high-explosive rounds and her barrier (Alva's Brumal Barrier, on her alone) ----------------------------------
 * The round her weapon fires gets the blast as its impact explosion, so a miss explodes too: a live edit of its
 * ProjectileSettings row (read at each impact), shared by every gun firing that round until she reloads. A weapon
 * whose round is not found sets off the blast at her hits instead. Her hits with it pierce armour z_ap (the hit's
 * +0x9C, as Faelynn's Shred). */
static uint32_t g_heBlast;               /* the blast: a copy of the Orbital Gatling Barrage shell's, its own damage */
static atomic_uint g_zWeapon;            /* the weapon Z filled (0: off) */
static uint32_t g_zRound;                /* the round whose row carries the blast (0: blasts at her hits) */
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

static void HitBefore(KbHitCall* c)
{
    uint32_t w = atomic_load(&g_zWeapon), me = atomic_load(&g_avatar);
    uint8_t h[0xA8];
    if (!w || c->kind != KB_HIT_CALC || !ReadAt((uintptr_t)c->hit, h, sizeof h) || Word(h) == 4) return;   /* (4: a blast, her own too) */
    uint32_t target = Word(h + 0x20);
    if (!target || target == me || Word(h + 0x80) != w) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;   /* not the reviewed layout */
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = c->saved[k] > (float)s_zAp ? c->saved[k] : (float)s_zAp;
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
    if (g_zRound) return;   /* the round's own impact sets the blast off */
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
    Log("Z: her rounds are her own again (%s): %u shots, %u hits, %u blasts set off at hits, %u blasts in all", why, atomic_exchange(&g_zShots, 0), g_zHits, g_zBlasts,
        atomic_exchange(&g_zImpacts, 0));
}

static void ZPress(void)
{
    if (g_zLeft > 0) { Log("Z: %.0f s of cooldown left", g_zLeft); return; }
    /* what she holds: the weapon event's (her inventory's selection read 0 in play) */
    uint32_t w = g_heldEntity;
    int cap = w ? MagCapacity(w) : -1, have = w ? MagRounds(w) : -1;
    if (have < 0) { Log("Z: what she holds (%u, %016llx) has no magazine (capacity %d, rounds %d)", w, (unsigned long long)g_heldRes, cap, have); return; }
    if (cap > have) MagAdd(w, cap - have);
    g_zLast = MagRounds(w);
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
    atomic_store(&g_zWeapon, w);
    g_zPool = s_zShield;
    g_zShieldUntil = g_now + s_zSeconds;
    g_zLeft = s_zCd;
    g_zCasts++;
    Log("Z: %d rounds of high explosive (weapon %u, round %u), a barrier of %.0f", g_zLast, w, g_zRound, (double)s_zShield);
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
        if (Act("her high-explosive blast", hf->spawn_explosion(self, g_heBlast, at))) g_zBlasts++;
    }
    if (g_zPool > 0 && g_now > g_zShieldUntil) { g_zPool = 0; Log("Z: her barrier ran out"); }
    if (!w) return;
    int n = MagRounds(w);
    if (n < 0) { ZOff("the weapon is gone"); return; }
    if (n > g_zLast) { ZOff("she reloaded"); return; }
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
static void RowsReady(HfMod* mod, HfEvent event, void* user)
{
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

/* ---- X: the Iron Horus, defense mode, the EX ------------------------------------------------------------------- */
enum { X_IDLE, X_PACKAGE, X_SPAWNED, X_MODE };
static int g_x, g_asked;
static uint32_t g_xNew;
static double g_xAt, g_xLeft;
static uint64_t g_xPkg;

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
    if (!LoadoutPackage(HF_ENTITY_SH20_BALLISTIC_SHIELD_BACKPACK, &g_xPkg)) g_xPkg = 0;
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
        int st = g_xPkg ? hf->load_package(self, g_xPkg) : HF_PACKAGE_RESIDENT;
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_xAt) XAbort("the SH-20's package did not load"); break; }
        if (!(g_xNew = SpawnNear(g_horus, "her Iron Horus"))) { XAbort("no Iron Horus came"); break; }
        g_x = X_SPAWNED;
        g_xAt = g_now + 0.75;   /* its spawn has to finish before it is taken */
        break;
    }
    case X_SPAWNED:
    {
        if (g_now < g_xAt) break;
        if (ResOfWield(g_xNew) != g_horus) { XAbort("the Iron Horus does not read as one"); break; }
        uint32_t old = 0;
        uintptr_t rec = InventoryRecord(me);
        if (rec) ReadAt(rec + 0x0C, &old, 4);
        WieldTake(me, g_xNew, KB_SLOT_BACKPACK);   /* drops what was on her back, where she can pick it up again */
        Log("X: the Iron Horus on her back (%u)%s", g_xNew, old ? "; her backpack is on the ground" : "");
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

/* ---- events ---------------------------------------------------------------------------------------------------- */
static void OnHeld(HfMod* mod, const HfEventInfo* info, void* user)
{
    g_heldRes = ((const HfWeaponEvent*)info)->resource;
    g_heldEntity = ((const HfWeaponEvent*)info)->entity;
    OnWeapon(mod, info, user);
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR || !s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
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
    else { g_alive = 0; XAbort("she is down"); Drop(0, "she is down"); }
}

static void Reset(const char* why)
{
    if (!strcmp(why, "mission start")) KitDecide();
    if (g_raises || g_zCasts) Log("%s: barrier raised %u times, broken %u; Z %u times", why, g_raises, g_broken, g_zCasts);
    XAbort(why);
    Drop(0, why);
    /* a mission's units go with it */
    g_bubble = g_bandOf = g_rig = 0;
    memset(g_band, 0, sizeof g_band);
    g_shown = 0;
    g_popAt = 0;
    g_xLeft = g_zLeft = 0;
    ZOff(why);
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
} HoshinoHud;
static HoshinoHud g_hud = {1};
static int g_defense;
HF_MOD_EXPORT HoshinoHud* hoshino_hud_state(void)
{
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    g_hud.cd[0] = (float)fmax(0, g_zLeft);
    g_hud.cd_max[0] = s_zCd > 0 ? s_zCd : 1;
    g_hud.cd[1] = (float)fmax(0, g_xLeft);
    g_hud.cd_max[1] = s_xCd > 0 ? s_xCd : 1;
    g_hud.cd[2] = 0;
    g_hud.cd_max[2] = 1;
    uint32_t w = atomic_load(&g_zWeapon);
    g_hud.z_on = w != 0;
    g_hud.z_rounds = w && g_zLast > 0 ? (uint32_t)g_zLast : 0;
    g_hud.z_shield = g_now <= g_zShieldUntil ? (float)fmax(0, g_zPool) : 0;
    g_hud.z_shield_max = s_zShield;
    g_hud.x_on = (uint32_t)atomic_load(&g_up);
    g_hud.x_in = g_hud.x_on ? (float)fmax(0, s_bubbleSeconds - (g_now - g_raisedAt)) : 0;
    int soaked = atomic_load(&g_soaked);
    g_hud.x_hits = g_hud.x_on && soaked < s_bubbleHits ? (uint32_t)(s_bubbleHits - soaked) : 0;
    g_hud.x_hits_max = (uint32_t)s_bubbleHits;
    g_hud.c_on = 0;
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
    {"x_cooldown", &s_xCd, NULL}, {"bubble_hits", NULL, &s_bubbleHits}, {"bubble_seconds", &s_bubbleSeconds, NULL},
    {"bubble_radius", &s_bubbleRadius, NULL}, {"bubble_show", &s_bubbleShow, NULL}, {"bubble_fade", &s_bubbleFade, NULL},
    {"z_cooldown", &s_zCd, NULL}, {"z_shield", &s_zShield, NULL}, {"z_shield_seconds", &s_zSeconds, NULL},
    {"z_damage", &s_zDamage, NULL}, {"z_radius", &s_zRadius, NULL}, {"z_ap", NULL, &s_zAp},
};
HF_MOD_EXPORT int hoshino_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int hoshino_option_set(const char* name, double value) { return OptionSet(name, value); }

static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();   /* the options screen's changes, in a mission or not */
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission || !game || !kb_kit_on) return;   /* (standing by: another kit is picked) */
    MyItems();
    g_defense = s_ready && Defense();
    g_xLeft = fmax(0, g_xLeft - dt);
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
            else Log("%s: not in this build yet", s_keys[i].label);
        }
        prev[i] = down;
    }
    XFrame();
    ZFrame();
    BandsFrame();
    BubbleFrame();
}

#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
/* the options screen's SKILLS view: {setting} her value, {setting%} as a percentage */
static const KbOpSkill kSkills[] = {
    {0, "TACTICAL RELOAD", "Refills the magazine of the weapon in her hands. Until she reloads, every round of it lands as a "
        "high-explosive blast ({z_damage} damage), hit or miss, and her hits pierce armour {z_ap}. With it, a shield on her that "
        "takes {z_shield} damage, for {z_shield_seconds} s at most. Cooldown {z_cooldown} s."},
    {1, "IRON HORUS: GUARD", "Gives her the Iron Horus on her back if she does not have it, draws her one-handed weapon so the "
        "shield comes up, then raises her barrier: no damage, stagger, flinch, knockdown or harmful status reaches her or "
        "her shield until it has taken {bubble_hits} hits or {bubble_seconds} s pass. Cooldown {x_cooldown} s."},
    {2, "IRON HORUS: ASSAULT", "Her pistol and three grenades she sets off with her shots. Coming in a later build."},
    {-1, "GUARD AND ASSAULT", "With the Iron Horus on her back and a one-handed weapon in hand she is in Guard: the shield "
        "is up. Anything else is Assault. Her passives for each mode come in a later build."},
};
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    RosterJoin("hoshino", "Hoshino");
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
    api->log(mod, g_horus ? "her Iron Horus is entity %016llx" : "her Iron Horus was not added: X does nothing", (unsigned long long)g_horus);
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) && api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) &&
             api->subscribe(mod, HF_ON_STAT, OnStat, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Hoshino stays off");
    return 0;
}
