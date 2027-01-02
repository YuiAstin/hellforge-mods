/* Gehenna Dungeon (rough version): Hina's own mission, to walk through and see if the sizes are right.
 *
 *   the map      a mission's map is made by a list of named steps; the ones that shape and fill it are left out, so it is
 *                flat and empty (Blank Map Probe), and the drop is always its middle
 *   the walls    our own wall and pillar, from floor plan v2 (walls.h), each machine its own, with boxes cut out of the enemies' navmesh
 *   the way      in the Great Hall's middle the way back begins: the extraction's beam stands in the Great Court and bots come
 *                up behind; a Helldiver back in the court brings the shuttle
 * Only the mission of one place on Gehenna (planet 264; Hina Boss puts her on the map and keeps her missions the same): place 4, difficulty 4. The one that hosts runs the way and spawns; walls are the same everywhere. */
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"
#include "hellforge_net.h"
#define VERSION "0.6.1"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"
#include "players.h"
#include "walls.h"
#include "palace.h"

#define PLANET 264
#define DIFFICULTY 4
#define PLACE 4   /* the spot on her map (one of four at this difficulty) */
#define COUNT_OF(a) ((int)(sizeof(a) / sizeof(a)[0]))
#define WAR 0x347CEE8u   /* the war: +0x17A298 the planet, +0x17A2A4 the mission's place, +0x17A2A8 its difficulty */

static uint32_t Role(void) { HfSession s = {0}; hf->session(self, &s); return s.role; }
static int Chosen(void)
{
    uintptr_t war = Pointer(game + WAR);
    int32_t planet = -1, difficulty = -1, place = -1;
    return war && ReadAt(war + 0x17A298, &planet, 4) && ReadAt(war + 0x17A2A8, &difficulty, 4) && ReadAt(war + 0x17A2A4, &place, 4) && planet == PLANET && difficulty == DIFFICULTY && place == PLACE;
}

#include "objective.h"

/* ---- the empty map ---- */
#define ROW 0x19B0u        /* a step: +0x1988 its name */
#define ROWS 0x19B000u     /* in the list: how many */
static const char* const kOut[] = {
    "generate_outpost_locations", "spread_locations*", "generate_mandatory_exploration_locations", "generate_optional_exploration_locations",
    "add_satellite_locations", "generate_crossing_locations", "place_location_stamps_for_crossings", "modify_city_routes*",
    "generate_on_route_stamps", "place_city_road_stamps", "generate_convoy_routes", "generate_clearing_points", "place_all_subregion_stamps",
    "generate_road_geometry", "spawn_rock_formations_on_slopes", "spawn_exploration_levels", "spawn_earthquakes",
    "generate_height_from_locations", "generate_subregion_heights", "corner_downhill_stuff", "corner_slope_stuff",
    "generate_mission_stamps", "place_the_objective_missions", "generate_force_locations", "generate_extraction_locations"};
static int g_blank;        /* the last map made is ours */
static uint8_t* g_list;    /* its steps, and the one the walls go in ahead of */
static uint32_t g_wallsAt;
static struct { int built, cut, cuts, done; uintptr_t world; } g_walls;   /* world: the mission's, which is not the main one while the ship is still there */
static int LeftOut(const char* name)
{
    for (int i = 0; i < COUNT_OF(kOut); i++)
    {
        size_t n = strlen(kOut[i]);
        if (kOut[i][n - 1] == '*' ? !strncmp(name, kOut[i], n - 1) : !strcmp(name, kOut[i])) return 1;
    }
    return 0;
}
static void Listed(uint8_t* list)
{
    uint32_t n = 0, kept = 0;
    g_blank = 0;
    g_wallsAt = UINT32_MAX;
    memset(&g_walls, 0, sizeof g_walls);
    if (!Chosen() || !ReadAt((uintptr_t)list + ROWS, &n, 4) || !n || n > 256) return;
    for (uint32_t i = 0; i < n; i++)
    {
        uint8_t* r = list + (uintptr_t)i * ROW;
        char name[64] = "";
        uintptr_t at = 0;
        if (ReadAt((uintptr_t)r + 0x1988, &at, 8)) ReadAt(at, name, 63);
        name[63] = 0;
        if (LeftOut(name)) continue;
        if (!strcmp(name, "setup_navmesh_geometry")) g_wallsAt = kept;
        if (kept != i) memcpy(list + (uintptr_t)kept * ROW, r, ROW);
        kept++;
    }
    *(uint32_t*)(list + ROWS) = kept;
    g_blank = kept < n;
    g_list = list;
    Log("the map: %u of %u steps, the walls before number %d", kept, n, (int)g_wallsAt);
}
typedef void* (*MapFn)(uint8_t* list, void* b, void* c, void* d, void* e, void* f, void* g, void* h);
static MapFn s_map[2];
static void* Map0(uint8_t* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h) { void* r = s_map[0](a, b, c, d, e, f, g, h); Listed(a); return r; }
static void* Map1(uint8_t* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h) { void* r = s_map[1](a, b, c, d, e, f, g, h); Listed(a); return r; }
/* wherever the drop is put on the map table, it is the Great Court */
typedef void (*DropFn)(uint64_t who, const float* at);
static DropFn s_drop;
static void Drop(uint64_t who, const float* at)
{
    static const float court[3] = {0, 0, 0};
    float p[3] = {0};
    if (Chosen()) { ReadAt((uintptr_t)at, p, 12); Log("the drop: %.0f %.0f, made the Great Court", (double)p[0], (double)p[1]); at = court; }
    s_drop(who, at);
}

/* ---- the walls ---- */
#define CUTS (COUNT_OF(kCut) + COUNT_OF(kColumn))
#define WALL_SUNK 1.5f            /* a Hellbomb's crater beside one is 0.9 m deep */
static uint64_t g_pieceUnit[2];   /* our own wall and pillar (hellforge-data.json): solid boxes that nothing breaks */
#define CUT_MAKE 0x812CC0u   /* helldivers2.exe */
#define CUT_LOCKS 0x27C6350u
static int g_cutOk;
static uint32_t (*g_worldId)(const void*);
static uint64_t g_frontUnit[COUNT_OF(kFront)], g_columnUnit, g_lowUnit, g_plateUnit, g_slabUnit, g_beamUnit;
/* The world the map is being made for: the steps' own (+0x40). From the war table the ship stays, as the main world, until the hellpods are
 * gone (0.3.1: the palace was put up in the ship's world and went with it). It has to be one of the engine's worlds (what MainWorld reads). */
static uintptr_t MapWorld(void* map)
{
    uintptr_t world = 0, code = exe + 0x317DE0, core;
    int32_t rel = 0;
    uint32_t n = 0;
    if (!hf->code_matches(code, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9") || !ReadAt(code + 18, &rel, 4)) return 0;
    core = Pointer(code + 22 + (intptr_t)rel);
    if (!ReadAt((uintptr_t)map + 0x40, &world, 8) || !world || !core || !ReadAt(core + 0x590, &n, 4) || n > 64) return 0;
    /* (the list is behind a pointer; 0.3.2 took it to be in place, and refused the right world) */
    uintptr_t list = Pointer(core + 0x598);
    for (uint32_t i = 0; list && i < n; i++) if (Pointer(list + 8ull * i) == world) return world;
    if (g_worldId && g_cutOk && g_worldId((const void*)world) < 4) return world;   /* one with physics is as good */
    Log("the map's world %p is none of the engine's %u", (void*)world, n);
    return 0;
}
static int StandAs(uint64_t res, const float turn[9], float x, float y, float z)
{
    HfFn_WorldSpawnUnit spawn = hf_fn_WorldSpawnUnit(self);
    uint64_t none = 0;
    float pose[16] = {turn[0], turn[1], turn[2], 0, turn[3], turn[4], turn[5], 0, turn[6], turn[7], turn[8], 0, x, y, z, 1};
    void* w = (void*)g_walls.world;
    if (spawn && w && KbUnitLoaded(res) && spawn(w, &res, &none, pose, 0, 0, 1, 0)) return 1;
    Log("a piece was refused: %016llx at %.0f %.0f", (unsigned long long)res, (double)x, (double)y);
    return 0;
}
static int Stand(uint64_t res, float x, float y, float z, float degrees)
{
    float a = degrees * 0.01745329f, c = cosf(a), s = sinf(a), turn[9] = {c, s, 0, -s, c, 0, 0, 0, 1};
    return StandAs(res, turn, x, y, z);
}
/* A roof's solid box (kRoof): the wall's box (x -1..0, y -12..0, z 0..11) or the pillar's (x -4..0, y 0..3.3, z 0..11) laid flat with its
 * lowest corner at x y z, or the wall's upright. The rows are where the box's own x, y and z point; the move brings the corner there. */
static int Roof(const float r[4])
{
    static const struct { int beam; float turn[9], move[3]; } kLie[] = {
        {0, {0, 0, -1, 0, 1, 0, 1, 0, 0}, {0, 12, 0}},           /* 11 x 12 m */
        {0, {0, 0, -1, -1, 0, 0, 0, 1, 0}, {0, 0, 0}},           /* 12 x 11 m */
        {1, {1, 0, 0, 0, 0, -1, 0, 1, 0}, {4.04f, 0, 3.27f}},    /* 4 x 11 m */
        {1, {0, 1, 0, 0, 0, -1, -1, 0, 0}, {10.98f, 4.04f, 3.27f}},   /* 11 x 4 m */
        {0, {1, 0, 0, 0, 1, 0, 0, 0, 1}, {0, 0, 0}},             /* upright, long in y: at its own origin */
        {0, {0, 1, 0, -1, 0, 0, 0, 0, 1}, {0, 0, 0}}};           /* upright, long in x */
    int k = (int)r[0];
    return StandAs(kLie[k].beam ? g_beamUnit : g_slabUnit, kLie[k].turn, r[1] + kLie[k].move[0], r[2] + kLie[k].move[1], r[3] + kLie[k].move[2]);
}
/* A column's body: thin plates 1.4 m wide and 4.7 m high that hang from their unit, turned across each other, in two storeys. */
#define PLATE_HIGH 4.66f
static int Column(float x, float y, int low)
{
    int n = Stand(low ? g_lowUnit : g_columnUnit, x, y, PLATE_HIGH, 0);
    for (int i = 1; i < 4; i++) n += Stand(g_plateUnit, x, y, PLATE_HIGH, 45.0f * (float)i);
    return low ? n : n + Stand(g_plateUnit, x, y, 8.3f, 0) + Stand(g_plateUnit, x, y, 8.3f, 90);
}
static int Cut1(int i)
{
    static float points[COUNT_OF(kCut) + COUNT_OF(kColumn)][24];
    float box[4];
    if (i < COUNT_OF(kCut)) memcpy(box, kCut[i], sizeof box);
    else { box[0] = kColumn[i - COUNT_OF(kCut)][0]; box[1] = kColumn[i - COUNT_OF(kCut)][1]; box[2] = box[3] = 1.8f; }
    static uint32_t eight = 8;
    struct { uint32_t type, world, material, enable; const void* transform; uint64_t key; const void *points, *sizes; int32_t pointCount, sizeCount; uint32_t packed; } a;
    uintptr_t world = Pointer(game + 0x346BFA0);
    uint64_t lock = 0;
    uint32_t id = world && g_cutOk ? g_worldId((const void*)world) : 9;
    if (id >= 4 || !ReadAt(exe + CUT_LOCKS + 8u * id, &lock, 8) || !lock) return 0;
    for (int k = 0; k < 8; k++)
    {
        static const float x[4] = {-0.5f, 0.5f, 0.5f, -0.5f}, y[4] = {-0.5f, -0.5f, 0.5f, 0.5f};
        points[i][3 * k] = box[0] + x[k % 4] * box[2];
        points[i][3 * k + 1] = box[1] + y[k % 4] * box[3];
        points[i][3 * k + 2] = k < 4 ? -5.0f : 5.0f;
    }
    memset(&a, 0, sizeof a);
    a.type = 2; a.world = id; a.material = UINT32_MAX; a.enable = 1; a.points = points[i]; a.sizes = &eight; a.pointCount = 8; a.sizeCount = 1; a.packed = 1;
    uint32_t was = __builtin_ia32_stmxcsr();
    __builtin_ia32_ldmxcsr(was | 0x8000);   /* as the game does round this call */
    uint32_t cut = ((uint32_t (*)(void*))(exe + CUT_MAKE))(&a);
    __builtin_ia32_ldmxcsr(was);
    return cut != 0;
}
/* All of them at once, while the map loads and nothing moves yet: fixed walls put in later, in the middle of a mission, ended the
 * game (0.2.0: a ray met the collision tree half changed). */
static void WallsBuild(void* map)
{
    LARGE_INTEGER f, t0, t1;
    int n = 0;
    HfFn_MainWorld mainWorld = hf_fn_MainWorld(self);
    uintptr_t first = mainWorld ? (uintptr_t)mainWorld() : 0;
    g_walls.built = 1;
    g_walls.world = MapWorld(map);
    if (!g_walls.world) { Log("the map's own world was not found: the main one"); g_walls.world = first; }
    if (!KbUnitLoaded(g_pieceUnit[0]) || !KbUnitLoaded(g_pieceUnit[1])) { Log("NO WALLS: our wall pieces are not loaded"); return; }
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    for (int i = 0; i < COUNT_OF(kPiece); i++) n += Stand(g_pieceUnit[kPiece[i].pillar], kPiece[i].x, kPiece[i].y, -WALL_SUNK, kPiece[i].turned ? 90.0f : 0);
    for (int i = 0; i < COUNT_OF(kFront); i++) n += Stand(g_frontUnit[i], 0, 0, 0, 0);
    for (int i = 0; i < COUNT_OF(kColumn); i++) n += Column(kColumn[i][0], kColumn[i][1], kColumn[i][2] > 0);
    for (int i = 0; i < COUNT_OF(kRoof); i++) n += Roof(kRoof[i]);
    QueryPerformanceCounter(&t1);
    Log("the palace: %d pieces in %.1f ms, world %p (%s)", n, (double)(t1.QuadPart - t0.QuadPart) * 1000 / (double)f.QuadPart, (void*)g_walls.world, g_walls.world == first ? "the main one" : "the ship's is still the main one");
}
/* One step of the list, the one *at names (a step can take several calls); steps whose flags meet `mask` are another thread's */
typedef uint64_t (*StepFn)(uint8_t* list, void* map, uint32_t* at, uint32_t count, void* stop, uint32_t mask);
static StepFn s_step;
static uint64_t Step(uint8_t* list, void* map, uint32_t* at, uint32_t count, void* stop, uint32_t mask)
{
    if (g_blank && list == g_list && !g_walls.built && at && *at == g_wallsAt && *at < count && !(mask & *(uint32_t*)(list + (uintptr_t)*at * ROW + 0x1998)) && hf->game_state(self) != HF_STATE_SHIP) WallsBuild(map);
    return s_step(list, map, at, count, stop, mask);
}
static void WallsFrame(void)
{
    if (g_walls.done) return;
    if (!g_walls.cut) Log("in the mission's world");
    for (int k = 0; k < 2 && g_walls.cut < CUTS; k++) g_walls.cuts += Cut1(g_walls.cut++);
    if (g_walls.cut == CUTS) { g_walls.done = 1; Log("%d of %d boxes cut out of the enemies' paths", g_walls.cuts, CUTS); }
}

#include "respawn.h"

/* ---- the way there and back (the one that hosts) ---- */
#define SHUTTLE UINT64_C(0xEF3A4136B21592CB)
#define BERSERKER UINT64_C(0xA6A68D8AF177F3A1)
#define TROOPER UINT64_C(0x7ECE5304F868F6B3)
#define DEVASTATOR UINT64_C(0xAE63E525853D7044)
#define SHUTTLE_SPAWN 0xFD9710u
#define CHASERS 6
#define CHASE_EVERY 9.0
#define CHASE_BEHIND 28.0f
enum { WAY_IN, WAY_BACK, WAY_OUT };
static struct { int stage, wave, spawned; double next; uint32_t foe[CHASERS]; } g_way;
static const float kBack[][2] = {{0, 100}, {0, 84}, {-20, 83}, {-56.7f, 83}, {-56.7f, 30}, {-56.7f, 9.5f}, {-30, 9.5f}, {0, 9.5f}};   /* saloon, hall, library, stable court, great court */
static float BackLength(int upto) { float l = 0; for (int i = 1; i <= upto; i++) l += hypotf(kBack[i][0] - kBack[i - 1][0], kBack[i][1] - kBack[i - 1][1]); return l; }
/* how far along the way back a place is (its nearest point), and the place that far along */
static float Along(const float p[3])
{
    float best = 1e9f, at = 0, l = 0;
    for (int i = 1; i < COUNT_OF(kBack); i++)
    {
        float x = kBack[i][0] - kBack[i - 1][0], y = kBack[i][1] - kBack[i - 1][1], n = hypotf(x, y);
        float t = ((p[0] - kBack[i - 1][0]) * x + (p[1] - kBack[i - 1][1]) * y) / (n * n);
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        float d = hypotf(p[0] - kBack[i - 1][0] - t * x, p[1] - kBack[i - 1][1] - t * y);
        if (d < best) { best = d; at = l + t * n; }
        l += n;
    }
    return at;
}
static void PlaceAlong(float s, float out[3])
{
    int i = 1;
    out[2] = 0.5f;
    if (s < 0) s = 0;
    while (i < COUNT_OF(kBack) - 1 && s > BackLength(i)) i++;
    float a = BackLength(i - 1), t = (s - a) / (BackLength(i) - a);
    t = t > 1 ? 1 : t;
    out[0] = kBack[i - 1][0] + t * (kBack[i][0] - kBack[i - 1][0]);
    out[1] = kBack[i - 1][1] + t * (kBack[i][1] - kBack[i - 1][1]);
}
static int Beam(void)
{
    HfFn_ActivateStratagemBeacon activate = hf_fn_ActivateStratagemBeacon(self);
    static uint8_t record[0x1000];
    float at[4] = {0, 9, 0, 0};
    uintptr_t list = Pointer(game + 0x3326E68), manager = 0;
    uint32_t n = 0, id = 0;
    if (!activate || !list || !ReadAt(list + 0x5B98, &n, 4)) return 0;
    for (uint32_t i = 0; i < n && i < 4096 && !manager; i++) if (ReadAt(list + 0x5BA0 + i * 16 + 8, &id, 4) && id == 0x8F) manager = Pointer(list + 0x5BA0 + i * 16);
    uint32_t e = g_players ? g_player[0].entity : 0;
    if (!manager || !e) return 0;
    memset(record, 0, sizeof record);
    memcpy(record + 0x610, at, 12);
    activate((void*)manager, -1, e, at, record, HF_STRATAGEM_EXTRACTION_BEACON, 0xFFFFFFFFu, 0, 0, 0);
    return 1;
}
static uint32_t Shuttle(void)
{
    static uint8_t context[0x1000];
    _Alignas(8) uint8_t d[0x58] = {1};
    const float at[3] = {0, 14, 0}, pose[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -286, 150, 1};   /* from the south, 150 m up */
    uint32_t none = 0x7FFF, e = 0;
    void* c = context;
    if (!hf->code_matches(game + SHUTTLE_SPAWN, "4c 8b dc 49 89 5b 10 49 89 73 20 57 48 81 ec a0 00 00 00")) return 0;
    memset(context, 0, sizeof context);
    memcpy(context + 0x610, at, 12);
    memcpy(d + 4, &none, 4); memcpy(d + 8, pose, sizeof pose); memcpy(d + 0x48, &c, 8);
    ((uint32_t* (*)(uint32_t*, uint64_t, void*))(game + SHUTTLE_SPAWN))(&e, SHUTTLE, d);
    return e;
}
static void Chase(void)
{
    static const uint64_t kWave[] = {TROOPER, TROOPER, BERSERKER, TROOPER, DEVASTATOR, TROOPER};
    float p[3], last = 1e9f, spot[3];
    int slot = -1;
    if (g_now < g_way.next) return;
    for (int i = 0; i < CHASERS; i++) if (!g_way.foe[i] || !Alive(g_way.foe[i])) { g_way.foe[i] = 0; slot = i; }
    for (int i = 0; i < g_players; i++) if (Alive(g_player[i].entity) && PosOf(g_player[i].entity, p) && Along(p) < last) last = Along(p);   /* behind the last of them */
    if (slot < 0 || last > 1e8f) return;
    uint64_t res = kWave[g_way.wave % COUNT_OF(kWave)];
    int r = KbLoadFor(res);
    if (r == HF_PACKAGE_LOADING) return;
    g_way.wave++;
    g_way.next = g_now + CHASE_EVERY;
    if (r != HF_PACKAGE_RESIDENT) { Log("a chaser's package was refused"); return; }
    PlaceAlong(last - CHASE_BEHIND, spot);
    g_way.foe[slot] = KbSpawnEntity(res, spot, "a chaser");
    if (g_way.foe[slot]) { g_way.spawned++; Log("chaser %d at %.0f %.0f, the last Helldiver %.0f m along", g_way.spawned, (double)spot[0], (double)spot[1], (double)last); }
}
static int AnyIn(float x0, float y0, float x1, float y1)
{
    float p[3];
    for (int i = 0; i < g_players; i++) if (Alive(g_player[i].entity) && PosOf(g_player[i].entity, p) && p[0] > x0 && p[0] < x1 && p[1] > y0 && p[1] < y1) return 1;
    return 0;
}
/* Hina, who waits in the Great Hall (Hina Boss, hina_boss_den): -1 she cannot come, 0 not there yet, 1 waiting, 2 fighting, 3 beaten */
static int Hina(int wake)
{
    static const float spot[3] = {0, 57, 0.3f};   /* the south end */
    /* her room: between the arcades; from wall to wall if her mod knows to keep off their columns (Hina Boss 0.1.21) */
    static float box[4] = {-13, 53, 13, 87};
    static const float wide[4] = {-24.5f, 51.7f, 24.5f, 87.7f}, rows[2][6] = {{-15, 53, 6.6667f, 6, 1.9f, 1.35f}, {15, 53, 6.6667f, 6, 1.9f, 1.35f}};
    static int (*den)(const float*, const float*, int);
    HMODULE m = den ? NULL : GetModuleHandleA("hina_boss.dll");
    if (m)
    {
        int (*row)(const float (*)[6], int) = (int (*)(const float (*)[6], int))(void*)GetProcAddress(m, "hina_boss_den_rows");
        den = (int (*)(const float*, const float*, int))(void*)GetProcAddress(m, "hina_boss_den");
        if (den && row && row(rows, 2)) memcpy(box, wide, sizeof box);
        Log("Hina's room: %s", box[0] == wide[0] ? "the whole hall, through its arches" : "between the arcades (an older Hina Boss)");
    }
    return den ? den(spot, box, wake) : -1;
}
static void WayFrame(void)
{
    static int was = -2;
    int hina = Hina(AnyIn(-26, 50.5f, 27, 87));
    if (hina != was) { was = hina; Log("Hina: %s", hina < 0 ? "cannot come (the way back begins without her)" : hina == 0 ? "not there yet" : hina == 1 ? "waiting in the Great Hall" : hina == 2 ? "fighting" : "beaten"); }
    if (g_way.stage == WAY_IN && (hina == 3 || (hina < 0 && AnyIn(-20, 58, 20, 80))))
    {
        g_way.stage = WAY_BACK;
        g_way.next = g_now + 8;
        Log("the way back begins (the beam: %s)", Beam() ? "asked for" : "not possible");
        ObjDone();
    }
    if (g_way.stage != WAY_IN) Chase();
    if (g_way.stage == WAY_BACK && AnyIn(-26, -20, 26, 37)) { g_way.stage = WAY_OUT; Log("back in the Great Court: the shuttle is entity %u; %d chasers came", Shuttle(), g_way.spawned); }
}

/* ---- the frame ---- */
static void Tick(HfMod* mod, float dt, void* user)
{
    uint8_t running = 0;
    (void)mod; (void)user;
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission) { if (was) { memset(&g_way, 0, sizeof g_way); g_obj.spawned = 0; } if (hf->game_state(self) == HF_STATE_SHIP) ObjShip(); return; }
    if (!g_blank || !g_walls.world || Pointer(game + 0x346BFA0) != g_walls.world) return;   /* (still on the way down from the ship) */
    ObjShip();
    WallsFrame();
    PlayersFrame();
    if (g_walls.done) { SlotsFrame(); PodsFrame(); LostFrame(dt); }
    if (Role() != HF_SESSION_JOINER && g_walls.done) { ObjSpawn(); WayFrame(); }
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    (void)event; (void)user;
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("OFF: not build " BUILD); return; }
    game = g; exe = x;
    KbWorldInstall();
    KbSpawnInstall();
    if (!hf->code_matches(g + 0xC1A310, "4C 89 4C 24 20 4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08") || hf->hook(mod, g + 0xC1A310, (void*)Map0, (void**)&s_map[0])) Log("OFF: the map's making could not be hooked");
    if (!hf->code_matches(g + 0xC272A0, "48 89 5C 24 20 4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08") || hf->hook(mod, g + 0xC272A0, (void*)Map1, (void**)&s_map[1])) Log("the second map list could not be hooked");
    if (!hf->code_matches(g + 0x1350540, "48 89 5c 24 18 48 89 4c 24 08 56 48 83 ec 40") || hf->hook(mod, g + 0x1350540, (void*)Drop, (void**)&s_drop)) Log("the drop could not be hooked: drop in the middle of the map");
    if (!hf->code_matches(g + 0xC14950, "40 55 53 56 57 41 54 41 56 41 57 48 8d ac 24 c0 ea ff ff b8 40 16 00 00") || hf->hook(mod, g + 0xC14950, (void*)Step, (void**)&s_step)) Log("NO WALLS: the map's steps could not be hooked");
    if (!hf->code_matches(g + RESPAWN_SEND, "48 89 5C 24 08 57 48 81 EC 90 00 00 00 48 8B 05") || hf->hook(mod, g + RESPAWN_SEND, (void*)Respawn, (void**)&s_respawn)) Log("respawns could not be hooked: they land where the game puts them");
    g_worldId = (void*)(x + 0x79F860);
    g_cutOk = hf->code_matches(x + CUT_MAKE, "48 89 5C 24 18 55 56 57 41 54 41 55") && hf->code_matches(x + 0x79F860, "33 c0 4c 8d 05 c7 b2 01 02 0f 1f 80 00 00 00 00 49 39 0c c0 74 0c ff c0 83 f8 04 75 f3");
    Log("ready: %d wall pieces, enemies' paths %s", COUNT_OF(kPiece), g_cutOk ? "round them" : "NOT round them");
}
/* for Hina Boss: she does not come down by herself after the objectives of this mission */
HF_MOD_EXPORT int gehenna_dungeon_here(void) { return g_blank != 0; }
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Gehenna Dungeon " VERSION);
    g_pieceUnit[0] = api->resource_hash("yui/gehenna-dungeon/wall");
    g_pieceUnit[1] = api->resource_hash("yui/gehenna-dungeon/pillar");
    g_columnUnit = api->resource_hash("yui/gehenna-dungeon/column");
    g_plateUnit = api->resource_hash("yui/gehenna-dungeon/plate");
    g_slabUnit = api->resource_hash("yui/gehenna-dungeon/slab");
    g_beamUnit = api->resource_hash("yui/gehenna-dungeon/beam");
    g_lowUnit = api->resource_hash("yui/gehenna-dungeon/column_low");
    for (int i = 0; i < COUNT_OF(kFront); i++) { char name[80]; snprintf(name, sizeof name, "yui/gehenna-dungeon/%s", kFront[i]); g_frontUnit[i] = api->resource_hash(name); }
    ObjInit();
    if (api->on(mod, HF_EVENT_ENTITIES_READY, ObjReady, NULL)) Log("NO OBJECTIVE: no word when the tables are in");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
