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
 * 0.2.5: its own icon. 0.2.6: the settings record put back to the gas at each mission's and the session's end.
 * 0.3.0: the field's settings record is no longer touched: it is the MD-8's own, shared by every MD-8 field (the same
 *   address every session), so with both stratagems out a Gas Mines field popped smoke too (and 0.2.x spawned its gas
 *   back on top). The mod now makes each smoke field's blasts itself, the way W's mines are the game's model with the
 *   kit's blast: the minefield update asks the explosion system for a mine's blast (game.dll+0x9DC5C3, call
 *   game.dll+0x13C0A80: rcx the explosion system, rdx the place, r8d the blast type from the settings record, r9d the
 *   field's key), and that call is hooked: a gas blast at a mine of a Smoke Mines field (the field whose centre is
 *   nearest the blast, told by the beacon nearest that centre) is asked as the field's smoke instead. Gas Mines fields'
 *   requests pass untouched, and no record is written.
 * 0.3.1: played 0.3.0: the game ended as the deployer landed. The request takes more than the eight arguments 0.3.0's C
 *   detour passed on; the detour is now an assembly stub that changes only the type and jumps on with the call intact.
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

#define VERSION "0.3.1"
#define G3_SMOKE HF_EXPLOSION_G3_SMOKE_DETONATION
static uint32_t SMOKE = G3_SMOKE;   /* 0.2.3: our copy once made */
static uint32_t g_gasCopy;
#define GAS HF_EXPLOSION_MD8_GAS_MINES_MINE

static const HfApi* hf;
static HfMod* self;
static uint32_t g_type;                     /* the stratagem */
static uint64_t g_smokePackage;             /* the G-3 Smoke's (its LoadoutPackage record +0x08) */
static int g_smokePkg;
static volatile int g_inMission;
static double g_now;
static uintptr_t g_game;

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
static uintptr_t Ptr(uintptr_t a) { uintptr_t v = 0; return Read(a, &v, 8) ? v : 0; }

/* ---- the beacons of this mission: which kind of field lies where ---------------------------------------------- */
#define BEACONS 32
typedef struct Beacon { float pos[3]; int smoke; } Beacon;
static Beacon g_beacon[BEACONS];
static volatile int g_nBeacon, g_smokeBeacons, g_gasBeacons;
static volatile unsigned g_smokeBlasts, g_gasBlasts, g_unsure;

static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    if (!g_inMission || (s->type != g_type && s->type != HF_STRATAGEM_MD8_GAS_MINES)) return;
    int i = g_nBeacon;
    Beacon* b = &g_beacon[i % BEACONS];
    memcpy(b->pos, s->position, sizeof b->pos);
    b->smoke = s->type == g_type;
    g_nBeacon = i + 1;
    if (b->smoke) g_smokeBeacons++; else g_gasBeacons++;
    Log("%s called in at %.1f %.1f %.1f", b->smoke ? "Smoke Mines" : "Gas Mines", (double)b->pos[0], (double)b->pos[1], (double)b->pos[2]);
}
static float Dist2(const float a[3], const float b[3])
{
    float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz;
}
/* 1 smoke, 0 gas, -1 not known: the beacon nearest p within 25 m */
static int KindNear(const float p[3])
{
    int n = g_nBeacon > BEACONS ? BEACONS : g_nBeacon, kind = -1;
    float best = 25 * 25;
    for (int i = 0; i < n; i++)
    {
        float d = Dist2(p, g_beacon[i].pos);
        if (d < best) { best = d; kind = g_beacon[i].smoke; }
    }
    return kind;
}
/* the field a mine at p belongs to: the minefield manager's field whose centre is nearest (game.dll+0x3326958: count
 * +0x848, records +0x880, 0x15DC each, the centre first); its kind is its beacon's */
static int SmokeMine(const float p[3])
{
    uintptr_t m = g_game ? Ptr(g_game + 0x3326958) : 0, recs = 0;
    uint32_t n = 0;
    float c[3], best[3], bd = 1e30f;
    int found = 0;
    if (m && Read(m + 0x848, &n, 4) && n <= 64 && (recs = Ptr(m + 0x880)))
        for (uint32_t f = 0; f < n; f++)
            if (Read(recs + 0x15DCull * f, c, 12))
            {
                float d = Dist2(p, c);
                if (d < bd) { bd = d; memcpy(best, c, 12); found = 1; }
            }
    int kind = found ? KindNear(best) : -1;
    if (kind < 0) kind = KindNear(p);           /* no field read: the beacon nearest the blast itself */
    if (kind < 0 && g_unsure++ < 4) Log("a gas mine's blast at %.1f %.1f %.1f has no beacon near its field: left as gas", (double)p[0], (double)p[1], (double)p[2]);
    return kind == 1;
}

/* ---- the minefield's blast request (game.dll+0x13C0A80, called by the minefield update at +0x9DC5C3) ------------ */
/* Every explosion is asked through it, with more than eight arguments (0.3.0 passed eight on from a C detour and the
 * game ended at the first blast after the deployer landed). So the detour is a stub that keeps the call as it came:
 * it saves the argument registers, asks SmokeDecide for the type, puts the registers back, changes r8d only when the
 * type changes, and jumps on to the rest of the chain with the caller's stack untouched. */
__attribute__((used)) void* g_request;
__attribute__((used)) uint32_t SmokeDecide(uintptr_t pos, uint32_t type, uint32_t key)
{
    if (type != GAS || !g_smokeBeacons || !g_inMission || !pos) return type;
    float p[3];
    if (Read(pos, p, 12) && SmokeMine(p))
    {
        if (g_smokeBlasts++ < 3) Log("a Smoke Mines mine went off at %.1f %.1f %.1f: asked as the smoke (field key %08x)", (double)p[0], (double)p[1], (double)p[2], key);
        return SMOKE;
    }
    if (g_gasBlasts++ < 3) Log("a Gas Mines mine went off: left as gas (field key %08x)", key);
    return type;
}
void RequestStub(void);
__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    ".globl RequestStub\n"
    "RequestStub:\n"
    "    push rcx\n"
    "    push rdx\n"
    "    push r8\n"
    "    push r9\n"
    "    sub rsp, 0x68\n"
    "    movdqu [rsp+0x20], xmm0\n"
    "    movdqu [rsp+0x30], xmm1\n"
    "    movdqu [rsp+0x40], xmm2\n"
    "    movdqu [rsp+0x50], xmm3\n"
    "    mov rcx, rdx\n"
    "    mov edx, r8d\n"
    "    mov r8d, r9d\n"
    "    call SmokeDecide\n"
    "    movdqu xmm0, [rsp+0x20]\n"
    "    movdqu xmm1, [rsp+0x30]\n"
    "    movdqu xmm2, [rsp+0x40]\n"
    "    movdqu xmm3, [rsp+0x50]\n"
    "    add rsp, 0x68\n"
    "    pop r9\n"
    "    pop r8\n"
    "    pop rdx\n"
    "    pop rcx\n"
    "    cmp eax, r8d\n"
    "    je 1f\n"
    "    mov r8d, eax\n"
    "1:\n"
    "    jmp qword ptr [rip + g_request]\n"
    ".att_syntax prefix\n");

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    int in = hf->game_state(self) == HF_STATE_MISSION;
    if (in != g_inMission)
    {
        if (!in && (g_smokeBeacons || g_gasBeacons))
            Log("mission over: %d Smoke Mines and %d Gas Mines called; %u smoke mine blasts, %u gas mine blasts beside them", g_smokeBeacons, g_gasBeacons, g_smokeBlasts, g_gasBlasts);
        g_nBeacon = g_smokeBeacons = g_gasBeacons = 0;
        g_smokeBlasts = g_gasBlasts = g_unsure = 0;
        g_inMission = in;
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
    uint32_t stride = 0;
    static int hooked;
    g_game = hf->module_base("game.dll", NULL);
    if (!hooked && g_game)
    {
        hooked = 1;
        /* the minefield update's call: E8 with the request as its target (0x13C0A80 - 0x9DC5C8 = 0x9E44B8) */
        if (!hf->code_matches(g_game + 0x9DC5C3, "E8 B8 44 9E 00"))
            Log("the minefield's blast call is not the reviewed code: Smoke Mines lays gas this session");
        else if (hf->hook(self, g_game + 0x13C0A80, (void*)RequestStub, &g_request) || !g_request)
            Log("the minefield's blast request could not be hooked: Smoke Mines lays gas this session");
        else Log("the minefield's blast request is hooked: Smoke Mines fields' mines are asked as the smoke");
    }
    uintptr_t p = hf->component_record("LoadoutPackageComponentData", HF_ENTITY_G3_SMOKE, &stride);
    if (!p || !Read(p + 8, &g_smokePackage, 8) || !g_smokePackage) g_smokePackage = ~0ull;
    Log("MD-S8 Smoke Mines ready: stratagem %u (DDUDU); the G-3 Smoke's package %016llx", g_type, (unsigned long long)g_smokePackage);
}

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
    int bad = api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    int ok = api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (bad || !ok) api->log(mod, "events are unavailable: Smoke Mines lays gas");
    api->log(mod, "Smoke Mines %s: stratagem %u (DDUDU), the MD-8's own minefield, its blasts asked by the mod", VERSION, g_type);
    return 0;
}
