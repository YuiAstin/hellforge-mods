/* Veterancy System: the smoke doctrine (smoke_doctrine.c). Smoke, officially. White phosphorus, in practice.
 *
 * Its level is not earned from kills: it is set by the loadout, at a mission's start. Each smoke armament you bring
 * counts one: the Eagle Smoke Strike, the Orbital Smoke Strike, Smoke Mines (the yui.smoke-mines mod's stratagem, when
 * it is installed) and a smoke grenade (the G-3 Smoke or the G-89 Smokescreen). The level is the count minus one, and
 * never under 1: one or two smoke armaments, level 1 (plain smoke); three, level 2; all four, level 3. force_level in
 * the ini forces it as it does the other gear's.
 *   Level 2: what stands inside a smoke cloud catches fire (the game's own fire status, so it can be put out by leaving
 *     the cloud and diving): wp_cloud_buildup of fire build-up every wp_cloud_tick seconds. Helldivers too.
 *   Level 3: white phosphorus fragments rain down inside each cloud and past its edge (wp_frag_spread times its radius),
 *     wp_frag_rate a second per cloud: slow, falling straight down, each a small fire where it lands (a copy of the
 *     enemy conscript's incendiary grenade's blast). Anything within wp_mark_radius of a landing fragment is marked: it
 *     is set on fire again whenever its fire should have burnt out, until it dies. Helldivers too.
 *     And a burst (0.22.2): when a smoke shell, grenade or mine goes off, it throws fragments up and out in arcs, as
 *     white phosphorus does, landing from 1 to wp_burst_reach times the cloud's radius away: wp_burst_strike a strike's
 *     shell, wp_burst_grenade a grenade, wp_burst_mine a mine (at most wp_burst_cap a second in all). They land as the
 *     rain's fragments do. The rain inside the cloud stays, lighter (wp_frag_rate 1).
 *   A fragment lands as a copy of the MD-I4 Incendiary Mines' mine blast (0.22.3), whose package (the stratagem's
 *   loadout package) the mod loads in a mission at level 3, so its fire shows whatever the loadout.
 *   Something already burning is left alone: the mod cannot read the game's statuses, so it remembers what it lit and
 *   lights nothing again for wp_burn_seconds (how long the game's fire burns, an estimate). 0.22.1: the clouds and the
 *   marks lit what was already burning every second or two, which restarted its fire.
 * A cloud: every smoke blast (the G-3's, the G-89's, the Eagle and Orbital Smoke Strikes' shells, Smoke Mines' mines)
 * lasts wp_*_seconds within wp_*_radius metres of where it went off. The game does not say how big or how long a cloud
 * is: these are estimates, in the ini. Every smoke counts, a teammate's too.
 * Solo or host (fire, fragments and statuses are this machine's simulation). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"
#include "hellforge_globals.h"
#include "field_promotions.h"

#define HELLDIVER 0x4D1C334D294DFA97ull          /* the Helldiver's entity resource */
#define STABLE_EAGLE_SMOKE 0x6472975Au
#define STABLE_ORBITAL_SMOKE 0xDD588E38u
#define SMOKE_MINES_NAME "yui/smoke-mines/smoke_mines"
#define SMOKE_MINES_BLAST "yui/smoke-mines/mine_smoke"
#define EMBER_BASE HF_EXPLOSION_MDI4_INCENDIARY_MINES_MINE   /* 0.22.3: was the Automaton conscript's incendiary grenade (318),
                                                         * whose package is not loaded on most missions: its blast never showed */

static const HfApi* g_hf;
static HfMod* g_mod;
static int g_level = 1, g_count, g_counted;
static double g_now;

/* inigen:begin */
static int s_wpBuildupOn = 1, s_wpLook = 2;
static float s_wpCloudTick = 1, s_wpCloudBuildup = 50, s_wpFragRate = 1, s_wpFragSpread = 1.6f, s_wpFragCap = 12, s_wpMarkRadius = 2.5f, s_wpBurn = 6,
             s_wpFragDamage = 30, s_wpGrenadeRadius = 7, s_wpGrenadeSeconds = 20, s_wpStrikeRadius = 10, s_wpStrikeSeconds = 30, s_wpMineRadius = 6,
             s_wpMineSeconds = 15;
static float s_wpBurstStrike = 16, s_wpBurstGrenade = 12, s_wpBurstMine = 4, s_wpBurstReach = 2.5f, s_wpBurstCap = 64, s_wpBurstSpeed = 16,
             s_wpBurstGravity = 1;
/* inigen:end */

int wp_setting(const char* key, double v)
{
#define CL(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))
    if (!strcmp(key, "wp_cloud_fire")) s_wpBuildupOn = v != 0;
    else if (!strcmp(key, "wp_cloud_tick")) s_wpCloudTick = (float)CL(v, 0.2, 10);
    else if (!strcmp(key, "wp_cloud_buildup")) s_wpCloudBuildup = (float)CL(v, 1, 1000);
    else if (!strcmp(key, "wp_frag_rate")) s_wpFragRate = (float)CL(v, 0, 20);
    else if (!strcmp(key, "wp_frag_spread")) s_wpFragSpread = (float)CL(v, 0.5, 4);
    else if (!strcmp(key, "wp_frag_cap")) s_wpFragCap = (float)CL(v, 1, 60);
    else if (!strcmp(key, "wp_frag_look")) s_wpLook = (int)CL(v, 1, 4);
    else if (!strcmp(key, "wp_frag_damage")) s_wpFragDamage = (float)CL(v, 0, 10000);
    else if (!strcmp(key, "wp_mark_radius")) s_wpMarkRadius = (float)CL(v, 0.5, 10);
    else if (!strcmp(key, "wp_burst_strike")) s_wpBurstStrike = (float)CL(v, 0, 64);
    else if (!strcmp(key, "wp_burst_grenade")) s_wpBurstGrenade = (float)CL(v, 0, 64);
    else if (!strcmp(key, "wp_burst_mine")) s_wpBurstMine = (float)CL(v, 0, 32);
    else if (!strcmp(key, "wp_burst_reach")) s_wpBurstReach = (float)CL(v, 1, 6);
    else if (!strcmp(key, "wp_burst_cap")) s_wpBurstCap = (float)CL(v, 1, 256);
    else if (!strcmp(key, "wp_burst_speed")) s_wpBurstSpeed = (float)CL(v, 4, 60);
    else if (!strcmp(key, "wp_burst_gravity")) s_wpBurstGravity = (float)CL(v, 0.1, 4);
    else if (!strcmp(key, "wp_burn_seconds")) s_wpBurn = (float)CL(v, 0.5, 30);
    else if (!strcmp(key, "wp_grenade_radius")) s_wpGrenadeRadius = (float)CL(v, 1, 30);
    else if (!strcmp(key, "wp_grenade_seconds")) s_wpGrenadeSeconds = (float)CL(v, 1, 120);
    else if (!strcmp(key, "wp_strike_radius")) s_wpStrikeRadius = (float)CL(v, 1, 30);
    else if (!strcmp(key, "wp_strike_seconds")) s_wpStrikeSeconds = (float)CL(v, 1, 120);
    else if (!strcmp(key, "wp_mine_radius")) s_wpMineRadius = (float)CL(v, 1, 30);
    else if (!strcmp(key, "wp_mine_seconds")) s_wpMineSeconds = (float)CL(v, 1, 120);
    else return 0;
    return 1;
#undef CL
}

/* inigen:begin */
void wp_write_defaults(FILE* f)
{
    fprintf(f, "\n; Smoke doctrine: its level is set by the loadout at a mission's start, not by kills. Each smoke armament counts\n"
               "; one (Eagle Smoke Strike, Orbital Smoke Strike, Smoke Mines from its own mod, a G-3 or G-89 smoke grenade); the\n"
               "; level is that count minus one, at least 1. Three: level 2. All four: level 3. Helldivers burn too.\n"
               "; Level 2: what stands in a smoke cloud gets wp_cloud_buildup fire build-up every wp_cloud_tick s (0: wp_cloud_fire off).\n"
               "wp_cloud_fire = %d\nwp_cloud_tick = %g\nwp_cloud_buildup = %g\n"
               "; Level 3: fragments rain in each cloud, wp_frag_rate a second, out to wp_frag_spread times its radius (at most\n"
               "; wp_frag_cap a second in all), each a small fire where it lands and wp_frag_damage on a direct hit. Their look:\n"
               "; wp_frag_look 1 the Scorcher's plasma, 2 the Liberator's tracer, 3 the MG-43's tracer, 4 a Breaker pellet.\n"
               "; Anything within wp_mark_radius m of a landing fragment is set on fire again each time its fire burns out, until it dies.\n"
               "; wp_burn_seconds: how long the game's fire burns (an estimate); something lit is not lit again before that.\n"
               "wp_frag_rate = %g\nwp_frag_spread = %g\nwp_frag_cap = %g\nwp_frag_look = %d\nwp_frag_damage = %g\nwp_mark_radius = %g\nwp_burn_seconds = %g\n"
               "; The burst (level 3): each smoke blast throws fragments up and out in arcs, landing 1 to wp_burst_reach times its\n"
               "; cloud's radius away: wp_burst_strike for a strike's shell, wp_burst_grenade for a grenade, wp_burst_mine for a mine;\n"
               "; at most wp_burst_cap a second. wp_burst_speed (m/s) and wp_burst_gravity (x the game's) shape the arc.\n"
               "wp_burst_strike = %g\nwp_burst_grenade = %g\nwp_burst_mine = %g\nwp_burst_reach = %g\nwp_burst_cap = %g\nwp_burst_speed = %g\nwp_burst_gravity = %g\n"
               "; How big and how long a cloud is (estimates: the game does not say). Grenades (G-3, G-89), the Eagle and Orbital\n"
               "; Smoke Strikes' shells, Smoke Mines' mines.\n"
               "wp_grenade_radius = %g\nwp_grenade_seconds = %g\nwp_strike_radius = %g\nwp_strike_seconds = %g\nwp_mine_radius = %g\nwp_mine_seconds = %g\n",
        s_wpBuildupOn, (double)s_wpCloudTick, (double)s_wpCloudBuildup, (double)s_wpFragRate, (double)s_wpFragSpread, (double)s_wpFragCap, s_wpLook,
        (double)s_wpFragDamage, (double)s_wpMarkRadius, (double)s_wpBurn, (double)s_wpBurstStrike, (double)s_wpBurstGrenade, (double)s_wpBurstMine,
        (double)s_wpBurstReach, (double)s_wpBurstCap, (double)s_wpBurstSpeed, (double)s_wpBurstGravity, (double)s_wpGrenadeRadius, (double)s_wpGrenadeSeconds, (double)s_wpStrikeRadius,
        (double)s_wpStrikeSeconds, (double)s_wpMineRadius, (double)s_wpMineSeconds);
}
/* inigen:end */

static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x800000000000) && n <= UINT64_C(0x800000000000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && g_hf->read(a, out, n) == 0; }
static float Dist2(const float a[3], const float b[3]) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; }
static uint32_t g_rng = 0x9E3779B9u;
static float Rand01(void) { g_rng = g_rng * 1664525u + 1013904223u; return (float)(g_rng >> 8) / 16777216.0f; }

/* ---- Smoke Mines (another mod): its stratagem and its mines' blast, found by name ------------------------------- */
static uint32_t g_minesType, g_minesStable, g_minesBlast;
static int g_minesLooked;
static void FindSmokeMines(void)
{
    if (g_minesLooked) return;
    g_minesLooked = 1;
    HfContent c;
    for (uint32_t i = 0;; i++)
    {
        memset(&c, 0, sizeof c);
        c.size = sizeof c;
        if (!g_hf->content(g_mod, i, &c)) break;
        if (!c.name) continue;
        if (c.kind == HF_KIND_STRATAGEM && !strcmp(c.name, SMOKE_MINES_NAME)) g_minesType = (uint32_t)c.id;
        if (c.kind == HF_KIND_EXPLOSION && !strcmp(c.name, SMOKE_MINES_BLAST)) g_minesBlast = (uint32_t)c.id;
    }
    uintptr_t row = g_minesType && g_hf->stratagem_row ? g_hf->stratagem_row(g_minesType) : 0;
    if (row) ReadAt(row + 4, &g_minesStable, 4);
    if (g_minesType) g_hf->log(g_mod, "smoke doctrine: Smoke Mines found (stratagem %u, stable id %08x, its mines' blast %u)", g_minesType, g_minesStable, g_minesBlast);
    else g_hf->log(g_mod, "smoke doctrine: Smoke Mines is not installed: three smoke armaments at most (level 2)");
}

/* ---- the level: the smoke armaments in this machine's player's loadout -------------------------------------------- */
static int Level(void)
{
    if (fp_forced_level()) return fp_forced_level();
    int l = g_count - 1;
    return l < 1 ? 1 : l > 3 ? 3 : l;
}
int wp_level(void) { return Level(); }
static void Count(void)
{
    FindSmokeMines();
    HfProfile* p = hf_global_Profile(g_mod);
    uint32_t throwable = 0, pair[64];
    if (!p || !ReadAt((uintptr_t)p + 0x48, &throwable, 4) || !ReadAt((uintptr_t)p + 0x4C, pair, sizeof pair))
    {
        g_hf->log(g_mod, "smoke doctrine: the loadout could not be read: level 1");
        g_count = 0;
        return;
    }
    int eagle = 0, orbital = 0, mines = 0, grenade = throwable == HF_ITEM_G3_SMOKE || throwable == HF_ITEM_G89_SMOKESCREEN;
    char ids[200] = "";
    for (int i = 0; i < 32; i++)
    {
        uint32_t id = pair[2 * i];
        if (!id) continue;
        size_t l = strlen(ids);
        if (l < sizeof ids - 12) snprintf(ids + l, sizeof ids - l, " %08x", id);
        eagle |= id == STABLE_EAGLE_SMOKE;
        orbital |= id == STABLE_ORBITAL_SMOKE;
        mines |= g_minesStable && id == g_minesStable;
    }
    g_count = eagle + orbital + mines + grenade;
    g_hf->log(g_mod, "smoke doctrine: loadout stratagems%s, throwable %08x: Eagle Smoke %s, Orbital Smoke %s, Smoke Mines %s, smoke grenade %s: %d smoke armament(s), level %d",
        ids[0] ? ids : " (none read)", throwable, eagle ? "yes" : "no", orbital ? "yes" : "no", mines ? "yes" : "no", grenade ? "yes" : "no", g_count, Level());
}

/* ---- the clouds --------------------------------------------------------------------------------------------------- */
#define CLOUDS 48
typedef struct Cloud { float pos[3], radius; double until, fragDebt; uint32_t type; } Cloud;
static Cloud g_cloud[CLOUDS];
static unsigned g_clouds, g_burnTicks, g_lit, g_frags, g_fragRefused, g_marked, g_relit;
static int CloudOf(uint32_t type, float* radius, float* seconds)
{
    if (type == HF_EXPLOSION_G3_SMOKE_DETONATION || type == HF_EXPLOSION_G89_SMOKESCREEN_DETONATION) { *radius = s_wpGrenadeRadius; *seconds = s_wpGrenadeSeconds; return 1; }
    if (type == HF_EXPLOSION_EAGLE_SMOKE_STRIKE_PAYLOAD_IMPACT) { *radius = s_wpStrikeRadius; *seconds = s_wpStrikeSeconds; return 1; }
    if (g_minesBlast && type == g_minesBlast) { *radius = s_wpMineRadius; *seconds = s_wpMineSeconds; return 1; }
    return 0;
}

/* ---- who burns: the enemies (rocket_sentry.c's list) and the Helldivers ------------------------------------------- */
#define DIVERS 8
static uint32_t g_diver[DIVERS];
#define MARKS 256
typedef struct Mark { uint32_t e; double next; } Mark;
static Mark g_mark[MARKS];
static void MarkEntity(uint32_t e)
{
    int free_ = -1;
    for (int i = 0; i < MARKS; i++) { if (g_mark[i].e == e) return; if (!g_mark[i].e && free_ < 0) free_ = i; }
    if (free_ < 0) return;
    g_mark[free_].e = e;
    g_mark[free_].next = g_now;   /* lit on the next frame */
    g_marked++;
}
static void Unmark(uint32_t e) { for (int i = 0; i < MARKS; i++) if (g_mark[i].e == e) g_mark[i].e = 0; }
/* what the mod lit and until when it should be burning: nothing is lit again while it burns (re-applying restarts it) */
#define LIT 256
typedef struct Lit { uint32_t e; float acc; double until; } Lit;
static Lit g_litRec[LIT];
static unsigned g_skipped;
static void Light(uint32_t e, float buildup)
{
    Lit* r = NULL;
    int oldest = 0;
    for (int i = 0; i < LIT; i++)
    {
        if (g_litRec[i].e == e) { r = &g_litRec[i]; break; }
        if (g_litRec[i].until < g_litRec[oldest].until) oldest = i;
    }
    if (!r) { r = &g_litRec[oldest]; if (r->until > g_now && r->e) return; r->e = e; r->acc = 0; r->until = 0; }
    if (r->until > g_now) { g_skipped++; return; }
    if (buildup > 100 - r->acc) buildup = 100 - r->acc;   /* never more than ignites it */
    if (buildup <= 0) buildup = 100;
    if (!g_hf->apply_status(g_mod, e, HF_STATUS_FIRE, buildup)) return;
    g_lit++;
    r->acc += buildup;
    if (r->acc >= 100) { r->acc = 0; r->until = g_now + s_wpBurn; }
}

/* every wp_cloud_tick s: what stands in a cloud gets fire build-up */
static void CloudFire(void)
{
    int any = 0;
    for (int c = 0; c < CLOUDS; c++) any |= g_cloud[c].until > g_now;
    if (!any) return;
    g_burnTicks++;
    float p[3];
    for (int i = 0, n = fp_foe_count(); i < n; i++)
    {
        uint32_t e = fp_foe(i);
        if (!e || !fp_foe_pos(i, p)) continue;
        for (int c = 0; c < CLOUDS; c++)
            if (g_cloud[c].until > g_now && Dist2(p, g_cloud[c].pos) < g_cloud[c].radius * g_cloud[c].radius) { Light(e, s_wpCloudBuildup); break; }
    }
    for (int i = 0; i < DIVERS; i++)
    {
        uint32_t e = g_diver[i];
        if (!e || !fp_entity_pos(e, p)) continue;
        for (int c = 0; c < CLOUDS; c++)
            if (g_cloud[c].until > g_now && Dist2(p, g_cloud[c].pos) < g_cloud[c].radius * g_cloud[c].radius) { Light(e, s_wpCloudBuildup); break; }
    }
}

/* ---- level 3: the fragments --------------------------------------------------------------------------------------- */
static uint32_t g_fragType, g_fragDamage, g_ember, g_burstType;
static uint64_t g_emberPackage;
static int g_emberPkg;
static unsigned g_bursts, g_burstFrags, g_burstCut;
static int g_fragReady;
static void Fragments(float dt)
{
    if (!g_fragReady || s_wpFragRate <= 0) return;
    static double budget;
    budget += s_wpFragCap * dt;
    if (budget > s_wpFragCap) budget = s_wpFragCap;
    for (int c = 0; c < CLOUDS; c++)
    {
        Cloud* k = &g_cloud[c];
        if (k->until <= g_now) continue;
        k->fragDebt += s_wpFragRate * dt;
        while (k->fragDebt >= 1 && budget >= 1)
        {
            k->fragDebt -= 1;
            budget -= 1;
            float ang = Rand01() * 6.2831853f, rad = k->radius * s_wpFragSpread * sqrtf(Rand01()), up = 5 + 3 * Rand01();
            float from[3] = {k->pos[0] + cosf(ang) * rad, k->pos[1] + sinf(ang) * rad, k->pos[2] + up}, down[3] = {0, 0, -1};
            int r = g_hf->spawn_projectile(g_mod, g_fragType, from, down);
            if (r == HF_ACT_DONE || r == HF_ACT_REQUESTED || r == HF_ACT_QUEUED) g_frags++;
            else g_fragRefused++;
        }
        if (k->fragDebt > 3) k->fragDebt = 3;
    }
}
/* the burst: fragments thrown up and out from a smoke blast, each aimed to land at a random distance d (1 .. reach x
 * the radius) on the high arc: sin 2a = d g / v^2, a the elevation (kept to 45..75 degrees, so the shot never slows
 * under a tenth of its speed at the top). g is 9.81 x the row's gravity factor, which is unverified: the log gives the
 * first landings' distances to check it. */
#define ORIGINS 8
static float g_origin[ORIGINS][3];
static int g_originNext, g_landLogged;
static void Burst(const float at[3], float radius, float count)
{
    if (!g_fragReady || !g_burstType || count < 1) return;
    static double window, used;
    if (g_now - window >= 1) { window = g_now; used = 0; }
    float g = 9.81f * s_wpBurstGravity, v2 = s_wpBurstSpeed * s_wpBurstSpeed;
    memcpy(g_origin[g_originNext++ % ORIGINS], at, 12);
    g_bursts++;
    for (int i = 0; i < (int)count; i++)
    {
        if (used >= s_wpBurstCap) { g_burstCut++; continue; }
        used += 1;
        float d = radius * (1 + (s_wpBurstReach - 1) * Rand01());
        float x = d * g / v2;
        if (x > 1) x = 1;
        float a = 1.5707963f - 0.5f * asinf(x);              /* the high arc */
        if (a < 0.785f) a = 0.785f;
        if (a > 1.309f) a = 1.309f;
        float az = (i + Rand01() * 0.8f) * 6.2831853f / count;
        float dir[3] = {cosf(az) * cosf(a), sinf(az) * cosf(a), sinf(a)}, from[3] = {at[0], at[1], at[2] + 1.0f};
        int r = g_hf->spawn_projectile(g_mod, g_burstType, from, dir);
        if (r == HF_ACT_DONE || r == HF_ACT_REQUESTED || r == HF_ACT_QUEUED) g_burstFrags++;
        else g_fragRefused++;
    }
}

/* the marked: set on fire again until they die */
static void Relight(void)
{
    for (int i = 0; i < MARKS; i++)
    {
        Mark* m = &g_mark[i];
        if (!m->e || m->next > g_now) continue;
        if (fp_living(m->e) == 0) { m->e = 0; continue; }
        m->next = g_now + 0.5;
        unsigned before = g_lit;
        Light(m->e, 100.0f);
        if (g_lit != before) g_relit++;
    }
}

static void RowsReady(HfMod* mod, HfEvent event, void* user)
{
    uintptr_t row = g_fragType ? g_hf->projectile_row(g_fragType) : 0;
    HfProjectileSettings r;
    if (!row || !ReadAt(row, &r, sizeof r) || !g_fragDamage || !g_hf->damage_row(g_fragDamage))
    {
        g_hf->log(g_mod, "smoke doctrine: the fragment's rows are not there: level 3 rains no fragments");
        return;
    }
    r.velocity = 4; r.gravity = 0.25f; r.drag = 0.02f; r.lifetime = 12; r.lifetime_variance = 0.2f; r.pellet_count = 1;
    g_hf->write(row + offsetof(HfProjectileSettings, pellet_count), &r.pellet_count, 4);
    g_hf->write(row + offsetof(HfProjectileSettings, velocity), &r.velocity, 4);
    g_hf->write(row + offsetof(HfProjectileSettings, gravity), &r.gravity, 4);
    g_hf->write(row + offsetof(HfProjectileSettings, drag), &r.drag, 4);
    g_hf->write(row + offsetof(HfProjectileSettings, lifetime), &r.lifetime, 8);
    HfField sd = HF_FIELD(DamageInfo, standard_damage), dd = HF_FIELD(DamageInfo, durable_damage);
    HfValue v = HF_I32((int32_t)s_wpFragDamage);
    int ok = g_hf->set_live(g_mod, g_fragDamage, &sd, &v, HF_LIVE_SHARED) != 0;
    ok &= g_hf->set_live(g_mod, g_fragDamage, &dd, &v, HF_LIVE_SHARED) != 0;
    g_fragReady = 1;
    uintptr_t brow = g_burstType ? g_hf->projectile_row(g_burstType) : 0;
    if (brow)
    {
        float bv = s_wpBurstSpeed, bg = s_wpBurstGravity, bd = 0, bl[2] = {8, 0.1f};
        uint32_t one = 1;
        g_hf->write(brow + offsetof(HfProjectileSettings, pellet_count), &one, 4);
        g_hf->write(brow + offsetof(HfProjectileSettings, velocity), &bv, 4);
        g_hf->write(brow + offsetof(HfProjectileSettings, gravity), &bg, 4);
        g_hf->write(brow + offsetof(HfProjectileSettings, drag), &bd, 4);
        g_hf->write(brow + offsetof(HfProjectileSettings, lifetime), bl, 8);
        g_hf->log(g_mod, "smoke doctrine: burst fragment type %u: %g m/s, gravity x%g, no drag", g_burstType, (double)bv, (double)bg);
    }
    else g_burstType = 0;
    g_hf->log(g_mod, "smoke doctrine: fragment type %u (look %d) falls at 4 m/s, %g damage on a direct hit (%s); it lands as explosion %u", g_fragType, s_wpLook,
        (double)s_wpFragDamage, ok ? "set" : "REFUSED", g_ember);
}

/* ---- events ------------------------------------------------------------------------------------------------------- */
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    if (!fp_in_mission()) return;
    if (g_ember && e->type == g_ember)
    {
        /* a fragment landed: what is near it burns until it dies */
        if (g_landLogged < 8 && g_bursts)
        {
            float best = 1e30f;
            for (int i = 0; i < ORIGINS && i < g_originNext; i++) { float dd = Dist2(e->position, g_origin[i]); if (dd < best) best = dd; }
            if (best < 60 * 60) { g_landLogged++; g_hf->log(g_mod, "smoke doctrine: a fragment landed %.1f m from the nearest burst", (double)sqrtf(best)); }
        }
        float p[3], r2 = s_wpMarkRadius * s_wpMarkRadius;
        for (int i = 0, n = fp_foe_count(); i < n; i++)
        {
            uint32_t f = fp_foe(i);
            if (f && fp_foe_pos(i, p) && Dist2(p, e->position) < r2) MarkEntity(f);
        }
        for (int i = 0; i < DIVERS; i++)
            if (g_diver[i] && fp_entity_pos(g_diver[i], p) && Dist2(p, e->position) < r2) MarkEntity(g_diver[i]);
        return;
    }
    float radius, seconds;
    if (Level() < 2 || !CloudOf(e->type, &radius, &seconds)) return;
    int slot = 0;
    for (int i = 1; i < CLOUDS; i++) if (g_cloud[i].until < g_cloud[slot].until) slot = i;
    Cloud* k = &g_cloud[slot];
    memcpy(k->pos, e->position, sizeof k->pos);
    k->radius = radius;
    k->until = g_now + seconds;
    k->fragDebt = 0;
    k->type = e->type;
    if (Level() >= 3)
        Burst(e->position, radius, g_minesBlast && e->type == g_minesBlast ? s_wpBurstMine
                                   : e->type == HF_EXPLOSION_EAGLE_SMOKE_STRIKE_PAYLOAD_IMPACT ? s_wpBurstStrike : s_wpBurstGrenade);
    if (g_clouds++ < 6)
        g_hf->log(g_mod, "smoke doctrine: a cloud (explosion %u) at %.1f %.1f %.1f, %.0f m for %.0f s", e->type, (double)e->position[0], (double)e->position[1],
            (double)e->position[2], (double)radius, (double)seconds);
}
static void AddDiver(uint32_t e)
{
    if (!e) return;
    for (int i = 0; i < DIVERS; i++) if (g_diver[i] == e) return;
    for (int i = 0; i < DIVERS; i++) if (!g_diver[i]) { g_diver[i] = e; return; }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* e = (const HfSpawnEvent*)info;
    if (e->resource == HELLDIVER) AddDiver(e->entity);
}
static uint32_t g_avatar;
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user) { g_avatar = ((const HfWeaponEvent*)info)->avatar; }
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    Unmark(k->victim);
    for (int i = 0; i < DIVERS; i++) if (g_diver[i] == k->victim) g_diver[i] = 0;
}

/* ---- the HUD's badges: the smoke stratagems at the doctrine's level ----------------------------------------------- */
int wp_hud_gear(FpGear* out, int max)
{
    int n = 0;
    uint32_t level = (uint32_t)Level();
    if (n < max) out[n++] = (FpGear){HF_STRATAGEM_EAGLE_SMOKE_STRIKE, level};
    if (n < max) out[n++] = (FpGear){HF_STRATAGEM_ORBITAL_SMOKE_STRIKE, level};
    if (g_minesType && n < max) out[n++] = (FpGear){g_minesType, level};
    return n;
}

static void Report(void)
{
    g_hf->log(g_mod, "smoke doctrine (level %d, %d smoke armaments): %u clouds, %u burn ticks, %u fire statuses applied, %u fragments (%u refused), %u marked, %u relit, %u skipped as still burning; %u bursts threw %u (%u over the cap)",
        Level(), g_count, g_clouds, g_burnTicks, g_lit, g_frags, g_fragRefused, g_marked, g_relit, g_skipped, g_bursts, g_burstFrags, g_burstCut);
}
void wp_tick(double now, float dt)
{
    g_now = now;
    if (!fp_in_mission()) return;
    if (!g_counted)
    {
        g_counted = 1;
        Count();
        int level = Level();
        g_level = level;
        if (level >= 2 && !fp_forced_level())
        {
            static const char* kLines[2] = {"Smoke rounds reclassified. Whatever stands in the cloud is now on fire.",
                "White phosphorus authorised. Officially, it is still smoke."};
            fp_toast_line("Smoke doctrine", level, kLines[level >= 3]);
        }
    }
    static double nextBurn, nextReport;
    static unsigned lastLit;
    if (now >= nextReport) { nextReport = now + 30; if (g_lit != lastLit) { lastLit = g_lit; Report(); } }
    if (Level() < 2) return;
    /* level 3: the fragments' blast needs the MD-I4's package in */
    if (Level() >= 3 && g_emberPkg != HF_PACKAGE_RESIDENT && g_emberPackage != ~0ull)
    {
        if (!g_emberPackage)
        {
            uint32_t stride = 0;
            uintptr_t p = g_hf->component_record("LoadoutPackageComponentData", HF_ENTITY_MDI4_INCENDIARY_MINES, &stride);
            if (!p || !ReadAt(p + 8, &g_emberPackage, 8) || !g_emberPackage) { g_emberPackage = ~0ull; g_hf->log(g_mod, "smoke doctrine: the MD-I4's package was not found: the fragments' fire may not show"); }
        }
        if (g_emberPackage && g_emberPackage != ~0ull)
        {
            int was = g_emberPkg;
            g_emberPkg = g_hf->load_package(g_mod, g_emberPackage);
            if (!g_emberPkg) { g_hf->log(g_mod, "smoke doctrine: the MD-I4's package %016llx was refused: the fragments' fire may not show", (unsigned long long)g_emberPackage); g_emberPackage = ~0ull; }
            else if (g_emberPkg == HF_PACKAGE_RESIDENT && was != HF_PACKAGE_RESIDENT) g_hf->log(g_mod, "smoke doctrine: the MD-I4's package %016llx is in: the fragments' fire shows", (unsigned long long)g_emberPackage);
        }
    }
    AddDiver(g_avatar);   /* yours, also when it spawned before the mission's reset */
    if (s_wpBuildupOn && now >= nextBurn) { nextBurn = now + s_wpCloudTick; CloudFire(); }
    if (Level() >= 3) { Fragments(dt); Relight(); }
}
void wp_reset(void)
{
    if (g_clouds || g_lit) Report();
    memset(g_cloud, 0, sizeof g_cloud);
    memset(g_mark, 0, sizeof g_mark);
    memset(g_litRec, 0, sizeof g_litRec);
    g_skipped = 0;
    g_bursts = g_burstFrags = g_burstCut = 0;
    g_landLogged = 0;
    g_originNext = 0;
    memset(g_diver, 0, sizeof g_diver);
    g_clouds = g_burnTicks = g_lit = g_frags = g_fragRefused = g_marked = g_relit = 0;
    g_counted = 0;
    g_count = 0;
}

int wp_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    static const uint32_t kLook[4] = {142u, HF_PROJECTILE_AR23_LIBERATOR, HF_PROJECTILE_MG43_MACHINE_GUN, HF_PROJECTILE_SG225_BREAKER};
    HfExplosion ember = {sizeof ember};
    ember.base = EMBER_BASE;
    ember.name = "yui/field_promotions/wp_ember";
    g_ember = hf->add_explosion ? hf->add_explosion(mod, &ember) : 0;
    HfDamage dmg = {sizeof dmg};
    dmg.base = HF_DAMAGE_AR23_LIBERATOR_AND_3_OTHERS;
    dmg.name = "yui/field_promotions/wp_fragment";
    g_fragDamage = hf->add_damage(mod, &dmg);
    HfProjectile frag = {sizeof frag};
    frag.base = kLook[s_wpLook - 1];
    frag.name = "yui/field_promotions/wp_fragment";
    frag.damage = g_fragDamage;
    frag.impact_explosion = g_ember;
    frag.expiry_explosion = g_ember;
    g_fragType = g_ember && g_fragDamage ? hf->add_projectile(mod, &frag) : 0;
    HfProjectile burst = frag;
    burst.name = "yui/field_promotions/wp_burst";
    g_burstType = g_fragType ? hf->add_projectile(mod, &burst) : 0;
    if (g_fragType && !g_burstType) hf->log(mod, "smoke doctrine: the burst fragment was refused: level 3 rains, without bursts");
    if (!g_fragType) hf->log(mod, "smoke doctrine: the fragment was refused (%s): level 3 rains no fragments", hf->last_log ? hf->last_log(mod) : "");
    else hf->on(mod, HF_EVENT_PROJECTILES_READY, RowsReady, NULL);
    int ok = hf->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) & hf->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &
             hf->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) & hf->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0);
    hf->log(mod, "smoke doctrine: level by smoke armaments brought (count - 1, at least 1); level 2 cloud fire %g every %g s, level 3 fragments %g/s per cloud (look %d)",
        (double)s_wpCloudBuildup, (double)s_wpCloudTick, (double)s_wpFragRate, s_wpLook);
    return ok;
}
