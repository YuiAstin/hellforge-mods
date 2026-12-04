/* Portal Marker Probe (yui.portal-marker-probe): research for Portals' icons on the minimap. Build 25480438 only.
 *
 * What 0.1.x found (Yui, 2026-12-05): a HUD marker (AddHudMarker, game.dll+0x13D0A90) shows in the world, takes a
 * stratagem's icon only when it is written right after the add, and shows on the compass only as a red dot (types 1-8);
 * no marker type reaches the minimap or the map, and the waypoint type (21) is refused outside the map screen. So
 * Portals' icons on the minimap have to be drawn over it by the mod.
 *
 * 0.2.0 lines that drawing up. The minimap's item layer (0x18B13D0) maps a world x, y to map units as
 * ((x, y) - origin(+0x120)) * scale(+0x148) + offset(+0x130) * scale on the map object UpdateMapScreen (0x18A7C60)
 * takes, and keeps the items it drew at +0x18CE0 (0x38 each: summed map position, count at +0x30). An overlay screen
 * (SDK 17) draws, with a guessed transform:
 * - a cross where it thinks you are (the minimap's centre),
 * - a cyan ring on every item the minimap itself drew (a dropped weapon, a resupply box): when the transform is right,
 *   each ring sits on the game's icon,
 * - a yellow dot on each spot marked with Ctrl+J.
 * Keys (Ctrl held): arrows move the centre (Shift: 5x), Page Up / Page Down zoom, R the rotation (north up, your aim up,
 * the camera up, and each mirrored), B logs the numbers. They are logged on every change, to fix in Portals. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"

#define VERSION "0.2.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"

#define UPDATE_MAP 0x18A7C60u
#define MARKS 8

typedef uint64_t (*Fn6)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static Fn6 s_update;
static volatile uintptr_t g_map;
static volatile LONG g_mapCalls;
static uint64_t MapDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    /* integer work only before the call: float arguments pass through untouched */
    InterlockedIncrement(&g_mapCalls);
    if (!g_map) g_map = (uintptr_t)a;
    return s_update(a, b, c, d, e, f);
}

/* the transform being lined up: centre in screen units (1080 high), screen units per map unit, rotation mode */
static volatile float g_cx = 180, g_cy = 900, g_k = 1.0f;
static volatile int g_mode;   /* 0 north up, 1 aim up, 2 camera up; +3 mirrored */
static const char* const kModes[6] = {"north up", "aim up", "camera up", "north up, mirrored", "aim up, mirrored", "camera up, mirrored"};
static float g_mark[MARKS][2];
static volatile int g_nmark;

/* the camera's forward (Hina's view read: the avatar unit's world object, its camera matrix) */
static int CameraForward(float fwd[2])
{
    uint8_t d[24];
    if (!Descriptor(atomic_load(&g_avatar), d)) return 0;
    uint32_t unit = Word(d + 12), slot = unit & 0x3FFFFF, id = 0;
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects, object, w;
    float m[16];
    if (!registry || !(objects = Pointer(registry + 0x88)) || !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 8, &id, 4) ||
        id != unit || !(w = Pointer(object + 0x18)) || !ReadAt(w + 0x230920, m, 64)) return 0;
    float n = sqrtf(m[4] * m[4] + m[5] * m[5]);
    if (!(n > 0.1f)) return 0;
    fwd[0] = m[4] / n; fwd[1] = m[5] / n;
    return 1;
}

typedef struct View { int ok; float you[2], s, origin[2], offset[2], up[2]; } View;
static void ReadView(View* v)
{
    memset(v, 0, sizeof *v);
    float pos[3], aim[3], f[12];
    uintptr_t m = g_map;
    if (!m || !PlayerPose(pos, aim) || !ReadAt(m + 0x120, f, sizeof f)) return;
    v->origin[0] = f[0]; v->origin[1] = f[1]; v->offset[0] = f[4]; v->offset[1] = f[5]; v->s = f[10];
    if (!(v->s > 0) || !isfinite(v->s)) return;
    v->you[0] = ((pos[0] - v->origin[0]) + v->offset[0]) * v->s;
    v->you[1] = ((pos[1] - v->origin[1]) + v->offset[1]) * v->s;
    int mode = g_mode % 3;
    v->up[0] = 0; v->up[1] = 1;
    if (mode == 1) { float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]); if (n > 0.1f) { v->up[0] = aim[0] / n; v->up[1] = aim[1] / n; } }
    if (mode == 2) { float c[2]; if (CameraForward(c)) { v->up[0] = c[0]; v->up[1] = c[1]; } }
    v->ok = 1;
}
/* a point in map units to the screen */
static void ToScreen(const View* v, const float mp[2], float out[2])
{
    float dx = mp[0] - v->you[0], dy = mp[1] - v->you[1];
    float right = dx * v->up[1] - dy * v->up[0], ahead = dx * v->up[0] + dy * v->up[1];
    if (g_mode >= 3) right = -right;
    out[0] = g_cx + right * g_k;
    out[1] = g_cy - ahead * g_k;
}
static void WorldToMap(const View* v, const float w[2], float out[2])
{
    out[0] = ((w[0] - v->origin[0]) + v->offset[0]) * v->s;
    out[1] = ((w[1] - v->origin[1]) + v->offset[1]) * v->s;
}

/* read on the game thread (the entity lookup may call the game), drawn on the render thread */
static View g_view;
static float g_items[32][2];
static int g_nitems;
static SRWLOCK g_lock = SRWLOCK_INIT;
static void Gather(void)
{
    View v;
    ReadView(&v);
    float items[32][2];
    int n = 0;
    uintptr_t m = g_map;
    for (int j = 0; j < 32 && m && v.ok; j++)
    {
        uint8_t b[0x38];
        if (!ReadAt(m + 0x18CE0 + 0x38u * j, b, sizeof b)) break;
        uint32_t cnt = Word(b + 0x30);
        if (!cnt || cnt > 64) break;
        float mp[2];
        memcpy(mp, b, 8);
        items[n][0] = mp[0] / (float)cnt; items[n][1] = mp[1] / (float)cnt;
        n++;
    }
    AcquireSRWLockExclusive(&g_lock);
    g_view = v;
    memcpy(g_items, items, sizeof items);
    g_nitems = n;
    ReleaseSRWLockExclusive(&g_lock);
}

static int Draw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    View v;
    float items[32][2];
    AcquireSRWLockShared(&g_lock);
    v = g_view;
    memcpy(items, g_items, sizeof items);
    int nitems = g_nitems;
    ReleaseSRWLockShared(&g_lock);
    const HfColour white = HF_RGBA(255, 255, 255, 230), cyan = HF_RGBA(0, 230, 255, 255), yellow = HF_RGBA(255, 220, 0, 255);
    const HfPoint h[2] = {{g_cx - 10, g_cy}, {g_cx + 10, g_cy}}, vt[2] = {{g_cx, g_cy - 10}, {g_cx, g_cy + 10}};
    d->lines(h, 2, white, 2, 0);
    d->lines(vt, 2, white, 2, 0);
    if (!v.ok) return 1;
    for (int j = 0; j < nitems; j++)
    {
        float sp[2];
        ToScreen(&v, items[j], sp);
        d->circle(sp[0], sp[1], 9, 0, cyan, 2);
    }
    int n = g_nmark;
    for (int j = 0; j < n; j++)
    {
        float mp[2], sp[2];
        WorldToMap(&v, g_mark[j], mp);
        ToScreen(&v, mp, sp);
        d->circle(sp[0], sp[1], 5, yellow, HF_RGBA(0, 0, 0, 200), 1);
    }
    return 1;
}

static void LogTransform(const char* why)
{
    View v;
    ReadView(&v);
    Log("%s: centre (%.0f, %.0f) of a 1080-high screen, %.3f units per map unit, %s; map scale %.4f origin (%.1f %.1f) offset (%.1f %.1f) you (%.2f %.2f)",
        why, (double)g_cx, (double)g_cy, (double)g_k, kModes[g_mode], (double)v.s, (double)v.origin[0], (double)v.origin[1],
        (double)v.offset[0], (double)v.offset[1], (double)v.you[0], (double)v.you[1]);
}

static void MarkHere(void)
{
    float pos[3];
    if (!PlayerPose(pos, NULL)) { Log("Ctrl+J: your Helldiver was not found"); return; }
    int k = g_nmark < MARKS ? g_nmark : MARKS - 1;
    g_mark[k][0] = pos[0]; g_mark[k][1] = pos[1];
    g_nmark = k + 1;
    Log("Ctrl+J: spot %d marked at (%.1f %.1f)", k + 1, (double)pos[0], (double)pos[1]);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[9];
    static double nextAdjust;
    static const int keys[9] = {VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_PRIOR, VK_NEXT, 'R', 'B', 'J'};
    g_now += dt;
    if (!game) return;
    Gather();
    int ctrl = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000), shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    float step = shift ? 10.0f : 2.0f;
    int changed = 0;
    for (int k = 0; k < 9; k++)
    {
        int down = ctrl && (GetAsyncKeyState(keys[k]) & 0x8000);
        int fresh = down && !prev[k];
        /* the arrows and zoom repeat while held */
        int repeat = down && k < 6 && g_now >= nextAdjust;
        prev[k] = down;
        if (!fresh && !repeat) continue;
        if (k < 6) nextAdjust = g_now + (fresh ? 0.35 : 0.05);
        switch (k)
        {
        case 0: g_cx -= step; changed = 1; break;
        case 1: g_cx += step; changed = 1; break;
        case 2: g_cy -= step; changed = 1; break;
        case 3: g_cy += step; changed = 1; break;
        case 4: g_k *= shift ? 1.25f : 1.03f; changed = 1; break;
        case 5: g_k /= shift ? 1.25f : 1.03f; changed = 1; break;
        case 6: if (fresh) { g_mode = (g_mode + 1) % 6; changed = 1; } break;
        case 7: if (fresh) LogTransform("Ctrl+B"); break;
        case 8: if (fresh) MarkHere(); break;
        }
    }
    static double nextLog;
    if (changed && g_now >= nextLog) { nextLog = g_now + 0.5; LogTransform("changed"); }
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    exe = x;
    game = g;
    if (!hf->code_matches(g + UPDATE_MAP, "40 53 55 48 81 EC E8 00 00 00 44 3B 05 1B CD BD 01 41 8B D8"))
    { Log("off: UpdateMapScreen is not the reviewed code"); return; }
    if (hf->hook(self, g + UPDATE_MAP, (void*)MapDetour, (void**)&s_update)) { Log("off: UpdateMapScreen could not be hooked"); return; }
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || !hf->add_screen || !hf->screen_show)
    { Log("off: this HellForge has no screens (SDK 17)"); return; }
    HfScreen screen = {sizeof screen, "Portal Marker Probe minimap overlay", 0, 0, NULL, Draw, NULL, NULL};
    int id = hf->add_screen(self, &screen);
    if (!id) { Log("off: the overlay screen was refused"); return; }
    hf->screen_show(self, id, 1);
    Log("ready: line the cyan rings up with the minimap's own item icons. Ctrl+arrows move the centre (Shift: 5x), "
        "Ctrl+Page Up/Down zoom, Ctrl+R the rotation, Ctrl+J marks your spot, Ctrl+B logs the numbers");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Portal Marker Probe " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0)) Log("the weapon event is unavailable: the probe cannot find your Helldiver");
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable: the probe does nothing");
    return 0;
}
