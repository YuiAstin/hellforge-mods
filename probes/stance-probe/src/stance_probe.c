/* Stance Probe (research, Yui 2026-11-30): which of the avatar's state flags mean prone, crouched, sprinting, diving,
 * ragdolled, in a vehicle, climbing... for future kits. Not a release.
 *
 * What it rests on (static research, game.dll build 25480438): the AvatarManager *(game+0x3326D20), its entity ->
 * index map (buckets +0xF8, size +0x100, empty key +0x104, multiplier +0x108; Hina's Aiming reads it), the simulated
 * count +0x70. Each simulated avatar's state flags are three u64 words at +0x53E880, +0x53E888, +0x53E890 +
 * 0x1238 * index (AvatarUpdate's block +0x53D8B0, words +0xFD0/+0xFD8/+0xFE0). In the second word (f1): bit 14 prone,
 * bit 13 crouched (stamina recovery 0x82A2C6.. picks prone, then crouch, then standing), bit 18 aiming down sights.
 * An avatar this machine does not own (descriptor *(+0x110 + 8 * index), byte +0x14 bit 0 clear) is read from a
 * replicated word at +0x547840 + 0x78 * index instead, the same two bits (0x827C13).
 *
 * It logs, for every avatar the map holds: each change of its words as the bits that went on and off, and a label
 * (STAND, CROUCH, PRONE). Ctrl+F7 marks the log (a numbered snapshot of your words) so a moment can be named: press it
 * as you sprint, dive, ride, climb... Solo or co-op. Turn off when done.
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

#define VERSION "0.1.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

#define AVATARS 8
typedef struct Seen { uint32_t entity; int owned; uint64_t w[4]; int known; } Seen;
static Seen g_seen[AVATARS];
static int g_ready;
static unsigned g_lines, g_marks;

static const char* Label(uint64_t f1) { return (f1 >> 14) & 1 ? "PRONE" : (f1 >> 13) & 1 ? "CROUCH" : "STAND"; }
static void Bits(char* out, size_t n, uint64_t on, uint64_t off, const char* word)
{
    size_t k = strlen(out);
    for (int b = 0; b < 64 && k + 16 < n; b++)
    {
        if ((on >> b) & 1) k += snprintf(out + k, n - k, " %s+%d", word, b);
        if ((off >> b) & 1) k += snprintf(out + k, n - k, " %s-%d", word, b);
    }
}
/* every avatar in the map: its index's words (owned: the three flag words and the replicated one; not owned: the
 * replicated one) */
static void Scan(int mark)
{
    uintptr_t m = Pointer(game + 0x3326D20u), buckets;
    uint32_t size = 0, empty = 0, count = 0;
    uint32_t me = atomic_load(&g_avatar);
    if (!m || !ReadAt(m + 0x100, &size, 4) || !ReadAt(m + 0x104, &empty, 4) || !ReadAt(m + 0x70, &count, 4) ||
        !size || (size & (size - 1)) || size > (1u << 16) || !(buckets = Pointer(m + 0xF8)))
        return;
    int slot = 0;
    for (uint32_t k = 0; k < size && slot < AVATARS; k++)
    {
        uint32_t e[2];
        if (!ReadAt(buckets + 8ull * k, e, 8) || e[0] == empty || e[1] == UINT32_MAX || e[1] > 64) continue;
        uint32_t i = e[1];
        uintptr_t desc = Pointer(m + 0x110 + 8ull * i);
        uint8_t own = 0;
        int owned = desc && ReadAt(desc + 0x14, &own, 1) && (own & 1);
        uint64_t w[4] = {0};
        if (owned && i < count) { ReadAt(m + 0x53E880 + 0x1238ull * i, &w[0], 8); ReadAt(m + 0x53E888 + 0x1238ull * i, &w[1], 8); ReadAt(m + 0x53E890 + 0x1238ull * i, &w[2], 8); }
        ReadAt(m + 0x547840 + 0x78ull * i, &w[3], 8);
        Seen* s = &g_seen[slot++];
        const char* who = e[0] == me ? "you" : owned ? "an avatar of this machine" : "another player";
        uint64_t stance = owned && i < count ? w[1] : w[3];
        if (mark)
        {
            Log("MARK %u, %s (entity %u, index %u): %s; f0 %016llX f1 %016llX f2 %016llX replicated %016llX", g_marks, who, e[0], i, Label(stance),
                (unsigned long long)w[0], (unsigned long long)w[1], (unsigned long long)w[2], (unsigned long long)w[3]);
            continue;
        }
        if (s->entity != e[0] || !s->known)
        {
            s->entity = e[0]; s->owned = owned; memcpy(s->w, w, sizeof w); s->known = 1;
            Log("%s (entity %u, index %u, %s): %s; f0 %016llX f1 %016llX f2 %016llX replicated %016llX", who, e[0], i, owned ? "owned here" : "replicated",
                Label(stance), (unsigned long long)w[0], (unsigned long long)w[1], (unsigned long long)w[2], (unsigned long long)w[3]);
            continue;
        }
        if (!memcmp(s->w, w, sizeof w)) continue;
        if (g_lines++ < 3000)
        {
            char line[700];
            snprintf(line, sizeof line, "%.2f %s: %s;", g_now, who, Label(stance));
            static const char* const kWord[4] = {"f0", "f1", "f2", "rep"};
            for (int j = 0; j < 4; j++) Bits(line, sizeof line, w[j] & ~s->w[j], s->w[j] & ~w[j], kWord[j]);
            Log("%s", line);
        }
        memcpy(s->w, w, sizeof w);
    }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR || !s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev;
    g_now += dt;
    if (!g_ready) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission) { if (was) memset(g_seen, 0, sizeof g_seen); return; }
    int k = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F7) & 0x8000);
    if (k && !prev) { g_marks++; Scan(1); }
    prev = k;
    Scan(0);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    if (!hf->code_matches(game + 0x82A2C6, "4d 8b 9c 24 d8 0f 00 00 33 db 4d 8b 94 24 d0 0f 00 00 0f 57 c9 4d 8b 8c 24 e0 0f 00 00") ||
        !hf->code_matches(game + 0x827C13, "49 6b ca 78 4e 8b 8c 21 40 78 54 00 49 8b c9 49 c1 e9 0e 48 c1 e9 0d") ||
        !hf->code_matches(game + 0x827AA9, "f6 41 14 01 0f 84 60 01 00 00"))
    { Log("REFUSED: the avatar's state flags are not where the reviewed code reads them"); return; }
    g_ready = 1;
    Log("ready: in a mission every change of each avatar's state flags is logged; Ctrl+F7 marks the log");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Stance Probe " VERSION ": research (the avatar's state flags: stance and the rest)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
