/* Game Code Dump (yui.image-dump): research only. game.dll is packed on disk; once HellForge reports it decoded, this
 * copies the image as it is in memory (base .. base + SizeOfImage) to <logs folder>\game-dll-<build>.bin on a worker
 * thread, a page at a time (an unreadable page is written as zeros and counted). It writes nothing into the game.
 * It also logs the RVA of a few code patterns, to line the dump up with research leads.
 * Stim test: in a mission, F6 puts status 25 (the stim's own status) on this machine's Helldiver through apply_status,
 * and F7 status 29 (the Experimental Infusion stim), to see whether a stim can be given without the stim's item. Host
 * or solo; each press is logged with the result. */
#include <stdio.h>
#include <stdatomic.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define VERSION "0.1.0"
static const HfApi* g_hf;
static HfMod* g_mod;

static const struct { const char* name; const char* pattern; } kLeads[] = {
    { "lock get",          "48 83 EC 28 4C 8B D1 48 85 C9 75 07 33 C0 48 83 C4 28 C3" },
    { "lock static",       "48 85 C9 74 6C 48 8B 05 ?? ?? ?? ?? 44 8B C1 4C 8B 90 50 2B F1 00" },
    { "faction test",      "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57" },
    { "insert",            "40 53 55 56 57 41 56 48 81 EC D0 00 00 00" },
    { "call site",         "44 8B C3 8B D0 E8 ?? ?? ?? ?? 84 C0 0F 85 5E 01 00 00" },
    { "weapon save",       "48 89 44 24 58 48 89 5C 24 70 48 89 6C 24 60" },
    { "impact select",     "8B 87 B0 00 00 00 85 C0 75 0A 48 8B 41 48 8B 80 24 04 00 00" },
    { "stim flag",         "F6 80 FC 00 00 00 01" },
    { "mode payload",      "49 8B 5D 28 E8 ?? ?? ?? ?? 83 F8 01 75 1B 41 8B 85 40 02 00 00 85 C0 44 0F 45 E0 49 8B 85 48 02 00 00 48 85 C0 48 0F 45 D8" },
    { "stim dispatch",     "8B 54 24 64 E8 ?? ?? ?? ??" },
    { "armory guard 1",    "E8 ?? ?? ?? ?? 48 85 C0 74 08 8B 80 80 00 00 00" },
    { "armory guard 2",    "E8 ?? ?? ?? ?? 48 8B 4C 24 38 44 8B 98 80 00 00 00" },
};

static DWORD WINAPI Dump(LPVOID unused)
{
    size_t size = 0;
    uintptr_t base = g_hf->module_base("game.dll", &size);
    if (!base || size < 0x100000) { g_hf->log(g_mod, "game.dll not found"); return 0; }
    for (unsigned i = 0; i < sizeof kLeads / sizeof kLeads[0]; i++)
    {
        uintptr_t at = g_hf->find_pattern("game.dll", kLeads[i].pattern);
        g_hf->log(g_mod, "pattern %-14s %s0x%llX", kLeads[i].name, at ? "game.dll+" : "not found ", (unsigned long long)(at ? at - base : 0));
    }
    const char* folder = g_hf->logs_folder ? g_hf->logs_folder(g_mod) : "";
    if (!folder || !*folder) { g_hf->log(g_mod, "no logs folder"); return 0; }
    char path[MAX_PATH * 3];
    snprintf(path, sizeof path, "%s\\game-dll-%s.bin", folder, g_hf->build_id ? g_hf->build_id() : "unknown");
    wchar_t wide[MAX_PATH * 2];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, MAX_PATH * 2)) { g_hf->log(g_mod, "bad path"); return 0; }
    HANDLE f = CreateFileW(wide, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) { g_hf->log(g_mod, "cannot create %s (error %lu)", path, GetLastError()); return 0; }
    static unsigned char page[0x1000];
    size_t bad = 0;
    for (size_t off = 0; off < size; off += sizeof page)
    {
        size_t n = size - off < sizeof page ? size - off : sizeof page;
        if (g_hf->read(base + off, page, n)) { memset(page, 0, n); bad++; }
        DWORD wrote = 0;
        if (!WriteFile(f, page, (DWORD)n, &wrote, NULL) || wrote != n) { g_hf->log(g_mod, "write failed at 0x%llX", (unsigned long long)off); break; }
    }
    CloseHandle(f);
    g_hf->log(g_mod, "saved game.dll (base 0x%llX, %llu bytes; %llu unreadable pages as zeros) to %s",
        (unsigned long long)base, (unsigned long long)size, (unsigned long long)bad, path);
    return 0;
}
static atomic_uint g_avatar;
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (p->local && p->entity && info->kind == HF_ON_PLAYER_SPAWN) atomic_store(&g_avatar, p->entity);
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int was8, was9;
    int is8 = (GetAsyncKeyState(VK_F6) & 0x8000) != 0, is9 = (GetAsyncKeyState(VK_F7) & 0x8000) != 0;
    if ((is8 && !was8) || (is9 && !was9))
    {
        uint32_t status = is8 && !was8 ? 25u : 29u, avatar = atomic_load(&g_avatar);
        int r = avatar ? g_hf->apply_status(g_mod, avatar, status, 1000) : 0;
        g_hf->log(g_mod, "stim test: status %u on your Helldiver (entity %u): %s%s", status, avatar, r ? "applied" : "refused: ",
            r ? "" : (avatar ? (g_hf->last_log ? g_hf->last_log(g_mod) : "") : "no Helldiver yet"));
    }
    was8 = is8;
    was9 = is9;
}
static void Ready(HfMod* mod, HfEvent event, void* user)
{
    HANDLE t = CreateThread(NULL, 0, Dump, NULL, 0, NULL);
    if (t) CloseHandle(t); else Dump(NULL);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 13) return 1;
    g_hf = hf;
    g_mod = mod;
    hf->log(mod, "Game Code Dump %s: game.dll is copied once entities are ready; F6 / F7 in a mission: stim status 25 / 29 on you", VERSION);
    if (hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL)) return 1;
    if (!hf->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) || !hf->on_game_thread(mod, Tick, NULL))
        hf->log(mod, "stim test off: player events or the game thread unavailable");
    return 0;
}
