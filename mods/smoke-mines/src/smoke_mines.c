/* Smoke Mines: MD-S8 Smoke Mines, a stratagem whose minefield pops smoke screens (call code DDUDU).
 *
 * 0.2.0: the MD-8 Gas Mines itself, under a stratagem of its own. 0.1.0 copied the mine and the deployer (played
 * 2026-11-30: no beacon light, no deployer, no mines: the game's mines are units spawned from the deployer by the
 * thrown resource's name, which a copy has no model under, and the copies' packages were not the MD-8's). Now nothing
 * of the MD-8 is copied but its stratagem (its own name, code and description); the call drops the MD-8's own deployer
 * and mines, models and all, and what its mines make is changed instead:
 *   a Smoke Mines field is told from a Gas Mines one by its beacon: the deployer that spawns after a beacon of this
 *     stratagem, near it, is a smoke field;
 *   while a smoke field is out this mission, the MD-8's mine (693028644d27ffef, ExplosiveComponentData +0x24) goes off
 *     as the G-3 Smoke's detonation (28) instead of its gas (270): a mine's blast is read from it when it goes off;
 *   a Gas Mines field out at the same time (both stratagems brought) gets its gas back mine by mine: a smoke blast
 *     from a gas field is followed by the gas (spawn_explosion 270 where it went off);
 *   the G-3 Smoke's package is loaded in a mission, so its smoke is there whatever grenade the player carries.
 * The mine's own blast is put back at every mission's end and at the session's end. Solo or host: a client's game
 * runs its own copy of the record (every player runs this mod), so the mines pop smoke on every screen. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"

#define VERSION "0.2.0"
#define GAS_MINE 0x693028644D27FFEFull      /* the mine the MD-8 throws (its Thrower record's +0x00): a unit and an entity */
#define SMOKE HF_EXPLOSION_G3_SMOKE_DETONATION
#define GAS HF_EXPLOSION_MD8_GAS_MINES_MINE

static const HfApi* hf;
static HfMod* self;
static uint32_t g_type;                     /* the stratagem */
static uintptr_t g_mineEx;                  /* the MD-8 mine's Explosive record */
static uint64_t g_smokePackage;             /* the G-3 Smoke's (its LoadoutPackage record +0x08) */
static int g_smokePkg, g_inMission, g_swapped;
static double g_now;

static void Log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void Log(const char* fmt, ...)
{
    char b[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    hf->log(self, "%s", b);
}
static int Read(uintptr_t a, void* out, size_t n) { return a && hf->read(a, out, n) == 0; }

/* the mine's blast: smoke or its own gas */
static void Swap(int smoke)
{
    uint32_t want = smoke ? SMOKE : GAS, was = 0;
    if (!g_mineEx || !Read(g_mineEx + 0x24, &was, 4) || (was != SMOKE && was != GAS)) return;
    if (was != want) hf->write(g_mineEx + 0x24, &want, 4);
    if (g_swapped != smoke) Log("the MD-8's mines go off as %s now", smoke ? "the G-3 Smoke's smoke (a Smoke Mines field is out)" : "their own gas");
    g_swapped = smoke;
}

/* the fields: a deployer that spawns after a beacon, near it, is that beacon's kind */
#define FIELDS 16
typedef struct Beacon { float pos[3]; double at; int smoke; } Beacon;
static Beacon g_beacon[8];
static int g_nBeacon;
static struct { uint32_t entity; int smoke; } g_field[FIELDS];
static int g_nField, g_smokeFields, g_gasFields;
static unsigned g_smokeBlasts, g_gasBack;

static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    if (!g_inMission || (s->type != g_type && s->type != HF_STRATAGEM_MD8_GAS_MINES)) return;
    Beacon* b = &g_beacon[g_nBeacon++ & 7];
    memcpy(b->pos, s->position, sizeof b->pos);
    b->at = g_now;
    b->smoke = s->type == g_type;
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* e = (const HfSpawnEvent*)info;
    if (!g_inMission || e->resource != HF_ENTITY_MD8_GAS_MINES) return;
    /* the beacon it came from: the nearest of the last 20 s (positions are known only after it lands, so take the beacon
     * nearest in time with the deployer's own kind unknown: the newest of the open ones) */
    int best = -1;
    for (int i = 0; i < 8 && i < g_nBeacon; i++)
        if (g_now - g_beacon[i].at < 20 && (best < 0 || g_beacon[i].at < g_beacon[best].at)) best = i;
    int smoke = best >= 0 ? g_beacon[best].smoke : 0;
    if (best >= 0) g_beacon[best].at = -1000;   /* used */
    if (g_nField < FIELDS) { g_field[g_nField].entity = e->entity; g_field[g_nField].smoke = smoke; g_nField++; }
    if (smoke) g_smokeFields++; else g_gasFields++;
    Log("a minefield landed: deployer entity %u, %s (%d smoke and %d gas fields this mission)", e->entity, smoke ? "SMOKE MINES" : "Gas Mines", g_smokeFields, g_gasFields);
    if (smoke) Swap(1);
}
static int FieldOf(uint32_t entity)
{
    for (int i = 0; i < g_nField; i++) if (g_field[i].entity == entity) return g_field[i].smoke;
    return -1;
}
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    if (!g_inMission || (e->type != SMOKE && e->type != GAS)) return;
    int smoke = FieldOf(e->source);
    if (smoke < 0) return;                        /* not a minefield's (a thrown G-3 is its own entity) */
    if (smoke && e->type == SMOKE) { if (g_smokeBlasts++ < 3) Log("a smoke mine went off at %.1f %.1f %.1f", (double)e->position[0], (double)e->position[1], (double)e->position[2]); }
    else if (smoke && e->type == GAS) { if (g_smokeBlasts++ < 3) Log("a smoke field's mine went off as gas: the blast is not read from the mine when it goes off (the field keeps its own)"); }
    else if (!smoke && e->type == SMOKE)
    {
        /* a gas field's mine popped smoke (both kinds out): its gas too */
        int r = hf->spawn_explosion(self, GAS, e->position);
        if (g_gasBack++ < 3) Log("a gas field's mine popped smoke: its gas spawned there too (%d)", r);
    }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    int in = hf->game_state(self) == HF_STATE_MISSION;
    if (in != g_inMission)
    {
        g_inMission = in;
        if (!in && (g_smokeFields || g_gasFields))
            Log("mission over: %d smoke and %d gas fields, %u smoke mines went off, %u gas mines given their gas back", g_smokeFields, g_gasFields, g_smokeBlasts, g_gasBack);
        g_nBeacon = g_nField = g_smokeFields = g_gasFields = 0;
        g_smokeBlasts = g_gasBack = 0;
        Swap(0);
    }
    /* the G-3 Smoke's package, in a mission */
    if (in && g_smokePackage && g_smokePackage != ~0ull && g_smokePkg != HF_PACKAGE_RESIDENT)
    {
        int was = g_smokePkg;
        g_smokePkg = hf->load_package(self, g_smokePackage);
        if (!g_smokePkg) { Log("the G-3 Smoke's package %016llx was refused: a smoke mine may show no smoke", (unsigned long long)g_smokePackage); g_smokePackage = ~0ull; }
        else if (g_smokePkg == HF_PACKAGE_RESIDENT && was != HF_PACKAGE_RESIDENT) Log("the G-3 Smoke's package is in");
    }
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0, was = 0;
    g_mineEx = hf->component_record("ExplosiveComponentData", GAS_MINE, &stride);
    if (!g_mineEx || !Read(g_mineEx + 0x24, &was, 4) || was != GAS)
    {
        Log("the MD-8's mine is not as reviewed (explosion %u): Smoke Mines lays gas this session", was);
        g_mineEx = 0;
    }
    uintptr_t p = hf->component_record("LoadoutPackageComponentData", HF_ENTITY_G3_SMOKE, &stride);
    if (!p || !Read(p + 8, &g_smokePackage, 8) || !g_smokePackage) g_smokePackage = ~0ull;
    Log("MD-S8 Smoke Mines ready: stratagem %u (DDUDU); the MD-8's mine's record %s; the G-3 Smoke's package %016llx", g_type, g_mineEx ? "found" : "NOT found",
        (unsigned long long)g_smokePackage);
}
static void SessionEnd(HfMod* mod, HfEvent event, void* user) { Swap(0); }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (api->size < offsetof(HfApi, load_package) + sizeof api->load_package || !api->add_stratagem)
    {
        api->log(mod, "Smoke Mines needs HellForge's new stratagems and packages: off");
        return 1;
    }
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_MD8_GAS_MINES;
    st.name = "yui/smoke-mines/smoke_mines";
    st.title = "Smoke Mines";
    st.description = "Deploys a minefield whose mines pop a smoke screen when an enemy sets one off. Officially smoke.";
    st.code = "DDUDU";
    g_type = api->add_stratagem(mod, &st);
    if (!g_type) { api->log(mod, "the stratagem could not be added (the log above says why): off"); return 1; }
    int bad = api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL) | api->on(mod, HF_EVENT_SESSION_END, SessionEnd, NULL);
    int ok = api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (bad || !ok) api->log(mod, "events are unavailable: Smoke Mines lays gas");
    api->log(mod, "Smoke Mines %s: stratagem %u (DDUDU), the MD-8's own minefield", VERSION, g_type);
    return 0;
}
