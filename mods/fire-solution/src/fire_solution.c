/* Fire Solution (yui.fire-solution): work out your own firing solution. Host or solo, build 25480438 only.
 *
 * When a stratagem's beacon activates, the game's ActivateStratagemBeacon (game.dll+0x6ABDB0) is held back and a fire
 * sheet opens with this mission's values (gravity, release altitude, air density, wind, planet spin, latitude; what is
 * shown depends on the difficulty: see "the mission's fire sheet"). You type where to aim, as metres east and north of
 * your beacon, and the strike lands exactly there plus the drift: aim against the drift and it hits the beacon; get the
 * maths wrong and it lands where your numbers put it. Enter fires; Esc fires uncorrected; after 25 s what was typed.
 *
 * How a strike is sent (docs/research/fire-solution.md, Fire Solution Probe 0.1.1-0.1.6): orbitals and eagles take their
 * target from ActivateStratagemBeacon's position argument; pods (resupply, sentries, weapons) follow the thrown ball
 * (entity 16f397ca5f51f271), so its scene-graph position is held at the landing point for 1.5 s as well.
 *
 * Holding the call back: the call is made later from the game thread with the same arguments and the new position.
 * It is only held when none of its pointer arguments lie on the calling thread's stack (they would be gone by then)
 * and once a return value has been seen this session (the held call returns that one, which is the same every call:
 * Fire Solution Probe logs); otherwise it goes through at once, with the drift and no correction.
 *
 * Mission stratagems (extraction, reinforcements, SOS, Hellbombs, flags, drills, uploads, SEAF, cargo) are left alone.
 * Credit: the entity, unit and scene-graph lookups are HD2Runtime's research (SkyeShade). */
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"

#define BUILD "25480438"
#define VERSION "0.4.0"
static const HfApi* hf;
static HfMod* self;
static uintptr_t game, exe;
static int g_ready;
static double g_now;
static unsigned g_lines;
#define LOG_CAP 2000
#define Log(...) do { if (g_lines++ < LOG_CAP) hf->log(self, __VA_ARGS__); else if (g_lines == LOG_CAP + 1) hf->log(self, "log cap reached: quiet from here"); } while (0)

#define C_EDGE HF_RGBA(255, 230, 0, 255)
#define C_TEXT HF_RGBA(235, 235, 235, 255)
#define C_DIM HF_RGBA(150, 150, 150, 255)
#define C_RED HF_RGBA(255, 90, 70, 255)
static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x7FFFFFFF0000) && n <= UINT64_C(0x7FFFFFFF0000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && AddressOk(v, 1) ? v : 0; }
static int Lookup(uintptr_t at, uint32_t key, uint32_t limit, uint32_t* index)
{
    uint8_t h[20], row[8];
    if (!ReadAt(at, h, sizeof h)) return 0;
    uintptr_t entries = (uintptr_t)Quad(h);
    uint32_t n = Word(h + 8), empty = Word(h + 12), mult = Word(h + 16);
    if (!AddressOk(entries, 8) || !n || n > limit || (n & (n - 1)) || key == empty) return 0;
    for (unsigned i = 0; i < n && i < 128; i++)
    {
        if (!ReadAt(entries + 8u * ((key * mult + i) & (n - 1)), row, 8)) return 0;
        if (Word(row) == key) { *index = Word(row + 4); return *index != UINT32_MAX; }
        if (Word(row) == empty) return 0;
    }
    return 0;
}
/* An entity's 24-byte record: at the game's own offsets, or through the game's lookup where HellForge moved them */
static uint8_t* (*g_recordFn)(uint32_t entity);
static unsigned g_recordAsks;
static int g_recordSeen;
static int EntityRecord(uint32_t entity, uint8_t out[24])
{
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    if (!g_recordFn)
    {
        uintptr_t root = Pointer(game + 0x346BF98);
        uint32_t index;
        if (root && Lookup(root + 0xF1AEB0, entity, 1048576, &index) && index < 262144 &&
            ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity) { g_recordSeen = 1; return 1; }
        if (g_recordSeen) return 0;
        if (g_recordAsks < 6 && hf->size >= offsetof(HfApi, function) + sizeof hf->function)
        {
            g_recordAsks++;
            g_recordFn = (uint8_t* (*)(uint32_t))hf->function(self, "EntityDescriptor");
        }
        if (!g_recordFn) return 0;
    }
    uint8_t* d = g_recordFn(entity);
    return d && ReadAt((uintptr_t)d, out, 24) && Word(out + 8) == entity;
}
static uintptr_t NodeOf(uint32_t entity)
{
    uint8_t d[24];
    uint32_t unit = EntityRecord(entity, d) ? Word(d + 12) : 0;
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects, object, nodes;
    uint32_t count, id, slot = unit & 0x3FFFFF;
    if (!unit || !registry || !ReadAt(registry + 0x98, &count, 4) || slot >= count || !(objects = Pointer(registry + 0x88)) ||
        !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 8, &id, 4) || id != unit || !ReadAt(object + 0x70, &count, 4) || !count ||
        count > 4096 || !(nodes = Pointer(object + 0x88)))
        return 0;
    return nodes;
}
static int Position(uint32_t entity, float out[3])
{
    uintptr_t nodes = NodeOf(entity);
    if (!nodes || !ReadAt(nodes + 48, out, 12)) return 0;
    for (int i = 0; i < 3; i++) if (!isfinite(out[i]) || fabsf(out[i]) > 100000) return 0;
    return 1;
}
static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static float Flat(const float a[3], const float b[3]) { float dx = a[0] - b[0], dy = a[1] - b[1]; return sqrtf(dx * dx + dy * dy); }
/* compass bearings: 0 north (+y), clockwise; the world's x is east */
static float Bearing(float east, float north) { float d = atan2f(east, north) * 57.29578f; return d < 0 ? d + 360 : d; }

/* ---- events -------------------------------------------------------------------------------------------------------- */
#define BALL UINT64_C(0x16F397CA5F51F271)
static atomic_uint g_avatar;
static atomic_uint g_balls[16];
static atomic_uint g_nballs;
#define LIDAR_STATION_ENTITY UINT64_C(0x6409A568CEB88B23)   /* the radar station objective (gen_radar_station) */
static atomic_uint g_stations[8];
static atomic_uint g_nstations;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* e = (const HfSpawnEvent*)info;
    if (e->resource == BALL) atomic_store(&g_balls[atomic_fetch_add(&g_nballs, 1) % 16], e->entity);
    if (e->resource == LIDAR_STATION_ENTITY) atomic_store(&g_stations[atomic_fetch_add(&g_nstations, 1) % 8], e->entity);
}
static void OnLand(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (p->local && p->entity) atomic_store(&g_avatar, p->entity);
}
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar) atomic_store(&g_avatar, w->avatar);
}

/* ---- the mission's fire sheet ------------------------------------------------------------------------------------- */
/* 0.2.0 (Yui 2026-12-07): by difficulty. 1-4 the sheet predicts the impact (direction and range): aim the other way.
 * 5-8 the raw values, and the wind shifts during the mission (speed and direction). 9 hides two values (the wind's
 * speed and direction), 10 hides four, chosen at random; measuring equipment to reveal them comes later. Seven values:
 * gravity, release altitude, air density, wind speed, wind direction, planet spin, latitude. The maths, on the sheet:
 *   fall time   t = sqrt(2 x altitude / gravity) x (1 + density / 10)
 *   wind drift  = wind speed x t, the way the wind blows (from its bearing + 180)
 *   spin drift  = spin x gravity x t^3 x cos(latitude) / 3, toward the east
 * Every value is rounded as shown and the drift worked out from the rounded values, so the paper answer is exact. */
enum { V_G, V_ALT, V_RHO, V_WSPD, V_WDIR, V_SPIN, V_LAT, V_N };
static const char* const kValueName[V_N] = {"Gravity", "Release altitude", "Air density", "Wind speed", "Wind from", "Planet spin", "Latitude"};
typedef struct { int level; float v[V_N]; uint32_t hidden; float windBase, windFromBase; } Sheet;
static Sheet g_sheet;
static int g_windReset;
static uint32_t g_seed = 12345;
static float Rand(float lo, float hi) { g_seed = g_seed * 1664525u + 1013904223u; return lo + (hi - lo) * ((g_seed >> 8) / 16777216.0f); }
static float R(float v, float step) { return roundf(v / step) * step; }
static float FallTime(const Sheet* s) { return sqrtf(2 * s->v[V_ALT] / s->v[V_G]) * (1 + s->v[V_RHO] / 10); }
static void Drift(const Sheet* s, float* e, float* n, float* t)
{
    float ft = FallTime(s), b = s->v[V_WDIR] / 57.29578f, lat = s->v[V_LAT] / 57.29578f;
    *e = -s->v[V_WSPD] * sinf(b) * ft + s->v[V_SPIN] * s->v[V_G] * ft * ft * ft * cosf(lat) / 3;
    *n = -s->v[V_WSPD] * cosf(b) * ft;
    if (t) *t = ft;
}
static int LevelNow(void)
{
    uintptr_t g = Pointer(game + 0x3326340), lg = g ? Pointer(g + 0xAE288) : 0;   /* the level generator; +0xF9 the level */
    uint8_t lv = 0;
    if (lg) ReadAt(lg + 0xF9, &lv, 1);
    return lv >= 1 && lv <= 10 ? lv : lv > 10 ? 10 : 0;
}
static void SheetLog(const char* why)
{
    const Sheet* s = &g_sheet;
    float e, n, t;
    Drift(s, &e, &n, &t);
    Log("fire sheet (%s): difficulty %d, gravity %.1f, altitude %.0f, density %.1f, wind %.1f m/s from %.0f, spin %.4f, latitude %.0f, hidden %02x:"
        " falls %.2f s, drift %.1f m east, %.1f m north", why, s->level, (double)s->v[V_G], (double)s->v[V_ALT], (double)s->v[V_RHO],
        (double)s->v[V_WSPD], (double)s->v[V_WDIR], (double)s->v[V_SPIN], (double)s->v[V_LAT], s->hidden, (double)t, (double)e, (double)n);
}
static void SheetNew(int level)
{
    g_seed ^= (uint32_t)GetTickCount();
    Sheet s;
    memset(&s, 0, sizeof s);
    s.level = level;
    s.v[V_G] = R(Rand(4, 14), 0.1f);
    s.v[V_ALT] = R(Rand(150, 400), 10);
    s.v[V_RHO] = R(Rand(0.3f, 2.0f), 0.1f);
    s.v[V_LAT] = R(Rand(-70, 70), 1);
    float t = FallTime(&s);
    float spinMax = 30 * 3 / (s.v[V_G] * t * t * t * cosf(s.v[V_LAT] / 57.29578f));   /* the spin drift within 30 m */
    s.v[V_SPIN] = R(Rand(0.0005f, spinMax < 0.012f ? spinMax : 0.012f), 0.0001f);
    float windMax = 60 / t;                                                              /* the wind drift within 60 m */
    s.windBase = R(Rand(0.5f, windMax < 8 ? windMax : 8), 0.1f);
    s.windFromBase = R(Rand(0, 359), 1);
    s.v[V_WSPD] = s.windBase;
    s.v[V_WDIR] = s.windFromBase;
    if (level == 9) s.hidden = (1u << V_WSPD) | (1u << V_WDIR);
    else if (level >= 10)
        while (__builtin_popcount(s.hidden) < 4) s.hidden |= 1u << ((g_seed = g_seed * 1664525u + 1013904223u) >> 8) % V_N;
    g_sheet = s;
    g_windReset = 1;
    SheetLog("new mission");
}
/* 5 and up: the wind wanders, a new target every 45-90 s (speed x0.6-1.4, direction within 35 degrees of the mission's) */
static void WindTick(float dt)
{
    static float targetSpd, targetDir, next;
    Sheet* s = &g_sheet;
    if (s->level < 5 || dt <= 0) return;
    next -= dt;
    if (next <= 0 || targetSpd <= 0)
    {
        /* 0.2.5 (Yui: the wind felt rerolled every throw; real wind does not change that fast): a new aim every 3-6 min,
         * within 20% of the mission's speed and 15 degrees of its direction, eased in over about 2 min */
        next = Rand(180, 360);
        float t = FallTime(s), windMax = 60 / t;
        targetSpd = s->windBase * Rand(0.8f, 1.2f);
        if (targetSpd > windMax) targetSpd = windMax;
        targetDir = s->windFromBase + Rand(-15, 15);
        Log("wind drifting toward %.1f m/s from %.0f over the next minutes", (double)targetSpd, (double)(targetDir < 0 ? targetDir + 360 : targetDir >= 360 ? targetDir - 360 : targetDir));
    }
    static float spd, dir;
    if (g_windReset) { g_windReset = 0; spd = s->v[V_WSPD]; dir = s->v[V_WDIR]; targetSpd = 0; }
    float k = dt * 0.02f;   /* 0.2.5: was 0.05 (most of a change in under a minute) */
    spd += (targetSpd - spd) * k;
    float dd = targetDir - dir;
    dir += dd * k;
    float shown = dir;
    while (shown < 0) shown += 360;
    while (shown >= 360) shown -= 360;
    s->v[V_WSPD] = R(spd, 0.1f);
    s->v[V_WDIR] = R(shown, 1);
    if (s->v[V_WDIR] >= 360) s->v[V_WDIR] = 0;
}

/* ---- holding the call back ---------------------------------------------------------------------------------------- */
typedef uint64_t (*ActivateFn)(void*, int32_t, uint32_t, const float*, void*, uint32_t, uint64_t, uint64_t, uint64_t, uint64_t);
static ActivateFn g_orig;
static uint64_t g_lastReturn;
static int g_haveReturn;
/* Mission stratagems pass through untouched. 0.3.1 (Yui: the Hellbomb never got a sheet; make objectives an option in
 * the settings ini): with mission_objectives = 1 in %LOCALAPPDATA%\HellForgeMods\fire-solution.ini the objective ones
 * (hellbombs, drills, the seismic probe and thumper, cargo, SEAF gun and squad, flags, uploads, the nuke) get a sheet
 * too. Extraction, reinforcements and the SOS beacon never do. */
static int g_objectives;
static int Mission(uint32_t t)
{
    static const uint32_t never[] = {7, 40, 93, 98, 111, 124, 145, 148};   /* extraction, reinforcement, SOS */
    static const uint32_t objective[] = {11, 19, 28, 31, 36, 42, 64, 70, 71, 85, 94, 116, 120, 128, 129, 132, 138};
    for (size_t i = 0; i < sizeof never / sizeof never[0]; i++) if (never[i] == t) return 1;
    for (size_t i = 0; i < sizeof objective / sizeof objective[0]; i++) if (objective[i] == t) return !g_objectives;
    return 0;
}
static void Settings(void)
{
    char dir[MAX_PATH], path[MAX_PATH];
    if (!ExpandEnvironmentStringsA("%LOCALAPPDATA%\\HellForgeMods", dir, sizeof dir)) return;
    CreateDirectoryA(dir, NULL);
    snprintf(path, sizeof path, "%s\\fire-solution.ini", dir);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
    {
        FILE* f = fopen(path, "w");
        if (f)
        {
            fputs("; Fire Solution settings (read when the game starts)\n"
                  "[fire-solution]\n"
                  "; 1: mission objective stratagems (Hellbombs, drills, probes, cargo, SEAF, flags, the nuke) need a fire solution too.\n"
                  "; Extraction, reinforcements and the SOS beacon never do. 0: they land where thrown (the default).\n"
                  "mission_objectives=0\n", f);
            fclose(f);
        }
    }
    g_objectives = GetPrivateProfileIntA("fire-solution", "mission_objectives", 0, path) != 0;
    Log("settings (%s): mission objectives %s", path, g_objectives ? "need a fire solution too" : "land where thrown");
}
typedef struct
{
    void* manager; int32_t element; uint32_t thrower; void* record; uint32_t type; uint64_t s[4];
    float beacon[3], me[3];
    uint32_t ball;
    double at;
    Sheet sheet;            /* the sheet when the beacon landed: the drift is worked out from it */
    uintptr_t elem;         /* 0.2.1: the beacon's element in the manager, its countdown frozen while the sheet is open */
    float countdown, threshold;
    float hintE, hintN;     /* 0.2.4: difficulty 1-4's given coordinates: the solution plus a random point within 20 m */
    int exact;              /* 0.2.7: the DUM helmet (Hat Probe) was worn: the exact solution is given */
    int late;               /* 0.2.5: already fired (the session's first throw); the answer moves its target in the element */
    int num;                /* 0.2.5: the throw's number this mission, shown on its sheet */
} Held;
static int g_throws;
static Held g_held;
/* 0.2.2 (Yui: a fast typist calls several stratagems at once and the later ones were fired uncorrected): a queue. Each
 * waits frozen, its sheet opening after the one before is answered, with its own 25 s from then. */
#define QMAX 8
static Held g_wait[QMAX];
static volatile int g_nwait;
static volatile int g_pending;          /* 1 waiting for an answer, 2 answered (the game thread fires it) */
static volatile float g_aimE, g_aimN;   /* the answer */
static volatile int g_answerHow;        /* 0 Enter, 1 Esc / closed, 2 out of time */
#define ANSWER_SECONDS 25.0
static int g_screen = -1;

typedef struct { uint32_t ball; float to[3]; double until; } BallHold;
static BallHold g_ballHold;
static struct { int have; float miss, aimE, aimN, solE, solN; uint32_t type; } g_last;

static uint32_t BallNear(const float p[3])
{
    uint32_t best = 0;
    float bd = 3;
    for (unsigned k = 0; k < 16; k++)
    {
        uint32_t b = atomic_load(&g_balls[k]);
        float q[3];
        if (b && Position(b, q) && Flat(q, p) < bd && fabsf(q[2] - p[2]) < 3) { bd = Flat(q, p); best = b; }
    }
    return best;
}
static int OnStack(uint64_t v, uintptr_t sp)
{
    return v >= sp - 0x10000 && v < sp + 0x100000;      /* this thread's stack, near where the call is */
}
#define AIM_MAX 300.0f   /* 0.1.1: Yui's tries of 1111 and 21312 m sent orbitals a kilometre and 21 km off */
static int GroundZ(float x, float y, float ref, float* z);
static uint64_t Fire(const Held* h, float aimE, float aimN, const char* how)
{
    if (!isfinite(aimE)) aimE = 0;
    if (!isfinite(aimN)) aimN = 0;
    if (aimE > AIM_MAX) aimE = AIM_MAX;
    if (aimE < -AIM_MAX) aimE = -AIM_MAX;
    if (aimN > AIM_MAX) aimN = AIM_MAX;
    if (aimN < -AIM_MAX) aimN = -AIM_MAX;
    float dE, dN;
    Drift(&h->sheet, &dE, &dN, NULL);
    float to[3] = {h->beacon[0] + aimE + dE, h->beacon[1] + aimN + dN, h->beacon[2]};
    /* 0.4.0 (Yui: moved drops floated or sat in rocks: they kept the beacon's height): the surface under the landing point */
    float gz;
    if ((aimE + dE) * (aimE + dE) + (aimN + dN) * (aimN + dN) > 1 && GroundZ(to[0], to[1], to[2], &gz)) to[2] = gz;
    uint64_t r = g_orig(h->manager, h->element, h->thrower, to, h->record, h->type, h->s[0], h->s[1], h->s[2], h->s[3]);
    if (g_haveReturn == 2)
    {
        Log("the guessed return value %s: guessed %llx, the game returned %llx", r == g_lastReturn ? "MATCHES" : "DOES NOT MATCH",
            (unsigned long long)g_lastReturn, (unsigned long long)r);
        g_lastReturn = r; g_haveReturn = 1;
    }
    float miss = Flat(to, h->beacon);
    Log("fired type %u (%s): aim %+.1f E %+.1f N -> lands %.1f %.1f, %.1f m from the beacon (-> %llx)", h->type, how, (double)aimE, (double)aimN,
        (double)to[0], (double)to[1], (double)miss, (unsigned long long)r);
    if (h->ball) { g_ballHold.ball = h->ball; memcpy(g_ballHold.to, to, 12); g_ballHold.until = g_now + 1.5; }
    g_last.have = 1; g_last.miss = miss; g_last.aimE = aimE; g_last.aimN = aimN; g_last.type = h->type; g_last.solE = -dE; g_last.solN = -dN;
    return r;
}
/* ---- 0.2.7: the DUM helmet (Hat Probe 0.2.0's kit 824AEB61, a B-01 copy): worn, fire control gives the exact solution.
 * The helmet kit this machine's player wears, read as Super Earth Optical Arms reads it (seoa_game.c LocalApplied): the
 * local peer's entity, its record in the customization manager's map, the applied block's helmet kit (+4). */
#define DUM_KIT 0x824AEB61u
static uint32_t WornHelmet(void)
{
    uintptr_t m = (uintptr_t)hf_global_CustomizationManager(self), players = (uintptr_t)hf_global_PlayerManager(self),
              user = (uintptr_t)hf_global_LocalUser(self);
    uint64_t peer = 0, slots = 0, desc = 0;
    uint32_t count = 0, entity = 0, cap = 0, empty = 0, mult = 0, records = 0, at = UINT32_MAX, carried = 0, helmet = 0;
    if (!m || !players || !user || !ReadAt(user + 0xB398u, &peer, 8) || !ReadAt(players + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t s = 0; s < count && !entity; s++)
    {
        uint64_t p = 0, d = 0;
        if (ReadAt(players + 0x2C8u + s * 0x38u, &p, 8) && p == peer && ReadAt(players + 0xE8u + s * 8u, &d, 8) && d) ReadAt((uintptr_t)d + 8, &entity, 4);
    }
    if (!entity || !ReadAt(m + 0x930u, &slots, 8) || !ReadAt(m + 0x938u, &cap, 4) || !ReadAt(m + 0x93Cu, &empty, 4) || !ReadAt(m + 0x940u, &mult, 4) ||
        !slots || !cap || cap > 64 || cap % 2 || !ReadAt(m + 0x8E8u, &records, 4)) return 0;
    for (uint32_t probe = 0, start = entity * mult; probe < cap; probe++)
    {
        uint32_t e[2];
        if (!ReadAt((uintptr_t)slots + ((start + probe) % cap) * 8u, e, 8)) return 0;
        if (e[0] == entity) { at = e[1]; break; }
        if (e[0] == empty) break;
    }
    if (at >= records || at >= 4 || !ReadAt(m + 0x948u + at * 8u, &desc, 8) || !desc || !ReadAt((uintptr_t)desc + 8, &carried, 4) || carried != entity) return 0;
    return ReadAt(m + 0x96Cu + at * 0x44u + 4u, &helmet, 4) ? helmet : 0;
}

/* 0.2.5 (Yui: the first stratagem never asked): the session's first throw has to go through at once (its return value is
 * not known yet), so it is fired with the drift, its countdown frozen just past activation, and the answer rewrites the
 * target in its beacon element (+0x10) and moves the pod's ball. Whether the strike reads the element again is what this
 * tests: the log says where it was sent, Yui says where it landed. 0.2.6: it does not work (the element holds the beacon,
 * not the target, and a pod is on its way once activated); now only a fallback when the return cannot be guessed. */
static void LateFix(const Held* h, float aimE, float aimN, const char* how)
{
    if (!isfinite(aimE)) aimE = 0;
    if (!isfinite(aimN)) aimN = 0;
    aimE = aimE > AIM_MAX ? AIM_MAX : aimE < -AIM_MAX ? -AIM_MAX : aimE;
    aimN = aimN > AIM_MAX ? AIM_MAX : aimN < -AIM_MAX ? -AIM_MAX : aimN;
    float dE, dN;
    Drift(&h->sheet, &dE, &dN, NULL);
    float to[3] = {h->beacon[0] + aimE + dE, h->beacon[1] + aimN + dN, h->beacon[2]}, was[3] = {0, 0, 0};
    uint32_t et = 0;
    int ok = h->elem && ReadAt(h->elem + 0x0C, &et, 4) && et == h->type && ReadAt(h->elem + 0x10, was, 12);
    if (ok) hf->write(h->elem + 0x10, to, 12);
    if (h->ball) { g_ballHold.ball = h->ball; memcpy(g_ballHold.to, to, 12); g_ballHold.until = g_now + 1.5; }
    float miss = Flat(to, h->beacon);
    Log("LATE fix type %u (%s): aim %+.1f E %+.1f N -> target %.1f %.1f, %.1f m from the beacon; element %s (it held %.1f %.1f %.1f)%s",
        h->type, how, (double)aimE, (double)aimN, (double)to[0], (double)to[1], (double)miss, ok ? "rewritten" : "gone: not moved",
        (double)was[0], (double)was[1], (double)was[2], h->ball ? "; the pod's ball moved" : "");
    g_last.have = 1; g_last.miss = miss; g_last.aimE = aimE; g_last.aimN = aimN; g_last.type = h->type; g_last.solE = -dE; g_last.solN = -dN;
}
/* ---- 0.3.0: the LIDAR (Yui: on difficulty 9 and 10 a LIDAR reading reveals the hidden values but one, left to solve
 * for; a Mobile LIDAR a Helldiver can bring by stratagem). The Mobile LIDAR is an Orbital Smoke Strike's call-in that loads
 * the SEAF radar wagon's stamp package; 4 s after its beacon activates the radar wagon unit is spawned there, and (0.4.0)
 * the radar station's own console unit (generic_objective_terminal_01, always loaded; the LIDAR Probe found it in the
 * station's stamp) beside it. It needs no fire solution: it lands where it is thrown.
 * 0.4.0 (Yui: a screen with a puzzle at the LIDAR instead of standing by it; the game's own console does not work outside
 * its objective): at a Mobile LIDAR's console or the map's radar station, F6 opens the LIDAR console, a dish alignment:
 * the arrow keys turn the scanner (azimuth, elevation) until the return signal peaks; hold it over 90 % for 3 s (the echo
 * wanders) and the scan reveals ONE hidden value. Scan again for the next; the last one always stays to be solved for.
 * The ground: the game's raycast (exe+0x7F4590, the kits' proven call) puts the units, and a moved drop, on the surface. */
#define UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
#define WAGON_UNIT UINT64_C(0xA2FE5FC1E19F8F1E)
#define TERMINAL_UNIT UINT64_C(0x3468F975CF61A436)
static HfFn_WorldSpawnUnit e_spawn;
static HfFn_MainWorld e_world;
static HfFn_CanGetResource e_can;
static uint32_t g_lidarType;

/* ---- the ground (kitbase kb_world.h / kb_core.h, word for word where it counts) ---- */
typedef uint32_t (*WorldIdFn)(const void*);
typedef uint32_t (*RayFn)(uint32_t, const void*, const void*, float, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, void*, uint32_t);
static WorldIdFn g_worldId;
static RayFn g_raycast;
#define FILTER_FOLIAGE 0x04A8FBF9u
#define FILTER_BODY 0x236122F0u
#define FILTER_RAGDOLL 0xD5B33D56u
#define FILTER_ZONE 0xEDC5EBE0u
static uint32_t ActorFilter(uint32_t id, uint32_t unit)
{
    uint32_t world = id >> 30, layout, stride, key_offset, data_offset, key, index, name = 0;
    uintptr_t pool = exe + 0x2369B00 + 64u * ((id >> 28 & 3) + 10 * world);
    uint8_t header[56], record[40], body[160];
    if (!ReadAt(pool, header, 56)) return 0;
    layout = Word(header + 28); stride = layout & 65535; key_offset = layout >> 16 & 255; data_offset = layout >> 24;
    index = id & Word(header + 40);
    if (index >= Word(header + 36) || !(id & Word(header + 52)) || stride < 40 || stride > 512 || key_offset + 4 > stride || data_offset + 40 > stride) return 0;
    uintptr_t entry = (uintptr_t)Quad(header) + (uintptr_t)index * stride;
    if (!ReadAt(entry + key_offset, &key, 4) || key != id || !ReadAt(entry + data_offset, record, 40) || Word(record + 12) != unit || !(Word(record + 16) & 1)) return 0;
    uintptr_t physics = Pointer(exe + 0x27BA8A8 + 176u * world), bodies = physics ? Pointer(physics + 24) : 0;
    uint32_t body_index = Word(record + 20) & 0xFFFFFF;
    if (!bodies || body_index >= 262144 || !ReadAt(bodies + 160u * body_index, body, 160) || Word(body + 144) != id || Word(body + 148) != unit) return 0;
    uintptr_t filters = Pointer(exe + 0x27C5E48), names;
    uint32_t count, filter = Word(body + 108) & 127;
    if (!filters || !ReadAt(filters + 248, &count, 4) || count > 128 || filter >= count || !(names = Pointer(filters + 256)) || !ReadAt(names + 4u * filter, &name, 4)) return 0;
    return name;
}
static int QueryIdle(void)
{
    uintptr_t scheduler = Pointer(game + 0x347D7E0);
    uint32_t count, jobs[72];
    if (!scheduler || !ReadAt(scheduler, &count, 4) || count || !ReadAt(scheduler + 0x40008, jobs, sizeof jobs)) return 0;
    for (unsigned i = 0; i < 24; i++) if (jobs[3 * i + 2] != 1) return 0;
    return 1;
}
/* The top surface under (x, y) between ref + 40 m and ref - 60 m: the highest hit that is not foliage, a body or a zone
 * face (so a moved drop sits on a rock, not inside it). 0: no raycast, not idle, or nothing under it. Game thread only. */
static int GroundZ(float x, float y, float ref, float* z)
{
    if (!g_raycast || !g_worldId || !QueryIdle()) return 0;
    uintptr_t world = Pointer(game + 0x346BFA0);
    uint32_t id = world ? g_worldId((const void*)world) : 4;
    if (id >= 4) return 0;
    float top[3] = {x, y, ref + 40}, down[3] = {0, 0, -1}, len = 100;
    uint8_t hits[16 * 44];
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, top, down, len, 2, 1, 0, 0x80000009u, 0, hits, 16);
    if (n > 16) n = 16;
    int found = 0;
    float best = -1e9f;
    for (uint32_t i = 0; i < n; i++)
    {
        float d;
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t hu = Word(hits + 44u * i + 28);
        if (!isfinite(d) || d < 0.02f || d > len) continue;
        uint32_t f = ActorFilter(Word(hits + 44u * i + 32), hu);
        if (f == FILTER_ZONE || f == FILTER_FOLIAGE || f == FILTER_BODY || f == FILTER_RAGDOLL) continue;
        if (top[2] - d > best) { best = top[2] - d; found = 1; }
    }
    if (found) *z = best;
    return found;
}

#define NLID 8
static struct { float pos[3]; double at; int state; float term[3]; } g_lid[NLID];
static int g_nlid;
static int g_lidarRead;   /* at least one scan this mission */
static int g_scans;

/* one scan: one hidden value revealed (the last one stays) */
static int LidarScan(const char* from)
{
    uint32_t h = g_sheet.hidden;
    int n = __builtin_popcount(h);
    if (n <= 1) { Log("LIDAR scan (%s): %s", from, n ? "only the value to solve for is left" : "nothing is hidden"); return 0; }
    int pick = (int)Rand(0, (float)n - 0.001f), k = 0;
    for (int i = 0; i < V_N; i++)
        if (h & (1u << i)) { if (k == pick) { g_sheet.hidden &= ~(1u << i); Log("LIDAR scan (%s): %s revealed (hidden now %02x)", from, kValueName[i], g_sheet.hidden); break; } k++; }
    g_lidarRead = 1;
    g_scans++;
    return 1;
}
static void* SpawnUnitAt(uint64_t unit, const float at[3], float yaw)
{
    if (!e_spawn || !e_world) return NULL;
    void* world = e_world();
    float c = cosf(yaw), sn = sinf(yaw);
    float m[16] = {c, sn, 0, 0, -sn, c, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1};
    uint64_t res = unit, name = 0;
    return world ? e_spawn(world, &res, &name, m, 0, 0, 1, 0) : NULL;
}
static void LidarTick(float dt)
{
    for (int i = 0; i < g_nlid; i++)
    {
        if (g_lid[i].state != 0 || g_now < g_lid[i].at) continue;
        if (!e_spawn || !e_world || !e_can) { g_lid[i].state = 9; Log("Mobile LIDAR: the spawn functions are missing"); continue; }
        if (!(e_can(UNIT_TYPE, WAGON_UNIT) & 1))
        { if (g_now - g_lid[i].at > 10) { g_lid[i].state = 9; Log("Mobile LIDAR: the radar wagon is not loaded"); } continue; }
        float z;
        if (!GroundZ(g_lid[i].pos[0], g_lid[i].pos[1], g_lid[i].pos[2], &z)) { if (g_now - g_lid[i].at < 2) continue; z = g_lid[i].pos[2]; }
        g_lid[i].pos[2] = z;
        float yaw = Rand(0, 6.2832f);
        void* u = SpawnUnitAt(WAGON_UNIT, g_lid[i].pos, yaw);
        /* the console 3 m to the wagon's side, on its own ground */
        float tp[3] = {g_lid[i].pos[0] + 3 * cosf(yaw + 1.5708f), g_lid[i].pos[1] + 3 * sinf(yaw + 1.5708f), z}, tz;
        if (GroundZ(tp[0], tp[1], z, &tz)) tp[2] = tz;
        void* t = (e_can(UNIT_TYPE, TERMINAL_UNIT) & 1) ? SpawnUnitAt(TERMINAL_UNIT, tp, yaw + 3.1416f) : NULL;
        memcpy(g_lid[i].term, t ? tp : g_lid[i].pos, 12);
        g_lid[i].state = u ? 1 : 9;
        Log("Mobile LIDAR: wagon %s, console %s at %.1f %.1f %.1f (F6 at the console)", u ? "set down" : "NOT made", t ? "set down" : "not made",
            (double)tp[0], (double)tp[1], (double)tp[2]);
    }
}
/* the console within reach: a Mobile LIDAR's, or a map radar station's (its LIDAR STATION entity sits over its console) */
static int AtConsole(void)
{
    float me[3], p[3];
    if (!Position(atomic_load(&g_avatar), me)) return 0;
    for (int i = 0; i < g_nlid; i++) if (g_lid[i].state == 1 && Flat(me, g_lid[i].term) < 3.0f) return 1;
    unsigned ns = atomic_load(&g_nstations);
    for (unsigned i = 0; i < ns && i < 8; i++) if (Position(atomic_load(&g_stations[i]), p) && Flat(me, p) < 3.5f) return 1;
    return 0;
}

/* ---- the LIDAR console: dish alignment ---- */
static int g_console = -1, g_consoleOpen;
static struct { float az, el, taz, tel, vaz, vel, hold, signal, noise; int done; double doneAt; } g_dish;
static void DishNew(void)
{
    g_dish.taz = Rand(0, 360); g_dish.tel = Rand(10, 80);
    g_dish.az = Rand(0, 360); g_dish.el = Rand(5, 85);
    g_dish.vaz = Rand(-3, 3); g_dish.vel = Rand(-1.5f, 1.5f);
    g_dish.hold = 0; g_dish.done = 0;
}
static float AngDiff(float a, float b) { float d = fmodf(a - b + 540.0f, 360.0f) - 180.0f; return d; }
static int DrawConsole(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) { g_consoleOpen = 0; return 0; }
    if (!(dt > 0 && dt < 0.5f)) dt = 0.016f;
    /* the echo wanders */
    if (Rand(0, 1) < dt * 0.5f) { g_dish.vaz = Rand(-4, 4); g_dish.vel = Rand(-2, 2); }
    g_dish.taz = fmodf(g_dish.taz + g_dish.vaz * dt + 360, 360);
    g_dish.tel += g_dish.vel * dt;
    if (g_dish.tel < 5 || g_dish.tel > 85) { g_dish.vel = -g_dish.vel; g_dish.tel = g_dish.tel < 5 ? 5 : 85; }
    /* the scanner turns while an arrow key is held (shift: fine) */
    HWND fw = GetForegroundWindow();
    DWORD pid = 0;
    if (fw) GetWindowThreadProcessId(fw, &pid);
    int focused = pid == GetCurrentProcessId();
    float rate = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 6 : 30;
    if (focused && (GetAsyncKeyState(VK_LEFT) & 0x8000)) g_dish.az -= rate * dt;
    if (focused && (GetAsyncKeyState(VK_RIGHT) & 0x8000)) g_dish.az += rate * dt;
    if (focused && (GetAsyncKeyState(VK_UP) & 0x8000)) g_dish.el += rate * 0.5f * dt;
    if (focused && (GetAsyncKeyState(VK_DOWN) & 0x8000)) g_dish.el -= rate * 0.5f * dt;
    g_dish.az = fmodf(g_dish.az + 360, 360);
    if (g_dish.el < 0) g_dish.el = 0;
    if (g_dish.el > 90) g_dish.el = 90;
    float da = AngDiff(g_dish.az, g_dish.taz), de = g_dish.el - g_dish.tel;
    g_dish.noise += (Rand(-1, 1) * 0.08f - g_dish.noise) * 0.2f;
    float sig = expf(-(da * da + de * de) / (2 * 9.0f * 9.0f)) + g_dish.noise * 0.5f;
    if (sig < 0) sig = 0;
    if (sig > 1) sig = 1;
    g_dish.signal = sig;
    if (!g_dish.done)
    {
        if (sig > 0.9f) g_dish.hold += dt; else g_dish.hold = 0;
        if (g_dish.hold >= 3) { g_dish.done = 1; g_dish.doneAt = g_now; if (!LidarScan("console")) g_dish.done = 2; }
    }
    else if (g_now - g_dish.doneAt > 1.5 && g_dish.done == 1 && __builtin_popcount(g_sheet.hidden) > 1) DishNew();

    d->backdrop(0.35f, 0.15f, 2);
    float w = 720, x0 = (d->width - w) / 2, x1 = x0 + w, y0 = 160, y1 = 860, lx = x0 + 36;
    d->rect(x0, y0, x1, y1, HF_RGBA(10, 16, 14, 238), HF_RGBA(80, 255, 160, 255), 2);
    char buf[160];
    d->text(x0 + 24, y0 + 36, "LIDAR CONSOLE  -  DISH ALIGNMENT", 22, HF_FACE_TITLE, HF_ALIGN_LEFT, HF_RGBA(80, 255, 160, 255));
    float y = y0 + 90;
    snprintf(buf, sizeof buf, "Azimuth %05.1f      Elevation %04.1f", (double)g_dish.az, (double)g_dish.el);
    d->text(lx, y, buf, 20, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT);
    y += 50;
    d->text(lx, y, "RETURN SIGNAL", 17, HF_FACE_TITLE, HF_ALIGN_LEFT, C_DIM);
    y += 18;
    float bx0 = lx, bx1 = x1 - 36;
    d->rect(bx0, y, bx1, y + 34, HF_RGBA(20, 30, 25, 255), C_DIM, 1);
    d->rect(bx0, y, bx0 + (bx1 - bx0) * sig, y + 34, sig > 0.9f ? HF_RGBA(80, 255, 160, 255) : sig > 0.5f ? HF_RGBA(230, 200, 60, 255) : HF_RGBA(200, 80, 60, 255), 0, 0);
    float mark = bx0 + (bx1 - bx0) * 0.9f;
    d->rect(mark - 1, y - 6, mark + 1, y + 40, C_TEXT, 0, 0);
    y += 60;
    /* a scope: where the echo is relative to the dish, coarse (the noisier the further) */
    float cx = (x0 + x1) / 2, cy = y + 150, r = 140;
    d->rect(cx - r, cy - r, cx + r, cy + r, HF_RGBA(12, 22, 18, 255), HF_RGBA(60, 140, 100, 255), 1.5f);
    d->rect(cx - 1, cy - r, cx + 1, cy + r, HF_RGBA(40, 90, 70, 255), 0, 0);
    d->rect(cx - r, cy - 1, cx + r, cy + 1, HF_RGBA(40, 90, 70, 255), 0, 0);
    float sx = -da / 60.0f, sy = de / 40.0f, blur = 1 - sig;
    sx += Rand(-1, 1) * 0.25f * blur; sy += Rand(-1, 1) * 0.25f * blur;
    if (sx < -1) sx = -1; if (sx > 1) sx = 1; if (sy < -1) sy = -1; if (sy > 1) sy = 1;
    float px = cx + sx * r, py = cy + sy * r, ps = 6 + 10 * blur;
    d->rect(px - ps, py - ps, px + ps, py + ps, HF_RGBA(80, 255, 160, (int)(120 + 135 * sig)), 0, 0);
    y = cy + r + 40;
    if (g_dish.done == 1) snprintf(buf, sizeof buf, "SCAN COMPLETE: a value is on your fire sheet");
    else if (g_dish.done == 2 || __builtin_popcount(g_sheet.hidden) <= 1)
        snprintf(buf, sizeof buf, g_sheet.hidden ? "The last unknown is out of the LIDAR's reach: solve for it" : "Nothing left to scan");
    else if (g_dish.hold > 0) snprintf(buf, sizeof buf, "LOCKED  %.1f / 3.0 s  - hold it", (double)g_dish.hold);
    else snprintf(buf, sizeof buf, "Turn the dish with the arrow keys (Shift: fine) until the signal passes the line");
    d->text(lx, y, buf, 17, HF_FACE_BODY, HF_ALIGN_LEFT, g_dish.done ? HF_RGBA(80, 255, 160, 255) : C_TEXT);
    y += 30;
    snprintf(buf, sizeof buf, "Scans this mission: %d     Hidden values left: %d     Esc: close", g_scans, __builtin_popcount(g_sheet.hidden));
    d->text(lx, y, buf, 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    return 1;
}
static void ConsoleTick(void)
{
    static int prev;
    HWND fw = GetForegroundWindow();
    DWORD pid = 0;
    if (fw) GetWindowThreadProcessId(fw, &pid);
    int k = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F6) & 0x8000) != 0;
    int press = k && !prev;
    prev = k;
    if (g_console < 0) return;
    if (g_consoleOpen)
    {
        if (!AtConsole() || g_pending == 1) { hf->screen_show(self, g_console, 0); g_consoleOpen = 0; }
        return;
    }
    if (press && g_pending != 1 && g_sheet.level && AtConsole())
    {
        if (!g_dish.done || __builtin_popcount(g_sheet.hidden) > 1) DishNew();
        hf->screen_show(self, g_console, 1);
        g_consoleOpen = 1;
        Log("LIDAR console opened (hidden %02x)", g_sheet.hidden);
    }
}

static uint64_t Detour(void* manager, int32_t element, uint32_t thrower, const float* position, void* record, uint32_t type,
                       uint64_t s7, uint64_t s8, uint64_t s9, uint64_t s10)
{
    if (position && g_lidarType && type == g_lidarType && g_ready == 1)
    {
        if (g_nlid < NLID) { memcpy(g_lid[g_nlid].pos, position, 12); g_lid[g_nlid].at = g_now + 4; g_lid[g_nlid].state = 0; g_nlid++; }
        Log("Mobile LIDAR thrown at %.1f %.1f %.1f: no fire solution, it lands where it is", (double)position[0], (double)position[1], (double)position[2]);
        uint64_t r = g_orig(manager, element, thrower, position, record, type, s7, s8, s9, s10);
        if (!g_haveReturn) { g_lastReturn = r; g_haveReturn = 1; }
        return r;
    }
    if (!position || Mission(type) || g_ready != 1)
    {
        uint64_t r = g_orig(manager, element, thrower, position, record, type, s7, s8, s9, s10);
        if (!g_haveReturn) { g_lastReturn = r; g_haveReturn = 1; }
        return r;
    }
    Held h;
    memset(&h, 0, sizeof h);
    h.manager = manager; h.element = element; h.thrower = thrower; h.record = record; h.type = type;
    h.s[0] = s7; h.s[1] = s8; h.s[2] = s9; h.s[3] = s10;
    memcpy(h.beacon, position, 12);
    uint32_t av = atomic_load(&g_avatar);
    if (!av || !Position(av, h.me)) memcpy(h.me, h.beacon, 12);
    h.ball = BallNear(h.beacon);
    h.at = g_now;
    h.num = ++g_throws;
    if (!g_sheet.level) { int lv = LevelNow(); if (lv) { SheetNew(lv); } }
    h.sheet = g_sheet;
    {
        float de, dn, a = Rand(0, 6.2831853f), r = 20 * sqrtf(Rand(0, 1));   /* uniform over the 20 m disc */
        Drift(&h.sheet, &de, &dn, NULL);
        h.hintE = R(-de + r * sinf(a), 1);
        h.hintN = R(-dn + r * cosf(a), 1);
        if ((h.exact = WornHelmet() == DUM_KIT)) { h.hintE = R(-de, 0.1f); h.hintN = R(-dn, 0.1f); }
    }
    /* 0.2.1 (Yui: the 25 s were not 25 s, the shell was already on its way): the element's countdown (+0x00) runs from
     * threshold + call-in down to 0; activation (this call) is when it crosses the threshold (+0x04), and the rest is the
     * shell's travel, delivery and linger. Held at its value here until the answer, so the strike flies only after it.
     * Elements: [manager + 0x78] + index x 0x40, +0x0C the type (extraction-research.md, from the manager update). */
    {
        uintptr_t arr = Pointer((uintptr_t)manager + 0x78), e = arr && element >= 0 && element < 4096 ? arr + 0x40u * (uint32_t)element : 0;
        uint32_t et = 0;
        float cd[2];
        if (e && ReadAt(e + 0x0C, &et, 4) && et == type && ReadAt(e, cd, 8) && isfinite(cd[0]) && isfinite(cd[1]))
        { h.elem = e; h.countdown = cd[0]; h.threshold = cd[1]; }
        else Log("type %u: its beacon element was not found (index %d, type there %u): the strike's flight is not held", type, element, et);
    }
    /* 0.2.6: the return value is the manager + 0x29BE8 (0.2.5's log: manager 1F23EBC5E30 returned 1F23EBEFA18; every
     * session's return ends in ...fa18). Before one has been seen, that is what a held call returns; checked when it fires. */
    if (!g_haveReturn && manager)
    {
        uint64_t guess = (uint64_t)(uintptr_t)manager + 0x29BE8u, probe = 0;
        if (ReadAt((uintptr_t)guess, &probe, 8)) { g_lastReturn = guess; g_haveReturn = 2; Log("no return value seen yet: using the manager + 0x29BE8 (%llx)", (unsigned long long)guess); }
    }
    uintptr_t sp = (uintptr_t)&h;
    int stack = OnStack((uint64_t)(uintptr_t)manager, sp) || OnStack((uint64_t)(uintptr_t)record, sp) ||
                OnStack(s7, sp) || OnStack(s8, sp) || OnStack(s9, sp) || OnStack(s10, sp);
    if (stack || !g_haveReturn || (g_pending && g_nwait >= QMAX))
    {
        Log("type %u at %.1f %.1f %.1f: fired at once, uncorrected (%s)", type, (double)h.beacon[0], (double)h.beacon[1], (double)h.beacon[2],
            stack ? "its arguments live on the stack" : !g_haveReturn ? "no return value seen yet this session" : "the queue is full");
        int first = !stack && !g_haveReturn && h.elem;
        uint64_t r = Fire(&h, 0, 0, "at once");
        if (!g_haveReturn)
        {
            g_lastReturn = r; g_haveReturn = 1;
            Log("the return value %llx; manager %p, record %p, extra %llx %llx %llx %llx", (unsigned long long)r, manager, record,
                (unsigned long long)s7, (unsigned long long)s8, (unsigned long long)s9, (unsigned long long)s10);
        }
        if (first && !(g_pending && g_nwait >= QMAX))
        {
            float cd = 0;
            if (ReadAt(h.elem, &cd, 4) && isfinite(cd) && cd < h.threshold) h.countdown = cd;   /* past activation: never crosses it again */
            else h.countdown = h.threshold - 0.01f;
            h.late = 1;
            if (g_pending) { g_wait[g_nwait] = h; g_nwait = g_nwait + 1; Log("type %u: queued for a LATE fix", type); }
            else { g_held = h; g_aimE = 0; g_aimN = 0; g_answerHow = 0; g_pending = 1; Log("type %u: held for a LATE fix (countdown %.2f, frozen)", type, (double)h.countdown); }
        }
        return r;
    }
    if (g_pending)
    {
        g_wait[g_nwait] = h;
        g_nwait = g_nwait + 1;
        Log("type %u at %.1f %.1f %.1f: queued (%d waiting; countdown %.2f%s)", type, (double)h.beacon[0], (double)h.beacon[1], (double)h.beacon[2],
            g_nwait, (double)h.countdown, h.elem ? ", frozen" : ", not found");
        return g_lastReturn;
    }
    g_held = h;
    g_aimE = 0; g_aimN = 0; g_answerHow = 0;
    g_pending = 1;
    Log("type %u at %.1f %.1f %.1f: held for the fire solution (countdown %.2f, threshold %.2f%s)%s", type, (double)h.beacon[0], (double)h.beacon[1],
        (double)h.beacon[2], (double)h.countdown, (double)h.threshold, h.elem ? ", frozen" : ", not found", h.exact ? "; DUM helmet worn: exact solution given" : "");
    return g_lastReturn;
}

/* ---- the screen ----------------------------------------------------------------------------------------------------- */
static char g_field[2][16];
static int g_focus;
static void FieldsReset(void) { g_field[0][0] = g_field[1][0] = 0; g_focus = 0; }
static void Type(uint32_t vk)
{
    char* f = g_field[g_focus];
    size_t n = strlen(f);
    char c = 0;
    if (vk >= '0' && vk <= '9') c = (char)vk;
    else if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) c = (char)('0' + vk - VK_NUMPAD0);
    else if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) { if (n == 0) c = '-'; }
    else if (vk == VK_OEM_PERIOD || vk == VK_DECIMAL) { if (!strchr(f, '.')) c = '.'; }
    else if (vk == VK_BACK) { if (n) f[n - 1] = 0; return; }
    else if (vk == VK_TAB || vk == VK_UP || vk == VK_DOWN) { g_focus = !g_focus; return; }
    if (c && n < 7) { f[n] = c; f[n + 1] = 0; }
}
static int Btn(const HfDraw* d, const HfInput* in, float x0, float y0, float x1, float y1, const char* label, int lit)
{
    int over = in->x >= x0 && in->x <= x1 && in->y >= y0 && in->y <= y1;
    d->rect(x0, y0, x1, y1, over || lit ? HF_RGBA(60, 55, 10, 230) : HF_RGBA(30, 30, 30, 230), C_EDGE, lit ? 2.5f : 1.5f);
    d->text((x0 + x1) / 2, (y0 + y1) / 2, label, 18, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_TEXT);
    return over && (in->pressed & HF_MOUSE_LEFT);
}
static void Answer(int how)
{
    if (g_pending != 1) return;
    g_aimE = (float)atof(g_field[0]);
    g_aimN = (float)atof(g_field[1]);
    g_answerHow = how;
    g_pending = 2;
}
static int DrawSheet(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) { Answer(1); return 0; }
    d->backdrop(0.45f, 0.2f, 2);
    float w = 820, x0 = (d->width - w) / 2, x1 = x0 + w, y0 = 110, y1 = 970, lx = x0 + 36;
    d->rect(x0, y0, x1, y1, HF_RGBA(12, 14, 16, 238), C_EDGE, 2);
    char buf[160];
    /* 0.2.5 (Yui: one stratagem seemed to ask twice; it was a Resupply queued behind a Precision Strike): each sheet names its throw */
    const char* nm = g_held.type == 118 ? "ORBITAL PRECISION STRIKE" : g_held.type == 33 ? "RESUPPLY" : NULL;
    if (nm) snprintf(buf, sizeof buf, "FIRE SOLUTION  #%d  %s", g_held.num, nm);
    else snprintf(buf, sizeof buf, "FIRE SOLUTION  #%d", g_held.num);
    d->text(x0 + 24, y0 + 34, buf, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    double left = ANSWER_SECONDS - (g_now - g_held.at);
    if (left < 0) left = 0;
    snprintf(buf, sizeof buf, "%.0f s", left);
    d->text(x1 - 24, y0 + 34, buf, 24, HF_FACE_TITLE, HF_ALIGN_RIGHT, left < 6 ? C_RED : C_TEXT);
    if (g_nwait > 0)
    {
        snprintf(buf, sizeof buf, "+%d more waiting", g_nwait);
        d->text(x1 - 24, y0 + 62, buf, 16, HF_FACE_BODY, HF_ALIGN_RIGHT, C_EDGE);
    }
    float y = y0 + 84;
    const Sheet* sh = &g_held.sheet;
    float tE = g_held.beacon[0] - g_held.me[0], tN = g_held.beacon[1] - g_held.me[1];
    snprintf(buf, sizeof buf, "Target: your beacon, bearing %03.0f, %.0f m from you.   Difficulty %d", (double)Bearing(tE, tN),
             (double)sqrtf(tE * tE + tN * tN), sh->level);
    d->text(lx, y, buf, 17, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT);
    y += 44;
    d->text(lx, y, "FIRE SHEET", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    if (sh->level >= 9 && !g_lidarRead)
        d->text(lx + 160, y, "Hidden values: F6 at a radar station's or a Mobile LIDAR's console", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_RED);
    y += 34;
    for (int i = 0; i < V_N; i++)
    {
        d->text(lx, y, kValueName[i], 17, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT);
        if (sh->hidden & g_sheet.hidden & (1u << i))
        {
            d->text(lx + 230, y, __builtin_popcount(g_sheet.hidden) <= 1 && g_lidarRead ? "??   (out of the LIDAR's reach: solve for it)" : "??   (needs a LIDAR scan)", 17, HF_FACE_BODY, HF_ALIGN_LEFT, C_RED);
            y += 29;
            continue;
        }
        float v = sh->v[i];
        switch (i)
        {
        case V_G: snprintf(buf, sizeof buf, "%.1f m/s2", (double)v); break;
        case V_ALT: snprintf(buf, sizeof buf, "%.0f m", (double)v); break;
        case V_RHO: snprintf(buf, sizeof buf, "%.1f kg/m3", (double)v); break;
        case V_WSPD: snprintf(buf, sizeof buf, "%.1f m/s%s", (double)v, sh->level >= 5 ? "   (shifts during the mission)" : ""); break;
        case V_WDIR: snprintf(buf, sizeof buf, "%03.0f", (double)v); break;
        case V_SPIN: snprintf(buf, sizeof buf, "%.4f rad/s", (double)v); break;
        default: snprintf(buf, sizeof buf, "%.0f %s", (double)fabsf(v), v < 0 ? "south" : "north"); break;
        }
        d->text(lx + 230, y, buf, 17, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
        y += 29;
    }
    y += 10;
    d->text(lx, y, "t = sqrt(2 x altitude / gravity) x (1 + density / 10)", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM); y += 20;
    d->text(lx, y, "wind drift = wind speed x t, the way it blows (toward its bearing + 180)", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM); y += 20;
    d->text(lx, y, "spin drift = spin x gravity x t^3 x cos(latitude) / 3, toward the east", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM); y += 20;
    d->text(lx, y, "Bearings: 000 north, 090 east.  East = distance x sin(bearing), North = distance x cos(bearing)", 14, HF_FACE_BODY, HF_ALIGN_LEFT,
            C_DIM);
    y += 34;
    if (g_held.exact)
    {
        snprintf(buf, sizeof buf, "DUM-1 FIRE CONTROL:  East %+.1f,  North %+.1f", (double)g_held.hintE, (double)g_held.hintN);
        d->text(lx, y, buf, 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
        y += 26;
        d->text(lx, y, "Exact: your DUM helmet worked out the drift. Type these to land on the beacon.", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT);
        y += 30;
    }
    else if (sh->level >= 1 && sh->level <= 4)
    {
        float e, n;
        Drift(sh, &e, &n, NULL);
        float dist = sqrtf(e * e + n * n);
        /* 0.2.4 (Yui): the mod gives the coordinates, but they land somewhere within 20 m of the beacon, not on it */
        (void)e; (void)n; (void)dist;
        snprintf(buf, sizeof buf, "FIRE CONTROL SUGGESTS:  East %+.0f,  North %+.0f", (double)g_held.hintE, (double)g_held.hintN);
        d->text(lx, y, buf, 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
        y += 26;
        d->text(lx, y, "Lands within 20 m of your beacon. Work out the drift yourself to land on it.", 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT);
        y += 30;
    }
    d->text(lx, y, "AIM POINT  (metres from your beacon)", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    y += 44;
    static const char* const kName[2] = {"East", "North"};
    for (int i = 0; i < 2; i++)
    {
        d->text(lx, y, kName[i], 20, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
        float fx0 = lx + 120, fx1 = lx + 360;
        int over = in->x >= fx0 && in->x <= fx1 && in->y >= y - 20 && in->y <= y + 20;
        if (over && (in->pressed & HF_MOUSE_LEFT)) g_focus = i;
        d->rect(fx0, y - 20, fx1, y + 20, HF_RGBA(24, 24, 24, 240), g_focus == i ? C_EDGE : C_DIM, g_focus == i ? 2.5f : 1);
        snprintf(buf, sizeof buf, "%s%s", g_field[i], g_focus == i && ((int)(g_now * 2) & 1) ? "_" : "");
        d->text(fx0 + 12, y, buf[0] ? buf : (g_focus == i ? "" : "0"), 20, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
        d->text(fx1 + 14, y, i == 0 ? "(west: minus, up to 300)" : "(south: minus, up to 300)", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        y += 58;
    }
    for (uint32_t k = 0; k < in->key_count && k < 16; k++)
    {
        if (in->keys[k] == VK_RETURN) Answer(0);
        else Type(in->keys[k]);
    }
    y += 10;
    if (Btn(d, in, lx, y - 22, lx + 220, y + 22, "FIRE  (Enter)", 0)) Answer(0);
    if (g_last.have)
    {
        snprintf(buf, sizeof buf, "Last shot: %.1f m off  (solution E %+.1f, N %+.1f)", (double)g_last.miss, (double)g_last.solE, (double)g_last.solN);
        d->text(x1 - 24, y, buf, 16, HF_FACE_BODY, HF_ALIGN_RIGHT, g_last.miss < 5 ? C_EDGE : C_DIM);
    }
    d->text(x0 + 24, y1 - 24, "You can't move while the sheet is open.  Esc fires with no correction.", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    return g_pending == 1;   /* closes itself once answered */
}

/* ---- the game thread ---------------------------------------------------------------------------------------------- */
static int g_inMission;
static double g_levelAt;
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt > 0 && dt < 1 ? dt : 0;
    if (g_ready != 1) return;
    int m = hf->game_state(self) == HF_STATE_MISSION;
    if (m != g_inMission)
    {
        g_inMission = m;
        if (m) { g_throws = 0; memset(&g_sheet, 0, sizeof g_sheet); g_sheet.level = 0; g_last.have = 0; g_levelAt = g_now + 3; }
        g_nlid = 0; g_lidarRead = 0; g_scans = 0; atomic_store(&g_nstations, 0);
        if (g_consoleOpen) { hf->screen_show(self, g_console, 0); g_consoleOpen = 0; }
        if (!m && (g_pending == 1 || g_nwait)) { Log("mission ended with %d solution(s) open: dropped", (g_pending == 1) + g_nwait); g_pending = 0; g_nwait = 0; }
    }
    if (m && !g_sheet.level && g_now >= g_levelAt)
    {
        int lv = LevelNow();
        SheetNew(lv ? lv : 5);
        if (!lv) Log("the mission's difficulty could not be read: the sheet is a difficulty 5 one");
    }
    if (m) WindTick(dt > 0 && dt < 1 ? dt : 0);
    if (m && g_sheet.level) { LidarTick(dt > 0 && dt < 1 ? dt : 0); ConsoleTick(); }
    static int shown;
    for (int q = -1; q < g_nwait; q++)
    {
        Held* hq = q < 0 ? &g_held : &g_wait[q];
        if ((q < 0 && g_pending != 1) || !hq->elem) continue;
        uint32_t et = 0;
        if (ReadAt(hq->elem + 0x0C, &et, 4) && et == hq->type) hf->write(hq->elem, &hq->countdown, 4);
        else { Log("a held beacon's element changed (type %u, was %u): no longer frozen", et, hq->type); hq->elem = 0; }
    }
    if (g_pending == 1)
    {
        if (!shown && g_screen >= 0) { FieldsReset(); hf->screen_show(self, g_screen, 1); shown = 1; }
        if (g_now - g_held.at > ANSWER_SECONDS) { g_aimE = (float)atof(g_field[0]); g_aimN = (float)atof(g_field[1]); g_answerHow = 2; g_pending = 2; }
    }
    if (g_pending == 2)
    {
        static const char* const kHow[3] = {"answered", "closed: no correction", "out of time"};
        if (shown) { hf->screen_show(self, g_screen, 0); shown = 0; }
        float e = g_answerHow == 1 ? 0 : g_aimE, n = g_answerHow == 1 ? 0 : g_aimN;
        if (g_held.late) LateFix(&g_held, e, n, kHow[g_answerHow]);
        else Fire(&g_held, e, n, kHow[g_answerHow]);
        g_pending = 0;
        if (g_nwait > 0)
        {
            g_held = g_wait[0];
            for (int q = 1; q < g_nwait; q++) g_wait[q - 1] = g_wait[q];
            g_nwait = g_nwait - 1;
            g_held.at = g_now;              /* its 25 s start now */
            g_aimE = 0; g_aimN = 0; g_answerHow = 0;
            g_pending = 1;
            Log("next in the queue: type %u (%d more waiting)", g_held.type, g_nwait);
        }
    }
    if (g_ballHold.ball)
    {
        if (g_now < g_ballHold.until) { uintptr_t nd = NodeOf(g_ballHold.ball); if (nd) hf->write(nd + 48, g_ballHold.to, 12); }
        else g_ballHold.ball = 0;
    }
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    game = hf->module_base("game.dll", &gs);
    exe = hf->module_base("helldivers2.exe", &xs);
    if (!game || !exe || gs != 74727424u || xs != 60719104u) { g_ready = -1; Log("REFUSED: not build " BUILD "'s modules"); return; }
    if (!hf->code_matches(game + 0x6ABDB0, "48 89 5c 24 18 55 56 57 41 54 41 55 41 56 41 57 48 8d ac 24 b0 fc ff ff 48 81 ec 50 04 00 00"))
    { g_ready = -1; Log("REFUSED: ActivateStratagemBeacon (game.dll+0x6ABDB0) is not the reviewed code"); return; }
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || !hf->add_screen || !hf->screen_show)
    { g_ready = -1; Log("REFUSED: this HellForge has no screens"); return; }
    HfScreen s = {sizeof s};
    s.name = "Fire solution";
    s.key = 0;
    s.flags = HF_SCREEN_MODAL;
    s.draw = DrawSheet;
    g_screen = hf->add_screen(self, &s);
    if (g_screen < 0) { g_ready = -1; Log("REFUSED: the fire sheet screen could not be made"); return; }
    if (hf->hook_ex(self, game + 0x6ABDB0, (void*)Detour, (void**)&g_orig, 0) || !g_orig)
    { g_ready = -1; g_orig = NULL; Log("REFUSED: ActivateStratagemBeacon could not be hooked"); return; }
    e_spawn = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    e_world = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    e_can = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    if (hf->code_matches(exe + 0x79F860, "33 c0 4c 8d 05 c7 b2 01 02 0f 1f 80 00 00 00 00 49 39 0c c0 74 0c ff c0 83 f8 04 75 f3") &&
        hf->code_matches(exe + 0x7F4590, "48 8b c4 f3 0f 11 58 20 89 48 08 55 53 56 57 41 54 41 55 41 56 41 57 48"))
    { g_worldId = (WorldIdFn)(exe + 0x79F860); g_raycast = (RayFn)(exe + 0x7F4590); }
    else Log("the raycast is not the reviewed code: drops keep the beacon's height");
    HfScreen c = {sizeof c};
    c.name = "LIDAR console";
    c.key = 0;
    c.flags = HF_SCREEN_MODAL;
    c.draw = DrawConsole;
    g_console = hf->add_screen(self, &c);
    g_ready = 1;
    Log("ready: every stratagem you throw asks for a fire solution (mission stratagems excepted)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    Log("Fire Solution " VERSION);
    Settings();
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_ORBITAL_SMOKE_STRIKE;
    st.name = "yui/fire-solution/mobile_lidar";
    st.title = "Mobile LIDAR";
    st.description = "A SEAF radar wagon set down under a smoke screen. Stand by it for 5 seconds to take a LIDAR reading: on difficulty 9 and 10 it reveals the fire sheet's hidden values, all but one.";
    st.code = "RDLURD";
    st.package = 0xFC54494A4E3CCC25ull;   /* the radar wagon's stamp (gen_tac_radar_wagon_01) */
    g_lidarType = api->add_stratagem(mod, &st);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->on_game_thread(mod, Tick, NULL)) { Log("the game thread could not be hooked"); return 1; }
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) ||
        !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnLand, NULL, 0))
        Log("some events are unavailable");
    return 0;
}
