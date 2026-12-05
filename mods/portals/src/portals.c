/* Portals (Yui 2026-12-01; played solo, co-op untested): a stratagem, the Portal Anchor (Left, Down, Right, Up; 2 minutes' cooldown, no
 * limit on uses), that sets a portal where its beacon lands: the MD-6's mine lies there as its device (the mine's model
 * only, as W's Jack in the Box lays it: it never goes off) and a frame stands over it, facing the one who threw it
 * (drawn by the Portals HUD). Walk into a portal and you come out of the next one placed after it; the last one leads
 * back to the first. As many portals as are placed (MAX_PORTALS: the oldest goes once there are more).
 *
 * 0.1.1: the device is the MD-6's mine as a bare unit (W 0.7.8's way: the minefield's package asked for, the unit
 *   spawned with the engine's WorldSpawnUnit, taken away with the world table's destroy entry), not a hellpod dropping
 *   a real anti-tank mine; with no hellpod the portal stands on the beacon.
 * 0.1.2: 0.1.1's stratagem was refused (played: "a base stratagem is not one players can pick": the flare is cut
 *   content), so it was in no loadout. Its base is now the Orbital Smoke Strike with Fire Mission's spotting round as its
 *   payload: one shell with no blast and no damage (so no smoke).
 * 0.1.3 and 0.1.4 tried a hellpod (the MD-6's, its deployer throwing nothing, then one dud mine): 0.1.3 crashed in
 *   the minefield's blast request (a field of 0 mines), and a pod or a falling shell is not wanted (Yui).
 * 0.1.5: back to 0.1.2's call-in, the one round unseen: no particle effects (+0x48, +0x70 at 0) and a lifetime of
 *   0.01 s (+0x34), so it expires as it is fired, far over the map, with no expiry blast. Only the beacon and the
 *   portal's mine model (W's) show.
 * 0.1.6 (0.1.5 played: portals placed, 3 chained 1 > 2 > 3 > 1, no errors): its own stratagem icon (a portal arch over its
 *   mine; hellforge-data.json builds it from images/portal_anchor.png) and the mod's icon.
 * 0.1.7: co-op through the host's shared table (share_set), so late joiners get every portal and every game chains them
 *   in the same order: a joined player's portal goes to the host (send HF_TO_HOST), the host numbers it and puts it in
 *   the table (row key: its number from 1; row 0 the mission's epoch, so rows of an earlier mission are ignored), and
 *   every game rebuilds its list from the table (HF_ON_SHARE, and once a second). Solo: as before. The HUD's frames are
 *   cut at the camera's near plane and the screen's edges instead of an edge being left out (played: at some angles a
 *   near portal showed two sides).
 * 0.1.8: the HUD only (played 0.1.7: portals still lost edges, standing further off): HD2Runtime's overlay draws at most
 *   1024 items a frame, and the dotted lines spent hundreds per portal; a line is now a few boxes, from a frame budget.
 * 0.1.9: each portal's icon and number on the minimap (MinimapFrame), drawn over it by a HellForge screen: no HUD
 *   marker reaches the minimap (Portal Marker Probe 0.1.x). Lined up by Yui with Portal Marker Probe 0.2.x on a
 *   16:9 1080-unit screen at the default HUD: a marked spot stayed on its place at every zoom and at the map's edge.
 * 0.1.10 (0.1.9 played: icons on their spots at every zoom, but they stayed on the screen with the big map open, dead
 *   or in a menu: UpdateMapScreen runs whether or not the minimap shows): shown only when UpdateMapScreen itself goes on
 *   to draw (MapUp: the map object's +0x194 set, and +0x195 set or its widget's flag and size), and each part is logged
 *   when it changes.
 * 0.1.11 (0.1.10 played: icons hide with the minimap): the circle's place and size read from the map object instead
 *   of Yui's line-up, so they fit any resolution and HUD scale (Portal Marker Probe 0.3.0's snapshots at 1920 x 1080,
 *   1280 x 768 and 1280 x 720 at three HUD scales).
 * 0.1.12 (0.1.11 played: icons fit at every resolution and HUD scale): no voice line when it is called (played: the
 *   Helldiver said the smoke strike's "deploying smoke screen"). The line is the row's voice key (+0xE8, 0 none), read
 *   by the throw (game.dll 0xA90AE0, 0x6C65F0) and the call-in without a throw (0x6A6FE0) before PlayVoiceLine
 *   (0x139F930); the row is a copy of the smoke strike's, so it had its key. Only the Anchor's own row is cleared,
 *   checked once a second as a live reload rebuilds it from the base.
 *
 * Co-op: everyone needs the mod. The thrower's game places the portal and tells the others; every game draws them,
 * lays its own mine model and moves its own Helldiver through them. Portals last the mission.
 *
 * Facts it rests on: the Warp Pack's own position and velocity setters (game.dll 0x5A2BB0 and 0x4A7550, the kit base's
 * warp setters, as Faelynn's Loyal Dash teleports with them) on this machine's own Helldiver; the game's raycast for the
 * ground (Destroyer's filter and flags); HF_ON_STRATAGEM's beacon; W's mine model (MD-6 mine unit ee89cc10d80b6afb in
 * the minefield deployer's loadout package).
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
#include "hellforge_net.h"

#define VERSION "0.1.20"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

/* the portal: a frame W m wide and H m tall standing OFFSET m in front of the beacon (toward the thrower; 0: on it),
 * its trigger DEPTH m either side of its face */
#define WIDTH 2.0f
#define HEIGHT 3.0f
#define OFFSET 0.0f
#define DEPTH 0.6f
#define EXIT 1.6f       /* you come out this far in front of the next portal */
#define PORTALS 64
#define MAX_PORTALS 0   /* 0: no limit; else the oldest goes past this many */
#define GROUND_FILTER 0x393D9518u
#define GROUND_FLAGS 0x80000009u

static uint32_t g_type;            /* the Portal Anchor's StratagemType */
static int g_ready;

typedef struct Portal { float c[3], n[2]; uint32_t mine; int wantMine; uint64_t key; } Portal;
static Portal g_portal[PORTALS];
static int g_count;
/* for the HUD (its render thread): a copy made at the end of each frame */
static float g_hudList[PORTALS * 6];
static volatile int g_hudCount;

typedef struct PortalMsg { uint32_t magic; float c[3], n[2]; } PortalMsg;
#define MAGIC 0x31525450u /* "PTR1" */
/* the host's shared table: row 0 {ROW_MAGIC, epoch}; row k (1 and up) the k-th portal {ROW_MAGIC, epoch, c, n} */
typedef struct PortalRow { uint32_t magic, epoch; float c[3], n[2]; } PortalRow;
#define ROW_MAGIC 0x31575250u /* "PRW1" */
static uint32_t g_epoch;           /* the host's, this mission */
static uint64_t g_seq;             /* the host's last portal number */
static int g_dirty;
static double g_rebuildAt;

/* a beacon waiting for the physics queries (the ground under it) */
static int g_pending;
static float g_pendAt[3], g_pendN[2];
static double g_pendT0;
/* after a jump: nothing until she has stepped out of every portal (and a moment) */
static int g_armed = 1;
static double g_armAt;
static unsigned g_jumps;

static uint32_t Role(void)
{
    HfSession s = {0};
    if (hf->session) hf->session(self, &s);
    return s.role;
}
/* the ground under (x, y) near height z: a ray from 2.5 m above down 6 m; z itself when it finds nothing */
static float Ground(uint32_t unit, float x, float y, float z)
{
    if (!g_raycast) return z;
    float from[3] = {x, y, z + 2.5f}, down[3] = {0, 0, -1};
    g_rayBodies = 1;
    float d = RayWith(unit, from, down, 6.0f, GROUND_FILTER, GROUND_FLAGS, NULL);
    g_rayBodies = 0;
    return d >= 0 && d <= 6.0f ? from[2] - d : z;
}
/* ---- the device: the MD-6's mine as a bare unit (W's Jack in the Box) ------------------------------------------- */
#define UNIT_TYPE 0xE0A48D0BE9A7453Full
#define MD6_MINE 0xEE89CC10D80B6AFBull
static uint64_t g_minePackage;     /* 0 not looked for yet, ~0 none */
static int g_mineReady, g_destroyOk;
static void* g_mineWorld;
static unsigned g_mines;
static int UnitLoaded(uint64_t res)
{
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    return can && (can(UNIT_TYPE, res) & 1);
}
/* the minefield's package asked for until the mine's unit can be had (each mission: its world is new) */
static void MineReadyFrame(void)
{
    static double again;
    static int told;
    if (g_mineReady || g_now < again) return;
    again = g_now + 0.5;
    if (!g_minePackage)
    {
        uint32_t stride = 0;
        uintptr_t r = hf->component_record("LoadoutPackageComponentData", HF_ENTITY_MD6_ANTIPERSONNEL_MINEFIELD, &stride);
        if (!r || !ReadAt(r + 8, &g_minePackage, 8) || !g_minePackage) g_minePackage = ~0ull;
        Log("the mine's package (the MD-6 deployer's): %016llx", (unsigned long long)g_minePackage);
    }
    if (g_minePackage == ~0ull) return;
    int s = hf->load_package(self, g_minePackage);
    if (!s) { if (!told++) Log("the mine's package was refused: portals stand without their mine"); g_minePackage = ~0ull; return; }
    if (s != HF_PACKAGE_RESIDENT || !UnitLoaded(MD6_MINE)) return;
    HfFn_MainWorld world = hf_fn_MainWorld(self);
    g_mineWorld = world ? world() : NULL;
    if (!g_mineWorld) return;
    g_mineReady = 1;
    Log("the mine's model is ready (world %p)", g_mineWorld);
}
static uint32_t MineSpawn(const float at[3], const float n[2])
{
    HfFn_WorldSpawnUnit spawn = hf_fn_WorldSpawnUnit(self);
    if (!g_mineReady || !spawn || g_mines >= 300 || !UnitLoaded(MD6_MINE)) return 0;
    /* turned to face as the portal does: its x along the frame, its y along the facing */
    float pose[16] = {-n[1], n[0], 0, 0, n[0], n[1], 0, 0, 0, 0, 1, 0, at[0], at[1], at[2], 1};
    uint64_t res = MD6_MINE, name = 0;   /* the name by pointer, never NULL (W 0.7.7) */
    uint32_t handle = 0;
    void* unit = spawn(g_mineWorld, &res, &name, pose, 0, 0, 1, 0);
    if (!unit || !ReadAt((uintptr_t)unit + 8, &handle, 4)) handle = 0;
    g_mines++;
    if (g_mines <= 10) Log("a portal's mine laid at %.1f %.1f %.1f: unit %08x", (double)at[0], (double)at[1], (double)at[2], handle);
    return handle;
}
static void MineTake(uint32_t handle)
{
    typedef void (*DestroyFn)(void* world, uint32_t unit);
    uintptr_t api, table;
    DestroyFn destroy;
    void* world;
    if (!handle || !g_inMission || !g_destroyOk || !(api = Pointer(game + 0x3326308)) || !(table = Pointer(api + 8)) ||
        !(destroy = (DestroyFn)Pointer(table + 0x60)) || !(world = (void*)Pointer(game + 0x346BFA0))) return;
    destroy(world, handle);
}
static void MinesFrame(void)
{
    MineReadyFrame();
    if (!g_mineReady) return;
    for (int i = 0; i < g_count; i++)
        if (g_portal[i].wantMine) { g_portal[i].wantMine = 0; g_portal[i].mine = MineSpawn(g_portal[i].c, g_portal[i].n); }
}

static void Add(const float c[3], const float n[2], const char* who)
{
    for (int i = 0; i < g_count; i++)
        if (Dist2(g_portal[i].c, c) < 0.25f) return; /* the same portal heard twice */
    if (g_count == PORTALS || (MAX_PORTALS > 0 && g_count >= MAX_PORTALS))
    {
        MineTake(g_portal[0].mine);
        memmove(g_portal, g_portal + 1, sizeof g_portal[0] * (size_t)(g_count - 1));
        g_count--;
        Log("the oldest portal closes (%d at most)", MAX_PORTALS > 0 ? MAX_PORTALS : PORTALS);
    }
    Portal* p = &g_portal[g_count++];
    memcpy(p->c, c, 12);
    memcpy(p->n, n, 8);
    p->mine = 0;
    p->wantMine = 1;
    p->key = 0;
    Log("portal %d of %d at %.1f %.1f %.1f facing %.2f %.2f (%s)%s", g_count, g_count, c[0], c[1], c[2], n[0], n[1], who,
        g_count < 2 ? ": it leads nowhere until a second one stands" : "");
}
/* ---- co-op: the host's shared table ----------------------------------------------------------------------------- */
static int Shared(void) { return Role() != HF_SESSION_SOLO && hf->share_set && hf->share_get && hf->share_row; }
/* every row of the table removed (the host, at a mission's start and end) */
static void TableClear(void)
{
    uint64_t keys[PORTALS * 2 + 8];
    uint32_t n = 0, bytes;
    uint64_t key;
    uint8_t v[HF_SHARE_VALUE_MAX];
    for (uint32_t i = 0; n < sizeof keys / sizeof keys[0] && hf->share_row(self, i, &key, v, sizeof v, &bytes); i++) keys[n++] = key;
    for (uint32_t i = 0; i < n; i++) hf->share_set(self, keys[i], NULL, 0);
}
/* the host: a new mission's table */
static void TableStart(void)
{
    TableClear();
    g_epoch = (GetTickCount() ^ (uint32_t)(uintptr_t)&g_epoch) | 1u;
    g_seq = 0;
    PortalRow r = {ROW_MAGIC, g_epoch, {0, 0, 0}, {0, 0}};
    if (hf->share_set(self, 0, &r, 8)) Log("the shared table refused the mission's row: joined players see no portals");
    else Log("hosting: the portals are shared with the lobby (epoch %08x)", g_epoch);
}
/* the host: a portal numbered and shared (and the oldest dropped past the limit) */
static void HostPlace(const float c[3], const float n[2], const char* who)
{
    if (!g_epoch) TableStart();
    PortalRow r = {ROW_MAGIC, g_epoch, {c[0], c[1], c[2]}, {n[0], n[1]}};
    g_seq++;
    if (hf->share_set(self, g_seq, &r, sizeof r)) { Log("the shared table refused portal %llu (%s)", (unsigned long long)g_seq, who); return; }
    int limit = MAX_PORTALS > 0 ? MAX_PORTALS : PORTALS;
    if (g_seq > (uint64_t)limit) hf->share_set(self, g_seq - (uint64_t)limit, NULL, 0);
    Log("portal %llu shared (%s)", (unsigned long long)g_seq, who);
    g_dirty = 1;
}
static int CmpKey(const void* a, const void* b)
{
    uint64_t x = ((const Portal*)a)->key, y = ((const Portal*)b)->key;
    return x < y ? -1 : x > y;
}
/* every game: the list as the table holds it, in the host's order; mines kept for the portals that stay */
static void Rebuild(void)
{
    PortalRow head, r;
    uint32_t bytes;
    uint64_t key;
    if (hf->share_get(self, 0, &head, sizeof head) < 8 || head.magic != ROW_MAGIC) return;   /* no table yet */
    Portal next[PORTALS];
    int n = 0;
    for (uint32_t i = 0; n < PORTALS && hf->share_row(self, i, &key, &r, sizeof r, &bytes); i++)
    {
        if (!key || bytes != sizeof r || r.magic != ROW_MAGIC || r.epoch != head.epoch) continue;
        if (!isfinite(r.c[0]) || !isfinite(r.c[1]) || !isfinite(r.c[2])) continue;
        Portal* p = &next[n++];
        memset(p, 0, sizeof *p);
        memcpy(p->c, r.c, 12);
        memcpy(p->n, r.n, 8);
        p->key = key;
        p->wantMine = 1;
    }
    qsort(next, (size_t)n, sizeof next[0], CmpKey);
    int changed = n != g_count;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < g_count; j++)
            if (g_portal[j].key && g_portal[j].key == next[i].key)
            { next[i].mine = g_portal[j].mine; next[i].wantMine = g_portal[j].wantMine; g_portal[j].key = 0; break; }
    for (int j = 0; j < g_count; j++)
        if (g_portal[j].key) { changed = 1; MineTake(g_portal[j].mine); }   /* gone from the table */
    memcpy(g_portal, next, sizeof next[0] * (size_t)n);
    g_count = n;
    if (changed) Log("portals as the host shares them: %d", n);
}

/* the thrower's game: the portal's place once the ground there can be asked */
static void PlaceFrame(void)
{
    if (!g_pending) return;
    if (!QueryIdle())
    {
        if (g_now - g_pendT0 < 1.0) return;
        Log("the physics queries stayed busy: the portal stands at the beacon's height");
    }
    g_pending = 0;
    uint32_t unit = UnitOf(atomic_load(&g_avatar));
    float c[3] = {g_pendAt[0] + g_pendN[0] * OFFSET, g_pendAt[1] + g_pendN[1] * OFFSET, g_pendAt[2]};
    c[2] = Ground(unit, c[0], c[1], c[2]);
    uint32_t role = Role();
    if (role == HF_SESSION_SOLO || !Shared()) { Add(c, g_pendN, "yours"); return; }
    if (role == HF_SESSION_HOST) { HostPlace(c, g_pendN, "yours"); return; }
    PortalMsg m = {MAGIC, {c[0], c[1], c[2]}, {g_pendN[0], g_pendN[1]}};
    if (!hf->send || hf->send(self, HF_TO_HOST, &m, sizeof m)) Log("could not send your portal to the host");
    else Log("your portal sent to the host at %.1f %.1f %.1f", (double)c[0], (double)c[1], (double)c[2]);
}
/* where she stands against portal i: inside its trigger */
static int Inside(const Portal* p, const float at[3])
{
    float d[3] = {at[0] - p->c[0], at[1] - p->c[1], at[2] - p->c[2]};
    float along = d[0] * p->n[0] + d[1] * p->n[1], side = -d[0] * p->n[1] + d[1] * p->n[0];
    return fabsf(along) < DEPTH && fabsf(side) < WIDTH / 2 && d[2] > -1.0f && d[2] < HEIGHT;
}
static void JumpFrame(void)
{
    if (g_count < 2 || !g_setPosition || !g_setVelocity) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t d[24];
    float at[3];
    if (!me || !Descriptor(me, d) || Quad(d) != AVATAR || !(Word(d + 20) & 1) || !Alive(me) || !PlayerPose(at, NULL)) return;
    int in = -1;
    for (int i = 0; i < g_count && in < 0; i++) if (Inside(&g_portal[i], at)) in = i;
    if (!g_armed)
    {
        if (in < 0 && g_now >= g_armAt) g_armed = 1;
        return;
    }
    if (in < 0 || !QueryIdle()) return;
    const Portal* to = &g_portal[(in + 1) % g_count];
    float dest[3] = {to->c[0] + to->n[0] * EXIT, to->c[1] + to->n[1] * EXIT, to->c[2]};
    dest[2] = Ground(Word(d + 12), dest[0], dest[1], to->c[2] + 0.5f) + 0.05f;
    static const float zero[3] = {0, 0, 0};
    g_setPosition(NULL, me, dest);
    g_setVelocity(NULL, me, zero);
    g_armed = 0;
    g_armAt = g_now + 0.5;
    if (g_jumps++ < 40) Log("through portal %d to portal %d", in + 1, (in + 1) % g_count + 1);
}
/* ---- the minimap: portal icons over it ----
 * The minimap's item layer (game.dll 0x18B13D0) maps a world x, y to map units as ((x, y) - origin(+0x120) +
 * offset(+0x130)) * scale(+0x148) on the map object UpdateMapScreen (0x18A7C60) takes: zoomed in it is centred on you,
 * zoomed out on the world's origin. The map is north up. The circle's centre and radius are in the map object in
 * pixels (+0x1BC x, +0x1C0 y up from the bottom, +0x1C4 the radius: 1674.4, 260, 223 at 1920 x 1080 and the default HUD,
 * where a map unit was one pixel); a map unit is radius / 223 pixels. Drawn only while the minimap draws, from the game
 * thread's reading. */
#include "portal_minimap_icon.h"
#define UPDATE_MAP 0x18A7C60u
#define MAP_REF_RADIUS 223.0f   /* the circle's radius in pixels where a map unit is one pixel */
#define MAP_RIM 0.96f           /* past this share of the radius an icon stays on the rim, dimmed */
#define MAP_ICON 22.0f
typedef uint64_t (*MapFn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static MapFn s_mapUpdate;
static volatile uintptr_t g_map;
static volatile LONG g_mapCalls;
static uint64_t MapDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f)
{
    /* integer work only before the call: float arguments pass through untouched */
    InterlockedIncrement(&g_mapCalls);
    if (!g_map) g_map = (uintptr_t)a;
    return s_mapUpdate(a, b, c, d, e, f);
}
static SRWLOCK g_mapLock = SRWLOCK_INIT;
static float g_mapPts[PORTALS][2], g_mapCircle[3];
static int g_mapCount, g_mapShown;
/* whether UpdateMapScreen goes on to draw this frame, as its own checks at 0x18A7D6F..0x18A7DA5 decide */
static int MapUp(void)
{
    uintptr_t m = g_map;
    uint8_t up = 0, always = 0;
    uint32_t flags = 0;
    uint64_t sizes = 0;
    if (!m || !ReadAt(m + 0x194, &up, 1) || !ReadAt(m + 0x195, &always, 1) || !ReadAt(m + 0x28E0, &flags, 4) || !ReadAt(m + 0x2988, &sizes, 8)) return 0;
    int widget = (flags & 0x2000000u) && ((sizes >> 33) & 0x7FF);
    int result = up && (always || widget);
    static int last = -1, told;
    int key = up | always << 1 | ((flags & 0x2000000u) != 0) << 2 | (((sizes >> 33) & 0x7FF) != 0) << 3;
    if (key != last && told < 80)
    {
        told++;
        last = key;
        Log("the minimap: %s (+0x194 %u, +0x195 %u, widget flag %u, widget size %u)", result ? "up" : "down", up, always,
            (flags & 0x2000000u) != 0, (unsigned)((sizes >> 33) & 0x7FF));
    }
    return result;
}
static void MinimapFrame(void)
{
    static LONG seen;
    static double upAt;
    LONG calls = g_mapCalls;
    if (calls != seen) { seen = calls; upAt = g_now; }
    float pts[PORTALS][2], f[12], circle[3];
    int n = 0, shown = g_inMission && g_now - upAt < 0.25 && MapUp() && ReadAt(g_map + 0x120, f, sizeof f) && f[10] > 0 && isfinite(f[10]) &&
                       ReadAt(g_map + 0x1BC, circle, sizeof circle) && circle[2] > 10 && circle[2] < 4000 && isfinite(circle[0]) && isfinite(circle[1]);
    for (int i = 0; shown && i < g_count; i++)
    {
        pts[n][0] = (g_portal[i].c[0] - f[0] + f[4]) * f[10];
        pts[n][1] = (g_portal[i].c[1] - f[1] + f[5]) * f[10];
        if (isfinite(pts[n][0]) && isfinite(pts[n][1])) n++;
    }
    AcquireSRWLockExclusive(&g_mapLock);
    memcpy(g_mapPts, pts, sizeof pts[0] * (size_t)n);
    if (shown) memcpy(g_mapCircle, circle, sizeof circle);
    g_mapCount = n;
    g_mapShown = shown;
    ReleaseSRWLockExclusive(&g_mapLock);
}
static int MinimapDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    static HfImage* icon;
    static int tried;
    if (in->closing) return 0;
    float pts[PORTALS][2], circle[3];
    AcquireSRWLockShared(&g_mapLock);
    int n = g_mapShown ? g_mapCount : 0;
    memcpy(pts, g_mapPts, sizeof pts[0] * (size_t)n);
    memcpy(circle, g_mapCircle, sizeof circle);
    ReleaseSRWLockShared(&g_mapLock);
    if (!n || !(d->pixels > 0)) return 1;
    if (!tried) { tried = 1; icon = d->image_create(PORTAL_ICON_SIZE, PORTAL_ICON_SIZE, kPortalIcon); }
    /* pixels to screen units; the circle's y counts up from the bottom */
    float cx = circle[0] / d->pixels, cy = d->height - circle[1] / d->pixels, radius = circle[2] / d->pixels;
    float k = radius / MAP_REF_RADIUS, rim = radius * MAP_RIM;
    for (int i = 0; i < n; i++)
    {
        float x = pts[i][0] * k, y = -pts[i][1] * k, r = sqrtf(x * x + y * y), alpha = 1;
        if (r > rim) { x *= rim / r; y *= rim / r; alpha = 0.55f; }
        x += cx; y += cy;
        float size = MAP_ICON * k;   /* the icon scales with the minimap */
        uint32_t a = (uint32_t)(alpha * 255);
        d->circle(x, y, size * 0.62f, HF_RGBA(10, 14, 20, (uint32_t)(alpha * 200)), HF_RGBA(90, 190, 240, a), 1.5f);
        if (icon)
        {
            HfRect box = {x - size / 2, y - size / 2, x + size / 2, y + size / 2};
            d->image(icon, &box, NULL, HF_RGBA(255, 255, 255, a));
        }
        char num[8];
        snprintf(num, sizeof num, "%d", i + 1);
        d->text(x + size * 0.55f, y + size * 0.45f, num, 13 * k, HF_FACE_TITLE, HF_ALIGN_LEFT, HF_RGBA(255, 255, 255, a));
    }
    return 1;
}
static void MinimapInstall(void)
{
    if (!hf->code_matches(game + UPDATE_MAP, "40 53 55 48 81 EC E8 00 00 00 44 3B 05 1B CD BD 01 41 8B D8"))
    { Log("the minimap's update is not the reviewed code: no portal icons on the minimap"); return; }
    if (hf->hook(self, game + UPDATE_MAP, (void*)MapDetour, (void**)&s_mapUpdate)) { Log("the minimap's update could not be hooked: no portal icons on the minimap"); return; }
    HfScreen screen = {sizeof screen, "Portals on the minimap", 0, 0, NULL, MinimapDraw, NULL, NULL};
    int id = hf->add_screen ? hf->add_screen(self, &screen) : 0;
    if (!id) { Log("the minimap screen was refused: no portal icons on the minimap"); return; }
    hf->screen_show(self, id, 1);
    Log("portal icons on the minimap");
}
/* the Anchor's own row: no voice lines. The row is a copy of the smoke strike's, so it carried its three voice fields
 * (0 none, each): +0xDC the concept said when the code is completed (input matcher 0x66D8C0), +0xE0 the concept said
 * when it is thrown or used (0x66EE10, from the beacon code; the dialogue system picks one of the concept's lines from
 * its table), +0xE8 the line key of the throw and call-in readers (0x6C65F0, 0xA90AE0, 0x6A6FE0). 0.1.12 cleared only
 * +0xE8 and the smoke lines still played (0.1.16's log: queued from the dialogue system about 1 s before activation).
 * 0.1.18 played: the line left is the announcer's; +0xE4 is a third dialogue concept (read at 0x66E924 on to 0x5BDAA0),
 * cleared from 0.1.20. Only the Anchor's own row is written; checked once a second, as a live reload rebuilds it from the base. */
static void QuietRow(void)
{
    static double next;
    if (g_now < next || !g_type || !hf->stratagem_row) return;
    next = g_now + 1.0;
    uintptr_t row = hf->stratagem_row(g_type);
    uint32_t type = 0;
    if (!row || !ReadAt(row, &type, 4) || type != g_type) return;
    /* 0.1.18 played: the line left is the announcer's, not the Helldiver's: the row's words +0xC0..+0x10F, once, before
     * any is cleared, to find its field */
    static int dumped;
    if (!dumped)
    {
        uint32_t w[20];
        if (ReadAt(row + 0xC0, w, sizeof w))
        {
            dumped = 1;
            char line[400];
            int n = snprintf(line, sizeof line, "the Portal Anchor's row +0xC0..:");
            for (int i = 0; i < 20; i++) n += snprintf(line + n, sizeof line - n, " %08x", w[i]);
            Log("%s", line);
        }
    }
    static const uint16_t fields[4] = {0xDC, 0xE0, 0xE4, 0xE8};
    static const char* const names[4] = {"its code completed", "its throw", "a third dialogue concept (0x66E924)", "its throw and call-in key"};
    for (int i = 0; i < 4; i++)
    {
        uint32_t v = 0, zero = 0;
        if (!ReadAt(row + fields[i], &v, 4) || !v) continue;
        if (hf->write(row + fields[i], &zero, 4)) { Log("the Portal Anchor's voice line (+0x%X, %08x) could not be cleared", fields[i], v); continue; }
        Log("the Portal Anchor's voice line for %s cleared (+0x%X was %08x, the smoke strike's)", names[i], fields[i], v);
    }
}
/* 0.1.13 played: the row's key was 0 (the game's table is HellForge's moved copy, the same row) and the line still
 * played, so it comes another way. 0.1.15 played: every Anchor call and the smoke strike said a line, yet none came
 * through the three row readers, and the smoke strike's key showed once (the stratagem has several lines). 0.1.16 logs
 * every voice line around each Anchor call (25 s before to 4 s after; 0.1.17 played: 8 s before showed none, yet a line was heard): PlayVoiceLine 0x139F930 (edx the key, r8d the
 * speaker) and QueueVoiceLine 0x13A0090 (edx, r8d, r9d), each with its caller. */
#define PLAY_VOICE 0x139F930u
#define QUEUE_VOICE 0x13A0090u
typedef uint64_t (*VoiceFn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static VoiceFn s_voice, s_queue;
typedef struct VoiceSeen { uint64_t ms, from; uint32_t key, unit, extra, which; } VoiceSeen;
#define VQ 512
static VoiceSeen g_voiceQ[VQ];
static volatile LONG g_voiceHead;
static volatile uint64_t g_nowMs;   /* set each game frame: the detours call nothing, so xmm3 stays the caller's */
static void VoicePush(uint32_t which, uint64_t b, uint64_t c, uint64_t d, uint64_t from)
{
    LONG n = InterlockedIncrement(&g_voiceHead) - 1;
    VoiceSeen* v = &g_voiceQ[n % VQ];
    v->ms = g_nowMs; v->key = (uint32_t)b; v->unit = (uint32_t)c; v->extra = (uint32_t)d; v->which = which; v->from = from;
}
static uint64_t VoiceDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h, uint64_t i, uint64_t j)
{
    /* integer work only before the call: xmm3 (the delay) passes through untouched */
    VoicePush(1, b, c, 0, (uint64_t)__builtin_return_address(0));
    return s_voice(a, b, c, d, e, f, g, h, i, j);
}
static uint64_t QueueDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h, uint64_t i, uint64_t j)
{
    VoicePush(2, b, c, d, (uint64_t)__builtin_return_address(0));
    return s_queue(a, b, c, d, e, f, g, h, i, j);
}
static uint64_t g_anchorMs[8];
static int g_anchorCalls;
static void VoiceLog(void)
{
    static LONG done;
    static int dumped;
    uint64_t now = g_nowMs;
    /* dump a call's window once it has closed (4 s after it) */
    while (dumped < g_anchorCalls && dumped < 8 && now >= g_anchorMs[dumped] + 4000)
    {
        uint64_t t = g_anchorMs[dumped];
        Log("---- voice lines around Portal Anchor call %d ----", dumped + 1);
        LONG head = g_voiceHead;
        for (LONG n = head > VQ ? head - VQ : 0; n < head; n++)
        {
            VoiceSeen v = g_voiceQ[n % VQ];
            if (v.ms + 25000 < t || v.ms > t + 4000) continue;
            Log("%+6.2f s %s %08x unit %08x %08x from game.dll+0x%llx", ((double)v.ms - (double)t) / 1000.0, v.which == 1 ? "play " : "queue",
                v.key, v.unit, v.extra, (unsigned long long)(v.from - game));
        }
        dumped++;
    }
    (void)done;
}
static void VoiceHook(void)
{
    if (!hf->code_matches(game + PLAY_VOICE, "48 89 5C 24 18 48 89 6C 24 20 57 48 83 EC 70 44 3B 05")) Log("PlayVoiceLine is not the reviewed code");
    else if (hf->hook(self, game + PLAY_VOICE, (void*)VoiceDetour, (void**)&s_voice)) Log("PlayVoiceLine could not be hooked");
    if (!hf->code_matches(game + QUEUE_VOICE, "40 55 53 56 57 41 54 41 55 41 57 48 8D 6C 24 A0 48 81 EC 60 01 00 00")) Log("QueueVoiceLine is not the reviewed code");
    else if (hf->hook(self, game + QUEUE_VOICE, (void*)QueueDetour, (void**)&s_queue)) Log("QueueVoiceLine could not be hooked");
    Log("logging voice lines around each Portal Anchor call");
}
static void HudCopy(void)
{
    int n = g_count;
    for (int i = 0; i < n; i++)
    {
        float* o = g_hudList + 6 * i;
        memcpy(o, g_portal[i].c, 12);
        memcpy(o + 3, g_portal[i].n, 8);
        o[5] = (float)i;
    }
    g_hudCount = n;
}
static void OnStratagem(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStratagemEvent* e = (const HfStratagemEvent*)info;
    if (!g_ready || !g_type || e->type != g_type) return;
    float me[3], aim[3], n[2];
    int have = PlayerPose(me, aim);
    float dx = have ? me[0] - e->position[0] : 0, dy = have ? me[1] - e->position[1] : 0, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.5f && have) { dx = -aim[0]; dy = -aim[1]; len = sqrtf(dx * dx + dy * dy); }
    if (!(len > 0.01f)) { dx = 1; dy = 0; len = 1; }
    n[0] = dx / len;
    n[1] = dy / len;
    Log("the Portal Anchor was called (its beacon at %.1f %.1f)", (double)e->position[0], (double)e->position[1]);
    if (g_anchorCalls < 8) g_anchorMs[g_anchorCalls++] = g_nowMs;
    memcpy(g_pendAt, e->position, 12);
    memcpy(g_pendN, n, 8);
    g_pendT0 = g_now;
    g_pending = 1;
}
static void OnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)info;
    PortalMsg m;
    if (!g_ready || e->bytes != sizeof m) return;
    memcpy(&m, e->data, sizeof m);
    if (m.magic != MAGIC || !isfinite(m.c[0]) || !isfinite(m.c[1]) || !isfinite(m.c[2])) return;
    if (Role() == HF_SESSION_HOST && Shared()) HostPlace(m.c, m.n, "a joined player's");
}
static void OnShare(HfMod* mod, const HfEventInfo* info, void* user) { g_dirty = 1; }
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user) { DropFoe(((const HfKillEvent*)info)->victim); }
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt;
    if (!game) return;
    g_nowMs = (uint64_t)(g_now * 1000.0);
    QuietRow();
    VoiceLog();
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    if (!g_inMission)
    {
        if (was)
        {
            if (g_count) Log("the mission ended: %d portals close (%u trips through them)", g_count, g_jumps);
            if (Role() == HF_SESSION_HOST && Shared()) TableClear();
            g_epoch = 0;
            memset(g_foe, 0, sizeof g_foe);
            g_count = 0;
            g_pending = 0;
            g_jumps = 0;
            g_armed = 1;
            g_hudCount = 0;
            g_mineReady = 0;       /* the next mission's world is a new one */
            g_mines = 0;
        }
        MinimapFrame();
        return;
    }
    if (!was && Role() == HF_SESSION_HOST && Shared()) TableStart();
    PlaceFrame();
    if (Role() != HF_SESSION_SOLO && Shared() && (g_dirty || g_now >= g_rebuildAt)) { g_dirty = 0; g_rebuildAt = g_now + 1.0; Rebuild(); }
    MinesFrame();
    JumpFrame();
    HudCopy();
    MinimapFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD ": no portals"); g_ready = 0; return; }
    game = g;
    exe = x;
    KbWorldInstall();
    g_destroyOk = hf->code_matches(game + 0x9DDA5F, "48 8b 05 a2 88 94 02 8b 16 48 8b 0d 31 e5 a8 02 4c 8b 40 08 41 ff 50 60");
    if (!g_destroyOk) Log("the game's unit removal is not the reviewed code: a portal's mine stays when the portal closes");
    g_ready = 1;
    MinimapInstall();
    VoiceHook();
    Log("ready%s", g_setPosition ? "" : " (but the warp setters are off: portals stand, nobody goes through)");
}

/* for the Portals HUD: the portals (6 floats each: x, y, z at the frame's foot, its facing x, y, its number from 0) */
HF_MOD_EXPORT int portals_list(unsigned version, float* out, int max)
{
    if (version != 1 || !out || max <= 0 || !g_inMission) return 0;
    int n = g_hudCount;
    if (n > max) n = max;
    memcpy(out, g_hudList, sizeof(float) * 6 * (size_t)n);
    return n;
}
KB_VIEW_EXPORTS(portals)

/* ---- the call-in: Fire Mission's spotting round (the Orbital Smoke Strike's barrage, one shell, no blast, no damage) */
#define SMOKE_BARRAGE 0xDA76A06325E692C9ull  /* the Orbital Smoke Strike's payload (BombardmentComponentData) */
#define SMOKE_SHELL 247u                     /* its shell */
#define SMOKE_DAMAGE 261u                    /* the shell's damage */
static uint32_t g_spotShell, g_spotDamage;
static HfSet g_spotSet[12];
static HfEntityDef g_spotDef = {
    .size = sizeof(HfEntityDef),
    .name = "yui/portals/spotting_round",
    .base = SMOKE_BARRAGE,
    .set = g_spotSet,
    .own_all = 1,
};
static void SpotRowsReady(HfMod* mod, HfEvent event, void* user)
{
    HfProjectileSettings* row = g_spotShell ? (HfProjectileSettings*)hf->projectile_row(g_spotShell) : NULL;
    HfDamageInfo* dmg = g_spotDamage ? (HfDamageInfo*)hf->damage_row(g_spotDamage) : NULL;
    if (!row || !dmg) { Log("the spotting round's rows are not there (the smoke strike's shell may still fall)"); return; }
    row->impact_explosion = 0;
    row->expiry_explosion = 0;
    row->spawn_effect = 0;
    row->flight_effect = 0;
    row->lifetime = 0.01f;
    row->lifetime_variance = 0;
    dmg->standard_damage = dmg->durable_damage = 0;
    Log("the call-in's round is ready: shell type %u, unseen (no effects, gone in 0.01 s), no blast, no damage", g_spotShell);
}
static uint64_t g_payload[1];
static const uint64_t* SpottingPayload(const HfApi* api, HfMod* mod)
{
    HfDamage d = {sizeof d};
    d.base = SMOKE_DAMAGE;
    d.name = "yui/portals/spotting_round_damage";
    g_spotDamage = api->add_damage(mod, &d);
    HfProjectile p = {sizeof p};
    p.base = SMOKE_SHELL;
    p.name = "yui/portals/spotting_round_shell";
    p.damage = g_spotDamage;
    g_spotShell = g_spotDamage ? api->add_projectile(mod, &p) : 0;
    if (!g_spotShell) { Log("the spotting round's shell could not be added: the call-in keeps the smoke"); return NULL; }
    int n = 0;
    g_spotSet[n++] = (HfSet){HF_FIELD(Bombardment, salvos), HF_U32(1)};
    g_spotSet[n++] = (HfSet){HF_FIELD(Bombardment, shells_per_salvo), HF_U32(1)};
    g_spotSet[n++] = (HfSet){HF_FIELD_AT(Bombardment, shells, 0), HF_U32(g_spotShell)};
    for (int i = 1; i < 8; i++) g_spotSet[n++] = (HfSet){HF_FIELD_AT(Bombardment, shells, i), HF_U32(0)};
    g_spotSet[n] = (HfSet){0};
    HfRef spotter = api->register_entity(mod, &g_spotDef);
    if (!spotter) { Log("the barrage copy was refused: the call-in keeps the smoke"); return NULL; }
    api->on(mod, HF_EVENT_PROJECTILES_READY, SpotRowsReady, NULL);
    g_payload[0] = spotter;
    return g_payload;
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Portals " VERSION);
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_ORBITAL_SMOKE_STRIKE;  /* a pickable base (the flare is not) */
    st.name = "yui/portals/portal_anchor";
    st.title = "Portal Anchor";
    st.description = "Sets a portal where it lands, anchored on a mine (a dud), facing you. Walk into a portal to come out of the next one placed after it; the last leads back to the first.";
    st.code = "LDRU";
    st.icon = "yui/portals/icons/portal_anchor";   /* hellforge-data.json builds it from images/portal_anchor.png */
    st.cooldown = 120;
    st.uses = -1;
    st.category = HF_CATEGORY_SUPPLY;
    const uint64_t* payload = SpottingPayload(api, mod);
    if (payload) { st.payload = payload; st.payload_count = 1; }
    g_type = api->add_stratagem(mod, &st);
    Log(g_type ? "the Portal Anchor is stratagem %u (Left Down Right Up)" : "the Portal Anchor was not added", g_type);
    if (!g_type) return 1;
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_STRATAGEM, OnStratagem, NULL, 0) && api->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) && api->subscribe(mod, HF_ON_SHARE, OnShare, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
