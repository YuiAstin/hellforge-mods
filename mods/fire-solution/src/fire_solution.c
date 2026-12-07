/* Fire Solution (yui.fire-solution): work out your own firing solution. Host or solo, build 25480438 only.
 *
 * When a stratagem's beacon activates, the game's ActivateStratagemBeacon (game.dll+0x6ABDB0) is held back and a fire
 * sheet opens: the planet's gravity, the release altitude and the wind for this mission. Shells fall for
 * t = sqrt(2 H / g) seconds and the wind carries them wind x t metres. You type where to aim, as metres east and north of
 * your beacon, and the strike lands exactly there plus the drift: aim against the wind by the drift and it hits the
 * beacon; get the maths wrong and it lands where your numbers put it. Enter fires; Esc or the timer fires uncorrected.
 *
 * How a strike is sent (docs/research/fire-solution.md, Fire Solution Probe 0.1.1-0.1.6): orbitals and eagles take their
 * target from ActivateStratagemBeacon's position argument; pods (resupply, sentries, weapons) follow the thrown ball
 * (entity 16f397ca5f51f271), so its scene-graph position is held at the landing point for 1.5 s as well.
 *
 * Holding the call back: the call is made later from the game thread with the same arguments and the new position.
 * It is only held when none of its pointer arguments lie on the calling thread's stack (they would be gone by then)
 * and once a return value has been seen this session (the held call returns that one, which is the same every call:
 * Fire Solution Probe logs); otherwise it goes through at once, with the drift and no correction.
 *
 * Mission stratagems (extraction, reinforcements, SOS, Hellbombs, flags, drills, uploads, SEAF, cargo) are left alone.
 * Credit: the entity, unit and scene-graph lookups are HD2Runtime's research (SkyeShade). */
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define BUILD "25480438"
#define VERSION "0.1.1"
static const HfApi* hf;
static HfMod* self;
static uintptr_t game, exe;
static int g_ready;
static double g_now;
static unsigned g_lines;
#define LOG_CAP 2000
#define Log(...) do { if (g_lines++ < LOG_CAP) hf->log(self, __VA_ARGS__); else if (g_lines == LOG_CAP + 1) hf->log(self, "log cap reached: quiet from here"); } while (0)

static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x7FFFFFFF0000) && n <= UINT64_C(0x7FFFFFFF0000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && AddressOk(v, 1) ? v : 0; }
static int Lookup(uintptr_t at, uint32_t key, uint32_t limit, uint32_t* index)
{
    uint8_t h[20], row[8];
    if (!ReadAt(at, h, sizeof h)) return 0;
    uintptr_t entries = (uintptr_t)Quad(h);
    uint32_t n = Word(h + 8), empty = Word(h + 12), mult = Word(h + 16);
    if (!AddressOk(entries, 8) || !n || n > limit || (n & (n - 1)) || key == empty) return 0;
    for (unsigned i = 0; i < n && i < 128; i++)
    {
        if (!ReadAt(entries + 8u * ((key * mult + i) & (n - 1)), row, 8)) return 0;
        if (Word(row) == key) { *index = Word(row + 4); return *index != UINT32_MAX; }
        if (Word(row) == empty) return 0;
    }
    return 0;
}
/* An entity's 24-byte record: at the game's own offsets, or through the game's lookup where HellForge moved them */
static uint8_t* (*g_recordFn)(uint32_t entity);
static unsigned g_recordAsks;
static int g_recordSeen;
static int EntityRecord(uint32_t entity, uint8_t out[24])
{
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    if (!g_recordFn)
    {
        uintptr_t root = Pointer(game + 0x346BF98);
        uint32_t index;
        if (root && Lookup(root + 0xF1AEB0, entity, 1048576, &index) && index < 262144 &&
            ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity) { g_recordSeen = 1; return 1; }
        if (g_recordSeen) return 0;
        if (g_recordAsks < 6 && hf->size >= offsetof(HfApi, function) + sizeof hf->function)
        {
            g_recordAsks++;
            g_recordFn = (uint8_t* (*)(uint32_t))hf->function(self, "EntityDescriptor");
        }
        if (!g_recordFn) return 0;
    }
    uint8_t* d = g_recordFn(entity);
    return d && ReadAt((uintptr_t)d, out, 24) && Word(out + 8) == entity;
}
static uintptr_t NodeOf(uint32_t entity)
{
    uint8_t d[24];
    uint32_t unit = EntityRecord(entity, d) ? Word(d + 12) : 0;
    uintptr_t registry = Pointer(exe + 0x1A100F0), objects, object, nodes;
    uint32_t count, id, slot = unit & 0x3FFFFF;
    if (!unit || !registry || !ReadAt(registry + 0x98, &count, 4) || slot >= count || !(objects = Pointer(registry + 0x88)) ||
        !(object = Pointer(objects + 8u * slot)) || !ReadAt(object + 8, &id, 4) || id != unit || !ReadAt(object + 0x70, &count, 4) || !count ||
        count > 4096 || !(nodes = Pointer(object + 0x88)))
        return 0;
    return nodes;
}
static int Position(uint32_t entity, float out[3])
{
    uintptr_t nodes = NodeOf(entity);
    if (!nodes || !ReadAt(nodes + 48, out, 12)) return 0;
    for (int i = 0; i < 3; i++) if (!isfinite(out[i]) || fabsf(out[i]) > 100000) return 0;
    return 1;
}
static float Flat(const float a[3], const float b[3]) { float dx = a[0] - b[0], dy = a[1] - b[1]; return sqrtf(dx * dx + dy * dy); }
/* compass bearings: 0 north (+y), clockwise; the world's x is east */
static float Bearing(float east, float north) { float d = atan2f(east, north) * 57.29578f; return d < 0 ? d + 360 : d; }

/* ---- events -------------------------------------------------------------------------------------------------------- */
#define BALL UINT64_C(0x16F397CA5F51F271)
static atomic_uint g_avatar;
static atomic_uint g_balls[16];
static atomic_uint g_nballs;
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* e = (const HfSpawnEvent*)info;
    if (e->resource == BALL) atomic_store(&g_balls[atomic_fetch_add(&g_nballs, 1) % 16], e->entity);
}
static void OnLand(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (p->local && p->entity) atomic_store(&g_avatar, p->entity);
}
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar) atomic_store(&g_avatar, w->avatar);
}

/* ---- the mission's fire sheet ------------------------------------------------------------------------------------- */
typedef struct { float g, h, windSpeed, windFrom, fall, driftE, driftN; } Sheet;
static Sheet g_sheet;
static uint32_t g_seed = 12345;
static float Rand(float lo, float hi) { g_seed = g_seed * 1664525u + 1013904223u; return lo + (hi - lo) * ((g_seed >> 8) / 16777216.0f); }
static void SheetNew(void)
{
    g_seed ^= (uint32_t)GetTickCount();
    Sheet s;
    s.g = roundf(Rand(4, 14) * 10) / 10;                 /* m/s2 */
    s.h = roundf(Rand(150, 400) / 10) * 10;              /* the shell's release altitude, m */
    s.fall = sqrtf(2 * s.h / s.g);
    float maxWind = 60 / s.fall;                         /* the drift stays within 60 m */
    s.windSpeed = roundf(Rand(0.5f, maxWind < 8 ? maxWind : 8) * 10) / 10;
    s.windFrom = roundf(Rand(0, 360));
    if (s.windFrom >= 360) s.windFrom = 0;
    float b = s.windFrom / 57.29578f;                    /* blowing toward windFrom + 180 */
    s.driftE = -s.windSpeed * sinf(b) * s.fall;
    s.driftN = -s.windSpeed * cosf(b) * s.fall;
    g_sheet = s;
    Log("fire sheet: gravity %.1f m/s2, release altitude %.0f m (falls %.2f s), wind %.1f m/s from %.0f deg: drift %.1f m east, %.1f m north",
        (double)s.g, (double)s.h, (double)s.fall, (double)s.windSpeed, (double)s.windFrom, (double)s.driftE, (double)s.driftN);
}

/* ---- holding the call back ---------------------------------------------------------------------------------------- */
typedef uint64_t (*ActivateFn)(void*, int32_t, uint32_t, const float*, void*, uint32_t, uint64_t, uint64_t, uint64_t, uint64_t);
static ActivateFn g_orig;
static uint64_t g_lastReturn;
static int g_haveReturn;
static int Mission(uint32_t t)
{
    static const uint32_t k[] = {7, 11, 19, 28, 31, 36, 40, 42, 64, 70, 71, 85, 93, 94, 98, 111, 116, 120, 124, 128, 129, 132, 138, 145, 148};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (k[i] == t) return 1;
    return 0;
}
typedef struct
{
    void* manager; int32_t element; uint32_t thrower; void* record; uint32_t type; uint64_t s[4];
    float beacon[3], me[3];
    uint32_t ball;
    double at;
} Held;
static Held g_held;
static volatile int g_pending;          /* 1 waiting for an answer, 2 answered (the game thread fires it) */
static volatile float g_aimE, g_aimN;   /* the answer */
static volatile int g_answerHow;        /* 0 Enter, 1 Esc / closed, 2 out of time */
#define ANSWER_SECONDS 25.0
static int g_screen = -1;

typedef struct { uint32_t ball; float to[3]; double until; } BallHold;
static BallHold g_ballHold;
static struct { int have; float miss, aimE, aimN; uint32_t type; } g_last;

static uint32_t BallNear(const float p[3])
{
    uint32_t best = 0;
    float bd = 3;
    for (unsigned k = 0; k < 16; k++)
    {
        uint32_t b = atomic_load(&g_balls[k]);
        float q[3];
        if (b && Position(b, q) && Flat(q, p) < bd && fabsf(q[2] - p[2]) < 3) { bd = Flat(q, p); best = b; }
    }
    return best;
}
static int OnStack(uint64_t v, uintptr_t sp)
{
    return v >= sp - 0x10000 && v < sp + 0x100000;      /* this thread's stack, near where the call is */
}
#define AIM_MAX 300.0f   /* 0.1.1: Yui's tries of 1111 and 21312 m sent orbitals a kilometre and 21 km off */
static uint64_t Fire(const Held* h, float aimE, float aimN, const char* how)
{
    if (!isfinite(aimE)) aimE = 0;
    if (!isfinite(aimN)) aimN = 0;
    if (aimE > AIM_MAX) aimE = AIM_MAX;
    if (aimE < -AIM_MAX) aimE = -AIM_MAX;
    if (aimN > AIM_MAX) aimN = AIM_MAX;
    if (aimN < -AIM_MAX) aimN = -AIM_MAX;
    float to[3] = {h->beacon[0] + aimE + g_sheet.driftE, h->beacon[1] + aimN + g_sheet.driftN, h->beacon[2]};
    uint64_t r = g_orig(h->manager, h->element, h->thrower, to, h->record, h->type, h->s[0], h->s[1], h->s[2], h->s[3]);
    float miss = Flat(to, h->beacon);
    Log("fired type %u (%s): aim %+.1f E %+.1f N -> lands %.1f %.1f, %.1f m from the beacon (-> %llx)", h->type, how, (double)aimE, (double)aimN,
        (double)to[0], (double)to[1], (double)miss, (unsigned long long)r);
    if (h->ball) { g_ballHold.ball = h->ball; memcpy(g_ballHold.to, to, 12); g_ballHold.until = g_now + 1.5; }
    g_last.have = 1; g_last.miss = miss; g_last.aimE = aimE; g_last.aimN = aimN; g_last.type = h->type;
    return r;
}
static uint64_t Detour(void* manager, int32_t element, uint32_t thrower, const float* position, void* record, uint32_t type,
                       uint64_t s7, uint64_t s8, uint64_t s9, uint64_t s10)
{
    if (!position || Mission(type) || g_ready != 1)
    {
        uint64_t r = g_orig(manager, element, thrower, position, record, type, s7, s8, s9, s10);
        if (!g_haveReturn) { g_lastReturn = r; g_haveReturn = 1; }
        return r;
    }
    Held h;
    memset(&h, 0, sizeof h);
    h.manager = manager; h.element = element; h.thrower = thrower; h.record = record; h.type = type;
    h.s[0] = s7; h.s[1] = s8; h.s[2] = s9; h.s[3] = s10;
    memcpy(h.beacon, position, 12);
    uint32_t av = atomic_load(&g_avatar);
    if (!av || !Position(av, h.me)) memcpy(h.me, h.beacon, 12);
    h.ball = BallNear(h.beacon);
    h.at = g_now;
    uintptr_t sp = (uintptr_t)&h;
    int stack = OnStack((uint64_t)(uintptr_t)manager, sp) || OnStack((uint64_t)(uintptr_t)record, sp) ||
                OnStack(s7, sp) || OnStack(s8, sp) || OnStack(s9, sp) || OnStack(s10, sp);
    if (g_pending || stack || !g_haveReturn)
    {
        Log("type %u at %.1f %.1f %.1f: fired at once, uncorrected (%s)", type, (double)h.beacon[0], (double)h.beacon[1], (double)h.beacon[2],
            g_pending ? "another solution is open" : stack ? "its arguments live on the stack" : "no return value seen yet this session");
        uint64_t r = Fire(&h, 0, 0, "at once");
        if (!g_haveReturn) { g_lastReturn = r; g_haveReturn = 1; }
        return r;
    }
    g_held = h;
    g_aimE = 0; g_aimN = 0; g_answerHow = 0;
    g_pending = 1;
    Log("type %u at %.1f %.1f %.1f: held for the fire solution (args %p %d %u %p %llx %llx %llx %llx)", type, (double)h.beacon[0], (double)h.beacon[1],
        (double)h.beacon[2], manager, element, thrower, record, (unsigned long long)s7, (unsigned long long)s8, (unsigned long long)s9,
        (unsigned long long)s10);
    return g_lastReturn;
}

/* ---- the screen ----------------------------------------------------------------------------------------------------- */
#define C_EDGE HF_RGBA(255, 230, 0, 255)
#define C_TEXT HF_RGBA(235, 235, 235, 255)
#define C_DIM HF_RGBA(150, 150, 150, 255)
#define C_RED HF_RGBA(255, 90, 70, 255)
static char g_field[2][16];
static int g_focus;
static void FieldsReset(void) { g_field[0][0] = g_field[1][0] = 0; g_focus = 0; }
static void Type(uint32_t vk)
{
    char* f = g_field[g_focus];
    size_t n = strlen(f);
    char c = 0;
    if (vk >= '0' && vk <= '9') c = (char)vk;
    else if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) c = (char)('0' + vk - VK_NUMPAD0);
    else if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) { if (n == 0) c = '-'; }
    else if (vk == VK_OEM_PERIOD || vk == VK_DECIMAL) { if (!strchr(f, '.')) c = '.'; }
    else if (vk == VK_BACK) { if (n) f[n - 1] = 0; return; }
    else if (vk == VK_TAB || vk == VK_UP || vk == VK_DOWN) { g_focus = !g_focus; return; }
    if (c && n < 7) { f[n] = c; f[n + 1] = 0; }
}
static int Btn(const HfDraw* d, const HfInput* in, float x0, float y0, float x1, float y1, const char* label, int lit)
{
    int over = in->x >= x0 && in->x <= x1 && in->y >= y0 && in->y <= y1;
    d->rect(x0, y0, x1, y1, over || lit ? HF_RGBA(60, 55, 10, 230) : HF_RGBA(30, 30, 30, 230), C_EDGE, lit ? 2.5f : 1.5f);
    d->text((x0 + x1) / 2, (y0 + y1) / 2, label, 18, HF_FACE_TITLE, HF_ALIGN_CENTRE, C_TEXT);
    return over && (in->pressed & HF_MOUSE_LEFT);
}
static void Answer(int how)
{
    if (g_pending != 1) return;
    g_aimE = (float)atof(g_field[0]);
    g_aimN = (float)atof(g_field[1]);
    g_answerHow = how;
    g_pending = 2;
}
static int DrawSheet(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) { Answer(1); return 0; }
    d->backdrop(0.45f, 0.2f, 2);
    float w = 760, x0 = (d->width - w) / 2, x1 = x0 + w, y0 = 190, y1 = 860, lx = x0 + 36;
    d->rect(x0, y0, x1, y1, HF_RGBA(12, 14, 16, 238), C_EDGE, 2);
    d->text(x0 + 24, y0 + 34, "FIRE SOLUTION", 26, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    char buf[160];
    double left = ANSWER_SECONDS - (g_now - g_held.at);
    if (left < 0) left = 0;
    snprintf(buf, sizeof buf, "%.0f s", left);
    d->text(x1 - 24, y0 + 34, buf, 24, HF_FACE_TITLE, HF_ALIGN_RIGHT, left < 6 ? C_RED : C_TEXT);
    float y = y0 + 90;
    float tE = g_held.beacon[0] - g_held.me[0], tN = g_held.beacon[1] - g_held.me[1];
    snprintf(buf, sizeof buf, "Target: your beacon, bearing %03.0f, %.0f m from you", (double)Bearing(tE, tN), (double)sqrtf(tE * tE + tN * tN));
    d->text(lx, y, buf, 18, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT);
    y += 50;
    d->text(lx, y, "FIRE SHEET", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    y += 36;
    snprintf(buf, sizeof buf, "Gravity            %.1f m/s2", (double)g_sheet.g);
    d->text(lx, y, buf, 18, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT); y += 32;
    snprintf(buf, sizeof buf, "Release altitude   %.0f m", (double)g_sheet.h);
    d->text(lx, y, buf, 18, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT); y += 32;
    snprintf(buf, sizeof buf, "Wind               %.1f m/s from %03.0f", (double)g_sheet.windSpeed, (double)g_sheet.windFrom);
    d->text(lx, y, buf, 18, HF_FACE_BODY, HF_ALIGN_LEFT, C_TEXT); y += 40;
    d->text(lx, y, "Fall time t = sqrt(2 x altitude / gravity).  The wind carries the shell (wind speed x t) metres, the way it blows.", 14,
            HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    y += 22;
    d->text(lx, y, "Bearings: 000 north, 090 east. Aim against the drift to hit your beacon.", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    y += 56;
    d->text(lx, y, "AIM POINT  (metres from your beacon)", 18, HF_FACE_TITLE, HF_ALIGN_LEFT, C_EDGE);
    y += 44;
    static const char* const kName[2] = {"East", "North"};
    for (int i = 0; i < 2; i++)
    {
        d->text(lx, y, kName[i], 20, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
        float fx0 = lx + 120, fx1 = lx + 360;
        int over = in->x >= fx0 && in->x <= fx1 && in->y >= y - 20 && in->y <= y + 20;
        if (over && (in->pressed & HF_MOUSE_LEFT)) g_focus = i;
        d->rect(fx0, y - 20, fx1, y + 20, HF_RGBA(24, 24, 24, 240), g_focus == i ? C_EDGE : C_DIM, g_focus == i ? 2.5f : 1);
        snprintf(buf, sizeof buf, "%s%s", g_field[i], g_focus == i && ((int)(g_now * 2) & 1) ? "_" : "");
        d->text(fx0 + 12, y, buf[0] ? buf : (g_focus == i ? "" : "0"), 20, HF_FACE_TITLE, HF_ALIGN_LEFT, C_TEXT);
        d->text(fx1 + 14, y, i == 0 ? "(west: minus, up to 300)" : "(south: minus, up to 300)", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
        y += 58;
    }
    for (uint32_t k = 0; k < in->key_count && k < 16; k++)
    {
        if (in->keys[k] == VK_RETURN) Answer(0);
        else Type(in->keys[k]);
    }
    y += 10;
    if (Btn(d, in, lx, y - 22, lx + 220, y + 22, "FIRE  (Enter)", 0)) Answer(0);
    if (g_last.have)
    {
        snprintf(buf, sizeof buf, "Last shot: %.1f m from its beacon", (double)g_last.miss);
        d->text(x1 - 24, y, buf, 16, HF_FACE_BODY, HF_ALIGN_RIGHT, g_last.miss < 5 ? C_EDGE : C_DIM);
    }
    d->text(x0 + 24, y1 - 24, "You can't move while the sheet is open.  Esc fires with no correction.", 14, HF_FACE_BODY, HF_ALIGN_LEFT, C_DIM);
    return g_pending == 1;   /* closes itself once answered */
}

/* ---- the game thread ---------------------------------------------------------------------------------------------- */
static int g_inMission;
static void Tick(HfMod* mod, float dt, void* user)
{
    g_now += dt > 0 && dt < 1 ? dt : 0;
    if (g_ready != 1) return;
    int m = hf->game_state(self) == HF_STATE_MISSION;
    if (m != g_inMission)
    {
        g_inMission = m;
        if (m) { SheetNew(); g_last.have = 0; }
        if (!m && g_pending == 1) { g_pending = 0; Log("mission ended with a solution open: dropped"); }
    }
    static int shown;
    if (g_pending == 1)
    {
        if (!shown && g_screen >= 0) { FieldsReset(); hf->screen_show(self, g_screen, 1); shown = 1; }
        if (g_now - g_held.at > ANSWER_SECONDS) { g_aimE = (float)atof(g_field[0]); g_aimN = (float)atof(g_field[1]); g_answerHow = 2; g_pending = 2; }
    }
    if (g_pending == 2)
    {
        static const char* const kHow[3] = {"answered", "closed: no correction", "out of time"};
        if (shown) { hf->screen_show(self, g_screen, 0); shown = 0; }
        float e = g_answerHow == 1 ? 0 : g_aimE, n = g_answerHow == 1 ? 0 : g_aimN;
        Fire(&g_held, e, n, kHow[g_answerHow]);
        g_pending = 0;
    }
    if (g_ballHold.ball)
    {
        if (g_now < g_ballHold.until) { uintptr_t nd = NodeOf(g_ballHold.ball); if (nd) hf->write(nd + 48, g_ballHold.to, 12); }
        else g_ballHold.ball = 0;
    }
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    game = hf->module_base("game.dll", &gs);
    exe = hf->module_base("helldivers2.exe", &xs);
    if (!game || !exe || gs != 74727424u || xs != 60719104u) { g_ready = -1; Log("REFUSED: not build " BUILD "'s modules"); return; }
    if (!hf->code_matches(game + 0x6ABDB0, "48 89 5c 24 18 55 56 57 41 54 41 55 41 56 41 57 48 8d ac 24 b0 fc ff ff 48 81 ec 50 04 00 00"))
    { g_ready = -1; Log("REFUSED: ActivateStratagemBeacon (game.dll+0x6ABDB0) is not the reviewed code"); return; }
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || !hf->add_screen || !hf->screen_show)
    { g_ready = -1; Log("REFUSED: this HellForge has no screens"); return; }
    HfScreen s = {sizeof s};
    s.name = "Fire solution";
    s.key = 0;
    s.flags = HF_SCREEN_MODAL;
    s.draw = DrawSheet;
    g_screen = hf->add_screen(self, &s);
    if (g_screen < 0) { g_ready = -1; Log("REFUSED: the fire sheet screen could not be made"); return; }
    if (hf->hook_ex(self, game + 0x6ABDB0, (void*)Detour, (void**)&g_orig, 0) || !g_orig)
    { g_ready = -1; g_orig = NULL; Log("REFUSED: ActivateStratagemBeacon could not be hooked"); return; }
    g_ready = 1;
    Log("ready: every stratagem you throw asks for a fire solution (mission stratagems excepted)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    Log("Fire Solution " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->on_game_thread(mod, Tick, NULL)) { Log("the game thread could not be hooked"); return 1; }
    if (!api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) ||
        !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnLand, NULL, 0))
        Log("some events are unavailable");
    return 0;
}
