/* LIDAR Probe (yui.lidar-probe): research for Fire Solution's measuring equipment (Yui: the lidar station alone on
 * difficulty 9 and 10, and a mobile lidar a Helldiver can bring by stratagem).
 *
 * 1. Every LIDAR STATION (HF_ENTITY_LIDAR_STATION) and SEAF Mobile Radar spawned in a mission is logged with its place,
 *    then every 2 s how far the local Helldiver is from the nearest, and every entity spawned within 40 m of one (to find
 *    the objective's other parts: a terminal, a button) with what it is.
 * 2. Two test stratagems, by hellpod (copies of the FX-12 Shield Generator Relay's call-in):
 *      Mobile LIDAR (test)  RDLURD  drops a LIDAR STATION entity
 *      Mobile Radar (test)  RDLURU  drops a SEAF Mobile Radar entity
 *    whether either arrives, stands, and can be used is what this tests.
 * Nothing is changed in the game otherwise. */
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"

#define BUILD "25480438"
#define VERSION "0.3.1"
static const HfApi* hf;
static HfMod* self;
static uintptr_t game, exe;
static int g_ready;
static double g_now;
static unsigned g_lines;
#define Log(...) do { if (g_lines++ < 3000) hf->log(self, __VA_ARGS__); } while (0)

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
static uint8_t* (*g_recordFn)(uint32_t entity);
static int g_recordSeen, g_recordAsks;
static uint32_t UnitOf(uint32_t entity)
{
    uint8_t out[24];
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    if (!g_recordFn)
    {
        uintptr_t root = Pointer(game + 0x346BF98);
        uint32_t index;
        if (root && Lookup(root + 0xF1AEB0, entity, 1048576, &index) && index < 262144 &&
            ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity) { g_recordSeen = 1; return Word(out + 12); }
        if (g_recordSeen) return 0;
        if (g_recordAsks < 6 && hf->size >= offsetof(HfApi, function) + sizeof hf->function)
        {
            g_recordAsks++;
            g_recordFn = (uint8_t* (*)(uint32_t))hf->function(self, "EntityDescriptor");
        }
        if (!g_recordFn) return 0;
    }
    uint8_t* d = g_recordFn(entity);
    return d && ReadAt((uintptr_t)d, out, 24) && Word(out + 8) == entity ? Word(out + 12) : 0;
}


static HfFn_UnitWorldPose e_wpose;
static HfFn_WorldSpawnUnit e_spawn;
static HfFn_MainWorld e_world;
static HfFn_CanGetResource e_can;
#define UNIT_TYPE 0xE0A48D0BE9A7453FULL
#define WAGON_UNIT 0xA2FE5FC1E19F8F1EULL
/* 0.3.0 (Yui: a screen with a puzzle at the LIDAR, like the game's own terminals): the test call now loads the radar
 * station's stamp package and, 4 s after its beacon, asks the game for the station's relay alignment switch entity (the
 * objective's interactive part) at the beacon, as W's King of Hearts spawns entities. Does it show, can it be used, does
 * its own minigame run outside its objective? Its state is logged every 5 s. */
#define SWITCH_ENTITY 0x925158186B8FD952ULL
/* 0.3.1 (Yui: the console is a separate object; the agent read the station's stamp level): the console is the unit
 * generic_objective_terminal_01, always loaded (content/global_resources), with the station's marker right above it;
 * the LIDAR STATION entity is likely its interaction point. Set down: the terminal unit, and the LIDAR STATION entity at
 * the same spot. Does the terminal show, and does it give an interact prompt and its minigame? */
#define TERMINAL_UNIT 0x3468F975CF61A436ULL
#define STATION_ENTITY 0x6409A568CEB88B23ULL
static uint8_t g_context[0x8A0];
static uint32_t g_switch;
static double g_switchSay;
static uint32_t SpawnEntityAt(uint64_t res, const float at[3])
{
    HfFn_RequestEntitySpawn spawn = hf_fn_RequestEntitySpawn(self);
    uint32_t out = 0;
    if (!spawn) { Log("RequestEntitySpawn is not handed out"); return 0; }
    struct { uint32_t one, network; float pose[16]; void* context; uint64_t pad; } info;
    _Static_assert(sizeof info == 0x58, "the spawn record is 0x58 bytes");
    memset(&info, 0, sizeof info);
    memset(g_context, 0, sizeof g_context);
    info.one = 1;
    info.network = 0x7FFF;
    info.pose[0] = info.pose[5] = info.pose[10] = info.pose[15] = 1.0f;
    info.pose[12] = at[0]; info.pose[13] = at[1]; info.pose[14] = at[2];
    info.context = g_context;
    spawn(&out, res, &info);
    return out == UINT32_MAX ? 0 : out;
}   /* env_super_earth/military_base/scrap/radar_wagon (in stamp fc54494a4e3ccc25) */
static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static int PosOf(uint32_t entity, float out[3])
{
    uint32_t unit = UnitOf(entity);
    const float* p = unit && e_wpose ? e_wpose(unit, 0) : NULL;
    if (!p) return 0;
    out[0] = p[12]; out[1] = p[13]; out[2] = p[14];
    return 1;
}

/* ---- what spawned ---------------------------------------------------------------------------------------------------- */
#define QN 512
static struct { uint32_t entity; uint64_t res; } g_q[QN];
static atomic_uint g_qHead, g_qTail;
static atomic_uint g_avatar;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    unsigned h = atomic_load(&g_qHead);
    if (h - atomic_load(&g_qTail) >= QN) return;
    g_q[h % QN].entity = s->entity;
    g_q[h % QN].res = s->resource;
    atomic_store(&g_qHead, h + 1);
}
static void OnLand(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (p->local && p->entity) atomic_store(&g_avatar, p->entity);
}
/* 0.2.2 (Yui stood by both wagons, no reading: the player-spawn event gave no entity): the avatar from the weapon event
 * too, as Hat Probe has it */
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar) atomic_store(&g_avatar, w->avatar);
}
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    Log("stratagem type %u beacon at %.1f %.1f %.1f", s->type, (double)s->position[0], (double)s->position[1], (double)s->position[2]);
    extern uint32_t g_lidarTypeX;
    extern void QueueLidar(const float* p);
    if (s->type == g_lidarTypeX) QueueLidar(s->position);
}

#define NST 16
static struct { uint32_t entity; uint64_t res; float pos[3]; int placed; } g_st[NST];
static int g_nst;
static const char* Name(uint64_t r)
{
    return r == HF_ENTITY_LIDAR_STATION ? "LIDAR STATION" : r == HF_ENTITY_SEAF_MOBILE_RADAR ? "SEAF Mobile Radar" :
           r == HF_ENTITY_SEAF_MOBILE_RADAR_BUTTON ? "SEAF Mobile Radar Button" : NULL;
}
static uint32_t g_lidarType;
uint32_t g_lidarTypeX;
/* 0.2.0 (0.1.2: the station entities have no model of their own, the map's station is scenery from its stamp): the
 * Mobile LIDAR is an Orbital Illumination Flare's call-in (harmless; a flare over the spot) that loads the radar wagon's
 * stamp package, and 4 s after its beacon activates this mod spawns the radar wagon unit there. Standing within 6 m of
 * one for 5 s takes a LIDAR reading (logged; Fire Solution will read it). */
#define NLID 8
static struct { float pos[3]; double at; int state; uint32_t unit; double dwell; } g_lid[NLID];
static atomic_int g_nlid;
static CRITICAL_SECTION g_lidLock;
void QueueLidar(const float* p)
{
    EnterCriticalSection(&g_lidLock);
    int n = atomic_load(&g_nlid);
    if (n < NLID) { memcpy(g_lid[n].pos, p, 12); g_lid[n].at = g_now + 4; g_lid[n].state = 0; g_lid[n].unit = 0; g_lid[n].dwell = 0; atomic_store(&g_nlid, n + 1); }
    if (g_switch && g_now >= g_switchSay)
    {
        g_switchSay = g_now + 5;
        float p[3];
        uint32_t unit = UnitOf(g_switch);
        int at = PosOf(g_switch, p);
        if (at) Log("switch %08x: unit %08x at %.1f %.1f %.1f", g_switch, unit, (double)p[0], (double)p[1], (double)p[2]);
        else Log("switch %08x: no unit / gone", g_switch);
    }
    LeaveCriticalSection(&g_lidLock);
}
static void LidarTick(float dt)
{
    EnterCriticalSection(&g_lidLock);
    int n = atomic_load(&g_nlid);
    float me[3];
    int haveMe = PosOf(atomic_load(&g_avatar), me);
    for (int i = 0; i < n; i++)
    {
        if (g_lid[i].state == 0 && g_now >= g_lid[i].at)
        {
            float at[3] = {g_lid[i].pos[0], g_lid[i].pos[1], g_lid[i].pos[2]};
            uint32_t term = 0;
            if (e_spawn && e_world && e_can && (e_can(UNIT_TYPE, TERMINAL_UNIT) & 1))
            {
                void* world = e_world();
                float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1};
                uint64_t res = TERMINAL_UNIT, name = 0;
                void* u = world ? e_spawn(world, &res, &name, m, 0, 0, 1, 0) : NULL;
                if (u) ReadAt((uintptr_t)u + 8, &term, 4);
            }
            else Log("Mobile LIDAR test: the terminal unit is not loaded");
            float above[3] = {at[0], at[1], at[2] + 1.45f};   /* the marker sits 1.45 m above the console in the stamp */
            g_switch = SpawnEntityAt(STATION_ENTITY, above);
            g_lid[i].state = 3;   /* not a wagon: no distance log */
            Log("Mobile LIDAR test: terminal unit %08x %s; LIDAR STATION entity %08x %s, at %.1f %.1f %.1f", term, term ? "set down" : "NOT made",
                g_switch, g_switch ? "asked for" : "NOT made", (double)at[0], (double)at[1], (double)at[2]);
            g_switchSay = g_now + 2;
        }
        if (g_lid[i].state == 1)
        {
            static double nextSay;
            if (g_now >= nextSay)
            {
                nextSay = g_now + 3;
                if (!haveMe) Log("Mobile LIDAR: where you are is not known (avatar %08x)", atomic_load(&g_avatar));
                else { float dx = me[0] - g_lid[i].pos[0], dy = me[1] - g_lid[i].pos[1]; Log("Mobile LIDAR: you are %.1f m from wagon %d", (double)sqrtf(dx * dx + dy * dy), i); }
            }
        }
        if (g_lid[i].state == 1 && haveMe)
        {
            float dx = me[0] - g_lid[i].pos[0], dy = me[1] - g_lid[i].pos[1], d = sqrtf(dx * dx + dy * dy);
            if (d < 6) { g_lid[i].dwell += dt; if (g_lid[i].dwell >= 5) { g_lid[i].state = 2; Log("Mobile LIDAR: READING TAKEN (5 s within 6 m)"); } }
            else g_lid[i].dwell = 0;
        }
    }
    LeaveCriticalSection(&g_lidLock);
}
static int g_inMission;
static double g_nextNear;
static struct { uint32_t entity; uint64_t res; double at; } g_pend[QN];
static int g_npend;

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt > 0 && dt < 1 ? dt : 0;
    if (g_ready != 1) return;
    int m = hf->game_state(self) == HF_STATE_MISSION;
    if (m != g_inMission) { g_inMission = m; g_nst = 0; g_npend = 0; EnterCriticalSection(&g_lidLock); atomic_store(&g_nlid, 0); LeaveCriticalSection(&g_lidLock); Log(m ? "mission start" : "mission end"); }
    unsigned t = atomic_load(&g_qTail), h = atomic_load(&g_qHead);
    for (; t != h; t++)
    {
        uint32_t e = g_q[t % QN].entity;
        uint64_t r = g_q[t % QN].res;
        if (!m) continue;
        const char* nm = Name(r);
        if (nm && g_nst < NST) { g_st[g_nst].entity = e; g_st[g_nst].res = r; g_st[g_nst].placed = 0; g_nst++; Log("%s spawned: entity %08x", nm, e); }
        else if (g_nst && g_npend < QN) { g_pend[g_npend].entity = e; g_pend[g_npend].res = r; g_pend[g_npend].at = g_now; g_npend++; }
    }
    atomic_store(&g_qTail, t);
    if (!m) return;
    LidarTick(dt);
    /* the stations' places (once their units are there) */
    for (int i = 0; i < g_nst; i++)
        if (!g_st[i].placed && PosOf(g_st[i].entity, g_st[i].pos))
        { g_st[i].placed = 1; Log("%s %08x at %.1f %.1f %.1f", Name(g_st[i].res), g_st[i].entity, (double)g_st[i].pos[0], (double)g_st[i].pos[1], (double)g_st[i].pos[2]); }
    /* spawns near a station (a frame later, when their units are there) */
    for (int i = 0; i < g_npend;)
    {
        float p[3];
        if (g_now - g_pend[i].at < 0.05) { i++; continue; }
        if (PosOf(g_pend[i].entity, p))
            for (int s = 0; s < g_nst; s++)
            {
                if (!g_st[s].placed) continue;
                float dx = p[0] - g_st[s].pos[0], dy = p[1] - g_st[s].pos[1], dz = p[2] - g_st[s].pos[2], d = sqrtf(dx * dx + dy * dy + dz * dz);
                if (d < 40) { Log("  near %s %08x (%.1f m): entity %08x resource %016llx", Name(g_st[s].res), g_st[s].entity, (double)d, g_pend[i].entity, (unsigned long long)g_pend[i].res); break; }
            }
        g_pend[i] = g_pend[--g_npend];
    }
    if (g_now >= g_nextNear && g_nst)
    {
        g_nextNear = g_now + 2;
        float me[3], best = 1e9f;
        int bi = -1;
        if (PosOf(atomic_load(&g_avatar), me))
            for (int s = 0; s < g_nst; s++)
            {
                if (!g_st[s].placed) continue;
                float dx = me[0] - g_st[s].pos[0], dy = me[1] - g_st[s].pos[1], d = sqrtf(dx * dx + dy * dy);
                if (d < best) { best = d; bi = s; }
            }
        static int lastBand = -1;
        int band = bi < 0 ? -1 : best < 10 ? 0 : best < 25 ? 1 : best < 60 ? 2 : 3;
        if (band != lastBand && bi >= 0)
        {
            lastBand = band;
            float alive[3];
            Log("nearest station: %s %08x %.0f m away%s", Name(g_st[bi].res), g_st[bi].entity, (double)best, PosOf(g_st[bi].entity, alive) ? "" : " (its unit is gone)");
        }
    }
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    game = hf->module_base("game.dll", &gs);
    exe = hf->module_base("helldivers2.exe", &xs);
    if (!game || !exe || gs != 74727424u || xs != 60719104u) { g_ready = -1; Log("REFUSED: not build " BUILD "'s modules"); return; }
    e_wpose = (HfFn_UnitWorldPose)Fn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    /* 0.1.2 (Yui: the dropped station is a purple question mark: its unit did not load with 0.1.1's stamp package): the
     * unit each entity spawns, from its UnitComponentData record, to find the package that holds it */
    static const struct { uint64_t res; const char* nm; } kEnt[] = {{HF_ENTITY_LIDAR_STATION, "LIDAR STATION"},
        {HF_ENTITY_SEAF_MOBILE_RADAR, "SEAF Mobile Radar"}, {HF_ENTITY_SEAF_MOBILE_RADAR_BUTTON, "SEAF Mobile Radar Button"},
        {0x925158186B8FD952ull, "relay alignment switch"}};
    for (unsigned i = 0; i < sizeof kEnt / sizeof kEnt[0]; i++)
    {
        uint32_t stride = 0;
        uintptr_t r = hf->component_record("UnitComponentData", kEnt[i].res, &stride);
        uint64_t u = 0;
        if (r && ReadAt(r, &u, 8)) Log("%s (%016llx): its unit is %016llx", kEnt[i].nm, (unsigned long long)kEnt[i].res, (unsigned long long)u);
        else Log("%s (%016llx): no UnitComponentData record", kEnt[i].nm, (unsigned long long)kEnt[i].res);
    }
    e_spawn = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    e_world = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    e_can = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    g_ready = 1;
    Log("ready: lidar stations and mobile radars are logged; test stratagem Mobile LIDAR test (RDLURL) type %u", g_lidarType);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    Log("LIDAR Probe " VERSION);
    InitializeCriticalSection(&g_lidLock);
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_ORBITAL_SMOKE_STRIKE;   /* 0.2.1: the flare is not one players can pick (HellForge refused it); the smoke strike is (Thunderstorm uses it) */
    st.name = "yui/lidar-probe/mobile_lidar";
    st.title = "Console Drop (test)";
    st.description = "Research: a smoke screen, then the radar station's console (terminal) and its LIDAR STATION entity are set down there. Try to use it.";
    st.code = "RDLURL";   /* 0.2.3: Fire Solution 0.3.0 takes RDLURD for its Mobile LIDAR */
    st.package = 0xB7EA18577A9C16AEull;   /* 0.3.0: the radar station's stamp (gen_tac_radar_station_03), the switch's unit with it */
    g_lidarType = g_lidarTypeX = api->add_stratagem(mod, &st);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->on_game_thread(mod, Tick, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnLand, NULL, 0) || !api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) ||
        !api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0)) Log("some events are unavailable");
    return 0;
}
