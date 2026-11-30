/* Slow Probe (research, for Mostima): enemies slowed, not stopped, by holding them in pulses.
 *
 * Mostima's X and C slow enemies (a 70% slow; her passive 15%). The freeze we have holds an enemy fully: W's King of
 * Hearts and the Time Stop Probe switch its animation state machine off (the pose: the Lua half, hud-src/addon.lua) and
 * keep it where it stands (the warp setter, its velocity zeroed). This holds them in pulses instead: within each pulse
 * (100 ms) an enemy is held for its first 70% and let go for the rest, so it should move at about 30% of its speed. The
 * question is how that looks up close (a stutter?) and whether the measured speed follows the share.
 *
 * In a mission (solo or host):
 *   Numpad 4  the zone on or off: 25 x 25 m in front of you (as you face when it is turned on, kept there); enemies in it
 *             are held in pulses, and let go a second after they leave it
 *   Numpad 5  the share held: 70, 50, 90%
 *   Numpad 6  the pulse: 100, 200, 50 ms
 *   Numpad 7  what is held: A pose and place, B place only, C pose only, D nothing (the stagger alone)
 *   Numpad 9  as an enemy is caught, once: the game's hit reaction at stagger 30, 60 or 100, the ability interrupt
 *             alone, or nothing
 *   Numpad 1  that stagger now, to every enemy held (to see it again on enemies already caught)
 *   Numpad 3  the animation and ability slow on or off (on: held enemies' animation and abilities play at
 *             (1 - share) speed)
 * Every 2 s the log gives the held enemies' mean speed (and, before the zone, the same enemies' speed for comparison).
 *
 * 0.1.0 (played 2026-11-30): Yui saw no slowing. The zone kept where it was turned on took nobody twice (he had turned);
 *   later 5 held, pose switches far fewer than the pulse asks, 3 pins in 2 s.
 * 0.2.2 (0.2.1 played: the animation slows, but they attack and use abilities at full rate; research 2026-11-30):
 *   abilities slowed too. game.dll's AbilityManager update 0x7C8840(manager = world+0xEEF870, dt) advances each
 *   running ability (records of 0xE0 bytes at *(+0x38), count +0xC; the entity -> index map at +0x18): elapsed +8 +=
 *   dt * speed +0xC, then every 60 Hz tick crossed; +0x10 running, +0x11 paused, +0 the ability id. Every ability
 *   starts at speed 1.0 (StartAbility 0x7CAF40). Hooked: before each update a held enemy's running ability gets speed
 *   (1 - share), and an enemy let go gets 1.0 back. The held enemies go to the hook through an atomic list. Their AI's
 *   decisions still run on the game's clock (not slowed here).
 * 0.2.1 (research, 2026-11-30: no per-unit animation speed exists; every unit's state machine is advanced with the
 *   world's dt): the animation slow. helldivers2.exe 0x5530C0(state machine instance, dt, job) advances one unit's
 *   animation state machine (state times, crossfades, and its AnimationPlayer's clips through 0x55EAF0 with the same
 *   dt), called with 0x54DAC0(instance, dt) by the animation job kernel 0x554570 on the engine's job threads. Both are
 *   hooked: for a held enemy's instance the dt is scaled to (1 - share). The instances are found on the game thread
 *   each frame: the engine's unit lookup 0x9D8C0(unit id) (the unit table *(exe+0x1A100F0), under its lock) gives the
 *   Unit, its instance at +0x178; they go into a set the hooks only compare against (never read through), so a
 *   unit dying mid-frame is harmless. While it is on, the Lua half leaves move_speed alone (state.pad = 1). A pose held
 *   by the state machine switched off (modes A, C) is not slowed by it: use mode B.
 * 0.2.0 (0.1.9 played, bugs: their graphs have only move_speed, turn_speed, move_angle): the Lua half scales a held
 *   enemy's move_speed and turn_speed to (1 - share) every frame, so its walk cycle keeps pace with the slowed movement
 *   (best with mode B), and logs whether the game writes them again each frame.
 * 0.1.9 (Yui: the animation speed was researched before: JumpTest found the Helldiver's attack_speed, the playback
 *   speed Ascalon's melee sets): the Lua half logs which of ~40 animation variable names each enemy type held has, and
 *   sets its playback-speed ones to (1 - share) while held (with mode B: slower movement and animation).
 * 0.1.8 (0.1.7 crashed too, just after the first frame of the dump; what it read: the animation state is 23 whole
 *   numbers, no time in it, and Unit has no update_animations): no dump.
 * 0.1.7 (0.1.6 crashed the game at the first dump: the Lua half's animation_layer_info(unit, 0), layer 0 read as
 *   index -1): the dump reads animation_get_state only.
 * 0.1.6 (Yui: at a 70% hold the animation plays at normal speed, only the movement slows): the Lua half logs, for the
 *   first 3 enemies held, 8 frames of their animation state (Unit.animation_get_state, animation_layer_info).
 * 0.1.5 (0.1.4 played: the game takes the hit reaction, flag 8 right after every call, but mode D saw one stagger at
 *   100 and four interrupts, as only newly caught enemies get one): Numpad 1 gives the Numpad 9 stagger to every held
 *   enemy at once.
 * 0.1.4 (0.1.3 played: nothing seen from Numpad 9): mode D holds nothing, so a stagger can be seen on its own (in A
 *   and C the pose hold may freeze the reaction as it starts); and the log says, of the enemies given a hit reaction, how
 *   many have no HitReact record, how many are not ready for one (its flag 1 off), already reacting (flag 8), and how
 *   many are reacting right after the call (flag 8 set: the game took it). The record: the manager's table at +0x20
 *   (entity -> index), records of 20 bytes at *(+0x50), flags at +0xC (as 0x942A40 reads them).
 * 0.1.3 (0.1.2 played: the stun status did nothing to see, breach calls went on): the stun status is not a stagger. A
 *   stagger is the game's hit reaction, 0x941A20(the HitReact manager *(game+0x3326490), entity, &direction, stagger,
 *   0, hit entity), called by the combat queue's drain at 0x12A75BD for a local enemy; it picks the enemy's strongest
 *   reaction at or under the stagger and plays it, and a reaction so marked interrupts the enemy's ability through
 *   0x7CB610(*(game+0x3326640), entity, 2, 1) (as 0x941FBF calls it). Both called here on the game thread, checked
 *   against the reviewed bytes (build 25480438).
 * 0.1.2 (Yui: mode A slowed them about 75% but they jitter in place; his idea: stagger them first, so a breach call or a
 *   shot is interrupted before the hold): Numpad 9, a stun status once as each enemy is caught (small by default).
 * 0.1.1: the zone follows her (where she stands and faces, every quarter second, as Mostima's X would); the log says
 *   how many held enemies can be kept in place (a navigation record, this machine's) and the Lua half how many switches
 *   failed and how often it saw the pulse change.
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

#define VERSION "0.2.2"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"

#define TARGETS 48
static const float kShare[3] = {0.7f, 0.5f, 0.9f};
static const float kPulse[3] = {0.1f, 0.2f, 0.05f};
static const char* const kMode[4] = {"A (pose and place)", "B (place only)", "C (pose only)", "D (nothing held: the stagger alone)"};
static int g_share, g_pulse, g_mode, g_zone, g_stagger;
static const int kStagger[3] = {30, 60, 100};
static const char* const kStaggerName[5] = {"hit reaction 30", "hit reaction 60", "hit reaction 100", "interrupt only", "none"};
static unsigned g_staggers, g_rxNone, g_rxNotReady, g_rxAlready, g_rxTook, g_rxNot;
typedef void (*ReactFn)(void* mgr, uint32_t entity, const float* dir, int stagger, uint8_t flag, uint32_t hitEntity);
typedef void (*InterruptFn)(void* mgr, uint32_t entity, int a, int b);
static ReactFn g_react;
static InterruptFn g_interrupt;
static float g_zoneAt[3], g_zoneFwd[2];

typedef struct Held { uint32_t entity, unit; float pos[3], last[3]; double until, since; float moved, movedFree; } Held;
static Held g_held[TARGETS];

/* the Lua half's view: the held enemies and whether their pose is held this frame */
typedef struct STarget { uint32_t entity, unit; uint64_t object; float pos[3]; } STarget;
typedef struct SState
{
    uint32_t version, seq, count, pose_hold, rare_max, in_mission;
    uint32_t player_unit, pad;
    uint64_t player_object;
    float player_pos[3], share;
    STarget t[TARGETS];
} SState;
static SState g_state = {.version = 1, .rare_max = 6};
HF_MOD_EXPORT SState* slow_state(void) { return &g_state; }
HF_MOD_EXPORT int slow_log(unsigned version, const char* text)
{
    static unsigned lines;
    if (version != 1 || !text) return 0;
    if (lines++ < 3000) Log("[lua] %.480s", text);
    return 1;
}

static void Publish(void)
{
    uint8_t d[24];
    float me[3];
    uint32_t n = 0, avatar = atomic_load(&g_avatar);
    for (int k = 0; k < TARGETS; k++)
    {
        const Held* h = &g_held[k];
        if (!h->entity) continue;
        STarget* t = &g_state.t[n++];
        t->entity = h->entity; t->unit = h->unit; t->object = UnitObject(h->unit); memcpy(t->pos, h->last, 12);
    }
    if (Descriptor(avatar, d) && PlayerPose(me, NULL))
    {
        g_state.player_unit = Word(d + 12);
        g_state.player_object = UnitObject(g_state.player_unit);
        memcpy(g_state.player_pos, me, 12);
    }
    g_state.count = n;
    g_state.seq++;
}

/* inside the zone: its own frame (forward, side) from where it was turned on */
static int InZone(const float p[3])
{
    float dx = p[0] - g_zoneAt[0], dy = p[1] - g_zoneAt[1];
    float f = dx * g_zoneFwd[0] + dy * g_zoneFwd[1], s = -dx * g_zoneFwd[1] + dy * g_zoneFwd[0];
    return f >= 0 && f <= 25 && fabsf(s) <= 12.5f && fabsf(p[2] - g_zoneAt[2]) < 15;
}
/* 0.2.1: the animation slow (see the top) */
typedef uint64_t (*AsmUpdateFn)(void* machine, float dt, void* job);
typedef uint64_t (*AsmAfterFn)(void* machine, float dt);
typedef void* (*UnitPtrFn)(uint32_t id);
static AsmUpdateFn o_asmUpdate;
static AsmAfterFn o_asmAfter;
static UnitPtrFn g_unitPtr;
static int g_animOn = 1, g_animReady;
static void* _Atomic g_slowSet[TARGETS];
static _Atomic float g_animScale = 1.0f;
static _Atomic unsigned g_seenUpdate, g_seenAfter;
static unsigned g_setCount;
/* 0.2.2: the ability slow */
typedef void (*AbilityUpdateFn)(void* mgr, float dt);
static AbilityUpdateFn o_abilityUpdate;
static int g_abilityReady;
static _Atomic uint32_t g_slowEnt[TARGETS];
static uint32_t g_prevEnt[TARGETS];
static _Atomic unsigned g_abilitySlowed, g_abilityRestored;
#define ABIL_IDS 16
static _Atomic uint32_t g_abilId[ABIL_IDS], g_abilCount[ABIL_IDS];
static void AbilityNote(uint32_t id)
{
    for (int i = 0; i < ABIL_IDS; i++)
    {
        uint32_t v = atomic_load_explicit(&g_abilId[i], memory_order_relaxed);
        if (v == id) { atomic_fetch_add_explicit(&g_abilCount[i], 1, memory_order_relaxed); return; }
        if (!v) { atomic_store_explicit(&g_abilId[i], id, memory_order_relaxed); atomic_fetch_add_explicit(&g_abilCount[i], 1, memory_order_relaxed); return; }
    }
}
static void AbilitySpeed(uintptr_t mgr, uint32_t e, float speed, int note)
{
    uint32_t idx, count = 0;
    uintptr_t recs = Pointer(mgr + 0x38);
    uint8_t r[0x14];
    if (!recs || !ReadAt(mgr + 0xC, &count, 4) || !Lookup(mgr + 0x18, e, 1u << 20, &idx) || idx >= count) return;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, r, sizeof r) || !r[0x10] || !AddressOk(rec + 0xC, 4)) return;
    if (*(float*)(r + 0xC) == speed) { if (note) AbilityNote(Word(r)); return; }
    *(volatile float*)(rec + 0xC) = speed;
    if (note) { atomic_fetch_add_explicit(&g_abilitySlowed, 1, memory_order_relaxed); AbilityNote(Word(r)); }
    else atomic_fetch_add_explicit(&g_abilityRestored, 1, memory_order_relaxed);
}
static void DAbilityUpdate(void* mgr, float dt)
{
    float speed = atomic_load_explicit(&g_animScale, memory_order_relaxed);
    uint32_t now[TARGETS];
    for (int k = 0; k < TARGETS; k++) now[k] = atomic_load_explicit(&g_slowEnt[k], memory_order_relaxed);
    for (int k = 0; k < TARGETS; k++)
    {
        uint32_t was = g_prevEnt[k];
        int still = 0;
        for (int j = 0; j < TARGETS && was && !still; j++) still = now[j] == was;
        if (was && !still) AbilitySpeed((uintptr_t)mgr, was, 1.0f, 0);
    }
    for (int k = 0; k < TARGETS; k++) { if (now[k]) AbilitySpeed((uintptr_t)mgr, now[k], speed, 1); g_prevEnt[k] = now[k]; }
    o_abilityUpdate(mgr, dt);
}
static int InSlowSet(void* m)
{
    if (!m) return 0;
    for (int k = 0; k < TARGETS; k++)
        if (atomic_load_explicit(&g_slowSet[k], memory_order_relaxed) == m) return 1;
    return 0;
}
static uint64_t DAsmUpdate(void* m, float dt, void* job)
{
    if (InSlowSet(m)) { dt *= atomic_load_explicit(&g_animScale, memory_order_relaxed); atomic_fetch_add_explicit(&g_seenUpdate, 1, memory_order_relaxed); }
    return o_asmUpdate(m, dt, job);
}
static uint64_t DAsmAfter(void* m, float dt)
{
    if (InSlowSet(m)) { dt *= atomic_load_explicit(&g_animScale, memory_order_relaxed); atomic_fetch_add_explicit(&g_seenAfter, 1, memory_order_relaxed); }
    return o_asmAfter(m, dt);
}
static void AnimInstall(void)
{
    if (!hf->code_matches(exe + 0x5530C0, "48 8b c4 4c 89 40 18 55 41 54 48 8d a8 28 ff ff ff 48 81 ec c8 01 00 00") ||
        !hf->code_matches(exe + 0x54DAC0, "48 8b c4 48 89 58 10 48 89 70 18 48 89 78 20 55 41 54 41 55 41 56 41 57 48 8d a8 b8 f7 ff ff") ||
        !hf->code_matches(exe + 0x5545A7, "0f 28 ce 48 8b 0c f1 e8 ?? ?? ?? ?? 48 8b 4f 18 0f 28 ce 48 8b 0c f1 e8") ||
        !hf->code_matches(exe + 0x9D8C0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 48 8b 35 ?? ?? ?? ?? 8b d9 48 8d 8e d0 00 00 00 ff 15"))
    { Log("animation slow off: the engine's animation update is not the reviewed code"); return; }
    g_unitPtr = (UnitPtrFn)(exe + 0x9D8C0);
    if (hf->hook(self, exe + 0x5530C0, (void*)DAsmUpdate, (void**)&o_asmUpdate) || hf->hook(self, exe + 0x54DAC0, (void*)DAsmAfter, (void**)&o_asmAfter))
    { Log("animation slow off: the engine's animation update could not be hooked"); return; }
    g_animReady = 1;
    Log("animation slow ready (Numpad 3 turns it off and on)");
    if (hf->code_matches(game + 0x7C8840, "40 55 41 55 48 8d ac 24 48 ff ff ff 48 81 ec b8 01 00 00") &&
        hf->code_matches(game + 0x7C8921, "49 8b 7d 38 8b c8 49 8b 45 30 48 69 d9 e0 00 00 00 4c 8b 3c c8 80 7c 3b 10 00") &&
        hf->code_matches(game + 0x7C894C, "f3 0f 10 74 3b 08 41 0f 28 c3 f3 0f 59 44 3b 0c f3 0f 58 c6 f3 0f 11 44 3b 08") &&
        !hf->hook(self, game + 0x7C8840, (void*)DAbilityUpdate, (void**)&o_abilityUpdate))
        g_abilityReady = 1;
    Log("ability slow %s", g_abilityReady ? "ready (with the animation slow, Numpad 3)" : "off: the ability update is not the reviewed code, or could not be hooked");
}
/* game thread, every frame: the held enemies' state machine instances into the set */
static void AnimSet(void)
{
    unsigned n = 0;
    atomic_store_explicit(&g_animScale, 1 - kShare[g_share], memory_order_relaxed);
    for (int k = 0; k < TARGETS; k++)
    {
        void* m = NULL;
        if (g_animReady && g_animOn && g_held[k].entity && g_held[k].unit)
        {
            uintptr_t u = (uintptr_t)g_unitPtr(g_held[k].unit);
            if (AddressOk(u, 0x180)) m = (void*)Pointer(u + 0x178);
        }
        if (m) n++;
        atomic_store_explicit(&g_slowSet[k], m, memory_order_relaxed);
        atomic_store_explicit(&g_slowEnt[k], g_abilityReady && g_animOn && g_held[k].entity ? g_held[k].entity : 0, memory_order_relaxed);
    }
    g_setCount = n;
    g_state.pad = (uint32_t)(g_animReady && g_animOn);
}
/* 0.1.4: an enemy's HitReact flags (1 ready, 8 reacting); 0 when it has no record */
static int ReactFlags(uintptr_t mgr, uint32_t e, uint32_t* flags)
{
    uint32_t idx;
    uintptr_t rec = Pointer(mgr + 0x50);
    uint8_t f[4];
    if (!rec || !Lookup(mgr + 0x20, e, 1u << 20, &idx) || idx > 1u << 20 || !ReadAt(rec + 20u * idx + 0xC, f, 4)) return 0;
    *flags = Word(f);
    return 1;
}
/* 0.1.3: the stagger as caught (game thread; the host's, as every enemy is offline) */
static void Stagger(uint32_t e, const float* p)
{
    if (g_stagger < 3)
    {
        void* mgr = (void*)Pointer(game + 0x3326490);
        if (!g_react || !mgr) return;
        float me[3], aim[3], dir[3] = {1, 0, 0};
        if (PlayerPose(me, aim))
        {
            float dx = p[0] - me[0], dy = p[1] - me[1], h = sqrtf(dx * dx + dy * dy);
            if (h > 0.01f) { dir[0] = dx / h; dir[1] = dy / h; }
        }
        uint32_t before = 0, after = 0;
        if (!ReactFlags((uintptr_t)mgr, e, &before)) { g_rxNone++; g_staggers++; return; }
        if (!(before & 1)) g_rxNotReady++;
        else if (before & 8) g_rxAlready++;
        g_react(mgr, e, dir, kStagger[g_stagger], 0, e);
        if (ReactFlags((uintptr_t)mgr, e, &after) && (after & 8) && !(before & 8)) g_rxTook++;
        else if (before & 1 && !(before & 8)) g_rxNot++;
    }
    else
    {
        void* mgr = (void*)Pointer(game + 0x3326640);
        if (!g_interrupt || !mgr) return;
        g_interrupt(mgr, e, 2, 1);
    }
    g_staggers++;
}
static void Gather(void)
{
    static double next;
    if (g_now < next) return;
    next = g_now + 0.25;
    float me[3], aim[3];
    if (PlayerPose(me, aim))
    {
        float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
        memcpy(g_zoneAt, me, 12);
        if (h > 0.01f) { g_zoneFwd[0] = aim[0] / h; g_zoneFwd[1] = aim[1] / h; }
    }
    int changed = 0;
    for (unsigned i = 0; i < FOES; i++)
    {
        uint32_t e = g_foe[i];
        uint8_t d[24];
        float p[3];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !UnitNode(Word(d + 12), 0, p) || !InZone(p) || !Alive(e)) continue;
        int room = -1, have = 0;
        for (int k = 0; k < TARGETS; k++)
        {
            if (g_held[k].entity == e) { g_held[k].until = g_now + 1; have = 1; break; }
            if (!g_held[k].entity && room < 0) room = k;
        }
        if (have || room < 0) continue;
        Held* h = &g_held[room];
        memset(h, 0, sizeof *h);
        h->entity = e; h->unit = Word(d + 12); memcpy(h->pos, p, 12); memcpy(h->last, p, 12); h->until = g_now + 1; h->since = g_now;
        if (g_stagger < 4) Stagger(e, p);
        changed = 1;
    }
    if (changed) Publish();
}
/* the pulse: held for the first share of each pulse */
static int Holding(void)
{
    float pulse = kPulse[g_pulse];
    return fmod(g_now, pulse) < kShare[g_share] * pulse;
}
static unsigned g_pins, g_heldFrames, g_freeFrames, g_placeable, g_unplaceable;
static void HoldFrame(void)
{
    static const float zero[3] = {0, 0, 0};
    int hold = Holding(), changed = 0, idle = g_setPosition && QueryIdle();
    int place = g_mode == 0 || g_mode == 1, pose = g_mode == 0 || g_mode == 2;
    g_state.pose_hold = hold && pose;
    if (hold) g_heldFrames++; else g_freeFrames++;
    for (int k = 0; k < TARGETS; k++)
    {
        Held* h = &g_held[k];
        uint8_t d[24];
        float p[3];
        if (!h->entity) continue;
        if (g_now >= h->until || !Descriptor(h->entity, d) || Word(d + 12) != h->unit || !Alive(h->entity) || !UnitNode(h->unit, 0, p)) { h->entity = 0; changed = 1; continue; }
        float step = sqrtf(Dist2(p, h->last));
        if (step < 5) h->moved += step;
        memcpy(h->last, p, 12);
        /* the place: kept while held (only this machine's, only one with a navigation record: the warp setter crashed
         * on a rider and on a dead enemy); let go, it walks on from wherever it is */
        if (!place || !idle || !(Word(d + 20) & 1) || !Walks(h->entity)) { memcpy(h->pos, p, 12); if (place) g_unplaceable++; continue; }
        g_placeable++;
        if (hold)
        {
            g_setVelocity(NULL, h->entity, zero);
            if (Dist2(p, h->pos) > 0.02f * 0.02f) { g_setPosition(NULL, h->entity, h->pos); memcpy(h->last, h->pos, 12); g_pins++; }
        }
        else memcpy(h->pos, p, 12);
    }
    if (changed) Publish();
}
/* every 2 s: the held enemies' mean speed */
static void Report(void)
{
    static double next;
    if (g_now < next) return;
    next = g_now + 2;
    int n = 0;
    float sum = 0;
    for (int k = 0; k < TARGETS; k++) if (g_held[k].entity) { sum += g_held[k].moved / 2.0f; g_held[k].moved = 0; n++; }
    if (!g_zone && !n) return;
    Log("zone %s: %d held, mean speed %.2f m/s; share %.0f%%, pulse %.0f ms, mode %s, animation slow %s (%u instances; the engine's updates slowed %u + %u), stagger %s (%u given: no record %u, not ready %u, already reacting %u, reacting after %u, ready but not taken %u); %u pins, frames held %u / free %u; place kept %u, can't %u (enemy-frames)",
        g_zone ? "on" : "off", n, n ? sum / n : 0.0, kShare[g_share] * 100, kPulse[g_pulse] * 1000, kMode[g_mode], g_animReady ? (g_animOn ? "on" : "off") : "not ready", g_setCount, atomic_exchange(&g_seenUpdate, 0), atomic_exchange(&g_seenAfter, 0), kStaggerName[g_stagger], g_staggers, g_rxNone, g_rxNotReady, g_rxAlready, g_rxTook, g_rxNot, g_pins, g_heldFrames, g_freeFrames, g_placeable, g_unplaceable);
    g_staggers = g_rxNone = g_rxNotReady = g_rxAlready = g_rxTook = g_rxNot = 0;
    if (g_abilityReady)
    {
        char ids[400];
        int k = 0;
        ids[0] = 0;
        for (int i = 0; i < ABIL_IDS && k < (int)sizeof ids - 24; i++)
        {
            uint32_t id = atomic_exchange(&g_abilId[i], 0), c = atomic_exchange(&g_abilCount[i], 0);
            if (id) k += snprintf(ids + k, sizeof ids - k, " %u (x%u)", id, c);
        }
        unsigned sl = atomic_exchange(&g_abilitySlowed, 0), re = atomic_exchange(&g_abilityRestored, 0);
        if (sl || re || ids[0]) Log("abilities: %u slowed, %u given full speed back; held enemies' abilities running:%s", sl, re, ids[0] ? ids : " none");
    }
    g_pins = g_heldFrames = g_freeFrames = g_placeable = g_unplaceable = 0;
}
/* 0.1.0 baseline: with the zone off, the same reading on the enemies a zone would take (25 x 25 m ahead of you), so
 * there is a normal speed to compare with */
static void Baseline(void)
{
    static double next;
    static float last[FOES][3];
    static uint8_t have[FOES];
    if (g_zone || g_now < next) return;
    next = g_now + 2;
    float me[3], aim[3];
    if (!PlayerPose(me, aim)) return;
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (h < 0.01f) return;
    float at[3], fwd[2] = {aim[0] / h, aim[1] / h};
    memcpy(at, g_zoneAt, 12); float f0 = g_zoneFwd[0], f1 = g_zoneFwd[1];
    memcpy(g_zoneAt, me, 12); g_zoneFwd[0] = fwd[0]; g_zoneFwd[1] = fwd[1];
    int n = 0;
    float sum = 0;
    for (unsigned i = 0; i < FOES; i++)
    {
        uint32_t e = g_foe[i];
        uint8_t d[24];
        float p[3];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !UnitNode(Word(d + 12), 0, p)) { have[i] = 0; continue; }
        if (have[i] && InZone(p) && Dist2(p, last[i]) < 25 * 25) { sum += sqrtf(Dist2(p, last[i])) / 2.0f; n++; }
        memcpy(last[i], p, 12);
        have[i] = 1;
    }
    memcpy(g_zoneAt, at, 12); g_zoneFwd[0] = f0; g_zoneFwd[1] = f1;
    static unsigned told;
    if (n && told++ < 30) Log("baseline (zone off): %d enemies ahead, mean speed %.2f m/s", n, sum / n);
}
static void Release(const char* why)
{
    int n = 0;
    for (int k = 0; k < TARGETS; k++) if (g_held[k].entity) { g_held[k].entity = 0; n++; }
    g_state.pose_hold = 0;
    Publish();
    if (n) Log("let go of %d (%s)", n, why);
}

static void OnKill(HfMod* mod, const HfEventInfo* info, void* user) { DropFoe(((const HfKillEvent*)info)->victim); }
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
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[7];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    g_state.in_mission = (uint32_t)g_inMission;
    if (!g_inMission)
    {
        if (was) { Release("the mission is over"); g_zone = 0; memset(g_foe, 0, sizeof g_foe); }
        return;
    }
    int f = Focused();
    int k[7] = {f && (GetAsyncKeyState(VK_NUMPAD4) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD5) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD6) & 0x8000),
                f && (GetAsyncKeyState(VK_NUMPAD7) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD9) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD1) & 0x8000), f && (GetAsyncKeyState(VK_NUMPAD3) & 0x8000)};
    if (k[0] && !prev[0])
    {
        float me[3], aim[3];
        if (!g_zone && PlayerPose(me, aim))
        {
            float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
            memcpy(g_zoneAt, me, 12);
            g_zoneFwd[0] = h > 0.01f ? aim[0] / h : 1; g_zoneFwd[1] = h > 0.01f ? aim[1] / h : 0;
            g_zone = 1;
            Log("Numpad 4: the zone ON, 25 x 25 m ahead of you, following you (held %.0f%% of each %.0f ms, mode %s)", kShare[g_share] * 100, kPulse[g_pulse] * 1000, kMode[g_mode]);
        }
        else if (g_zone) { g_zone = 0; Release("Numpad 4: the zone OFF"); }
    }
    if (k[1] && !prev[1]) { g_share = (g_share + 1) % 3; Log("Numpad 5: held %.0f%% of each pulse (they should move at about %.0f%% of their speed)", kShare[g_share] * 100, (1 - kShare[g_share]) * 100); }
    if (k[2] && !prev[2]) { g_pulse = (g_pulse + 1) % 3; Log("Numpad 6: the pulse %.0f ms", kPulse[g_pulse] * 1000); }
    if (k[3] && !prev[3]) { g_mode = (g_mode + 1) % 4; Log("Numpad 7: mode %s%s", kMode[g_mode], g_zone ? "" : " (for the next zone)"); }
    if (k[6] && !prev[6]) { g_animOn = !g_animOn; Log("Numpad 3: the animation slow %s%s", g_animOn ? "ON" : "OFF", g_animReady ? "" : " (but it is not ready: see above)"); }
    if (k[5] && !prev[5])
    {
        int n = 0;
        if (g_stagger < 4)
            for (int j = 0; j < TARGETS; j++)
            {
                float p[3];
                if (g_held[j].entity && UnitNode(g_held[j].unit, 0, p)) { Stagger(g_held[j].entity, p); n++; }
            }
        Log("Numpad 1: %s to %d held", kStaggerName[g_stagger], n);
    }
    if (k[4] && !prev[4]) { g_stagger = (g_stagger + 1) % 5; Log("Numpad 9: stagger as caught: %s", kStaggerName[g_stagger]); }
    memcpy(prev, k, sizeof prev);
    g_state.share = kShare[g_share];
    if (g_zone) Gather();
    HoldFrame();
    AnimSet();
    Baseline();
    Report();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    AnimInstall();
    if (hf->code_matches(game + 0x941A20, "48 8b c4 44 89 48 20 4c 89 40 18 48 89 48 08 53 41 57 48 83 ec 78 3b 15 ?? ?? ?? ?? 8b da 4c 8b f9") &&
        hf->code_matches(game + 0x12A759C, "48 8b 0d ed ee 07 02"))
        g_react = (ReactFn)(game + 0x941A20);
    if (hf->code_matches(game + 0x7CB610, "44 89 4c 24 20 44 89 44 24 18 53 55 56 57 41 55 41 56 41 57 48 81 ec a0 00 00 00 33 f6 8b da 3b 15") &&
        hf->code_matches(game + 0x941FAC, "48 8b 0d 8d 46 9e 02 41 b9 01 00 00 00 8b d3 45 8d 41 01 e8"))
        g_interrupt = (InterruptFn)(game + 0x7CB610);
    Log("stagger: hit reaction %s, ability interrupt %s", g_react ? "ready" : "off (not the reviewed code)", g_interrupt ? "ready" : "off (not the reviewed code)");
    if (!g_setPosition || !g_setVelocity) Log("the warp setters are not the reviewed code: modes A and B won't keep enemies in place");
    Log("ready: in a mission, Numpad 4 the zone (25 x 25 m ahead), Numpad 5 the share held, Numpad 6 the pulse, Numpad 7 what is held, Numpad 9 the stagger as caught, Numpad 1 that stagger to all held now, Numpad 3 the animation slow");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Slow Probe " VERSION ": research for Mostima (enemies slowed by holding them in pulses)");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
