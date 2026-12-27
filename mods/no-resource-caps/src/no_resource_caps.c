/* No Resource Caps: the most requisition, samples and medals a player can hold, raised.
 *
 * One number a currency, maxCap in the item catalogue, limits both sides:
 *   - The session's backend, which saves the profile. It reads the caps from the session's own copy of the catalogue
 *     (<session>/catalogue/item-catalog.json) the first time an item is added or spent, so that copy is written here at
 *     mod start, before the game has asked for anything. The installation's catalogue is not touched.
 *   - The game's own list (record +0x18), served at login from what the backend read when it started: written in memory
 *     at login (Tick).
 * If the first can't be written the second is left alone: the game would show amounts that are not saved.
 *
 * Each player's profile is their own, on their own machine: nothing to sync in co-op. Forge Credits have no cap. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define VERSION "0.2.0"
#define MOST 2147483647u    /* the game keeps amounts as signed 32-bit numbers: one more reads as -2147483648 */
#define REMOVE_ITEM 0x136F5E0u
#define PROGRESSION 0x347CEF8u

static const HfApi* hf;
static HfMod* self;
static uintptr_t game;
static struct { const char* key; uint32_t mix, cap, was; } g_res[] = {
    {"requisition", 0xD7150EECu, 9999999, 0},
    {"common_samples", 0xEDF6EAF5u, 9999999, 0},
    {"rare_samples", 0xB1ED1C41u, 9999999, 0},
    {"super_samples", 0xDAC0E9DBu, 9999999, 0},
    {"medals", 0x4C19589Fu, 9999999, 0},
};
#define RES (int)(sizeof g_res / sizeof *g_res)
static int g_saved;
#define Log(...) hf->log(self, __VA_ARGS__)

static FILE* Open(const char* path, const wchar_t* mode)
{
    wchar_t w[MAX_PATH * 2];
    return MultiByteToWideChar(CP_UTF8, 0, path, -1, w, MAX_PATH * 2) ? _wfopen(w, mode) : NULL;
}
static int s_bar = 1;                   /* wallet_bar.h */
static void ReadIni(void)
{
    char path[MAX_PATH * 2], line[256], key[64];
    double v;
    snprintf(path, sizeof path, "%s\\no-resource-caps.ini", hf->mod_folder(self));
    FILE* f = Open(path, L"r");
    if (!f) { Log("no-resource-caps.ini not found: the built-in limits"); return; }
    while (fgets(line, sizeof line, f))
        if (sscanf(line, " %63[a-z_] = %lf", key, &v) == 2)
        {
            if (!strcmp(key, "wide_numbers")) s_bar = v != 0;
            for (int i = 0; i < RES; i++)
                if (!strcmp(key, g_res[i].key)) g_res[i].cap = v < 0 ? 0 : v > MOST ? MOST : (uint32_t)v;
        }
    fclose(f);
}

/* An item's own maxCap in the catalogue's text: *at its first digit, *end past its last. An item reads
 * {"itemId":N,...,"buyPrice":[{...}],...,"maxCap":N}, so the end is the brace that closes the one before itemId. */
static int FindCap(const char* text, uint32_t mix, size_t* at, size_t* end)
{
    char id[40];
    snprintf(id, sizeof id, "{\"itemId\":%u,", mix);
    const char* s = strstr(text, id);
    int depth = 0;
    for (const char* p = s; p && *p; p++)
    {
        if (*p == '{') depth++;
        if (*p == '}' && --depth == 0) return 0;
        if (depth == 1 && !strncmp(p, "\"maxCap\":", 9))
        {
            *at = *end = (size_t)(p + 9 - text);
            while (text[*end] >= '0' && text[*end] <= '9') ++*end;
            return *end > *at;
        }
    }
    return 0;
}
/* the session's catalogue copy, with the new caps: written whole beside it, then put in its place */
static int WriteCatalogue(void)
{
    char path[MAX_PATH * 2], fresh[MAX_PATH * 2];
    wchar_t from[MAX_PATH * 2], to[MAX_PATH * 2];
    const char* logs = hf->logs_folder(self);
    if (!logs || !logs[0]) { Log("REFUSED: this session's folder is not known: the caps stay"); return 0; }
    snprintf(path, sizeof path, "%s\\catalogue\\item-catalog.json", logs);
    snprintf(fresh, sizeof fresh, "%s.new", path);
    FILE* f = Open(path, L"rb");
    if (!f) { Log("REFUSED: the session's item catalogue could not be read (%s): the caps stay", path); return 0; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    char* text = size > 0 && size < (64 << 20) ? malloc((size_t)size + 1) : NULL;
    int ok = text && fread(text, 1, (size_t)size, f) == (size_t)size;
    fclose(f);
    if (text) text[size] = 0;
    for (int i = 0; ok && i < RES; i++)
    {
        size_t at, end, length = strlen(text);
        char cap[16];
        if (!FindCap(text, g_res[i].mix, &at, &end)) { Log("REFUSED: %s has no cap where one was expected: the caps stay", g_res[i].key); ok = 0; break; }
        g_res[i].was = (uint32_t)strtoul(text + at, NULL, 10);
        if (g_res[i].cap < g_res[i].was) g_res[i].cap = g_res[i].was;   /* never below the game's: it would take what is held */
        size_t n = (size_t)snprintf(cap, sizeof cap, "%u", g_res[i].cap);
        char* next = malloc(length + n + 1);
        if (!next) { ok = 0; break; }
        memcpy(next, text, at);
        memcpy(next + at, cap, n);
        memcpy(next + at + n, text + end, length - end + 1);
        free(text);
        text = next;
    }
    if (ok)
    {
        size_t length = strlen(text);
        f = Open(fresh, L"wb");
        ok = f && fwrite(text, 1, length, f) == length;
        if (f && fclose(f)) ok = 0;
        ok = ok && MultiByteToWideChar(CP_UTF8, 0, fresh, -1, from, MAX_PATH * 2) && MultiByteToWideChar(CP_UTF8, 0, path, -1, to, MAX_PATH * 2) &&
             MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING);
        if (!ok) Log("REFUSED: the session's item catalogue could not be written: the caps stay");
    }
    free(text);
    return ok;
}

static int Get(uintptr_t at, void* out, size_t size) { return at && hf->read(at, out, size) == 0; }
/* The game's list. At login it is read first and the inventory after it, cut to the caps the list has by then: so the caps
 * go in as soon as the list is there. Looked at every update, for a second login from the title screen. Its places are as
 * RemoveItemAmount's code has them now (HellForge moves the list). */
static uint32_t g_count, g_index, g_records, g_place[RES];
/* how much of a resource the player holds, 0 when it can't be read */
static int64_t Held(int i)
{
    uintptr_t p = 0;
    uint32_t e[2];
    int32_t n = 0;
    return g_records && Get(game + PROGRESSION, &p, 8) && Get(p + g_index + g_place[i] * 24ull, e, 8) && e[1] == g_res[i].mix && Get(p + g_records + e[0] * 0xB8ull + 0xB0, &n, 4) ? n : 0;
}
#include "wallet_bar.h"
static void Tick(HfMod* mod, float dt, void* user)
{
    static int known, told, off;
    (void)mod; (void)dt; (void)user;
    if (off || !game) return;
    uintptr_t f = game + REMOVE_ITEM, p = 0;
    uint32_t n = 0, e[2];
    if (!known)
    {
        if (!Get(game + PROGRESSION, &p, 8) || !p) return;
        if (!hf->code_matches(f, "85 d2 0f 84 91 00 00 00 53 48 83 ec 20 44 8b 91") || !Get(f + 0x10, &g_count, 4) || !Get(f + 0x25, &g_index, 4) || !Get(f + 0x59, &g_records, 4))
        {
            off = 1;
            Log("the game's item list is not the reviewed one: more is saved, but the game does not show it");
            return;
        }
        known = 1;
    }
    if (!Get(game + PROGRESSION, &p, 8) || !p || !Get(p + g_count, &n, 4) || !n || n > 65536) return;
    int all = 1;
    for (int i = 0; i < RES; i++)
    {
        uint32_t cap;
        if (g_place[i] >= n || !Get(p + g_index + g_place[i] * 24ull, e, 8) || e[1] != g_res[i].mix)
            for (g_place[i] = 0; g_place[i] < n; g_place[i]++) if (Get(p + g_index + g_place[i] * 24ull, e, 8) && e[1] == g_res[i].mix) break;
        if (g_place[i] >= n) { all = 0; continue; }
        uintptr_t at = p + g_records + e[0] * 0xB8ull + 0x18;
        if (Get(at, &cap, 4) && cap == g_res[i].was && cap != g_res[i].cap) *(uint32_t*)at = g_res[i].cap;
    }
    if (told || !all || hf->game_state(self) != HF_STATE_SHIP) return;
    told = 1;
    for (int i = 0; i < RES; i++)
    {
        uint32_t cap = 0;
        int32_t held = 0;
        if (!Get(p + g_index + g_place[i] * 24ull, e, 8)) continue;
        uintptr_t r = p + g_records + e[0] * 0xB8ull;
        Get(r + 0x18, &cap, 4);
        Get(r + 0xB0, &held, 4);
        Log("%s: %d held, at most %u (the game's own %u)", g_res[i].key, held, cap, g_res[i].was);
    }
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t size = 0;
    (void)mod; (void)event; (void)user;
    game = hf->module_base("game.dll", &size);
    if (size != 74727424u) { game = 0; Log("game.dll is not build 25480438: the game does not show what is over its own caps"); return; }
    if (s_bar) BarInstall();
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    ReadIni();
    g_saved = WriteCatalogue();
    Log("No Resource Caps " VERSION ": %s", g_saved ? "the profile can hold more this session" : "OFF");
    if (!g_saved) return 0;
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || !api->on_game_thread(mod, Tick, NULL)) Log("the game's own list can't be reached: it does not show what is over its own caps");
    return 0;
}
