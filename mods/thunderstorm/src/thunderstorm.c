/* Thunderstorm (yui.thunderstorm): a stratagem that calls a lightning storm onto a spot. Build 25480438.
 *
 * Its beacon (a copy of the Orbital Smoke Strike dropping one harmless spotting round, as Fire Mission's) starts a storm
 * of `duration` seconds over a disc of `radius` metres: `big` main bolts and `small` secondary ones at random spots, in
 * bursts. Each bolt is a round dropped straight down from `drop_height` metres (spawn_projectile), so its blast lands on
 * the ground whatever the terrain; the blast deals the bolt's damage and chains an arc (a copy of the Arc Thrower's) to
 * what stands near. Damage and blast copy the Orbital Railcannon Strike's damage type, whose armour penetration is the
 * game's highest, and hurt Helldivers too, as every strike does.
 *
 * The bolt seen is drawn by the mod: when one of its blasts goes off (HF_ON_EXPLOSION, on every machine running it), the
 * Arc Thrower's bolt unit is spawned in zigzag segments from 200 m above down to the blast, thickened (x60 main, x30
 * secondary; Arc Size Probe 0.2.0), and removed after `flash` seconds. The unit is in the Arc Thrower's package, which
 * the mod holds loaded in missions; nothing is drawn until it is resident.
 *
 * Bolts are host-only (spawn_projectile): solo or host. Settings in thunderstorm.ini (read at game start). */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"

#define VERSION "0.1.0"
#define BUILD "25480438"

static const HfApi* hf;
static HfMod* self;
static uintptr_t game;
static double g_clock;
static int g_inMission, g_drawOk;

static void Log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void Log(const char* fmt, ...)
{
    char buf[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(buf, sizeof buf, fmt, a);
    va_end(a);
    hf->log(self, "%s", buf);
}
static int ReadAt(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && a < 0x800000000000ull && hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && v >= 0x10000 && v < 0x800000000000ull ? v : 0; }
static float Uniform(void) { return (float)rand() / RAND_MAX; }

/* ---- settings ------------------------------------------------------------------------------------------------- */
static char g_code[16] = "LRLRDUDU";
static float g_cooldown = 300, g_radius = 40, g_duration = 30, g_delay = 3, g_height = 80, g_flash = 0.35f;
static int g_uses = 1, g_big = 10, g_small = 30, g_bigDamage = 3000, g_smallDamage = 1000, g_bigArc = 400, g_smallArc = 200;
static float g_bigBlast = 6, g_smallBlast = 4, g_bigReach = 20, g_smallReach = 12, g_bigScale = 60, g_smallScale = 30;

static FILE* OpenUtf8(const char* path)
{
    wchar_t wide[MAX_PATH * 2];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, (int)(sizeof wide / sizeof wide[0]))) return NULL;
    return _wfopen(wide, L"r");
}
static float Clamp(double v, double lo, double hi) { return (float)(v < lo ? lo : v > hi ? hi : v); }
/* HellForge holds mod folders read-only while the game runs: the mod only reads its ini, shipped with the defaults */
static void LoadSettings(void)
{
    char path[MAX_PATH * 2], line[256];
    snprintf(path, sizeof path, "%s\\thunderstorm.ini", hf->mod_folder(self));
    FILE* f = OpenUtf8(path);
    if (!f) { Log("thunderstorm.ini not found: the defaults"); return; }
    while (fgets(line, sizeof line, f))
    {
        char* eq = strchr(line, '=');
        if (line[0] == ';' || !eq) continue;
        *eq = 0;
        for (char* e = eq - 1; e >= line && (*e == ' ' || *e == '\t'); e--) *e = 0;
        char* val = eq + 1;
        while (*val == ' ' || *val == '\t') val++;
        if (!strcmp(line, "code"))
        {
            int n = 0;
            for (char* c = val; *c && n < 9; c++)
                if (*c == 'U' || *c == 'D' || *c == 'L' || *c == 'R') g_code[n++] = *c;
            if (n) g_code[n] = 0;
            continue;
        }
        double v = strtod(val, NULL);
        if (!isfinite(v)) continue;
        if (!strcmp(line, "cooldown")) g_cooldown = Clamp(v, 0, 3600);
        else if (!strcmp(line, "uses")) g_uses = v < -1 ? -1 : v > 99 ? 99 : (int)v;
        else if (!strcmp(line, "radius")) g_radius = Clamp(v, 5, 150);
        else if (!strcmp(line, "duration")) g_duration = Clamp(v, 1, 120);
        else if (!strcmp(line, "delay")) g_delay = Clamp(v, 0, 30);
        else if (!strcmp(line, "big")) g_big = (int)Clamp(v, 0, 60);
        else if (!strcmp(line, "small")) g_small = (int)Clamp(v, 0, 120);
        else if (!strcmp(line, "big_damage")) g_bigDamage = (int)Clamp(v, 0, 100000);
        else if (!strcmp(line, "small_damage")) g_smallDamage = (int)Clamp(v, 0, 100000);
        else if (!strcmp(line, "big_arc_damage")) g_bigArc = (int)Clamp(v, 0, 100000);
        else if (!strcmp(line, "small_arc_damage")) g_smallArc = (int)Clamp(v, 0, 100000);
        else if (!strcmp(line, "big_blast")) g_bigBlast = Clamp(v, 0.5, 30);
        else if (!strcmp(line, "small_blast")) g_smallBlast = Clamp(v, 0.5, 30);
        else if (!strcmp(line, "big_arc_reach")) g_bigReach = Clamp(v, 1, 100);
        else if (!strcmp(line, "small_arc_reach")) g_smallReach = Clamp(v, 1, 100);
        else if (!strcmp(line, "big_thickness")) g_bigScale = Clamp(v, 1, 200);
        else if (!strcmp(line, "small_thickness")) g_smallScale = Clamp(v, 1, 200);
        else if (!strcmp(line, "flash")) g_flash = Clamp(v, 0.05, 3);
        else if (!strcmp(line, "drop_height")) g_height = Clamp(v, 10, 300);
    }
    fclose(f);
}

/* ---- the content: per size a damage type, an arc, an explosion and the round that carries it ------------------- */
enum { BIG, SMALL, SIZES };
typedef struct Size
{
    const char* name;
    uint32_t damage, arcDamage, arc, explosion, round;
} Size;
static Size g_size[SIZES] = {{"main"}, {"secondary"}};
static uint32_t g_type, g_noDamage;   /* the stratagem; a damage type dealing nothing (the rounds' own hits) */

#define RAILCANNON_DAMAGE HF_DAMAGE_ORBITAL_RAILCANNON_STRIKE
#define ARC_THROWER_ARC 7u                                     /* the Arc Thrower's arc type (Arc Size Probe 0.2.0) */
#define ROUND_BASE HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY
#define PKG_ARC_THROWER 0x2A9FB8F5D0576EAEull                  /* packages/generated/loadout/arc_thrower: the bolt unit */
#define PKG_ORBITAL_STUN 0x1E6C958B95568DD7ull                 /* packages/generated/loadout/orbital_stun: the main blast's sound */
#define PKG_EMS_MORTAR 0x4666692B63185121ull                   /* packages/generated/loadout/mortar_turret_staticfield */
#define BOLT_UNIT 0x69B4296484F7539Aull                        /* the Arc Thrower's bolt (its arc row +0x50) */

static int AddSize(int s, uint32_t blastBase, float blast)
{
    Size* z = &g_size[s];
    char n[4][64];
    snprintf(n[0], 64, "yui/thunderstorm/%s_damage", z->name);
    snprintf(n[1], 64, "yui/thunderstorm/%s_arc_damage", z->name);
    snprintf(n[2], 64, "yui/thunderstorm/%s_arc", z->name);
    snprintf(n[3], 64, "yui/thunderstorm/%s_blast", z->name);
    HfDamage d = {sizeof d};
    d.base = RAILCANNON_DAMAGE;
    d.name = n[0];
    z->damage = hf->add_damage(self, &d);
    d.name = n[1];
    z->arcDamage = hf->add_damage(self, &d);
    HfArc a = {sizeof a};
    a.base = ARC_THROWER_ARC;
    a.name = n[2];
    a.damage = z->arcDamage;
    z->arc = z->arcDamage ? hf->add_arc(self, &a) : 0;
    HfExplosion x = {sizeof x};
    x.base = blastBase;
    x.name = n[3];
    x.damage = z->damage;
    x.outer_radius = blast;
    x.inner_radius = blast * 0.5f;
    x.arc = z->arc;
    z->explosion = z->damage ? hf->add_explosion(self, &x) : 0;
    char rn[64];
    snprintf(rn, sizeof rn, "yui/thunderstorm/%s_round", z->name);
    HfProjectile p = {sizeof p};
    p.base = ROUND_BASE;
    p.name = rn;
    p.damage = g_noDamage;
    p.impact_explosion = p.expiry_explosion = z->explosion;
    z->round = z->explosion ? hf->add_projectile(self, &p) : 0;
    if (!z->round) Log("%s bolt: its content was refused (%s)", z->name, hf->last_log ? hf->last_log(self) : "");
    return z->round != 0;
}

static void SetDamage(uint32_t id, int amount, const char* what)
{
    HfDamageInfo* d = id ? (HfDamageInfo*)hf->damage_row(id) : NULL;
    if (!d) { Log("%s: its damage row is not there", what); return; }
    d->standard_damage = d->durable_damage = amount;
    Log("%s: %d damage, armour penetration %u/%u/%u/%u, demolition %u", what, amount, d->armor_penetration[0], d->armor_penetration[1],
        d->armor_penetration[2], d->armor_penetration[3], d->demolition);
}
static void RowsReady(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* none = g_noDamage ? (HfDamageInfo*)hf->damage_row(g_noDamage) : NULL;
    if (none) none->standard_damage = none->durable_damage = 0;
    const int damage[SIZES] = {g_bigDamage, g_smallDamage}, arcDamage[SIZES] = {g_bigArc, g_smallArc};
    const float reach[SIZES] = {g_bigReach, g_smallReach};
    for (int s = 0; s < SIZES; s++)
    {
        Size* z = &g_size[s];
        if (!z->round) continue;
        char what[64];
        snprintf(what, sizeof what, "%s bolt", z->name);
        SetDamage(z->damage, damage[s], what);
        snprintf(what, sizeof what, "%s bolt's arc", z->name);
        SetDamage(z->arcDamage, arcDamage[s], what);
        HfArcSettings* a = (HfArcSettings*)hf->arc_row(z->arc);
        if (a) { a->range = reach[s]; a->chain_count = s == BIG ? 3 : 2; a->max_split = s == BIG ? 3 : 2; }
        /* the round falls straight and fast, goes off where it lands, never bounces */
        HfProjectileSettings* r = (HfProjectileSettings*)hf->projectile_row(z->round);
        if (r)
        {
            r->velocity = 400;
            r->gravity = 1;
            r->drag = 0;
            r->lifetime = 2;
            r->lifetime_variance = 0;
            r->arming_distance = 0;
            r->ricochets = 0;
        }
        Log("%s bolt ready: round %u, blast %u, arc %u (reach %.0f m)", z->name, z->round, z->explosion, z->arc, (double)reach[s]);
    }
}

/* ---- the storm ------------------------------------------------------------------------------------------------ */
typedef struct Bolt { double at; int size; float pos[3]; int tries; } Bolt;
static Bolt g_bolts[256];
static int g_nbolts;
static unsigned g_storms, g_dropped, g_drawn;

static void Queue(double at, int size, const float spot[3])
{
    if (g_nbolts >= (int)(sizeof g_bolts / sizeof g_bolts[0])) return;
    Bolt* b = &g_bolts[g_nbolts++];
    double a = Uniform() * 6.283185307, r = g_radius * sqrt(Uniform());   /* uniform over the disc's area */
    b->at = at;
    b->size = size;
    b->pos[0] = spot[0] + (float)(r * cos(a));
    b->pos[1] = spot[1] + (float)(r * sin(a));
    b->pos[2] = spot[2] + g_height;
    b->tries = 0;
}

/* bursts: the storm split into as many bursts as there are main bolts (at least 6), each burst a main bolt or none and
 * its share of the secondaries, a little apart */
static void Storm(const float spot[3])
{
    g_storms++;
    int bursts = g_big > 6 ? g_big : 6;
    float step = g_duration / bursts;
    for (int i = 0; i < bursts; i++)
    {
        double start = g_clock + g_delay + i * step + Uniform() * step * 0.4;
        if (i * g_big / bursts != (i + 1) * g_big / bursts) Queue(start + Uniform() * 0.3, BIG, spot);
        int from = i * g_small / bursts, to = (i + 1) * g_small / bursts;
        for (int k = from; k < to; k++) Queue(start + Uniform() * step * 0.6, SMALL, spot);
    }
    Log("storm %u on (%.0f, %.0f, %.0f): %d main and %d secondary bolts over %.0f s in %d bursts, %.0f m radius", g_storms, (double)spot[0],
        (double)spot[1], (double)spot[2], g_big, g_small, (double)g_duration, bursts, (double)g_radius);
}

/* ---- the drawn bolt ------------------------------------------------------------------------------------------- */
#define ARC_SYS 0x346D5B0u      /* *(game+this): the arc system; its +0 is the World */
#define WORLD_API 0x3326308u    /* *(*(game+this) + 8): the World C API table */
typedef uint32_t (*SpawnUnitFn)(void* world, uint64_t res, const float* m);   /* +0x40 */
typedef void (*DestroyUnitFn)(void* world, uint32_t unit);                    /* +0x60 */
typedef void (*SetVecFn)(void* world, uint32_t unit, uint32_t node, const float* v);   /* +0x590 pos, +0x598 rot, +0x5A0 scale */
static uintptr_t Api(uint32_t off)
{
    uintptr_t t = Pointer(game + WORLD_API), table = t ? Pointer(t + 8) : 0;
    return table ? Pointer(table + off) : 0;
}
static void* World(void) { uintptr_t sys = Pointer(game + ARC_SYS); return sys ? (void*)Pointer(sys) : NULL; }

#define DRAWN 192
static struct { uint32_t unit; double until; } g_drawnUnits[DRAWN];
typedef struct Flash { int size; float pos[3]; } Flash;
static Flash g_flashes[32];
static volatile LONG g_nflashes;

/* a segment of bolt from p to q: placed at p, its +Y turned to q, scaled (k, |q - p|, k) */
static int Segment(void* world, const float p[3], const float q[3], float k, double until)
{
    SpawnUnitFn spawn = (SpawnUnitFn)Api(0x40);
    SetVecFn pos = (SetVecFn)Api(0x590), rot = (SetVecFn)Api(0x598), scale = (SetVecFn)Api(0x5A0);
    int slot = -1;
    for (int i = 0; i < DRAWN && slot < 0; i++) if (!g_drawnUnits[i].unit) slot = i;
    if (!spawn || !pos || !rot || !scale || slot < 0) return 0;
    float d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(len > 0.01f)) return 0;
    for (int i = 0; i < 3; i++) d[i] /= len;
    /* the shortest turn from +Y to d, (x, y, z, w): axis Y x d = (d.z, 0, -d.x), w = 1 + d.y */
    float quat[4] = {d[2], 0, -d[0], 1 + d[1]};
    float n = sqrtf(quat[0] * quat[0] + quat[2] * quat[2] + quat[3] * quat[3]);
    if (n < 1e-4f) { quat[0] = 1; quat[1] = quat[2] = quat[3] = 0; }
    else for (int i = 0; i < 4; i++) quat[i] /= n;
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    uint32_t u = spawn(world, BOLT_UNIT, identity);
    if (!u) return 0;
    float sv[3] = {k, len, k};
    pos(world, u, 0, p);
    rot(world, u, 0, quat);
    scale(world, u, 0, sv);
    g_drawnUnits[slot].unit = u;
    g_drawnUnits[slot].until = until;
    return 1;
}
static float Jitter(void) { return Uniform() * 2 - 1; }
/* a zigzag from 200 m above down to the ground; a main bolt also forks once halfway */
static void Draw(const Flash* f)
{
    void* world = World();
    if (!world || !g_drawOk) return;
    float k = f->size == BIG ? g_bigScale : g_smallScale, sway = f->size == BIG ? 14.0f : 9.0f;
    int n = f->size == BIG ? 8 : 6;
    float pts[9][3];
    for (int i = 0; i <= n; i++)
    {
        float t = (float)i / n, j = (i == 0 || i == n) ? 0 : sway * (1 - t * 0.5f);
        pts[i][0] = f->pos[0] + Jitter() * j;
        pts[i][1] = f->pos[1] + Jitter() * j;
        pts[i][2] = f->pos[2] + 200 * (1 - t);
    }
    double until = g_clock + g_flash;
    int made = 0;
    for (int i = 0; i < n; i++) made += Segment(world, pts[i], pts[i + 1], k, until);
    if (f->size == BIG)
    {
        const float* from = pts[n / 2];
        float end[3] = {from[0] + Jitter() * 25, from[1] + Jitter() * 25, from[2] - 60};
        made += Segment(world, from, end, k * 0.5f, until);
    }
    g_drawn++;
    if (!made && g_drawn < 4) Log("a bolt could not be drawn (the world API refused its units)");
}
static void Undraw(int all)
{
    DestroyUnitFn destroy = (DestroyUnitFn)Api(0x60);
    void* world = World();
    for (int i = 0; i < DRAWN; i++)
        if (g_drawnUnits[i].unit && (all || g_clock >= g_drawnUnits[i].until))
        {
            if (destroy && world && !all) destroy(world, g_drawnUnits[i].unit);
            g_drawnUnits[i].unit = 0;
        }
}

/* ---- events --------------------------------------------------------------------------------------------------- */
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (g_inMission && g_type && e->type == g_type) Storm(e->position);
}
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    int size = !e->type ? -1 : e->type == g_size[BIG].explosion ? BIG : e->type == g_size[SMALL].explosion ? SMALL : -1;
    LONG n = g_nflashes;
    if (size < 0 || n >= (LONG)(sizeof g_flashes / sizeof g_flashes[0])) return;
    g_flashes[n].size = size;
    memcpy(g_flashes[n].pos, e->position, sizeof g_flashes[n].pos);
    g_nflashes = n + 1;
}
static void OnMission(HfMod* mod, const HfEventInfo* info, void* user)
{
    int start = info->kind == HF_ON_MISSION_START;
    if (!start && g_storms) Log("mission end: %u storms, %u bolts dropped, %u drawn", g_storms, g_dropped, g_drawn);
    g_inMission = start;
    g_nbolts = 0;
    g_nflashes = 0;
    Undraw(1);   /* the mission's world and its units are gone */
    g_storms = g_dropped = g_drawn = 0;
}

/* the packages the storm needs, held while in a mission (asked again each second until resident) */
static void Packages(void)
{
    static double next;
    static const uint64_t want[3] = {PKG_ARC_THROWER, PKG_ORBITAL_STUN, PKG_EMS_MORTAR};
    static int resident[3], failedNoted;
    if (!g_inMission || g_clock < next) return;
    next = g_clock + 1;
    for (int i = 0; i < 3; i++)
    {
        if (resident[i]) continue;
        int r = hf->load_package(self, want[i]);
        if (r == HF_PACKAGE_RESIDENT) resident[i] = 1;
        else if (!r && !failedNoted++) Log("package %016llx was refused (%s)", (unsigned long long)want[i], hf->last_log ? hf->last_log(self) : "");
    }
    if (resident[0] && !g_drawOk) { g_drawOk = 1; Log("the bolt's unit is loaded: bolts are drawn"); }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    static const float down[3] = {0.0f, 0.0f, -1.0f};
    g_clock += dt;
    if (!g_inMission) return;
    Packages();
    LONG n = g_nflashes;
    for (LONG i = 0; i < n; i++) Draw(&g_flashes[i]);
    g_nflashes = 0;
    Undraw(0);
    for (int i = 0; i < g_nbolts; )
    {
        Bolt* b = &g_bolts[i];
        if (b->at > g_clock) { i++; continue; }
        int r = hf->spawn_projectile(self, g_size[b->size].round, b->pos, down);
        if (r == HF_ACT_WAITING && ++b->tries < 120) { b->at = g_clock + 0.1; i++; continue; }   /* its packages load */
        if (r && r != HF_ACT_WAITING) g_dropped++;
        else if (g_dropped < 3) Log("a bolt was refused (%s)", hf->last_log ? hf->last_log(self) : "");
        *b = g_bolts[--g_nbolts];
    }
}

/* ---- the spotting round: the call-in without the smoke (as Fire Mission's) -------------------------------------- */
#define SMOKE_BARRAGE 0xDA76A06325E692C9ull  /* the Orbital Smoke Strike's payload (BombardmentComponentData) */
#define SMOKE_SHELL 247u                     /* its shell */
static uint32_t g_spotShell;
static HfSet g_spotSet[12];
static HfEntityDef g_spotDef = {
    .size = sizeof(HfEntityDef),
    .name = "yui/thunderstorm/spotting_round",
    .base = SMOKE_BARRAGE,
    .set = g_spotSet,
    .own_all = 1,
};
static uint64_t g_payload[1];
static void SpotReady(HfMod* mod, HfEvent event, void* user)
{
    HfProjectileSettings* row = g_spotShell ? (HfProjectileSettings*)hf->projectile_row(g_spotShell) : NULL;
    if (!row) { Log("spotting round: its row is not there (the smoke strike's shell may still fall)"); return; }
    row->impact_explosion = 0;
    row->expiry_explosion = 0;
}
static const uint64_t* SpottingPayload(void)
{
    HfProjectile p = {sizeof p};
    p.base = SMOKE_SHELL;
    p.name = "yui/thunderstorm/spotting_round_shell";
    p.damage = g_noDamage;
    g_spotShell = g_noDamage ? hf->add_projectile(self, &p) : 0;
    if (!g_spotShell) { Log("spotting round: the shell could not be added (the beacon keeps the smoke)"); return NULL; }
    int n = 0;
    g_spotSet[n++] = (HfSet){HF_FIELD(Bombardment, salvos), HF_U32(1)};
    g_spotSet[n++] = (HfSet){HF_FIELD(Bombardment, shells_per_salvo), HF_U32(1)};
    g_spotSet[n++] = (HfSet){HF_FIELD_AT(Bombardment, shells, 0), HF_U32(g_spotShell)};
    for (int i = 1; i < 8; i++) g_spotSet[n++] = (HfSet){HF_FIELD_AT(Bombardment, shells, i), HF_U32(0)};
    g_spotSet[n] = (HfSet){0};
    HfRef spotter = hf->register_entity(self, &g_spotDef);
    if (!spotter) { Log("spotting round: the barrage copy was refused (the beacon keeps the smoke)"); return NULL; }
    hf->on(self, HF_EVENT_PROJECTILES_READY, SpotReady, NULL);
    g_payload[0] = spotter;
    return g_payload;
}

/* the World API and the arc system's pointer, as Arc Size Probe 0.2.0 checked them: off (no drawn bolts) if they moved */
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs);
    if (!g || gs != 74727424u) { Log("not build " BUILD ": the bolts fall unseen"); return; }
    if (!hf->code_matches(g + 0x13F2AE9, "48 8D 81 F8 55 9E 01 48 89 05 B9 AA 07 02") ||
        !hf->code_matches(g + 0x13B451B, "48 8B 05 E6 1D F7 01 4C 8B CF 48 8B 0E 45 33 C0"))
    {
        Log("the World API code is not the reviewed code: the bolts fall unseen");
        return;
    }
    game = g;
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    if (!api || api->version < 17 || api->size <= offsetof(HfApi, arc_row) || !api->add_arc) return 1;
    hf = api;
    self = mod;
    LoadSettings();
    srand(GetTickCount());
    HfDamage none = {sizeof none};
    none.base = HF_DAMAGE_ORBITAL_AIRBURST_STRIKE_AND_3_OTHERS;
    none.name = "yui/thunderstorm/no_damage";
    g_noDamage = hf->add_damage(self, &none);
    int ok = AddSize(BIG, HF_EXPLOSION_ORBITAL_EMS_STRIKE_SHELL_IMPACT, g_bigBlast) &
             AddSize(SMALL, HF_EXPLOSION_AM23_EMS_MORTAR_SENTRY_IMPACT, g_smallBlast);
    if (!ok) return 1;
    hf->on(self, HF_EVENT_PROJECTILES_READY, RowsReady, NULL);
    hf->on(self, HF_EVENT_GAME_LOADED, Loaded, NULL);

    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_ORBITAL_SMOKE_STRIKE;   /* a pickable base; its payload is the spotting round */
    st.name = "yui/thunderstorm/thunderstorm";
    st.title = "Orbital Thunderstorm";
    static char description[256];
    snprintf(description, sizeof description, "Calls a lightning storm onto the marked area for %.0f seconds: %d main bolts and %d "
        "smaller ones strike at random, each blast chaining lightning to what stands near. It does not spare Helldivers.",
        (double)g_duration, g_big, g_small);
    st.description = description;
    st.code = g_code;
    st.icon = "yui/thunderstorm/icons/thunderstorm";   /* hellforge-data.json builds it from images/thunderstorm.png */
    st.cooldown = g_cooldown;
    st.uses = g_uses;
    const uint64_t* payload = SpottingPayload();
    if (payload) { st.payload = payload; st.payload_count = 1; }
    g_type = hf->add_stratagem(self, &st);
    if (!g_type) Log("the stratagem was refused (%s)", hf->last_log ? hf->last_log(self) : "");
    ok = hf->subscribe(self, HF_ON_STRATAGEM, OnStratagem, NULL, 0) & hf->subscribe(self, HF_ON_EXPLOSION, OnExplosion, NULL, 0) &
         hf->subscribe(self, HF_ON_MISSION_START, OnMission, NULL, 0) & hf->subscribe(self, HF_ON_MISSION_END, OnMission, NULL, 0);
    if (!ok || !hf->on_game_thread(self, Tick, NULL)) { Log("events or the game thread unavailable"); return 1; }
    g_inMission = hf->game_state(self) == HF_STATE_MISSION;
    Log("Thunderstorm " VERSION ": stratagem %u, code %s; %d main (%d damage) and %d secondary (%d) bolts over %.0f s, %.0f m radius",
        g_type, g_code, g_big, g_bigDamage, g_small, g_smallDamage, (double)g_duration, (double)g_radius);
    return 0;
}
