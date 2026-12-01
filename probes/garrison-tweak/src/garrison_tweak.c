/* Garrison Tweak (yui.garrison-tweak): a test, not for release.
 *
 * The game spawns an objective's or outpost's guards when a player comes near (Spawn Census 0.1.0: groups of 2-15 at
 * fixed spots next to structures, the types rolled again each time the spot spawns, removed when the player leaves).
 * Every entity spawns through game.dll+0xFDC140 (root, entity, resource, settings; the 64-byte pose at settings+8,
 * its translation at +0x30). This mod hooks it and, for those guard groups, changes the pose before the spawn:
 * spread out, turned around the group's spot, shifted, or set on a ring (garrison-tweak.ini), with the height taken
 * from the ground at the new place (the game's raycast, as the kit mods use it). It can also swap every Nth of them
 * for another enemy type of the same faction once that type has spawned in the mission, and, while max_alive of that
 * type are alive, for the types of then_to in turn (under then_max_alive), then for last_to (under last_max_alive).
 *
 * A guard is: an enemy (HD2Runtime's catalogue) of the Terminids, Automatons or Illuminate, not a turret, cannon,
 * emplacement, fabricator or dropship, spawned on the ground (the ground found within 3 m of its pose: a dropship's
 * cargo spawns 8-30 m above where it lands), after the first 5 s of the mission (the map's static defences). Members of
 * one group: guards spawned within 3 s and 45 m of the group's first. Game build 25480438 only. */
#include <math.h>
#include <stddef.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "garrison_enemies.h"

static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_gameDll, g_exe;
static int g_readsOk = -1;

static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x800000000000) && n <= UINT64_C(0x800000000000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && g_hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && AddressOk(v, 1) ? v : 0; }
static int ReadsOk(void)
{
    if (g_readsOk >= 0) return g_readsOk;
    const char* build = g_hf->build_id ? g_hf->build_id() : NULL;
    g_gameDll = g_hf->module_base("game.dll", NULL);
    g_exe = g_hf->module_base("helldivers2.exe", NULL);
    g_readsOk = build && !strcmp(build, "25480438") && g_gameDll && g_exe;
    return g_readsOk;
}

/* ---- settings (shipped garrison-tweak.ini, read once) ----------------------------------------------------------------- */
static int s_mode = 1, s_swapEvery, s_swapCap, s_maxAlive = 12, s_swapDrops;
static float s_spread = 2.0f, s_shift = 15, s_ring = 8, s_maxStep = 4;
static uint64_t s_swapTo = 0x9647B00CC3A9D36Full;
/* the swap tiers: 0 swap_to (max_alive), 1 then_to in turn (then_max_alive), 2 last_to in turn (last_max_alive); a tier
 * is drawn from only while every tier before it has its cap alive */
#define GT_TIERS 3
#define GT_PER_TIER 4
typedef struct Tier { uint64_t to[GT_PER_TIER]; int count, max, next, capTold; } Tier;
static Tier g_tiers[GT_TIERS];
static int ParseList(const char* value, uint64_t* out)
{
    int n = 0;
    const char* c = value;
    while (*c && n < GT_PER_TIER)
    {
        char* end;
        uint64_t r = strtoull(c, &end, 16);
        if (end == c) break;
        if (r) out[n++] = r;
        c = *end == ',' ? end + 1 : end;
        if (*end != ',') break;
    }
    return n;
}
static void ReadSettings(void)
{
    char path[MAX_PATH], line[256];
    const char* folder = g_hf->mod_folder ? g_hf->mod_folder(g_mod) : NULL;
    if (!folder) return;
    snprintf(path, sizeof path, "%s\\garrison-tweak.ini", folder);
    FILE* f = fopen(path, "r");
    if (!f) { g_hf->log(g_mod, "garrison-tweak.ini not found: the defaults"); return; }
    while (fgets(line, sizeof line, f))
    {
        char key[64], value[128];
        if (line[0] == ';' || sscanf(line, " %63[a-z_] = %127s", key, value) != 2) continue;
        if (!strcmp(key, "mode")) s_mode = atoi(value);
        else if (!strcmp(key, "spread")) s_spread = (float)atof(value);
        else if (!strcmp(key, "shift")) s_shift = (float)atof(value);
        else if (!strcmp(key, "ring")) s_ring = (float)atof(value);
        else if (!strcmp(key, "max_step")) s_maxStep = (float)atof(value);
        else if (!strcmp(key, "swap_every")) s_swapEvery = atoi(value);
        else if (!strcmp(key, "swap_to")) s_swapTo = strtoull(value, NULL, 16);
        else if (!strcmp(key, "swap_max_per_group")) s_swapCap = atoi(value);
        else if (!strcmp(key, "max_alive")) s_maxAlive = atoi(value);
        else if (!strcmp(key, "swap_drops")) s_swapDrops = atoi(value) != 0;
        else if (!strcmp(key, "then_to")) g_tiers[1].count = ParseList(value, g_tiers[1].to);
        else if (!strcmp(key, "then_max_alive")) g_tiers[1].max = atoi(value);
        else if (!strcmp(key, "last_to")) g_tiers[2].count = ParseList(value, g_tiers[2].to);
        else if (!strcmp(key, "last_max_alive")) g_tiers[2].max = atoi(value);
    }
    fclose(f);
    if (s_mode < 0 || s_mode > 4) s_mode = 0;
    if (!(s_spread >= 0.2f && s_spread <= 6)) s_spread = 2;
    if (!(s_shift >= 0 && s_shift <= 60)) s_shift = 15;
    if (!(s_ring >= 2 && s_ring <= 40)) s_ring = 8;
    if (!(s_maxStep >= 0.5f && s_maxStep <= 20)) s_maxStep = 4;
    if (s_swapEvery < 0) s_swapEvery = 0;
    if (s_swapCap < 0) s_swapCap = 0;
    if (s_maxAlive < 0) s_maxAlive = 0;
    for (int t = 1; t < GT_TIERS; t++) if (g_tiers[t].max < 0) g_tiers[t].max = 0;
}
static void SetTier0(void)
{
    g_tiers[0].to[0] = s_swapTo;
    g_tiers[0].count = s_swapTo ? 1 : 0;
    g_tiers[0].max = s_maxAlive;
}
static int TierOf(uint64_t resource)
{
    for (int t = 0; t < GT_TIERS; t++)
        for (int i = 0; i < g_tiers[t].count; i++)
            if (g_tiers[t].to[i] == resource) return t;
    return -1;
}

static const GtEnemy* EnemyOf(uint64_t resource)
{
    size_t lo = 0, hi = sizeof g_enemies / sizeof g_enemies[0];
    while (lo < hi)
    {
        size_t mid = (lo + hi) / 2;
        if (g_enemies[mid].resource < resource) lo = mid + 1; else hi = mid;
    }
    return lo < sizeof g_enemies / sizeof g_enemies[0] && g_enemies[lo].resource == resource ? &g_enemies[lo] : NULL;
}

/* ---- the ground under a point (the game's raycast, helldivers2.exe+0x7F4590, as Ascalon and Lenna use it) ------------- */
typedef uint32_t (*WorldFn)(const void*);
typedef uint32_t (*RayFn)(uint32_t, const void*, const void*, float, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, void*, uint32_t);
static WorldFn g_worldId;
static RayFn g_raycast;
/* the surface under (x, y) nearest the height ref, from ref + 6 down to ref - 12 */
static int GroundAt(float x, float y, float ref, float* z)
{
    float top[3] = {x, y, ref + 6}, down[3] = {0, 0, -1}, len = 18;
    uintptr_t world = Pointer(g_gameDll + 0x346BFA0);
    if (!world || !g_raycast || !g_worldId) return 0;
    uint32_t id = g_worldId((const void*)world);
    if (id >= 4) return 0;
    uint8_t hits[16 * 44];
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, top, down, len, 2, 1, 0, 0x80000009u, 0, hits, 16);
    if (n > 16) return 0;
    int found = 0;
    float best = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        float d;
        memcpy(&d, hits + 44u * i + 24, 4);
        if (!isfinite(d) || d < 0.02f || d > len) continue;
        float h = top[2] - d;
        if (!found || fabsf(h - ref) < fabsf(best - ref)) best = h, found = 1;
    }
    if (found) *z = best;
    return found;
}

/* ---- the groups ----------------------------------------------------------------------------------------------------- */
static atomic_int g_inMission, g_on = 1;
static ULONGLONG g_missionStart;
static double Now(void) { return (double)(GetTickCount64() - g_missionStart) / 1000.0; }
typedef struct Group { float spot[3]; double at; uint32_t members, moved, kept, swapped; uint32_t seed; } Group;
static Group g_group;
static int g_groups, g_told;
static uint32_t g_guards;
static int g_waitTold;
static uint32_t g_swappedTo[GT_TIERS];
static uint32_t g_drops, g_dropsSwapped;   /* swap_to's packages load with every mission of its faction (SDK 17): no wait */
static uint64_t g_seen[256];
static int g_seenCount;
static void Seen(uint64_t r)
{
    for (int i = 0; i < g_seenCount; i++) if (g_seen[i] == r) return;
    if (g_seenCount < 256) g_seen[g_seenCount++] = r;
}
static int WasSeen(uint64_t r)
{
    for (int i = 0; i < g_seenCount; i++) if (g_seen[i] == r) return 1;
    return 0;
}
static uint32_t SpotSeed(const float p[3])
{
    uint32_t h = 2166136261u;
    int32_t v[2] = {(int32_t)floorf(p[0]), (int32_t)floorf(p[1])};
    for (int i = 0; i < 8; i++) { h ^= ((const uint8_t*)v)[i]; h *= 16777619u; }
    return h;
}
static void CloseGroup(void)
{
    if (!g_group.members) return;
    if (g_told < 80)
    {
        g_told++;
        g_hf->log(g_mod, "group at (%.0f, %.0f, %.0f), %.0f s: %u guard(s), %u moved, %u kept (no ground there), %u swapped",
                  g_group.spot[0], g_group.spot[1], g_group.spot[2], g_group.at, g_group.members, g_group.moved, g_group.kept, g_group.swapped);
    }
    memset(&g_group, 0, sizeof g_group);
}

/* the new place of member k of the group (k = 0 is the spot) */
static void Arrange(const float p[3], uint32_t k, float out[3])
{
    const float* c = g_group.spot;
    float dx = p[0] - c[0], dy = p[1] - c[1];
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
    float a = (float)(g_group.seed % 3600) / 10.0f * 3.14159265f / 180.0f;
    switch (s_mode)
    {
    case 1: out[0] = c[0] + dx * s_spread; out[1] = c[1] + dy * s_spread; break;
    case 2:
    {
        float turn = (60 + (float)(g_group.seed % 241)) * 3.14159265f / 180.0f, cs = cosf(turn), sn = sinf(turn);
        out[0] = c[0] + dx * cs - dy * sn; out[1] = c[1] + dx * sn + dy * cs;
        break;
    }
    case 3: out[0] = p[0] + cosf(a) * s_shift; out[1] = p[1] + sinf(a) * s_shift; break;
    case 4:
    {
        float g = a + (float)k * 2.39996323f;   /* the golden angle: even for any count */
        out[0] = c[0] + cosf(g) * s_ring; out[1] = c[1] + sinf(g) * s_ring;
        break;
    }
    }
}

/* ---- swap_to alive: the game's own and the swapped, counted from spawn to unspawn ------------------------------------ */
/* 20 to 25 Factory Striders alive near the player crashed the game at helldivers2.exe+0xEBE430 (a read of 0x60), on
 * 0.4.0-beta and on dev alike: an engine limit of heavy units, so the swaps stop at max_alive. */
static SRWLOCK g_aliveLock = SRWLOCK_INIT;
static uint32_t g_alive[512];
static uint8_t g_aliveTier[512];
static int g_aliveCount;
static void AliveAdd(uint32_t entity, int tier)
{
    if (tier < 0) return;
    AcquireSRWLockExclusive(&g_aliveLock);
    if (g_aliveCount < 512) { g_aliveTier[g_aliveCount] = (uint8_t)tier; g_alive[g_aliveCount++] = entity; }
    ReleaseSRWLockExclusive(&g_aliveLock);
}
/* the tier the entity was counted in, or -1 */
static int AliveRemove(uint32_t entity)
{
    int tier = -1;
    AcquireSRWLockExclusive(&g_aliveLock);
    for (int i = 0; i < g_aliveCount; i++)
        if (g_alive[i] == entity)
        {
            tier = g_aliveTier[i];
            g_aliveCount--;
            g_alive[i] = g_alive[g_aliveCount];
            g_aliveTier[i] = g_aliveTier[g_aliveCount];
            break;
        }
    ReleaseSRWLockExclusive(&g_aliveLock);
    return tier;
}
static int AliveCount(int tier)
{
    int n = 0;
    AcquireSRWLockShared(&g_aliveLock);
    for (int i = 0; i < g_aliveCount; i++) n += g_aliveTier[i] == tier;
    ReleaseSRWLockShared(&g_aliveLock);
    return n;
}
static const char* const g_tierNames[GT_TIERS] = {"swap_to", "then_to", "last_to"};

typedef void (*UnspawnFn)(uintptr_t root, uint32_t entity);
static UnspawnFn g_unspawn;
static void UnspawnDetour(uintptr_t root, uint32_t entity)
{
    int t = AliveRemove(entity);
    if (t >= 0 && g_tiers[t].capTold == 1 && g_tiers[t].max && AliveCount(t) < g_tiers[t].max)
    {
        g_tiers[t].capTold = 2;
        g_hf->log(g_mod, "swap: below %d of %s alive again: swapping to it", g_tiers[t].max, g_tierNames[t]);
    }
    g_unspawn(root, entity);
}

/* ---- swap_to loaded from the start (SDK 17): a roster row of its own that no squad draws (every weight 0), marked
 * HF_ENEMY_ALWAYS_LOADED, so every mission of its faction loads its packages. Older HellForge: the swaps wait for the
 * game's own first swap_to of the mission. --------------------------------------------------------------------------- */
static int to_faction_matches(uint64_t resource)
{
    const GtEnemy *from = EnemyOf(resource), *to = EnemyOf(s_swapTo);
    return from && to && from->faction == to->faction;
}
static uint64_t g_preloaded[GT_TIERS * GT_PER_TIER];
static int g_preloadedCount;
#ifdef HF_ENEMY_ALWAYS_LOADED
static void PreloadOne(uint64_t type)
{
    static char names[GT_TIERS * GT_PER_TIER][64];
    const GtEnemy* to = EnemyOf(type);
    if (!to || !to->faction || g_preloadedCount >= GT_TIERS * GT_PER_TIER) return;
    for (int i = 0; i < g_preloadedCount; i++) if (g_preloaded[i] == type) return;
    static const uint32_t factions[] = {0, HF_ENEMY_TERMINIDS, HF_ENEMY_AUTOMATONS, HF_ENEMY_ILLUMINATE};
    char* name = names[g_preloadedCount];
    snprintf(name, sizeof names[0], "yui/garrison_tweak/loaded_%016llx", (unsigned long long)type);
    HfEnemy row = {sizeof row};
    row.factions = factions[to->faction];
    row.name = name;
    row.unit = type;
    row.group = "yui_garrison_tweak_loaded";   /* a group of its own, which no squad draws */
    /* add_enemy needs a weight; no squad draws the group, so it never spawns from here. A director tag that is never on
     * kept the mission from loading its packages too (0.2.4: the first swapped Factory Strider crashed in Wwise). */
    row.weight = 1;
    for (int i = 0; i < HF_ENEMY_LEVELS; i++) row.weights[i] = 1;
    row.flags = HF_ENEMY_ALWAYS_LOADED;
    if (g_hf->add_enemy(g_mod, &row) == 0)
    {
        g_preloaded[g_preloadedCount++] = type;
        g_hf->log(g_mod, "swap: %016llX's packages load with every mission of its faction", (unsigned long long)type);
    }
    else g_hf->log(g_mod, "swap: %016llX could not be loaded ahead (the log above says why): waiting for the game's own", (unsigned long long)type);
}
#endif
static void Preload(void)
{
#ifdef HF_ENEMY_ALWAYS_LOADED
    if (!s_swapEvery || g_hf->version < 17 ||
        g_hf->size < offsetof(HfApi, add_enemy) + sizeof g_hf->add_enemy || !g_hf->add_enemy)
        return;
    for (int t = 0; t < GT_TIERS; t++)
        for (int i = 0; i < g_tiers[t].count; i++) PreloadOne(g_tiers[t].to[i]);
#endif
}
/* the types loaded ahead count as seen from the first guard of their faction on */
static void SeePreloaded(uint8_t faction)
{
    for (int i = 0; i < g_preloadedCount; i++)
    {
        const GtEnemy* to = EnemyOf(g_preloaded[i]);
        if (to && to->faction == faction && !WasSeen(g_preloaded[i])) Seen(g_preloaded[i]);
    }
}

/* what the next swap of an enemy of this faction spawns as: swap_to while fewer than max_alive of it are alive, else
 * the types of then_to in turn (each loaded in this mission) while fewer than then_max_alive of them are, else last_to's
 * likewise; a tier none of whose types has loaded in this mission is passed over like a full one; 0: none */
static uint64_t PickSwap(uint8_t faction, uint64_t resource)
{
    for (int t = 0; t < GT_TIERS; t++)
    {
        Tier* tier = &g_tiers[t];
        if (!tier->count) continue;
        int loaded = 0;
        for (int i = 0; i < tier->count; i++)
        {
            const GtEnemy* to = EnemyOf(tier->to[i]);
            loaded += to && to->faction == faction && WasSeen(tier->to[i]);
        }
        if (!loaded) continue;   /* not loaded in this mission (yet): the next tier, as when it is full */
        if (tier->max && AliveCount(t) >= tier->max)
        {
            if (tier->capTold != 1)
            {
                tier->capTold = 1;
                g_hf->log(g_mod, "swap: %d of %s alive (its cap): %s", AliveCount(t), g_tierNames[t],
                          t + 1 < GT_TIERS ? "the next tier while it is full" : "guards keep their own type until one is gone");
            }
            continue;
        }
        for (int k = 0; k < tier->count; k++)
        {
            int i = (tier->next + k) % tier->count;
            const GtEnemy* to = EnemyOf(tier->to[i]);
            if (!to || to->faction != faction || !WasSeen(tier->to[i]) || tier->to[i] == resource) continue;
            tier->next = (i + 1) % tier->count;
            return tier->to[i];
        }
    }
    return 0;
}

/* a pose 7 m or more above the ground under it, or over none: a dropship's cargo (8-30 m up), not a guard on a ledge */
static int Airborne(const uint8_t* settings)
{
    float p[3], ground;
    if (!ReadAt((uintptr_t)settings + 0x38, p, 12) || !isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2])) return 0;
    if (!GroundAt(p[0], p[1] , p[2] - 4, &ground)) return 1;
    return p[2] - ground >= 7;
}

/* ---- the spawn hook ------------------------------------------------------------------------------------------------- */
typedef void (*SpawnFn)(uintptr_t root, uint32_t entity, uint64_t resource, uint8_t* settings);
static SpawnFn g_spawn;
static void SpawnDetour(uintptr_t root, uint32_t entity, uint64_t resource, uint8_t* settings)
{
    if (!atomic_load(&g_inMission) || !settings) { g_spawn(root, entity, resource, settings); return; }
    int ownTier = TierOf(resource);
    AliveAdd(entity, ownTier);
    const GtEnemy* e = EnemyOf(resource);
    if (e && !WasSeen(resource))
    {
        Seen(resource);
        if (ownTier >= 0 && s_swapEvery) g_hf->log(g_mod, "swap: %016llX (%s) spawned by the game at %.0f s: its assets are loaded", (unsigned long long)resource, g_tierNames[ownTier], Now());
    }
    float p[3], ground;
    int guard = e && !e->fixed && e->faction && atomic_load(&g_on) && s_mode && Now() >= 5 &&
                ReadAt((uintptr_t)settings + 0x38, p, 12) && isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]) &&
                GroundAt(p[0], p[1], p[2], &ground) && fabsf(ground - p[2]) < 3;
    if (!guard)
    {
        /* swap_drops: an enemy spawned above the ground (a dropship's cargo, 8-30 m up) after the first 5 s */
        uint64_t dropAs = resource, pick;
        if (s_swapDrops && e && !e->fixed && e->faction && atomic_load(&g_on) && Now() >= 5 && s_swapEvery &&
            ownTier < 0 && to_faction_matches(resource) && Airborne(settings) &&
            ++g_drops % (uint32_t)s_swapEvery == 0 && (pick = PickSwap(e->faction, resource)) != 0)
        {
            dropAs = pick;
            g_dropsSwapped++;
            AliveRemove(entity);
            AliveAdd(entity, TierOf(pick));
            if (g_dropsSwapped <= 20 || g_dropsSwapped % 20 == 0) g_hf->log(g_mod, "drop: %016llX swapped to %016llX (%u so far)", (unsigned long long)resource, (unsigned long long)pick, g_dropsSwapped);
        }
        g_spawn(root, entity, dropAs, settings);
        return;
    }
    if (ownTier >= 0) AliveRemove(entity);   /* counted again below, as what it spawns as */

    double t = Now();
    if (!g_group.members || t - g_group.at > 3 || hypotf(p[0] - g_group.spot[0], p[1] - g_group.spot[1]) > 45)
    {
        CloseGroup();
        memcpy(g_group.spot, p, sizeof p);
        g_group.seed = SpotSeed(p);
        g_groups++;
    }
    g_group.at = t;
    uint32_t k = g_group.members++;
    float q[3], z;
    Arrange(p, k, q);
    if ((q[0] != p[0] || q[1] != p[1]) && GroundAt(q[0], q[1], p[2], &z) && fabsf(z - p[2]) <= s_maxStep)
    {
        q[2] = z + 0.05f;
        memcpy(settings + 0x38, q, sizeof q);
        g_group.moved++;
    }
    else if (q[0] != p[0] || q[1] != p[1]) g_group.kept++;

    uint64_t spawnAs = resource;
    g_guards++;
    SeePreloaded(e->faction);
    if (s_swapEvery > 0 && g_guards % (uint32_t)s_swapEvery == 0 && ownTier < 0 && (!s_swapCap || g_group.swapped < (uint32_t)s_swapCap))
    {
        const GtEnemy* to = EnemyOf(s_swapTo);
        uint64_t pick = PickSwap(e->faction, resource);
        if (pick) { spawnAs = pick; g_group.swapped++; g_swappedTo[TierOf(pick)]++; }
        else if (to && to->faction == e->faction && !WasSeen(s_swapTo) && !g_waitTold) { g_waitTold = 1; g_hf->log(g_mod, "swap: waiting for the first %016llX of this mission (its assets loaded) before swapping", (unsigned long long)s_swapTo); }
    }
    AliveAdd(entity, TierOf(spawnAs));
    g_spawn(root, entity, spawnAs, settings);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)dt; (void)user;
    int now = g_hf->game_state(g_mod) == HF_STATE_MISSION;
    int was = atomic_load(&g_inMission);
    if (now && !was)
    {
        g_missionStart = GetTickCount64();
        memset(&g_group, 0, sizeof g_group);
        g_groups = 0; g_guards = 0; g_seenCount = 0; g_waitTold = 0; g_drops = 0; g_dropsSwapped = 0;
        for (int t = 0; t < GT_TIERS; t++) { g_tiers[t].capTold = 0; g_tiers[t].next = 0; g_swappedTo[t] = 0; }
        AcquireSRWLockExclusive(&g_aliveLock);
        g_aliveCount = 0;
        ReleaseSRWLockExclusive(&g_aliveLock);
        atomic_store(&g_inMission, 1);
        g_hf->log(g_mod, "mission: guard groups %s (mode %d)", atomic_load(&g_on) ? "rearranged" : "left alone (F11)", s_mode);
    }
    if (!now && was)
    {
        atomic_store(&g_inMission, 0);
        CloseGroup();
        g_hf->log(g_mod, "mission over: %d group(s), %u guard(s); swapped to swap_to %u, then_to %u, last_to %u", g_groups, g_guards,
                  g_swappedTo[0], g_swappedTo[1], g_swappedTo[2]);
    }
    if (now && g_group.members && Now() - g_group.at > 3) CloseGroup();
    static int f11;
    int down = (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
    if (down && !f11 && now)
    {
        atomic_store(&g_on, !atomic_load(&g_on));
        g_hf->log(g_mod, "F11: guard groups %s from now on", atomic_load(&g_on) ? "rearranged" : "left alone");
    }
    f11 = down;
}

/* game.dll is hooked once it is loaded: in newer HellForge the mods start before it (HF_EVENT_GAME_LOADED, at once
 * when it already is). */
static void Start(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = g_hf;
    (void)event; (void)user;
    if (hf->version < 13 || !ReadsOk()) { hf->log(mod, "Garrison Tweak needs game build 25480438: off"); return; }
    if (!hf->code_matches(g_gameDll + 0xFDC140, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 48 83 EC 30 4C 8B A1 20 F8 F3 00 48 8B F1") ||
        !hf->code_matches(g_gameDll + 0xFDC310, "48 89 5C 24 08 57 48 83 EC 30 3B 15 ?? ?? ?? ?? 8B DA 48 8B F9 0F 84") ||
        !hf->code_matches(g_exe + 0x79F860, "33 c0 4c 8d 05 c7 b2 01 02 0f 1f 80 00 00 00 00 49 39 0c c0 74 0c ff c0 83 f8 04 75 f3") ||
        !hf->code_matches(g_exe + 0x7F4590, "48 8b c4 f3 0f 11 58 20 89 48 08 55 53 56 57 41 54 41 55 41 56 41 57 48"))
    {
        hf->log(mod, "the spawn function or the raycast is not the reviewed code: off");
        return;
    }
    g_worldId = (WorldFn)(g_exe + 0x79F860);
    g_raycast = (RayFn)(g_exe + 0x7F4590);
    if (hf->hook(mod, g_gameDll + 0xFDC140, (void*)SpawnDetour, (void**)&g_spawn) ||
        hf->hook(mod, g_gameDll + 0xFDC310, (void*)UnspawnDetour, (void**)&g_unspawn)) { hf->log(mod, "a hook did not take: off"); return; }
    if (!hf->on_game_thread(mod, Tick, NULL)) { hf->log(mod, "the game thread is unavailable: off"); return; }
    const char* modes[] = {"off", "spread", "turn", "shift", "ring"};
    hf->log(mod, "Garrison Tweak 0.2.8: %s (spread %.1f, shift %.0f m, ring %.0f m, max step %.1f m); swap every %d to %016llX, at most %d a group, %d alive (0: no cap), drops %s; F11 toggles",
            modes[s_mode], (double)s_spread, (double)s_shift, (double)s_ring, (double)s_maxStep, s_swapEvery, (unsigned long long)s_swapTo, s_swapCap, s_maxAlive, s_swapDrops ? "too" : "not");
    for (int t = 1; t < GT_TIERS; t++)
        if (g_tiers[t].count)
        {
            char list[GT_PER_TIER * 18 + 1] = "";
            for (int i = 0; i < g_tiers[t].count; i++)
                snprintf(list + strlen(list), sizeof list - strlen(list), "%s%016llX", i ? "," : "", (unsigned long long)g_tiers[t].to[i]);
            hf->log(mod, "%s (while every tier before it is full): %s in turn, at most %d alive (0: no cap)", g_tierNames[t], list, g_tiers[t].max);
        }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    if (hf->version < 13) { hf->log(mod, "Garrison Tweak needs mod SDK 13: off"); return 1; }
    ReadSettings();
    SetTier0();
    Preload();   /* add_enemy is only taken here, in hellforge_mod_init */
    if (hf->on(mod, HF_EVENT_GAME_LOADED, Start, NULL)) { hf->log(mod, "game.dll never loads here: off"); return 1; }
    return 0;
}
