/* Black Hole Grenade (Yui 2026-11-30; untested): a new throwable, a copy of the G-16 Impact (its model too, through
 * hellforge-data.json). It bursts where it lands (an explosion of its own, small), opens a black hole there that pulls
 * enemies and Helldivers within 15 m toward it for 3 s, then collapses in the LIFT-182 Warp Pack's displacement blast.
 * Also the co-op test the kits need: the thrower's machine hears its own grenade land and tells everyone; each machine
 * pulls what it simulates (the host the enemies, every player their own Helldiver); the host sets off the blast.
 *
 * 0.1.1 (0.1.0 played solo, Yui: it works; the pull a little weak; tall enemies look wrong pulled; nothing to see while
 *   it pulls): pulled faster (enemies 5 to 18 m/s, Helldivers 2.5 to 8.5); Bile Titans, Factory Striders (and their
 *   guns) and Harvesters are left alone; the hole shows: a copy of the Warp Pack's displacement blast with radii of
 *   5 cm (its look, no reach) set off at the centre every 0.5 s while it pulls (by the host, like the collapse).
 *
 * Facts it rests on (Grenade Probe, 2026-11-30): a thrown Impact is the grenade's own entity (resource 0x7686544F539BB9B7)
 * and its impact explosion (342, ExplosiveComponentData +0x24) names that entity as its source. The model, unit
 * 0x7686544F539BB9B7, is in archive 21e90918df69eff7. Moving an entity: the game's own SetPosition 0x5A2BB0 and
 * SetVelocity 0x4A7550 (the Warp Pack's teleport; the kit base's warp setters), only on this machine's entities with
 * a navigation record (enemies) or its own Helldiver, never a rider or a dead one (they crashed the Slow Probe).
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

#define VERSION "0.1.1"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

#define UNIT "yui/black_hole_grenade/singularity"
#define RADIUS 15.0f
#define PULL_TIME 3.0
#define HOLES 4

static uint32_t g_item, g_marker, g_pulse;
/* not pulled (too tall: they look wrong dragged): resources as Field Promotions' gas list names them */
static const uint64_t kGiants[] = {
    0x9E2E17F2CCCCAFDDull, 0xEF04CB84D097A497ull,                                             /* Bile Titans */
    0x8093204AEA733DAAull, 0xD37E8D120D2836E3ull, 0x30F2DEE2333F227Aull,                      /* Factory Striders */
    0x843D18D4B5512B63ull, 0x390E6B3D2F26BD70ull, 0x1C6981CA2FB69508ull, 0x3AAFBA89B53B0F63ull, /* their guns */
    0x6A7A54D5FB3A6D17ull, 0x48C91E42B9F16512ull,
    0x965EAE5A51ACDD4Aull, 0xD63FCBFF0851B7AFull};                                            /* Harvesters */
static int Giant(uint64_t res)
{
    for (size_t i = 0; i < sizeof kGiants / sizeof kGiants[0]; i++) if (kGiants[i] == res) return 1;
    return 0;
}
static uint64_t g_entity;
static int g_ready;
typedef struct Hole { float at[3]; double until, nextPulse; int blast; unsigned pulled, moved; } Hole;
static Hole g_hole[HOLES];
typedef struct HoleMsg { uint32_t magic; float at[3]; } HoleMsg;
#define MAGIC 0x31484742u /* "BGH1" */

static uint32_t Role(void)
{
    HfSession s = {0};
    if (hf->session) hf->session(self, &s);
    return s.role;
}
static void Open(const float at[3], const char* why)
{
    for (int i = 0; i < HOLES; i++)
        if (g_hole[i].until > g_now && Dist2(g_hole[i].at, at) < 1.0f) return; /* the same hole heard twice */
    Hole* h = &g_hole[0];
    for (int i = 0; i < HOLES; i++) if (g_hole[i].until <= g_now && !g_hole[i].blast) { h = &g_hole[i]; break; }
    memset(h, 0, sizeof *h);
    memcpy(h->at, at, 12);
    h->until = g_now + PULL_TIME;
    h->blast = Role() != HF_SESSION_JOINER;
    Log("a black hole opens at %.1f %.1f %.1f (%s)%s", at[0], at[1], at[2], why, h->blast ? "" : "; the host sets off its blast");
}
/* the pull toward the hole: faster nearer it; only what this machine may move */
static int Pull(uint32_t e, const float p[3], const float at[3], float dt, float base, float extra)
{
    float d[3] = {at[0] - p[0], at[1] - p[1], at[2] + 0.5f - p[2]};
    float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (len > RADIUS || len < 0.6f) return 0;
    float speed = base + extra * (1 - len / RADIUS), step = speed * dt;
    if (step > len - 0.5f) step = len - 0.5f;
    float to[3] = {p[0] + d[0] / len * step, p[1] + d[1] / len * step, p[2] + d[2] / len * step};
    static const float zero[3] = {0, 0, 0};
    g_setVelocity(NULL, e, zero);
    g_setPosition(NULL, e, to);
    return 1;
}
static void HoleFrame(float dt)
{
    int idle = g_setPosition && g_setVelocity && QueryIdle();
    for (int i = 0; i < HOLES; i++)
    {
        Hole* h = &g_hole[i];
        if (h->until <= 0) continue;
        if (g_now < h->until)
        {
            /* the hole's look: its pulse, by the host */
            if (h->blast && g_pulse && g_now >= h->nextPulse)
            {
                int r = hf->spawn_explosion(self, g_pulse, h->at);
                if (r != HF_ACT_WAITING) h->nextPulse = g_now + 0.5;
            }
            if (!idle) continue;
            /* enemies: those this machine simulates (the host's, or solo) */
            for (int k = 0; k < FOES; k++)
            {
                uint32_t e = g_foe[k];
                uint8_t d[24];
                float p[3];
                if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[k] || !(Word(d + 20) & 1) || !UnitNode(Word(d + 12), 0, p)) continue;
                if (Dist2(p, h->at) > RADIUS * RADIUS || Giant(g_foeRes[k]) || !Alive(e) || !Walks(e)) continue;
                if (Pull(e, p, h->at, dt, 5.0f, 13.0f)) h->moved++;
            }
            /* this machine's own Helldiver */
            uint32_t me = atomic_load(&g_avatar);
            uint8_t d[24];
            float p[3];
            if (me && Descriptor(me, d) && (Word(d + 20) & 1) && Alive(me) && PlayerPose(p, NULL) && Pull(me, p, h->at, dt, 2.5f, 6.0f)) h->pulled++;
            continue;
        }
        /* the collapse */
        if (h->blast)
        {
            int r = hf->spawn_explosion(self, HF_EXPLOSION_LIFT182_WARP_PACK_DISPLACEMENT, h->at);
            if (r == HF_ACT_WAITING && g_now < h->until + 2) continue;
            Log("the black hole collapses (blast %s); %u enemy-frames pulled, you %u frames", r == HF_ACT_DONE || r == HF_ACT_REQUESTED ? "set off" : "refused", h->moved, h->pulled);
        }
        else Log("the black hole closes; you were pulled %u frames", h->pulled);
        memset(h, 0, sizeof *h);
    }
}
static void OnExplosion(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)info;
    if (!g_ready || e->type != g_marker) return;
    Open(e->position, "your grenade landed");
    HoleMsg m = {MAGIC, {e->position[0], e->position[1], e->position[2]}};
    if (Role() != HF_SESSION_SOLO && hf->send && hf->send(self, HF_TO_ALL, &m, sizeof m)) Log("could not tell the others about it");
}
static void OnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)info;
    HoleMsg m;
    if (!g_ready || e->bytes != sizeof m) return;
    memcpy(&m, e->data, sizeof m);
    if (m.magic != MAGIC) return;
    Open(m.at, "another player's grenade");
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
    if (!g_inMission) { if (was) { memset(g_foe, 0, sizeof g_foe); memset(g_hole, 0, sizeof g_hole); } return; }
    HoleFrame(dt);
}
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t stride = 0;
    uintptr_t r = g_entity ? hf->component_record("ExplosiveComponentData", g_entity, &stride) : 0;
    if (!r || stride < 0x2C) { Log("its Explosive record was not found: no black hole"); return; }
    uint32_t was = 0;
    ReadAt(r + 0x24, &was, 4);
    *(uint32_t*)(r + 0x24) = g_marker;
    g_ready = 1;
    Log("the grenade bursts in explosion %u (the Impact's: %u)", g_marker, was);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); g_ready = 0; return; }
    game = g;
    exe = x;
    KbWorldInstall();
    Log("ready%s", g_setPosition ? "" : " (but the warp setters are off: nothing will be pulled)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Black Hole Grenade " VERSION);
    HfExplosion burst = {sizeof burst};
    burst.base = 342; /* the Impact's own, kept small: the hole's opening */
    burst.name = "yui/black_hole_grenade/burst";
    burst.inner_radius = 0.5f;
    burst.outer_radius = 1.0f;
    burst.shockwave_radius = 1.0f;
    g_marker = api->add_explosion(mod, &burst);
    HfExplosion pulse = {sizeof pulse};
    pulse.base = HF_EXPLOSION_LIFT182_WARP_PACK_DISPLACEMENT; /* its look, with no reach: the hole while it pulls */
    pulse.name = "yui/black_hole_grenade/hole";
    pulse.inner_radius = 0.05f;
    pulse.outer_radius = 0.05f;
    pulse.shockwave_radius = 0.05f;
    g_pulse = api->add_explosion(mod, &pulse);
    static const char* const own[] = {"ExplosiveComponentData", NULL};
    HfWeapon w = {sizeof w};
    w.base = HF_ITEM_G16_IMPACT;
    w.unit = UNIT;
    w.designation = "G-0";
    w.name = "Singularity";
    w.description = "Bursts where it lands and opens a small black hole that drags everything within 15 m toward it, "
        "enemies and Helldivers alike (not the giants), for 3 seconds, then collapses in a displacement blast. Throw it far.";
    w.own_components = own;
    g_item = g_marker ? api->add_weapon(mod, &w) : 0;
    g_entity = g_item ? api->weapon_entity(g_item) : 0;
    Log(g_item ? "G-0 Singularity is loadout item %08x (entity 0x%016llX), its burst explosion %u" : "the grenade was not added", g_item, (unsigned long long)g_entity, g_marker);
    if (!g_item) return 1;
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_EXPLOSION, OnExplosion, NULL, 0) && api->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
