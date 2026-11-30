/* Smoke Probe (research): what a white phosphorus smoke doctrine (Veterancy) and a smoke minefield (Smoke Mines) need.
 *
 *   Smoke clouds. Every explosion of a smoke type (the G-3 Smoke and G-89 Smokescreen detonations, the Eagle Smoke
 *   Strike's payload, the SEAF gun's smoke shell, and any other the game names smoke) is logged: where, from what entity
 *   (its resource), and who owns it. So are the smoke stratagems' beacons, and rpc_create_smoke_effect when it comes
 *   (co-op only, likely): its five arguments, to learn whether it carries a cloud's place and size.
 *   Mines. The mine stratagems' beacons open a 30 s window in which every spawn is logged by resource (the deployer,
 *   then its mines). Every explosion of a mine type is logged with its source's resource and that resource's
 *   ExplosiveComponentData: its explosion payload (+0x24) and impact explosion (+0x28), the fields a smoke mine would set
 *   to a smoke grenade's. At the game's entities-ready, the mine stratagems' payload entities' own Explosive records.
 *   Other explosions: each type the first time it is seen this session, with its source, so the cloud's real type is
 *   found even if it is not one of those named.
 *
 * Changes nothing. Solo or host (explosions are this machine's simulation). */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"
#include "hellforge_functions.h"
#include "hellforge_rpcs.h"

#include "kitbase/kb_core.h"

#define VERSION "0.1.0"

typedef struct Named { uint32_t id; const char* name; } Named;
static const Named kSmoke[] = {
    {HF_EXPLOSION_G3_SMOKE_DETONATION, "G-3 Smoke"},
    {HF_EXPLOSION_G89_SMOKESCREEN_DETONATION, "G-89 Smokescreen"},
    {HF_EXPLOSION_EAGLE_SMOKE_STRIKE_PAYLOAD_IMPACT, "Eagle Smoke Strike (game name OrbitalSmoke)"},
    {HF_EXPLOSION_SEAF_GUN_SMOKE_SHELL_IMPACT, "SEAF gun smoke shell"},
    {HF_EXPLOSION_TD110_MAELSTROM_SLOT_2_ABILITY, "TD-110 Maelstrom smoke"},
};
static const Named kMine[] = {
    {HF_EXPLOSION_MD8_GAS_MINES_MINE, "MD-8 Gas Mines"},
    {HF_EXPLOSION_MDI4_INCENDIARY_MINES_MINE, "MD-I4 Incendiary Mines"},
    {HF_EXPLOSION_MD17_ANTITANK_MINES_MINE, "MD-17 Anti-Tank Mines"},
};
static const Named kStrat[] = {
    {HF_STRATAGEM_EAGLE_SMOKE_STRIKE, "Eagle Smoke Strike"},
    {HF_STRATAGEM_ORBITAL_SMOKE_STRIKE, "Orbital Smoke Strike"},
    {HF_STRATAGEM_ORBITAL_WALKING_BARRAGE_SMOKE, "Orbital Walking Barrage Smoke"},
    {HF_STRATAGEM_MD8_GAS_MINES, "MD-8 Gas Mines (mines)"},
    {HF_STRATAGEM_MDI4_INCENDIARY_MINES, "MD-I4 Incendiary Mines (mines)"},
    {HF_STRATAGEM_MD6_ANTIPERSONNEL_MINEFIELD, "MD-6 Anti-Personnel Minefield (mines)"},
    {HF_STRATAGEM_MD17_ANTITANK_MINES, "MD-17 Anti-Tank Mines (mines)"},
};
static const char* NameOf(const Named* t, int n, uint32_t id)
{
    for (int i = 0; i < n; i++) if (t[i].id == id) return t[i].name;
    return NULL;
}
#define N(a) ((int)(sizeof a / sizeof a[0]))

static double g_now, g_mineUntil;
static int g_inMission;

/* the resource of an entity (0: unknown) */
static uint64_t ResourceOf(uint32_t e)
{
    uint8_t d[24];
    return e && e != 0xFFFFFFFFu && Descriptor(e, d) ? Quad(d) : 0;
}

/* a resource's Explosive record: its payload and impact explosions */
static void ExplosiveOf(uint64_t res, const char* what)
{
    uint32_t stride = 0;
    uintptr_t r = res ? hf->component_record("ExplosiveComponentData", res, &stride) : 0;
    uint8_t b[0x30];
    if (!r || !ReadAt(r, b, sizeof b)) { Log("%s %016llx: no ExplosiveComponentData record", what, (unsigned long long)res); return; }
    uint32_t ex, imp;
    float arm, fuse;
    memcpy(&arm, b + 8, 4); memcpy(&fuse, b + 12, 4); memcpy(&ex, b + 0x24, 4); memcpy(&imp, b + 0x28, 4);
    Log("%s %016llx: Explosive record at %p (stride %u): explosion %u, impact explosion %u, arming %.2f s, fuse %.2f s", what, (unsigned long long)res,
        (void*)r, stride, ex, imp, (double)arm, (double)fuse);
}

/* each mine resource's record, once */
static uint64_t g_mineSeen[16];
static void MineResource(uint64_t res)
{
    for (int i = 0; i < 16; i++) { if (g_mineSeen[i] == res) return; if (!g_mineSeen[i]) { g_mineSeen[i] = res; break; } }
    ExplosiveOf(res, "a mine's resource");
}

static uint8_t g_typeSeen[1024];
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    const char* smoke = NameOf(kSmoke, N(kSmoke), e->type);
    const char* mine = NameOf(kMine, N(kMine), e->type);
    uint64_t res = ResourceOf(e->source);
    if (smoke || mine)
    {
        Log("explosion %u (%s, %s) at %.1f %.1f %.1f: source entity %u (resource %016llx), owner %u, creditor %016llx", e->type, smoke ? "SMOKE" : "MINE",
            smoke ? smoke : mine, (double)e->position[0], (double)e->position[1], (double)e->position[2], e->source, (unsigned long long)res, e->owner,
            (unsigned long long)e->creditor);
        if (mine && res) MineResource(res);
        return;
    }
    if (e->type < sizeof g_typeSeen && !g_typeSeen[e->type])
    {
        g_typeSeen[e->type] = 1;
        Log("first explosion %u this session at %.1f %.1f %.1f: source entity %u (resource %016llx)", e->type, (double)e->position[0], (double)e->position[1],
            (double)e->position[2], e->source, (unsigned long long)res);
    }
}

static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    const char* name = NameOf(kStrat, N(kStrat), s->type);
    if (!name) return;
    Log("beacon: %s (type %u) at %.1f %.1f %.1f, thrower %u", name, s->type, (double)s->position[0], (double)s->position[1], (double)s->position[2], s->thrower);
    if (strstr(name, "(mines)")) { g_mineUntil = g_now + 30; Log("  the next 30 s of spawns are logged (its deployer and mines)"); }
}

static uint64_t g_spawnSeen[64];
static int g_nSpawnSeen;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (g_now > g_mineUntil) return;
    int known = 0;
    for (int i = 0; i < g_nSpawnSeen; i++) if (g_spawnSeen[i] == s->resource) known = 1;
    if (known) return;
    if (g_nSpawnSeen < 64) g_spawnSeen[g_nSpawnSeen++] = s->resource;
    Log("  spawned in the mine window: entity %u, resource %016llx, network %u, authority %u", s->entity, (unsigned long long)s->resource, s->network, s->authority);
    ExplosiveOf(s->resource, "  its");
}

static int OnSmokeRpc(HfMod* mod, const HfRpcEvent* e, void* user)
{
    HfRpc_create_smoke_effect r;
    if (hf_rpc_create_smoke_effect_read(e, &r)) { Log("rpc_create_smoke_effect from %016llx: %u arguments, not the declared ones", (unsigned long long)e->sender, e->count); return HF_RPC_KEEP; }
    Log("rpc_create_smoke_effect from %016llx: entity %d (resource %016llx), value %d, a %.1f %.1f %.1f, b %.2f %.2f %.2f, c %.2f %.2f %.2f", (unsigned long long)e->sender,
        r.entity, (unsigned long long)ResourceOf((uint32_t)r.entity), r.unsigned_value, (double)r.vector3[0], (double)r.vector3[1], (double)r.vector3[2],
        (double)r.vector3_2[0], (double)r.vector3_2[1], (double)r.vector3_2[2], (double)r.vector3_3[0], (double)r.vector3_3[1], (double)r.vector3_3[2]);
    return HF_RPC_KEEP;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    int in = hf->game_state(self) == HF_STATE_MISSION;
    if (in != g_inMission) { g_inMission = in; Log(in ? "mission start" : "mission over"); }
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    ExplosiveOf(HF_ENTITY_MD8_GAS_MINES, "MD-8 Gas Mines (payload entity)");
    ExplosiveOf(HF_ENTITY_MDI4_INCENDIARY_MINES, "MD-I4 Incendiary Mines (payload entity)");
    ExplosiveOf(HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD, "MD-6 Anti-Personnel Minefield (payload entity)");
    ExplosiveOf(HF_ENTITY_G3_SMOKE, "G-3 Smoke (grenade entity)");
    ExplosiveOf(HF_ENTITY_G89_SMOKESCREEN, "G-89 Smokescreen (grenade entity)");
    ExplosiveOf(HF_ENTITY_SMOKE, "Smoke (entity)");
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    game = hf->module_base("game.dll", NULL);
    exe = hf->module_base("helldivers2.exe", NULL);
    Log("game.dll at %p: smoke and mine explosions, beacons and spawns are logged", (void*)game);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    api->log(mod, "Smoke Probe %s (research): changes nothing", VERSION);
    api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL);
    api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    int ok = api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) && api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events unavailable");
    if (api->version >= 17 && api->rpc_listen(mod, HF_RPC_CREATE_SMOKE_EFFECT, OnSmokeRpc, NULL, 0)) api->log(mod, "rpc_create_smoke_effect can't be listened to");
    return 0;
}
