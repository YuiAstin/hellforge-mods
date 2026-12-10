/* Low Gravity (yui.low-gravity): lower gravity on moon worlds, and an aim-glide. Build 25480438.
 *
 * - Low gravity: the game's one motion gravity (game+0x328CC60, z at +0x328CC68, -9.82) is written lower while low
 *   gravity is on: everything that walks, jumps or falls, Helldivers and enemies. It comes on by itself 4 s into a
 *   mission on the Moon biome (the planet entry's biome key at +0xDC; docs/research/moon-planets.md and
 *   planet-biomes.md), or on every planet, or never (the settings). Ctrl+[ turns it off and on in a mission.
 * - Everything (a setting): projectiles too (each ProjectileSettings row's gravity, +0x2C, scaled by low / 9.82) and,
 *   with low gravity on every planet, the physics world (ragdolls, debris, props, thrown grenades: -9.81 at
 *   game+0x23C8124, copied into a mission's world when it is made, so it holds from the next mission's world on).
 * - Dive peak: under low gravity the Helldiver's dive would rise on and on; one still rising this long after take-off is
 *   stopped at its top (vz 0), as at normal gravity it would have peaked by then.
 * - Aim-glide: while airborne and aiming down sights, the local Helldiver's fall is held to a slow speed with the game's
 *   SetVelocity (0x4A7550, the kit base's). Ctrl+] turns it off and on.
 * - F7 opens the settings; they are saved to %LOCALAPPDATA%\HellForgeMods\low-gravity.ini (mod folders are read-only
 *   while the game runs).
 * Everything is put back at a mission's end and when the game closes. Research: Airborne Probe 0.1.0-0.1.9.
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

#define VERSION "1.0.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

#define GRAVITY_Z 0x328CC68u
static volatile float s_lowG = 2.0f;        /* low gravity, m/s2 (normal 9.82) */
static volatile int s_auto = 1;             /* low gravity by itself 4 s into a mission: 0 never, 1 Moon biome, 2 every planet */
static volatile float s_glideFall = 1.0f;   /* the aim-glide's fall, m/s */
static volatile float s_apex = 0.33f;       /* a low-gravity dive still rising this long after take-off is stopped at its top; 0 off */
static volatile int s_applyG;
static volatile int s_everything;
#define PHYS_G 0x23C8124u
#define PROJ_ROWS 1024
static float g_projOrig[PROJ_ROWS];
static uint8_t g_projHave[PROJ_ROWS];
static int g_projOn, g_physOn;
#define GLIDE_FALL s_glideFall
#define LOW_G (-s_lowG)

static int g_ready;
static double g_missionAt;
static int g_planetDone;
static int g_lowG;
static int g_glide = 1;
static unsigned g_holds;
static int g_wasAir;

/* the 35 planet types by the biome names players know (the community's; docs/research/planet-biomes.md on branch
 * moon-research); the planet entry's +0xDC holds one of these keys */
typedef struct Biome { uint32_t key; const char* name; const char* file; } Biome;
static const Biome kBiomes[] = {
    {0x2B4BB55E, "Desert Dunes", "planet_desert_sandy_base"},
    {0x0C3D19BB, "Desert Cliffs", "planet_desert_sandy_spiky"},
    {0xE3D157D7, "Moon", "planet_desert_sandy_moon"},
    {0xF2529F73, "Acidic Badlands", "planet_desert_sandy_acid"},
    {0x62C9D9B0, "Rocky Canyons", "planet_desert_sandy_mineral"},
    {0x3CC5671D, "desert_sandy_klen_dahth_2", "planet_desert_sandy_klen_dahth_2"},
    {0x61C3016F, "Desert Oasis", "planet_desert_oasis_base"},
    {0x1177B988, "Bleak Oasis", "planet_desert_oasis_bleak"},
    {0xF5E9A88F, "Magma", "planet_desert_magma_base"},
    {0x6D91CD8F, "Icy Glaciers", "planet_arctic_glacier_base"},
    {0x2608CA1A, "Boneyard", "planet_arctic_glacier_coldrocky"},
    {0x7D2E9A7C, "forest_coniferous_base", "planet_forest_coniferous_base"},
    {0x3209A632, "Deciduous Forest", "planet_forest_deciduous_base"},
    {0xECCF880A, "Autumn Forest", "planet_forest_deciduous_autumn"},
    {0x9BBA391A, "Crimson Forest", "planet_forest_deciduous_crimson"},
    {0x52D4EE10, "Plains", "planet_forest_moor_base"},
    {0x22D34C30, "Tundra", "planet_forest_moor_tundra"},
    {0xCDA3D8A6, "Scorched Moor", "planet_forest_moor_arid"},
    {0x35C8EB54, "Ionic Crimson", "planet_forest_moor_red"},
    {0x3E5D58E1, "Volcanic Jungle", "planet_forest_primordial_base"},
    {0x4FF12E81, "Deadlands", "planet_forest_primordial_dead"},
    {0x527A89C5, "Ionic Jungle", "planet_forest_primordial_blue"},
    {0x2CD2DB84, "Ethereal Jungle", "planet_forest_primordial_purple"},
    {0x02C6558D, "Basic Swamp", "planet_forest_swamp_base"},
    {0x97636B12, "Haunted Swamp", "planet_forest_swamp_haunted"},
    {0xEBE88EE9, "forest_rift_base", "planet_forest_rift_base"},
    {0xCE956A65, "Void Forest", "planet_forest_rift_active"},
    {0x919298AA, "Hive World", "planet_bug_hiveworld"},
    {0x9C99E8F7, "Cyberstan Megafactory", "planet_arctic_cyberstan"},
    {0x69E83FF3, "Super Earth", "planet_homeworld_superearth"},
    {0x70E28FDB, "tutorial", "planet_tutorial"},
    {0x3A96685A, "tutorial_02", "planet_tutorial_02"},
    {0xB80E4940, "Supercolony", "planet_forest_primordial_base_bug"},
    {0xA836FEA0, "Tien Kwan Special", "planet_tien_kwan"},
    {0x543F64EB, "generation_testing", "planet_generation_testing"},
};
static const char* BiomeName(uint32_t key)
{
    for (size_t i = 0; i < sizeof kBiomes / sizeof kBiomes[0]; i++) if (kBiomes[i].key == key) return kBiomes[i].name;
    return NULL;
}
static uint32_t U32(uintptr_t a) { uint32_t v = 0; ReadAt(a, &v, 4); return v; }
static void GravitySet(float z, const char* why);

/* ---- 1. the planet's biome, 4 s into a mission: Game *(game+0x3326340), its level +0xAE288, the planet key +0xFC, the
 * planet settings +0x2D0 (count +0xB0, keys *(+0x20), entries *(+0x18)), the entry's biome key +0xDC ---------------- */
static void PlanetCheck(void)
{
    uintptr_t g = Pointer(game + 0x3326340), lg = g ? Pointer(g + 0xAE288) : 0, s = lg ? Pointer(lg + 0x2D0) : 0;
    const char* biome = NULL;
    if (lg && s)
    {
        uint32_t key = U32(lg + 0xFC), np = U32(s + 0xB0);
        uintptr_t keys = Pointer(s + 0x20), entries = Pointer(s + 0x18);
        int found = -1;
        for (uint32_t i = 0; keys && i < np && i < 4096; i++)
            if (U32(keys + 4ull * i) == key) { found = (int)i; break; }
        uintptr_t p = entries ? Pointer(entries + 8ull * (found >= 0 ? (uint32_t)found : 0)) : 0;
        if (p) biome = BiomeName(U32(p + 0xDC));
    }
    int moon = biome && !strcmp(biome, "Moon");
    Log("mission: biome %s%s", biome ? biome : "unknown", moon ? " (a moon)" : "");
    if (s_auto && (s_auto == 2 || moon) && !g_lowG)
    {
        g_lowG = 1;
        GravitySet(LOW_G, s_auto == 2 ? "low gravity on every planet" : "a moon: low gravity");
    }
}

/* ---- 2. gravity ----------------------------------------------------------------------------------------------- */
static float GravityZ(void) { float z = 0; ReadAt(game + GRAVITY_Z, &z, 4); return z; }
static void GravitySet(float z, const char* why)
{
    float was = GravityZ();
    int r = hf->write(game + GRAVITY_Z, &z, 4);
    Log("gravity z %.2f -> %.2f (%s): the write %s, it reads %.2f now", (double)was, (double)z, why, r ? "FAILED" : "went through", (double)GravityZ());
}


/* ---- Everything: projectiles (now) and the physics world (from the next mission's world) ------------------------ */
static void ProjectilesSet(int on)
{
    float k = on ? s_lowG / 9.82f : 1.0f;
    int rows = 0;
    for (uint32_t t = 0; t < PROJ_ROWS; t++)
    {
        uintptr_t r = hf->projectile_row ? hf->projectile_row(t) : 0;
        float g;
        if (!r || !ReadAt(r + 0x2C, &g, 4) || !isfinite(g)) continue;
        if (!g_projHave[t]) { g_projOrig[t] = g; g_projHave[t] = 1; }
        float want = g_projOrig[t] * k;
        if (want != g) hf->write(r + 0x2C, &want, 4);
        rows++;
    }
    g_projOn = on;
    Log("projectiles: %d rows' gravity x%.2f", rows, (double)k);
}
/* The constant is checked once (-9.81, the reviewed build's); after HellForge's write to its read-only page it may no
 * longer read back, so putting it back does not depend on reading it */
static int g_physChecked;
static void PhysicsSet(int on)
{
    if (!g_physChecked)
    {
        float was = 0;
        g_physChecked = ReadAt(game + PHYS_G, &was, 4) && was > -9.82f && was < -9.80f ? 1 : -1;
        if (g_physChecked < 0) Log("the physics world's gravity reads %.2f, not -9.81: left alone", (double)was);
    }
    if (g_physChecked < 0) { g_physOn = 0; return; }
    float pz = on ? -s_lowG : -9.81f;
    int ok = hf->write(game + PHYS_G, &pz, 4) == 0;
    g_physOn = on;
    Log("the physics world's gravity set to %.2f (%s): from the next mission's world", (double)pz, ok ? "written" : "NOT written");
}
/* projectiles while low gravity is on. The physics world's gravity is copied in when a mission's world is made, before
 * the planet's biome can be read, so it is only set when low gravity comes on in every mission (On by itself: every
 * planet), and then kept from mission to mission */
static void EverythingUpdate(int changed)
{
    int proj = s_everything && g_lowG, phys = s_everything && s_auto == 2;
    if (proj != g_projOn || (proj && changed)) ProjectilesSet(proj);
    if (phys != g_physOn || (phys && changed)) PhysicsSet(phys);
}

/* ---- 3. aim-glide --------------------------------------------------------------------------------------------- */
static uintptr_t MotionRecord(uint32_t e, uintptr_t* mover)
{
    uintptr_t mm = Pointer(game + 0x3326558), descs = mm ? Pointer(mm + 0x48B8) : 0, recs = mm ? Pointer(mm + 0x48C8) : 0, md;
    uint32_t index = 0;
    if (!recs || !descs || !Lookup(mm + 0x48A0, e, 1048576, &index) || index > 65535 || !(md = Pointer(descs + 8ull * index)) || U32(md + 8) != e)
        return 0;
    uintptr_t movers = Pointer(mm + 0x48D0);
    *mover = movers ? movers + 0xA4ull * index : 0;
    return recs + 0x84ull * index;
}
static int Aiming(uint32_t e, uint64_t* f1)
{
    uintptr_t am = Pointer(game + 0x3326D20);
    uint32_t i = 0;
    *f1 = 0;
    if (!am || !Lookup(am + 0xF8, e, 65536, &i) || i > 64) return 0;
    if (!ReadAt(am + 0x53E888 + 0x1238ull * i, f1, 8)) return 0;
    return (int)((*f1 >> 18) & 1);
}
#define DIVE_APEX s_apex
static int g_apexed;
static double g_airAt;
static void GlideFrame(float dt)
{
    uint32_t me = atomic_load(&g_avatar);
    uint8_t d[24];
    if (!me || !Descriptor(me, d) || Quad(d) != AVATAR || !(Word(d + 20) & 1) || !Alive(me)) return;
    uintptr_t mover = 0, rec = MotionRecord(me, &mover);
    if (!rec) return;
    float v[3] = {0};
    uint8_t air = 0;
    ReadAt(rec, v, 12);
    ReadAt(rec + 0x0D, &air, 1);
    uint64_t f1 = 0;
    int aim = Aiming(me, &f1);
    if (air && !g_wasAir) { g_apexed = 0; g_airAt = g_now; }
    g_wasAir = air != 0;
    if (air && g_lowG && DIVE_APEX > 0 && !g_apexed && g_now - g_airAt >= DIVE_APEX && g_now - g_airAt < 1.0 && v[2] > 0 && g_setVelocity)
    {
        float nv[3] = {v[0], v[1], 0};
        g_setVelocity(NULL, me, nv);
        g_apexed = 1;
    }
    if (air && aim && g_glide && v[2] < -GLIDE_FALL && g_setVelocity)
    {
        float nv[3] = {v[0], v[1], -GLIDE_FALL};
        g_setVelocity(NULL, me, nv);
        g_holds++;
    }
}

/* ---- the settings screen (F7) and its file ------------------------------------------------------------- */
static volatile int s_toggleLowG;           /* the screen's "low gravity now" button: the game thread flips it */
static char g_savePath[MAX_PATH * 2];
static void SettingsSave(void)
{
    if (!g_savePath[0]) return;
    char dir[MAX_PATH * 2];
    snprintf(dir, sizeof dir, "%s", g_savePath);
    char* cut = strrchr(dir, '\\');
    if (cut) { *cut = 0; CreateDirectoryA(dir, NULL); }
    FILE* f = fopen(g_savePath, "w");
    if (!f) { Log("settings: could not save %s", g_savePath); return; }
    fprintf(f, "; Low Gravity settings (F7 in game). Delete this file for the defaults.\nlow_gravity = %g\nauto = %d\nglide = %d\nglide_fall = %g\ndive_peak = %g\neverything = %d\n",
            (double)s_lowG, s_auto, g_glide, (double)s_glideFall, (double)s_apex, s_everything);
    fclose(f);
}
static void SettingsLoad(void)
{
    char local[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (!n || n >= sizeof local) { Log("settings: no LOCALAPPDATA: the defaults, not saved"); return; }
    snprintf(g_savePath, sizeof g_savePath, "%s\\HellForgeMods\\low-gravity.ini", local);
    FILE* f = fopen(g_savePath, "r");
    if (!f) { Log("settings: none saved yet (%s): the defaults", g_savePath); return; }
    char line[256];
    while (fgets(line, sizeof line, f))
    {
        float v;
        int i;
        if (sscanf(line, " low_gravity = %f", &v) == 1 && v >= 0.5f && v <= 9.82f) s_lowG = v;
        else if (sscanf(line, " auto = %d", &i) == 1 && i >= 0 && i <= 2) s_auto = i;
        else if (sscanf(line, " glide = %d", &i) == 1) g_glide = i != 0;
        else if (sscanf(line, " glide_fall = %f", &v) == 1 && v >= 0 && v <= 20) s_glideFall = v;
        else if (sscanf(line, " dive_peak = %f", &v) == 1 && v >= 0 && v <= 2) s_apex = v;
        else if (sscanf(line, " everything = %d", &i) == 1) s_everything = i != 0;
    }
    fclose(f);
    Log("settings from %s: low gravity %.2f m/s2, on by itself: %s, aim-glide %s at %.2f m/s, dive peak %.2f s", g_savePath, (double)s_lowG,
        s_auto == 0 ? "never" : s_auto == 1 ? "Moon biome" : "every planet", g_glide ? "on" : "off", (double)s_glideFall, (double)s_apex);
}
#define C_EDGE HF_RGBA(255, 230, 0, 255)
#define C_TEXT HF_RGBA(235, 235, 235, 255)
#define C_DIM HF_RGBA(150, 150, 150, 255)
static int Btn(const HfDraw* d, const HfInput* in, float x0, float y0, float x1, float y1, const char* label)
{
    int over = in->x >= x0 && in->x <= x1 && in->y >= y0 && in->y <= y1;
    d->rect(x0, y0, x1, y1, over ? HF_RGBA(60, 55, 10, 230) : HF_RGBA(30, 30, 30, 230), C_EDGE, 1.5f);
    d->text((x0 + x1) / 2, (y0 + y1) / 2, label, 16, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_TEXT);
    return over && (in->pressed & HF_MOUSE_LEFT);
}
/* a row: label, the value, and - / + (shift-free steps; the right mouse button steps 4 times as far) */
static int NumRow(const HfDraw* d, const HfInput* in, float x0, float y, const char* label, const char* hint, volatile float* v, float step, float lo, float hi, const char* fmt)
{
    char buf[64];
    d->text(x0, y, label, 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(x0, y + 22, hint, 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    snprintf(buf, sizeof buf, fmt, (double)*v);
    d->text(x0 + 560, y, buf, 18, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_EDGE);
    float was = *v, nv = was;
    if (Btn(d, in, x0 + 460, y - 16, x0 + 500, y + 16, "-")) nv -= step;
    if (Btn(d, in, x0 + 620, y - 16, x0 + 660, y + 16, "+")) nv += step;
    if (Btn(d, in, x0 + 400, y - 16, x0 + 452, y + 16, "--")) nv -= step * 4;
    if (Btn(d, in, x0 + 668, y - 16, x0 + 720, y + 16, "++")) nv += step * 4;
    if (nv < lo) nv = lo;
    if (nv > hi) nv = hi;
    nv = roundf(nv / step) * step;
    if (nv != was) { *v = nv; return 1; }
    return 0;
}
static int DrawSettings(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    d->backdrop(0.5f, 0.2f, 3);
    float w = 820, x0 = (d->width - w) / 2, x1 = x0 + w, y0 = 170, y1 = 880, lx = x0 + 40;
    d->rect(x0, y0, x1, y1, HF_RGBA(12, 14, 16, 235), C_EDGE, 2);
    d->text(x0 + 24, y0 + 32, "LOW GRAVITY", 24, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    int changed = 0;
    float y = y0 + 100;
    if (NumRow(d, in, lx, y, "Low gravity", "m/s2 (normal 9.82, the real Moon 1.62)", &s_lowG, 0.25f, 0.5f, 9.75f, "%.2f")) { changed = 1; s_applyG = 1; }
    y += 70;
    d->text(lx, y, "Low gravity now", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(lx, y + 22, "this mission (Ctrl+[ too)", 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (Btn(d, in, lx + 460, y - 16, lx + 660, y + 16, g_lowG ? "ON" : "OFF")) s_toggleLowG = 1;
    y += 70;
    d->text(lx, y, "Affects", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(lx, y + 22, "bullets, shells; with EVERY PLANET also ragdolls, debris, grenades (next mission)", 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (Btn(d, in, lx + 460, y - 16, lx + 660, y + 16, s_everything ? "EVERYTHING" : "WHAT WALKS")) { s_everything = !s_everything; changed = 1; s_applyG = 1; }
    y += 70;
    static const char* const kAuto[3] = {"NEVER", "MOON BIOME", "EVERY PLANET"};
    d->text(lx, y, "On by itself", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(lx, y + 22, "4 s into a mission", 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (Btn(d, in, lx + 460, y - 16, lx + 660, y + 16, kAuto[s_auto])) { s_auto = (s_auto + 1) % 3; changed = 1; s_applyG = 1; }
    y += 70;
    d->text(lx, y, "Aim-glide", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(lx, y + 22, "slow fall while aiming in the air (Ctrl+] too)", 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (Btn(d, in, lx + 460, y - 16, lx + 660, y + 16, g_glide ? "ON" : "OFF")) { g_glide = !g_glide; changed = 1; }
    y += 70;
    if (NumRow(d, in, lx, y, "Glide fall speed", "m/s while gliding (0 hovers)", &s_glideFall, 0.25f, 0, 20, "%.2f")) changed = 1;
    y += 70;
    if (NumRow(d, in, lx, y, "Dive peak", "s: a low-gravity dive still rising is stopped here (0 off)", &s_apex, 0.01f, 0, 2, "%.2f")) changed = 1;
    y += 70;
    if (Btn(d, in, lx, y - 16, lx + 200, y + 16, "DEFAULTS"))
    {
        s_lowG = 2.0f; s_auto = 1; g_glide = 1; s_glideFall = 1.0f; s_apex = 0.33f; s_everything = 0; s_applyG = 1; changed = 1;
    }
    d->text(x0 + 24, y1 - 22, "Saved as you change them.  F7 or Esc closes.", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (changed) SettingsSave();
    return 1;
}
static void SettingsScreen(void)
{
    static int once;
    if (once++) return;
    if (hf->size < offsetof(HfApi, add_screen) + sizeof hf->add_screen || !hf->add_screen) { Log("this HellForge has no screens: settings from the file only"); return; }
    HfScreen s = {sizeof s};
    s.name = "Low Gravity settings";
    s.key = VK_F7;
    s.flags = HF_SCREEN_MODAL;
    s.draw = DrawSettings;
    int id = hf->add_screen(self, &s);
    Log("settings screen: F7 (%d)", id);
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
    static int prevG, prevH;
    g_now += dt;
    if (!g_ready) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        if (was)
        {
            Log("mission over: the glide held a fall %u times", g_holds);
            if (g_lowG) { GravitySet(-9.82f, "the mission ended"); g_lowG = 0; }
            g_holds = 0;
            g_wasAir = 0;
        }
        EverythingUpdate(s_applyG);
        s_applyG = 0;
        return;
    }
    if (!was) { g_missionAt = g_now; g_planetDone = 0; }
    if (!g_planetDone && g_now - g_missionAt >= 4.0) { g_planetDone = 1; PlanetCheck(); }
    int ctrl = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    int kg = ctrl && (GetAsyncKeyState(VK_OEM_4) & 0x8000), kh = ctrl && (GetAsyncKeyState(VK_OEM_6) & 0x8000);
    if (kg && !prevG) { g_lowG = !g_lowG; GravitySet(g_lowG ? LOW_G : -9.82f, g_lowG ? "Ctrl+[: low gravity" : "Ctrl+[: back to normal"); }
    if (kh && !prevH) { g_glide = !g_glide; Log("Ctrl+]: the aim-glide %s", g_glide ? "ON" : "off"); SettingsSave(); }
    if (s_toggleLowG) { s_toggleLowG = 0; g_lowG = !g_lowG; GravitySet(g_lowG ? LOW_G : -9.82f, g_lowG ? "the settings screen: low gravity" : "the settings screen: back to normal"); }
    prevG = kg;
    prevH = kh;
    int changed = s_applyG;
    s_applyG = 0;
    if (changed && g_lowG) GravitySet(LOW_G, "the settings screen");
    EverythingUpdate(changed);
    GlideFrame(dt);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    float z = GravityZ();
    if (z > -9.80f || z < -9.84f) { Log("REFUSED: gravity z reads %.3f, not -9.82: not the reviewed layout", (double)z); return; }
    if (!hf->code_matches(game + 0x827C13, "49 6b ca 78 4e 8b 8c 21 40 78 54 00 49 8b c9 49 c1 e9 0e 48 c1 e9 0d"))
    { Log("REFUSED: the avatar's state flags are not where the Stance Probe read them"); return; }
    g_ready = 1;
    SettingsScreen();
    Log("ready: F7 the settings, Ctrl+[ low gravity on/off, Ctrl+] the aim-glide on/off%s", g_setVelocity ? "" : " (SetVelocity is missing: no glide or dive peak)");
    s_applyG = 1;
}
static void Unloading(HfMod* mod, HfEvent event, void* user)
{
    if (g_lowG && game) { float z = -9.82f; hf->write(game + GRAVITY_Z, &z, 4); g_lowG = 0; }
    if (g_projOn) ProjectilesSet(0);
    if (g_physOn) PhysicsSet(0);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Low Gravity " VERSION);
    SettingsLoad();
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    api->on(mod, HF_EVENT_SESSION_END, Unloading, NULL);
    int ok = api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
