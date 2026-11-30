/* Portals (Yui 2026-12-01; untested): a stratagem, the Portal Anchor (Left, Down, Right, Up; 2 minutes' cooldown, no
 * limit on uses), that sets a portal where it lands. Its hellpod drops one anti-tank mine there, the portal's device,
 * and a frame stands in front of it, facing the one who threw it (drawn by the Portals HUD). Walk into a portal and you
 * come out of the next one placed after it; the last one leads back to the first. As many portals as are placed
 * (max_portals: the oldest goes once there are more).
 *
 * Co-op: everyone needs the mod. The thrower's game places the portal and tells the others; every game draws them and
 * moves its own Helldiver through them. Portals last the mission.
 *
 * Facts it rests on: the Warp Pack's own position and velocity setters (game.dll 0x5A2BB0 and 0x4A7550, the kit base's
 * warp setters, as Faelynn's Loyal Dash teleports with them) on this machine's own Helldiver; the game's raycast for the
 * ground (Destroyer's filter and flags); HF_ON_STRATAGEM's beacon; the MD-17's mine deployer, a copy of its own with
 * ThrowerComponentData's salvos (+0x28) and mines per salvo (+0x2C) at 1 (fields unverified: the log says what it set).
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

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

/* the portal: a frame W m wide and H m tall standing OFFSET m in front of the beacon (toward the thrower, clear of the
 * hellpod), its trigger DEPTH m either side of its face */
#define WIDTH 2.0f
#define HEIGHT 3.0f
#define OFFSET 2.5f
#define DEPTH 0.6f
#define EXIT 1.6f       /* you come out this far in front of the next portal */
#define PORTALS 64
#define MAX_PORTALS 0   /* 0: no limit; else the oldest goes past this many */
#define GROUND_FILTER 0x393D9518u
#define GROUND_FLAGS 0x80000009u

static uint32_t g_type;            /* the Portal Anchor's StratagemType */
static uint64_t g_device;          /* its mine deployer (a copy of the MD-17's) */
static int g_ready;

typedef struct Portal { float c[3], n[2]; } Portal;
static Portal g_portal[PORTALS];
static int g_count;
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
static void Add(const float c[3], const float n[2], const char* who)
{
    for (int i = 0; i < g_count; i++)
        if (Dist2(g_portal[i].c, c) < 0.25f) return; /* the same portal heard twice */
    if (g_count == PORTALS || (MAX_PORTALS > 0 && g_count >= MAX_PORTALS))
    {
        memmove(g_portal, g_portal + 1, sizeof g_portal[0] * (size_t)(g_count - 1));
        g_count--;
        Log("the oldest portal closes (%d at most)", MAX_PORTALS > 0 ? MAX_PORTALS : PORTALS);
    }
    Portal* p = &g_portal[g_count++];
    memcpy(p->c, c, 12);
    memcpy(p->n, n, 8);
    Log("portal %d of %d at %.1f %.1f %.1f facing %.2f %.2f (%s)%s", g_count, g_count, c[0], c[1], c[2], n[0], n[1], who,
        g_count < 2 ? ": it leads nowhere until a second one stands" : "");
}
/* the thrower's game: the portal's place once the ground there can be asked */
static void PlaceFrame(void)
{
    if (!g_pending) return;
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
    memcpy(g_pendN, n, 8);
    g_pendT0 = g_now;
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
        }
        return;
    }
    PlaceFrame();
    JumpFrame();
    HudCopy();
}
/* one mine, not a field: the copy's own Thrower record */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0, base = 0;
    uintptr_t r = g_device ? hf->component_record("ThrowerComponentData", g_device, &stride) : 0;
    uintptr_t b = hf->component_record("ThrowerComponentData", HF_ENTITY_MD17_ANTITANK_MINES, &base);
    if (!r || stride < 0x30) { Log("its mine deployer has no Thrower record: the hellpod drops the MD-17's whole field"); return; }
    if (r == b) { Log("its mine deployer shares the MD-17's Thrower record: left alone (the hellpod drops the whole field)"); return; }
    uint32_t salvos = 0, per = 0;
    ReadAt(r + 0x28, &salvos, 4);
    ReadAt(r + 0x2C, &per, 4);
    *(uint32_t*)(r + 0x28) = 1;
    *(uint32_t*)(r + 0x2C) = 1;
    Log("the Portal Anchor's hellpod drops 1 mine (the MD-17's: %u salvos of %u)", salvos, per);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD ": no portals"); g_ready = 0; return; }
    game = g;
    exe = x;
    KbWorldInstall();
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

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Portals " VERSION);
    static const char* const own[] = {"ThrowerComponentData", NULL};
    HfEntity dev = {sizeof dev};
    dev.base = HF_ENTITY_MD17_ANTITANK_MINES;
    dev.name = "yui/portals/anchor";
    dev.own_components = own;
    g_device = api->add_entity(mod, &dev);
    static uint64_t payload[1];
    payload[0] = g_device;
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_MD17_ANTITANK_MINES;
    st.name = "yui/portals/portal_anchor";
    st.title = "Portal Anchor";
    st.description = "Sets a portal where it lands: its hellpod drops a mine to anchor it, and the portal stands in front of it, "
        "facing you. Walk into a portal to come out of the next one placed after it; the last leads back to the first.";
    st.code = "LDRU";
    st.cooldown = 120;
    st.uses = -1;
    if (g_device) { st.payload = payload; st.payload_count = 1; }
    st.category = HF_CATEGORY_SUPPLY;
    g_type = api->add_stratagem(mod, &st);
    Log(g_type ? "the Portal Anchor is stratagem %u (Left Down Right Up), its mine deployer 0x%016llX" : "the Portal Anchor was not added",
        g_type, (unsigned long long)g_device);
    if (!g_type) return 1;
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
