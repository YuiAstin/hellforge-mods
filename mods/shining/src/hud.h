/* Shining on the Helldiver's own HUD (0.31.0; Yui: "see if we could get the game to draw Shining's HP and status like a
 * player too; just her health is enough, everything else reported as full; and the minimap icon too").
 *
 * Her panel. She is not a player (the game's squad list reads its player slots, and a fifth-wheel slot would be a
 * player to everything else too), so the panel is a screen of the game's own UI (SDK 19's ui_open, an overlay: the
 * game's NoesisGUI draws it, in its fonts) set just above the Helldiver's own panel at the lower left: her tag, her
 * health bar, and her stims shown full. Each player sees it from their own copy of the mod.
 *
 * Her map marker. The map draws one marker for each entity with a ShowOnMap component (its manager at game+0x3326590:
 * +0x00 capacity, +0x0C count, +0x38 entity descriptors, +0x48 places (0x14 each: x y z), +0x50 states (0x18 each: +0
 * discovered, +1 shown, +4 and +8 the icon's size, +0x15 hidden)), by game+0x18B82D0, with the icon its entity type's
 * ShowOnMap data names (game+0x4FEF10 finds it: 0x30 bytes, +8 the sprite, +0x18 and +0x1C its size). Her entity type
 * (the SEAF soldier's) has no such component, so for the length of that one call she is lent a row past the manager's
 * last, and the data lookup answers for her descriptor with a record of the mod's own; both are put back before the
 * call returns, so nothing else in the game ever sees her in the list. The sprite is one of the game's own HUD icons
 * (the stim syringe), named by its resource id: nothing of the game's is shipped. */
#ifndef HUD_H
#define HUD_H
#define SOM_MANAGER 0x3326590
#define SOM_DRAW 0x18B82D0
#define SOM_DATA 0x4FEF10
#define SOM_SPRITE 0x52E63F18F93B309Aull   /* the HUD's stim icon */
static const char kHudXaml[] =
    "<Grid xmlns=\"http://schemas.microsoft.com/winfx/2006/xaml/presentation\" xmlns:x=\"http://schemas.microsoft.com/winfx/2006/xaml\">"
    "<Viewbox Stretch=\"Uniform\"><Grid Width=\"1920\" Height=\"1080\">"
    "<Border x:Name=\"Panel\" HorizontalAlignment=\"Left\" VerticalAlignment=\"Bottom\" Margin=\"44,0,0,152\" Background=\"#70202224\" Padding=\"8,6,12,6\">"
    "<StackPanel Orientation=\"Horizontal\">"
    "<Border BorderBrush=\"#FFE89A3C\" BorderThickness=\"2\" Width=\"40\" Height=\"26\" Margin=\"0,0,12,0\"><TextBlock Text=\"S\" Style=\"{StaticResource Headerstyle}\" FontSize=\"18\" Foreground=\"#FFE89A3C\" HorizontalAlignment=\"Center\" VerticalAlignment=\"Center\"/></Border>"
    "<Grid Width=\"196\" Height=\"18\" VerticalAlignment=\"Center\">"
    "<Border BorderBrush=\"#FFEDEDED\" BorderThickness=\"2,2,0,2\" Width=\"5\" HorizontalAlignment=\"Left\"/>"
    "<Border BorderBrush=\"#FFEDEDED\" BorderThickness=\"0,2,2,2\" Width=\"5\" HorizontalAlignment=\"Right\"/>"
    "<Border x:Name=\"Bar\" Background=\"#FFEDEDED\" Height=\"8\" Width=\"186\" Margin=\"5,0,0,0\" HorizontalAlignment=\"Left\" VerticalAlignment=\"Center\"/>"
    "</Grid>"
    "<TextBlock x:Name=\"Name\" Text=\"SHINING\" Style=\"{StaticResource Body_Medium}\" FontSize=\"16\" Foreground=\"#FFEDEDED\" Margin=\"14,0,0,0\" VerticalAlignment=\"Center\"/>"
    "<TextBlock x:Name=\"Stims\" Text=\"STIMS FULL\" Style=\"{StaticResource Body_Medium}\" FontSize=\"13\" Foreground=\"#B0EDEDED\" Margin=\"14,0,0,0\" VerticalAlignment=\"Center\"/>"
    "</StackPanel></Border>"
    "</Grid></Viewbox></Grid>";
static int g_sqOn, g_mapTagOn;
static int g_hudScreen = -1, g_hudBar = -1, g_hudDown = -1;

/* Game thread, each frame: her panel while she is in the mission */
static void HudFrame(int inMission)
{
    uint32_t she = atomic_load(&g_she);
    int on = i_hud && !g_sqOn && inMission && she && g_sheMax > 0 && hf->ui_open && hf->ui_set && hf->ui_close;   /* 0.32.0: only when the game's own squad list cannot show her (squad.h) */
    if (!on)
    {
        if (g_hudScreen >= 0) { hf->ui_close(self, g_hudScreen); g_hudScreen = -1; }
        return;
    }
    if (g_hudScreen < 0)
    {
        g_hudScreen = hf->ui_open(self, kHudXaml, HF_UI_OVERLAY);
        g_hudBar = g_hudDown = -1;
        Log("her panel on the HUD: %s", g_hudScreen >= 0 ? "opened" : "REFUSED");
        if (g_hudScreen < 0) { i_hud = 0; return; }
    }
    int hp = g_sheHp < 0 ? 0 : g_sheHp > g_sheMax ? g_sheMax : g_sheHp, bar = (int)lroundf(186.0f * (float)hp / (float)g_sheMax), down = hp <= 0;
    if (bar != g_hudBar)
    {
        char n[16];
        snprintf(n, sizeof n, "%d", bar);
        hf->ui_set(self, g_hudScreen, "Bar", "Width", n);
        hf->ui_set(self, g_hudScreen, "Bar", "Background", hp * 4 <= g_sheMax ? "#FFE0503C" : "#FFEDEDED");   /* red under a quarter */
        g_hudBar = bar;
    }
    if (down != g_hudDown) { hf->ui_set(self, g_hudScreen, "Stims", "Text", down ? "DOWN" : "STIMS FULL"); g_hudDown = down; }
}

/* her marker on the map */
static void (*o_somDraw)(uintptr_t map);
static uintptr_t (*o_somData)(uint64_t* descriptor);
static uint64_t* g_somHer;       /* her descriptor, only inside the map's marker pass */
static struct { uint8_t shown, b1, pad[6]; uint64_t sprite, sprite2; float w, h; uint8_t zoom, pad2[3]; uint32_t id; uint8_t f28, f29, f2a, f2b, pad3[4]; } g_somRecord;
static unsigned g_somDrawn, g_somSkipped;
static uintptr_t SomDataDetour(uint64_t* descriptor)
{
    if (descriptor && descriptor == g_somHer) return (uintptr_t)&g_somRecord;
    return o_somData(descriptor);
}
static void SomDrawDetour(uintptr_t map)
{
    HfFn_EntityDescriptor desc = hf_fn_EntityDescriptor(self);
    uint32_t she = atomic_load(&g_she), cap, n;
    uintptr_t mgr = Pointer(game + SOM_MANAGER), ents, places, states;
    uint8_t* d = i_mapIcon && !g_mapTagOn && she && desc && g_sheHp > 0 ? desc(she) : NULL;   /* 0.33.0: only when her tag cannot be drawn (squad.h) */
    float p[3];
    uint8_t keep[8 + 0x14 + 0x18];
    if (!d || !mgr || !UnitPos(she, p)) { o_somDraw(map); return; }
    cap = *(uint32_t*)mgr; n = *(uint32_t*)(mgr + 0xC);
    ents = *(uintptr_t*)(mgr + 0x38); places = *(uintptr_t*)(mgr + 0x48); states = *(uintptr_t*)(mgr + 0x50);
    if (n >= cap || n >= 31 || !ents || !places || !states) { g_somSkipped++; o_somDraw(map); return; }   /* the map has 32 markers */
    memcpy(keep, (void*)(ents + 8ull * n), 8); memcpy(keep + 8, (void*)(places + 0x14ull * n), 0x14); memcpy(keep + 8 + 0x14, (void*)(states + 0x18ull * n), 0x18);
    {
        uint8_t place[0x14] = {0}, state[0x18] = {0};
        float size = 32;
        p[0] += (float)g_somOffset;
        memcpy(place, p, 12);
        state[0] = 1; state[1] = 1; memcpy(state + 4, &size, 4); memcpy(state + 8, &size, 4);
        *(uint64_t**)(ents + 8ull * n) = (uint64_t*)d;
        memcpy((void*)(places + 0x14ull * n), place, 0x14); memcpy((void*)(states + 0x18ull * n), state, 0x18);
    }
    g_somRecord.shown = 1; g_somRecord.b1 = 1; g_somRecord.sprite = SOM_SPRITE; g_somRecord.w = g_somRecord.h = 32;
    *(uint32_t*)(mgr + 0xC) = n + 1;
    g_somHer = (uint64_t*)d;
    o_somDraw(map);
    g_somHer = NULL;
    *(uint32_t*)(mgr + 0xC) = n;
    memcpy((void*)(ents + 8ull * n), keep, 8); memcpy((void*)(places + 0x14ull * n), keep + 8, 0x14); memcpy((void*)(states + 0x18ull * n), keep + 8 + 0x14, 0x18);
    if (!g_somDrawn++) Log("her map marker: drawn (row %u of the map's markers, at %.0f %.0f)", n, (double)p[0], (double)p[1]);
}
static void HudInstall(void)
{
    if (!i_mapIcon) return;
    if (!hf->code_matches(game + SOM_DRAW, "40 55 41 55 41 56 48 8D AC 24 D0 EE FF FF B8 30 12 00 00") || !hf->code_matches(game + SOM_DATA, "48 85 C9 75 03 33 C0 C3 48 8B 09 48 85 C9 75 07 45 33 C9 41 8B C1 C3"))
    { Log("her map marker: the map's code is not the reviewed one: no marker"); return; }
    if (hf->hook(self, game + SOM_DATA, (void*)SomDataDetour, (void**)&o_somData)) { Log("her map marker: the data lookup could not be hooked: no marker"); return; }
    if (hf->hook(self, game + SOM_DRAW, (void*)SomDrawDetour, (void**)&o_somDraw)) { Log("her map marker: the map's marker pass could not be hooked: no marker"); return; }
    Log("her map marker: on");
}
#endif
