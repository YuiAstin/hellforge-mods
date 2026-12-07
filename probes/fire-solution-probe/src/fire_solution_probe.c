/* Fire Solution Probe (yui.fire-solution-probe): research for a "work out your own firing solution" stratagem mod.
 * Host or solo, build 25480438 only.
 *
 * The question: can ANY stratagem be sent somewhere other than where its beacon landed? Stratagem Probe 0.3.2 (for
 * Commando Plus) proved it for the Resupply: the delivery follows the thrown ball (entity 16f397ca5f51f271), so after
 * the game's ActivateStratagemBeacon (game.dll+0x6ABDB0) the ball's scene-graph world position is written for a while
 * and the pod lands there. This probe does the same for every stratagem you call (Extraction excepted) and logs what
 * lands where, so eagles, orbitals, sentries, support weapons and backpacks can each be checked.
 *
 * Keys (in a mission, game window focused):
 *   Insert  the shift: off / 30 m further along your throw / 30 m to the right of your throw
 *   Home    how long the ball is held at its new place: 1.5 s (Commando Plus's) / 6 s / 20 s
 * The shift distance is fire-solution-probe.ini's (shift = 30).
 *
 * Logged per call: the type, the beacon, where the ball was sent, the ball's position each second for 20 s (does it
 * stay?), and what spawns within 60 m of the beacon or of the new place for 25 s and where it comes to rest (pods,
 * sentries, the eagle's bombs). Credit: the entity, unit and scene-graph lookups are HD2Runtime's research
 * (SkyeShade), as Stratagem Probe and Commando Plus use them. */
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define BUILD "25480438"
#define VERSION "0.1.6"
static const HfApi* hf;
static HfMod* self;
static uintptr_t game, exe;
static int g_ready;
static double g_now;
static unsigned g_lines;
#define LOG_CAP 3000
#define Log(...) do { if (g_lines++ < LOG_CAP) hf->log(self, __VA_ARGS__); else if (g_lines == LOG_CAP + 1) hf->log(self, "log cap reached: quiet from here"); } while (0)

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
/* An entity's 24-byte record: at the game's own offsets first; where HellForge has moved the records (HellForge 0.5's
 * larger entity table), through the game's own lookup (SDK 16: hf->function "EntityDescriptor"), as Commando Plus 0.7.1. */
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
            if (g_recordFn) Log("entities: their records are not at the game's own offsets (HellForge moved them): read through the game's lookup from now on");
        }
        if (!g_recordFn) return 0;
    }
    uint8_t* d = g_recordFn(entity);
    return d && ReadAt((uintptr_t)d, out, 24) && Word(out + 8) == entity;
}
static uint32_t UnitOf(uint32_t entity)
{
    uint8_t d[24];
    return EntityRecord(entity, d) ? Word(d + 12) : 0;
}
static uintptr_t NodeOf(uint32_t entity)
{
    uint32_t unit = UnitOf(entity);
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
static float Dist(const float a[3], const float b[3]) { float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2]; return sqrtf(dx * dx + dy * dy + dz * dz); }
static float Flat(const float a[3], const float b[3]) { float dx = a[0] - b[0], dy = a[1] - b[1]; return sqrtf(dx * dx + dy * dy); }
static int Focused(void)
{
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

/* ---- spawns (any thread) -> the game thread ---------------------------------------------------------------------- */
#define RING 2048
static uint32_t g_ringEnt[RING];
static uint64_t g_ringRes[RING];
static atomic_uint g_ringHead;
static unsigned g_ringTail;
static atomic_uint g_avatar;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* e = (const HfSpawnEvent*)info;
    unsigned i = atomic_fetch_add(&g_ringHead, 1) % RING;
    g_ringEnt[i] = e->entity;
    g_ringRes[i] = e->resource;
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

/* ---- watches and tracks ------------------------------------------------------------------------------------------ */
#define MAXWATCH 16
typedef struct { float pos[3]; double until; char label[48]; } Watch;
static Watch g_watch[MAXWATCH];
static unsigned g_nwatch;
static void AddWatch(const float p[3], const char* label)
{
    Watch* w = &g_watch[g_nwatch++ % MAXWATCH];
    memcpy(w->pos, p, 12);
    w->until = g_now + 25;
    snprintf(w->label, sizeof w->label, "%s", label);
}
#define MAXTRACK 64
typedef struct { uint32_t entity; uint64_t res; float first[3], last[3]; double t0, lastMove, next; int watch, moved, done; } Track;
static Track g_track[MAXTRACK];
static unsigned g_ntrack;

/* ---- the shift ----------------------------------------------------------------------------------------------------- */
static int s_shiftMode = 1;            /* 0 off, 1 further along the throw, 2 to the right of the throw */
static float s_shift = 30;
static const char* const kShift[3] = {"off", "further along your throw", "to the right of your throw"};
static const double kHold[3] = {1.5, 6, 20};
static int s_hold;
/* 0.1.6 (Yui: the HellForge editor lists the eagles' "attack angle"): EagleComponentData +0x1C, "Approach angle (degrees)"
 * in HellForge's stats schema (unverified). Logged for each eagle once the entities are ready; PageUp cycles a value
 * written into all of them (off / 0 / 90 / 180 / 270), put back when off and at the mission's end. */
static const struct { uint64_t res; const char* name; } kEagles[] = {
    {0x23A60681DD4383ECull, "Strafing Run"}, {0x2EA01CB1676ACA29ull, "Airstrike"}, {0x1B3BCADABC7EF8D6ull, "Smoke Strike"},
    {0xE44B691DC039A505ull, "500kg Bomb"}, {0x9D4F7CB4EB34515Dull, "Cluster Bomb"}, {0xDBB286AD7ED9DF96ull, "Gas Airstrike"},
    {0x27BB558C893383CCull, "Napalm Airstrike"}, {0x397792815583DA29ull, "110mm Rocket Pods"}};
#define NEAGLE (sizeof kEagles / sizeof kEagles[0])
static uintptr_t g_eagleRec[NEAGLE];
static float g_eagleAngle[NEAGLE];
static int s_angle;                    /* 0 off, 1..4: 0 / 90 / 180 / 270 */
static const float kAngles[5] = {0, 0, 90, 180, 270};
static void EaglesFind(void)
{
    for (unsigned i = 0; i < NEAGLE; i++)
    {
        uint32_t stride = 0;
        uintptr_t r = hf->component_record ? hf->component_record("EagleComponentData", kEagles[i].res, &stride) : 0;
        float v[9] = {0};
        int32_t pat = 0;
        if (r && ReadAt(r + 0x14, &pat, 4) && ReadAt(r + 0x1C, &v[0], 4) && ReadAt(r + 0x24, &v[1], 12) && ReadAt(r + 0x6C, &v[4], 4))
        {
            g_eagleRec[i] = r; g_eagleAngle[i] = v[0];
            Log("eagle %s: attack angle %.1f, pattern %d, target radius %.1f, fire duration %.2f, drop interval %.2f, sweep %.1f (record stride %u)",
                kEagles[i].name, (double)v[0], pat, (double)v[1], (double)v[2], (double)v[3], (double)v[4], stride);
        }
        else Log("eagle %s: no record of its own (shared or missing): left alone", kEagles[i].name);
    }
}
static void EaglesAngle(int mode)
{
    for (unsigned i = 0; i < NEAGLE; i++)
        if (g_eagleRec[i])
        {
            float a = mode ? kAngles[mode] : g_eagleAngle[i];
            hf->write(g_eagleRec[i] + 0x1C, &a, 4);
        }
    if (mode) Log("PageUp: every eagle's attack angle set to %.0f", (double)kAngles[mode]);
    else Log("PageUp: the eagles' attack angles put back");
}
static void OnEntitiesReady(HfMod* mod, HfEvent event, void* user) { EaglesFind(); }
#define BALL UINT64_C(0x16F397CA5F51F271)
#define EXTRACTION 7u
static uint32_t g_balls[16];
static unsigned g_nballs;
#define MAXMOVE 6
typedef struct { uint32_t ball, type; float to[3]; double at, hold, next; } Move;
static Move g_move[MAXMOVE];
static unsigned g_nmove;

/* 0.1.2: an eagle's approach. For 20 s after an eagle's beacon, anything spawning in the air (20 m+ above the beacon)
 * within 1.5 km is followed for 8 s and its path logged every 0.5 s, with its heading, against your throw's. */
static int IsEagle(uint32_t t) { return t == 3 || t == 18 || t == 30 || t == 35 || t == 38 || t == 65 || t == 126 || t == 133 || t == 140 || t == 146; }
static struct { double until; float beacon[3], to[3]; float throwDeg; uint32_t type; } g_eagle;
#define MAXFLY 8
typedef struct { uint32_t entity; uint64_t res; float last[3]; double t0, next; int samples; } Fly;
static Fly g_fly[MAXFLY];
static unsigned g_nfly;
static float Heading(float dx, float dy) { float d = atan2f(dy, dx) * 57.29578f; return d < 0 ? d + 360 : d; }
typedef uint64_t (*ActivateFn)(void*, int32_t, uint32_t, const float*, void*, uint32_t, uint64_t, uint64_t, uint64_t, uint64_t);
static ActivateFn g_orig;
/* 0.1.3: Yui: the orbitals and eagles still hit where the ball first landed (only the ball moved): they take their
 * target from the position passed here, once. So the shifted position is now passed to the game's own call (0.2.2 of
 * Stratagem Probe showed the Resupply ignores it and follows the ball), and the ball is moved as well. */
static uint64_t Detour(void* manager, int32_t element, uint32_t thrower, const float* position, void* record, uint32_t type,
                       uint64_t s7, uint64_t s8, uint64_t s9, uint64_t s10)
{
    float p[3] = {0, 0, 0};
    if (position) memcpy(p, position, 12);
    Log("beacon: type %u by player entity %u at %.1f %.1f %.1f (element %d)", type, thrower, p[0], p[1], p[2], element);
    AddWatch(p, "the beacon");
    if (!position || (s_shiftMode == 0 && !IsEagle(type)) || type == EXTRACTION)
    {
        Log("  not moved (%s)", type == EXTRACTION ? "Extraction" : "shift off");
        return g_orig(manager, element, thrower, position, record, type, s7, s8, s9, s10);
    }
    /* the throw's direction: from you to the beacon, flat */
    float me[3], dir[2] = {1, 0};
    uint32_t av = atomic_load(&g_avatar);
    if (av && Position(av, me))
    {
        float dx = p[0] - me[0], dy = p[1] - me[1], l = sqrtf(dx * dx + dy * dy);
        if (l > 0.5f) { dir[0] = dx / l; dir[1] = dy / l; }
    }
    else Log("  your position is unknown: the shift goes along +x");
    if (IsEagle(type))
    {
        g_eagle.until = g_now + 20; g_eagle.type = type; memcpy(g_eagle.beacon, p, 12); memcpy(g_eagle.to, p, 12);
        g_eagle.throwDeg = Heading(dir[0], dir[1]);
        memset(g_fly, 0, sizeof g_fly); g_nfly = 0;
        Log("  an eagle (type %u): your throw heads %.0f deg (x east = 0, counter-clockwise); its flight is followed for 20 s", type, g_eagle.throwDeg);
        /* 0.1.5: is the run's heading where the Helldiver faces at the call? (PageUp's faked position did not turn it,
         * and across six calls the heading was 0 to 90 deg off the throw) - the body's axes from its node's matrix */
        uintptr_t an = av ? NodeOf(av) : 0;
        float m[12];
        if (an && ReadAt(an, m, sizeof m))
            Log("  your body at the call: x axis heads %.0f deg, y axis %.0f deg, z axis %.0f deg (flat)", Heading(m[0], m[1]), Heading(m[4], m[5]), Heading(m[8], m[9]));
        else Log("  your body's axes could not be read");
    }
    static float to[3];
    memcpy(to, p, 12);
    if (s_shiftMode == 1) { to[0] += dir[0] * s_shift; to[1] += dir[1] * s_shift; }
    else if (s_shiftMode == 2) { to[0] += dir[1] * s_shift; to[1] -= dir[0] * s_shift; }   /* z up: right of (x, y) is (y, -x) */
    else
    {
        Log("  not moved (shift off): the eagle's flight is the control");
        return g_orig(manager, element, thrower, position, record, type, s7, s8, s9, s10);
    }
    float sent[3];
    memcpy(sent, to, 12);
    uint64_t r = g_orig(manager, element, thrower, sent, record, type, s7, s8, s9, s10);
    Log("  the game was given %.1f %.1f %.1f (%.0f m %s) -> %llx", sent[0], sent[1], sent[2], s_shift, kShift[s_shiftMode], (unsigned long long)r);
    AddWatch(to, "the new place");
    if (IsEagle(type)) memcpy(g_eagle.to, to, 12);
    uint32_t ball = 0;
    float bp[3] = {0, 0, 0}, bd = 3;
    for (unsigned k = 0; k < 16; k++)
    {
        float q[3];
        if (g_balls[k] && Position(g_balls[k], q) && Dist(q, p) < bd) { bd = Dist(q, p); ball = g_balls[k]; memcpy(bp, q, 12); }
    }
    if (!ball) { Log("  the ball was not found within 3 m of the beacon: only the position given moved"); return r; }
    Move* m = &g_move[g_nmove++ % MAXMOVE];
    m->ball = ball; m->type = type; memcpy(m->to, to, 12); m->at = g_now; m->hold = kHold[s_hold]; m->next = g_now;
    Log("  and the ball (entity %u) at %.1f %.1f %.1f held there for %.1f s", ball, bp[0], bp[1], bp[2], m->hold);
    return r;
}

/* ---- the game thread -------------------------------------------------------------------------------------------- */
static int g_inMission;
static void NewSpawns(void)
{
    unsigned head = atomic_load(&g_ringHead);
    if (head - g_ringTail > RING) g_ringTail = head - RING;
    for (; g_ringTail != head; g_ringTail++)
    {
        unsigned i = g_ringTail % RING;
        uint32_t e = g_ringEnt[i];
        uint64_t res = g_ringRes[i];
        float p[3];
        if (res == BALL) { g_balls[g_nballs++ % 16] = e; Log("a stratagem ball thrown: entity %u%s", e, Position(e, p) ? "" : " (its position unreadable)"); continue; }
        if (!Position(e, p)) continue;
        if (g_now < g_eagle.until && p[2] > g_eagle.beacon[2] + 20 && Flat(p, g_eagle.beacon) < 1500 && g_nfly < MAXFLY)
        {
            Fly* f = &g_fly[g_nfly++];
            f->entity = e; f->res = res; memcpy(f->last, p, 12); f->t0 = g_now; f->next = g_now + 0.5;
            Log("eagle flight: entity %u (%016llx) appears at %.0f %.0f %.0f: %.0f m from the beacon, %.0f m from the new place", e, (unsigned long long)res,
                p[0], p[1], p[2], Flat(p, g_eagle.beacon), Flat(p, g_eagle.to));
        }
        if (!g_nwatch) continue;
        int w = -1;
        float wd = 1e9f;
        for (unsigned k = 0; k < MAXWATCH && k < g_nwatch; k++)
            if (g_now < g_watch[k].until)
            {
                float d = Flat(p, g_watch[k].pos);
                if (d < 60 && d < wd) { wd = d; w = (int)k; }
            }
        if (w < 0) continue;
        static uint64_t seenRes[64];
        static unsigned seenN[64];
        unsigned h = (unsigned)(res ^ (res >> 29)) % 64;
        if (seenRes[h] != res) { seenRes[h] = res; seenN[h] = 0; }
        if (++seenN[h] > 6) continue;
        Log("spawn: entity %u (%016llx) at %.1f %.1f %.1f, %.0f m across from %s", e, (unsigned long long)res, p[0], p[1], p[2], wd, g_watch[w].label);
        Track* t = &g_track[g_ntrack++ % MAXTRACK];
        memset(t, 0, sizeof *t);
        t->entity = e; t->res = res; t->watch = w;
        memcpy(t->first, p, 12); memcpy(t->last, p, 12);
        t->t0 = t->lastMove = g_now; t->next = g_now + 0.5;
    }
}
static void Follow(void)
{
    for (unsigned k = 0; k < MAXTRACK && k < g_ntrack; k++)
    {
        Track* t = &g_track[k];
        if (!t->entity || t->done || g_now < t->next) continue;
        t->next = g_now + 0.5;
        float p[3];
        if (!Position(t->entity, p)) { t->done = 1; Log("  entity %u (%016llx) gone after %.1f s, last at %.1f %.1f %.1f: %.1f m across from %s", t->entity,
                                                         (unsigned long long)t->res, g_now - t->t0, t->last[0], t->last[1], t->last[2],
                                                         Flat(t->last, g_watch[t->watch].pos), g_watch[t->watch].label); continue; }
        if (Dist(p, t->last) > 0.3f) { t->moved = 1; t->lastMove = g_now; memcpy(t->last, p, 12); continue; }
        if (g_now - t->lastMove >= 2 || g_now - t->t0 > 30)
        {
            t->done = 1;
            Log("  entity %u (%016llx) %s at %.1f %.1f %.1f (%.1f s): %.1f m across from %s", t->entity, (unsigned long long)t->res,
                t->moved ? "came to rest" : "stays", p[0], p[1], p[2], g_now - t->t0, Flat(p, g_watch[t->watch].pos), g_watch[t->watch].label);
        }
    }
}
static void Moves(void)
{
    for (unsigned k = 0; k < MAXMOVE; k++)
    {
        Move* m = &g_move[k];
        if (!m->ball) continue;
        double age = g_now - m->at;
        if (age < m->hold)
        {
            uintptr_t n = NodeOf(m->ball);
            if (n) hf->write(n + 48, m->to, 12);
        }
        if (g_now >= m->next)
        {
            m->next = g_now + 1;
            float q[3];
            if (Position(m->ball, q)) Log("  type %u's ball at %.0f s: %.1f %.1f %.1f, %.1f m from where it was sent", m->type, age, q[0], q[1], q[2], Flat(q, m->to));
            else { Log("  type %u's ball at %.0f s: gone", m->type, age); m->ball = 0; continue; }
        }
        if (age > 20) m->ball = 0;
    }
}
static void Flights(void)
{
    for (unsigned k = 0; k < g_nfly; k++)
    {
        Fly* f = &g_fly[k];
        if (!f->entity || g_now < f->next) continue;
        f->next = g_now + 0.5;
        float q[3];
        if (!Position(f->entity, q) || g_now - f->t0 > 8) { Log("  flight %u: %s after %.1f s", f->entity, g_now - f->t0 > 8 ? "no longer followed" : "gone", g_now - f->t0); f->entity = 0; continue; }
        float dx = q[0] - f->last[0], dy = q[1] - f->last[1], v = sqrtf(dx * dx + dy * dy) / 0.5f;
        float h = Heading(dx, dy), rel = h - g_eagle.throwDeg;
        while (rel > 180) rel -= 360;
        while (rel < -180) rel += 360;
        Log("  flight %u at %.1f s: %.0f %.0f %.0f, %.0f m/s heading %.0f deg (%+.0f from your throw); %.0f m from the beacon, %.0f m from the new place",
            f->entity, g_now - f->t0, q[0], q[1], q[2], v, h, rel, Flat(q, g_eagle.beacon), Flat(q, g_eagle.to));
        memcpy(f->last, q, 12);
    }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[3];
    g_now += dt > 0 && dt < 1 ? dt : 0;
    if (g_ready != 1) return;
    int m = hf->game_state(self) == HF_STATE_MISSION;
    if (m != g_inMission)
    {
        g_inMission = m;
        g_nwatch = 0; g_ntrack = 0; g_nmove = 0; g_nballs = 0; g_nfly = 0; memset(&g_eagle, 0, sizeof g_eagle);
        memset(g_watch, 0, sizeof g_watch);
        memset(g_track, 0, sizeof g_track);
        memset(g_move, 0, sizeof g_move);
        memset(g_balls, 0, sizeof g_balls);
        g_ringTail = atomic_load(&g_ringHead);
        if (m) Log("mission start: shift %.0f m %s, hold %.1f s (Insert: the shift, Home: the hold)", s_shift, kShift[s_shiftMode], kHold[s_hold]);
        else { Log("mission end"); if (s_angle) { s_angle = 0; EaglesAngle(0); } }
    }
    if (!m) return;
    int f = Focused();
    int k[3] = {f && (GetAsyncKeyState(VK_INSERT) & 0x8000), f && (GetAsyncKeyState(VK_HOME) & 0x8000), f && (GetAsyncKeyState(VK_PRIOR) & 0x8000)};
    if (k[0] && !prev[0]) { s_shiftMode = (s_shiftMode + 1) % 3; Log("Insert: the shift is now %s", kShift[s_shiftMode]); }
    if (k[1] && !prev[1]) { s_hold = (s_hold + 1) % 3; Log("Home: the ball is now held %.1f s", kHold[s_hold]); }
    if (k[2] && !prev[2]) { s_angle = (s_angle + 1) % 5; EaglesAngle(s_angle); }
    prev[0] = k[0]; prev[1] = k[1]; prev[2] = k[2];
    NewSpawns();
    Follow();
    Moves();
    Flights();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    game = hf->module_base("game.dll", &gs);
    exe = hf->module_base("helldivers2.exe", &xs);
    if (!game || !exe || gs != 74727424u || xs != 60719104u) { g_ready = -1; Log("REFUSED: not build " BUILD "'s modules"); return; }
    if (!hf->code_matches(game + 0x6ABDB0, "48 89 5c 24 18 55 56 57 41 54 41 55 41 56 41 57 48 8d ac 24 b0 fc ff ff 48 81 ec 50 04 00 00"))
    { g_ready = -1; Log("REFUSED: ActivateStratagemBeacon (game.dll+0x6ABDB0) is not the reviewed code"); return; }
    if (hf->hook_ex(self, game + 0x6ABDB0, (void*)Detour, (void**)&g_orig, 0) || !g_orig)
    { g_ready = -1; g_orig = NULL; Log("REFUSED: ActivateStratagemBeacon could not be hooked"); return; }
    g_ready = 1;
    Log("ready: ActivateStratagemBeacon hooked; shift %.0f m %s, hold %.1f s", s_shift, kShift[s_shiftMode], kHold[s_hold]);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    Log("Fire Solution Probe " VERSION " (research: can every stratagem be sent somewhere else?)");
    {
        char path[1024], line[256];
        snprintf(path, sizeof path, "%s\\fire-solution-probe.ini", api->mod_folder(mod));
        FILE* f = fopen(path, "r");
        if (f)
        {
            while (fgets(line, sizeof line, f))
            {
                float v;
                if (sscanf(line, " shift = %f", &v) == 1 && v >= 0 && v <= 500) s_shift = v;
            }
            fclose(f);
        }
        Log("settings: %s %s: shift %.0f m", f ? "read" : "no", path, s_shift);
    }
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (api->on(mod, HF_EVENT_ENTITIES_READY, OnEntitiesReady, NULL)) Log("entities-ready is unavailable: the eagles are not read");
    if (!api->on_game_thread(mod, Tick, NULL)) { Log("the game thread could not be hooked"); return 1; }
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) ||
        !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnLand, NULL, 0))
        Log("some events are unavailable");
    return 0;
}
