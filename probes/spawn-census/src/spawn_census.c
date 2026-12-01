/* Spawn Census (yui.spawn-census): research, not for release. Changes nothing in the game.
 *
 * For working out how an objective's garrison is placed: every entity the game spawns or removes during a mission is
 * written to spawn-census-<n>.tsv in the session's logs folder, with what it is (its entity resource), where (the
 * spawn settings' pose, then where it actually stands a second later), when (seconds into the mission) and how far
 * from this machine's Helldiver. Also: the Helldiver's path every 2 s, the mission's objectives (resource and status)
 * now and then, and a marker line on F11. At mission end the mod log gets the 40 most spawned resources.
 *
 * Game build 25480438 only. The spawn and unspawn functions are hooked with pass-through detours (game.dll+0xFDC140:
 * root, entity, resource, settings, the 64-byte pose at settings+8 with its translation at +0x30; +0xFDC310: root,
 * entity). Positions from the entity descriptors and scene graph (Helldiver Survival Rework's research, MIT); the
 * objective list from Annoying Modifier Counterplay's research ([game+0x3326DA0]: count +0x24, handles [+0x50],
 * states [+0x68] at 0x64 each, status +0x20). */
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_gameDll, g_exe;
static int g_readsOk = -1;

static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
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
/* An entity's descriptor: its resource (+0), entity (+8), unit (+12) */
static int Descriptor(uint32_t entity, uint8_t out[24])
{
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    uintptr_t root = Pointer(g_gameDll + 0x346BF98);
    uint32_t index;
    if (!root || !Lookup(root + 0xF1AEB0, entity, 1048576, &index) || index >= 262144) return 0;
    return ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity;
}
/* A unit's root position in its scene graph (64-byte matrices, translation at +0x30) */
static int UnitRoot(uint32_t unit, float out[3])
{
    uintptr_t registry = Pointer(g_exe + 0x1A100F0), generations, objects, object, nodes;
    uint32_t count, id, slot = unit & 0x3FFFFF;
    uint8_t generation;
    if (!registry || !ReadAt(registry + 0x98, &count, 4) || count > 0x400000 || slot >= count ||
        !(generations = Pointer(registry + 0xA0)) || !ReadAt(generations + slot, &generation, 1) || generation != (uint8_t)(unit >> 22) ||
        !(objects = Pointer(registry + 0x88)) || !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 8, &id, 4) || id != unit ||
        !ReadAt(object + 0x70, &count, 4) || count == 0 || count > 4096 || !(nodes = Pointer(object + 0x88)))
        return 0;
    if (!ReadAt(nodes + 48, out, 12)) return 0;
    for (int i = 0; i < 3; i++) if (!isfinite(out[i]) || fabsf(out[i]) > 100000) return 0;
    return 1;
}
static int EntityPosition(uint32_t entity, float out[3])
{
    uint8_t d[24];
    return ReadsOk() && Descriptor(entity, d) && Word(d + 12) && UnitRoot(Word(d + 12), out);
}

/* ---- the census file ------------------------------------------------------------------------------------------------ */
static SRWLOCK g_lock = SRWLOCK_INIT;
static FILE* g_file;
static int g_missionNo;
static ULONGLONG g_missionStart;
static atomic_int g_inMission;
static atomic_uint g_avatar;
static float g_player[3];
static int g_playerOk;

static double Now(void) { return (double)(GetTickCount64() - g_missionStart) / 1000.0; }
static float Distance(const float a[3]) { if (!g_playerOk) return -1; float x = a[0] - g_player[0], y = a[1] - g_player[1], z = a[2] - g_player[2]; return sqrtf(x * x + y * y + z * z); }
/* one line: seconds, kind, entity, resource, x, y, z, metres from the Helldiver, extra */
static void Line(const char* kind, uint32_t entity, uint64_t resource, const float* at, const char* extra)
{
    AcquireSRWLockExclusive(&g_lock);
    if (g_file)
    {
        if (at) fprintf(g_file, "%.2f\t%s\t%u\t%016llX\t%.2f\t%.2f\t%.2f\t%.1f\t%s\n", Now(), kind, entity, (unsigned long long)resource,
                        at[0], at[1], at[2], Distance(at), extra ? extra : "");
        else fprintf(g_file, "%.2f\t%s\t%u\t%016llX\t\t\t\t\t%s\n", Now(), kind, entity, (unsigned long long)resource, extra ? extra : "");
    }
    ReleaseSRWLockExclusive(&g_lock);
}

/* the entities spawned this mission: what they are, when, whether their real position was sampled */
#define TRACK 65536
typedef struct Tracked { uint32_t entity; uint32_t sampled; uint64_t resource; double at; } Tracked;
static Tracked g_track[TRACK];
static uint32_t g_trackCount, g_unsampled;   /* g_unsampled: the first entry not yet sampled */
typedef struct Tally { uint64_t resource; uint32_t spawned, removed; } Tally;
#define TALLY 2048
static Tally g_tally[TALLY];
static uint32_t g_tallies;
static Tally* TallyOf(uint64_t resource)
{
    for (uint32_t i = 0; i < g_tallies; i++) if (g_tally[i].resource == resource) return &g_tally[i];
    if (g_tallies >= TALLY) return NULL;
    g_tally[g_tallies].resource = resource;
    return &g_tally[g_tallies++];
}
static Tracked* Find(uint32_t entity)
{
    for (uint32_t i = g_trackCount; i-- > 0;) if (g_track[i].entity == entity) return &g_track[i];
    return NULL;
}

static void Open(void)
{
    AcquireSRWLockExclusive(&g_lock);
    if (g_file) fclose(g_file);
    g_file = NULL;
    char path[MAX_PATH];
    const char* folder = g_hf->logs_folder ? g_hf->logs_folder(g_mod) : NULL;
    g_missionNo++;
    if (folder) { snprintf(path, sizeof path, "%s\\spawn-census-%d.tsv", folder, g_missionNo); g_file = fopen(path, "w"); }
    g_missionStart = GetTickCount64();
    g_trackCount = g_unsampled = 0;
    g_tallies = 0;
    if (g_file) fprintf(g_file, "seconds\tkind\tentity\tresource\tx\ty\tz\tfrom_you_m\textra\n");
    ReleaseSRWLockExclusive(&g_lock);
    g_hf->log(g_mod, "mission %d: census to %s", g_missionNo, g_file ? path : "(the file did not open)");
}
static int TallyOrder(const void* a, const void* b)
{
    const Tally *x = a, *y = b;
    return (int)y->spawned - (int)x->spawned;
}
static void Close(void)
{
    AcquireSRWLockExclusive(&g_lock);
    if (g_file) { fclose(g_file); g_file = NULL; }
    qsort(g_tally, g_tallies, sizeof g_tally[0], TallyOrder);
    uint32_t n = g_tallies < 40 ? g_tallies : 40, total = 0;
    for (uint32_t i = 0; i < g_tallies; i++) total += g_tally[i].spawned;
    ReleaseSRWLockExclusive(&g_lock);
    g_hf->log(g_mod, "mission %d over: %u spawns of %u kinds; the most spawned:", g_missionNo, total, g_tallies);
    for (uint32_t i = 0; i < n; i++)
        g_hf->log(g_mod, "  %016llX spawned %u, removed %u", (unsigned long long)g_tally[i].resource, g_tally[i].spawned, g_tally[i].removed);
}

/* ---- the hooks ------------------------------------------------------------------------------------------------------ */
typedef void (*SpawnFn)(uintptr_t root, uint32_t entity, uint64_t resource, uint8_t* settings);
typedef void (*UnspawnFn)(uintptr_t root, uint32_t entity);
static SpawnFn g_spawn;
static UnspawnFn g_unspawn;

static void SpawnDetour(uintptr_t root, uint32_t entity, uint64_t resource, uint8_t* settings)
{
    if (atomic_load(&g_inMission))
    {
        float at[3];
        int posed = settings && ReadAt((uintptr_t)settings + 0x38, at, 12) && isfinite(at[0]) && isfinite(at[1]) && isfinite(at[2]) &&
                    fabsf(at[0]) < 100000 && fabsf(at[1]) < 100000 && fabsf(at[2]) < 100000;
        uint32_t owner = 0;
        uintptr_t block = settings ? Pointer((uintptr_t)settings + 0x48) : 0;
        if (block) ReadAt(block + 0x18, &owner, 4);
        char extra[32];
        snprintf(extra, sizeof extra, "owner %u", owner);
        Line("spawn", entity, resource, posed ? at : NULL, extra);
        AcquireSRWLockExclusive(&g_lock);
        if (g_trackCount < TRACK) g_track[g_trackCount++] = (Tracked){entity, 0, resource, Now()};
        Tally* t = TallyOf(resource);
        if (t) t->spawned++;
        ReleaseSRWLockExclusive(&g_lock);
    }
    g_spawn(root, entity, resource, settings);
}
static void UnspawnDetour(uintptr_t root, uint32_t entity)
{
    if (atomic_load(&g_inMission))
    {
        float at[3];
        int known = EntityPosition(entity, at);
        AcquireSRWLockExclusive(&g_lock);
        Tracked* tr = Find(entity);
        uint64_t resource = tr ? tr->resource : 0;
        Tally* t = tr ? TallyOf(resource) : NULL;
        if (t) t->removed++;
        ReleaseSRWLockExclusive(&g_lock);
        if (!tr)
        {
            uint8_t d[24];
            if (ReadsOk() && Descriptor(entity, d)) resource = Quad(d);
        }
        Line("unspawn", entity, resource, known ? at : NULL, tr ? "" : "spawned before the census");
    }
    g_unspawn(root, entity);
}

/* ---- the game thread: the Helldiver's path, real positions a second after spawn, objectives, F11 ------------------- */
static double g_nextPlayer, g_nextObjectives;
static void Objectives(void)
{
    uintptr_t list = Pointer(g_gameDll + 0x3326DA0), handles, states;
    uint32_t count = 0;
    if (!list || !ReadAt(list + 0x24, &count, 4) || !count || count > 1024 || !(handles = Pointer(list + 0x50)) || !(states = Pointer(list + 0x68)))
    {
        Line("objectives", 0, 0, NULL, "no objective list");
        return;
    }
    for (uint32_t i = 0; i < count && i < 64; i++)
    {
        uintptr_t handle = Pointer(handles + 8u * i);
        uint64_t resource = 0;
        uint32_t status = 0;
        if (handle) ReadAt(handle, &resource, 8);
        ReadAt(states + 0x64u * i + 0x20, &status, 4);
        char extra[48];
        snprintf(extra, sizeof extra, "objective %u of %u, status %u", i, count, status);
        Line("objective", 0, resource, NULL, extra);
    }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)dt; (void)user;
    int now = g_hf->game_state(g_mod) == HF_STATE_MISSION && ReadsOk();
    int was = atomic_load(&g_inMission);
    if (now && !was) { Open(); g_nextPlayer = 0; g_nextObjectives = 5; atomic_store(&g_inMission, 1); }
    if (!now && was) { atomic_store(&g_inMission, 0); Close(); }
    if (!now) return;
    double t = Now();
    float p[3];
    if (t >= g_nextPlayer)
    {
        g_nextPlayer = t + 2;
        uint32_t avatar = atomic_load(&g_avatar);
        AcquireSRWLockExclusive(&g_lock);
        g_playerOk = avatar && EntityPosition(avatar, g_player);
        ReleaseSRWLockExclusive(&g_lock);
        if (g_playerOk) Line("player", avatar, 0, g_player, "");
    }
    if (t >= g_nextObjectives) { g_nextObjectives = t < 30 ? 30 : t + 60; Objectives(); }
    /* where each entity actually stands a second after it spawned (the settings' pose can be a placeholder) */
    int budget = 300;
    while (g_unsampled < g_trackCount && budget > 0)
    {
        Tracked* tr = &g_track[g_unsampled];
        if (t - tr->at < 1.0) break;   /* in spawn order: the rest are younger */
        g_unsampled++;
        tr->sampled = 1;
        budget--;
        if (EntityPosition(tr->entity, p)) Line("placed", tr->entity, tr->resource, p, "");
    }
    static int f11;
    int down = (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
    if (down && !f11) { Line("marker", 0, 0, g_playerOk ? g_player : NULL, "F11"); g_hf->log(g_mod, "F11: marker at %.1f s", t); }
    f11 = down;
}

static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar) atomic_store(&g_avatar, w->avatar);
}

/* game.dll is hooked once it is loaded: in newer HellForge the mods start before it (HF_EVENT_GAME_LOADED, at once
 * when it already is). */
static void Start(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = g_hf;
    (void)event; (void)user;
    if (hf->version < 13 || !ReadsOk()) { hf->log(mod, "Spawn Census needs game build 25480438: off"); return; }
    if (!hf->code_matches(g_gameDll + 0xFDC140, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 48 83 EC 30 4C 8B A1 20 F8 F3 00 48 8B F1") ||
        !hf->code_matches(g_gameDll + 0xFDC310, "48 89 5C 24 08 57 48 83 EC 30 3B 15 ?? ?? ?? ?? 8B DA 48 8B F9 0F 84"))
    {
        hf->log(mod, "the spawn or unspawn function is not the reviewed code: off");
        return;
    }
    if (hf->hook(mod, g_gameDll + 0xFDC140, (void*)SpawnDetour, (void**)&g_spawn) ||
        hf->hook(mod, g_gameDll + 0xFDC310, (void*)UnspawnDetour, (void**)&g_unspawn))
    {
        hf->log(mod, "a hook did not take: off");
        return;
    }
    if (!hf->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) || !hf->on_game_thread(mod, Tick, NULL))
    {
        hf->log(mod, "events or the game thread unavailable: off");
        return;
    }
    hf->log(mod, "Spawn Census 0.1.1: each mission's spawns go to spawn-census-<n>.tsv in this session's logs folder; F11 marks a moment");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    if (hf->version < 13) { hf->log(mod, "Spawn Census needs mod SDK 13: off"); return 1; }
    if (hf->on(mod, HF_EVENT_GAME_LOADED, Start, NULL)) { hf->log(mod, "game.dll never loads here: off"); return 1; }
    return 0;
}
