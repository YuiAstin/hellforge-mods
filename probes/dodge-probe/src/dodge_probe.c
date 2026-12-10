/* Dodge Probe (yui.dodge-probe): research for the melee kits' dodge (Blaze first, Texas later): a quick sidestep in
 * place of the dive, a short window in which hits do nothing, and a counter window opened by a hit dodged in it.
 *
 * The dive is the Helldiver's `dodge` animation event (the engine unit API's trigger, [game+0x3326308]+0x18 slot
 * +0x370, as the Anim Log Probe hooks it). Ctrl+Shift+O cycles three modes (the log says which):
 *   0 watch    the dive as the game does it; the probe logs it (below) and which hits would have been dodged
 *   1 replace  the dive never starts: DiveStart (game.dll+0xA50890, its entity at [rcx]) is not run for you; instead a
 *              sidestep: SIDESTEP_SPEED m/s for SIDESTEP_TIME s the way you move (standing still: backwards), and
 *              IFRAMES s of hits that do nothing. (0.1.0 held back only the `dodge` animation event: the game still
 *              ran the dive with no animation, and it ended in a knockdown.)
 *   2 dive+    the game's dive, with the same i-frames from its start
 *   3 slide    as 1, but a slide: the Helldiver's own `action_slide` animation (sent with the game's AnimEvent,
 *              game.dll+0x808810, as its slide code does), SLIDE_SPEED m/s for SLIDE_TIME s the way you move (standing:
 *              forward), then `action_slide_exit`
 * Whatever the mode, each dive is logged for 1.5 s: every animation event your Helldiver gets (by name), and where you
 * are every 0.1 s (how far the dive or the sidestep took you, and whether you went down). A hit inside the i-frames is
 * a perfect dodge: it opens a COUNTER s window (logged; the special action comes with the kit). Your own bleeding
 * never counts. Solo or host. */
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

#define VERSION "0.3.2"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_hits.h"
#include "anim_names.h"

#define EV_DODGE 0xDA2AA4D7u
#define SIDESTEP_SPEED 20.0f
#define SIDESTEP_TIME 0.18
#define SLIDE_SPEED 10.0f
#define SLIDE_TIME 0.40
#define EV_SLIDE 0x3064EDCCu
#define EV_SLIDE_EXIT 0xB3AB4072u
#define EV_STAND 0xF2F926ABu
#define EV_IDLE 0xFF6F5373u
#define EV_WALK 0xF8B62730u
#define EV_JOG 0x6337D460u
#define IFRAMES 0.30
#define COUNTER 1.0
#define WATCH 1.5

static const char* EventName(uint32_t h)
{
    size_t lo = 0, hi = sizeof kEvents / sizeof kEvents[0];
    while (lo < hi)
    {
        size_t mid = (lo + hi) / 2;
        if (kEvents[mid].hash == h) return kEvents[mid].name;
        if (kEvents[mid].hash < h) lo = mid + 1;
        else hi = mid;
    }
    return NULL;
}

static atomic_int g_mode;               /* 0 watch, 1 replace, 2 dive+, 3 slide */
static atomic_uint g_unit;              /* your Helldiver's scene unit */
static atomic_ullong g_iframesUntilMs, g_counterUntilMs, g_dodgeMs;
static atomic_uint g_dodges, g_caught, g_perfect, g_wouldBe;

/* ---- the event trigger ---- */
typedef uint64_t (*Fn4)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static Fn4 s_trigger;
typedef struct { uint32_t event, swallowed; } Ev;
#define QN 1024
static Ev g_q[QN];
static atomic_int g_qUsed[QN];
static atomic_long g_head;
static long g_tail;
static void Push(uint32_t event, uint32_t swallowed)
{
    long n = atomic_fetch_add(&g_head, 1);
    if (atomic_load(&g_qUsed[n % QN])) return;
    g_q[n % QN] = (Ev){event, swallowed};
    atomic_store(&g_qUsed[n % QN], 1);
}
static uint64_t TriggerDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t unit = atomic_load(&g_unit);
    if (!unit || (uint32_t)a != unit) return s_trigger(a, b, c, d);
    if ((uint32_t)b == EV_DODGE)
    {
        unsigned long long now = GetTickCount64();
        atomic_store(&g_dodgeMs, now);
        int mode = atomic_load(&g_mode);
        if (mode == 2) atomic_store(&g_iframesUntilMs, now + (unsigned long long)(IFRAMES * 1000));
    }
    Push((uint32_t)b, 0);
    return s_trigger(a, b, c, d);
}
static int g_trigHooked;
static void HookTrigger(void)
{
    static double next;
    if (g_trigHooked || g_now < next) return;
    next = g_now + 2;
    size_t xs = 0;
    uintptr_t x = hf->module_base("helldivers2.exe", &xs);
    uintptr_t g = Pointer(game + 0x3326308), unitApi = g ? Pointer(g + 0x18) : 0, t = unitApi ? Pointer(unitApi + 0x370) : 0;
    if (!t || t < x || t >= x + xs) return;
    g_trigHooked = 1;
    if (hf->hook(self, t, (void*)TriggerDetour, (void**)&s_trigger)) Log("the event trigger (exe+0x%llx) could not be hooked: off", (unsigned long long)(t - x));
    else Log("event trigger hooked: exe+0x%llx", (unsigned long long)(t - x));
}

/* ---- the dive itself ---- */
typedef uint64_t (*DiveFn)(uint32_t* ctx, uint64_t b, uint64_t c, uint64_t d);
static DiveFn s_dive;
static uint64_t DiveDetour(uint32_t* ctx, uint64_t b, uint64_t c, uint64_t d)
{
    uint32_t me = atomic_load(&g_avatar);
    int mode = atomic_load(&g_mode);
    if ((mode == 1 || mode == 3) && me && ctx && *ctx == me)
    {
        unsigned long long now = GetTickCount64();
        atomic_store(&g_dodgeMs, now);
        atomic_store(&g_iframesUntilMs, now + (unsigned long long)(IFRAMES * 1000));
        Push(EV_DODGE, 1);
        return 0;
    }
    return s_dive(ctx, b, c, d);
}
static void HookDive(void)
{
    if (!hf->code_matches(game + 0xA50890, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 54 41 55 41 56 41 57")) { Log("DiveStart is not the reviewed code: mode 1 off"); return; }
    if (hf->hook(self, game + 0xA50890, (void*)DiveDetour, (void**)&s_dive)) Log("DiveStart could not be hooked: mode 1 off");
    else Log("DiveStart hooked (game.dll+0xA50890)");
}

/* The game's own way to send an animation event to an entity (its dive and slide code call it so) */
typedef void (*AnimEventFn)(void* mgr, uint32_t entity, uint32_t event, uint8_t flag, uint32_t one);
static AnimEventFn s_anim;
static void SendAnim(uint32_t entity, uint32_t event)
{
    if (!s_anim && hf->code_matches(game + 0x808810, "48 89 5C 24 18 56 57 41 57 48 83 EC 20 3B 15")) s_anim = (AnimEventFn)(game + 0x808810);
    void* mgr = (void*)Pointer(game + 0x3326DE8);
    if (s_anim && mgr) s_anim(mgr, entity, event, 0, 1);
    else Log("AnimEvent is not there: no slide animation");
}

/* ---- hits on you ---- */
static int HitTaken(const uint8_t* h, void* result, unsigned long long now)
{
    uint32_t dealer = Word(h + 0x80), owner = Word(h + 0x100), me = atomic_load(&g_avatar);
    if (me && (dealer == me || owner == me)) return 0;   /* your own bleeding: no attack */
    unsigned long long dodge = atomic_load(&g_dodgeMs);
    if (now < atomic_load(&g_iframesUntilMs))
    {
        memset(result, 0, RESULT_SIZE);
        if (atomic_fetch_add(&g_perfect, 1) < 1000) atomic_store(&g_counterUntilMs, now + (unsigned long long)(COUNTER * 1000));
        return 1;
    }
    if (atomic_load(&g_mode) == 0 && dodge && now >= dodge && now - dodge <= (unsigned long long)(IFRAMES * 1000)) atomic_fetch_add(&g_wouldBe, 1);
    return 0;
}

/* ---- the sidestep and the watch ---- */
static double g_stepUntil, g_watchUntil, g_nextPos, g_slideExitAt, g_standAt;
static float g_stepSpeed;
static float g_stepDir[3], g_watchFrom[3];
static float g_hist[8][3];
static double g_histAt[8];
static int g_histN;
static unsigned g_seenPerfect;
static uint32_t Me(void) { return atomic_load(&g_avatar); }
static void MoveDir(float out[3], int forward)
{
    float me[3], aim[3];
    out[0] = out[1] = out[2] = 0;
    if (!PlayerPose(me, aim)) return;
    /* the way you moved over the last 0.1-0.5 s, as Ascalon's dash */
    for (int i = 0; i < g_histN; i++)
    {
        double age = g_now - g_histAt[i];
        if (age < 0.1 || age > 0.5) continue;
        float d[2] = {me[0] - g_hist[i][0], me[1] - g_hist[i][1]};
        float n = sqrtf(d[0] * d[0] + d[1] * d[1]);
        if (n / (float)age >= 1.5f) { out[0] = d[0] / n; out[1] = d[1] / n; return; }
    }
    float n = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (n > 0.01f) { float k = forward ? 1.0f : -1.0f; out[0] = k * aim[0] / n; out[1] = k * aim[1] / n; }   /* standing: a step back, or a slide forward */
}
static void History(void)
{
    float me[3];
    if (!PlayerPose(me, NULL)) return;
    memmove(&g_hist[1], &g_hist[0], sizeof g_hist[0] * 7);
    memmove(&g_histAt[1], &g_histAt[0], sizeof g_histAt[0] * 7);
    memcpy(g_hist[0], me, sizeof me);
    g_histAt[0] = g_now;
    if (g_histN < 8) g_histN++;
}
static void Drain(void)
{
    while (g_tail < atomic_load(&g_head))
    {
        int slot = (int)(g_tail % QN);
        if (!atomic_load(&g_qUsed[slot])) break;
        Ev e = g_q[slot];
        atomic_store(&g_qUsed[slot], 0);
        g_tail++;
        const char* name = EventName(e.event);
        if (e.event == EV_DODGE)
        {
            unsigned n = atomic_fetch_add(&g_dodges, 1) + 1;
            float me[3];
            if (PlayerPose(me, NULL)) memcpy(g_watchFrom, me, sizeof me);
            g_watchUntil = g_now + WATCH;
            g_nextPos = g_now;
            int mode = atomic_load(&g_mode);
            if (e.swallowed)
            {
                atomic_fetch_add(&g_caught, 1);
                int slide = mode == 3;
                MoveDir(g_stepDir, slide);
                g_stepSpeed = slide ? SLIDE_SPEED : SIDESTEP_SPEED;
                double len = slide ? SLIDE_TIME : SIDESTEP_TIME;
                g_stepUntil = g_now + len;
                if (slide) { SendAnim(Me(), EV_SLIDE); g_slideExitAt = g_now + len + 0.1; }
                Log("dive %u stopped before it started: a %s %.0f m/s for %.2f s toward %.2f %.2f, i-frames %.2f s", n, slide ? "slide" : "sidestep",
                    (double)g_stepSpeed, len, (double)g_stepDir[0], (double)g_stepDir[1], IFRAMES);
            }
            else Log("dive %u (%s)", n, mode == 2 ? "the game's, with i-frames" : "the game's, watched");
            continue;
        }
        if (g_now < g_watchUntil) Log("  event %s%s (%08x)", name ? name : "#", name ? "" : "?", e.event);
    }
}
static void StepFrame(void)
{
    uint32_t me = Me();
    if (g_now < g_stepUntil && me && g_setVelocity)
    {
        float v[3] = {g_stepDir[0] * g_stepSpeed, g_stepDir[1] * g_stepSpeed, 0};
        g_setVelocity(NULL, me, v);
    }
    /* 0.3.0 stayed in the slide after its exit (Yui): the dive's own end goes on through `stand`, so the slide's does too */
    if (g_slideExitAt && g_now >= g_slideExitAt) { g_slideExitAt = 0; g_standAt = g_now + 0.05; if (me) SendAnim(me, EV_SLIDE_EXIT); }
    /* 0.3.1 stood up but kept the standing pose while running until sprint or a dive changed state (Yui): the game
     * sends its movement event only when its own state changes, and the slide never changed it. So after `stand` the
     * movement it is in now: `jog` while moving, else `idle` (the dive's end goes stand, walk, jog the same way). */
    if (g_standAt && g_now >= g_standAt)
    {
        g_standAt = 0;
        if (me)
        {
            float v = 0;
            if (g_histN >= 2 && g_histAt[0] > g_histAt[1]) v = sqrtf(Dist2(g_hist[0], g_hist[1])) / (float)(g_histAt[0] - g_histAt[1]);
            SendAnim(me, EV_STAND);
            SendAnim(me, v > 1.0f ? EV_WALK : EV_IDLE);
            if (v > 1.0f) SendAnim(me, EV_JOG);
        }
    }
    if (g_watchUntil && g_now >= g_nextPos)
    {
        float p[3];
        if (PlayerPose(p, NULL))
        {
            float dx = p[0] - g_watchFrom[0], dy = p[1] - g_watchFrom[1];
            Log("  t+%.1f s: %.2f m from the start, height %+.2f m", WATCH - (g_watchUntil - g_now), (double)sqrtf(dx * dx + dy * dy), (double)(p[2] - g_watchFrom[2]));
        }
        g_nextPos = g_now + 0.1;
        if (g_now >= g_watchUntil) g_watchUntil = 0;
    }
    unsigned perfect = atomic_load(&g_perfect);
    if (perfect != g_seenPerfect)
    {
        Log("PERFECT DODGE: %u hit(s) dodged; the counter window is open for %.1f s (%u so far)", perfect - g_seenPerfect, COUNTER, perfect);
        g_seenPerfect = perfect;
    }
    static unsigned seenWould;
    unsigned would = atomic_load(&g_wouldBe);
    if (would != seenWould) { Log("a hit landed within %.2f s of the dive: with i-frames it would have been a perfect dodge (%u so far)", IFRAMES, would); seenWould = would; }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static int prevO;
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    HookTrigger();
    uint8_t d[24];
    uint32_t av = Me(), unit = av && Descriptor(av, d) && Quad(d) == AVATAR ? Word(d + 12) : 0;
    atomic_store(&g_unit, g_inMission ? unit : 0);
    if (!g_inMission) return;
    int o = Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState('O') & 0x8000);
    if (o && !prevO)
    {
        int m = (atomic_load(&g_mode) + 1) % 4;
        atomic_store(&g_mode, m);
        static const char* kNames[4] = {"0 watch: the game's dive, logged", "1 replace: a sidestep instead of the dive, with i-frames",
                                         "2 dive+: the game's dive with i-frames", "3 slide: the slide animation instead of the dive, with i-frames"};
        Log("Ctrl+Shift+O: mode %s", kNames[m]);
    }
    prevO = o;
    History();
    Drain();
    StepFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    kb_hit_taken = HitTaken;
    HitsInstall("the i-frames");
    HookDive();
    Log("ready: dive in a mission (mode 0 watch); Ctrl+Shift+O cycles 0 watch, 1 a sidestep, 2 the dive with i-frames, 3 a slide");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Dodge Probe " VERSION ": a sidestep in place of the dive, i-frames and a perfect dodge (research)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) || !api->on_game_thread(mod, Tick, NULL)) Log("events or the game thread are unavailable");
    return 0;
}
