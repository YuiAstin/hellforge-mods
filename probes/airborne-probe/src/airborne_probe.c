/* Airborne Probe (research, Yui 2026-12-01): three things for an aim-glide mod and a moon-gravity mod. Not a release.
 *
 * 1. Moon check (docs/research/moon-planets.md, branch moon-research): 1 s and 4 s after a mission starts it walks the
 *    path the game reads to set the biome's audio state (0xAD9550): Game *(game+0x3326340), its level +0xAE288, the
 *    planet key +0xFC, the planet settings +0x2D0 (planets: count +0xB0, keys *(+0x20), entries *(+0x18); types: count
 *    +0xB8, records *(+0x30)), the planet's entry P (+0x08 its hash, +0x2D0 its type key). Moon = type key 0xE3D157D7
 *    (planet_desert_sandy_moon). Every type key is logged once a session, to check them against the 35 names' hashes.
 *    0.1.2: the type is named by its biome (the community's names, planet-biomes.md), and on the Moon biome the low
 *    gravity below comes on by itself 4 s in (Ctrl+[ still turns it off and on).
 * 2. Gravity (flight.md; corrected in moon-planets.md: writable .data): the motion gravity vector at game+0x328CC60 is
 *    logged each mission. Ctrl+[ writes its z to -4.0 (about 0.4 g) and back to -9.82; it is put back at every
 *    mission's end and when the session ends. This changes every walking or falling body, enemies too.
 * 3. Aim-glide: each frame, her own Helldiver's motion record (manager *(game+0x3326558): map +0x48A0, descriptors
 *    +0x48B8, records *(+0x48C8) stride 0x84: +0x00 velocity, +0x0D airborne flag) and her aim flag (the Stance Probe's
 *    f1 bit 18: AvatarManager *(game+0x3326D20), map +0xF8, words +0x53E888 + 0x1238 x index). While airborne and
 *    aiming, a fall faster than 2 m/s is held to 2 m/s with the game's SetVelocity (0x4A7550, the kit base's warp
 *    setter, as Portals and Faelynn use it on her own Helldiver). Ctrl+] turns the glide off and on (on by default).
 *    While airborne it logs every 0.25 s: the record's velocity, the mover record's (+0x48D0 stride 0xA4, +0x0C), the
 *    speed from her position's change, the flags, and whether the glide held her: which velocity is the real one.
 *
 * Keys are not F5, F8, F9, F10, Ctrl+F10, Ctrl+F12, the Numpad (the Slow Probe) or Insert / Home (the Escort Probe). Solo or co-op: in co-op, watch
 * how a gliding player looks on the others' screens (smooth, or snapping) and say so.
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

#define VERSION "0.1.9"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

#define MOON_TYPE 0xE3D157D7u
#define GRAVITY_Z 0x328CC68u
/* 0.1.8 (Yui 2026-12-06: options to tweak the numbers): F7 opens a settings screen; the choices are saved to
 * %LOCALAPPDATA%\\HellForgeMods\\airborne-probe.ini (mod folders are read-only while the game runs) and read at start */
static volatile float s_lowG = 2.0f;        /* low gravity, m/s2 (normal 9.82) */
static volatile int s_auto = 1;             /* low gravity by itself 4 s into a mission: 0 never, 1 Moon biome, 2 every planet */
static volatile float s_glideFall = 1.0f;   /* the aim-glide's fall, m/s */
static volatile float s_apex = 0.33f;       /* a low-gravity dive still rising this long after take-off is stopped at its top; 0 off */
static volatile int s_applyG;
/* 0.1.9 (Yui: "true low gravity that affects everything"): the gravity at game+0x328CC68 is the motion gravity, what
 * walks and falls (Helldivers and enemies, moon-planets.md 4). It leaves out projectiles (their rows' own gravity,
 * ProjectileSettings +0x2C: bullets, shells, grenade launcher rounds) and the physics world (ragdolls, debris, props,
 * thrown things: -9.81 at game+0x23C8124, copied into the world's settings when a mission's world is made, 0xAB1995).
 * "Everything" scales every projectile row's gravity by low/9.82 while low gravity is on, and writes the physics world's
 * constant, which only takes hold in the next mission's world (so it is written as soon as low gravity is on, and put
 * back when it goes off or the game closes). */
static volatile int s_everything;
#define PHYS_G 0x23C8124u
#define PROJ_ROWS 1024
static float g_projOrig[PROJ_ROWS];
static uint8_t g_projHave[PROJ_ROWS];
static int g_everyOn;               /* the screen changed the gravity: the game thread writes it */
#define GLIDE_FALL s_glideFall
#define LOW_G (-s_lowG)

static int g_ready;
static double g_missionAt;
static int g_planetLogged;      /* 0 none yet this mission, 1 at 1 s, 2 at 4 s */
static int g_typesLogged;
static int g_lowG;
static int g_glide = 1;
static unsigned g_lines, g_holds;
static int g_wasAir;
static double g_nextAirLog;
static float g_lastPos[3];
static int g_havePos;

/* 0.1.2: the 35 planet types by the biome names players know (the community's; docs/research/planet-biomes.md on
 * branch moon-research), and which of them get low gravity on their own (LOW_G_AUTO: the Moon; Ctrl+[ still toggles) */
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
static const uint32_t kLowGAuto[] = {0xE3D157D7u /* Moon */};
static const char* BiomeName(uint32_t key)
{
    for (size_t i = 0; i < sizeof kBiomes / sizeof kBiomes[0]; i++) if (kBiomes[i].key == key) return kBiomes[i].name;
    return NULL;
}
static size_t g_exeSize;
static uint32_t U32(uintptr_t a);
static const char* g_recBiome;   /* the biome the record matched, for LowGBiome */
static void Text(uintptr_t at, char* out, size_t size)
{
    out[0] = 0;
    char b[64] = {0};
    if (!at || !ReadAt(at, b, sizeof b - 1)) { snprintf(out, size, "(unreadable)"); return; }
    size_t n = 0;
    for (; n < sizeof b - 1 && b[n]; n++) if ((unsigned char)b[n] < 32 || (unsigned char)b[n] > 126) break;
    if (n == 0 || (b[n] && n < sizeof b - 1)) { snprintf(out, size, "(not text: %02X %02X %02X %02X)", (uint8_t)b[0], (uint8_t)b[1], (uint8_t)b[2], (uint8_t)b[3]); return; }
    snprintf(out, size, "\"%.*s\"", (int)n, b);
}
static const char* BiomeOfRecord(uintptr_t rec, const char* when)
{
    typedef uint32_t (*NameIdFn)(const char*);
    uintptr_t api = Pointer(game + 0x3326308), tab = api ? Pointer(api + 0xC0) : 0, fn = tab ? Pointer(tab + 0x28) : 0;
    uint32_t ids[3] = {U32(rec + 0x10), U32(rec + 0x20), U32(rec + 0x30)};
    char t[3][96];
    for (int i = 0; i < 3; i++) Text(Pointer(rec + 0x08 + 0x10ull * i), t[i], sizeof t[i]);
    const char* hit = NULL;
    int at = -1;
    if (fn >= exe && fn < exe + g_exeSize)
    {
        NameIdFn id = (NameIdFn)fn;
        for (size_t b = 0; b < sizeof kBiomes / sizeof kBiomes[0] && !hit; b++)
        {
            uint32_t v = id(kBiomes[b].file);
            for (int i = 0; i < 3; i++) if (v && v == ids[i]) { hit = kBiomes[b].name; at = i; break; }
        }
    }
    Log("planet (%s): type record ids 0x%08X 0x%08X 0x%08X, texts %s %s %s; by the engine's name ids: %s%s", when, ids[0], ids[1], ids[2],
        t[0], t[1], t[2], hit ? hit : (fn ? "no planet type name matched" : "no name-to-id function"), hit ? (at == 0 ? " (+0x10)" : at == 1 ? " (+0x20)" : " (+0x30)") : "");
    g_recBiome = hit;
    return hit;
}
static int g_typeMoon, g_biomeMoon;
static int LowGBiome(uint32_t key)
{
    if (g_typeMoon || g_biomeMoon) return 1;
    if (g_recBiome && !strcmp(g_recBiome, "Moon")) return 1;
    for (size_t i = 0; i < sizeof kLowGAuto / sizeof kLowGAuto[0]; i++) if (kLowGAuto[i] == key) return 1;
    return 0;
}

static uint32_t U32(uintptr_t a) { uint32_t v = 0; ReadAt(a, &v, 4); return v; }

/* ---- 1. the planet and its type ------------------------------------------------------------------------------- */
static void GravitySet(float z, const char* why);
static void PlanetLog(const char* when)
{
    uintptr_t g = Pointer(game + 0x3326340), lg = g ? Pointer(g + 0xAE288) : 0, s = lg ? Pointer(lg + 0x2D0) : 0;
    if (!lg || !s) { Log("planet (%s): no level (%p) or no planet settings (%p)", when, (void*)lg, (void*)s); return; }
    uint8_t diff = 0;
    ReadAt(lg + 0xF9, &diff, 1);
    uint32_t key = U32(lg + 0xFC), np = U32(s + 0xB0), nt = U32(s + 0xB8);
    uintptr_t keys = Pointer(s + 0x20), entries = Pointer(s + 0x18), types = Pointer(s + 0x30);
    int found = -1;
    for (uint32_t i = 0; keys && i < np && i < 4096; i++)
        if (U32(keys + 4ull * i) == key) { found = (int)i; break; }
    uintptr_t p = entries ? Pointer(entries + 8ull * (found >= 0 ? (uint32_t)found : 0)) : 0;
    uint32_t hash = p ? U32(p + 8) : 0, type = p ? U32(p + 0x2D0) : 0;
    uintptr_t rec = 0;
    for (uint32_t i = 0; types && i < nt && i < 256; i++)
    {
        uintptr_t r = Pointer(types + 8ull * i);
        if (r && U32(r) == type) { rec = r; break; }
    }
    uint64_t audio = 0;
    if (rec) ReadAt(rec + 0x28, &audio, 8);
    Log("planet (%s): level key 0x%08X (%u), difficulty %u, %u planets, %u types; entry %d%s, its hash 0x%08X, its type 0x%08X%s; "
        "type record %s, +0x28 0x%016llX", when, key, key, diff, np, nt, found, found < 0 ? " (not found: entry 0, as the game falls back)" : "",
        hash, type, type == MOON_TYPE ? " = THE MOON TYPE (planet_desert_sandy_moon)" : "", rec ? "found" : "not found", (unsigned long long)audio);
    const char* biome = BiomeName(type);
    /* 0.1.6 (0.1.5 on a moon-like world read "planet_type_sandy": the 17 types are coarse, the moons are a finer level):
     * the planet entry's first 0x800 bytes searched for any of the 35 biome keys, and for pointers to text naming a
     * planet, biome or moon */
    if (p && !strcmp(when, "1 s in"))
    {
        static uint8_t buf[0x800];
        if (ReadAt(p, buf, sizeof buf))
        {
            int hits = 0;
            for (size_t o = 0; o + 4 <= sizeof buf; o += 4)
            {
                uint32_t v;
                memcpy(&v, buf + o, 4);
                for (size_t b = 0; b < sizeof kBiomes / sizeof kBiomes[0]; b++)
                    if (v == kBiomes[b].key && hits < 12) { hits++; Log("planet: entry +0x%03zX holds the key of %s (%s)", o, kBiomes[b].name, kBiomes[b].file); }
            }
            int texts = 0;
            for (size_t o = 0; o + 8 <= sizeof buf && texts < 16; o += 8)
            {
                uint64_t q;
                memcpy(&q, buf + o, 8);
                if (q < 0x10000 || q > 0x7FFFFFFFFFFFull) continue;
                char t[96];
                Text((uintptr_t)q, t, sizeof t);
                if (t[0] == '"' && (strstr(t, "planet") || strstr(t, "moon") || strstr(t, "biome") || strstr(t, "content/"))) { texts++; Log("planet: entry +0x%03zX points at %s", o, t); }
            }
            Log("planet: entry scanned: %d biome key(s), %d name(s)", hits, texts);
        }
    }
    /* 0.1.3: the type field is an index (0.1.2's log: 17 types keyed 0-16); the record holds three (pointer, id)
     * pairs at +0x08/+0x10, +0x18/+0x20, +0x28/+0x30. The ids against the engine's own name-to-id function (the one the
     * sky writer calls: [[game.dll+0x3326308]+0xC0]+0x28) of each planet type's name, and the pointers' text */
    if (!biome && rec) biome = BiomeOfRecord(rec, when);
    /* 0.1.7 (0.1.6 on the moon world: the entry's +0xD8 is a 64-bit biome hash, its top half +0xDC the Moon's key,
     * +0x60 the text "region_sandy_moon"): the biome from +0xDC */
    if (p)
    {
        uint32_t bk = U32(p + 0xDC);
        const char* bn = BiomeName(bk);
        char region[96];
        Text(Pointer(p + 0x60), region, sizeof region);
        Log("planet (%s): biome key 0x%08X = %s, region %s", when, bk, bn ? bn : "not one of the 35", region);
        g_biomeMoon = bn && !strcmp(bn, "Moon");
        if (bn) biome = bn;
    }
    if (rec)   /* 0.1.5: the type's own name, "planet_type_<x>" (0.1.4: "planet_type_swamp"): a moon by name */
    {
        char t[96];
        Text(Pointer(rec + 0x18), t, sizeof t);
        g_typeMoon = strstr(t, "moon") != NULL;
        Log("planet (%s): planet type %s%s", when, t, g_typeMoon ? ": A MOON" : "");
    }
    Log("planet (%s): biome %s", when, biome ? biome : "unknown (not one of the 35 type keys: the type field is not P+0x2D0?)");
    if (!strcmp(when, "4 s in") && s_auto && (s_auto == 2 || LowGBiome(type)) && !g_lowG)
    {
        g_lowG = 1;
        char why[96];
        snprintf(why, sizeof why, "the biome is %s: low gravity on its own%s", biome ? biome : "?", s_auto == 2 ? " (every planet)" : "");
        GravitySet(LOW_G, why);
    }
    /* 0.1.1 (planet-biomes.md): the type record's first 0x200 bytes, and where the moon's description text id
     * 0xE65057ED sits in it if it does (is the biome the player reads keyed by this same type?) */
    if (rec && !strcmp(when, "4 s in"))
    {
        uint8_t b[0x200];
        if (ReadAt(rec, b, sizeof b))
        {
            char hex[0x200 * 2 + 1];
            for (size_t i = 0; i < sizeof b; i++) snprintf(hex + 2 * i, 3, "%02X", b[i]);
            int at = -1;
            for (size_t i = 0; i + 4 <= sizeof b && at < 0; i += 4) if (Word(b + i) == 0xE65057EDu) at = (int)i;
            if (at >= 0) Log("type record 0x%08X: the moon's description id 0xE65057ED is at +0x%X", type, at);
            else Log("type record 0x%08X: the moon's description id 0xE65057ED is not in its first 0x200 bytes", type);
            for (int row = 0; row < 8; row++)   /* the log's lines hold 512 characters: 0x40 bytes a line */
                Log("type record 0x%08X +0x%03X: %.128s", type, row * 0x40, hex + row * 0x80);
        }
    }
    if (!g_typesLogged && types && nt && nt < 256)
    {
        g_typesLogged = 1;
        char line[2048] = "";
        size_t k = 0;
        for (uint32_t i = 0; i < nt && k + 16 < sizeof line; i++)
        {
            uintptr_t r = Pointer(types + 8ull * i);
            char t[96];
            Text(r ? Pointer(r + 0x18) : 0, t, sizeof t);   /* 0.1.5: its name ("planet_type_swamp" on 0.1.4's swamp) */
            k += (size_t)snprintf(line + k, sizeof line - k, " %u=%s", r ? U32(r) : 0, t);
        }
        Log("every planet type key (%u):%s", nt, line);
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


/* ---- 0.1.9: everything else falls slower too ----------------------------------------------------------------- */
static void EverythingSet(int on)
{
    if (!game) return;
    float k = on ? s_lowG / 9.82f : 1.0f;
    int rows = 0, changed = 0;
    for (uint32_t t = 0; t < PROJ_ROWS; t++)
    {
        uintptr_t r = hf->projectile_row ? hf->projectile_row(t) : 0;
        if (!r) continue;
        float g;
        if (!ReadAt(r + 0x2C, &g, 4) || !isfinite(g)) continue;
        if (!g_projHave[t]) { g_projOrig[t] = g; g_projHave[t] = 1; }
        rows++;
        float want = g_projOrig[t] * k;
        if (want != g && hf->write(r + 0x2C, &want, 4) == 0) changed++;
    }
    float pz = on ? -s_lowG : -9.81f, was = 0;
    ReadAt(game + PHYS_G, &was, 4);
    int ok = 0;
    if (was < -0.4f && was > -9.9f) ok = hf->write(game + PHYS_G, &pz, 4) == 0;
    float now = 0;
    ReadAt(game + PHYS_G, &now, 4);
    g_everyOn = on;
    Log("everything %s: %d projectile rows (%d changed, gravity x%.2f); the physics world's gravity %.2f -> %.2f (%s, reads %.2f), for the next mission's world",
        on ? "ON" : "off", rows, changed, (double)k, (double)was, (double)pz, ok ? "written" : "NOT written", (double)now);
}
static void EverythingUpdate(void)
{
    int want = s_everything && g_lowG;
    if (want != g_everyOn || (want && s_applyG)) EverythingSet(want);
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
/* 0.1.4 (Yui 2026-12-01: off a cliff the dive does not land at 0.4 s, so it is not a timer): every frame of the first 8
 * dives, her height over the ground below (a ray down from 1 m over her, 40 m), her vertical speed, the airborne byte
 * and f1's low bits, from take-off to 0.3 s after the airborne byte drops; and the motion record's 0x84 bytes at take-off,
 * at the top and as it drops, to find what ends the dive */
#define DIVES 8
/* 0.1.5 (0.1.4's dives: at -4 the dive ends at 0.43-0.45 s while she still rises, vz +1.5; at -9.82 it ends on the
 * ground, 0.5-1.1 s): with low gravity on, a dive still rising DIVE_APEX s after take-off is stopped at its top
 * (vz 0), as at normal gravity it would have peaked by then (3.3 / 9.82 = 0.34 s); then she falls at the low gravity */
#define DIVE_APEX s_apex
static int g_apexed;
static double g_airAt;
static int g_dives, g_traceOn;
static double g_diveAt, g_traceUntil;
static float g_prevVz;
static float GroundGap(uint32_t unit, const float pos[3])
{
    if (!g_raycast) return -1;
    float from[3] = {pos[0], pos[1], pos[2] + 1.0f}, down[3] = {0, 0, -1};
    g_rayBodies = 1;
    float d = RayWith(unit, from, down, 40.0f, 0x393D9518u, 0x80000009u, NULL);
    g_rayBodies = 0;
    return d >= 0 ? d - 1.0f : -1;
}
static void RecordDump(uintptr_t rec, const char* why)
{
    uint8_t b[0x84];
    if (!ReadAt(rec, b, sizeof b)) return;
    char hex[0x84 * 2 + 1];
    for (size_t i = 0; i < sizeof b; i++) snprintf(hex + 2 * i, 3, "%02X", b[i]);
    Log("    record at %s: %.132s", why, hex);
    Log("    record at %s (+0x42): %s", why, hex + 132);
}
static void GlideFrame(float dt)
{
    uint32_t me = atomic_load(&g_avatar);
    uint8_t d[24];
    if (!me || !Descriptor(me, d) || Quad(d) != AVATAR || !(Word(d + 20) & 1) || !Alive(me)) return;
    uintptr_t mover = 0, rec = MotionRecord(me, &mover);
    if (!rec) return;
    float v[3] = {0}, mv[3] = {0}, pos[3] = {0};
    uint8_t air = 0, flagE = 0;
    ReadAt(rec, v, 12);
    ReadAt(rec + 0x0D, &air, 1);
    ReadAt(rec + 0x0E, &flagE, 1);
    if (mover) ReadAt(mover + 0x0C, mv, 12);
    uint64_t f1 = 0;
    int aim = Aiming(me, &f1);
    float pv = 0;
    int havePos = PlayerPose(pos, NULL);
    if (havePos && g_havePos && dt > 0.0001f) pv = (pos[2] - g_lastPos[2]) / dt;
    if (havePos) { memcpy(g_lastPos, pos, 12); g_havePos = 1; }
    if (air && !g_wasAir) { g_apexed = 0; g_airAt = g_now; }
    if (air && g_lowG && DIVE_APEX > 0 && !g_apexed && g_now - g_airAt >= DIVE_APEX && g_now - g_airAt < 1.0 && v[2] > 0 && g_setVelocity)
    {
        float nv[3] = {v[0], v[1], 0};
        g_setVelocity(NULL, me, nv);
        g_apexed = 1;
        Log("    dive: still rising %.2f m/s at %.2f s with low gravity: stopped at its top", (double)v[2], g_now - g_airAt);
    }
    if (air && !g_wasAir && g_dives < DIVES) { g_dives++; g_traceOn = 1; g_diveAt = g_now; g_traceUntil = 0; g_prevVz = v[2]; RecordDump(rec, "take-off"); }
    if (g_traceOn)
    {
        float gap = havePos ? GroundGap(Word(d + 12), pos) : -1;
        Log("    dive %d t %.3f: gap %.2f m, vz %.2f (pos %.2f), z %.2f, air %u, +0x0E %u, f1 %04llX, aiming %d", g_dives, g_now - g_diveAt, (double)gap,
            (double)v[2], (double)pv, (double)pos[2], air, flagE, (unsigned long long)(f1 & 0xFFFFF), aim);
        if (g_prevVz > 0 && v[2] <= 0) RecordDump(rec, "the top");
        g_prevVz = v[2];
        if (!air && !g_traceUntil) { RecordDump(rec, "the drop"); g_traceUntil = g_now + 0.3; }
        if (g_traceUntil && g_now >= g_traceUntil) g_traceOn = 0;
        if (g_now - g_diveAt > 6) g_traceOn = 0;
    }
    if ((air != 0) != g_wasAir)
    {
        g_wasAir = air != 0;
        if (g_lines++ < 400) Log("airborne %s: record v %.2f %.2f %.2f, mover v %.2f %.2f %.2f, from position %.2f m/s up, aiming %d",
                                 air ? "ON" : "off", (double)v[0], (double)v[1], (double)v[2], (double)mv[0], (double)mv[1], (double)mv[2], (double)pv, aim);
    }
    int held = 0;
    if (air && aim && g_glide && v[2] < -GLIDE_FALL && g_setVelocity)
    {
        float nv[3] = {v[0], v[1], -GLIDE_FALL};
        g_setVelocity(NULL, me, nv);
        held = 1;
        g_holds++;
    }
    if (air && g_now >= g_nextAirLog && g_lines < 400)
    {
        g_nextAirLog = g_now + 0.25;
        g_lines++;
        Log("  in the air: record v %.2f %.2f %.2f, mover v %.2f %.2f %.2f, from position %.2f m/s up, +0x0E %u, aiming %d (f1 %016llX)%s",
            (double)v[0], (double)v[1], (double)v[2], (double)mv[0], (double)mv[1], (double)mv[2], (double)pv, flagE, aim,
            (unsigned long long)f1, held ? ", the glide held her fall" : "");
    }
}


/* ---- 0.1.8: the settings screen (F7) and its file ------------------------------------------------------------- */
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
    fprintf(f, "; Airborne Probe settings (F7 in game). Delete this file for the defaults.\nlow_gravity = %g\nauto = %d\nglide = %d\nglide_fall = %g\ndive_peak = %g\neverything = %d\n",
            (double)s_lowG, s_auto, g_glide, (double)s_glideFall, (double)s_apex, s_everything);
    fclose(f);
}
static void SettingsLoad(void)
{
    char local[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", local, sizeof local);
    if (!n || n >= sizeof local) { Log("settings: no LOCALAPPDATA: the defaults, not saved"); return; }
    snprintf(g_savePath, sizeof g_savePath, "%s\\HellForgeMods\\airborne-probe.ini", local);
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
    d->text(x0 + 24, y0 + 32, "AIRBORNE SETTINGS", 24, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    int changed = 0;
    float y = y0 + 100;
    if (NumRow(d, in, lx, y, "Low gravity", "m/s2 (normal 9.82, the real Moon 1.62)", &s_lowG, 0.25f, 0.5f, 9.75f, "%.2f")) { changed = 1; s_applyG = 1; }
    y += 70;
    d->text(lx, y, "Low gravity now", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(lx, y + 22, "this mission (Ctrl+[ too)", 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (Btn(d, in, lx + 460, y - 16, lx + 660, y + 16, g_lowG ? "ON" : "OFF")) s_toggleLowG = 1;
    y += 70;
    d->text(lx, y, "Affects", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(lx, y + 22, "everything: bullets, shells, ragdolls, debris too (the physics part from the next mission)", 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (Btn(d, in, lx + 460, y - 16, lx + 660, y + 16, s_everything ? "EVERYTHING" : "WHAT WALKS")) { s_everything = !s_everything; changed = 1; }
    y += 70;
    static const char* const kAuto[3] = {"NEVER", "MOON BIOME", "EVERY PLANET"};
    d->text(lx, y, "On by itself", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
    d->text(lx, y + 22, "4 s into a mission", 13, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    if (Btn(d, in, lx + 460, y - 16, lx + 660, y + 16, kAuto[s_auto])) { s_auto = (s_auto + 1) % 3; changed = 1; }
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
    s.name = "Airborne settings";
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
            if (g_everyOn) EverythingSet(0);
            g_holds = 0;
            g_wasAir = 0;
            g_havePos = 0;
        }
        return;
    }
    if (!was) { g_missionAt = g_now; g_planetLogged = 0; Log("mission: gravity z reads %.2f", (double)GravityZ()); }
    if (g_planetLogged == 0 && g_now - g_missionAt >= 1.0) { g_planetLogged = 1; PlanetLog("1 s in"); }
    if (g_planetLogged == 1 && g_now - g_missionAt >= 4.0) { g_planetLogged = 2; PlanetLog("4 s in"); }
    int ctrl = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    int kg = ctrl && (GetAsyncKeyState(VK_OEM_4) & 0x8000), kh = ctrl && (GetAsyncKeyState(VK_OEM_6) & 0x8000);
    if (kg && !prevG) { g_lowG = !g_lowG; GravitySet(g_lowG ? LOW_G : -9.82f, g_lowG ? "Ctrl+[: low gravity" : "Ctrl+[: back to normal"); }
    if (kh && !prevH) { g_glide = !g_glide; Log("Ctrl+]: the aim-glide %s", g_glide ? "ON" : "off"); SettingsSave(); }
    if (s_toggleLowG) { s_toggleLowG = 0; g_lowG = !g_lowG; GravitySet(g_lowG ? LOW_G : -9.82f, g_lowG ? "the settings screen: low gravity" : "the settings screen: back to normal"); }
    prevG = kg;
    prevH = kh;
    EverythingUpdate();
    if (s_applyG) { s_applyG = 0; if (g_lowG) GravitySet(LOW_G, "the settings screen"); }
    GlideFrame(dt);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    g_exeSize = xs;
    KbWorldInstall();
    float z = GravityZ();
    if (z > -9.80f || z < -9.84f) { Log("REFUSED: gravity z reads %.3f, not -9.82: not the reviewed layout", (double)z); return; }
    if (!hf->code_matches(game + 0x827C13, "49 6b ca 78 4e 8b 8c 21 40 78 54 00 49 8b c9 49 c1 e9 0e 48 c1 e9 0d"))
    { Log("REFUSED: the avatar's state flags are not where the Stance Probe read them"); return; }
    g_ready = 1;
    SettingsScreen();
    Log("ready: the planet is logged 1 s and 4 s into a mission; Ctrl+[ low gravity on/off; Ctrl+] the aim-glide "
        "on/off (on); the air logged while airborne%s", g_setVelocity ? "" : " (SetVelocity is off: the glide only logs)");
}
static void Unloading(HfMod* mod, HfEvent event, void* user)
{
    if (g_lowG && game) { float z = -9.82f; hf->write(game + GRAVITY_Z, &z, 4); g_lowG = 0; }
    if (g_everyOn) EverythingSet(0);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Airborne Probe " VERSION ": research (the moon check, the gravity write, the aim-glide)");
    SettingsLoad();
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    api->on(mod, HF_EVENT_SESSION_END, Unloading, NULL);
    int ok = api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
