/* Her marks and the players' pings on a made-up game (runs anywhere): the shipped marks.h, pings.h and parts.h over a
 * world of a few entities and a ring of markers that behaves as the game's does (its add and its frame).
 *   gcc -std=gnu11 -O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -o marks_test marks_test.c -lm && ./marks_test */
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- what the mod has around these files ---- */
#define AVATAR UINT64_C(0x4D1C334D294DFA97)
#define FOES 1024
typedef uint64_t HfRef;
typedef struct HfApi { uint32_t size; uintptr_t (*component_record)(const char*, uint64_t, uint32_t*); } HfApi;
static double g_now;
static double g_wall;
static unsigned long long GetTickCount64(void) { return (unsigned long long)(g_wall * 1000); }
static atomic_uint g_avatar;
static uint32_t g_foe[FOES];
static uint64_t g_foeRes[FOES];
static uintptr_t game;
static void* self;
static unsigned g_marksMade;
static int64_t Crosshair(const float c[3], const float f[3]);
static float s_markRange = 600, s_markCone = 20, s_markSeconds = 6, s_markLast = 0, s_markAim = 2.5f, s_markRewatch = 30;
static int s_markArmour = 3, s_markHealth = 750, s_markMax = 5, s_markAuto = 1, s_pingMark = 1, s_pingFriends = 1, s_pingAgain = 1, g_pingsOk = 1, g_verbose;
static void Log(const char* f, ...) { if (!g_verbose) return; va_list a; va_start(a, f); printf("    "); vprintf(f, a); printf("\n"); va_end(a); }
static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }

/* ---- the world ---- */
enum { TROOPER = 0x1000001, DEVASTATOR, SHIELD, TANK, TURRET, GUN, STRIDER, BUG, FRIENDLY, ODD, CRATE };
static struct Ent { uint32_t e; uint64_t res; float p[3]; int hp, alive; } W[64];
static int nW;
static struct Ent* Of(uint32_t e) { for (int i = 0; i < nW; i++) if (W[i].e == e) return &W[i]; return NULL; }
static int Kind(uint64_t r) { return r >= TROOPER && r <= BUG; }
static uint64_t g_mount[5 * 3];   /* a Mount record: five slots of 24 bytes, the entity first */
static uintptr_t Rec(const char* n, uint64_t r, uint32_t* st)
{
    *st = 120;
    if (!strcmp(n, "SeatCollectionComponentData")) return r == STRIDER ? 1 : 0;
    if (strcmp(n, "MountComponentData") || (r != TANK && r != TURRET && r != DEVASTATOR)) return 0;
    memset(g_mount, 0, sizeof g_mount);
    g_mount[3] = r == TANK ? TURRET : r == TURRET ? GUN : SHIELD;
    return (uintptr_t)g_mount;
}
static const HfApi kApi = {sizeof(HfApi), Rec}, *hf = &kApi;
static int Descriptor(uint32_t e, uint8_t d[24]) { struct Ent* x = Of(e); if (!x || !x->alive) return 0; memset(d, 0, 24); memcpy(d, &x->res, 8); memcpy(d + 8, &e, 4); memcpy(d + 12, &e, 4); return 1; }
static int HealthOf(uint32_t e, int32_t* hp, uint32_t* life) { struct Ent* x = Of(e); if (!x || !x->alive || x->hp == -99) return 0; *hp = x->hp; *life = 0; return 1; }
static int ArmourOf(uint64_t r) { return r == TANK || r == TURRET ? 4 : 0; }
static int TargetPos(uint32_t e, uint64_t res, float out[3]) { struct Ent* x = Of(e); if (!x || !x->alive || x->res != res) return 0; memcpy(out, x->p, 12); out[2] += 1; return 1; }
static int FriendRes(uint64_t r) { return r == FRIENDLY; }
static int WielderOf(uint32_t e, uint32_t* by) { return 0; }
static void AddFoe(uint32_t e, uint64_t r) { int f = -1; for (int i = 0; i < FOES; i++) { if (g_foe[i] == e) return; if (!g_foe[i] && f < 0) f = i; } g_foe[f] = e; g_foeRes[f] = r; }
static int IsFoe(uint32_t e) { for (int k = 0; k < FOES; k++) if (e && g_foe[k] == e) return 1; return 0; }
static int HoldableAs(uint32_t e, uint64_t r, int hull) { return Kind(r); }
static int g_fp;
static float g_cam[3], g_fwd[3] = {0, 1, 0};
static int View(float c[3], float f[3], int* fp) { memcpy(c, g_cam, 12); memcpy(f, g_fwd, 12); *fp = g_fp; return 1; }
static float Off(const float c[3], const float f[3], const float p[3], float* d) { float v[3] = {p[0] - c[0], p[1] - c[1], p[2] - c[2]}; *d = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); return acosf((v[0] * f[0] + v[1] * f[1] + v[2] * f[2]) / *d) * 57.29578f; }
static int InSight(const float c[3], const float f[3], const float q[3], uint32_t e) { return 1; }

/* ---- the game's memory: only the marker ring and the squad's map ---- */
static uint8_t R[16 + 128 * 0x58];
static uint32_t g_noneWord = 0xFFFFFFFE;
static int g_unreadable, g_mySlot = 1;
static uintptr_t Pointer(uintptr_t a) { return a == game + 0x347CE30 ? 0x20000000 : a == game + 0x3326468 ? 0x30000000 : 0; }
static int ReadAt(uintptr_t a, void* o, size_t n)
{
    if (a == (uintptr_t)g_mount) { memcpy(o, g_mount, n); return 1; }
    if (g_unreadable) return 0;
    if (a >= 0x20000000 && a + n <= 0x20000000 + sizeof R) { memcpy(o, R + (a - 0x20000000), n); return 1; }
    if (a == game + 0x348478C) { memcpy(o, &g_noneWord, 4); return 1; }
    if (a == 0x300003B4 + 0x20 * 2) { memcpy(o, &g_mySlot, 4); return 1; }
    return 0;
}
static int Lookup(uintptr_t at, uint32_t k, uint32_t lim, uint32_t* i) { *i = 2; return at == 0x300000D0 && k == atomic_load(&g_avatar); }

/* (the test world has no unit registry: nothing hangs on anything by link, so the kind-and-distance path is what runs) */
static uintptr_t exe;
static uint32_t UnitOf(uint32_t e) { return e; }
#include "../src/parts.h"
#include "../src/marks.h"
/* the crosshair: the first living thing within 1 degree */
static int64_t Crosshair(const float c[3], const float f[3]) { float d; for (int i = 0; i < nW; i++) if (W[i].alive && W[i].hp > 0 && W[i].res != AVATAR && Off(c, f, W[i].p, &d) < 1) return W[i].e; return 0; }

/* ---- the ring as the game drives it ---- */
#define ME 10u
#define PAL 11u
#define PAL2 12u
static uint8_t* E_(uint32_t i) { return R + 16 + (i & 127) * 0x58; }
#define F32(p, o) (*(float*)((p) + (o)))
#define U32(p, o) (*(uint32_t*)((p) + (o)))
static void GamePing(uint32_t who, int slot, uint32_t enemy, uint32_t type, int answer)
{
    uint32_t *head = &U32(R, 8), *tail = &U32(R, 12), n = 0, oldest = 999, cap = type <= 4 ? 6 : 20;
    for (uint32_t i = *head; i != *tail; i = (i + 1) & 127)
    {
        uint8_t* e = E_(i);
        if (U32(e, 0x20) != enemy) continue;
        if (U32(e, 0x18) == who) { F32(e, 0x14) = F32(e, 0x10) <= F32(e, 0x14) ? 0 : F32(e, 0x10); return; }
        U32(e, 0x1C) = (U32(e, 0x1C) | (answer ? 1u : 16u) << slot) & ~((answer ? 16u : 1u) << slot);
        return;
    }
    for (uint32_t i = *head; i != *tail; i = (i + 1) & 127)
    {
        uint8_t* e = E_(i);
        if (F32(e, 0x14) < F32(e, 0x10) && U32(e, 0x18) == who && (U32(e, 0) <= 4) == (type <= 4)) { n++; if (oldest == 999) oldest = i; }
    }
    if (n >= cap) F32(E_(oldest), 0x14) = F32(E_(oldest), 0x10);
    uint8_t* e = E_(*tail);
    *tail = (*tail + 1) & 127;
    memset(e, 0, 0x58);
    U32(e, 0) = type; F32(e, 0x10) = type <= 4 ? 8 : 9999; U32(e, 0x18) = who; U32(e, 0x1C) = 0x4300; U32(e, 0x20) = enemy;
}
static void Frame(double dt)
{
    g_wall += dt;
    if (dt < 1) g_now += dt;   /* as the mod's Tick */
    for (uint32_t i = U32(R, 8); i != U32(R, 12); i = (i + 1) & 127)
    {
        uint8_t* e = E_(i);
        struct Ent* x = Of(U32(e, 0x20));
        if (x && (!x->alive || x->hp <= 0) && F32(e, 0x14) < F32(e, 0x10)) F32(e, 0x14) = F32(e, 0x10);
        F32(e, 0x14) += (float)dt;
    }
    while (U32(R, 8) != U32(R, 12) && F32(E_(U32(R, 8)), 0x14) > F32(E_(U32(R, 8)), 0x10) + 0.4f) U32(R, 8) = (U32(R, 8) + 1) & 127;
    PingFrame();
    MarkFrame();
}
static void Run(double s) { for (double t = 0; t < s; t += 1.0 / 60) Frame(1.0 / 60); }

static int g_bad, g_n;
#define CHECK(c, ...) do { g_n++; if (!(c)) { g_bad++; printf("FAILED line %d: %s  (%u marks)\n", __LINE__, #c, MarkedCount()); } } while (0)
static void World(const char* name)
{
    printf("%s\n", name);
    memset(W, 0, sizeof W); nW = 0; memset(R, 0, sizeof R); memset(g_foe, 0, sizeof g_foe); memset(g_marks, 0, sizeof g_marks); memset(g_block, 0, sizeof g_block);
    PingsForget();
    g_now += 100; g_fp = 0; g_unreadable = 0; g_pingsOk = 1;
    s_pingMark = s_pingFriends = s_pingAgain = 1; s_markAuto = 0; s_markMax = 5;
    atomic_store(&g_avatar, ME);
    for (uint32_t a = ME; a <= PAL2; a++) W[nW++] = (struct Ent){a, AVATAR, {0, 0, 0}, 125, 1};
}
static void Put(uint32_t e, uint64_t res, float x, float y, int hp, int foe) { W[nW++] = (struct Ent){e, res, {x, y, 0}, hp, 1}; if (foe) AddFoe(e, res); }

int main(int argc, char** argv)
{
    g_verbose = argc > 1;
    self = &g_bad;
    game = 0x40000000;

    World("a ping marks at once; the mark outlives its marker; a new ping after that keeps it");
    Put(100, TROOPER, 0, 50, 125, 1);
    Run(0.2); CHECK(!Marked(100));
    GamePing(ME, 1, 100, 1, 0); Frame(1.0 / 60); CHECK(Marked(100));
    Run(20); CHECK(Marked(100)); CHECK(MarkedCount() == 1);
    GamePing(ME, 1, 100, 1, 0); Run(0.1); CHECK(Marked(100)); CHECK(MarkedCount() == 1);
    GamePing(ME, 1, 100, 1, 0); Run(0.1); CHECK(!Marked(100));

    World("pinging it again takes the mark away, and sight does not bring it back; a third ping does");
    Put(100, DEVASTATOR, 0, 50, 750, 1); s_markAuto = 1; g_fp = 1;
    GamePing(ME, 1, 100, 1, 0); Run(1); CHECK(Marked(100));
    GamePing(ME, 1, 100, 1, 0); Run(10); CHECK(!Marked(100));
    GamePing(ME, 1, 100, 1, 0); Run(0.1); CHECK(Marked(100));

    World("a slow frame at the marker's end, and one in the middle");
    Put(100, TROOPER, 0, 50, 125, 1);
    GamePing(ME, 1, 100, 1, 0); Run(5); Frame(0.9); CHECK(Marked(100)); Run(1.4); Frame(2.5); CHECK(Marked(100)); Run(3); CHECK(Marked(100));

    World("seven pings: the first marker is pushed out, its mark is not taken for removed (mark_max 8), and 5 at most");
    for (int i = 0; i < 7; i++) Put(100 + 10 * i, BUG, 10.f * i, 50, 100, 1);
    s_markMax = 8;
    for (int i = 0; i < 7; i++) { GamePing(ME, 1, 100 + 10 * i, 1, 0); Run(0.3); }
    CHECK(MarkedCount() == 7); CHECK(Marked(100));
    World("  mark_max 5: the oldest ping gives way");
    for (int i = 0; i < 7; i++) Put(100 + 10 * i, BUG, 10.f * i, 50, 100, 1);
    for (int i = 0; i < 7; i++) { GamePing(ME, 1, 100 + 10 * i, 1, 0); Run(0.3); }
    CHECK(MarkedCount() == 5); CHECK(!Marked(100)); CHECK(!Marked(110)); CHECK(Marked(160));

    World("an enemy that dies takes its mark along; its marker's end removes nothing else");
    Put(100, TROOPER, 0, 50, 125, 1); Put(110, TROOPER, 20, 50, 125, 1);
    GamePing(ME, 1, 100, 1, 0); GamePing(ME, 1, 110, 1, 0); Run(1); Of(100)->hp = 0; Run(1); CHECK(Marked(110));

    World("a squadmate's ping marks; taking it back clears it; it never clears the player's own");
    Put(100, TROOPER, 0, 50, 125, 1);
    GamePing(PAL, 0, 100, 1, 0); Run(0.5); CHECK(Marked(100));
    GamePing(PAL, 0, 100, 1, 0); Run(0.5); CHECK(!Marked(100));
    Run(10); GamePing(PAL, 0, 100, 1, 0); Run(0.5); CHECK(Marked(100));
    GamePing(ME, 1, 100, 1, 1); Run(0.5); CHECK(StandingOf(100) && (StandingOf(100)->by & BY_HER));   /* the player answers it: a flag, no marker */
    GamePing(PAL, 0, 100, 1, 0); Run(0.5); CHECK(Marked(100));
    World("  a squadmate's ping runs out: the mark stays; ping_friends 0: nothing");
    Put(100, TROOPER, 0, 50, 125, 1); GamePing(PAL, 0, 100, 1, 0); Run(12); CHECK(Marked(100));
    World("  ping_friends 0"); Put(100, TROOPER, 0, 50, 125, 1); s_pingFriends = 0; GamePing(PAL, 0, 100, 1, 0); Run(1); CHECK(!Marked(100));
    World("  the player answers a squadmate's ping twice, the other way: unmarked");
    Put(100, TROOPER, 0, 50, 125, 1); GamePing(PAL, 0, 100, 1, 0); Run(0.5); GamePing(ME, 1, 100, 1, 1); Run(0.5); CHECK(Marked(100)); GamePing(ME, 1, 100, 1, 0); Run(0.5); CHECK(!Marked(100));
    World("  another squadmate's answer is not the player's");
    Put(100, TROOPER, 0, 50, 125, 1); GamePing(PAL, 0, 100, 1, 0); Run(0.5); GamePing(PAL2, 2, 100, 1, 1); Run(0.5); CHECK(StandingOf(100)->by == BY_FRIEND);

    World("a tank, its turret 6 m off and the turret's gun: one mark, whichever is pinged; a hit on any counts");
    Put(100, TANK, 0, 50, 4000, 1); Put(140, TURRET, 6, 50, 2100, 1); Put(180, GUN, 9, 50, 300, 1);
    GamePing(ME, 1, 180, 2, 0); Run(1); CHECK(MarkedCount() == 1); CHECK(StandingOf(100) != NULL); CHECK(Marked(140)); CHECK(Marked(180));
    s_markAuto = 1; Run(15); CHECK(MarkedCount() == 1);
    GamePing(ME, 1, 100, 2, 0); Run(0.5); CHECK(MarkedCount() == 1);
    World("  by watching alone"); Put(100, TANK, 0, 50, 4000, 1); Put(140, TURRET, 6, 50, 2100, 1); s_markAuto = 1;
    Run(5.5); CHECK(MarkedCount() == 0); Run(1); CHECK(MarkedCount() == 1); CHECK(Marked(140));
    World("  the hull is known only later"); Put(100, TANK, 0, 50, 4000, 0); Put(140, TURRET, 6, 50, 2100, 1); s_markAuto = 1; Run(8); CHECK(MarkedCount() == 1);
    AddFoe(100, TANK); Run(10); CHECK(MarkedCount() == 1); CHECK(StandingOf(100) != NULL);

    World("a strider and its pilot: one mark; the pilot off and away: its own again");
    Put(100, STRIDER, 0, 50, 500, 1); Put(101, TROOPER, 0.5f, 50, 125, 1);
    GamePing(ME, 1, 100, 1, 0); Run(0.3); GamePing(ME, 1, 101, 1, 0); Run(1); CHECK(MarkedCount() == 1); CHECK(Marked(101));
    World("  marked apart, then together"); Put(100, STRIDER, 0, 50, 500, 1); Put(101, TROOPER, 20, 50, 125, 1);
    GamePing(ME, 1, 100, 1, 0); GamePing(ME, 1, 101, 1, 0); Run(0.5); CHECK(MarkedCount() == 2); Of(101)->p[0] = 0.5f; Run(1); CHECK(MarkedCount() == 1); CHECK(Marked(101));

    World("two enemies side by side, spawned together, are two");
    Put(100, TROOPER, 0, 50, 125, 1); Put(101, DEVASTATOR, 1, 50, 750, 1);
    GamePing(ME, 1, 100, 1, 0); Run(0.5); CHECK(!Marked(101)); GamePing(ME, 1, 101, 1, 0); Run(1); CHECK(MarkedCount() == 2);

    World("an enemy the kit did not know becomes one of her foes; a friend, a Helldiver and a dead thing do not");
    Put(100, ODD, 0, 50, 800, 0); Put(110, FRIENDLY, 5, 50, 500, 0); Put(120, TROOPER, 9, 50, 0, 0); Put(130, CRATE, 9, 50, -99, 0);
    CHECK(!IsFoe(100)); GamePing(ME, 1, 100, 1, 0); GamePing(ME, 1, 110, 1, 0); GamePing(ME, 1, 120, 1, 0); GamePing(ME, 1, 130, 1, 0); GamePing(ME, 1, PAL, 1, 0); Run(1);
    CHECK(IsFoe(100)); CHECK(Marked(100)); CHECK(MarkedCount() == 1); CHECK(!IsFoe(110));

    World("watching never takes a pinged one's place; what is no enemy ping is ignored");
    for (int i = 0; i < 5; i++) { Put(100 + 10 * i, BUG, 30.f * i - 60, 50, 100, 1); GamePing(ME, 1, 100 + 10 * i, 5 + i % 4, 0); }
    Put(200, TANK, 0, 60, 4000, 1); s_markAuto = 1; Run(9); CHECK(MarkedCount() == 5); CHECK(!Marked(200));
    World("  a waypoint and a point on the ground"); Put(100, TROOPER, 0, 50, 125, 1); GamePing(ME, 1, 100, 21, 0); GamePing(ME, 1, g_noneWord, 1, 0); Run(1); CHECK(MarkedCount() == 0);

    World("a mark that gave way is not watched back for mark_rewatch s");
    Put(100, TANK, 0, 50, 4000, 1); s_markMax = 1; s_markAuto = 1; Run(7); CHECK(Marked(100)); Put(200, BUG, 200, 0, 100, 1);
    GamePing(ME, 1, 200, 1, 0); Run(20); CHECK(!Marked(100)); CHECK(Marked(200));

    World("the ring cannot be read, or pings are off: marks as before");
    Put(100, TANK, 0, 50, 4000, 1); g_unreadable = 1; s_markAuto = 1; GamePing(ME, 1, 100, 2, 0); Run(1); CHECK(!Marked(100)); Run(6); CHECK(Marked(100));
    World("  ping_mark 0"); Put(100, TANK, 0, 50, 4000, 1); s_pingMark = 0; GamePing(ME, 1, 100, 2, 0); Run(1); CHECK(!Marked(100));

    World("ping_again 2: any second ping; 0: never");
    Put(100, TROOPER, 0, 50, 125, 1); s_pingAgain = 2; GamePing(ME, 1, 100, 1, 0); Run(12); CHECK(Marked(100)); GamePing(ME, 1, 100, 1, 0); Run(1); CHECK(!Marked(100));
    World("  0"); Put(100, TROOPER, 0, 50, 125, 1); s_pingAgain = 0; GamePing(ME, 1, 100, 1, 0); Run(1); GamePing(ME, 1, 100, 1, 0); Run(1); CHECK(Marked(100));

    World("400 pings, the ring going round");
    for (int i = 0; i < 20; i++) Put(100 + 10 * i, BUG, 10.f * i, 50, 100, 1);
    s_markMax = 32;
    for (int i = 0; i < 400; i++) { GamePing(i & 1 ? ME : PAL, i & 1, 100 + 10 * (i % 20), 1, 0); Run(0.2); CHECK(MarkedCount() <= 20); }

    printf("%d checks, %d failed\n", g_n, g_bad);
    return g_bad != 0;
}
