/* Night Probe (research, Yui 2026-12-01): can a mod turn the sun, moon and sky light off so only local lights (weapon
 * flashlights, flares, fire, explosions) light a mission? From docs/research/night-lighting.md. Not a release.
 *
 * What it does (nothing until a key is pressed, past the logging):
 * - Hooks the game's one shading-variable setter, SetShadingVar (game.dll+0x100A720: owner, value[4], count 1 or 3,
 *   handle, name id, world), through which the sky (0x10185F0) and the atmosphere / fog / ambient (0xFE0F10) updates
 *   send ~60 values every frame. A variable is told by its name id, from the engine's own name-to-id function
 *   ([[game.dll+0x3326308]+0xC0]+0x28, called with the name, as those writers do). 0.1.0 hashed the names
 *   (MurmurHash64A >> 32, as the research guessed): played 2026-12-01, none matched.
 * - The sun/moon light: the light_source unit's handle at Game+0x78AE980 (Game = *(game.dll+0x3326340)), its light 0
 *   from the engine's Unit table (EngineApi *(game.dll+0x3326308) +0x18, slot +0x590), turned off with HellForge's
 *   LightSetEnabled (helldivers2.exe+0x50BE10). HellForge 0.5's release does not map it by name (0.1.0's log), so the
 *   probe calls it by address once its code reads as the dev kit's mapping has it (UnitNumLights the same).
 * Modes (Ctrl+; steps through them; each step logs what it did):
 *   0 vanilla (logging only)
 *   1 the sun/moon light off
 *   2 and the direct and sky terms at 0 (sun colour, atmosphere light, space and fake-space light, fog sun,
 *     atmosphere_minimum_light, light pollution, skybox effect; stars at 10%)
 *   3 and the ambient terms at 0 (ambient diffuse and ground bounce, fog ambient and ground bounce, fog light ambient,
 *     the transition boost)
 *   4 as 3 with the ambient terms at the floor (Ctrl+' steps it: 0.01, 0.02, 0.05, 0.1, 0.25) instead of 0
 * Ctrl+/ puts everything back (mode 0) at once. The game rewrites every value each frame, so leaving a mode restores
 * vanilla on the next frame; the light is turned back on by the probe.
 * Logged: at each mission start and each mode change, the time of day (Game+0x78AE668, minutes), night_amount
 * (+0x78AE5BC), sunset (P+0x1188), the sun/moon blend (P+0x1244), the sun unit, its light's colour, intensity and
 * flags; and the first frame's ~200 setter calls with their name ids, counts and values, marked with the names that
 * matched. Watch for: the scene going dark per mode, brightness creeping back after 1-3 s (auto-exposure), the sky
 * going black, flashlights / flares / fire still lighting, flicker.
 *
 * Keys: Ctrl+; Ctrl+' Ctrl+/ (no other mod of Yui's uses them). Local rendering only: nothing is sent to other
 * players.
 */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"

#define VERSION "0.1.1"
#define BUILD "25480438"
#include "kitbase/kb_core.h"

#define SETTER 0x100A720u
#define GAME_PTR 0x3326340u
#define TIME_OF_DAY 0x78AE668u
#define NIGHT_AMOUNT 0x78AE5BCu
#define P_OFF 0x78AD430u
#define SUN_UNIT 0x78AE980u

typedef void (*SetterFn)(void* owner, const float* value, uint32_t count, uint64_t handle, uint32_t name, void* world);
static SetterFn g_setter;
static HfFn_LightSetEnabled g_lightSet;
static HfFn_UnitNumLights g_numLights;
typedef uint32_t (*NameIdFn)(const char* name);
static int g_idsDone;
static size_t g_exeSize;
static int g_ready, g_mode, g_floorAt = 1;
static const float kFloors[] = {0.01f, 0.02f, 0.05f, 0.1f, 0.25f};
static double g_now;
static volatile int g_dumpCalls;   /* setter calls still to log */
static int g_inMission;
static void* g_sunOff;             /* the light the probe turned off, to turn back on */

/* ---- names ---------------------------------------------------------------------------------------------------- */
static uint64_t Murmur64A(const void* key, size_t len)
{
    const uint64_t m = 0xc6a4a7935bd1e995ull;
    const int r = 47;
    uint64_t h = 0 ^ (len * m);
    const uint8_t* data = (const uint8_t*)key;
    const uint8_t* end = data + (len / 8) * 8;
    for (; data != end; data += 8)
    {
        uint64_t k;
        memcpy(&k, data, 8);
        k *= m; k ^= k >> r; k *= m;
        h ^= k; h *= m;
    }
    switch (len & 7)
    {
    case 7: h ^= (uint64_t)data[6] << 48; /* fall through */
    case 6: h ^= (uint64_t)data[5] << 40; /* fall through */
    case 5: h ^= (uint64_t)data[4] << 32; /* fall through */
    case 4: h ^= (uint64_t)data[3] << 24; /* fall through */
    case 3: h ^= (uint64_t)data[2] << 16; /* fall through */
    case 2: h ^= (uint64_t)data[1] << 8;  /* fall through */
    case 1: h ^= (uint64_t)data[0]; h *= m;
    }
    h ^= h >> r; h *= m; h ^= h >> r;
    return h;
}

enum { K_NONE, K_SKY, K_STARS, K_AMBIENT };
typedef struct Var { const char* name; int kind; uint32_t id; unsigned seen; } Var;
static Var kVars[] = {
    /* direct and sky */
    {"sun_light_color.rgb", K_SKY}, {"sun_light_color.intensity", K_SKY},
    {"atmosphere_light_color.intensity", K_SKY}, {"high_altitude_atmosphere_light_color.intensity", K_SKY},
    {"space_sun_light_color.intensity", K_SKY}, {"fake_space_light_color.intensity", K_SKY},
    {"fog_sun_intensity", K_SKY}, {"atmosphere_minimum_light", K_SKY}, {"fog_light_pollution.intensity", K_SKY},
    {"skybox_effect_intensity", K_SKY}, {"star_intensity", K_STARS},
    /* ambient */
    {"ambient_diffuse_tint.intensity", K_AMBIENT}, {"ambient_diffuse_ground_bounce_tint.intensity", K_AMBIENT},
    {"fog_ambient_tint.intensity", K_AMBIENT}, {"fog_ambient_ground_bounce_tint.intensity", K_AMBIENT},
    {"fog_light_ambient_intensity", K_AMBIENT}, {"fog_ambient_during_transition_color_boost.intensity", K_AMBIENT},
    /* logged only, to confirm the writers */
    {"sun_light_direction", K_NONE}, {"night_amount", K_NONE}, {"sunset_amount", K_NONE},
    {"time_of_day_blend_lightsource", K_NONE}, {"exposure_center_size", K_NONE}, {"fog_density", K_NONE},
    {"ambient_diffuse_tint.rgb", K_NONE}, {"atmosphere_light_color.rgb", K_NONE},
};
#define NVARS (sizeof kVars / sizeof kVars[0])
static Var* VarOf(uint32_t id)
{
    if (!g_idsDone || !id) return NULL;
    for (size_t i = 0; i < NVARS; i++) if (kVars[i].id == id) return &kVars[i];
    return NULL;
}

/* the engine's name-to-id function, as the sky writer (0x10185F0) calls it: [[game.dll+0x3326308]+0xC0]+0x28 */
static void NameIds(void)
{
    g_idsDone = 1;
    uintptr_t api = Pointer(game + 0x3326308), tab = api ? Pointer(api + 0xC0) : 0, fn = tab ? Pointer(tab + 0x28) : 0;
    if (!fn || fn < exe || fn >= exe + g_exeSize) { Log("name ids: the engine's name-to-id function is not there (%p): no variable is matched", (void*)fn); return; }
    NameIdFn id = (NameIdFn)fn;
    unsigned murmur = 0;
    for (size_t i = 0; i < NVARS; i++)
    {
        uint32_t h = (uint32_t)(Murmur64A(kVars[i].name, strlen(kVars[i].name)) >> 32);
        kVars[i].id = id(kVars[i].name);
        if (kVars[i].id == h) murmur++;
    }
    Log("name ids from the engine (helldivers2.exe+0x%llX): sun_light_color.rgb 0x%08X, sun_light_color.intensity 0x%08X, "
        "ambient_diffuse_tint.intensity 0x%08X; %u of %u equal MurmurHash64A >> 32", (unsigned long long)(fn - exe), kVars[0].id, kVars[1].id,
        kVars[11].id, murmur, (unsigned)NVARS);
}

/* ---- the setter hook ------------------------------------------------------------------------------------------- */
static void SetterDetour(void* owner, const float* value, uint32_t count, uint64_t handle, uint32_t name, void* world)
{
    Var* v = VarOf(name);
    if (v) v->seen++;
    if (g_dumpCalls > 0)
    {
        float x[4] = {0};
        if (value) ReadAt((uintptr_t)value, x, sizeof(float) * (count == 3 ? 3 : 1));
        g_dumpCalls--;
        Log("  set 0x%08X %-48s count %u: %.4f %.4f %.4f (owner %p world %p)", name, v ? v->name : "?", count, (double)x[0],
            (double)x[1], (double)x[2], owner, world);
    }
    if (v && g_mode >= 2 && value && (count == 1 || count == 3))
    {
        float out[4] = {0, 0, 0, 0};
        int change = 0;
        if (v->kind == K_SKY) change = 1;
        else if (v->kind == K_STARS) { ReadAt((uintptr_t)value, out, 4); out[0] *= 0.1f; change = 1; }
        else if (v->kind == K_AMBIENT && g_mode >= 3) { change = 1; if (g_mode == 4) out[0] = out[1] = out[2] = kFloors[g_floorAt]; }
        if (change) { g_setter(owner, out, count, handle, name, world); return; }
    }
    g_setter(owner, value, count, handle, name, world);
}

/* ---- the sun/moon light ---------------------------------------------------------------------------------------- */
static uintptr_t GameObj(void) { return Pointer(game + GAME_PTR); }
static void* SunLight(uint32_t* unitOut)
{
    uintptr_t g = GameObj(), api = Pointer(game + 0x3326308), units = api ? Pointer(api + 0x18) : 0;
    uint32_t unit = 0;
    if (!g || !units || !ReadAt(g + SUN_UNIT, &unit, 4) || !unit) return NULL;
    if (unitOut) *unitOut = unit;
    typedef void* (*LightFn)(uint32_t unit, uint32_t index);
    LightFn light = (LightFn)Pointer(units + 0x590);
    if (!light || (g_numLights && g_numLights(unit) == 0)) return NULL;
    return light(unit, 0);
}
static void StateLog(const char* why)
{
    uintptr_t g = GameObj();
    float tod = 0, night = 0, sunset = 0, blend = 0;
    if (g)
    {
        ReadAt(g + TIME_OF_DAY, &tod, 4);
        ReadAt(g + NIGHT_AMOUNT, &night, 4);
        ReadAt(g + P_OFF + 0x1188, &sunset, 4);
        ReadAt(g + P_OFF + 0x1244, &blend, 4);
    }
    uint32_t unit = 0;
    void* light = SunLight(&unit);
    float rgb[3] = {0}, intensity = 0;
    uint32_t flags = 0;
    if (light) { ReadAt((uintptr_t)light + 0x20, rgb, 12); ReadAt((uintptr_t)light + 0x2C, &intensity, 4); ReadAt((uintptr_t)light + 0x60, &flags, 4); }
    Log("[%s] mode %d (floor %.2f): time of day %.0f min (%02d:%02d), night %.2f, sunset %.2f, sun/moon blend %.2f; sun unit %08x, light %p: "
        "colour %.3f %.3f %.3f, intensity %.2f, flags %08x (%s)", why, g_mode, (double)kFloors[g_floorAt], (double)tod, (int)(tod / 60) % 24,
        (int)fmodf(tod, 60), (double)night, (double)sunset, (double)blend, unit, light, (double)rgb[0], (double)rgb[1], (double)rgb[2],
        (double)intensity, flags, light ? (flags & 2 ? "off" : "on") : "no light");
    unsigned matched = 0;
    char line[400] = "";
    size_t k = 0;
    for (size_t i = 0; i < NVARS; i++)
    {
        if (kVars[i].seen) matched++;
        else if (k + 60 < sizeof line) k += (size_t)snprintf(line + k, sizeof line - k, " %s", kVars[i].name);
    }
    Log("  %u of %u named variables seen through the setter so far%s%s", matched, (unsigned)NVARS, k ? "; never seen:" : "", line);
}
static void SunFrame(void)
{
    void* light = SunLight(NULL);
    if (!light || !g_lightSet) return;
    uint32_t flags = 0;
    ReadAt((uintptr_t)light + 0x60, &flags, 4);
    if (g_mode >= 1 && !(flags & 2)) { g_lightSet(light, 0); g_sunOff = light; }
    else if (g_mode == 0 && g_sunOff == light && (flags & 2)) { g_lightSet(light, 1); g_sunOff = NULL; }
}

static const char* const kModeName[] = {"vanilla", "sun/moon light off", "+ sky and direct terms at 0",
                                        "+ ambient at 0", "+ ambient at the floor"};
static void SetMode(int mode, const char* why)
{
    g_mode = mode;
    Log("%s: mode %d, %s", why, mode, kModeName[mode]);
    g_dumpCalls = mode == 1 ? 220 : 0;   /* the first step logs a frame's setter calls */
    SunFrame();
    StateLog(why);
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[3];
    static double stateAt;
    g_now += dt;
    if (!g_ready) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (g_inMission && !was) { stateAt = g_now + 3; }
    if (g_inMission && !g_idsDone) NameIds();
    if (!g_inMission && was && g_mode) { Log("mission over: back to vanilla"); g_mode = 0; g_sunOff = NULL; }
    if (stateAt && g_now >= stateAt) { stateAt = 0; g_dumpCalls = 220; StateLog("mission start"); }
    int ctrl = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    int k[3] = {ctrl && (GetAsyncKeyState(VK_OEM_1) & 0x8000), ctrl && (GetAsyncKeyState(VK_OEM_7) & 0x8000),
                ctrl && (GetAsyncKeyState(VK_OEM_2) & 0x8000)};
    if (k[0] && !prev[0]) SetMode((g_mode + 1) % 5, "Ctrl+;");
    if (k[1] && !prev[1]) { g_floorAt = (g_floorAt + 1) % 5; Log("Ctrl+': the ambient floor %.2f%s", (double)kFloors[g_floorAt], g_mode == 4 ? "" : " (used in mode 4)"); }
    if (k[2] && !prev[2]) SetMode(0, "Ctrl+/");
    memcpy(prev, k, sizeof prev);
    if (g_mode) SunFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    g_exeSize = xs;
    if (!hf->code_matches(game + SETTER, "48 81 EC 88 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4"))
    { Log("REFUSED: SetShadingVar is not the reviewed code at game.dll+0x100A720"); return; }
    if (hf->hook(self, game + SETTER, (void*)SetterDetour, (void**)&g_setter) || !g_setter) { Log("REFUSED: SetShadingVar could not be hooked"); return; }
    g_lightSet = hf_fn_LightSetEnabled(self);
    if (!g_lightSet && hf->code_matches(exe + 0x50BE10, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 83 61 60 FD 48 8B F9 0F B6 F2 8B C6 83 F0 01 03 C0"))
        g_lightSet = (HfFn_LightSetEnabled)(exe + 0x50BE10);
    g_numLights = hf_fn_UnitNumLights(self);
    if (!g_numLights && hf->code_matches(exe + 0x204CF0, "48 83 EC 28 E8 ?? ?? ?? ?? 48 8B C8 48 8B 10 48 83 C4 28 48 FF A2 78 01 00 00"))
        g_numLights = (HfFn_UnitNumLights)(exe + 0x204CF0);
    Log("LightSetEnabled %s, UnitNumLights %s", g_lightSet ? "found" : "NOT found (the light stays on)", g_numLights ? "found" : "not found");
    g_ready = 1;
    Log("ready: Ctrl+; steps the modes (0 vanilla, 1 sun/moon off, 2 + sky at 0, 3 + ambient at 0, 4 ambient at the floor), "
        "Ctrl+' the floor, Ctrl+/ vanilla%s", g_lightSet ? "" : " (LightSetEnabled is not there: the light stays on)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Night Probe " VERSION ": research (the sun, sky and ambient light off)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->on_game_thread(mod, Tick, NULL)) Log("the game thread is unavailable");
    return 0;
}
