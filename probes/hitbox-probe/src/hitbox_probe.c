/* Hitbox Probe (yui.hitbox-probe): can a mod start a melee hit volume of its own? Research for Blaze's chainsaw
 * (docs/research/melee.md). It copies the CQC-2 Saber's hit volume (game.dll+0x3487690), gives the copy an identity
 * of its own, makes it comically large and starts it on you with MeleeHitVolumeStart (game.dll+0x7D38D0), as the
 * Saber's swing does. Then MeleeHitVolumeStop (game.dll+0x7D3C50) ends it.
 *
 *   Ctrl+Shift+J  the giant chainsaw: the Saber's volume x GIANT in size, hitting each enemy again every 0.1 s, for
 *                 HOLD s
 *   Ctrl+Shift+K  a second copy (x3, its own identity) at the same time: do two run together?
 *   Ctrl+Shift+L  stop both now
 *
 * Any weapon in hand: the volume is yours, not the weapon's. The log shows the Saber's volume as read, what each start
 * returned, and the first hits dealt while one is on (target, distance from you, kind, amount). Solo or host. */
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

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"

#define SABER_VOLUME 0x3487690u
#define VOLUME_SIZE 248
#define GIANT 8.0f
#define SECOND 3.0f
#define REPEAT 0.1f
#define HOLD 4.0

typedef uint8_t (*StartFn)(void* unused, uint32_t entity, const void* tmpl);
typedef void (*StopFn)(void* unused, uint32_t entity, const void* tmpl);
static StartFn s_start;
static StopFn s_stop;
static uint8_t g_giant[VOLUME_SIZE], g_second[VOLUME_SIZE];
static int g_ready;
static double g_giantUntil, g_secondUntil;
static uint32_t g_on;          /* the entity the volumes were started on */
static atomic_uint g_logged, g_hits;

static void Show(const char* what, const uint8_t* v)
{
    float f[3], o[3], rep;
    memcpy(f, v + 0x28, 12);
    memcpy(o, v + 0x38, 12);
    memcpy(&rep, v + 0xAC, 4);
    Log("%s: identity %08x, damage row %u, size %.2f %.2f %.2f, node %08x, offset %.2f %.2f %.2f, repeat %.2f s, own hit list %u",
        what, Word(v), Word(v + 4), (double)f[0], (double)f[1], (double)f[2], Word(v + 0x34), (double)o[0], (double)o[1], (double)o[2],
        (double)rep, v[0xE9]);
}
static void Make(uint8_t* out, uint32_t identity, float scale)
{
    memcpy(out, (const void*)(game + SABER_VOLUME), VOLUME_SIZE);
    memcpy(out, &identity, 4);
    for (int i = 0; i < 3; i++) { float s; memcpy(&s, out + 0x28 + 4 * i, 4); s *= scale; memcpy(out + 0x28 + 4 * i, &s, 4); }
    float rep = REPEAT;
    memcpy(out + 0xAC, &rep, 4);
}
static int Ready(void)
{
    if (g_ready) return g_ready > 0;
    g_ready = -1;
    if (!hf->code_matches(game + 0x7D38D0, "48 89 5C 24 10 48 89 7C 24 18 55 41 56 41 57 48 8D AC 24 40 FC FF FF 48 81 EC C0 04 00 00 4C 8B 15 3B")) { Log("off: MeleeHitVolumeStart is not the reviewed code"); return 0; }
    if (!hf->code_matches(game + 0x7D3C50, "4C 8B DC 55 53 56 57 49 8D AB E8 FB FF FF 48 81 EC F8 04 00 00")) { Log("off: MeleeHitVolumeStop is not the reviewed code"); return 0; }
    uint8_t v[VOLUME_SIZE];
    if (!ReadAt(game + SABER_VOLUME, v, sizeof v)) { Log("off: the Saber's volume is not readable"); return 0; }
    s_start = (StartFn)(game + 0x7D38D0);
    s_stop = (StopFn)(game + 0x7D3C50);
    Show("the Saber's volume", v);
    g_ready = 1;
    return 1;
}

static void Start(uint8_t* tmpl, uint32_t identity, float scale, double* until, const char* name)
{
    uint32_t me = atomic_load(&g_avatar);
    if (!Ready()) return;
    if (!me) { Log("you are not known yet: fire a shot first"); return; }
    if (*until) { s_stop(NULL, g_on, tmpl); }
    Make(tmpl, identity, scale);
    Show(name, tmpl);
    uint8_t r = s_start(NULL, me, tmpl);
    g_on = me;
    *until = r ? g_now + HOLD : 0;
    atomic_store(&g_logged, 0);
    Log("%s started on you (%u): %s", name, me, r ? "taken" : "refused (no attack record for you, or no free slot)");
}
static void Stop(uint8_t* tmpl, double* until, const char* name)
{
    if (!*until) return;
    s_stop(NULL, g_on, tmpl);
    *until = 0;
    Log("%s stopped (%u hits dealt while volumes were on)", name, atomic_load(&g_hits));
}

static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    const HfDamagePreEvent* e = (const HfDamagePreEvent*)(const void*)info;
    const HfDamageEvent* d = &e->damage;
    uint32_t me = atomic_load(&g_avatar);
    if (!g_giantUntil && !g_secondUntil) return;
    if (!me || d->target == me) return;
    atomic_fetch_add(&g_hits, 1);
    if (atomic_fetch_add(&g_logged, 1) >= 30) return;
    float p[3];
    double dist = PlayerPose(p, NULL) ? sqrt((p[0] - d->position[0]) * (p[0] - d->position[0]) + (p[1] - d->position[1]) * (p[1] - d->position[1])) : -1;
    Log("  hit: target %u, %.1f m from you, kind %u, amount %d, dealer %u owner %u", d->target, dist, d->kind, d->amount, d->dealer, d->owner);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static int prev[3];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission) { if (was) g_giantUntil = g_secondUntil = 0; return; }
    int mods = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000);
    int k[3] = {mods && (GetAsyncKeyState('J') & 0x8000), mods && (GetAsyncKeyState('K') & 0x8000), mods && (GetAsyncKeyState('L') & 0x8000)};
    if (k[0] && !prev[0]) Start(g_giant, 0xB1A2E001u, GIANT, &g_giantUntil, "the giant chainsaw");
    if (k[1] && !prev[1]) Start(g_second, 0xB1A2E002u, SECOND, &g_secondUntil, "the second copy");
    if (k[2] && !prev[2]) { Stop(g_giant, &g_giantUntil, "the giant chainsaw"); Stop(g_second, &g_secondUntil, "the second copy"); }
    memcpy(prev, k, sizeof prev);
    if (g_giantUntil && g_now >= g_giantUntil) Stop(g_giant, &g_giantUntil, "the giant chainsaw (after its time)");
    if (g_secondUntil && g_now >= g_secondUntil) Stop(g_second, &g_secondUntil, "the second copy (after its time)");
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    if (Ready()) Log("ready: in a mission, fire a shot, then Ctrl+Shift+J the giant chainsaw, Ctrl+Shift+K a second copy with it, Ctrl+Shift+L stop");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hitbox Probe " VERSION ": a melee hit volume of the mod's own (research for Blaze)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) || !api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) ||
        !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
