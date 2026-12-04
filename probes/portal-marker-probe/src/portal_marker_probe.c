/* Portal Marker Probe (yui.portal-marker-probe): research for Portals' map icons. Build 25480438 only.
 * - HUD markers: the game's ping and beacon markers (AddHudMarker game.dll+0x13D0A90, its ring at [game+0x347CE30],
 *   0x58-byte entries, 128 of them) show in the world and on the compass. The probe adds its own to see whether they
 *   also show on the minimap, whether a stratagem's icon can be copied onto one, and whether expiring one removes it.
 *   0.1.0 played: types 5-8 drew the enemy ping in the world only (not on the compass or the minimap), and an icon
 *   written onto a live marker did not change it. So 0.1.1 tries types 7, 21 (the map waypoint's) and 20 (a stratagem
 *   beacon's), all uncategorized (9999 s), and Ctrl+H makes each marker again with the icon written at its creation.
 *   The ring can wrap, so lost markers are re-added once a second. Ctrl+J adds one 6 m ahead (each press the next
 *   type), Ctrl+H copies the icon of the newest stratagem beacon marker (throw any stratagem first) onto them, Ctrl+G
 *   removes them.
 * - The minimap's transform: its item layer (0x18B13D0) maps a world x, y to map units as ((x, y) - origin(+0x120)) *
 *   scale(+0x148) + offset(+0x130) * scale on the map object UpdateMapScreen (0x18A7C60) takes. The probe keeps that
 *   object (a pass-through hook) and logs those values with your position and heading when they change, at most
 *   twice a second. Ctrl+B logs a full snapshot, with the item layer's drawn items. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"

#define VERSION "0.1.1"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"

#define RING 0x347CE30u
#define PEER_ROOT 0x347CEF0u
#define NO_ENTITY 0x348478Cu
#define ADD_MARKER 0x13D0A90u
#define UPDATE_MAP 0x18A7C60u
#define ENTRY 0x58u
#define MAX_MARKS 8

typedef void (*AddHudMarkerFn)(uintptr_t sys, uint64_t peer, uint32_t type, const float* pos, uint32_t entity,
                               uint8_t needsEntity, uint32_t owner, uint32_t arg, uint8_t b2, uint8_t b3);
typedef uint64_t (*Fn6)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static AddHudMarkerFn s_add;
static Fn6 s_update;

/* map objects UpdateMapScreen was given (the minimap, maybe the tactical map) */
static volatile uintptr_t g_maps[4];
static volatile LONG g_mapCalls;
static uint64_t MapDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    /* integer work only before the call: float arguments pass through untouched */
    InterlockedIncrement(&g_mapCalls);
    for (int i = 0; i < 4; i++)
    {
        if (g_maps[i] == (uintptr_t)a) break;
        if (!g_maps[i]) { g_maps[i] = (uintptr_t)a; break; }
    }
    return s_update(a, b, c, d, e, f);
}

/* ---- the probe's markers ---- */
typedef struct Mark { int on; uint32_t type, slot; float pos[3]; unsigned readds; } Mark;
static Mark g_mark[MAX_MARKS];
static int g_nextType;
static const uint32_t kTypes[] = {7, 21, 20, 8};
typedef struct Icon { int have; uint32_t name, kind; uint64_t icon; float colour[4]; } Icon;
static Icon g_icon;

static uintptr_t RingSys(void) { return Pointer(game + RING); }
static int RingEnds(uintptr_t sys, uint32_t* head, uint32_t* tail) { return ReadAt(sys + 8, head, 4) && ReadAt(sys + 0xC, tail, 4); }
static uintptr_t EntryAt(uintptr_t sys, uint32_t i) { return sys + 0x10 + (i & 0x7F) * ENTRY; }

static void LogEntry(const char* what, uintptr_t e)
{
    uint8_t b[ENTRY];
    if (!ReadAt(e, b, sizeof b)) { Log("%s: unreadable", what); return; }
    float p[3], life, age, c[4];
    memcpy(p, b + 4, 12); memcpy(&life, b + 0x10, 4); memcpy(&age, b + 0x14, 4); memcpy(c, b + 0x44, 16);
    Log("%s: type %u at (%.1f %.1f %.1f) life %.1f age %.1f owner %u entity %u flags %08x/%08x name %08x icon %016llx kind %u colour (%.2f %.2f %.2f %.2f)",
        what, Word(b), (double)p[0], (double)p[1], (double)p[2], (double)life, (double)age, Word(b + 0x18), Word(b + 0x20),
        Word(b + 0x1C), Word(b + 0x2C), Word(b + 0x34), (unsigned long long)Quad(b + 0x38), Word(b + 0x40),
        (double)c[0], (double)c[1], (double)c[2], (double)c[3]);
}

static void ApplyIcon(uintptr_t e)
{
    if (!g_icon.have) return;
    hf->write(e + 0x34, &g_icon.name, 4);
    hf->write(e + 0x38, &g_icon.icon, 8);
    hf->write(e + 0x40, &g_icon.kind, 4);
    hf->write(e + 0x44, g_icon.colour, 16);
}

/* adds a marker; its ring slot, or -1 */
static int AddMarker(uint32_t type, const float pos[3], const char* why)
{
    uintptr_t sys = RingSys(), root = Pointer(game + PEER_ROOT);
    uint32_t head, tail, tail2, none = 0;
    uint64_t peer = 0;
    uint32_t me = atomic_load(&g_avatar);
    if (!sys || !RingEnds(sys, &head, &tail)) { Log("%s: no marker ring (not in a mission?)", why); return -1; }
    if (!root || !ReadAt(root + 0xB398, &peer, 8) || !ReadAt(game + NO_ENTITY, &none, 4)) { Log("%s: no peer or no-entity id", why); return -1; }
    s_add(sys, peer, type, pos, none, 0, me, 0, 0, 0);
    if (!RingEnds(sys, &head, &tail2) || tail2 == tail) { Log("%s: type %u refused (ring %u..%u, peer %llx, owner %u)", why, type, head, tail, (unsigned long long)peer, me); return -1; }
    uintptr_t e = EntryAt(sys, tail2 - 1);
    ApplyIcon(e);
    char what[96];
    snprintf(what, sizeof what, "%s: slot %u (ring %u..%u)", why, (tail2 - 1) & 0x7F, head, tail2);
    LogEntry(what, e);
    return (int)((tail2 - 1) & 0x7F);
}

static int Live(uintptr_t e, uint32_t type, const float pos[3])
{
    uint8_t b[0x18];
    float p[3], life, age;
    if (!ReadAt(e, b, sizeof b) || Word(b) != type) return 0;
    memcpy(p, b + 4, 12); memcpy(&life, b + 0x10, 4); memcpy(&age, b + 0x14, 4);
    return life > age && Dist2(p, pos) < 0.04f;
}

static void AddAhead(void)
{
    float pos[3], aim[3];
    if (!PlayerPose(pos, aim)) { Log("Ctrl+J: your Helldiver was not found"); return; }
    float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (n < 0.1f) { aim[0] = 1; aim[1] = 0; n = 1; }
    float at[3] = {pos[0] + 6 * aim[0] / n, pos[1] + 6 * aim[1] / n, pos[2] + 1.5f};
    int k = 0;
    while (k < MAX_MARKS && g_mark[k].on) k++;
    if (k == MAX_MARKS) { Log("Ctrl+J: %d markers already (Ctrl+G removes them)", MAX_MARKS); return; }
    uint32_t type = kTypes[g_nextType++ % 4];
    int slot = AddMarker(type, at, "Ctrl+J add");
    if (slot < 0) return;
    g_mark[k] = (Mark){1, type, (uint32_t)slot, {at[0], at[1], at[2]}, 0};
}

/* the newest live stratagem marker (types 0x0A, 0x14): the game fills its icon from the stratagem's row */
static void TakeIcon(void)
{
    uintptr_t sys = RingSys();
    uint32_t head, tail;
    if (!sys || !RingEnds(sys, &head, &tail)) { Log("Ctrl+H: no marker ring"); return; }
    for (uint32_t i = tail; i != head; i--)
    {
        uintptr_t e = EntryAt(sys, i - 1);
        uint8_t b[ENTRY];
        if (!ReadAt(e, b, sizeof b) || (Word(b) != 0x0A && Word(b) != 0x14)) continue;
        LogEntry("Ctrl+H: the stratagem marker", e);
        g_icon.have = 1;
        g_icon.name = Word(b + 0x34);
        g_icon.icon = Quad(b + 0x38);
        g_icon.kind = Word(b + 0x40);
        memcpy(g_icon.colour, b + 0x44, 16);
        /* 0.1.0: written onto live markers, the icon did not change (the widget takes it when the marker is new), so
         * each marker is made again with the icon written right after the add */
        for (int k = 0; k < MAX_MARKS; k++)
        {
            Mark* m = &g_mark[k];
            if (!m->on) continue;
            uintptr_t old = EntryAt(sys, m->slot);
            float life;
            if (Live(old, m->type, m->pos) && ReadAt(old + 0x10, &life, 4)) hf->write(old + 0x14, &life, 4);
            float at[3] = {m->pos[0], m->pos[1] + 0.15f, m->pos[2]};
            int slot = AddMarker(m->type, at, "Ctrl+H: made again with the icon");
            if (slot < 0) { m->on = 0; continue; }
            m->slot = (uint32_t)slot;
            memcpy(m->pos, at, 12);
        }
        return;
    }
    Log("Ctrl+H: no stratagem marker in the ring (ring %u..%u): throw a stratagem first", head, tail);
}

static void RemoveAll(void)
{
    uintptr_t sys = RingSys();
    int n = 0;
    for (int k = 0; k < MAX_MARKS; k++)
    {
        if (!g_mark[k].on) continue;
        uintptr_t e = sys ? EntryAt(sys, g_mark[k].slot) : 0;
        float life;
        if (e && Live(e, g_mark[k].type, g_mark[k].pos) && ReadAt(e + 0x10, &life, 4)) { hf->write(e + 0x14, &life, 4); n++; }
        g_mark[k].on = 0;
    }
    Log("Ctrl+G: %d marker(s) expired (age = lifetime): do they go from the world and the compass?", n);
}

static void KeepAlive(void)
{
    uintptr_t sys = RingSys();
    if (!sys) return;
    for (int k = 0; k < MAX_MARKS; k++)
    {
        Mark* m = &g_mark[k];
        if (!m->on || Live(EntryAt(sys, m->slot), m->type, m->pos)) continue;
        int found = -1;
        for (uint32_t i = 0; i < 128 && found < 0; i++) if (Live(EntryAt(sys, i), m->type, m->pos)) found = (int)i;
        if (found >= 0) { m->slot = (uint32_t)found; continue; }
        /* the toggle rule removes a marker added within 0.1 m of one of its owner's: step aside */
        float at[3] = {m->pos[0] + ((m->readds & 1) ? -0.15f : 0.15f), m->pos[1], m->pos[2]};
        int slot = AddMarker(m->type, at, "re-add (it was gone)");
        if (slot < 0) continue;
        m->slot = (uint32_t)slot;
        memcpy(m->pos, at, 12);
        m->readds++;
    }
}

/* ---- the minimap's transform ---- */
static float g_last[4][20];
static void LogMaps(int full)
{
    float pos[3] = {0}, aim[3] = {0};
    int have = PlayerPose(pos, aim);
    double heading = have ? atan2((double)aim[1], (double)aim[0]) * 57.29578 : 0;
    for (int i = 0; i < 4; i++)
    {
        uintptr_t m = g_maps[i];
        float f[20];
        if (!m || !ReadAt(m + 0x110, f, sizeof f)) continue;
        int changed = full;
        for (int k = 0; k < 20 && !changed; k++) if (fabsf(f[k] - g_last[i][k]) > 1e-3f) changed = 1;
        if (!changed) continue;
        memcpy(g_last[i], f, sizeof f);
        /* +0x120 origin, +0x130 offset, +0x148 scale (f[4], f[5]; f[8], f[9]; f[14]) */
        float s = f[14];
        double u = have ? ((double)pos[0] - f[4]) * s + (double)f[8] * s : 0, v = have ? ((double)pos[1] - f[5]) * s + (double)f[9] * s : 0;
        Log("map %d (%llx): origin (%.2f %.2f) offset (%.2f %.2f) scale %.5f; you at (%.1f %.1f) heading %.0f -> map (%.2f %.2f)", i,
            (unsigned long long)m, (double)f[4], (double)f[5], (double)f[8], (double)f[9], (double)s, (double)pos[0], (double)pos[1], heading, u, v);
        if (full)
        {
            char line[640];
            int n = snprintf(line, sizeof line, "map %d +0x110..+0x15C:", i);
            for (int k = 0; k < 20 && n < (int)sizeof line - 16; k++) n += snprintf(line + n, sizeof line - n, " %.4g", (double)f[k]);
            Log("%s", line);
            /* the item layer's drawn items: 0x38 each at +0x18CE0 (summed map position, count at +0x30) */
            for (int j = 0; j < 32; j++)
            {
                uint8_t b[0x38];
                if (!ReadAt(m + 0x18CE0 + 0x38u * j, b, sizeof b)) break;
                uint32_t cnt = Word(b + 0x30);
                if (!cnt || cnt > 64) break;
                float x, y;
                memcpy(&x, b, 4); memcpy(&y, b + 4, 4);
                Log("map %d item %d: map (%.2f %.2f) of %u, type %llx", i, j, (double)(x / cnt), (double)(y / cnt), cnt, (unsigned long long)Quad(b + 8));
            }
        }
    }
}

/* ---- the frame ---- */
static int KeyDown(int vk) { return Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(vk) & 0x8000); }

static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[4];
    static double nextAlive, nextMap;
    static const int keys[4] = {'J', 'H', 'G', 'B'};
    g_now += dt;
    if (!game || !s_add) return;
    for (int k = 0; k < 4; k++)
    {
        int d = KeyDown(keys[k]);
        if (d && !prev[k])
        {
            if (k == 0) AddAhead();
            else if (k == 1) TakeIcon();
            else if (k == 2) RemoveAll();
            else { Log("==== Ctrl+B: snapshot (%ld map updates so far) ====", (long)g_mapCalls); LogMaps(1); }
        }
        prev[k] = d;
    }
    if (g_now >= nextAlive) { nextAlive = g_now + 1; KeepAlive(); }
    if (g_now >= nextMap) { nextMap = g_now + 0.5; LogMaps(0); }
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    if (!hf->code_matches(g + ADD_MARKER, "4C 89 4C 24 20 44 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 53 41 55 41 56 41 57"))
    { Log("off: AddHudMarker is not the reviewed code"); return; }
    exe = x;
    game = g;
    s_add = (AddHudMarkerFn)(g + ADD_MARKER);
    if (!hf->code_matches(g + UPDATE_MAP, "40 53 55 48 81 EC E8 00 00 00 44 3B 05 1B CD BD 01 41 8B D8"))
        Log("UpdateMapScreen is not the reviewed code: no minimap logging");
    else if (hf->hook(self, g + UPDATE_MAP, (void*)MapDetour, (void**)&s_update)) Log("UpdateMapScreen could not be hooked: no minimap logging");
    else Log("UpdateMapScreen hooked");
    Log("ready: Ctrl+J adds a marker 6 m ahead (types 7, 21 the waypoint's, 20 the beacon's, 8 in turn), Ctrl+H copies a thrown stratagem's icon onto them, Ctrl+G removes them, Ctrl+B logs the minimap");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Portal Marker Probe " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0)) Log("the weapon event is unavailable: the probe cannot find your Helldiver");
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable: the probe does nothing");
    return 0;
}
