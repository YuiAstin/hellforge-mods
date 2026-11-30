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
 * 0.2.1: played 0.2.0 (2026-11-30): the swap came as the deployer spawned and its mines still went off as gas, 8 s
 * later: the blast is taken before that. Now the swap comes at the beacon, before the deployer is made. And in case a
 * field keeps its own copy, the minefield manager's fields (game.dll+0x3326958: count +0x848, records +0x880, 0x15DC
 * each, W 0.7.x's research) are searched each second while a smoke field is out: a field whose centre is within 15 m of
 * a Smoke Mines beacon has every u32 that holds the gas (270) logged once with its offset, and set to the smoke.
 * 0.2.2: played 0.2.1 (2026-11-30): still gas, and no field held a 270 in its record. The game's minefield update
 * (game.dll+0x9DC3E0 .. +0x9DC5C3) takes each mine's blast from the field's own settings: per field f, the header at
 * [[manager +0x870] + 8f] is looked up (game.dll+0x4FAD50, the manager's table) and the blast it requests is that
 * record's +0x18. So each field near a Smoke Mines beacon has that record's +0x18 set to the smoke; the log says
 * whether the record is the field's own (each field another) or the MD-8's shared one. The mine's Explosive record is
 * no longer touched.
 * 0.2.3: played 0.2.2 (2026-11-30): the mines popped smoke, and one going off set off the whole field (a chain, 0.23 s
 * a step): the G-3's blast sets off the mines around it, the gas does not. The field's smoke is now a copy of the
 * G-3's detonation (add_explosion) with the gas's damage and radii (a copy of 270 is made to read them), so its look and
 * sound stay the G-3's; both rows are logged and where they differ.
 * 0.2.4: played 0.2.3: no chain, but the copied gas damage (449) hurt and gassed: only the radii are the gas's now.
 * Solo or host: a client's game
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

#define VERSION "0.2.6"
#define GAS_MINE 0x693028644D27FFEFull      /* the mine the MD-8 throws (its Thrower record's +0x00): a unit and an entity */
#define G3_SMOKE HF_EXPLOSION_G3_SMOKE_DETONATION
static uint32_t SMOKE = G3_SMOKE;   /* 0.2.3: our copy once made */
static uint32_t g_gasCopy;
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

/* 0.2.6: the settings records set to the smoke, put back to the gas at each mission's end and the session's end. The
 * record looked up for a field was at the same place in every session (...A17C): likely the MD-8's own settings, shared
 * by every MD-8 field, so a Gas Mines field of a later mission would pop smoke if it were left. (0.2.0 and 0.2.1
 * swapped the mine's Explosive record here; the field does not read it.) */
static uintptr_t g_patched[8];
static int g_nPatched;
static void Swap(int smoke)
{
    (void)g_swapped;
    if (smoke) return;
    uint32_t gas = GAS;
    for (int i = 0; i < g_nPatched; i++) hf->write(g_patched[i] + 0x18, &gas, 4);
    if (g_nPatched) Log("the gas put back in %d minefield settings record(s)", g_nPatched);
    g_nPatched = 0;
}

/* the fields: a deployer that spawns after a beacon, near it, is that beacon's kind */
#define FIELDS 16
typedef struct Beacon { float pos[3]; double at; int smoke; } Beacon;
static Beacon g_beacon[8];
static int g_nBeacon;
static struct { uint32_t entity; int smoke; } g_field[FIELDS];
static int g_nField, g_smokeFields, g_gasFields, g_smokeBeacons;
static unsigned g_smokeBlasts, g_gasBack;

static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    if (!g_inMission || (s->type != g_type && s->type != HF_STRATAGEM_MD8_GAS_MINES)) return;
    Beacon* b = &g_beacon[g_nBeacon++ & 7];
    memcpy(b->pos, s->position, sizeof b->pos);
    b->at = g_now;
    b->smoke = s->type == g_type;
    if (b->smoke) { g_smokeBeacons++; Swap(1); }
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

/* the minefield manager's fields near a Smoke Mines beacon: their copies of the gas set to the smoke */
static uintptr_t g_game;
static unsigned g_fieldPatches;
typedef uintptr_t (*LookupFn)(uintptr_t header);
static LookupFn g_lookup;                   /* game.dll+0x4FAD50 */
static uintptr_t g_lastRec;
static uintptr_t Ptr(uintptr_t a) { uintptr_t v = 0; return Read(a, &v, 8) ? v : 0; }
static void Fields(void)
{
    uintptr_t m = g_game ? Ptr(g_game + 0x3326958) : 0, recs;
    uint32_t n = 0;
    if (!m || !Read(m + 0x848, &n, 4) || n > 64 || !(recs = Ptr(m + 0x880))) return;
    static uint8_t rec[0x15DC];
    for (uint32_t f = 0; f < n; f++)
    {
        uintptr_t r = recs + 0x15DCull * f;
        if (!Read(r, rec, sizeof rec)) continue;
        float c[3];
        memcpy(c, rec, 12);
        int close = 0;
        for (int i = 0; i < 8 && i < g_nBeacon; i++)
        {
            if (!g_beacon[i].smoke) continue;
            float dx = c[0] - g_beacon[i].pos[0], dy = c[1] - g_beacon[i].pos[1], dz = c[2] - g_beacon[i].pos[2];
            if (dx * dx + dy * dy + dz * dz < 225) close = 1;
        }
        if (!close) continue;
        uintptr_t hdrs = Ptr(m + 0x870), hdr = hdrs ? Ptr(hdrs + 8ull * f) : 0;
        uintptr_t set = hdr && g_lookup ? g_lookup(hdr) : 0;
        uint32_t blast = 0, smoke = SMOKE;
        if (!set || !Read(set + 0x18, &blast, 4)) { if (g_fieldPatches++ < 6) Log("field %u near a Smoke Mines beacon: its settings could not be read", f); continue; }
        if (blast == SMOKE) continue;
        if (blast != GAS) { if (g_fieldPatches++ < 6) Log("field %u near a Smoke Mines beacon: its settings' +0x18 is %u, not the gas: left alone", f, blast); continue; }
        hf->write(set + 0x18, &smoke, 4);
        int known = 0;
        for (int i = 0; i < g_nPatched; i++) known |= g_patched[i] == set;
        if (!known && g_nPatched < 8) g_patched[g_nPatched++] = set;
        Log("field %u (centre %.1f %.1f %.1f, near a Smoke Mines beacon): its settings at %p (+0x18) set from gas to smoke; %s", f, (double)c[0], (double)c[1], (double)c[2],
            (void*)set, !g_lastRec ? "the first field seen" : g_lastRec == set ? "THE SAME RECORD as the last one (shared by every MD-8 field)" : "a record of its own");
        g_lastRec = set;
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
        g_nBeacon = g_nField = g_smokeFields = g_gasFields = g_smokeBeacons = 0;
        g_smokeBlasts = g_gasBack = 0;
        Swap(0);
    }
    static double scanAt;
    if (in && g_smokeBeacons && g_now >= scanAt) { scanAt = g_now + 0.25; Fields(); }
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
    g_game = hf->module_base("game.dll", NULL);
    if (g_game && hf->code_matches(g_game + 0x4FAD50, "48 83 EC 28 4C 8B D1 48 85 C9 75 07 33 C0 48 83 C4 28 C3")) g_lookup = (LookupFn)(g_game + 0x4FAD50);
    else Log("the minefield manager's lookup is not the reviewed code: Smoke Mines lays gas");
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

/* the field's smoke: the G-3's detonation with the gas's damage and radii (the gas does not set off the mines around) */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    uintptr_t sm = SMOKE != G3_SMOKE ? hf->explosion_row(SMOKE) : 0, gas = g_gasCopy ? hf->explosion_row(g_gasCopy) : 0;
    uint8_t a[152], b[152];
    if (!sm || !gas || !Read(sm, a, sizeof a) || !Read(gas, b, sizeof b)) { Log("the explosion rows could not be read: the G-3's own smoke (it sets off the field)"); SMOKE = G3_SMOKE; return; }
    HfExplosionSettings* x = (HfExplosionSettings*)a;
    HfExplosionSettings* y = (HfExplosionSettings*)b;
    Log("the G-3's smoke: damage %u, radii %.2f / %.2f / %.2f, shrapnel %u; the gas: damage %u, radii %.2f / %.2f / %.2f, shrapnel %u", x->damage, (double)x->inner_radius,
        (double)x->outer_radius, (double)x->shockwave_radius, x->shrapnel_count, y->damage, (double)y->inner_radius, (double)y->outer_radius, (double)y->shockwave_radius,
        y->shrapnel_count);
    char diff[480] = "";
    for (int o = 4; o < 152; o += 4)
    {
        uint32_t u, v;
        memcpy(&u, a + o, 4); memcpy(&v, b + o, 4);
        if (u == v) continue;
        size_t l = strlen(diff);
        if (l < sizeof diff - 40) snprintf(diff + l, sizeof diff - l, " +0x%X %08x/%08x", o, u, v);
    }
    Log("where they differ (smoke/gas):%s", diff);
    /* 0.2.4: played 0.2.3: no chain, but the gas's damage (449) brought its harm and its status with it. Only the radii
     * now: the G-3's are 8 / 8 (any mine within 8 m goes off with it), the gas's 2 / 6; the smoke's damage (none) and
     * its shockwave (none) stay. */
    hf->write(sm + 0x10, b + 0x10, 8);              /* inner and outer radius */
    Log("the field's smoke is explosion %u: the G-3's own, with the gas's inner and outer radii (%.1f / %.1f m, not 8 / 8)", SMOKE, (double)y->inner_radius,
        (double)y->outer_radius);
}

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
    st.icon = "yui/smoke_mines/icons/smoke_mines";   /* hellforge-data.json builds it from images/smoke_mines.png */
    g_type = api->add_stratagem(mod, &st);
    if (!g_type) { api->log(mod, "the stratagem could not be added (the log above says why): off"); return 1; }
    if (api->size >= offsetof(HfApi, explosion_row) + sizeof api->explosion_row)
    {
        HfExplosion e = {sizeof e};
        e.base = G3_SMOKE;
        e.name = "yui/smoke-mines/mine_smoke";
        uint32_t t = api->add_explosion(mod, &e);
        HfExplosion g = {sizeof g};
        g.base = GAS;
        g.name = "yui/smoke-mines/gas_reference";
        g_gasCopy = t ? api->add_explosion(mod, &g) : 0;
        if (t && g_gasCopy && !api->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL)) SMOKE = t;
    }
    int bad = api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL) | api->on(mod, HF_EVENT_SESSION_END, SessionEnd, NULL);
    int ok = api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (bad || !ok) api->log(mod, "events are unavailable: Smoke Mines lays gas");
    api->log(mod, "Smoke Mines %s: stratagem %u (DDUDU), the MD-8's own minefield", VERSION, g_type);
    return 0;
}
