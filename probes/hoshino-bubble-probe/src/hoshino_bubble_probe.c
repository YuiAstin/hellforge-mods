/* Hoshino Bubble Probe (yui.hoshino-bubble-probe): research for Hoshino's defence-mode EX, a bubble around her that soaks
 * hits. 0.1.x drew the FX-12 relay's bubble unit on her and cancelled her hits: Yui saw hits get through, and asked for a
 * real shield that follows her.
 *
 * 0.2.0: a real one. The FX-12 relay's package is not one HellForge can load on request; the G/SH-39 Shield grenade's is
 * (packages/generated/loadout/shield_grenade), and its deployed bubble is the same kind of shield. Ctrl+B loads that
 * package and spawns the grenade at her feet; for 15 s every entity spawned is logged (to find what the grenade puts
 * out), and the grenade and what spawns within 3 m of it in its first 8 s (not an enemy that happens to drop in
 * nearby) are moved onto her every frame by the Warp Pack's position setter
 * (game.dll+0x5A2BB0, kitbase world's). Ctrl+B again stops following (what was spawned stays where it is).
 * The log says whether the grenade deploys when spawned rather than thrown, and whether the bubble moves with her.
 *
 * 0.2.0 crashed the game the moment it moved the grenade: the Warp Pack's setter is for characters (game.dll+0x5A2C69,
 * writing). 0.2.1 moves nothing: Ctrl+B spawns the grenade at her and logs what it puts out and where; Ctrl+B again
 * removes them. First: does a spawned Shield grenade put up its bubble, and does that bubble stop shots.
 *
 * 0.2.1 played: the grenade spawned and did not deploy, as nothing marked it thrown. 0.2.2 spawns it 1.5 m above her
 * feet and sets its two flag bytes in the throwable table (game.dll+0x33264C0: heads +0x48, flags +0x60, 0x2C a
 * slot; ThrowableUpdate at 0x6C3BD5 moves one only when both are set, "out of the hand" and "flying": Mostima's X
 * reads them) so it falls, lands and goes off like a thrown one. The log shows its slot, the flags before, and what
 * spawns after. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"
#include "hellforge_functions.h"

#define VERSION "0.2.2"
#define BUILD "25480438"
#include "kitbase/kb_core.h"

#define SHIELD_GRENADE 0x1B9AC59697006337ull   /* G/SH-39 Shield */
#define SHIELD_PACKAGE 0xF111FA26003C0DE9ull   /* packages/generated/loadout/shield_grenade */
#define FOLLOW 8

static HfFn_UnitWorldPose s_wpose;
static int s_ready;

static volatile LONG g_avatar;
static int g_on, g_keyB, g_asked;
static double g_now, g_watchUntil, g_askedAt;
static uint32_t g_follow[FOLLOW];
static uint64_t g_followRes[FOLLOW];
static int g_nFollow;
static uint8_t g_context[0x8A0];
static float g_grenadeAt[3];
static uint32_t g_grenade;
static int g_thrOk, g_thrown;

/* the grenade's slot in the throwable table: its two flag bytes set once, "out of the hand" and "flying" */
static void ThrowFrame(void)
{
    uintptr_t m = Pointer(game + 0x33264C0), heads, flags, h;
    uint32_t n = 0;
    if (!g_grenade || g_thrown || !g_thrOk || !m || !(heads = Pointer(m + 0x48)) || !(flags = Pointer(m + 0x60)) || !ReadAt(m + 0x20, &n, 4) || n > 4096) return;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t e;
        uint8_t fl[2], on[2] = {1, 1};
        if (!(h = Pointer(heads + 8u * i)) || !ReadAt(h + 8, &e, 4) || e != g_grenade || !ReadAt(flags + 0x2Cu * i, fl, 2)) continue;
        hf->write(flags + 0x2Cu * i, on, 2);
        g_thrown = 1;
        Log("the grenade is slot %u of %u throwables; its flags were %u %u, now 1 1 (thrown)", i, n, fl[0], fl[1]);
        return;
    }
    if (g_now > g_askedAt + 3 && !g_thrown) { g_thrown = 1; Log("the grenade is not in the throwable table (%u slots): it cannot be thrown this way", n); }
}

static uint32_t AvatarUnit(void)
{
    uint8_t d[24];
    uint32_t av = (uint32_t)g_avatar;
    return av && Descriptor(av, d) && Quad(d) == AVATAR ? Word(d + 12) : 0;
}
static int HerFeet(float p[3])
{
    uint32_t me = AvatarUnit();
    const float* m = me ? s_wpose(me, 0) : NULL;
    if (!m) return 0;
    p[0] = m[12]; p[1] = m[13]; p[2] = m[14];
    return 1;
}

static uint32_t Spawn(uint64_t res, const float at[3])
{
    HfFn_RequestEntitySpawn spawn = hf_fn_RequestEntitySpawn(self);
    uint32_t out = 0;
    if (!spawn) return 0;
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
    return out && out != UINT32_MAX ? out : 0;
}

static void Follow(uint32_t e, uint64_t res)
{
    for (int i = 0; i < g_nFollow; i++) if (g_follow[i] == e) return;
    if (g_nFollow < FOLLOW) { g_follow[g_nFollow] = e; g_followRes[g_nFollow] = res; g_nFollow++; }
}

static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (!g_on || g_now > g_watchUntil || s->resource == AVATAR) return;
    float p[3] = {0, 0, 0};
    uint8_t d[24];
    int has = Descriptor(s->entity, d) && UnitNode(Word(d + 12), 0, p);
    int close = has && g_nFollow && g_now - g_askedAt < 8 && Dist2(p, g_grenadeAt) < 3 * 3;
    Log("  spawned %.1f s after Ctrl+B: entity %u, resource %016llx, %.1f m from the grenade%s", g_now - g_askedAt, s->entity,
        (unsigned long long)s->resource, has ? sqrt(Dist2(p, g_grenadeAt)) : -1.0, close ? ": kept (removed on Ctrl+B)" : "");
    if (close) Follow(s->entity, s->resource);
}

static void OnWeapon(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    if (e->avatar) InterlockedExchange(&g_avatar, (LONG)e->avatar);
}

static void Start(void)
{
    float at[3];
    if (!AvatarUnit() || !HerFeet(at)) { Log("no Helldiver yet (switch weapons once so the probe sees her)"); return; }
    g_on = 1;
    g_asked = 1;
    g_askedAt = g_now;
    g_watchUntil = g_now + 15;
    g_nFollow = 0;
    Log("Ctrl+B: the Shield grenade's package asked for");
}

static void Frame(void)
{
    if (!g_on) return;
    if (g_asked)
    {
        int st = hf->load_package(self, SHIELD_PACKAGE);
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_askedAt + 10) { Log("its package did not load"); g_on = g_asked = 0; } return; }
        if (!st) { Log("its package was refused: %s", hf->last_log(self)); g_on = g_asked = 0; return; }
        g_asked = 0;
        float at[3];
        if (!HerFeet(at)) { g_on = 0; return; }
        at[2] += 1.5f;
        uint32_t g = Spawn(SHIELD_GRENADE, at);
        g_grenade = g;
        g_thrown = 0;
        memcpy(g_grenadeAt, at, sizeof at);
        Log("the Shield grenade spawned at her feet: entity %u", g);
        if (g) Follow(g, SHIELD_GRENADE);
        else g_on = 0;
        return;
    }
    ThrowFrame();
    float me[3];
    if (!HerFeet(me)) return;
    static double next;
    if (g_now >= next && g_now < g_watchUntil + 30)
    {
        next = g_now + 2;
        for (int i = 0; i < g_nFollow; i++)
        {
            uint8_t d[24];
            float p[3];
            int alive = Descriptor(g_follow[i], d) && Quad(d) == g_followRes[i];
            if (alive && UnitNode(Word(d + 12), 0, p))
                Log("  %.0f s: %016llx (%u) is %.1f m from her", g_now - g_askedAt, (unsigned long long)g_followRes[i], g_follow[i], sqrt(Dist2(p, me)));
            else if (!alive) Log("  %.0f s: %016llx (%u) is gone", g_now - g_askedAt, (unsigned long long)g_followRes[i], g_follow[i]);
        }
    }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!s_ready) return;
    int down = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState('B') & 0x8000);
    if (down && !g_keyB)
    {
        if (g_on)
        {
            HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
            void* em = hf_global_EntityManager(self);
            int n = 0;
            for (int i = 0; i < g_nFollow; i++)
            {
                uint8_t d[24];
                if (remove && em && Descriptor(g_follow[i], d) && Quad(d) == g_followRes[i]) { remove(em, g_follow[i]); n++; }
            }
            g_on = g_asked = 0;
            Log("Ctrl+B: %d of %d removed", n, g_nFollow);
        }
        else Start();
    }
    g_keyB = down;
    Frame();
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    s_wpose = (HfFn_UnitWorldPose)hf->function(self, "UnitWorldPose");
    if (!s_wpose && hf->code_matches(exe + 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1"))
        s_wpose = (HfFn_UnitWorldPose)(exe + 0x1FD220);
    g_thrOk = hf->code_matches(game + 0x6C3B90, "4c 8b 5b 60") && hf->code_matches(game + 0x6C3B97, "48 8b 43 48") &&
              hf->code_matches(game + 0x6C3BD5, "47 38 24 1e");
    if (!g_thrOk) Log("the throwable table is not at the reviewed code: the grenade is not thrown");
    s_ready = s_wpose != NULL;
    Log(s_ready ? "ready: Ctrl+B drops a thrown Shield grenade at her (nothing follows her yet); Ctrl+B again removes it" : "off: UnitWorldPose is missing");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hoshino Bubble Probe " VERSION ": a real shield on her");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* the hf_on_ helpers return 0 when subscribed; on_game_thread returns 1 when hooked */
    if (hf_on_weapon(mod, OnWeapon, NULL, 0)) Log("the weapon event is unavailable: the probe cannot tell which Helldiver is you");
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0)) Log("the spawn event is unavailable: what the grenade puts out is not followed");
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable: the keys do nothing");
    return 0;
}
