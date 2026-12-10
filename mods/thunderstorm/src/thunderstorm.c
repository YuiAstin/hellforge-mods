/* Thunderstorm (yui.thunderstorm): a stratagem that calls a lightning storm onto a spot. Build 25480438.
 *
 * Its beacon (a copy of the Orbital Smoke Strike dropping one harmless spotting round, as Fire Mission's) starts a storm
 * of `duration` seconds over a disc of `radius` metres: `big` main bolts and `small` secondary ones at random spots, in
 * bursts. Each bolt strikes the first thing under its spot (the game's raycast from `drop_height` m above the beacon:
 * ground, rock, roof or enemy), and there the mod requests its blast from the game with no source (Beelzebub's
 * explosion request, as Leva's lockdown): it deals the bolt's damage and chains an arc (a copy of the Arc Thrower's) to
 * what stands near, drawn from the blast. With a source (a carrier round, or spawn_explosion's local Helldiver) the
 * arcs ran to and from the player (0.1.1 to 0.1.4). The call-in's round is unseen and its voice lines are cleared.
 * Damage and blast copy the Orbital Railcannon Strike's damage type, whose armour penetration is the
 * game's highest, and hurt Helldivers too, as every strike does.
 *
 * The bolt seen is drawn by the mod: when one of its blasts goes off (HF_ON_EXPLOSION, on every machine running it), the
 * Arc Thrower's bolt unit is spawned in zigzag segments from 200 m above down to the blast, thickened (x60 main, x30
 * secondary; Arc Size Probe 0.2.0), and removed after `flash` seconds. The unit is in the Arc Thrower's package, which
 * the mod holds loaded in missions; nothing is drawn until it is resident.
 *
 * While the storm lasts the sky goes dark on each machine running the mod (Night Probe's way: the sun/moon light off and
 * the sky, direct and ambient shading terms held down through the game's one shading-variable setter); each main bolt
 * lifts the darkness for a moment. Each bolt's thunder is a WAV of the mod's sounds folder, played through Windows at
 * the game's Master x SFX volume, as Ascalon's parry: a Wwise bank of a mod's own never reached the sound engine.
 *
 * Bolts are host-only (spawn_projectile): solo or host. Settings in thunderstorm.ini (read at game start). */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"

#define VERSION "0.2.2"
#define BUILD "25480438"

static const HfApi* hf;
static HfMod* self;
static uintptr_t game;
static double g_clock;
static int g_inMission, g_drawOk, g_pkgReady;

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
static float g_darkness = 0.05f, g_bigVolume = 1, g_smallVolume = 0.7f;
static int g_darken = 1;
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
        else if (!strcmp(line, "darken")) g_darken = v != 0;
        else if (!strcmp(line, "darkness")) g_darkness = Clamp(v, 0, 1);
        else if (!strcmp(line, "big_thunder_volume")) g_bigVolume = Clamp(v, 0, 2);
        else if (!strcmp(line, "small_thunder_volume")) g_smallVolume = Clamp(v, 0, 2);
    }
    fclose(f);
}

/* ---- the content: per size a damage type, an arc's damage type, an arc and an explosion --------------------------- */
enum { BIG, SMALL, SIZES };
typedef struct Size
{
    const char* name;
    uint32_t damage, arcDamage, arc, explosion;
} Size;
static Size g_size[SIZES] = {{"main"}, {"secondary"}};
static uint32_t g_type, g_noDamage;   /* the stratagem; a damage type dealing nothing (the spotting round's hit) */

#define RAILCANNON_DAMAGE HF_DAMAGE_ORBITAL_RAILCANNON_STRIKE
#define ARC_THROWER_ARC 7u                                     /* the Arc Thrower's arc type (Arc Size Probe 0.2.0) */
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
    if (!z->explosion) Log("%s bolt: its content was refused (%s)", z->name, hf->last_log ? hf->last_log(self) : "");
    return z->explosion != 0;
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
        if (!z->explosion) continue;
        char what[64];
        snprintf(what, sizeof what, "%s bolt", z->name);
        SetDamage(z->damage, damage[s], what);
        snprintf(what, sizeof what, "%s bolt's arc", z->name);
        SetDamage(z->arcDamage, arcDamage[s], what);
        HfArcSettings* a = (HfArcSettings*)hf->arc_row(z->arc);
        if (a) { a->range = reach[s]; a->chain_count = s == BIG ? 3 : 2; a->max_split = s == BIG ? 3 : 2; }
        Log("%s bolt ready: blast %u, arc %u (reach %.0f m)", z->name, z->explosion, z->arc, (double)reach[s]);
    }
}

/* ---- the storm ------------------------------------------------------------------------------------------------ */
typedef struct Bolt { double at; int size; float pos[3]; int tries, struck; } Bolt;
static Bolt g_bolts[256];
static int g_nbolts;
static unsigned g_storms, g_dropped, g_drawn, g_blastFails;

static void Queue(double at, int size, const float spot[3])
{
    if (g_nbolts >= (int)(sizeof g_bolts / sizeof g_bolts[0])) return;
    Bolt* b = &g_bolts[g_nbolts++];
    double a = Uniform() * 6.283185307, r = g_radius * sqrt(Uniform());   /* uniform over the disc's area */
    b->at = at;
    b->size = size;
    b->pos[0] = spot[0] + (float)(r * cos(a));
    b->pos[1] = spot[1] + (float)(r * sin(a));
    b->pos[2] = spot[2];
    b->tries = 0;
    b->struck = 0;
}

/* bursts: the storm split into as many bursts as there are main bolts (at least 6), each burst a main bolt or none and
 * its share of the secondaries, a little apart */
static double g_darkFrom, g_darkUntil, g_flashUntil;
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
    double from = g_clock + g_delay - 1.5, until = g_clock + g_delay + g_duration + 3;
    if (g_darkUntil < g_clock) g_darkFrom = from < g_clock ? g_clock : from;
    if (until > g_darkUntil) g_darkUntil = until;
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

/* a bolt unit from p to q: placed at p, its +Y turned to q, scaled (k, |q - p|, k) */
static void Place(void* world, uint32_t u, const float p[3], const float q[3], float k)
{
    SetVecFn pos = (SetVecFn)Api(0x590), rot = (SetVecFn)Api(0x598), scale = (SetVecFn)Api(0x5A0);
    float d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!pos || !rot || !scale || !(len > 0.001f)) return;
    for (int i = 0; i < 3; i++) d[i] /= len;
    /* the shortest turn from +Y to d, (x, y, z, w): axis Y x d = (d.z, 0, -d.x), w = 1 + d.y */
    float quat[4] = {d[2], 0, -d[0], 1 + d[1]};
    float n = sqrtf(quat[0] * quat[0] + quat[2] * quat[2] + quat[3] * quat[3]);
    if (n < 1e-4f) { quat[0] = 1; quat[1] = quat[2] = quat[3] = 0; }
    else for (int i = 0; i < 4; i++) quat[i] /= n;
    float sv[3] = {k, len, k};
    pos(world, u, 0, p);
    rot(world, u, 0, quat);
    scale(world, u, 0, sv);
}
/* a segment of bolt from p to q */
static int Segment(void* world, const float p[3], const float q[3], float k, double until)
{
    SpawnUnitFn spawn = (SpawnUnitFn)Api(0x40);
    SetVecFn pos = (SetVecFn)Api(0x590), rot = (SetVecFn)Api(0x598), scale = (SetVecFn)Api(0x5A0);
    int slot = -1;
    for (int i = 0; i < DRAWN && slot < 0; i++) if (!g_drawnUnits[i].unit) slot = i;
    if (!spawn || !pos || !rot || !scale || slot < 0) return 0;
    float d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(len > 0.01f)) return 0;
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    uint32_t u = spawn(world, BOLT_UNIT, identity);
    if (!u) return 0;
    Place(world, u, p, q, k);
    g_drawnUnits[slot].unit = u;
    g_drawnUnits[slot].until = until;
    return 1;
}
static float Jitter(void) { return Uniform() * 2 - 1; }
/* a zigzag from 200 m above down to the ground; a main bolt also forks once halfway */
static void Thunder(int size);
static void Draw(const Flash* f)
{
    Thunder(f->size);
    if (f->size == BIG) g_flashUntil = g_clock + 0.12 + Uniform() * 0.1;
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


/* ---- the dark sky (Night Probe 0.1.1's way, docs/research/night-lighting.md on the night-research branch) -------- */
#define SETTER 0x100A720u       /* SetShadingVar: (owner, value[4], count 1 or 3, handle, name id, world), every variable every frame */
#define GAME_PTR 0x3326340u
#define SUN_UNIT 0x78AE980u     /* Game+this: the light_source unit holding the sun/moon light */
typedef void (*SetterFn)(void* owner, const float* value, uint32_t count, uint64_t handle, uint32_t name, void* world);
typedef uint32_t (*NameIdFn)(const char* name);
static SetterFn g_setter;
static HfFn_LightSetEnabled g_lightSet;
static HfFn_UnitNumLights g_numLights;
static uintptr_t exe;
static size_t g_exeSize;
static volatile int g_dark;         /* 1: held down; 2: a main bolt's flash (the ambient light let through) */
static void* g_sunOff;
enum { K_SKY = 1, K_STARS, K_AMBIENT };
typedef struct Var { const char* name; int kind; uint32_t id; } Var;
static Var kVars[] = {
    {"sun_light_color.rgb", K_SKY}, {"sun_light_color.intensity", K_SKY}, {"atmosphere_light_color.intensity", K_SKY},
    {"high_altitude_atmosphere_light_color.intensity", K_SKY}, {"space_sun_light_color.intensity", K_SKY},
    {"fake_space_light_color.intensity", K_SKY}, {"fog_sun_intensity", K_SKY}, {"atmosphere_minimum_light", K_SKY},
    {"fog_light_pollution.intensity", K_SKY}, {"skybox_effect_intensity", K_SKY}, {"star_intensity", K_STARS},
    {"ambient_diffuse_tint.intensity", K_AMBIENT}, {"ambient_diffuse_ground_bounce_tint.intensity", K_AMBIENT},
    {"fog_ambient_tint.intensity", K_AMBIENT}, {"fog_ambient_ground_bounce_tint.intensity", K_AMBIENT},
    {"fog_light_ambient_intensity", K_AMBIENT}, {"fog_ambient_during_transition_color_boost.intensity", K_AMBIENT},
};
#define NVARS (sizeof kVars / sizeof kVars[0])
static int g_idsDone;
/* the engine's own name-to-id function, as the sky writer (0x10185F0) calls it: [[game.dll+0x3326308]+0xC0]+0x28 */
static void NameIds(void)
{
    g_idsDone = 1;
    uintptr_t api = Pointer(game + 0x3326308), tab = api ? Pointer(api + 0xC0) : 0, fn = tab ? Pointer(tab + 0x28) : 0;
    if (!fn || fn < exe || fn >= exe + g_exeSize) { Log("dark sky: the engine's name-to-id function is not there: the sky stays lit"); return; }
    for (size_t i = 0; i < NVARS; i++) kVars[i].id = ((NameIdFn)fn)(kVars[i].name);
}
static void SetterDetour(void* owner, const float* value, uint32_t count, uint64_t handle, uint32_t name, void* world)
{
    int dark = g_dark;
    if (dark && value && (count == 1 || count == 3) && name)
        for (size_t i = 0; i < NVARS; i++)
        {
            if (kVars[i].id != name) continue;
            float out[4] = {0, 0, 0, 0};
            if (kVars[i].kind == K_STARS) { ReadAt((uintptr_t)value, out, 4); out[0] *= 0.1f; }
            else if (kVars[i].kind == K_AMBIENT)
            {
                if (dark == 2) break;   /* the flash: the ambient light as the game has it */
                out[0] = out[1] = out[2] = g_darkness;
            }
            g_setter(owner, out, count, handle, name, world);
            return;
        }
    g_setter(owner, value, count, handle, name, world);
}
static void* SunLight(void)
{
    uintptr_t g = Pointer(game + GAME_PTR), api = Pointer(game + 0x3326308), units = api ? Pointer(api + 0x18) : 0;
    uint32_t unit = 0;
    if (!g || !units || !ReadAt(g + SUN_UNIT, &unit, 4) || !unit) return NULL;
    typedef void* (*LightFn)(uint32_t unit, uint32_t index);
    LightFn light = (LightFn)Pointer(units + 0x590);
    if (!light || (g_numLights && g_numLights(unit) == 0)) return NULL;
    return light(unit, 0);
}
/* each frame: dark while a storm lasts, the sun/moon light off with it; a main bolt's flash lets the light through */
static void SkyFrame(void)
{
    static int told;
    int want = g_darken && g_setter && g_inMission && g_clock >= g_darkFrom && g_clock < g_darkUntil;
    if (want && !g_idsDone) NameIds();
    int flash = want && g_clock < g_flashUntil;
    g_dark = want ? (flash ? 2 : 1) : 0;
    if (want && !told++) Log("dark sky: on for the storm (ambient light at %.2f)", (double)g_darkness);
    if (!want && told) { told = 0; Log("dark sky: off"); }
    void* light = g_lightSet && (want || g_sunOff) ? SunLight() : NULL;
    if (!light) return;
    uint32_t flags = 0;
    ReadAt((uintptr_t)light + 0x60, &flags, 4);
    int off = want && !flash;
    if (off && !(flags & 2)) { g_lightSet(light, 0); g_sunOff = light; }
    else if (!off && g_sunOff == light && (flags & 2)) { g_lightSet(light, 1); g_sunOff = NULL; }
}
static void SkyHook(void)
{
    size_t xs = 0;
    exe = hf->module_base("helldivers2.exe", &xs);
    g_exeSize = xs;
    if (!exe || xs != 60719104u || !hf->code_matches(game + SETTER, "48 81 EC 88 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4"))
    { Log("dark sky: the shading code is not the reviewed code: the sky stays lit"); return; }
    if (hf->hook(self, game + SETTER, (void*)SetterDetour, (void**)&g_setter) || !g_setter) { g_setter = NULL; Log("dark sky: the shading setter could not be hooked"); return; }
    g_lightSet = hf_fn_LightSetEnabled(self);
    if (!g_lightSet && hf->code_matches(exe + 0x50BE10, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 83 61 60 FD 48 8B F9 0F B6 F2 8B C6 83 F0 01 03 C0"))
        g_lightSet = (HfFn_LightSetEnabled)(exe + 0x50BE10);
    g_numLights = hf_fn_UnitNumLights(self);
    if (!g_numLights && hf->code_matches(exe + 0x204CF0, "48 83 EC 28 E8 ?? ?? ?? ?? 48 8B C8 48 8B 10 48 83 C4 28 48 FF A2 78 01 00 00"))
        g_numLights = (HfFn_UnitNumLights)(exe + 0x204CF0);
    if (!g_lightSet) Log("dark sky: LightSetEnabled not found: the sun/moon light stays on (the sky terms still go dark)");
}

/* ---- thunder: the mod's WAVs through Windows (waveOut, a few voices so thunder can overlap) ---------------------- */
typedef struct Wav { uint8_t* pcm; uint32_t bytes; WAVEFORMATEX fmt; } Wav;
static Wav g_wav[SIZES];
#define VOICES 12
typedef struct Voice { HWAVEOUT out; WAVEHDR hdr; WAVEFORMATEX fmt; int16_t* buf; double started; } Voice;
static Voice g_voice[VOICES];
/* winmm's waveOut, found at run time so nothing new is linked */
static struct
{
    MMRESULT (WINAPI* open)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD);
    MMRESULT (WINAPI* prepare)(HWAVEOUT, LPWAVEHDR, UINT);
    MMRESULT (WINAPI* unprepare)(HWAVEOUT, LPWAVEHDR, UINT);
    MMRESULT (WINAPI* write)(HWAVEOUT, LPWAVEHDR, UINT);
    MMRESULT (WINAPI* reset)(HWAVEOUT);
    MMRESULT (WINAPI* close)(HWAVEOUT);
} wo;
static char g_userSettings[MAX_PATH];
static unsigned g_thunders, g_thunderCut;
static uint32_t Le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int LoadWav(Wav* w, const char* file)
{
    char path[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s\\sounds\\%s", hf->mod_folder(self), file);
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t* b = size > 44 && size < (32 << 20) ? malloc((size_t)size) : NULL;
    int ok = 0;
    if (b && fread(b, 1, (size_t)size, f) == (size_t)size && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WAVE", 4))
    {
        uint32_t at = 12, pcm16 = 0;
        while (at + 8 <= (uint32_t)size)
        {
            uint32_t len = Le32(b + at + 4);
            if (!memcmp(b + at, "fmt ", 4) && len >= 16)
            {
                pcm16 = b[at + 8] == 1 && b[at + 22] == 16;
                w->fmt.wFormatTag = WAVE_FORMAT_PCM;
                w->fmt.nChannels = (WORD)(b[at + 10] | b[at + 11] << 8);
                w->fmt.nSamplesPerSec = Le32(b + at + 12);
                w->fmt.wBitsPerSample = 16;
                w->fmt.nBlockAlign = (WORD)(w->fmt.nChannels * 2);
                w->fmt.nAvgBytesPerSec = w->fmt.nSamplesPerSec * w->fmt.nBlockAlign;
            }
            if (!memcmp(b + at, "data", 4) && pcm16)
            {
                uint32_t n = len <= (uint32_t)size - (at + 8) ? len : (uint32_t)size - (at + 8);
                w->pcm = malloc(n);
                if (w->pcm) { memcpy(w->pcm, b + at + 8, n); w->bytes = n & ~3u; ok = 1; }
                break;
            }
            at += 8 + len + (len & 1);
        }
    }
    free(b);
    fclose(f);
    return ok;
}
/* the newest user_settings.config of HellForge's profiles (<installation>\userdata\profiles\<profile>\), as Ascalon's */
static void FindUserSettings(void)
{
    char pattern[MAX_PATH], best[MAX_PATH] = "";
    FILETIME newest = {0, 0};
    WIN32_FIND_DATAA fd;
    snprintf(pattern, sizeof pattern, "%s\\..\\..\\userdata\\profiles\\*", hf->mod_folder(self));
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        char path[MAX_PATH];
        WIN32_FILE_ATTRIBUTE_DATA a;
        snprintf(path, sizeof path, "%s\\..\\..\\userdata\\profiles\\%s\\user_settings.config", hf->mod_folder(self), fd.cFileName);
        if (GetFileAttributesExA(path, GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &newest) > 0) { newest = a.ftLastWriteTime; memcpy(best, path, sizeof best); }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    memcpy(g_userSettings, best, sizeof best);
}
/* the game's Master times SFX volume as last saved, 0 to 1; 1 when it cannot be read */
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
/* A voice's device stays open for the session (opening one costs a frame); a voice is busy while its buffer plays. */
static int Busy(const Voice* v) { return v->out && (v->hdr.dwFlags & WHDR_PREPARED) && !(v->hdr.dwFlags & WHDR_DONE); }
static void VoiceStop(Voice* v)
{
    if (!v->out || !(v->hdr.dwFlags & WHDR_PREPARED)) return;
    if (!(v->hdr.dwFlags & WHDR_DONE)) wo.reset(v->out);
    wo.unprepare(v->out, &v->hdr, sizeof v->hdr);
}
/* finished buffers given back (polled each frame: waveOut must not be called from its own callback) */
static void Voices(void)
{
    for (int i = 0; i < VOICES; i++)
        if (g_voice[i].out && (g_voice[i].hdr.dwFlags & WHDR_DONE)) VoiceStop(&g_voice[i]);
}
static void Thunder(int size)
{
    static unsigned told;
    static float volume = -1;
    static double volumeAt = -100;
    Wav* w = &g_wav[size];
    float gain = size == BIG ? g_bigVolume : g_smallVolume;
    if (!w->pcm || gain <= 0 || !wo.open) return;
    if (g_clock - volumeAt > 10) { volume = GameVolume(); volumeAt = g_clock; }   /* re-read now and then: the player may change it */
    gain *= volume * (0.8f + Uniform() * 0.25f);
    if (gain <= 0.001f) return;
    /* a free voice, else the oldest: every bolt is heard when it lands, an old thunder's tail is cut */
    Voice* v = NULL;
    for (int i = 0; i < VOICES && !v; i++) if (!Busy(&g_voice[i])) v = &g_voice[i];
    if (!v)
    {
        v = &g_voice[0];
        for (int i = 1; i < VOICES; i++) if (g_voice[i].started < v->started) v = &g_voice[i];
        g_thunderCut++;
    }
    g_thunders++;
    VoiceStop(v);
    if (!v->buf) v->buf = malloc(g_wav[BIG].bytes > g_wav[SMALL].bytes ? g_wav[BIG].bytes : g_wav[SMALL].bytes);
    if (!v->buf) return;
    if (v->out && memcmp(&v->fmt, &w->fmt, sizeof v->fmt)) { wo.close(v->out); v->out = NULL; }
    if (!v->out)
    {
        if (wo.open(&v->out, WAVE_MAPPER, &w->fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { v->out = NULL; if (!told++) Log("thunder: Windows would not open a sound device"); return; }
        v->fmt = w->fmt;
    }
    const int16_t* src = (const int16_t*)w->pcm;
    for (uint32_t i = 0, n = w->bytes / 2; i < n; i++)
    {
        float x = src[i] * gain;
        v->buf[i] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
    }
    memset(&v->hdr, 0, sizeof v->hdr);
    v->hdr.lpData = (LPSTR)v->buf;
    v->hdr.dwBufferLength = w->bytes;
    v->started = g_clock;
    if (wo.prepare(v->out, &v->hdr, sizeof v->hdr) != MMSYSERR_NOERROR) return;
    if (wo.write(v->out, &v->hdr, sizeof v->hdr) != MMSYSERR_NOERROR) wo.unprepare(v->out, &v->hdr, sizeof v->hdr);
}
static void ThunderInit(void)
{
    HMODULE winmm = LoadLibraryA("winmm.dll");
    if (winmm)
    {
        wo.prepare = (void*)GetProcAddress(winmm, "waveOutPrepareHeader");
        wo.unprepare = (void*)GetProcAddress(winmm, "waveOutUnprepareHeader");
        wo.write = (void*)GetProcAddress(winmm, "waveOutWrite");
        wo.reset = (void*)GetProcAddress(winmm, "waveOutReset");
        wo.close = (void*)GetProcAddress(winmm, "waveOutClose");
        wo.open = (void*)GetProcAddress(winmm, "waveOutOpen");
        if (!wo.prepare || !wo.unprepare || !wo.write || !wo.reset || !wo.close) wo.open = NULL;
    }
    if (!wo.open) { Log("thunder: winmm's waveOut not found: no thunder"); return; }
    int big = LoadWav(&g_wav[BIG], "thunder_big.wav"), small = LoadWav(&g_wav[SMALL], "thunder_small.wav");
    FindUserSettings();
    /* every voice's device opened now: opening one when a bolt lands would hold the game up and the thunder late */
    int opened = 0;
    if (big || small)
    {
        const WAVEFORMATEX* fmt = big ? &g_wav[BIG].fmt : &g_wav[SMALL].fmt;
        uint32_t most = g_wav[BIG].bytes > g_wav[SMALL].bytes ? g_wav[BIG].bytes : g_wav[SMALL].bytes;
        for (int i = 0; i < VOICES; i++)
        {
            Voice* v = &g_voice[i];
            v->buf = malloc(most);
            if (v->buf && wo.open(&v->out, WAVE_MAPPER, fmt, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) { v->fmt = *fmt; opened++; }
            else v->out = NULL;
        }
    }
    Log("thunder: %d of %d voices open", opened, VOICES);
    Log("thunder: %s, %s; the game's volume (Master x SFX) reads %.2f", big ? "thunder_big.wav" : "no thunder_big.wav",
        small ? "thunder_small.wav" : "no thunder_small.wav", (double)GameVolume());
}

/* ---- the chained arcs drawn from their blast ---------------------------------------------------------------------
 * The game draws an arc's bolt from its source to its head, and takes the source again every frame from the shooter
 * (docs/research/arc-freeze.md: R+0x38 the entity, R+0x40 the unit). The blasts are credited to the local Helldiver, so
 * each chained arc was drawn from the player (played 0.1.1). The arc itself travels straight from the blast: its true
 * start is its head less the distance travelled along its velocity. After ArcPost, the storm's arcs (its two arc types)
 * get that start back: written into the record and the bolt unit placed again; the lingering visual of the same slot
 * (V, which ArcEnd copies from R and which also takes its start from the source) likewise. */
#define ARC_POST 0x13B5510u
#define SLOTS 256
typedef void (*ArcPostFn)(void* sys);
static ArcPostFn g_post;
static unsigned g_arcsMoved;
static struct { uint8_t ours; float start[3], end[3]; } g_arcSlot[SLOTS];
/* the storm's recent blasts (from HF_ON_EXPLOSION), each given to the first arc that starts after it */
static struct { float pos[3]; double at; int used; } g_blast[16];
static int g_blastNext;
static unsigned g_arcNotes;
static void Blast(const float pos[3])
{
    memcpy(g_blast[g_blastNext].pos, pos, 12);
    g_blast[g_blastNext].at = g_clock;
    g_blast[g_blastNext].used = 0;
    g_blastNext = (g_blastNext + 1) % 16;
}
static const float* NextBlast(void)
{
    int best = -1;
    for (int i = 0; i < 16; i++)
        if (!g_blast[i].used && g_clock - g_blast[i].at < 0.5 && (best < 0 || g_blast[i].at < g_blast[best].at)) best = i;
    if (best < 0) return NULL;
    g_blast[best].used = 1;
    return g_blast[best].pos;
}
static float Dist(const float* a, const float* b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }
typedef struct Recent { float start[3], end[3]; double at; } Recent;
static Recent g_recent[64];
static int g_recentNext;
static unsigned g_vNotes, g_lingerMoved;
static double g_arcsUntil;
/* the storm's arcs this frame and the last two seconds, by where they end */
static void Remember(const float start[3], const float end[3])
{
    for (int i = 0; i < 64; i++)
        if (g_clock - g_recent[i].at < 2 && Dist(g_recent[i].start, start) < 0.5f && Dist(g_recent[i].end, end) < 15)
        { memcpy(g_recent[i].end, end, 12); g_recent[i].at = g_clock; return; }   /* the same bolt, its head moved on */
    Recent* r = &g_recent[g_recentNext];
    g_recentNext = (g_recentNext + 1) % 64;
    memcpy(r->start, start, 12);
    memcpy(r->end, end, 12);
    r->at = g_clock;
}
static const Recent* Match(const float end[3])
{
    for (int i = 0; i < 64; i++)
        if (g_recent[i].at && g_clock - g_recent[i].at < 2 && Dist(g_recent[i].end, end) < 1.0f) return &g_recent[i];
    return NULL;
}
static int Ours(uint32_t type) { return type && (type == g_size[BIG].arc || type == g_size[SMALL].arc); }
static void PostDetour(void* sys)
{
    g_post(sys);
    uintptr_t a = (uintptr_t)sys;
    if (!game || a != Pointer(game + ARC_SYS)) return;
    void* world = (void*)Pointer(a);
    uint8_t active[SLOTS];
    if (!world || !ReadAt(a + 0x30, active, sizeof active)) return;
    static uint8_t seen[SLOTS];
    static unsigned notes;
    int storm = g_clock < g_darkUntil + 3;
    for (int i = 0; i < SLOTS; i++)
    {
        uint32_t type = 0;
        if (!active[i]) seen[i] = 0;
        /* while a storm lasts, the first arcs of any type are logged as they start (which hops are whose) */
        if (active[i] && !seen[i] && storm && notes < 16 && ReadAt(a + 0x15130 + 4u * i, &type, 4))
        {
            uintptr_t r = a + 0x130 + 0x118u * i;
            float at[6] = {0};
            uint32_t hop = 0, ids[3] = {0};
            float travelled = 0;
            ReadAt(r, at, 24);
            ReadAt(r + 0x2C, &hop, 4);
            ReadAt(r + 0x34, &travelled, 4);
            ReadAt(r + 0x38, ids, 12);
            notes++;
            Log("new arc in slot %d: type %u, hop %u, start (%.1f %.1f %.1f), head (%.1f %.1f %.1f), %.1f m travelled, shooter %08x, other %08x, unit %08x",
                i, type, hop, (double)at[0], (double)at[1], (double)at[2], (double)at[3], (double)at[4], (double)at[5], (double)travelled, ids[0], ids[1], ids[2]);
        }
        if (active[i]) seen[i] = 1;
        if (active[i] && ReadAt(a + 0x15130 + 4u * i, &type, 4) && Ours(type))
        {
            uintptr_t r = a + 0x130 + 0x118u * i;
            float head[3], vel[3], travelled = 0;
            uint32_t unit = 0;
            if (!ReadAt(r + 0x0C, head, 12) || !ReadAt(r + 0x18, vel, 12) || !ReadAt(r + 0x34, &travelled, 4) || !ReadAt(r + 0xEC, &unit, 4)) continue;
            float v = sqrtf(vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2]);
            if (!(v > 0.01f) || !(travelled >= 0 && travelled < 1000)) continue;
            float start[3];
            for (int k = 0; k < 3; k++) start[k] = head[k] - vel[k] / v * travelled;
            uint32_t hop = 0;
            ReadAt(r + 0x2C, &hop, 4);
            if (!g_arcSlot[i].ours && hop == 0)
            {
                /* a new chain: if it did not start at its blast (it started at the shooter), it is moved there, its
                 * head as far from the blast as it has come */
                const float* blast = NextBlast();
                float drawn[3] = {0, 0, 0};
                ReadAt(r, drawn, 12);
                if (g_arcNotes < 4)
                {
                    g_arcNotes++;
                    Log("arc %u: drawn from (%.1f %.1f %.1f), head (%.1f %.1f %.1f), %.1f m travelled, so it began at (%.1f %.1f %.1f); its blast %s%.1f m from there",
                        g_arcNotes, (double)drawn[0], (double)drawn[1], (double)drawn[2], (double)head[0], (double)head[1], (double)head[2], (double)travelled,
                        (double)start[0], (double)start[1], (double)start[2], blast ? "" : "(none recent) ", blast ? (double)Dist(blast, start) : 0.0);
                }
                if (blast && Dist(blast, start) > 3)
                {
                    for (int k = 0; k < 3; k++) { head[k] += blast[k] - start[k]; start[k] = blast[k]; }
                    hf->write(r + 0x0C, head, sizeof head);
                }
            }
            if (!g_arcSlot[i].ours) g_arcsMoved++;
            g_arcSlot[i].ours = 1;
            memcpy(g_arcSlot[i].start, start, sizeof start);
            memcpy(g_arcSlot[i].end, head, sizeof head);
            hf->write(r, start, sizeof start);
            if (unit) Place(world, unit, start, head, 1);
            Remember(start, head);
            g_arcsUntil = g_clock + 2;
        }
        else g_arcSlot[i].ours = 0;
    }
    /* the lingering visuals: ArcEnd copies a bolt into a V record (not necessarily of its own slot), whose start the
     * game takes from the shooter again while it lingers; a V record ending where one of the storm's arcs ended is
     * given that arc's start */
    if (g_clock > g_darkUntil + 5 && g_clock > g_arcsUntil) return;
    for (int i = 0; i < SLOTS; i++)
    {
        uintptr_t v = a + 0x11930 + 0x38u * i;
        uint8_t rec[0x38];
        if (!ReadAt(v, rec, sizeof rec)) continue;
        uint32_t unit, effect;
        memcpy(&unit, rec + 0x34, 4);
        memcpy(&effect, rec, 4);
        if (!unit && !effect) continue;
        const float* start = (const float*)(rec + 0x0C);
        const float* end = (const float*)(rec + 0x18);
        const Recent* m = Match(end);
        if (!m) continue;
        /* while it lingers the game puts its start back on the shooter; once it shrinks, start moves to the end */
        if (Dist(start, end) > Dist(m->start, end) + 0.5f)
        {
            if (g_vNotes < 4)
            {
                g_vNotes++;
                Log("lingering arc %u: the game drew it from (%.1f %.1f %.1f) to (%.1f %.1f %.1f); moved to start at (%.1f %.1f %.1f)", g_vNotes,
                    (double)start[0], (double)start[1], (double)start[2], (double)end[0], (double)end[1], (double)end[2], (double)m->start[0],
                    (double)m->start[1], (double)m->start[2]);
            }
            hf->write(v + 0x0C, m->start, 12);
            if (unit) Place(world, unit, m->start, end, 1);
            g_lingerMoved++;
        }
    }
}
static void ArcHook(void)
{
    if (!hf->code_matches(game + ARC_POST, "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D A8 68 FA FF FF 48"))
    { Log("arcs: ArcPost is not the reviewed code: the chained arcs are drawn from the player"); return; }
    if (hf->hook(self, game + ARC_POST, (void*)PostDetour, (void**)&g_post) || !g_post) { g_post = NULL; Log("arcs: ArcPost could not be hooked"); }
}

/* ---- where the lightning meets something: the game's raycast (exe+0x7F4590, as the kits call it; their research from
 * Helldiver Survival Rework) straight down from `drop_height` m above the beacon. The first thing under the spot takes the
 * bolt: the ground, a rock, a roof, an enemy; not leaves, nor a zone's face (level faces some 2 m over the ground that
 * stop nothing). */
typedef uint32_t (*WorldIdFn)(const void*);
typedef uint32_t (*RayFn)(uint32_t, const void*, const void*, float, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, void*, uint32_t);
static WorldIdFn g_worldId;
static RayFn g_raycast;
static uint32_t Le32p(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Le64p(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
#define FILTER_FOLIAGE 0x04A8FBF9u
#define FILTER_ZONE 0xEDC5EBE0u
#define FILTER_BODY 0x236122F0u
#define FILTER_RAGDOLL 0xD5B33D56u
/* what a physics actor is tagged as (its collision filter's name), as kitbase's ActorFilter */
static uint32_t ActorFilter(uint32_t id, uint32_t unit)
{
    uint32_t world = id >> 30, layout, stride, key_offset, data_offset, key, index, name = 0;
    uintptr_t pool = exe + 0x2369B00 + 64u * ((id >> 28 & 3) + 10 * world);
    uint8_t header[56], record[40], body[160];
    if (!ReadAt(pool, header, 56)) return 0;
    layout = Le32p(header + 28); stride = layout & 65535; key_offset = layout >> 16 & 255; data_offset = layout >> 24;
    index = id & Le32p(header + 40);
    if (index >= Le32p(header + 36) || !(id & Le32p(header + 52)) || stride < 40 || stride > 512 || key_offset + 4 > stride || data_offset + 40 > stride) return 0;
    uintptr_t entry = (uintptr_t)Le64p(header) + (uintptr_t)index * stride;
    if (!ReadAt(entry + key_offset, &key, 4) || key != id || !ReadAt(entry + data_offset, record, 40) || Le32p(record + 12) != unit || !(Le32p(record + 16) & 1)) return 0;
    uintptr_t physics = Pointer(exe + 0x27BA8A8 + 176u * world), bodies = physics ? Pointer(physics + 24) : 0;
    uint32_t body_index = Le32p(record + 20) & 0xFFFFFF;
    if (!bodies || body_index >= 262144 || !ReadAt(bodies + 160u * body_index, body, 160) || Le32p(body + 144) != id || Le32p(body + 148) != unit) return 0;
    uintptr_t filters = Pointer(exe + 0x27C5E48), names;
    uint32_t count, filter = Le32p(body + 108) & 127;
    if (!filters || !ReadAt(filters + 248, &count, 4) || count > 128 || filter >= count || !(names = Pointer(filters + 256)) || !ReadAt(names + 4u * filter, &name, 4)) return 0;
    return name;
}
static void RayInstall(void)
{
    if (exe && hf->code_matches(exe + 0x79F860, "33 c0 4c 8d 05 c7 b2 01 02 0f 1f 80 00 00 00 00 49 39 0c c0 74 0c ff c0 83 f8 04 75 f3") &&
        hf->code_matches(exe + 0x7F4590, "48 8b c4 f3 0f 11 58 20 89 48 08 55 53 56 57 41 54 41 55 41 56 41 57 48"))
    {
        g_worldId = (WorldIdFn)(exe + 0x79F860);
        g_raycast = (RayFn)(exe + 0x7F4590);
    }
    else Log("the raycast is not the reviewed code: bolts strike at the beacon's height");
}
/* the bolt's spot set down on the first thing under it (pos[2] is the beacon's height in, the strike's out) */
static unsigned g_misses;
static void Strike(float pos[3])
{
    uintptr_t world = Pointer(game + 0x346BFA0);
    if (!world || !g_raycast || !g_worldId) return;
    uint32_t id = g_worldId((const void*)world);
    if (id >= 4) return;
    float top[3] = {pos[0], pos[1], pos[2] + g_height}, down[3] = {0, 0, -1}, len = g_height * 2 + 100;
    uint8_t hits[16 * 44];
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, top, down, len, 2, 1, 0, 0x80000009u, 0, hits, 16);
    /* Bushes, smoke and props held bolts in the air (Yui), whatever their collision filter. A hit takes the bolt only
     * when it is the level itself (no unit: ground, rock, the map's own buildings) or a body; anything that is a unit
     * of its own is passed through, and each filter passed is logged once. */
    float d[16], low = -1;
    uint32_t f[16], u[16], m = 0, groundF = 0;
    for (uint32_t i = 0; i < n && i < 16; i++)
    {
        memcpy(&d[m], hits + 44u * i + 24, 4);
        if (!isfinite(d[m]) || d[m] < 0.02f || d[m] > len) continue;
        u[m] = Le32p(hits + 44u * i + 28);
        f[m] = ActorFilter(Le32p(hits + 44u * i + 32), u[m]);
        if (f[m] == FILTER_FOLIAGE || f[m] == FILTER_ZONE) continue;
        if (d[m] > low) { low = d[m]; groundF = f[m]; }
        m++;
    }
    float best = -1;
    for (uint32_t i = 0; i < m; i++)
        if ((u[i] == 0 || f[i] == FILTER_BODY || f[i] == FILTER_RAGDOLL) && (best < 0 || d[i] < best)) best = d[i];
    static uint32_t passed[12];
    for (uint32_t i = 0; i < m; i++)
    {
        if (u[i] == 0 || f[i] == FILTER_BODY || f[i] == FILTER_RAGDOLL || (best >= 0 && d[i] > best)) continue;
        int k = 0;
        while (k < 12 && passed[k] && passed[k] != f[i]) k++;
        if (k < 12 && !passed[k])
        {
            passed[k] = f[i];
            Log("a bolt passed through filter %08x (unit %u, %.1f m over the lowest hit, filter %08x)", f[i], u[i], (double)(low - d[i]), groundF);
        }
    }
    if (best < 0 && m) best = low;   /* nothing of the level under it: the lowest thing hit */
    if (best >= 0) pos[2] = top[2] - best;
    else if (g_misses++ < 3) Log("a bolt found nothing under it (%u hits): it strikes at the beacon's height", n);
}

/* ---- the voice lines: none. The row is the smoke strike's copy, with its lines (docs/research/stratagem-voice.md,
 * as Portals clears them): +0xDC on the code, +0xE0 on the throw, +0xE4 the announcer on landing, +0xE8 the throw and
 * call-in key. Checked once a second: a live reload rebuilds the row from the base. */
static void QuietRow(void)
{
    static double next;
    if (g_clock < next || !g_type || !hf->stratagem_row) return;
    next = g_clock + 1.0;
    uintptr_t row = hf->stratagem_row(g_type);
    uint32_t type = 0;
    if (!row || !ReadAt(row, &type, 4) || type != g_type) return;
    static const uint16_t fields[4] = {0xDC, 0xE0, 0xE4, 0xE8};
    for (int i = 0; i < 4; i++)
    {
        uint32_t v = 0, zero = 0;
        if (!ReadAt(row + fields[i], &v, 4) || !v) continue;
        if (hf->write(row + fields[i], &zero, 4)) Log("a voice line (+0x%X, %08x) could not be cleared", fields[i], v);
        else Log("voice line cleared: +0x%X (was %08x, the smoke strike's)", fields[i], v);
    }
}

/* ---- events --------------------------------------------------------------------------------------------------- */
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (g_inMission && g_type && e->type == g_type) Storm(e->position);
}
/* ---- the game's own explosion request (adapted from Beelzebub's Strat Pack 1.8.3, explosion_request.c, by Beelzebub,
 * reused with his permission, 2026-11-02): any explosion row at any point, with the source, owner and creditor chosen.
 * The storm's blasts go through it with no source, so their lightning starts at the blast: with the round as the
 * source, or through spawn_explosion (the local Helldiver as the source), it ran to and from the player (0.1.1-0.1.4). Every pinned instruction is checked once before the first request (read_code:
 * the code as shipped, before HellForge's own HF_ON_EXPLOSION hook); 8 of the queue's 256 places are always left free. */
#define XQ_GLOBAL 54973784u       /* game.dll: the explosion system (its queue) */
#define XQ_COUNT 32u
#define XQ_CAPACITY 256u
#define XQ_REQUEST 20712064u      /* RequestExplosion */
typedef void (*XqRequestFn)(void* queue, const float* position, uint32_t type, uint32_t source, uint32_t owner, uint64_t peer,
    uint32_t a7, const float* a8, uint8_t a9, uint32_t a10, const uint32_t* a11, const float* a12, const float* a13,
    uint8_t a14, uint32_t a15);
static const struct { uint32_t rva; const char* hex; } kXqPins[] = {
    {20712064, "40534883ec308b41204c8bda488bd93d000100000f8369020000"},   /* RequestExplosion's prologue */
    {20712079, "3d00010000"},       /* the queue holds 256 */
    {20712128, "4969fa98000000"},   /* entry stride 0x98 */
    {20712145, "f20f11440f28"},     /* entries from +0x28: position */
    {20712155, "4489440f34"},       /* +0x0C type */
    {20712207, "4889441f40"},       /* +0x18 creditor */
    {20712229, "44894c1f38"},       /* +0x10 source */
    {20712244, "894c1f3c"},         /* +0x14 owner */
    {9220491, "488b0dc623ba02"},    /* the queue global */
    {20936322, "e9593afbff"},       /* impacts queue after the explosion kick */
};
static int g_xqState;             /* 0 not checked, 1 ready, -1 off */
static const char* g_xqWhy = "not checked yet";
static XqRequestFn g_xqRequest;
static uint64_t g_myPeer;         /* this machine's player (HF_ON_PLAYER_SPAWN): the creditor of the storm's blasts */
static uint32_t g_avatar;         /* its Helldiver: their owner */
static int XqOpen(void)
{
    if (g_xqState) return g_xqState > 0;
    g_xqState = -1;
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || size != 74727424u) { g_xqWhy = "another game build"; return 0; }
    int preHook = hf->size >= offsetof(HfApi, read_code) + sizeof hf->read_code && hf->read_code != NULL;
    for (size_t i = 0; i < sizeof kXqPins / sizeof kXqPins[0]; i++)
    {
        uint8_t want[32], got[32];
        int n = 0, from = 0;
        for (const char* h = kXqPins[i].hex; h[0] && h[1]; h += 2) { unsigned v; sscanf(h, "%2x", &v); want[n++] = (uint8_t)v; }
        if ((preHook ? hf->read_code(base + kXqPins[i].rva, got, n) : hf->read(base + kXqPins[i].rva, got, n)) != 0)
        { g_xqWhy = "the game's explosion request could not be read"; return 0; }
        if (!preHook && i == 0 && (got[0] == 0xE9 || (got[0] == 0xFF && got[1] == 0x25))) from = 15;
        if (memcmp(got + from, want + from, n - from)) { static char t[64]; snprintf(t, sizeof t, "the explosion request changed (+%X)", kXqPins[i].rva); g_xqWhy = t; return 0; }
    }
    g_xqRequest = (XqRequestFn)(base + XQ_REQUEST);
    g_xqState = 1;
    g_xqWhy = "ready";
    return 1;
}
/* 1 queued, 0 not (not open, or the queue nearly full); on the game thread only */
static int XqRequest(uint32_t type, const float at[3], uint32_t source, uint32_t owner, uint64_t peer)
{
    uint64_t queue = 0;
    uint32_t n = 0;
    if (!XqOpen() || !game || hf->read(game + XQ_GLOBAL, &queue, 8) || queue < 0x10000 || hf->read(queue + XQ_COUNT, &n, 4) ||
        n >= XQ_CAPACITY - 8)
        return 0;
    g_xqRequest((void*)queue, at, type, source, owner, peer, 0, NULL, 1, 0, NULL, NULL, NULL, 0, 0);
    return 1;
}
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    static struct { float pos[3]; double at; } seen[16];
    static int next;
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    int size = !e->type ? -1 : e->type == g_size[BIG].explosion ? BIG : e->type == g_size[SMALL].explosion ? SMALL : -1;
    if (size < 0) return;
    Blast(e->position);
    /* one bolt and thunder for a blast: the EMS blasts go off twice at the same spot, half a second apart (0.1.3's log) */
    for (int i = 0; i < 16; i++) if (g_clock - seen[i].at < 1.2 && Dist(seen[i].pos, e->position) < 1.5f) return;
    memcpy(seen[next].pos, e->position, 12);
    seen[next].at = g_clock;
    next = (next + 1) % 16;
    LONG n = g_nflashes;
    if (n >= (LONG)(sizeof g_flashes / sizeof g_flashes[0])) return;
    g_flashes[n].size = size;
    memcpy(g_flashes[n].pos, e->position, sizeof g_flashes[n].pos);
    g_nflashes = n + 1;
}
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (p->entity) g_avatar = p->entity;
    if (p->peer) g_myPeer = p->peer;
}
static void OnMission(HfMod* mod, const HfEventInfo* info, void* user)
{
    int start = info->kind == HF_ON_MISSION_START;
    if (!start && g_storms) Log("mission end: %u storms, %u bolts dropped, %u drawn, %u thunders (%u cut an older one short), %u arcs and %u lingering arcs drawn from their blast",
        g_storms, g_dropped, g_drawn, g_thunders, g_thunderCut, g_arcsMoved, g_lingerMoved);
    g_inMission = start;
    g_nbolts = 0;
    g_nflashes = 0;
    Undraw(1);   /* the mission's world and its units are gone */
    g_darkFrom = g_darkUntil = g_flashUntil = 0;
    g_dark = 0;
    g_sunOff = NULL;
    g_storms = g_dropped = g_drawn = g_thunders = g_thunderCut = g_arcsMoved = g_lingerMoved = 0;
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
    g_pkgReady = resident[0] && resident[1] && resident[2];
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_clock += dt;
    QuietRow();
    Voices();
    SkyFrame();
    if (!g_inMission) return;
    Packages();
    LONG n = g_nflashes;
    for (LONG i = 0; i < n; i++) Draw(&g_flashes[i]);
    g_nflashes = 0;
    Undraw(0);
    /* the bolts due: where the lightning meets something under its spot, a blast with no source; the host's alone
     * (a joiner's storm only draws the host's blasts) */
    HfSession session = {0};
    if (hf->session) hf->session(self, &session);
    for (int i = 0; i < g_nbolts; )
    {
        Bolt* b = &g_bolts[i];
        if (b->at > g_clock) { i++; continue; }
        if (session.role == HF_SESSION_JOINER) { *b = g_bolts[--g_nbolts]; continue; }
        if (!g_pkgReady && ++b->tries < 120) { b->at = g_clock + 0.1; i++; continue; }   /* the blasts' packages load */
        if (!b->struck) { Strike(b->pos); b->struck = 1; }
        int r = XqRequest(g_size[b->size].explosion, b->pos, 0, g_avatar, g_myPeer) ? HF_ACT_REQUESTED : 0;
        if (!r)
        {
            static int told;
            if (!told++) Log("the game's explosion request is unavailable (%s): spawn_explosion instead (its lightning runs to the player)", g_xqWhy);
            r = hf->spawn_explosion(self, g_size[b->size].explosion, b->pos);
        }
        if (r == HF_ACT_WAITING && ++b->tries < 120) { b->at = g_clock + 0.1; i++; continue; }   /* its packages load */
        if (r && r != HF_ACT_WAITING) g_dropped++;
        else if (g_blastFails++ < 3) Log("a bolt's blast was refused (%s)", hf->last_log ? hf->last_log(self) : "");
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
    row->spawn_effect = 0;     /* unseen: no trail, gone at once (as Portals' call-in round) */
    row->flight_effect = 0;
    row->lifetime = 0.01f;
    row->lifetime_variance = 0;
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
    SkyHook();
    RayInstall();
    ArcHook();
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    if (!api || api->version < 17 || api->size <= offsetof(HfApi, arc_row) || !api->add_arc) return 1;
    hf = api;
    self = mod;
    LoadSettings();
    srand(GetTickCount());
    ThunderInit();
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
         hf->subscribe(self, HF_ON_MISSION_START, OnMission, NULL, 0) & hf->subscribe(self, HF_ON_MISSION_END, OnMission, NULL, 0) &
         hf->subscribe(self, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0);
    if (!ok || !hf->on_game_thread(self, Tick, NULL)) { Log("events or the game thread unavailable"); return 1; }
    g_inMission = hf->game_state(self) == HF_STATE_MISSION;
    Log("Thunderstorm " VERSION ": stratagem %u, code %s; %d main (%d damage) and %d secondary (%d) bolts over %.0f s, %.0f m radius",
        g_type, g_code, g_big, g_bigDamage, g_small, g_smallDamage, (double)g_duration, (double)g_radius);
    return 0;
}
