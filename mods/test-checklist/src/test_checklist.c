/* Test Checklist (yui.test-checklist): a to-do list of what to test, over the game, that ticks itself.
 *
 * checklist.txt in the mod folder (written by whoever prepares a test round; the mod only reads it, at the game's start):
 *   # a comment
 *   open = F11                       the key of the full list (a mouse screen); F11 when not given
 *   [Decoy Probe 0.1.0]              a group: the mod being tested
 *   key End x4 | Spawn a decoy and taunt | Enemies on you turn to it; try all 4 kinds, SEAF first
 *   key Shift+Insert | ...           ticks after that key is pressed (x4: four times) in a mission, the game in front
 *   spawn a20683199dfc19e8 | ...     ticks when an entity of that resource spawns (throw a TM-1, say)
 *   stratagem 156 | ...              ticks when a stratagem of that type is called
 *   do | Note how bugs react | ...   ticked by hand, on the full list
 * Each line: what ticks it | the task | what to look for (optional).
 *
 * In a mission a small list sits top right: each task with its box, the next one's "look for" under it. The open key shows
 * the full list with every "look for"; a click on a task ticks or unticks it, and buttons hide the small list or reset.
 * Ticks are this session's only (mod folders are read-only while the game runs); each tick is written to the log, so the
 * log says what was tested. */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"

#define VERSION "0.1.0"
#include "kitbase/kb_core.h"

enum { T_KEY, T_SPAWN, T_STRAT, T_DO };
#define ITEMS 48
typedef struct Item
{
    int type, group, need, count, done;
    Key key;
    uint64_t res;
    uint32_t strat;
    char task[120], look[200], what[40];
} Item;
static Item g_it[ITEMS];
static int g_n;
static char g_group[12][64];
static int g_groups;
static Key g_open = {VK_F11, 0, "F11"};
static volatile int g_mission, g_showSmall = 1;
static int g_small = -1, g_full = -1;

static void Tick_(Item* it, const char* how)
{
    if (it->done) return;
    it->count++;
    if (it->count < it->need) { Log("progress: [%s] %s (%s %d/%d)", g_group[it->group], it->task, how, it->count, it->need); return; }
    it->done = 1;
    Log("DONE: [%s] %s (%s)", g_group[it->group], it->task, how);
}
static void Trim(char* s)
{
    char* a = s;
    while (*a && isspace((unsigned char)*a)) a++;
    memmove(s, a, strlen(a) + 1);
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}
static void Load(void)
{
    char path[1024], line[512];
    snprintf(path, sizeof path, "%s\\checklist.txt", hf->mod_folder(self));
    FILE* f = OpenUtf8(path, L"rb");
    if (!f) { Log("no checklist.txt in %s: nothing to show", hf->mod_folder(self)); return; }
    snprintf(g_group[0], sizeof g_group[0], "Tests");
    int group = 0, bad = 0;
    while (fgets(line, sizeof line, f))
    {
        if ((unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF) memmove(line, line + 3, strlen(line + 3) + 1);
        Trim(line);
        if (!line[0] || line[0] == '#') continue;
        if (line[0] == '[')
        {
            char* e = strchr(line, ']');
            if (e) *e = 0;
            if (g_groups < 12) { group = g_groups++; snprintf(g_group[group], sizeof g_group[group], "%s", line + 1); }
            continue;
        }
        if (!strncmp(line, "open", 4) && strchr(line, '=') && !strchr(line, '|'))
        {
            char* v = strchr(line, '=') + 1;
            Trim(v);
            Key k;
            if (ParseKey(v, &k)) g_open = k;
            else Log("checklist: open key \"%s\" not understood: F11", v);
            continue;
        }
        if (g_n >= ITEMS) { bad++; continue; }
        if (!g_groups) g_groups = 1;
        Item* it = &g_it[g_n];
        memset(it, 0, sizeof *it);
        it->group = group;
        it->need = 1;
        char* p1 = strchr(line, '|');
        char* p2 = p1 ? strchr(p1 + 1, '|') : NULL;
        if (!p1) { bad++; Log("checklist: no task in \"%s\"", line); continue; }
        *p1 = 0;
        if (p2) { *p2 = 0; snprintf(it->look, sizeof it->look, "%s", p2 + 1); Trim(it->look); }
        snprintf(it->task, sizeof it->task, "%s", p1 + 1);
        Trim(it->task);
        char spec[160];
        snprintf(spec, sizeof spec, "%s", line);
        Trim(spec);
        char* x = strstr(spec, " x");
        if (x && isdigit((unsigned char)x[2])) { it->need = atoi(x + 2); if (it->need < 1) it->need = 1; if (it->need > 99) it->need = 99; *x = 0; }
        if (!strncmp(spec, "key ", 4))
        {
            char* k = spec + 4;
            Trim(k);
            if (!ParseKey(k, &it->key)) { bad++; Log("checklist: key \"%s\" not understood", k); continue; }
            it->type = T_KEY;
            snprintf(it->what, sizeof it->what, "%s", it->key.label);
        }
        else if (!strncmp(spec, "spawn ", 6)) { it->type = T_SPAWN; it->res = strtoull(spec + 6, NULL, 16); snprintf(it->what, sizeof it->what, "spawn"); }
        else if (!strncmp(spec, "stratagem ", 10)) { it->type = T_STRAT; it->strat = (uint32_t)strtoul(spec + 10, NULL, 10); snprintf(it->what, sizeof it->what, "stratagem"); }
        else if (!strncmp(spec, "do", 2)) { it->type = T_DO; snprintf(it->what, sizeof it->what, "by hand"); }
        else { bad++; Log("checklist: \"%s\" is not key / spawn / stratagem / do", spec); continue; }
        if (it->need > 1) { size_t n = strlen(it->what); snprintf(it->what + n, sizeof it->what - n, " x%d", it->need); }
        g_n++;
    }
    fclose(f);
    Log("checklist: %d tasks in %d groups (%d lines not understood); the full list on %s", g_n, g_groups, bad, g_open.label);
    for (int i = 0; i < g_n; i++) Log("  [%s] %s: %s", g_group[g_it[i].group], g_it[i].what, g_it[i].task);
}

/* ---- ticking ------------------------------------------------------------------------------------------------------ */
static int Mods(void)
{
    return (GetAsyncKeyState(VK_SHIFT) & 0x8000 ? KM_SHIFT : 0) | (GetAsyncKeyState(VK_CONTROL) & 0x8000 ? KM_CTRL : 0) |
           (GetAsyncKeyState(VK_MENU) & 0x8000 ? KM_ALT : 0);
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static uint8_t prev[ITEMS];
    int f = Focused(), m = Mods();
    g_mission = hf->game_state ? hf->game_state(self) == HF_STATE_MISSION : 0;
    for (int i = 0; i < g_n; i++)
    {
        Item* it = &g_it[i];
        if (it->type != T_KEY) continue;
        int down = f && (GetAsyncKeyState(it->key.vk) & 0x8000) != 0;
        if (down && !prev[i] && g_mission && m == it->key.mods) Tick_(it, it->key.label);
        prev[i] = (uint8_t)down;
    }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    for (int i = 0; i < g_n; i++) if (g_it[i].type == T_SPAWN && g_it[i].res == s->resource) Tick_(&g_it[i], "spawned");
}
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* s = (const HfStratagemEvent*)info;
    for (int i = 0; i < g_n; i++) if (g_it[i].type == T_STRAT && g_it[i].strat == s->type) Tick_(&g_it[i], "called");
}

/* ---- drawing ------------------------------------------------------------------------------------------------------ */
#define C_BG HF_RGBA(10, 12, 14, 200)
#define C_EDGE HF_RGBA(255, 230, 0, 160)
#define C_TEXT HF_RGBA(235, 235, 235, 255)
#define C_DIM HF_RGBA(150, 150, 150, 255)
#define C_DONE HF_RGBA(110, 200, 110, 255)
#define C_LOOK HF_RGBA(200, 190, 120, 255)
static int Left(void) { int n = 0; for (int i = 0; i < g_n; i++) n += !g_it[i].done; return n; }
static void Box(const HfDraw* d, float x, float y, int done, float s)
{
    d->rect(x, y - s / 2, x + s, y + s / 2, done ? C_DONE : HF_RGBA(0, 0, 0, 0), done ? C_DONE : C_TEXT, 1.5f);
}
/* text cut to a width, with "..." */
static void Fit(const HfDraw* d, char* out, size_t n, const char* in, float size, float w)
{
    snprintf(out, n, "%s", in);
    if (d->text_width(out, size, HF_FACE_BODY) <= w) return;
    size_t l = strlen(out);
    while (l > 3 && d->text_width(out, size, HF_FACE_BODY) > w) { l--; while (l && ((unsigned char)out[l] & 0xC0) == 0x80) l--; memcpy(out + l, "...", 4); }
}
static int DrawSmall(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    if (!g_mission || !g_showSmall || !g_n) return 1;
    int left = Left();
    if (!left) return 1;
    float w = 440, x1 = d->width - 24, x0 = x1 - w, y = 150, row = 24;
    int rows = 0, next = -1;
    for (int i = 0; i < g_n && rows < 10; i++) { rows++; if (next < 0 && !g_it[i].done) next = i; }
    float h = 44 + rows * row + (next >= 0 && g_it[next].look[0] ? row : 0);
    d->rect(x0, y, x1, y + h, C_BG, C_EDGE, 1.5f);
    char head[96], buf[256];
    snprintf(head, sizeof head, "TESTS  %d / %d left   (%s: full list)", left, g_n, g_open.label);
    d->text(x0 + 12, y + 18, head, 15, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    float yy = y + 42;
    int shown = 0, lastGroup = -1;
    for (int i = 0; i < g_n && shown < 10; i++, shown++)
    {
        Item* it = &g_it[i];
        if (it->group != lastGroup && g_groups > 1) { lastGroup = it->group; }
        Box(d, x0 + 12, yy, it->done, 12);
        char t[200];
        snprintf(t, sizeof t, "%s  -  %s", it->what, it->task);
        Fit(d, buf, sizeof buf, t, 15, w - 44);
        d->text(x0 + 32, yy, buf, 15, HF_FACE_BODY, HF_ALIGN_LEFT, it->done ? C_DIM : C_TEXT);
        yy += row;
        if (i == next && it->look[0])
        {
            Fit(d, buf, sizeof buf, it->look, 13, w - 44);
            d->text(x0 + 32, yy, buf, 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_LOOK);
            yy += row;
        }
    }
    return 1;
}
static int Button(const HfDraw* d, const HfInput* in, float x0, float y0, float x1, float y1, const char* label)
{
    int over = in->x >= x0 && in->x <= x1 && in->y >= y0 && in->y <= y1;
    d->rect(x0, y0, x1, y1, over ? HF_RGBA(60, 55, 10, 230) : HF_RGBA(30, 30, 30, 230), C_EDGE, 1.5f);
    d->text((x0 + x1) / 2, (y0 + y1) / 2, label, 15, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_TEXT);
    return over && (in->pressed & HF_MOUSE_LEFT);
}
static int DrawFull(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    d->backdrop(0.55f, 0.3f, 4);
    float w = 1100, x0 = (d->width - w) / 2, x1 = x0 + w, y0 = 90, y1 = 1000;
    d->rect(x0, y0, x1, y1, HF_RGBA(12, 14, 16, 235), C_EDGE, 2);
    char head[96];
    snprintf(head, sizeof head, "TEST CHECKLIST   %d of %d done", g_n - Left(), g_n);
    d->text(x0 + 24, y0 + 30, head, 22, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    if (Button(d, in, x1 - 380, y0 + 14, x1 - 200, y0 + 46, g_showSmall ? "HIDE SMALL LIST" : "SHOW SMALL LIST")) g_showSmall = !g_showSmall;
    if (Button(d, in, x1 - 184, y0 + 14, x1 - 24, y0 + 46, "RESET"))
    {
        for (int i = 0; i < g_n; i++) g_it[i].done = g_it[i].count = 0;
        Log("reset: every task unticked");
    }
    static float scroll;
    scroll -= in->wheel * 40;
    if (scroll < 0) scroll = 0;
    d->clip_push(x0, y0 + 60, x1, y1 - 10);
    float y = y0 + 80 - scroll, top = y;
    int lastGroup = -1;
    char buf[300];
    for (int i = 0; i < g_n; i++)
    {
        Item* it = &g_it[i];
        if (it->group != lastGroup)
        {
            lastGroup = it->group;
            y += 8;
            d->text(x0 + 24, y, g_group[it->group], 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
            y += 30;
        }
        float rowTop = y - 14, rowBottom = y + (it->look[0] ? 40 : 16);
        int over = in->x >= x0 && in->x <= x1 && in->y >= rowTop && in->y <= rowBottom && in->y > y0 + 60 && in->y < y1 - 10;
        if (over) d->rect(x0 + 12, rowTop, x1 - 12, rowBottom, HF_RGBA(255, 230, 0, 25), 0, 0);
        if (over && (in->pressed & HF_MOUSE_LEFT))
        {
            it->done = !it->done;
            it->count = it->done ? it->need : 0;
            Log("%s by hand: [%s] %s", it->done ? "DONE" : "unticked", g_group[it->group], it->task);
        }
        Box(d, x0 + 28, y, it->done, 16);
        if (it->need > 1 && !it->done) snprintf(buf, sizeof buf, "%s  (%d/%d)", it->what, it->count, it->need);
        else snprintf(buf, sizeof buf, "%s", it->what);
        d->text(x0 + 56, y, buf, 16, HF_FACE_TITLE, HF_ALIGN_LEFT, it->done ? C_DIM : C_EDGE);
        d->text(x0 + 260, y, it->task, 17, HF_FACE_BODY, HF_ALIGN_LEFT, it->done ? C_DIM : C_TEXT);
        y += 24;
        if (it->look[0]) { snprintf(buf, sizeof buf, "look for: %s", it->look); d->text(x0 + 260, y, buf, 15, HF_FACE_BODY, HF_ALIGN_LEFT, C_LOOK); y += 24; }
        y += 10;
    }
    d->clip_pop();
    float content = y - top, view = (y1 - 10) - (y0 + 60);
    if (scroll > content - view + 40) scroll = content - view + 40 > 0 ? content - view + 40 : 0;
    d->text(x0 + 24, y1 - 24, "Click a task to tick it.  Esc or the key closes.", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    return 1;
}
static void Opened(void* user, int open) { if (open) Log("full list opened: %d of %d done", g_n - Left(), g_n); }

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    static int once;
    if (once++) return;
    if (!hf->add_screen) { Log("this HellForge has no screens: no list"); return; }
    HfScreen s = {sizeof s};
    s.name = "Test checklist (small)";
    s.draw = DrawSmall;
    g_small = hf->add_screen(self, &s);
    HfScreen full = {sizeof full};
    full.name = "Test checklist";
    full.key = (uint32_t)g_open.vk;
    full.flags = HF_SCREEN_MODAL;
    full.draw = DrawFull;
    full.opened = Opened;
    g_full = hf->add_screen(self, &full);
    if (g_small > 0) hf->screen_show(self, g_small, 1);
    Log("screens: small list %d, full list %d (key %s%s)", g_small, g_full, g_open.label, g_open.mods ? ": modifiers are ignored by the screen key" : "");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17) return 1;
    Log("Test Checklist " VERSION);
    Load();
    api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL);
    int ok = api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable: only ticks by hand");
    return 0;
}
