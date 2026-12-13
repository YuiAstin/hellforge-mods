/* Grab Probe (yui.grab-probe): research for Blaze's counter (docs/blaze-design.md, "The grab"): can a mod hold an
 * enemy at the Helldiver's left hand for a moment while it is sawn, then let it go?
 *
 *   Ctrl+Shift+U  grab: the nearest living enemy within REACH m in front of you (a 120-degree cone) is held at your
 *                 left hand (the attach_hand_l joint) for HOLD s, its body's middle at the hand, and a hit volume of
 *                 yours (a copy of the CQC-2 Saber's, the Hitbox Probe's way, hitting again every 0.1 s) is on you
 *                 meanwhile: each of its hits on the held enemy deals DAMAGE / HOLD x 0.1; in the last 0.25 s a held
 *                 enemy of KILL_CAP health or less is finished. Other enemies the volume reaches take its own damage.
 *                 With the CQC-9 Defoliation Tool in hand, the grab also sends the chainsaw's swing A to your body.
 *   Ctrl+Shift+I  how it is held: 0 placed (the game's SetPosition and SetVelocity each frame, the Warp Pack's),
 *                 1 placed and frozen (its animation and its abilities stopped too: Mostima's slow at 100%, so it can't
 *                 strike while held), 2 ragdolled in hand, 3 frozen then flung when let go (0.2.0, below)
 *
 * The log: who was grabbed (its kind, health, how tall), then every 0.1 s where it was wanted and where it is, how far
 * apart, whether it still walks, its health; each hit on it; and how it ended (dead, let go, lost). Solo or host.
 *
 * 0.2.0 (0.1.1 held a 750-health one at her hand, 0.15 m off, while her swings killed it; its own hit volume never hit:
 *   Yui: could it ragdoll in her hand?): two more ways to hold, on Ctrl+Shift+I: 2 ragdolled in hand (every hit on it
 *   sets the hit result's knockdown flag, the one Primed Sure Footed clears on the player; it is still placed at the
 *   hand each frame: does the ragdoll follow?), 3 frozen, then flung when let go (pushed 12 m/s ahead and 5 up, and its
 *   hits in the next 1.5 s knock it down). Keep swinging while it is held: the flag rides on a hit.
 * 0.2.7: the hit hook dropped (it left Primed Sure Footed out: 16 mods at most on the hit calculation); no knockdown.
 * 0.2.6 (0.2.5's fling by velocity moved it 0.7 m): the fling places it along an arc, 5 m ahead and 1.5 m up over 0.4 s.
 * 0.2.5 (0.2.4: every one to be flung died to her swings first): in mode 3 her hits on the held one do nothing.
 * 0.2.4 (Yui: one that lives sinks into the ground): never held under the ground, and set down on it when let go.
 * 0.2.3 (Yui: the held one's body moved her about): she and the held one no longer collide (kb_nocollide.h: the
 *   physics pair check drops their pairs); the log counts the contacts dropped.
 * 0.2.2: no more cycling: Ctrl+Shift+U grabs and ragdolls it in hand (mode 2), Ctrl+Shift+I grabs and flings it when let go
 *   (mode 3).
 * 0.2.1 (0.2.0 played only in modes 0 and 1; Yui: a velocity for one frame does nothing): it starts in mode 2, and the
 *   fling pushes every frame for 0.3 s.
 * 0.1.1: the keys are Ctrl+Shift+U and I (G and H are the Boss Probe's, and G the grenade). */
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

#define VERSION "0.2.7"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_nocollide.h"

#define REACH 3.0f
#define HOLD 1.5
#define DAMAGE 1500.0
#define KILL_CAP 2000
#define AHEAD 0.25f            /* the held body's middle this far past the hand, the way she faces */
#define SABER_VOLUME 0x3487690u
#define VOLUME_SIZE 248
#define VOLUME_SCALE 1.5f
#define VOLUME_ID 0xB1A2E0A1u
#define EV_SAW_A1 0x3BEEDD43u   /* the CQC-9's swing A: the pair of events its swing sends */
#define EV_SAW_A2 0xA8A77297u

static atomic_int g_mode = 2;            /* 0 placed, 1 placed and frozen, 2 ragdolled in hand, 3 flung on release */
static const char* const kModes[4] = {"placed only (its animation and abilities run)", "placed and frozen (it can't strike)",
    "ragdolled in her hand (each hit on it knocks it down, still placed at the hand)", "frozen, then flung when let go (knocked down and pushed)"};
static float g_flingFrom[3], g_flingLen = 5.0f;
static double g_flingPushUntil;
static unsigned g_flingFrames;
static atomic_uint g_fling;               /* the one let go, to knock down (mode 3) */
static atomic_ullong g_flingUntilMs;
static atomic_uint g_knocked, g_knockSeen;
/* 0.2.6 (0.2.5: pushed 13 frames by velocity, it moved 0.7 m: the game's movement takes velocity back): the fling places
 * it along an arc, FLING_DIST m ahead and FLING_HEIGHT up over FLING_TIME s (stopped short of a wall), then sets it
 * down on the ground. */
#define FLING_DIST 5.0f
#define FLING_HEIGHT 1.5f
#define FLING_TIME 0.4
static float g_flingStart[3], g_flingDir[2];
static float GroundUnder(float x, float y, float z, uint32_t skipEntity);
static void FlingFrame(void)
{
    uint32_t e = atomic_load(&g_fling);
    if (!e || !g_flingPushUntil) return;
    double t = (g_now - (g_flingPushUntil - FLING_TIME)) / FLING_TIME;
    if (!Alive(e)) { g_flingPushUntil = 0; return; }
    if (t > 1) t = 1;
    float d = g_flingLen * (float)t, h = FLING_HEIGHT * 4 * (float)(t * (1 - t));
    float p[3] = {g_flingStart[0] + g_flingDir[0] * d, g_flingStart[1] + g_flingDir[1] * d, g_flingStart[2] + h};
    float gz = GroundUnder(p[0], p[1], p[2] + 1.0f, e);
    if (isfinite(gz) && p[2] < gz) p[2] = gz;
    if (t >= 1 && isfinite(gz)) p[2] = gz + 0.05f;
    if (g_setPosition && Walks(e) && QueryIdle()) { g_setPosition(NULL, e, p); g_flingFrames++; }
    if (t >= 1)
    {
        Log("  flung: placed %u frames along the arc; it ended %.1f m from where it was held", g_flingFrames, (double)sqrtf(Dist2(p, g_flingStart)));
        g_flingPushUntil = 0;
    }
}
static atomic_uint g_held;               /* the held enemy (0: none) */
static uint32_t g_heldUnit;
static uint64_t g_heldRes;
static double g_until, g_nextLog, g_start;
static float g_mid;                      /* its body's middle over its root */
static int32_t g_hp0;
static atomic_uint g_hits, g_volHits;
static atomic_int g_finishing;
static uint64_t g_handRes;               /* the weapon in hand */

/* ---- her joints ---- */
typedef uint32_t (*NodeFn)(uint32_t unit, uint32_t name);
static NodeFn s_node;
static HfFn_UnitHasNode s_hasNode;
static uint32_t Murmur32(const char* str)
{
    const uint64_t m = UINT64_C(0xC6A4A7935BD1E995);
    size_t len = strlen(str), whole = len / 8 * 8;
    uint64_t h = (uint64_t)len * m;
    for (size_t i = 0; i < whole; i += 8)
    {
        uint64_t k;
        memcpy(&k, str + i, 8);
        k *= m; k ^= k >> 47; k *= m;
        h ^= k; h *= m;
    }
    if (whole != len)
    {
        uint64_t t = 0;
        memcpy(&t, str + whole, len - whole);
        h ^= t; h *= m;
    }
    h ^= h >> 47; h *= m; h ^= h >> 47;
    return (uint32_t)(h >> 32);
}
static uint32_t MyUnit(void)
{
    uint8_t d[24];
    uint32_t me = atomic_load(&g_avatar);
    return me && Descriptor(me, d) && Quad(d) == AVATAR ? Word(d + 12) : 0;
}
static int Hand(float out[3])
{
    static uint32_t unit;
    static int32_t node = -1;
    uint32_t u = MyUnit();
    if (!u || !s_node || !s_hasNode) return 0;
    if (u != unit)
    {
        uint32_t h = Murmur32("attach_hand_l");
        unit = u;
        node = s_hasNode(u, h) ? (int32_t)s_node(u, h) : -1;
        Log("your left hand: joint %d", (int)node);
    }
    return node >= 0 && UnitNode(u, (uint32_t)node, out);
}

/* ---- the freeze: Mostima's slow hooks, for one enemy at speed 0 ---- */
typedef uint64_t (*AsmUpdateFn)(void* machine, float dt, void* job);
typedef uint64_t (*AsmAfterFn)(void* machine, float dt);
typedef void* (*UnitPtrFn)(uint32_t id);
typedef void (*AbilityUpdateFn)(void* mgr, float dt);
static AsmUpdateFn o_asmUpdate;
static AsmAfterFn o_asmAfter;
static AbilityUpdateFn o_abilityUpdate;
static UnitPtrFn g_unitPtr;
static int g_animReady, g_abilityReady;
static void* _Atomic g_frozenAsm;
static atomic_uint g_frozenEnt, g_frozenPrev;
static atomic_uint g_animFrozen, g_abilFrozen;
static uint64_t DAsmUpdate(void* m, float dt, void* job)
{
    if (m && m == atomic_load_explicit(&g_frozenAsm, memory_order_relaxed)) { dt = 0; atomic_fetch_add_explicit(&g_animFrozen, 1, memory_order_relaxed); }
    return o_asmUpdate(m, dt, job);
}
static uint64_t DAsmAfter(void* m, float dt)
{
    if (m && m == atomic_load_explicit(&g_frozenAsm, memory_order_relaxed)) dt = 0;
    return o_asmAfter(m, dt);
}
static void AbilitySpeed(uintptr_t mgr, uint32_t e, float speed)
{
    uint32_t idx, count = 0;
    uintptr_t recs = Pointer(mgr + 0x38);
    uint8_t r[0x14];
    if (!recs || !ReadAt(mgr + 0xC, &count, 4) || !Lookup(mgr + 0x18, e, 1u << 20, &idx) || idx >= count) return;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, r, sizeof r) || !r[0x10] || !AddressOk(rec + 0xC, 4) || *(float*)(r + 0xC) == speed) return;
    *(volatile float*)(rec + 0xC) = speed;
    if (speed < 1) atomic_fetch_add_explicit(&g_abilFrozen, 1, memory_order_relaxed);
}
static void DAbilityUpdate(void* mgr, float dt)
{
    uint32_t now = atomic_load_explicit(&g_frozenEnt, memory_order_relaxed), was = atomic_load_explicit(&g_frozenPrev, memory_order_relaxed);
    if (was && was != now) AbilitySpeed((uintptr_t)mgr, was, 1.0f);
    if (now) AbilitySpeed((uintptr_t)mgr, now, 0.0f);
    atomic_store_explicit(&g_frozenPrev, now, memory_order_relaxed);
    o_abilityUpdate(mgr, dt);
}
static void FreezeInstall(void)
{
    if (hf->code_matches(exe + 0x5530C0, "48 8b c4 4c 89 40 18 55 41 54 48 8d a8 28 ff ff ff 48 81 ec c8 01 00 00") &&
        hf->code_matches(exe + 0x54DAC0, "48 8b c4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8d a8 b8 f7 ff ff") &&
        hf->code_matches(exe + 0x9D8C0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b 35 ?? ?? ?? ?? 8b d9 48 8d 8e d0 00 00 00 ff 15") &&
        !hf->hook(self, exe + 0x5530C0, (void*)DAsmUpdate, (void**)&o_asmUpdate) && !hf->hook(self, exe + 0x54DAC0, (void*)DAsmAfter, (void**)&o_asmAfter))
    {
        g_unitPtr = (UnitPtrFn)(exe + 0x9D8C0);
        g_animReady = 1;
    }
    if (hf->code_matches(game + 0x7C8840, "40 55 41 55 48 8d ac 24 48 ff ff ff 48 81 ec b8 01 00 00") &&
        hf->code_matches(game + 0x7C8921, "49 8b 7d 38 8b c8 49 8b 45 30 48 69 d9 e0 00 00 00 4c 8b 3c c8 80 7c 3b 10 00") &&
        !hf->hook(self, game + 0x7C8840, (void*)DAbilityUpdate, (void**)&o_abilityUpdate))
        g_abilityReady = 1;
    Log("the freeze: its animation %s, its abilities %s", g_animReady ? "ready" : "off (not the reviewed code)", g_abilityReady ? "ready" : "off (not the reviewed code)");
}
static void Freeze(uint32_t e, uint32_t unit, int on)
{
    void* m = NULL;
    if (on && g_animReady && unit)
    {
        uintptr_t u = (uintptr_t)g_unitPtr(unit);
        if (AddressOk(u, 0x180)) m = (void*)Pointer(u + 0x178);
    }
    atomic_store(&g_frozenAsm, m);
    atomic_store(&g_frozenEnt, on && g_abilityReady ? e : 0);
}

/* ---- the hit volume: the Hitbox Probe's (a copy of the Saber's, on her) ---- */
typedef uint8_t (*StartFn)(void* unused, uint32_t entity, const void* tmpl);
typedef void (*StopFn)(void* unused, uint32_t entity, const void* tmpl);
static StartFn s_vStart;
static StopFn s_vStop;
static uint8_t g_vol[VOLUME_SIZE];
static uint32_t g_volOn;
static int VolumeReady(void)
{
    static int ready;
    if (ready) return ready > 0;
    ready = -1;
    if (!hf->code_matches(game + 0x7D38D0, "48 89 5C 24 10 48 89 7C 24 18 55 41 56 41 57 48 8D AC 24 40 FC FF FF 48 81 EC C0 04 00 00 4C 8B 15 3B") ||
        !hf->code_matches(game + 0x7D3C50, "4C 8B DC 55 53 56 57 49 8D AB E8 FB FF FF 48 81 EC F8 04 00 00") || !ReadAt(game + SABER_VOLUME, g_vol, sizeof g_vol))
    {
        Log("the hit volume: off (not the reviewed code)");
        return 0;
    }
    s_vStart = (StartFn)(game + 0x7D38D0);
    s_vStop = (StopFn)(game + 0x7D3C50);
    uint32_t id = VOLUME_ID;
    memcpy(g_vol, &id, 4);
    for (int i = 0; i < 3; i++) { float s; memcpy(&s, g_vol + 0x28 + 4 * i, 4); s *= VOLUME_SCALE; memcpy(g_vol + 0x28 + 4 * i, &s, 4); }
    float rep = 0.1f;
    memcpy(g_vol + 0xAC, &rep, 4);
    ready = 1;
    return 1;
}
static void VolumeOn(uint32_t me)
{
    if (!VolumeReady() || !me) return;
    uint8_t r = s_vStart(NULL, me, g_vol);
    g_volOn = r ? me : 0;
    Log("  the saw's hit volume: %s", r ? "on" : "refused");
}
static void VolumeOff(void)
{
    if (!g_volOn) return;
    s_vStop(NULL, g_volOn, g_vol);
    g_volOn = 0;
}

/* The game's own way to send an animation event (the Dodge Probe's) */
typedef void (*AnimEventFn)(void* mgr, uint32_t entity, uint32_t event, uint8_t flag, uint32_t one);
static void SendAnim(uint32_t entity, uint32_t event)
{
    static AnimEventFn anim;
    if (!anim && hf->code_matches(game + 0x808810, "48 89 5C 24 18 56 57 41 57 48 83 EC 20 3B 15")) anim = (AnimEventFn)(game + 0x808810);
    void* mgr = (void*)Pointer(game + 0x3326DE8);
    if (anim && mgr) anim(mgr, entity, event, 0, 1);
}

static float g_heldLast[3];
static float GroundUnder(float x, float y, float z, uint32_t skipEntity)
{
    float from[3] = {x, y, z}, down[3] = {0, 0, -1};
    int bodies = g_rayBodies;
    g_rayBodies = 1;
    float d = RayWith(UnitOf(skipEntity), from, down, 4.0f, 0, 0x80000009u, NULL);
    g_rayBodies = bodies;
    return d >= 0 && d <= 4.0f ? z - d : NAN;
}
/* ---- the grab ---- */
static void Release(const char* why)
{
    uint32_t e = atomic_load(&g_held);
    if (!e) return;
    int32_t hp = -1;
    uint32_t life = 0;
    HealthOf(e, &hp, &life);
    if (atomic_load(&g_mode) == 3 && Alive(e))
    {
        float me[3], aim[3];
        if (PlayerPose(me, aim))
        {
            float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
            g_flingDir[0] = h > 0.01f ? aim[0] / h : 1;
            g_flingDir[1] = h > 0.01f ? aim[1] / h : 0;
            memcpy(g_flingFrom, me, sizeof g_flingFrom);
        }
        memcpy(g_flingStart, g_heldLast, sizeof g_flingStart);
        /* short of the first wall on the way (knee height) */
        uint32_t wid = 0;
        if (WorldId(&wid))
        {
            float from[3] = {g_flingStart[0], g_flingStart[1], g_flingStart[2] + 0.5f}, dir[3] = {g_flingDir[0], g_flingDir[1], 0};
            float wall = RayWith(UnitOf(e), from, dir, FLING_DIST + 0.5f, 0, 0x80000009u, NULL);
            g_flingLen = wall >= 0 && wall < FLING_DIST + 0.5f ? fmaxf(0, wall - 0.6f) : FLING_DIST;
        }
        else g_flingLen = FLING_DIST;
        g_flingPushUntil = g_now + FLING_TIME;
        g_flingFrames = 0;
        atomic_store(&g_fling, e);
        atomic_store(&g_flingUntilMs, GetTickCount64() + 1500);
        Log("  flung: %.0f m ahead and %.1f up over %.1f s; its hits in 1.5 s knock it down", (double)FLING_DIST, (double)FLING_HEIGHT, FLING_TIME);
    }
    if (Alive(e) && g_setPosition && Walks(e) && QueryIdle() && atomic_load(&g_mode) != 3)
    {
        float gz = GroundUnder(g_heldLast[0], g_heldLast[1], g_heldLast[2] + 1.5f, e), p[3] = {g_heldLast[0], g_heldLast[1], g_heldLast[2]};
        if (isfinite(gz)) p[2] = gz + 0.05f;
        g_setPosition(NULL, e, p);
        Log("  set down on the ground (%.2f m under where it was held)", (double)(g_heldLast[2] - p[2]));
    }
    Freeze(0, 0, 0);
    VolumeOff();
    NoCollide(0, 0);
    atomic_store(&g_held, 0);
    Log("RELEASED (%s) after %.2f s: %u hits on it, health %d of %d at the grab, %s; the volume hit %u times in all; frozen: animation %u frames, abilities %u; knocked down %u of the hits on it; contacts with you dropped %u",
        why, g_now - g_start, atomic_load(&g_hits), hp, g_hp0, Alive(e) ? "alive" : "dead", atomic_load(&g_volHits),
        atomic_exchange(&g_animFrozen, 0), atomic_exchange(&g_abilFrozen, 0), atomic_exchange(&g_knocked, 0), atomic_exchange(&g_ncDropped, 0));
}
static void Grab(void)
{
    float me[3], aim[3];
    if (atomic_load(&g_held)) { Release("Ctrl+Shift+U again"); return; }
    if (!PlayerPose(me, aim)) { Log("grab: you are not known yet (fire a shot or respawn)"); return; }
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (h < 0.01f) return;
    float fx = aim[0] / h, fy = aim[1] / h, best = REACH * REACH + 1;
    uint32_t pick = 0;
    uint64_t pickRes = 0;
    int seen = 0;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        float p[3];
        if (!e || ResOf(e) != g_foeRes[k] || !Alive(e) || !EntityPos(e, p)) continue;
        float dx = p[0] - me[0], dy = p[1] - me[1], dz = p[2] - me[2], d2 = dx * dx + dy * dy;
        if (d2 > REACH * REACH || fabsf(dz) > 2.5f) continue;
        seen++;
        float n = sqrtf(d2);
        if (n > 0.3f && (dx * fx + dy * fy) / n < 0.5f) continue;   /* not in front (60 degrees each side) */
        if (d2 < best) { best = d2; pick = e; pickRes = g_foeRes[k]; }
    }
    if (!pick) { Log("grab: no enemy within %.1f m in front of you (%d near you in any direction)", (double)REACH, seen); return; }
    float root[3], off[3] = {0, 0, 1};
    g_heldUnit = UnitOf(pick);
    g_heldRes = pickRes;
    EntityPos(pick, root);
    BodyOffset(g_heldUnit, root, off);
    g_mid = off[2];
    uint32_t life = 0;
    g_hp0 = -1;
    HealthOf(pick, &g_hp0, &life);
    atomic_store(&g_hits, 0);
    atomic_store(&g_volHits, 0);
    atomic_store(&g_finishing, 0);
    g_start = g_now;
    g_until = g_now + HOLD;
    g_nextLog = g_now;
    int mode = atomic_load(&g_mode);
    atomic_store(&g_held, pick);
    if (mode == 1 || mode == 3) Freeze(pick, g_heldUnit, 1);
    NoCollide(MyUnit(), g_heldUnit);   /* 0.2.3 (Yui: its body seemed to shove her about): it and she no longer collide */
    Log("GRAB: entity %u (%016llx), %.1f m away, health %d, its middle %.2f m over its root, %s; walks %d; held: %s", pick, (unsigned long long)pickRes,
        (double)sqrtf(best), g_hp0, (double)g_mid, UnitTop(g_heldUnit, root) > 2.5f ? "a big one" : "small or medium", Walks(pick),
        kModes[mode]);
    uint32_t meE = atomic_load(&g_avatar);
    VolumeOn(meE);
    if (g_handRes == HF_ENTITY_CQC9_DEFOLIATION_TOOL) { SendAnim(meE, EV_SAW_A1); SendAnim(meE, EV_SAW_A2); Log("  the chainsaw's swing A sent to your body"); }
}
static void HoldFrame(void)
{
    uint32_t e = atomic_load(&g_held);
    if (!e) return;
    if (!g_alive) { Release("you are down"); return; }
    if (!Alive(e)) { Release("it died"); return; }
    if (g_now >= g_until) { Release("its time is up"); return; }
    if (g_now >= g_until - 0.25) atomic_store(&g_finishing, 1);
    float hand[3], me[3], aim[3], want[3], at[3];
    if (!Hand(hand) || !PlayerPose(me, aim)) { Release("your hand is not found"); return; }
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    float fx = h > 0.01f ? aim[0] / h : 0, fy = h > 0.01f ? aim[1] / h : 0;
    want[0] = hand[0] + fx * AHEAD;
    want[1] = hand[1] + fy * AHEAD;
    want[2] = hand[2] - g_mid;
    /* 0.2.4 (Yui: one that lives sinks into the ground): never under the ground where it is held */
    float gz = GroundUnder(want[0], want[1], hand[2] + 0.5f, e);
    if (isfinite(gz) && want[2] < gz) want[2] = gz;
    memcpy(g_heldLast, want, sizeof want);
    static const float zero[3] = {0, 0, 0};
    int walks = Walks(e);
    if (g_setPosition && g_setVelocity && walks && QueryIdle())
    {
        g_setVelocity(NULL, e, zero);
        g_setPosition(NULL, e, want);
    }
    if (g_now >= g_nextLog && EntityPos(e, at))
    {
        int32_t hp = -1;
        uint32_t life = 0;
        HealthOf(e, &hp, &life);
        Log("  t+%.1f: wanted %.2f %.2f %.2f, it is at %.2f %.2f %.2f (%.2f m apart), hand %.2f m over your feet; walks %d, health %d", g_now - g_start,
            (double)want[0], (double)want[1], (double)want[2], (double)at[0], (double)at[1], (double)at[2], (double)sqrtf(Dist2(want, at)),
            (double)(hand[2] - me[2]), walks, hp);
        g_nextLog = g_now + 0.1;
    }
}


/* ---- 0.2.0: the knockdown flag (the hit result's +0x1E, Primed Sure Footed's, set here instead of cleared) on hits on
 * the held enemy (mode 2) or the one just flung (mode 3); its push (+0x10) and stagger (+0x0C) logged ---- */
static void HitAfter(KbHitCall* c)
{
    uint8_t h[HIT_SIZE], r[RESULT_SIZE];
    if (!c->out || !ReadAt((uintptr_t)c->hit, h, sizeof h) || !ReadAt((uintptr_t)c->out, r, sizeof r)) return;
    uint32_t target = Word(h + 0x20), held = atomic_load(&g_held), flung = atomic_load(&g_fling);
    int mode = atomic_load(&g_mode), knock = 0;
    if (held && target == held && mode == 2) knock = 1;
    if (flung && target == flung && GetTickCount64() < atomic_load(&g_flingUntilMs)) knock = 2;
    if (!knock) return;
    float stagger, push;
    memcpy(&stagger, r + 0x0C, 4);
    memcpy(&push, r + 0x10, 4);
    ((uint8_t*)c->out)[0x1E] = 1;
    atomic_fetch_add(&g_knocked, 1);
    if (atomic_fetch_add(&g_knockSeen, 1) < 30)
        Log("  knockdown set on a hit on %s (kind %u, %s): it was %u, stagger %.2f, push %.2f", knock == 1 ? "the held one" : "the flung one", Word(h),
            c->kind == KB_HIT_CALC ? "calculation" : "explosion", r[0x1E], (double)stagger, (double)push);
}

/* ---- hits ---- */
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    HfDamagePreEvent* ev = (HfDamagePreEvent*)(void*)info;
    HfDamageEvent* d = &ev->damage;
    uint32_t held = atomic_load(&g_held), me = atomic_load(&g_avatar);
    if (!held || ev->cancel || !me || d->target == me) return;
    if (!MineHit(d)) return;
    atomic_fetch_add(&g_volHits, 1);
    if (d->target != held) return;
    if (atomic_load(&g_mode) == 3)
    {
        /* 0.2.5: the one to fling is spared while held (0.2.4's all died to her swings before they could be flung) */
        ev->cancel = 1;
        unsigned n = atomic_fetch_add(&g_hits, 1);
        if (n < 6) Log("  hit on it spared (to be flung): kind %u, %d", d->kind, d->amount);
        return;
    }
    int32_t was = d->amount, hp = -1;
    uint32_t life = 0;
    d->amount = (int32_t)(DAMAGE / HOLD * 0.1);
    if (atomic_load(&g_finishing) && HealthOf(held, &hp, &life) && hp > 0 && hp <= KILL_CAP) d->amount = hp + 1;
    unsigned n = atomic_fetch_add(&g_hits, 1);
    if (n < 24) Log("  hit on it: kind %u, %d -> %d", d->kind, was, d->amount);
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR && FoeKind(s->resource)) AddFoe(s->entity, s->resource);
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    DropFoe(((const HfKillEvent*)info)->victim);
}
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (info->kind == HF_ON_PLAYER_SPAWN) { if (p->entity) atomic_store(&g_avatar, p->entity); g_alive = 1; }
    else g_alive = 0;
}
static void OnHeld(HfMod* mod, const HfEventInfo* info, void* user)
{
    OnWeapon(mod, info, user);
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar == atomic_load(&g_avatar)) { g_handRes = w->entity ? w->resource : 0; g_alive = 1; }
}

static int KeyDown(int vk) { return Focused() && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000) && (GetAsyncKeyState(vk) & 0x8000); }
static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static int prevG, prevH;
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    if (!game) return;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission)
    {
        Release("the mission changed");
        g_inMission = inMission;
        memset(g_foe, 0, sizeof g_foe);
        memset(g_foeRes, 0, sizeof g_foeRes);
    }
    if (!g_inMission) return;
    int g = KeyDown('U'), h = KeyDown('I');
    /* 0.2.2: a key for each test (the cycling on I was lost track of twice: every grab landed in mode 0 or 1) */
    if (g && !prevG) { atomic_store(&g_mode, 2); Log("Ctrl+Shift+U: grab, %s", kModes[2]); Grab(); }
    if (h && !prevH) { atomic_store(&g_mode, 3); Log("Ctrl+Shift+I: grab, %s", kModes[3]); Grab(); }
    prevG = g;
    prevH = h;
    HoldFrame();
    FlingFrame();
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
    /* 0.2.7: no hit hook (the hit calculation takes 16 mods at most: this probe and Blaze put Primed Sure Footed over it).
     * The knockdown on the held or flung one is gone with it (bots have no ragdoll). */
    (void)HitAfter;
    NoCollideInstall();
    FreezeInstall();
    s_node = (NodeFn)hf_fn_UnitNode(self);
    s_hasNode = hf_fn_UnitHasNode(self);
    if (!s_hasNode && hf->code_matches(x + 0x1FE590, "40 53 48 83 EC 20 8B DA E8 23 F3 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10")) s_hasNode = (HfFn_UnitHasNode)(x + 0x1FE590);
    if (!s_node && hf->code_matches(x + 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 D3 F2 E9 FF 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44")) s_node = (NodeFn)(x + 0x1FE5E0);
    VolumeReady();
    Log("ready: place %s, hand %s; in a mission, Ctrl+Shift+U grabs the enemy in front of you and ragdolls it in your hand, Ctrl+Shift+I grabs it and flings it when let go",
        g_setPosition && g_setVelocity ? "ready" : "OFF", s_node && s_hasNode ? "ready" : "OFF");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Grab Probe " VERSION ": hold an enemy at your left hand while it is sawn (research for Blaze)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) || !api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) ||
        !api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) || !api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) ||
        !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) || !api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) ||
        !api->on_game_thread(mod, Tick, NULL))
        Log("events or the game thread are unavailable");
    return 0;
}
