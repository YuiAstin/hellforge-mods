/* Portals (Yui 2026-12-01; untested): a stratagem, the Portal Anchor (Left, Down, Right, Up; 2 minutes' cooldown, no
 * limit on uses), that sets a portal where its beacon lands: the MD-6's mine lies there as its device (the mine's model
 * only, as W's Jack in the Box lays it: it never goes off) and a frame stands over it, facing the one who threw it
 * (drawn by the Portals HUD). Walk into a portal and you come out of the next one placed after it; the last one leads
 * back to the first. As many portals as are placed (MAX_PORTALS: the oldest goes once there are more).
 *
 * 0.1.1: the device is the MD-6's mine as a bare unit (W 0.7.8's way: the minefield's package asked for, the unit
 *   spawned with the engine's WorldSpawnUnit, taken away with the world table's destroy entry), not a hellpod dropping
 *   a real anti-tank mine; with no hellpod the portal stands on the beacon.
 * 0.1.2: 0.1.1's stratagem was refused (played: "a base stratagem is not one players can pick": the flare is cut
 *   content), so it was in no loadout. Its base is now the Orbital Smoke Strike with Fire Mission's spotting round as its
 *   payload: one shell with no blast and no damage (so no smoke).
 * 0.1.3 (Yui: a shell arriving with a mine is odd): a hellpod brings it. The base is the MD-6 Anti-Personnel Minefield
 *   (pickable, and its package holds the mine's model), its payload a copy of the MD-6's deployer with a Thrower record
 *   of its own set to 0 salvos of 0 mines (fields unverified: the log says what it set), so the pod lands and throws
 *   nothing. The portal stands OFFSET m in front of the beacon, clear of the pod, and appears with its mine LAND_DELAY s
 *   after the beacon, as the pod lands.
 * 0.1.4: 0.1.3 crashed 10 s after its pod landed (played: game.dll+0x20988DE, under the explosion request
 *   game.dll+0x13C0A80 that the minefield update calls for a mine's blast): a field of 0 salvos of 0 mines. The pod now
 *   throws 1 mine (1 salvo of 1), and its blast is made harmless: the minefield's blast request is hooked (as Smoke
 *   Mines does; HellForge chains the two) and an MD-6 mine's blast (366) within 25 m of a Portal Anchor's beacon or a
 *   portal is asked as a copy of it with radii of 1 cm.
 *
 * Co-op: everyone needs the mod. The thrower's game places the portal and tells the others; every game draws them,
 * lays its own mine model and moves its own Helldiver through them. Portals last the mission.
 *
 * Facts it rests on: the Warp Pack's own position and velocity setters (game.dll 0x5A2BB0 and 0x4A7550, the kit base's
 * warp setters, as Faelynn's Loyal Dash teleports with them) on this machine's own Helldiver; the game's raycast for the
 * ground (Destroyer's filter and flags); HF_ON_STRATAGEM's beacon; W's mine model (MD-6 mine unit ee89cc10d80b6afb in
 * the minefield deployer's loadout package).
 */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"
#include "hellforge_net.h"

#define VERSION "0.1.4"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

/* the portal: a frame W m wide and H m tall standing OFFSET m in front of the beacon (toward the thrower; 0: on it),
 * its trigger DEPTH m either side of its face */
#define WIDTH 2.0f
#define HEIGHT 3.0f
#define OFFSET 2.5f
#define LAND_DELAY 4.0   /* the beacon to the pod on the ground (the MD-6's call-in and fall) */
#define DEPTH 0.6f
#define EXIT 1.6f       /* you come out this far in front of the next portal */
#define PORTALS 64
#define MAX_PORTALS 0   /* 0: no limit; else the oldest goes past this many */
#define GROUND_FILTER 0x393D9518u
#define GROUND_FLAGS 0x80000009u

static uint32_t g_type;            /* the Portal Anchor's StratagemType */
static int g_ready;

typedef struct Portal { float c[3], n[2]; uint32_t mine; int wantMine; } Portal;
static Portal g_portal[PORTALS];
static int g_count;
/* the Portal Anchors' beacons this mission (their pods' mines are duds) */
#define BEACONS 32
static float g_beacon[BEACONS][3];
static int g_nBeacon;
/* for the HUD (its render thread): a copy made at the end of each frame */
static float g_hudList[PORTALS * 6];
static volatile int g_hudCount;

typedef struct PortalMsg { uint32_t magic; float c[3], n[2]; } PortalMsg;
#define MAGIC 0x31525450u /* "PTR1" */

/* a beacon waiting for the physics queries (the ground under it) */
static int g_pending;
static float g_pendAt[3], g_pendN[2];
static double g_pendT0;
/* after a jump: nothing until she has stepped out of every portal (and a moment) */
static int g_armed = 1;
static double g_armAt;
static unsigned g_jumps;

static uint32_t Role(void)
{
    HfSession s = {0};
    if (hf->session) hf->session(self, &s);
    return s.role;
}
/* the ground under (x, y) near height z: a ray from 2.5 m above down 6 m; z itself when it finds nothing */
static float Ground(uint32_t unit, float x, float y, float z)
{
    if (!g_raycast) return z;
    float from[3] = {x, y, z + 2.5f}, down[3] = {0, 0, -1};
    g_rayBodies = 1;
    float d = RayWith(unit, from, down, 6.0f, GROUND_FILTER, GROUND_FLAGS, NULL);
    g_rayBodies = 0;
    return d >= 0 && d <= 6.0f ? from[2] - d : z;
}
/* ---- the device: the MD-6's mine as a bare unit (W's Jack in the Box) ------------------------------------------- */
#define UNIT_TYPE 0xE0A48D0BE9A7453Full
#define MD6_MINE 0xEE89CC10D80B6AFBull
static uint64_t g_minePackage;     /* 0 not looked for yet, ~0 none */
static int g_mineReady, g_destroyOk;
static void* g_mineWorld;
static unsigned g_mines;
static int UnitLoaded(uint64_t res)
{
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    return can && (can(UNIT_TYPE, res) & 1);
}
/* the minefield's package asked for until the mine's unit can be had (each mission: its world is new) */
static void MineReadyFrame(void)
{
    static double again;
    static int told;
    if (g_mineReady || g_now < again) return;
    again = g_now + 0.5;
    if (!g_minePackage)
    {
        uint32_t stride = 0;
        uintptr_t r = hf->component_record("LoadoutPackageComponentData", HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD, &stride);
        if (!r || !ReadAt(r + 8, &g_minePackage, 8) || !g_minePackage) g_minePackage = ~0ull;
        Log("the mine's package (the MD-6 deployer's): %016llx", (unsigned long long)g_minePackage);
    }
    if (g_minePackage == ~0ull) return;
    int s = hf->load_package(self, g_minePackage);
    if (!s) { if (!told++) Log("the mine's package was refused: portals stand without their mine"); g_minePackage = ~0ull; return; }
    if (s != HF_PACKAGE_RESIDENT || !UnitLoaded(MD6_MINE)) return;
    HfFn_MainWorld world = hf_fn_MainWorld(self);
    g_mineWorld = world ? world() : NULL;
    if (!g_mineWorld) return;
    g_mineReady = 1;
    Log("the mine's model is ready (world %p)", g_mineWorld);
}
static uint32_t MineSpawn(const float at[3], const float n[2])
{
    HfFn_WorldSpawnUnit spawn = hf_fn_WorldSpawnUnit(self);
    if (!g_mineReady || !spawn || g_mines >= 300 || !UnitLoaded(MD6_MINE)) return 0;
    /* turned to face as the portal does: its x along the frame, its y along the facing */
    float pose[16] = {-n[1], n[0], 0, 0, n[0], n[1], 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1};
    uint64_t res = MD6_MINE, name = 0;   /* the name by pointer, never NULL (W 0.7.7) */
    uint32_t handle = 0;
    void* unit = spawn(g_mineWorld, &res, &name, pose, 0, 0, 1, 0);
    if (!unit || !ReadAt((uintptr_t)unit + 8, &handle, 4)) handle = 0;
    g_mines++;
    if (g_mines <= 10) Log("a portal's mine laid at %.1f %.1f %.1f: unit %08x", (double)at[0], (double)at[1], (double)at[2], handle);
    return handle;
}
static void MineTake(uint32_t handle)
{
    typedef void (*DestroyFn)(void* world, uint32_t unit);
    uintptr_t api, table;
    DestroyFn destroy;
    void* world;
    if (!handle || !g_inMission || !g_destroyOk || !(api = Pointer(game + 0x3326308)) || !(table = Pointer(api + 8)) ||
        !(destroy = (DestroyFn)Pointer(table + 0x60)) || !(world = (void*)Pointer(game + 0x346BFA0))) return;
    destroy(world, handle);
}
static void MinesFrame(void)
{
    MineReadyFrame();
    if (!g_mineReady) return;
    for (int i = 0; i < g_count; i++)
        if (g_portal[i].wantMine) { g_portal[i].wantMine = 0; g_portal[i].mine = MineSpawn(g_portal[i].c, g_portal[i].n); }
}

static void Add(const float c[3], const float n[2], const char* who)
{
    for (int i = 0; i < g_count; i++)
        if (Dist2(g_portal[i].c, c) < 0.25f) return; /* the same portal heard twice */
    if (g_count == PORTALS || (MAX_PORTALS > 0 && g_count >= MAX_PORTALS))
    {
        MineTake(g_portal[0].mine);
        memmove(g_portal, g_portal + 1, sizeof g_portal[0] * (size_t)(g_count - 1));
        g_count--;
        Log("the oldest portal closes (%d at most)", MAX_PORTALS > 0 ? MAX_PORTALS : PORTALS);
    }
    Portal* p = &g_portal[g_count++];
    memcpy(p->c, c, 12);
    memcpy(p->n, n, 8);
    p->mine = 0;
    p->wantMine = 1;
    Log("portal %d of %d at %.1f %.1f %.1f facing %.2f %.2f (%s)%s", g_count, g_count, c[0], c[1], c[2], n[0], n[1], who,
        g_count < 2 ? ": it leads nowhere until a second one stands" : "");
}
/* the thrower's game: the portal's place once the ground there can be asked */
static void PlaceFrame(void)
{
    if (!g_pending || g_now < g_pendT0) return;
    if (!QueryIdle())
    {
        if (g_now - g_pendT0 < 1.0) return;
        Log("the physics queries stayed busy: the portal stands at the beacon's height");
    }
    g_pending = 0;
    uint32_t unit = UnitOf(atomic_load(&g_avatar));
    float c[3] = {g_pendAt[0] + g_pendN[0] * OFFSET, g_pendAt[1] + g_pendN[1] * OFFSET, g_pendAt[2]};
    c[2] = Ground(unit, c[0], c[1], c[2]);
    Add(c, g_pendN, "yours");
    PortalMsg m = {MAGIC, {c[0], c[1], c[2]}, {g_pendN[0], g_pendN[1]}};
    if (Role() != HF_SESSION_SOLO && hf->send && hf->send(self, HF_TO_ALL, &m, sizeof m)) Log("could not tell the others about it");
}
/* where she stands against portal i: inside its trigger */
static int Inside(const Portal* p, const float at[3])
{
    float d[3] = {at[0] - p->c[0], at[1] - p->c[1], at[2] - p->c[2]};
    float along = d[0] * p->n[0] + d[1] * p->n[1], side = -d[0] * p->n[1] + d[1] * p->n[0];
    return fabsf(along) < DEPTH && fabsf(side) < WIDTH / 2 && d[2] > -1.0f && d[2] < HEIGHT;
}
static void JumpFrame(void)
{
    if (g_count < 2 || !g_setPosition || !g_setVelocity) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t d[24];
    float at[3];
    if (!me || !Descriptor(me, d) || Quad(d) != AVATAR || !(Word(d + 20) & 1) || !Alive(me) || !PlayerPose(at, NULL)) return;
    int in = -1;
    for (int i = 0; i < g_count && in < 0; i++) if (Inside(&g_portal[i], at)) in = i;
    if (!g_armed)
    {
        if (in < 0 && g_now >= g_armAt) g_armed = 1;
        return;
    }
    if (in < 0 || !QueryIdle()) return;
    const Portal* to = &g_portal[(in + 1) % g_count];
    float dest[3] = {to->c[0] + to->n[0] * EXIT, to->c[1] + to->n[1] * EXIT, to->c[2]};
    dest[2] = Ground(Word(d + 12), dest[0], dest[1], to->c[2] + 0.5f) + 0.05f;
    static const float zero[3] = {0, 0, 0};
    g_setPosition(NULL, me, dest);
    g_setVelocity(NULL, me, zero);
    g_armed = 0;
    g_armAt = g_now + 0.5;
    if (g_jumps++ < 40) Log("through portal %d to portal %d", in + 1, (in + 1) % g_count + 1);
}
static void HudCopy(void)
{
    int n = g_count;
    for (int i = 0; i < n; i++)
    {
        float* o = g_hudList + 6 * i;
        memcpy(o, g_portal[i].c, 12);
        memcpy(o + 3, g_portal[i].n, 8);
        o[5] = (float)i;
    }
    g_hudCount = n;
}
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (!g_ready || !g_type || e->type != g_type) return;
    float me[3], aim[3], n[2];
    int have = PlayerPose(me, aim);
    float dx = have ? me[0] - e->position[0] : 0, dy = have ? me[1] - e->position[1] : 0, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.5f && have) { dx = -aim[0]; dy = -aim[1]; len = sqrtf(dx * dx + dy * dy); }
    if (!(len > 0.01f)) { dx = 1; dy = 0; len = 1; }
    n[0] = dx / len;
    n[1] = dy / len;
    memcpy(g_pendAt, e->position, 12);
    memcpy(g_beacon[g_nBeacon++ % BEACONS], e->position, 12);
    memcpy(g_pendN, n, 8);
    g_pendT0 = g_now + LAND_DELAY;
    g_pending = 1;
}
static void OnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)info;
    PortalMsg m;
    if (!g_ready || e->bytes != sizeof m) return;
    memcpy(&m, e->data, sizeof m);
    if (m.magic != MAGIC || !isfinite(m.c[0]) || !isfinite(m.c[1]) || !isfinite(m.c[2])) return;
    Add(m.c, m.n, "another player's");
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user) { DropFoe(((const HfKillEvent*)info)->victim); }
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        if (was)
        {
            if (g_count) Log("the mission ended: %d portals close (%u trips through them)", g_count, g_jumps);
            memset(g_foe, 0, sizeof g_foe);
            g_count = 0;
            g_pending = 0;
            g_jumps = 0;
            g_armed = 1;
            g_hudCount = 0;
            g_mineReady = 0;       /* the next mission's world is a new one */
            g_mines = 0;
            g_nBeacon = 0;
        }
        return;
    }
    PlaceFrame();
    MinesFrame();
    JumpFrame();
    HudCopy();
}
/* ---- the pod's mine made a dud: its blast asked as one with no reach ---------------------------------------------- */
#define MD6_BLAST HF_EXPLOSION_MD6_ANTIPERSONNEL_MINEFIELD_MINE
static uint32_t g_dud;
static unsigned g_duds;
typedef uintptr_t (*RequestFn)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
static RequestFn g_request;
static int NearAnchor(const float at[3])
{
    for (int i = 0; i < g_nBeacon && i < BEACONS; i++) if (Dist2(g_beacon[i], at) < 25.0f * 25.0f) return 1;
    for (int i = 0; i < g_count; i++) if (Dist2(g_portal[i].c, at) < 25.0f * 25.0f) return 1;
    return 0;
}
static uintptr_t RequestDetour(uintptr_t sys, uintptr_t pos, uintptr_t type, uintptr_t key, uintptr_t a5, uintptr_t a6, uintptr_t a7, uintptr_t a8)
{
    if ((uint32_t)type == MD6_BLAST && g_dud && g_inMission && pos)
    {
        float at[3];
        if (ReadAt(pos, at, 12) && NearAnchor(at))
        {
            type = (type & ~0xFFFFFFFFull) | g_dud;
            if (g_duds++ < 5) Log("a Portal Anchor's mine went off at %.1f %.1f %.1f: a dud", (double)at[0], (double)at[1], (double)at[2]);
        }
    }
    return g_request(sys, pos, type, key, a5, a6, a7, a8);
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD ": no portals"); g_ready = 0; return; }
    game = g;
    exe = x;
    KbWorldInstall();
    g_destroyOk = hf->code_matches(game + 0x9DDA5F, "48 8b 05 a2 88 94 02 8b 16 48 8b 0d 31 e5 a8 02 4c 8b 40 08 41 ff 50 60");
    if (!g_dud) Log("WARNING: no dud blast: the pod's mine goes off for real");
    else if (hf->hook(self, game + 0x13C0A80, (void*)RequestDetour, (void**)&g_request) || !g_request)
    { g_dud = 0; Log("WARNING: the minefield's blast request could not be hooked: the pod's mine goes off for real"); }
    else Log("the minefield's blast request is hooked: the Portal Anchor's mine is a dud (blast %u)", g_dud);
    if (!g_destroyOk) Log("the game's unit removal is not the reviewed code: a portal's mine stays when the portal closes");
    g_ready = 1;
    Log("ready%s", g_setPosition ? "" : " (but the warp setters are off: portals stand, nobody goes through)");
}

/* for the Portals HUD: the portals (6 floats each: x, y, z at the frame's foot, its facing x, y, its number from 0) */
HF_MOD_EXPORT int portals_list(unsigned version, float* out, int max)
{
    if (version != 1 || !out || max <= 0 || !g_inMission) return 0;
    int n = g_hudCount;
    if (n > max) n = max;
    memcpy(out, g_hudList, sizeof(float) * 6 * (size_t)n);
    return n;
}
KB_VIEW_EXPORTS(portals)

/* ---- the call-in: the MD-6's hellpod, its deployer throwing nothing (a Thrower record of its own) ------------------ */
static uint64_t g_device;
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0, base = 0;
    uintptr_t r = g_device ? hf->component_record("ThrowerComponentData", g_device, &stride) : 0;
    uintptr_t b = hf->component_record("ThrowerComponentData", HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD, &base);
    if (!r || stride < 0x30) { Log("WARNING: the pod's deployer has no Thrower record: it may throw the MD-6's whole field"); return; }
    if (r == b) { Log("WARNING: the pod's deployer shares the MD-6's Thrower record: left alone (it throws the whole field)"); return; }
    uint32_t salvos = 0, per = 0;
    ReadAt(r + 0x28, &salvos, 4);
    ReadAt(r + 0x2C, &per, 4);
    *(uint32_t*)(r + 0x28) = 1;
    *(uint32_t*)(r + 0x2C) = 1;
    Log("the Portal Anchor's pod throws 1 mine, a dud (the MD-6's: %u salvos of %u)", salvos, per);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Portals " VERSION);
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_MD6_ANTIPERSONNEL_MINEFIELD;  /* a hellpod; its package holds the mine's model */
    st.name = "yui/portals/portal_anchor";
    st.title = "Portal Anchor";
    st.description = "A hellpod sets a portal where it lands, anchored on a mine (a dud), facing you. Walk into a portal to come out of the next one placed after it; the last leads back to the first.";
    st.code = "LDRU";
    st.cooldown = 120;
    st.uses = -1;
    st.category = HF_CATEGORY_SUPPLY;
    HfExplosion dud = {sizeof dud};
    dud.base = MD6_BLAST;
    dud.name = "yui/portals/dud";
    dud.inner_radius = 0.01f;
    dud.outer_radius = 0.01f;
    dud.shockwave_radius = 0.01f;
    g_dud = api->add_explosion(mod, &dud);
    static const char* const own[] = {"ThrowerComponentData", NULL};
    HfEntity dev = {sizeof dev};
    dev.base = HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD;
    dev.name = "yui/portals/anchor_pod";
    dev.own_components = own;
    g_device = api->add_entity(mod, &dev);
    static uint64_t payload[1];
    payload[0] = g_device;
    if (!g_device) { Log("the pod's deployer could not be copied: no Portal Anchor (it would throw a real minefield)"); return 1; }
    st.payload = payload;
    st.payload_count = 1;
    g_type = api->add_stratagem(mod, &st);
    Log(g_type ? "the Portal Anchor is stratagem %u (Left Down Right Up)" : "the Portal Anchor was not added", g_type);
    if (!g_type) return 1;
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
