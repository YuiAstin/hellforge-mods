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
#define VERSION "0.1.2"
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
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    Log("stratagem type %u beacon at %.1f %.1f %.1f", s->type, (double)s->position[0], (double)s->position[1], (double)s->position[2]);
}

#define NST 16
static struct { uint32_t entity; uint64_t res; float pos[3]; int placed; } g_st[NST];
static int g_nst;
static const char* Name(uint64_t r)
{
    return r == HF_ENTITY_LIDAR_STATION ? "LIDAR STATION" : r == HF_ENTITY_SEAF_MOBILE_RADAR ? "SEAF Mobile Radar" :
           r == HF_ENTITY_SEAF_MOBILE_RADAR_BUTTON ? "SEAF Mobile Radar Button" : NULL;
}
static uint32_t g_lidarType, g_radarType;
static int g_inMission;
static double g_nextNear;
static struct { uint32_t entity; uint64_t res; double at; } g_pend[QN];
static int g_npend;

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt > 0 && dt < 1 ? dt : 0;
    if (g_ready != 1) return;
    int m = hf->game_state(self) == HF_STATE_MISSION;
    if (m != g_inMission) { g_inMission = m; g_nst = 0; g_npend = 0; Log(m ? "mission start" : "mission end"); }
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
    g_ready = 1;
    Log("ready: lidar stations and mobile radars are logged; test stratagems Mobile LIDAR (RDLURD) type %u, Mobile Radar (RDLURU) type %u",
        g_lidarType, g_radarType);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    Log("LIDAR Probe " VERSION);
    static const uint64_t lidar[1] = {HF_ENTITY_LIDAR_STATION}, radar[1] = {HF_ENTITY_SEAF_MOBILE_RADAR};
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_FX12_SHIELD_GENERATOR_RELAY;
    s.name = "yui/lidar-probe/mobile_lidar";
    s.title = "Mobile LIDAR (test)";
    s.description = "Research: drops a LIDAR station by hellpod.";
    s.code = "RDLURD";
    s.payload = lidar;
    s.payload_count = 1;
    /* 0.1.1: HellForge found no package for the payloads (they kept the relay's), so nothing of the station would load.
     * The smallest packages holding their models (the agent's archive scan): the radar station stamp
     * gen_tac_radar_station_03 (the colony relay units, the station marker) and gen_tac_radar_wagon_01 (the radar wagon). */
    s.package = 0xB7EA18577A9C16AEull;
    g_lidarType = api->add_stratagem(mod, &s);
    HfStratagem r = s;
    r.name = "yui/lidar-probe/mobile_radar";
    r.title = "Mobile Radar (test)";
    r.description = "Research: drops a SEAF mobile radar by hellpod.";
    r.code = "RDLURU";
    r.payload = radar;
    r.package = 0xFC54494A4E3CCC25ull;
    g_radarType = api->add_stratagem(mod, &r);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->on_game_thread(mod, Tick, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnLand, NULL, 0) ||
        !api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0)) Log("some events are unavailable");
    return 0;
}
