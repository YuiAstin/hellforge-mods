/* Arc Size Probe (yui.arc-size-probe): can an arc's bolt be drawn bigger? For a thunderstorm stratagem. Build 25480438.
 *
 * An arc bolt is drawn with a unit (a mesh the game places from the bolt's start, turned to its end and scaled to
 * (1, length, 1)) and a particle effect whose start and end are particle variables (docs/research/arc-freeze.md). Right
 * after the game's own pass over the arcs (ArcPost, game.dll+0x13B5510), the probe redoes both for every bolt in flight
 * and every lingering one:
 *   - the unit's scale becomes (k, length, k): a thicker mesh, the same length;
 *   - with particle scaling on, the effect's pose becomes a scale of k about the bolt's start (World API +0x330). Whether
 *     the particles' sizes follow a pose's scale is what this tests: they may grow, or only the bolt may get longer.
 * Ctrl+K: k = 1, 5, 10, 20, 30, 40, 60, 100 in turn (Ctrl+Shift+K back; 0.1.0 played: thicker works, x5 is too thin). Ctrl+J: particle scaling on or off. Fire an Arc Thrower (or throw a G-31 Arc) and
 * look. The log says what each key set and how many bolts it touched.
 *
 * Played (0.1.1, Yui, 2026-12-07): x60 suits a few big strikes, x30 secondary lightning. The Arc Thrower's bolts have no
 * particle effect, so Ctrl+J touched nothing.
 *
 * 0.2.0, for the stratagem's own bolts: Ctrl+I logs every vanilla arc type's row (its damage, its effect, its bolt unit);
 * Ctrl+L draws a lightning strike of the probe's own, without the arc system: bolt units spawned from 200 m above a spot
 * 20 m ahead of you down to your feet's height, in 6 zigzag segments, x60 (Ctrl+Shift+L: x30), for 0.4 s. The unit is the
 * last arc row a bolt was seen in flight with (fire an Arc Thrower once first). Each segment is turned with a quaternion
 * from its +Y to its direction, (x, y, z, w): a bolt lying flat or pointing up says the order is another. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"

#define VERSION "0.2.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"

#define ARC_SYS 0x346D5B0u      /* *(game+this): the arc system */
#define ARC_POST 0x13B5510u     /* ArcPost(sys) */
#define WORLD_API 0x3326308u    /* *(*(game+this) + 8): the World C API table */
#define SLOTS 256
#define ARC_ROWS 0x37C5F90u     /* *(game+this + 8*type): an arc type's ArcSettings row */
static volatile uint32_t g_lastType;   /* the arc type of the last bolt seen in flight */

typedef void (*ArcPostFn)(void* sys);
typedef void (*ScaleFn)(void* world, uint32_t unit, uint32_t node, const float* v);   /* World API +0x5A0 */
typedef void (*MoveFn)(void* world, uint32_t id, const float* m);                     /* World API +0x330 */
static ArcPostFn g_post;
static volatile int g_ready;
#define NSCALES 8
static const float kScales[NSCALES] = {1, 5, 10, 20, 30, 40, 60, 100};
static volatile int g_scale;       /* index into kScales */
static volatile int g_particles;   /* scale the effects' pose too */
static volatile unsigned g_units, g_effects;   /* touched since the last report */

static uintptr_t Api(uint32_t off)
{
    uintptr_t t = Pointer(game + WORLD_API), table = t ? Pointer(t + 8) : 0;
    return table ? Pointer(table + off) : 0;
}

/* one bolt: its unit thicker, its effect scaled about its start */
static void Grow(void* world, ScaleFn scale, MoveFn move, uint32_t unit, uint32_t effect, const float s[3], const float e[3], float k)
{
    float d[3] = {e[0] - s[0], e[1] - s[1], e[2] - s[2]};
    float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (unit && scale)
    {
        float v[3] = {k, len, k};
        scale(world, unit, 0, v);
        g_units++;
    }
    if (effect && move && g_particles)
    {
        float m[16] = {k, 0, 0, 0, 0, k, 0, 0, 0, 0, k, 0, s[0] * (1 - k), s[1] * (1 - k), s[2] * (1 - k), 1};
        move(world, effect, m);
        g_effects++;
    }
}

static void PostDetour(void* sys)
{
    g_post(sys);
    if ((uintptr_t)sys == Pointer(game + ARC_SYS))
    {
        uint8_t on[SLOTS];
        if (ReadAt((uintptr_t)sys + 0x30, on, sizeof on))
            for (int i = 0; i < SLOTS; i++) if (on[i]) { uint32_t t; if (ReadAt((uintptr_t)sys + 0x15130 + 4u * i, &t, 4) && t) g_lastType = t; break; }
    }
    float k = kScales[g_scale];
    if (!g_ready || (k == 1 && !g_particles) || (uintptr_t)sys != Pointer(game + ARC_SYS)) return;
    uintptr_t a = (uintptr_t)sys;
    void* world = (void*)Pointer(a);
    ScaleFn scale = (ScaleFn)Api(0x5A0);
    MoveFn move = (MoveFn)Api(0x330);
    if (!world) return;
    uint8_t active[SLOTS];
    if (!ReadAt(a + 0x30, active, sizeof active)) return;
    for (int i = 0; i < SLOTS; i++)
    {
        uint8_t r[0x118], v[0x38];
        if (active[i] && ReadAt(a + 0x130 + 0x118u * i, r, sizeof r))
            Grow(world, scale, move, Word(r + 0xEC), Word(r + 0xDC), (const float*)r, (const float*)(r + 0x0C), k);
        if (ReadAt(a + 0x11930 + 0x38u * i, v, sizeof v) && (Word(v) || Word(v + 0x34)))
            Grow(world, scale, move, Word(v + 0x34), Word(v), (const float*)(v + 0x0C), (const float*)(v + 0x18), k);
    }
}

static void Report(const char* why)
{
    Log("%s: bolt thickness x%g, particle scaling %s (touched %u bolt units, %u effects since the last line)", why, (double)kScales[g_scale],
        g_particles ? "on" : "off", g_units, g_effects);
    g_units = g_effects = 0;
}

static double g_now;

static uintptr_t Row(uint32_t type) { return type && type < 64 ? Pointer(game + ARC_ROWS + 8u * type) : 0; }
static void LogRows(void)
{
    for (uint32_t t = 1; t <= 16; t++)
    {
        uintptr_t r = Row(t);
        HfArcSettings a;
        uint64_t effect = 0, unit = 0;
        float linger = 0;
        if (!r || !ReadAt(r, &a, sizeof a)) { Log("arc type %u: no row", t); continue; }
        ReadAt(r + 0x30, &effect, 8); ReadAt(r + 0x38, &linger, 4); ReadAt(r + 0x50, &unit, 8);
        Log("arc type %u: damage %u, range %.1f m, speed %.0f, chain %u, split %u, effect %016llx, linger %.2f s, bolt unit %016llx", t, a.damage,
            (double)a.range, (double)a.velocity, a.chain_count, a.max_split, (unsigned long long)effect, (double)linger, (unsigned long long)unit);
    }
    Log("the last bolt in flight was arc type %u", g_lastType);
}

typedef uint32_t (*SpawnUnitFn)(void* world, uint64_t res, const float* m);   /* World API +0x40 */
typedef void (*DestroyUnitFn)(void* world, uint32_t unit);                    /* World API +0x60 */
typedef void (*SetVecFn)(void* world, uint32_t unit, uint32_t node, const float* v);
#define STRIKE_UNITS 64
static struct { uint32_t unit; double until; } g_strike[STRIKE_UNITS];
static void* World(void) { uintptr_t sys = Pointer(game + ARC_SYS); return sys ? (void*)Pointer(sys) : NULL; }
static float Rnd(void) { return (float)rand() / RAND_MAX * 2 - 1; }
/* a segment of bolt unit from p to q: placed at p, its +Y turned to q, scaled (k, |q - p|, k) */
static int Segment(void* world, uint64_t res, const float p[3], const float q[3], float k, double until)
{
    SpawnUnitFn spawn = (SpawnUnitFn)Api(0x40);
    SetVecFn pos = (SetVecFn)Api(0x590), rot = (SetVecFn)Api(0x598), scale = (SetVecFn)Api(0x5A0);
    if (!spawn || !pos || !rot || !scale) return 0;
    float d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(len > 0.01f)) return 0;
    for (int i = 0; i < 3; i++) d[i] /= len;
    /* the shortest turn from +Y to d: axis Y x d = (d.z, 0, -d.x), w = 1 + d.y */
    float quat[4] = {d[2], 0, -d[0], 1 + d[1]};
    float n = sqrtf(quat[0] * quat[0] + quat[2] * quat[2] + quat[3] * quat[3]);
    if (n < 1e-4f) { quat[0] = 1; quat[1] = quat[2] = quat[3] = 0; }
    else for (int i = 0; i < 4; i++) quat[i] /= n;
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    uint32_t u = spawn(world, res, identity);
    if (!u) return 0;
    float sv[3] = {k, len, k};
    pos(world, u, 0, p);
    rot(world, u, 0, quat);
    scale(world, u, 0, sv);
    for (int i = 0; i < STRIKE_UNITS; i++) if (!g_strike[i].unit) { g_strike[i].unit = u; g_strike[i].until = until; return 1; }
    return 1;
}
static void Strike(float k)
{
    float me[3], aim[3];
    void* world = World();
    uintptr_t row = Row(g_lastType);
    uint64_t res = 0;
    if (!world || !PlayerPose(me, aim)) { Log("Ctrl+L: your Helldiver or the world was not found"); return; }
    if (!row || !ReadAt(row + 0x50, &res, 8) || !res) { Log("Ctrl+L: no bolt unit yet: fire an Arc Thrower once first"); return; }
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    float ground[3] = {me[0] + (h > 0.1f ? aim[0] / h : 1) * 20, me[1] + (h > 0.1f ? aim[1] / h : 0) * 20, me[2]};
    float pts[7][3];
    for (int i = 0; i <= 6; i++)
    {
        float t = i / 6.0f, j = (i == 0 || i == 6) ? 0 : (k / 60.0f) * 12 * (1 - t * 0.5f);
        pts[i][0] = ground[0] + Rnd() * j; pts[i][1] = ground[1] + Rnd() * j; pts[i][2] = ground[2] + 200 * (1 - t);
    }
    int made = 0;
    for (int i = 0; i < 6; i++) made += Segment(world, res, pts[i], pts[i + 1], k, g_now + 0.4);
    Log("Ctrl+L: a strike x%g at (%.1f %.1f %.1f): %d of 6 segments, unit %016llx (arc type %u)", (double)k, (double)ground[0], (double)ground[1],
        (double)ground[2], made, (unsigned long long)res, g_lastType);
}
static void StrikeFrame(void)
{
    DestroyUnitFn destroy = (DestroyUnitFn)Api(0x60);
    void* world = World();
    for (int i = 0; i < STRIKE_UNITS; i++)
        if (g_strike[i].unit && g_now >= g_strike[i].until)
        {
            if (destroy && world) destroy(world, g_strike[i].unit);
            g_strike[i].unit = 0;
        }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[4];
    static const int keys[4] = {'K', 'J', 'I', 'L'};
    g_now += dt;
    if (!g_ready) return;
    StrikeFrame();
    int ctrl = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000), shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    for (int k = 0; k < 4; k++)
    {
        int down = ctrl && (GetAsyncKeyState(keys[k]) & 0x8000);
        int fresh = down && !prev[k];
        prev[k] = down;
        if (!fresh) continue;
        if (k == 2) { LogRows(); continue; }
        if (k == 3) { Strike(shift ? 30 : 60); continue; }
        if (k == 0) g_scale = (g_scale + (GetAsyncKeyState(VK_SHIFT) & 0x8000 ? NSCALES - 1 : 1)) % NSCALES;
        else g_particles = !g_particles;
        Report(k == 0 ? "Ctrl+K" : "Ctrl+J");
    }
    static double nextReport;
    if ((g_units || g_effects) && g_now >= nextReport) { nextReport = g_now + 5; Report("in play"); }
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    /* ArcPost, the arc system's pointer, and the World API calls in PlaceBoltUnit (its table load and the +0x5A0 scale) */
    if (!hf->code_matches(g + ARC_POST, "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8D A8 68 FA FF FF 48") ||
        !hf->code_matches(g + 0x13F2AE9, "48 8D 81 F8 55 9E 01 48 89 05 B9 AA 07 02") ||
        !hf->code_matches(g + 0x13B451B, "48 8B 05 E6 1D F7 01 4C 8B CF 48 8B 0E 45 33 C0") ||
        !hf->code_matches(g + 0x13B4585, "41 FF 92 A0 05 00 00"))
    {
        Log("off: the arc code is not the reviewed code");
        return;
    }
    if (hf->hook(self, g + ARC_POST, (void*)PostDetour, (void**)&g_post) || !g_post) { Log("off: ArcPost could not be hooked"); return; }
    g_ready = 1;
    Log("ready: fire an Arc Thrower (or throw a G-31 Arc). Ctrl+K: bolt thickness x1, x5, x10, x20, x30, x40, x60, x100 in turn (Ctrl+Shift+K back). Ctrl+J: scale the bolt's "
        "particle effect by the same amount (about the bolt's start) on or off. Ctrl+I: log the arc types. Ctrl+L: a strike of the probe's own "
        "20 m ahead (x60; Ctrl+Shift+L x30), after firing an Arc Thrower once");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Arc Size Probe " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0)) Log("the weapon event is unavailable: Ctrl+L cannot find your Helldiver");
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable: the keys do nothing");
    return 0;
}
