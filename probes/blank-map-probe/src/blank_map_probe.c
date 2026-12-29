/* Blank Map Probe (research): a mission's map is made by a list of named steps. The game writes the list, then runs it row by
 * row; this takes rows out in between, by name.
 *
 * blank-map.txt in %LOCALAPPDATA%\HellForgeMods, read each time a list is written:
 *   planet <number>    only there (none: nowhere; the lists are still logged once each)
 *   skip <name>        every row of that name, or that starts with it when it ends in *
 * No file: nothing is changed. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define ROW 0x19B0u           /* +0 which step (u32), +8.. what it works on, +0x1988 its name, +0x1998 flags */
#define ROWS_MAX 256
#define COUNT 0x19B000u       /* in the list: how many rows; +4 the one being run */
#define WAR 0x347CEE8u        /* game.dll: the war; +0x17A298 the ship's planet */
typedef void* (*BuildFn)(uint8_t* list, void* b, void* c, void* d, void* e, void* f, void* g, void* h);
static const struct { uint32_t rva; const char* pin; const char* what; } kBuild[] = {
    {0xC1A310, "4C 89 4C 24 20 4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08", "the missions'"},
    {0xC272A0, "48 89 5C 24 20 4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08", "the second"},
};
static const HfApi* hf;
static HfMod* self;
static uintptr_t game;
static BuildFn s_build[2];
static char g_file[MAX_PATH], g_skip[96][64];
static int g_skips, g_planet;

static void Settings(void)
{
    char line[160], word[16], name[64];
    g_skips = 0; g_planet = -1;
    FILE* f = fopen(g_file, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "%15s %63s", word, name) == 2)
        {
            if (!strcmp(word, "planet")) g_planet = atoi(name);
            else if (!strcmp(word, "skip") && g_skips < 96) strcpy(g_skip[g_skips++], name);
        }
    fclose(f);
}
static int Skipped(const char* name)
{
    for (int i = 0; i < g_skips; i++)
    {
        size_t n = strlen(g_skip[i]);
        if (n && g_skip[i][n - 1] == '*' ? !strncmp(name, g_skip[i], n - 1) : !strcmp(name, g_skip[i])) return 1;
    }
    return 0;
}
static void Listed(uint8_t* list, int which)
{
    static LONG told[2];
    uint32_t n = 0, out = 0;
    uintptr_t war = 0;
    int32_t planet = -1;
    if (hf->read((uintptr_t)list + COUNT, &n, 4) || !n || n > ROWS_MAX) { hf->log(self, "%s list: %u rows, left alone", kBuild[which].what, n); return; }
    Settings();
    if (!hf->read(game + WAR, &war, 8) && war) hf->read(war + 0x17A298, &planet, 4);
    int first = InterlockedIncrement(&told[which]) == 1, on = g_planet >= 0 && planet == g_planet;
    char gone[900] = "";
    int len = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        uint8_t* r = list + (uintptr_t)i * ROW;
        const char* name = *(const char**)(r + 0x1988);
        char text[64] = "";
        if (!name || hf->read((uintptr_t)name, text, 63)) strcpy(text, "?");
        text[63] = 0;
        if (first) hf->log(self, "%3u step %3x flags %x %s", i, *(uint32_t*)r, *(uint32_t*)(r + 0x1998), text);
        if (on && Skipped(text)) { if (len < 840) len += snprintf(gone + len, sizeof gone - (size_t)len, " %s", text); continue; }
        if (out != i) memcpy(list + (uintptr_t)out * ROW, r, ROW);
        out++;
    }
    *(uint32_t*)(list + COUNT) = out;
    hf->log(self, "%s list, planet %d: %u rows, %u left%s%s", kBuild[which].what, planet, n, out, out < n ? "; out:" : "", gone);
}
static void* Build0(uint8_t* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h) { void* r = s_build[0](a, b, c, d, e, f, g, h); Listed(a, 0); return r; }
static void* Build1(uint8_t* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h) { void* r = s_build[1](a, b, c, d, e, f, g, h); Listed(a, 1); return r; }

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    game = (uintptr_t)GetModuleHandleA("game.dll");
    if (!game || !hf->code_matches(game + kBuild[0].rva, kBuild[0].pin) || !hf->code_matches(game + kBuild[1].rva, kBuild[1].pin)) { hf->log(mod, "off: another build of the game"); return; }
    int a = hf->hook(mod, game + kBuild[0].rva, (void*)Build0, (void**)&s_build[0]), b = hf->hook(mod, game + kBuild[1].rva, (void*)Build1, (void**)&s_build[1]);
    hf->log(mod, "Blank Map Probe 0.1.1: hooks %s, %s", a ? "failed" : "in", b ? "failed" : "in");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api; self = mod;
    DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", g_file, MAX_PATH - 40);
    if (!n || n > MAX_PATH - 40) { api->log(mod, "off: no LOCALAPPDATA"); return 0; }
    strcat(g_file, "\\HellForgeMods\\blank-map.txt");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) api->log(mod, "off: the game's start is not heard");
    return 0;
}
