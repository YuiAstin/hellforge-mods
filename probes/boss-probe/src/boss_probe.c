/* Boss Probe (yui.boss-probe): research for a boss enemy built on the SEAF trooper (Hina, the Gehenna Prefect). Can a
 * mod spawn a SEAF trooper that fights for the enemy: shoots the Helldivers, is left alone by the enemies, and keeps
 * its side? Changes nothing else.
 *
 * 1.0.0, the hybrid: the boss is Hina (an entity copy of the SEAF on her own model and bones, the local "Hina Boss
 * Model" pack; a plain SEAF when the pack is off). The SEAF's AI keeps only its legs and eyes (path finding, targets,
 * its moves): in its menu its own fire and grenade weigh 0 beside her two attacks, its reactions stay refused, and
 * every animation is hers.
 *
 * 2.0.0, the mod's brain (Custom AI Probe's: its AI off, the mod drives it): with the brain on (at the start), the
 * SEAF's AiEnemy update is skipped for the boss and its behaviour set to an idle one; each frame the mod picks the
 * nearest of you and the enemies around, walks it to 12-20 m of its target (the navigation destination, others'
 * refused), turns it with its AI's own face step (0x7F10D0), and starts its barrage or grenade at the target when it
 * faces it and they are ready. Its guard (no stuns, staggers, pushes or going down) stays.
 *   Ctrl+Alt+M  the brain on or off (off: 1.0.3's hybrid; needs a fresh spawn)
 * 2.0.1: 2.0.0 barely moved her (1 m) and she never attacked (Yui): with her AI off nothing sets her walking speed,
 * and her facing never came within 25 degrees. The brain now sets her speed (4 m/s), turns her root straight at her
 * target when the face step has not turned her within 1.5 s, and logs its state every 2 s.
 * 2.0.2: 2.0.1's log: her facing read 180 degrees off every frame (the world rotation call gave nothing back), so she
 * never attacked; and with her destination set she moved 1.5 m in a minute: a SEAF walks by its walk animation, and
 * her state machine has none yet. Her facing is now read from her own joints (boss_aim, 2 m ahead of boss), and the
 * brain walks her itself: her velocity toward the goal at 4 m/s (straight there: walls are not avoided yet).
 *
 * 2.1.0, in the air (Yui: Hina flies, and holds still while she shoots, in her own game): with flight on (at the start)
 * she hovers 4 m over the ground. She glides to a spot 14 to 22 m from her target that it can be seen from, stops,
 * turns, fires one attack without moving, and glides on. No walk is needed. Her own entity starts on the idle behaviour
 * and takes the Watcher's component 318 (the movement record without a ground mode); refused, she is the walking one
 * lifted by the mod.
 * 2.1.1, from 2.1.0's log: she held her height to the centimetre, but never travelled and never turned, so she never
 * attacked. A unit off the ground in motion mode 4 has its input row zeroed and falls faster every frame: she is slid
 * instead and her falling speed cleared. Her turn goes through the game's rotation manager (0x61E440), which writes it
 * back each frame over a unit turned by hand.
 * 2.1.2: shots went through her (Yui). The engine finds a unit's physics by the unit's name, and her model pack has
 * none: this mod's data now puts the SEAF's body under her name,
 * in the archive her model is in (2.1.3).
 * 2.1.7: that body only carries her; shots meet the per-limb bodies of the ragdoll profile, found by the same name. It is the SEAF's size, taller than she is.
 * 2.2.0: her rounds and grenade are hers. hf->spawn_projectile fires as the local Helldiver, whose own rounds never
 * hurt him: the game's own calls take the shooter, so she is given there. She takes nothing from her own fire.
 * 2.3.0, shooting patterns: a row in kPatterns is a pattern (volleys, shots, time between, bolt, aim); its shape is
 * a case in PatternDir. The bolts are the mod's own plasma bolts, slow enough to see and dodge.
 *   Ctrl+Alt+V  fires the next pattern at you
 *   Ctrl+Alt+F  up in the air or down at the ground, also while she is out
 *
 *   Ctrl+Alt+H  spawn the boss 20 m ahead of you: a SEAF trooper put on the side of the nearest enemy (its faction
 *               mask; none known: mask 2), taking a twentieth of every hit (a stand-in for boss health)
 *   Ctrl+Alt+G  spawn the boss on a side of its own (0.3.0): a faction bit neither yours nor the nearest enemy's, so
 *               it should fight the enemies around it as well as you (a boss clearing its own arena). Hits from
 *               anything but you do a hundredth
 *   Ctrl+Alt+J  take the boss away
 *   Ctrl+Alt+K  list the abilities seen so far: which kind of unit started which ability, how often
 *   Ctrl+Alt+L  the boss starts its own abilities, the next one seen each press (0.5.0; an enemy's showed nothing)
 *   Ctrl+Alt+V  the boss fires a barrage of rounds at you (0.5.0, the mod's own attack)
 *   Ctrl+Alt+B  its own attack rows on or off (0.8.0, on at the start; 0.6.0-0.7.1: attacks cued by the mod)
 *   Ctrl+Alt+N  its lock on you on or off (0.7.0; off at the start since 0.8.1): you are all it perceives
 *
 * 0.2.0: enemy attacks, summons and breach calls run as abilities (StartAbility 0x7CAF40; Mostima slows them). It is
 * hooked to log every ability started: the first 3 of each kind and ability, then a count. The boss's own (its grenade
 * throw?) are logged every time.
 * The side: the faction mask writer and perceiver sync Faction Probe found (FactionManager +0x12050 / +0x12078;
 * game.dll 0x8D61C0 writes and sends a mask, 0x886070 copies it into the perceiver). An enemy targets what shares no
 * bit with it. The boss's mask is checked every 0.5 s and written again if the game changed it (the log counts it).
 * Every second for 2 minutes the log says where it is, its mask and perceiver, the hits it dealt to you and to others,
 * and the hits it took from you and from enemies. Solo or host.
 * 2.4.0 (Yui): 1.3 times the size (the boss joint's scale in animations/hina.json); the per-limb bodies fitted to her
 * own shape, all but wings and halo (the numbers in hellforge-data.json); hits on her show the hit marker (Credit).
 * 3.0.0, the fight Yui designed (fight.h, docs/hina-boss-design.md; numbers in boss-probe.ini): her health and shield,
 * phases, the opening sweeps, the burst with its idle time and her dodge, and a bar at the top. fight = 0: 2.4.0's loop.
 * 3.1.0: enemies hurt her in full, the opening sweeps at every enemy she sees, and Ishbosheth in phase 3.
 * 3.2.0: Skybound (Yui: ragdoll the player, then a push up like a jump).
 * 3.3.0: the two smoke moves of phase 2, and Lock & Load in phase 3.
 * 3.4.0: a win pays requisition and samples with the mission's report (reward.h).
 * 3.5.0, after Yui's first whole fight: Skybound goes for where you stood, the shield counts as health, AP 10, and a
 * clear line is looked for on enemies but not on Helldivers, so cover works.
 * 3.6.0: she can drop piles of Forge Credits when she loses (off: the game does not pay for them).
 * 3.7.0: beating her gives Lock & Load, a mod for the Helldiver in Shared Mods.
 * 3.8.0: medals with the rest of the reward.
 * 3.8.1: the reward through the shared kit code (kb_wallet.h).
 * 3.9.0: her gun in her hands, with the MG-43's sounds and muzzle flash (gun.h).
 * 3.10.0: her own planet on the galactic map, where she comes down once the main objectives are done (planet.h).
 * 3.11.0: her planet always has the same missions on the same maps (planet_seed). */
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

#define VERSION "3.11.0"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"
#include "anim_names.h"


static int g_barrageAi;   /* the running barrage is its AI's own (0.7.1): it stops when the boss can no longer strike */
static uint32_t g_aim;   /* 0.8.4: what its own attacks aim at: its AI's target when picked (you if 0) */
static uint32_t BossTarget(void);
static uint32_t g_pickAbility;   /* 0.8.3: the ability its AI picked and has not started yet (0: none) */
static double g_pickAt;
static unsigned g_picks, g_fired, g_dropped;
static void PickFired(uint32_t a, const char* how);

#define SEAF UINT64_C(0x75F7E96AF7DCD303)   /* cha_battlefront_seaf, the SEAF trooper */
/* Hina's entity copy: the SEAF's records on her unit (the pack's), whose header points at the bones and state
 * machine this mod's data builds for yui/hina-boss/rig */
#define HINA_UNIT "yui/hina-boss/hina"
/* a boss's health: a trooper's 150 went to one grenade. With TOUGHNESS, worth 40,000 damage */
static const HfSet kHealthSet[] = {{HF_FIELD(Health, health), HF_I32(2000)}, {0}};
static const HfEntityDef kHina = {.size = sizeof(HfEntityDef), .name = "yui/hina-boss/hina_entity", .base = SEAF, .unit = HINA_UNIT, .set = kHealthSet};
static const HfEntityPart kFlyParts[] = {{"#318", HF_ENTITY_WATCHER}, {0}};
static const HfEntityDef kHinaFly = {.size = sizeof(HfEntityDef), .name = "yui/hina-boss/hina_flying", .base = SEAF, .unit = HINA_UNIT,
                                     .behaviour_id = 22u, .parts = kFlyParts, .set = kHealthSet};
static HfRef g_hinaRes, g_hinaFlyRes;
static int g_flyOn = 1;
static uint64_t g_bossRes = SEAF;   /* what the boss spawns as: Hina when her pack is in, else the SEAF */
#define TOUGHNESS 0.05f                     /* the boss takes this share of every hit */

typedef void (*SetMaskFn)(void* unused, uint32_t entity, uint32_t mask);
typedef void (*SyncPerceiverFn)(void* unused, uint32_t entity);
static SetMaskFn g_setMask;
static SyncPerceiverFn g_syncPerceiver;

static struct
{
    uint32_t entity, mask, rewrites, toPlayer, toOthers, own, fromPlayer, fromOthers, foes;
    double until, next, nextCheck;
    float start[3];
    double taken, dealt;
    int rogue;
} g_boss;
static int g_pending;
static double g_pendingUntil;
static float g_pendingAt[3];
static uint32_t g_pendingMask;
static int g_pendingRogue;

/* ---- factions ---- */
static uintptr_t MaskSlot(uint32_t e)
{
    uintptr_t fm = Pointer(game + 0x3326CB8);
    uint32_t idx;
    uintptr_t masks = fm ? Pointer(fm + 0x12078) : 0;
    if (!masks || !Lookup(fm + 0x12050, e, 1u << 20, &idx) || idx > 1u << 20) return 0;
    return masks + 4u * idx;
}
static int MaskOf(uint32_t e, uint32_t* mask)
{
    uintptr_t a = MaskSlot(e);
    uint8_t b[4];
    if (!a || !ReadAt(a, b, 4)) return 0;
    *mask = Word(b);
    return 1;
}
static uintptr_t Perceiver(uint32_t e)
{
    uintptr_t pm = Pointer(game + 0x3326548);
    uint32_t idx;
    uintptr_t recs = pm ? Pointer(pm + 0x50) : 0;
    if (!recs || !Lookup(pm + 0x30, e, 1u << 16, &idx) || idx > 1u << 16) return 0;
    return recs + 0x13F8u * idx;
}
static void PerceiverText(uint32_t e, char* out, size_t n)
{
    uintptr_t p = Perceiver(e);
    uint8_t b[8];
    if (!p) { snprintf(out, n, "no perceiver"); return; }
    if (!ReadAt(p + 0x13E8, b, 8)) { snprintf(out, n, "perceiver unreadable"); return; }
    snprintf(out, n, "perceiver mask %u, flags 0x%X", Word(b), Word(b + 4));
}
static int SetSide(uint32_t e, uint32_t mask)
{
    if (!g_setMask || !MaskSlot(e)) return 0;
    g_setMask(NULL, e, mask);
    if (g_syncPerceiver && Perceiver(e)) g_syncPerceiver(NULL, e);
    return 1;
}

/* the nearest living enemy's mask: the side the boss joins */
static int EnemyMask(uint32_t* mask, uint64_t* res)
{
    float me[3], best = 1e12f;
    int found = 0;
    if (!PlayerPose(me, NULL)) return 0;
    for (int i = 0; i < FOES; i++)
    {
        uint8_t d[24];
        float p[3];
        uint32_t e = g_foe[i], m;
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !UnitNode(Word(d + 12), 0, p) || !Alive(e)) continue;
        if (!MaskOf(e, &m) || !m || (m & 1)) continue;
        float d2 = Dist2(p, me);
        if (d2 < best) { best = d2; *mask = m; *res = g_foeRes[i]; found = 1; }
    }
    return found;
}

/* ---- abilities ---- */
#define ABILITY_MANAGER 0x3326640u   /* *(game+this): StartAbility's first argument */
typedef uint64_t (*StartFn)(void* abilities, uint32_t entity, uint32_t ability, uint32_t mode, float speed, uint64_t s6, uint64_t s7);
static StartFn s_start;
static int g_startByName;   /* hooked by name: its original arrives once the code is reviewed; no second hook */
typedef struct { volatile LONG used; uint32_t entity, ability, mode; } Started;
#define SQ 1024
static Started g_sq[SQ];
static volatile LONG g_sqHead;
static LONG g_sqTail;
static volatile LONG g_inOwn;   /* our own start: not queued */
/* 0.8.0: the boss's own attacks are rows in its AI's menu (OptionsDetour below), so the game decides when, checks
 * range, facing and sight, and turns it. A row's ability is a marker no unit has: its start is caught here and never
 * reaches the game; the frame runs the mod's attack instead. */
/* its menu's abilities (behaviour 615's rows, boss-ai.md): the only ones it may start since 0.8.5 */
static int MenuAbility(uint32_t a)
{
    static const uint32_t k[] = {2317, 2318, 2319, 2326, 2330, 2334, 2336, 2338, 2341, 2348, 2349, 2350, 2411};
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
        if (k[i] == a) return 1;
    return 0;
}
static int g_stunProof = 1;
static struct { uint32_t ability; volatile LONG n; } g_refused[16];
static void RefuseNote(uint32_t a)
{
    for (int i = 0; i < 16; i++)
    {
        if (g_refused[i].ability == a) { InterlockedIncrement(&g_refused[i].n); return; }
        if (!g_refused[i].ability) { g_refused[i].ability = a; InterlockedIncrement(&g_refused[i].n); return; }
    }
}
#define MARK_BARRAGE 60001u
#define MARK_GRENADE 60002u
static volatile LONG g_markHit;
static int g_rowsOn = 1, g_rowsHooked;
static uint64_t StartDetour(void* abilities, uint32_t entity, uint32_t ability, uint32_t mode, float speed, uint64_t s6, uint64_t s7)
{
    if ((ability == MARK_BARRAGE || ability == MARK_GRENADE) && entity && entity == g_boss.entity)
    {
        /* 0.8.8: its own attacks played no animation, so it fired without aiming (Yui). The marker now starts the
         * SEAF's own ability in its place, its rifle fire for the barrage (2317) and its grenade throw for the grenade
         * (2330), so the game aims and animates it; the mod's rounds or blast go with it. */
        InterlockedExchange(&g_markHit, (LONG)ability);
        /* 1.0.2: not for Hina. She has none of the SEAF's animations, and its rifle fire on her lurched her about
         * (Yui; Custom AI Probe's trooper did the same): her rounds and blast are the mod's alone */
        if (g_bossRes != SEAF) return s_start(abilities, entity, ability, mode, speed, s6, s7);
        return s_start(abilities, entity, ability == MARK_BARRAGE ? 2317u : 2330u, mode, speed, s6, s7);
    }
    /* 0.8.5: still staggered and knocked about with the hit reaction refused (Yui): the SEAF's flinches and falls are
     * abilities of their own (2355, 2358, 2364, 2406... in 0.8.3's log: none of them in its menu). The boss starts only
     * its menu's abilities; any other is refused and counted. */
    if (entity && entity == g_boss.entity && g_stunProof && !MenuAbility(ability))
    {
        RefuseNote(ability);
        return 0;
    }
    if (!g_inOwn)
    {
        LONG n = InterlockedIncrement(&g_sqHead) - 1;
        Started* q = &g_sq[n % SQ];
        if (!q->used) { q->entity = entity; q->ability = ability; q->mode = mode; MemoryBarrier(); q->used = 1; }
    }
    return s_start(abilities, entity, ability, mode, speed, s6, s7);
}
/* the SEAF's AI starts these when it opens fire (0.5.1's log: by itself within 2 s of spawning, and they are the only
 * two of its abilities the game takes from a mod): its cue for an attack of the mod's own */
#define CUE_FIRE 2317u
#define CUE_FIRE2 2330u
static uint32_t g_aiCue;
#define SEEN 256
static struct { uint64_t res; uint32_t ability, count; } g_seen[SEEN];
static int g_nseen;
static uint32_t g_lastEnemyAbility;
static uint64_t g_lastEnemyRes;
static void DrainAbilities(void)
{
    while (g_sqTail < g_sqHead)
    {
        Started* q = &g_sq[g_sqTail % SQ];
        if (!q->used) { if (g_sqHead - g_sqTail > SQ) g_sqTail = g_sqHead; break; }
        uint32_t e = q->entity, a = q->ability, m = q->mode;
        MemoryBarrier();
        q->used = 0;
        g_sqTail++;
        uint8_t d[24];
        uint64_t res = Descriptor(e, d) ? Quad(d) : 0;
        int boss = e && e == g_boss.entity;
        int k;
        for (k = 0; k < g_nseen; k++) if (g_seen[k].res == res && g_seen[k].ability == a) break;
        if (k == g_nseen && g_nseen < SEEN) { g_seen[k].res = res; g_seen[k].ability = a; g_seen[k].count = 0; g_nseen++; }
        uint32_t count = k < SEEN ? ++g_seen[k].count : 0;
        if (res && res != AVATAR && res != SEAF && res != g_bossRes && FoeKind(res)) { g_lastEnemyAbility = a; g_lastEnemyRes = res; }
        if (boss && (a == CUE_FIRE || a == CUE_FIRE2)) g_aiCue = a;
        if (boss) PickFired(a, "started");
        if (boss || count <= 3)
            Log("ability %u started on %s%u (0x%016llX), mode %u%s", a, boss ? "THE BOSS " : "", e, (unsigned long long)res, m,
                count == 3 && !boss ? " (more of these are counted, not logged)" : "");
    }
}
static void KeyList(void)
{
    Log("abilities seen so far (%d kinds):", g_nseen);
    for (int k = 0; k < g_nseen; k++)
        Log("  0x%016llX%s ability %u x%u", (unsigned long long)g_seen[k].res, g_seen[k].res == SEAF ? " (SEAF)" : g_seen[k].res == g_bossRes ? " (Hina)" : g_seen[k].res == AVATAR ? " (Helldiver)" : "",
            g_seen[k].ability, g_seen[k].count);
}
/* 0.5.0: an enemy's ability started on the boss returned and showed nothing (973 and 997, a bot's, in 0.4.0's log): an
 * ability plays through the unit's own animations and parts. So L now walks the SEAF's own abilities seen so far, one
 * per press, to find which is its grenade throw or the like; the boss's attacks of its own are the mod's (V). */
static int g_ownNext;
static void KeyOwnAbility(void)
{
    uintptr_t mgr = Pointer(game + ABILITY_MANAGER);
    if (!g_boss.entity) { Log("Ctrl+Alt+L: no boss out"); return; }
    if (!s_start || !mgr) { Log("Ctrl+Alt+L: StartAbility is not hooked"); return; }
    int own[SEEN], n = 0;
    for (int k = 0; k < g_nseen; k++) if (g_seen[k].res == g_bossRes) own[n++] = k;
    if (!n) { Log("Ctrl+Alt+L: no SEAF ability seen yet (let the boss fight a little first)"); return; }
    int k = own[g_ownNext++ % n];
    uint32_t a = g_seen[k].ability;
    Log("Ctrl+Alt+L: the boss %u starts its own ability %u (%d of %d seen; it has started it %u times by itself)", g_boss.entity, a, (g_ownNext - 1) % n + 1, n, g_seen[k].count);
    InterlockedExchange(&g_inOwn, 1);
    uint64_t r = s_start((void*)mgr, g_boss.entity, a, 1, 1.0f, 0, 0);
    InterlockedExchange(&g_inOwn, 0);
    Log("Ctrl+Alt+L: StartAbility returned %llu", (unsigned long long)r);
}
/* Her shooting patterns (2.3.0, below); until her bolts' look has loaded, with rifle rounds */
#define BARRAGE_ROUND 7u
static int g_barrageLeft;   /* volleys still to fire */
static double g_barrageNext;
static unsigned g_barrageFired, g_barrageFailed;
static void KeyBarrage(void);
/* ---- 0.7.1: it attacks only when it could ----
 * 0.7.0's attacks still came through Ascalon's stealth, while it was stunned by other enemies, and while it faced away
 * (Yui). Its own attacks now need all three: it perceives you now (your entry in its perceiver: sense bits, +0x4C, and
 * line of sight, +0x30; stealth blanks these), it is not stunned (navigation record +0x10 active, 0 while stunned) and
 * it faces you (node 0's forward within FACE_DEG). A barrage it started stops when one fails. */
#define FACE_DEG 40.0f
static const char* g_cantWhy;
static int SeesMe(uint32_t me)
{
    uintptr_t p = Perceiver(g_boss.entity);
    if (!p) return 0;
    static const uint32_t kL[3][2] = {{0x310, 0x318}, {0x818, 0x820}, {0xD20, 0xD28}};
    static const uint32_t kS[3] = {0x1228, 0x1278, 0x12C8};
    uint32_t n, e, sense;
    uint8_t los;
    for (int l = 0; l < 3; l++)
    {
        if (!ReadAt(p + kL[l][0], &n, 4) || n > 16) continue;
        for (uint32_t i = 0; i < n; i++)
        {
            uintptr_t at = p + kL[l][1] + 0x50u * i;
            if (ReadAt(at, &e, 4) && e == me && ReadAt(at + 0x4C, &sense, 4) && ReadAt(at + 0x30, &los, 1)) return sense && los;
        }
    }
    for (int k = 0; k < 3; k++)
        if (ReadAt(p + kS[k], &e, 4) && e == me && ReadAt(p + kS[k] + 0x4C, &sense, 4) && ReadAt(p + kS[k] + 0x30, &los, 1)) return sense && los;
    return 0;
}
static int Stunned(void)
{
    uintptr_t nm = Pointer(game + 0x3326418), recs;
    uint32_t i;
    uint8_t active = 1;
    if (!nm || !Lookup(nm + 0x30, g_boss.entity, 1u << 16, &i) || !(recs = Pointer(nm + 0x50))) return 0;
    ReadAt(recs + 0xA8u * i + 0x10, &active, 1);
    return !active;
}
static int Faces(const float me[3])
{
    uint8_t d[24];
    float m[16];
    uintptr_t o, nodes;
    if (!Descriptor(g_boss.entity, d) || !(o = UnitObject(Word(d + 12))) || !(nodes = Pointer(o + 0x88)) || !ReadAt(nodes, m, sizeof m)) return 1;
    float fx = m[4], fy = m[5], dx = me[0] - m[12], dy = me[1] - m[13];
    float fn = sqrtf(fx * fx + fy * fy), dn = sqrtf(dx * dx + dy * dy);
    if (fn < 0.01f || dn < 0.01f) return 1;
    return (fx * dx + fy * dy) / (fn * dn) >= cosf(FACE_DEG * 3.14159265f / 180.0f);
}
static int CanStrike(void)
{
    uint32_t me = atomic_load(&g_avatar);
    float p[3];
    if (!g_boss.entity || !me || !PlayerPose(p, NULL)) { g_cantWhy = "not readable"; return 0; }
    if (Stunned()) { g_cantWhy = "stunned"; return 0; }
    if (!SeesMe(me)) { g_cantWhy = "does not see you"; return 0; }
    if (!Faces(p)) { g_cantWhy = "faces away"; return 0; }
    return 1;
}
/* where its own attacks go: its AI's target (a third side: whoever it fights), or you */
/* 0.8.7: aimed at its target's root node, under the floating Overseers and the tall Harvester (Yui: "targeting was
 * wrong"): now at the middle of its skeleton (the mean of its nodes within 15 m of the root), minus the 1 m the
 * barrage adds for you */
static int BodyCentre(uint32_t unit, float out[3])
{
    uintptr_t o = UnitObject(unit), nodes;
    uint32_t count = 0;
    static float m[128 * 16];
    if (!o || !ReadAt(o + 0x70, &count, 4) || !count || count > 4096 || !(nodes = Pointer(o + 0x88))) return 0;
    if (count > 128) count = 128;
    if (!ReadAt(nodes, m, (size_t)count * 64)) return 0;
    float sum[3] = {0, 0, 0};
    int used = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        const float* t = m + 16 * i + 12;
        if (!isfinite(t[0]) || !isfinite(t[1]) || !isfinite(t[2]) || fabsf(t[0] - m[12]) > 15 || fabsf(t[1] - m[13]) > 15 || fabsf(t[2] - m[14]) > 15) continue;
        for (int k = 0; k < 3; k++) sum[k] += t[k];
        used++;
    }
    if (!used) return 0;
    for (int k = 0; k < 3; k++) out[k] = sum[k] / used;
    out[2] -= 1.0f;
    return 1;
}
static int AimAt(float out[3])
{
    uint8_t d[24];
    uint32_t me = atomic_load(&g_avatar);
    if (g_aim && g_aim != me && Descriptor(g_aim, d) && (BodyCentre(Word(d + 12), out) || UnitNode(Word(d + 12), 0, out))) return 1;
    return PlayerPose(out, NULL);
}
#define GRENADE_BLAST 257u   /* the G-6 Frag's ExplosionSettings row */
/* Her bolts: two copies of the Scorcher's, one slow and one fast, that fly straight. Until their look has loaded she
 * fires rifle rounds, whose first of a mission goes through HellForge's helper to load them (and counts as yours). */
#define BOLT_LOOK UINT64_C(0xC51F160470B34AE3)   /* packages/generated/loadout/plasma_rifle */
#define BOLT_DAMAGE 20   /* a stand-in until the fight is designed */
enum { SLOW, FAST };
static const float kBoltSpeed[2] = {22, 50};
static uint32_t g_bolt[2], g_boltHurt;
static int g_boltsIn, g_boltRows, g_roundIn, g_blastIn;
static unsigned g_firedAsHer, g_firedAsYou, g_firedBolts;
static void GunRows(void);
static void BoltRows(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* d = g_boltHurt ? (HfDamageInfo*)hf->damage_row(g_boltHurt) : NULL;
    if (d) d->standard_damage = d->durable_damage = BOLT_DAMAGE;
    g_boltRows = 0;
    for (int i = 0; i < 2; i++)
    {
        HfProjectileSettings* r = g_bolt[i] ? (HfProjectileSettings*)hf->projectile_row(g_bolt[i]) : NULL;
        if (!r) continue;
        r->velocity = kBoltSpeed[i];
        r->drag = r->gravity = r->lifetime_variance = 0;
        r->lifetime = 5;
        r->impact_explosion = r->expiry_explosion = 0;
        g_boltRows++;
    }
    GunRows();
    Log("her bolts: %d of 2 ready, damage %s", g_boltRows, d ? "set" : "NOT found");
}
static void BoltsInit(const HfApi* api, HfMod* mod)
{
    HfDamage hurt = {sizeof hurt};
    hurt.base = HF_DAMAGE_PLAS1_SCORCHER_AND_1_OTHER;
    hurt.name = "yui/hina-boss/bolt_damage";
    g_boltHurt = api->add_damage(mod, &hurt);
    static const char* const names[2] = {"yui/hina-boss/bolt_slow", "yui/hina-boss/bolt_fast"};
    for (int i = 0; i < 2; i++)
    {
        HfProjectile b = {sizeof b};
        b.base = 142u;   /* the PLAS-1 Scorcher's bolt */
        b.name = names[i];
        b.damage = g_boltHurt;
        g_bolt[i] = api->add_projectile(mod, &b);
    }
    api->on(mod, HF_EVENT_PROJECTILES_READY, BoltRows, NULL);
}
static void BoltsFrame(void)
{
    if (g_boltsIn || !g_boss.entity || g_boltRows != 2) return;
    int st = hf->load_package(self, BOLT_LOOK);
    if (st == HF_PACKAGE_RESIDENT) { g_boltsIn = 1; Log("her bolts' look is loaded"); }
}
static uint32_t GunRound(void);
static float IshFollow(void);
static int LyingDown(void);
static unsigned g_fightLost;   /* sure shots that did not follow someone lying down */
static int FireHers(const float at[3], const float dir[3], int bolt)
{
    uint32_t gun = bolt == 2 ? GunRound() : 0;
    if (bolt == 2) bolt = FAST;
    if (gun || g_boltsIn || g_roundIn)
    {
        uintptr_t shots = Pointer(game + 0x347CEA8);
        uint8_t running = 0;
        HfFn_FireProjectile fire = hf_fn_FireProjectile(self);
        float n = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (n > 1e-4f && fire && shots && ReadAt(shots + 0x28, &running, 1) && running == 1)
        {
            float d[3] = {dir[0] / n, dir[1] / n, dir[2] / n};
            fire((void*)shots, gun ? gun : g_boltsIn ? g_bolt[bolt] : BARRAGE_ROUND, at, d, g_boss.entity, 0, 0);
            g_firedAsHer++;
            g_firedBolts += g_boltsIn;
            return 1;
        }
    }
    int r = hf->spawn_projectile(self, BARRAGE_ROUND, at, dir);
    if (!r || r == HF_ACT_WAITING) return 0;
    g_roundIn = 1;
    g_firedAsYou++;
    return 1;
}
static int BlastHers(const float at[3])
{
    if (g_blastIn)
    {
        uintptr_t queue = Pointer(game + 0x346D558);
        uint8_t n[4];
        HfFn_RequestExplosion blast = hf_fn_RequestExplosion(self);
        if (blast && queue && ReadAt(queue + 0x20, n, 4) && Word(n) < 256)
        {
            blast((void*)queue, at, GRENADE_BLAST, g_boss.entity, g_boss.entity, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0);
            return 1;
        }
    }
    int r = hf->spawn_explosion(self, GRENADE_BLAST, at);
    if (!r || r == HF_ACT_WAITING) return 0;
    g_blastIn = 1;
    return 2;
}
/* ---- 2.3.0: shooting patterns ----
 * LOCK keeps the aim it had at the start, TRACK aims each volley anew. To add one: a row here and a case below. */
enum { P_BURST, P_FAN, P_SWEEP, P_RINGS, P_SPIRAL, P_CARPET, P_ARC, P_SHOTS, P_ISH, P_SURE };
enum { GUN = 2 };   /* a bolt kind beside SLOW and FAST: her machine gun (fight.h) */
enum { TRACK, LOCK };
typedef struct { const char* name; int shape, volleys, shots; float gap; int bolt, aim; } Pattern;
static const Pattern kPatterns[] = {
    {"burst",   P_BURST,  16, 1,  0.07f,  FAST, TRACK},
    {"fan",     P_FAN,    5,  9,  0.45f,  SLOW, TRACK},
    {"sweep",   P_SWEEP,  36, 1,  0.05f,  FAST, LOCK},
    {"rings",   P_RINGS,  5,  14, 0.35f,  SLOW, TRACK},
    {"spiral",  P_SPIRAL, 60, 2,  0.045f, SLOW, LOCK},
    {"carpet",  P_CARPET, 10, 7,  0.16f,  SLOW, LOCK},
};
/* the fight's own, filled in by StartGun: arc passes over a target, and the burst */
static Pattern g_gunPattern = {"gun", P_SHOTS, 5, 1, 0.05f, GUN, TRACK};
static float g_gunWidth;   /* degrees: the arc's whole width, or the burst's spread each side */
static int g_gunPasses;
#define NPATTERNS (int)(sizeof kPatterns / sizeof kPatterns[0])
static struct { const Pattern* p; int volley, last, next; float at[3]; uint32_t before; } g_pat;
/* The way shot `k` of volley `v` goes, from her hands `from` to the target's body `to`: degrees off the line to it
 * (right and up), or for the carpet a point on the ground. */
static void PatternDir(const Pattern* p, int v, int k, const float from[3], const float to[3], float out[3])
{
    float f[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, flat = sqrtf(f[0] * f[0] + f[1] * f[1]);
    if (flat < 0.1f) { f[0] = 0; f[1] = 0.1f; flat = 0.1f; }
    float right[2] = {f[1] / flat, -f[0] / flat}, x = 0, y = 0, t = p->volleys > 1 ? (float)v / (p->volleys - 1) : 0;
    float a = 6.2831853f * k / p->shots;
    switch (p->shape)
    {
    case P_BURST: x = ((float)rand() / RAND_MAX - 0.5f) * 3.5f; y = ((float)rand() / RAND_MAX - 0.5f) * 3.5f; break;
    case P_FAN: x = -35 + 70.0f * k / (p->shots - 1) + (v & 1 ? 35.0f / (p->shots - 1) : 0); break;   /* every other volley fills the gaps */
    case P_SWEEP: x = -40 + 80 * t; break;
    case P_ARC: { float w = fmodf(t * g_gunPasses, 2); x = g_gunWidth * ((w > 1 ? 2 - w : w) - 0.5f); break; }
    case P_ISH: x = g_gunWidth * (((k / 2) + (float)rand() / RAND_MAX) * 2 / 3 - 1); y = ((float)rand() / RAND_MAX - 0.5f) * 3; break;   /* 2 rounds in each third of the fan */
    case P_SHOTS: x = ((float)rand() / RAND_MAX * 2 - 1) * g_gunWidth; y = ((float)rand() / RAND_MAX * 2 - 1) * g_gunWidth; break;
    case P_RINGS: { float r = 3 + 16 * t; x = r * cosf(a); y = r * sinf(a); break; }
    case P_SPIRAL: { float r = 2 + 20 * t, w = a + v * 0.35f; x = r * cosf(w); y = r * sinf(w); break; }
    case P_CARPET:
    {
        /* rows of 12 m across the ground, from close under her to 8 m past the target */
        float off = 4 + (flat + 4) * t, side = -6 + 12.0f * k / (p->shots - 1);
        out[0] = f[0] / flat * off + right[0] * side;
        out[1] = f[1] / flat * off + right[1] * side;
        out[2] = to[2] - 1.0f - from[2];
        return;
    }
    }
    float yaw = -x * 0.01745329f, pitch = atan2f(f[2], flat) + y * 0.01745329f, c = cosf(yaw), sn = sinf(yaw);
    out[0] = (f[0] * c - f[1] * sn) / flat * cosf(pitch);
    out[1] = (f[0] * sn + f[1] * c) / flat * cosf(pitch);
    out[2] = sinf(pitch);
}
/* `which`: a pattern, or -1 for any but the last one */
static int StartPattern(int which)
{
    if (g_barrageLeft > 0) return 0;
    if (which < 0) do which = rand() % NPATTERNS; while (which == g_pat.last && NPATTERNS > 1);
    g_pat.p = &kPatterns[which];
    g_pat.last = which;
    g_pat.volley = 0;
    g_pat.before = g_boss.toPlayer;
    g_barrageLeft = g_pat.p->volleys;
    g_barrageNext = g_now + 0.4;   /* a moment to see it coming */
    g_barrageFired = g_barrageFailed = 0;
    Log("pattern %s: %d volleys of %d", g_pat.p->name, g_pat.p->volleys, g_pat.p->shots);
    return 1;
}
static int StartGun(int shape, int shots, float width, int passes, float gap)
{
    if (g_barrageLeft > 0) return 0;
    g_gunPattern.name = shape == P_ARC ? "sweeps" : shape == P_ISH ? "Ishbosheth" : shape == P_SURE ? "sure shots" : "burst of her gun";
    g_gunPattern.shots = shape == P_ISH ? 6 : 1;
    g_gunPattern.shape = shape;
    g_gunPattern.volleys = g_barrageLeft = shots;
    g_gunPattern.gap = gap;
    g_gunPattern.aim = shape == P_ARC ? LOCK : TRACK;
    g_gunWidth = width;
    g_gunPasses = passes;
    g_pat.p = &g_gunPattern;
    g_pat.volley = 0;
    g_pat.before = g_boss.toPlayer;
    g_barrageAi = 0;
    g_barrageNext = g_now + 0.4;
    g_barrageFired = g_barrageFailed = 0;
    return 1;
}
#include "gun.h"
static void BarrageFrame(void)
{
    for (int turn = 0; turn < 4 && g_barrageLeft > 0 && g_now >= g_barrageNext; turn++)
    {
        const Pattern* p = g_pat.p;
        uint8_t d[24];
        float from[3], to[3];
        if (g_barrageAi && !CanStrike()) { Log("pattern cut short (%d volleys left): it %s", g_barrageLeft, g_cantWhy); g_barrageLeft = 0; return; }
        if (!p || !g_boss.entity || !Descriptor(g_boss.entity, d) || !UnitNode(Word(d + 12), 0, from) || !AimAt(to)) { g_barrageLeft = 0; Log("pattern stopped: the boss or its target is not readable"); return; }
        g_barrageNext += p->gap;
        from[2] += 1.0f;   /* her hands: she stands 1.42 m */
        to[2] += 1.0f;
        if (p->aim == LOCK && g_pat.volley) memcpy(to, g_pat.at, sizeof to);
        else if (p->shape == P_ISH && g_pat.volley)
        {
            /* her aim follows slower than a Helldiver runs */
            float off[3] = {to[0] - g_pat.at[0], to[1] - g_pat.at[1], to[2] - g_pat.at[2]}, n = sqrtf(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]), most = IshFollow() * p->gap;
            for (int i = 0; i < 3; i++) to[i] = g_pat.at[i] += n > most ? off[i] / n * most : off[i];
        }
        else if (p->shape == P_SURE && g_pat.volley && LyingDown()) { memcpy(to, g_pat.at, sizeof to); g_fightLost++; }   /* lying down shakes her off */
        else memcpy(g_pat.at, to, sizeof to);
        int held = p->bolt == GUN && GunFrom(to, from);
        for (int k = 0; k < p->shots; k++)
        {
            float v[3];
            PatternDir(p, g_pat.volley, k, from, to, v);
            float n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            float ahead = held ? 0 : 0.6f, at[3] = {from[0] + ahead * v[0] / n, from[1] + ahead * v[1] / n, from[2] + ahead * v[2] / n};
            if (FireHers(at, v, p->bolt)) g_barrageFired++; else g_barrageFailed++;
            if (p->bolt == GUN && !k) GunFired(at, v);   /* one flash a volley */
        }
        g_pat.volley++;
        if (!--g_barrageLeft)
            Log("pattern %s done: %u fired, %u refused; hit you %u times so far in it; in all %u bolts, %u as hers, %u as yours, %u hits on you (%.0f damage), %u on others", p->name,
                g_barrageFired, g_barrageFailed, g_boss.toPlayer - g_pat.before, g_firedBolts, g_firedAsHer, g_firedAsYou, g_boss.toPlayer, (double)g_boss.dealt, g_boss.toOthers);
    }
}

/* ---- its own abilities, set off by its AI ----
 * A SEAF has no boss attacks, and the game refuses its other abilities from a mod, so the boss's are the mod's: when
 * its AI opens fire (a cue above) it picks one that is ready and fits how far you are. They aim at you whoever the AI
 * shoots at, so the fight stays yours. Quiet for QUIET s with you in reach: it picks one anyway. */
#define QUIET 12.0
static float g_grenAt[3];
static double g_grenWhen;
static int g_aiOn = 1;
static double g_aiLast;
static void KeyBarrage(void)
{
    if (!g_boss.entity) { Log("Ctrl+Alt+V: no boss is out"); return; }
    if (g_barrageLeft > 0) { Log("Ctrl+Alt+V: she is still firing"); return; }
    g_barrageAi = 0;
    g_aim = atomic_load(&g_avatar);
    StartPattern(g_pat.next);
    g_pat.next = (g_pat.next + 1) % NPATTERNS;
}
static int StartBarrage(void)
{
    if (!StartPattern(-1)) return 0;
    g_barrageAi = 1;
    return 1;
}
static int StartGrenade(void)
{
    float me[3], p[3];
    uint8_t d[24];
    if (g_grenWhen || !AimAt(me) || !Descriptor(g_boss.entity, d) || !UnitNode(Word(d + 12), 0, p)) return 0;
    float a = (float)rand() / RAND_MAX * 6.2832f, r = (float)rand() / RAND_MAX * 2.5f;
    g_grenAt[0] = me[0] + cosf(a) * r;
    g_grenAt[1] = me[1] + sinf(a) * r;
    g_grenAt[2] = me[2] + 0.2f;
    g_grenWhen = g_now + 0.8 + sqrtf(Dist2(p, me)) / 15.0;   /* a throw's flight time */
    return 1;
}
static void GrenadeFrame(void)
{
    if (!g_grenWhen || g_now < g_grenWhen) return;
    g_grenWhen = 0;
    if (!g_boss.entity) return;
    int r = BlastHers(g_grenAt);
    Log("%s", r == 1 ? "its grenade goes off, as hers" : r ? "its grenade goes off, as yours (the first of a mission)" : "its grenade could not go off");
}
static struct { const char* name; int (*start)(void); double cooldown; float minM, maxM; double ready; unsigned used; } g_moves[] = {
    {"pattern", StartBarrage, 4.0, 0.0f, 45.0f},
    {"grenade", StartGrenade, 14.0, 6.0f, 30.0f},
};
#define NMOVES (int)(sizeof g_moves / sizeof g_moves[0])

/* ---- 0.7.0: it looks at you ----
 * Other enemies drew its fire, and its own attacks went off while it faced away (Yui). The SEAF picks targets only from
 * its perceiver's lists (ai-modding.md); with the lock on, every entry but you has its sense bits (+0x4C) blanked each
 * frame (Lost Contact's way), so you are all it perceives, and its behaviour re-picks once (+0x98). Its own attacks
 * then wait until its behaviour's target (+0x18) is you. */
static int g_lockOn = 0;   /* 0.8.1: off at the start: with it on (0.7.x-0.8.0) it never fired its rifle (fire row weight 0), and the game crashed once */
static uint32_t g_lockKicked;
static unsigned g_blanked;
static uintptr_t BehaviourOf(uint32_t e)
{
    uintptr_t bm = Pointer(game + 0x3326740), recs;
    uint32_t i, count = 0;
    if (!bm || !Lookup(bm + 0x40, e, 1u << 16, &i) || !ReadAt(bm + 0x20, &count, 4) || i >= count || !(recs = Pointer(bm + 0x60))) return 0;
    return recs + 0x1F8u * i;
}
static uint32_t BossTarget(void)
{
    uintptr_t r = g_boss.entity ? BehaviourOf(g_boss.entity) : 0;
    uint32_t t = 0;
    if (r) ReadAt(r + 0x18, &t, 4);
    return t;
}
static void LockFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    if (!g_lockOn || !g_boss.entity || !me) return;
    uintptr_t p = Perceiver(g_boss.entity);
    if (!p) return;
    static const uint32_t kLists[3][2] = {{0x310, 0x318}, {0x818, 0x820}, {0xD20, 0xD28}};
    static const uint32_t kSingles[3] = {0x1228, 0x1278, 0x12C8};
    uint32_t zero = 0, n, e, sense;
    for (int l = 0; l < 3; l++)
    {
        if (!ReadAt(p + kLists[l][0], &n, 4) || n > 16) continue;
        for (uint32_t i = 0; i < n; i++)
        {
            uintptr_t at = p + kLists[l][1] + 0x50u * i;
            if (ReadAt(at, &e, 4) && e && e != me && ReadAt(at + 0x4C, &sense, 4) && sense) { hf->write(at + 0x4C, &zero, 4); g_blanked++; }
        }
    }
    for (int k = 0; k < 3; k++)
    {
        uintptr_t at = p + kSingles[k];
        if (ReadAt(at, &e, 4) && e && e != me && ReadAt(at + 0x4C, &sense, 4) && sense) { hf->write(at + 0x4C, &zero, 4); g_blanked++; }
    }
    uintptr_t r = BehaviourOf(g_boss.entity);
    uint32_t t = 0;
    if (r && ReadAt(r + 0x18, &t, 4) && t != me && g_lockKicked != g_boss.entity)
    {
        uint64_t now0 = 0;
        hf->write(r + 0x98, &now0, 8);
        g_lockKicked = g_boss.entity;
        Log("lock: boss %u was targeting %u; others hidden from it, re-pick asked", g_boss.entity, t);
    }
}
static void KeyLock(void)
{
    g_lockOn = !g_lockOn;
    g_lockKicked = 0;
    Log("Ctrl+Alt+N: its lock on you %s (%u entries hidden so far)", g_lockOn ? "on" : "off", g_blanked);
}

/* ---- 0.8.0: its own rows in its AI's menu ----
 * The SEAF's behaviour (615, AI Compare Probe) gives the AiEnemy picker a menu of option rows through 0x3FB7C0
 * (ctx {EntityInfo*, P*}, weights, &count) -> rows; boss-ai.md. For the boss only, the probe returns the stock rows plus
 * two of its own, copied from the grenade row (range 6-20 m, its facing cone) with a marker ability and a cooldown of
 * their own, weighted as the fire row (0 when it cannot shoot you: no sight, stealth). The row table must outlive the
 * call (the picker keeps the pointer). */
typedef uintptr_t (*OptionsFn)(uintptr_t ctx, float* weights, uint32_t* count);
static OptionsFn s_options;
static uint8_t g_rows[16 * 0x60];
static unsigned g_rowCalls;
static void Row(uint8_t* r, uint32_t ability, float minM, float maxM, float cdMin, float cdMax)
{
    memcpy(r, &ability, 4);
    uint32_t zero = 0;   /* kind, type and flags stay the copied row's (0.8.9) */
    memcpy(r + 0x0C, &minM, 4);
    memcpy(r + 0x10, &maxM, 4);
    float band = 0;
    memcpy(r + 0x1C, &band, 4);
    memcpy(r + 0x20, &band, 4);
    memcpy(r + 0x24, &cdMin, 4);
    memcpy(r + 0x28, &cdMax, 4);
    memcpy(r + 0x2C, &cdMin, 4);
    memcpy(r + 0x30, &cdMax, 4);
    memcpy(r + 0x38, &zero, 4);   /* no cooldown group */
    memcpy(r + 0x44, &zero, 4);   /* no shared token */
    memcpy(r + 0x54, &zero, 4);   /* no area zone */
    memcpy(r + 0x58, &zero, 4);
}
static uintptr_t OptionsDetour(uintptr_t ctx, float* weights, uint32_t* count)
{
    uintptr_t rows = s_options(ctx, weights, count);
    uintptr_t info = 0;
    uint32_t e = 0;
    if (!g_rowsOn || !rows || !count || !weights || !ctx || !ReadAt(ctx, &info, 8) || !info || !ReadAt(info + 8, &e, 4) || !e || e != g_boss.entity) return rows;
    uint32_t n = *count;
    if (n > 14 || !ReadAt(rows, g_rows, n * 0x60u)) return rows;
    int fire = -1, gren = -1;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t a = Word(g_rows + 0x60u * i);
        if (a == 2317u && fire < 0) fire = (int)i;
        if (a == 2330u && gren < 0) gren = (int)i;
    }
    if (fire < 0 || gren < 0) return rows;
    /* 0.8.9: the barrage row is its fire row's copy (0.8.4-0.8.8 forced kind 0, which starts an ability with no target:
     * it fired without aiming), the grenade row its throw row's; only the ability, range and cooldowns are ours */
    memcpy(g_rows + 0x60u * n, g_rows + 0x60u * fire, 0x60);
    Row(g_rows + 0x60u * n, MARK_BARRAGE, 0.0f, 45.0f, 9.0f, 12.0f);
    memcpy(g_rows + 0x60u * (n + 1), g_rows + 0x60u * gren, 0x60);
    Row(g_rows + 0x60u * (n + 1), MARK_GRENADE, 6.0f, 30.0f, 12.0f, 16.0f);
    /* 0.8.3 weighted them as its rifle, which was 0 nearly always (it was rarely in a position to shoot anyone):
     * now they count whenever it has a target, above its other moves, and go at that target */
    float w = BossTarget() ? 3.5f : 0.0f;   /* a third side: at whoever it is fighting */
    /* 1.0.1: the SEAF's fire (2317) and grenade (2330) rows weigh 0, so its only attacks are hers. 1.0.0 dropped
     * every stock row and she stood still: the others (2318-2350, 2411) are its moves */
    weights[fire] = 0;
    weights[gren] = 0;
    weights[n] = w;
    weights[n + 1] = w;
    *count = n + 2;
    static double told;
    if (g_rowCalls++ < 3 || g_now - told > 5)
    {
        told = g_now;
        char w[200] = "";
        for (uint32_t i = 0; i < n + 2 && strlen(w) < 180; i++)
        {
            char one[20];
            snprintf(one, sizeof one, " %u:%.2f", Word(g_rows + 0x60u * i), (double)weights[i]);
            strcat(w, one);
        }
        Log("its menu (target %u, you %u), ability:weight%s", BossTarget(), atomic_load(&g_avatar), w);
    }
    return (uintptr_t)g_rows;
}
static void HookRows(void)
{
    if (g_rowsHooked) return;
    g_rowsHooked = -1;
    if (!hf->code_matches(game + 0x3FB7C0, "48 8B C4 48 89 58 20 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 90")) { Log("the SEAF's options function is not the reviewed code: no rows of its own"); return; }
    if (hf->hook(self, game + 0x3FB7C0, (void*)OptionsDetour, (void**)&s_options)) { Log("the SEAF's options function could not be hooked"); return; }
    g_rowsHooked = 1;
    Log("its menu: the SEAF's options (game.dll+0x3FB7C0) hooked");
}

/* ---- 0.8.3: does what its AI picks fire? ----
 * The AiEnemy picker (manager [game+0x33266C8]: map +0x2330, instances +0x2350 of 0xA50; boss-ai.md) puts the chosen
 * row's index in instance +0x24 and its table in +0x50, waits for range and facing, starts it, and clears +0x24. Each
 * change is logged: the pick, then "fired" when the boss starts that ability (or its marker is caught), or "dropped"
 * when the pick goes away without a start. */
static uint32_t g_pickRaw = 0xFFFFFFFFu;
static void PickFired(uint32_t a, const char* how)
{
    if (!g_pickAbility || a != g_pickAbility) return;
    g_fired++;
    Log("  fired: %u %s %.2f s after the pick (%u of %u picks fired, %u dropped)", a, how, g_now - g_pickAt, g_fired, g_picks, g_dropped);
    g_pickAbility = 0;
}
static void PickWatch(void)
{
    if (!g_boss.entity) { g_pickRaw = 0xFFFFFFFFu; g_pickAbility = 0; return; }
    uintptr_t m = Pointer(game + 0x33266C8), insts;
    uint32_t i;
    if (!m || !Lookup(m + 0x2330, g_boss.entity, 1u << 16, &i) || !(insts = Pointer(m + 0x2350))) return;
    uintptr_t inst = insts + 0xA50u * i;
    uint32_t raw = 0xFFFFFFFFu;
    if (!ReadAt(inst + 0x24, &raw, 4) || raw == g_pickRaw) return;
    uint32_t was = g_pickRaw;
    g_pickRaw = raw;
    if (g_pickAbility)
    {
        g_dropped++;
        Log("  dropped: %u not started %.2f s after the pick (pick index %u -> %u)", g_pickAbility, g_now - g_pickAt, was, raw);
        g_pickAbility = 0;
    }
    uintptr_t rows = Pointer(inst + 0x50);
    uint32_t a = 0;
    if (raw < 16 && rows && ReadAt(rows + 0x60u * raw, &a, 4) && a)
    {
        g_picks++;
        g_pickAbility = a;
        g_pickAt = g_now;
        if (g_picks <= 200) Log("its AI picked %u (row %u%s)", a, raw, rows == (uintptr_t)g_rows ? ", its menu with ours" : "");
    }
}
static void MarkFrame(void)
{
    LONG m = InterlockedExchange(&g_markHit, 0);
    if (!m || !g_boss.entity) return;
    PickFired((uint32_t)m, "caught (the mod's own)");
    g_aim = BossTarget();
    if (!g_aim) { Log("its own attack: no target, nothing fired"); return; }
    {
        uint8_t td[24];
        float tp[3], bp[3];
        uint8_t bd[24];
        int ok = g_aim && Descriptor(g_aim, td) && UnitNode(Word(td + 12), 0, tp) && Descriptor(g_boss.entity, bd) && UnitNode(Word(bd + 12), 0, bp);
        Log("  aimed at %u (%s%016llx), %.1f m from it", g_aim, g_aim == atomic_load(&g_avatar) ? "you, " : "", ok ? (unsigned long long)Quad(td) : 0ull, ok ? sqrtf(Dist2(tp, bp)) : -1.0f);
    }
    float me[3], p[3];
    uint8_t d[24];
    float dist = PlayerPose(me, NULL) && Descriptor(g_boss.entity, d) && UnitNode(Word(d + 12), 0, p) ? sqrtf(Dist2(p, me)) : -1;
    if ((uint32_t)m == MARK_BARRAGE) { int ok = StartBarrage(); if (ok) g_barrageAi = 0; Log("its AI chose its barrage (%.0f m from you; at %s)%s", (double)dist, g_aim && g_aim != atomic_load(&g_avatar) ? "its target" : "you", ok ? "" : ": one is still running"); }
    else { int ok = StartGrenade(); Log("its AI chose its grenade (%.0f m from you; at %s)%s", (double)dist, g_aim && g_aim != atomic_load(&g_avatar) ? "its target" : "you", ok ? "" : ": one is still in the air"); }
}

/* ---- 0.8.2: stun-proof ----
 * On a side of its own the enemies stunlocked it (Yui; it is to fight everyone, so it keeps them). Stuns are statuses
 * (ApplyStatus, game.dll+0x699E40; Stun Small/Medium/Large 37-39, gas confusion 44/45, fire panic 6): refused for the
 * boss. A stagger is the hit reaction (game.dll+0x941A20: reactions, entity, &dir, stagger, ...; enemies.md), which is
 * what cuts its abilities short: refused for the boss too. Its damage is untouched. */
static HfFn_ApplyStatus s_status;
typedef uint64_t (*ReactFn)(void* mgr, uint32_t entity, void* dir, uint32_t stagger, uint64_t a5, uint64_t a6, uint64_t a7);
static ReactFn s_react;
static volatile LONG g_stunsRefused, g_staggersRefused;
static void StatusDetour(void* receivers, uint32_t entity, uint32_t type, uint32_t r9, float buildup, uint32_t s6, uint64_t s7)
{
    if (entity && entity == g_boss.entity && (type == 37 || type == 38 || type == 39 || type == 44 || type == 45 || type == 6))
    {
        InterlockedIncrement(&g_stunsRefused);
        return;
    }
    s_status(receivers, entity, type, r9, buildup, s6, s7);
}
/* 1.0.3: she went down like a wounded SEAF, prone with a stim prompt (Yui): that is life state 1, downed. Refused for
 * the boss; at no health it becomes death (2), so she still dies. */
static HfFn_SetLifeState s_life;
static volatile LONG g_downsRefused;
static uint32_t BossHealthIndex(uintptr_t mgr)
{
    uint8_t h[88];
    uintptr_t rec = HealthRec(g_boss.entity);
    if (!rec || !ReadAt(mgr + 4112, h, sizeof h) || rec < (uintptr_t)Quad(h + 72)) return UINT32_MAX;
    return (uint32_t)((rec - (uintptr_t)Quad(h + 72)) / 440u);
}
static void LifeDetour(void* health, uint32_t index, uint32_t state, uint32_t kind, uint32_t element)
{
    if (state == 1 && g_boss.entity && health && index == BossHealthIndex((uintptr_t)health))
    {
        int32_t hp = 0;
        InterlockedIncrement(&g_downsRefused);
        if (!HealthOf(g_boss.entity, &hp, NULL) || hp > 0) return;
        state = 2;
    }
    s_life(health, index, state, kind, element);
}
static uint64_t ReactDetour(void* mgr, uint32_t entity, void* dir, uint32_t stagger, uint64_t a5, uint64_t a6, uint64_t a7)
{
    if (entity && entity == g_boss.entity) { InterlockedIncrement(&g_staggersRefused); return 0; }
    return s_react(mgr, entity, dir, stagger, a5, a6, a7);
}
/* 0.9.0: bots still staggered it (Yui) with its flinches refused: their rockets and cannons push it. Each hit's
 * outcome comes from the hit calculation (game.dll+0x129DC30: out, hit; kb_hits.h); for a hit on the boss its stagger
 * (+0x0C), push (+0x10), knockdown (+0x1E) and hit reaction (+0x1F) are cleared, its damage kept. */
typedef uintptr_t (*CalcFn)(uintptr_t a, void* out, const void* hit);
static CalcFn s_calc;
static volatile LONG g_pushesRefused;
static volatile LONG g_calcHits;
static uintptr_t CalcDetour(uintptr_t a, void* out, const void* hit)
{
    uintptr_t r = s_calc(a, out, hit);
    uint32_t target = 0;
    if (hit && g_boss.entity && ReadAt((uintptr_t)hit + 0x20, &target, 4) && target == g_boss.entity) InterlockedIncrement(&g_calcHits);
    if (g_stunProof && out && hit && g_boss.entity && ReadAt((uintptr_t)hit + 0x20, &target, 4) && target == g_boss.entity)
    {
        uint8_t* o = (uint8_t*)out;
        if (o[0x1E] || o[0x1F] || Word(o + 0x0C) || Word(o + 0x10)) InterlockedIncrement(&g_pushesRefused);
        memset(o + 0x0C, 0, 4);
        memset(o + 0x10, 0, 4);
        o[0x1E] = 0;
        o[0x1F] = 0;
    }
    return r;
}
/* 0.9.1: some pushes still got through (Yui): explosions reach a unit through the explosion dispatch (0x129D180) and
 * the emission (0x129DD30), not only the hit calculation (kb_hits hooks all three) */
typedef void (*BlastFn2)(uintptr_t a, void* out, const void* hit);
typedef uintptr_t (*EmitFn2)(uintptr_t a, void* result, const void* hit, uint32_t mode);
static BlastFn2 s_blast;
static EmitFn2 s_emit;
static volatile LONG g_blastHits, g_emitHits;   /* hits on the boss that reach each step */
static int OnBoss(const void* hit)
{
    uint32_t t = 0;
    return hit && g_boss.entity && ReadAt((uintptr_t)hit + 0x20, &t, 4) && t == g_boss.entity;
}
static void ClearPush(void* out, const void* hit)
{
    uint32_t target = 0;
    if (!g_stunProof || !out || !hit || !g_boss.entity || !ReadAt((uintptr_t)hit + 0x20, &target, 4) || target != g_boss.entity) return;
    uint8_t* o = (uint8_t*)out;
    if (o[0x1E] || o[0x1F] || Word(o + 0x0C) || Word(o + 0x10)) InterlockedIncrement(&g_pushesRefused);
    memset(o + 0x0C, 0, 4);
    memset(o + 0x10, 0, 4);
    o[0x1E] = 0;
    o[0x1F] = 0;
}
static void BlastDetour(uintptr_t a, void* out, const void* hit) { if (OnBoss(hit)) InterlockedIncrement(&g_blastHits); s_blast(a, out, hit); ClearPush(out, hit); }
static uintptr_t EmitDetour(uintptr_t a, void* result, const void* hit, uint32_t mode) { if (OnBoss(hit)) InterlockedIncrement(&g_emitHits); ClearPush(result, hit); return s_emit(a, result, hit, mode); }

/* 0.9.1: Yui: hold off the enemy spawns during the fight. DirectorSpawnAllowed (game.dll+0x952EB0, -> al) is the gate
 * every director spawn asks (squads, patrols, breaches, drops, fabricators; game-director.md): it answers no while a
 * boss is out. Enemies already there stay. */
typedef uint8_t (*AllowFn)(uintptr_t ctx, uint32_t channel, uint8_t flag);
static AllowFn s_allow;
static volatile LONG g_spawnsHeld;
static uint8_t AllowDetour(uintptr_t ctx, uint32_t channel, uint8_t flag)
{
    if (g_boss.entity) { InterlockedIncrement(&g_spawnsHeld); return 0; }
    return s_allow(ctx, channel, flag);
}
static void HookCalc(void)
{
    if (hf->code_matches(game + 0x129D180, "48 89 4c 24 08 53 55 56 57 41 55 48 83 ec 60 41 8b 40 20 33 f6 3b 05 85 6a 1e 02 49 8b f8 44 0f") &&
        !hf->hook(self, game + 0x129D180, (void*)BlastDetour, (void**)&s_blast)) Log("push-proof: explosion dispatch hooked");
    else Log("explosion dispatch not hooked: explosions can still push it");
    if (hf->code_matches(game + 0x129DD30, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 81 ec a0 00 00 00 44") &&
        !hf->hook(self, game + 0x129DD30, (void*)EmitDetour, (void**)&s_emit)) Log("push-proof: emission hooked");
    else Log("emission not hooked");
    if (hf->code_matches(game + 0x952EB0, "48 89 5c 24 08 48 89 74 24 10 57 48 83 ec 20 4c 8b 15 a2 35 9d 02 45 33") &&
        !hf->hook(self, game + 0x952EB0, (void*)AllowDetour, (void**)&s_allow)) Log("spawns held while a boss is out: DirectorSpawnAllowed hooked");
    else Log("DirectorSpawnAllowed not hooked: enemies keep spawning during the fight");
    if (!hf->code_matches(game + 0x129DC30, "48 89 5c 24 08 57 48 83 ec 30 33 c0 0f 57 c0 0f 11 02 49 8b f8 48 8b da 0f 11 42 10 89 42 20 41")) { Log("hit calculation is not the reviewed code: it can still be pushed"); return; }
    if (hf->hook(self, game + 0x129DC30, (void*)CalcDetour, (void**)&s_calc)) Log("hit calculation could not be hooked: it can still be pushed");
    else Log("push-proof: hit calculation (game.dll+0x129DC30) hooked");
}
static void HookReact(void)
{
    if (!hf->code_matches(game + 0x941A20, "48 8B C4 44 89 48 20 4C 89 40 18 48 89 48 08 53 41 57 48 83 EC 78 3B 15")) { Log("hit reaction is not the reviewed code: it can still be staggered"); return; }
    if (hf->hook(self, game + 0x941A20, (void*)ReactDetour, (void**)&s_react)) Log("hit reaction could not be hooked: it can still be staggered");
    else Log("stagger-proof: hit reaction (game.dll+0x941A20) hooked");
}

/* ---- 0.8.6: what staggers it ----
 * With its stuns, its hit reaction and its flinch abilities refused it still staggered (Yui). The rest goes through
 * its animation: every animation event the boss's unit gets is logged by name for the first 400 (the engine unit API's
 * trigger, [game+0x3326308]+0x18 slot +0x370, as the Dodge Probe hooks it), so the stagger's own events can be named
 * and refused next. */
typedef uint64_t (*TrigFn)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static TrigFn s_trig;
static volatile LONG g_bossUnit;
#define EQN 512
static volatile LONG g_eqHead, g_eqTail;
static uint32_t g_eq[EQN];
/* 0.8.7: 0.8.6's log named its staggers: hit_medium_front/back/left/right (its flinch from a hit) and suppressed
 * (its cower under fire); found by hashing names. These, and the same flinch in the other sizes, are not passed on
 * for the boss; for a moment after one its AiEnemy reaction state (+0x11C) is cleared, so its picker does not wait for
 * a reaction that never plays. */
static uint32_t g_swallow[24];
static int g_nSwallow;
static volatile LONG g_swallowed;
static double g_reactClearUntil;
static uint32_t Thin(const char* s)
{
    const uint64_t m = 0xc6a4a7935bd1e995ULL;
    size_t len = strlen(s), n = len / 8;
    uint64_t h = len * m;
    for (size_t i = 0; i < n; i++) { uint64_t k; memcpy(&k, s + 8 * i, 8); k *= m; k ^= k >> 47; k *= m; h ^= k; h *= m; }
    const unsigned char* t = (const unsigned char*)s + 8 * n;
    size_t r = len & 7;
    for (size_t i = r; i > 0; i--) h ^= (uint64_t)t[i - 1] << (8 * (i - 1));
    if (r) h *= m;
    h ^= h >> 47; h *= m; h ^= h >> 47;
    return (uint32_t)(h >> 32);
}
static void SwallowInit(void)
{
    static const char* sizes[] = {"light", "medium", "heavy", "small", "large"};
    static const char* dirs[] = {"front", "back", "left", "right"};
    char b[40];
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 4; j++) { snprintf(b, sizeof b, "hit_%s_%s", sizes[i], dirs[j]); g_swallow[g_nSwallow++] = Thin(b); }
    g_swallow[g_nSwallow++] = Thin("suppressed");
    if (Thin("idle") != 0xFF6F5373u) { g_nSwallow = 0; Log("event names: the hash is not the game's: its staggers are not refused"); }
}
static int Swallow(uint32_t e)
{
    for (int i = 0; i < g_nSwallow; i++) if (g_swallow[i] == e) return 1;
    return 0;
}
static uint64_t TrigDetour(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    if (g_bossUnit && (uint32_t)a == (uint32_t)g_bossUnit && g_stunProof && Swallow((uint32_t)b))
    {
        InterlockedIncrement(&g_swallowed);
        return 0;
    }
    if (g_bossUnit && (uint32_t)a == (uint32_t)g_bossUnit)
    {
        LONG n = InterlockedIncrement(&g_eqHead) - 1;
        if (n - g_eqTail < EQN) g_eq[n % EQN] = (uint32_t)b;
    }
    return s_trig(a, b, c, d);
}
static const char* EvName(uint32_t h)
{
    size_t lo = 0, hi = sizeof kEvents / sizeof kEvents[0];
    while (lo < hi) { size_t m = (lo + hi) / 2; if (kEvents[m].hash == h) return kEvents[m].name; if (kEvents[m].hash < h) lo = m + 1; else hi = m; }
    return NULL;
}
static void AnimWatch(void)
{
    static int hooked;
    static double next;
    if (!hooked && g_now >= next)
    {
        next = g_now + 2;
        size_t xs = 0;
        uintptr_t x = hf->module_base("helldivers2.exe", &xs);
        uintptr_t g = Pointer(game + 0x3326308), api = g ? Pointer(g + 0x18) : 0, t = api ? Pointer(api + 0x370) : 0;
        if (t && t >= x && t < x + xs) { hooked = 1; if (hf->hook(self, t, (void*)TrigDetour, (void**)&s_trig)) Log("its animation events: the trigger could not be hooked"); else Log("its animation events: trigger hooked"); }
    }
    if (!g_nSwallow) SwallowInit();
    uint8_t d[24];
    g_bossUnit = g_boss.entity && Descriptor(g_boss.entity, d) ? (LONG)Word(d + 12) : 0;
    static LONG seenSwallowed;
    if (g_swallowed != seenSwallowed)
    {
        seenSwallowed = g_swallowed;
        g_reactClearUntil = g_now + 1.5;
        static double told;
        if (g_now - told > 3) { told = g_now; Log("  its stagger refused (%ld so far)", (long)g_swallowed); }
    }
    if (g_boss.entity && g_now < g_reactClearUntil)
    {
        uintptr_t am = Pointer(game + 0x33266C8), insts;
        uint32_t i, st = 0, zero = 0;
        if (am && Lookup(am + 0x2330, g_boss.entity, 1u << 16, &i) && (insts = Pointer(am + 0x2350)) && ReadAt(insts + 0xA50u * i + 0x11C, &st, 4) && st)
            hf->write(insts + 0xA50u * i + 0x11C, &zero, 4);
    }
    static unsigned shown;
    while (g_eqTail < g_eqHead)
    {
        uint32_t h = g_eq[g_eqTail % EQN];
        g_eqTail++;
        /* 0.8.9: its walking and shooting filled 0.8.8's 400 lines before the bots staggered it */
        if (h == 0xAE6CC371u || h == 0xFF6F5373u || h == 0x6337D460u || h == 0xF8B62730u || h == 0x2113EA75u || h == 0x1ED3F014u ||
            h == 0xCC4DCD6Cu || h == 0x1D235AB1u || h == 0x49CC8DB1u || h == 0x282D892Cu) continue;
        if (shown++ >= 400) continue;
        const char* nm = EvName(h);
        Log("  its animation: %s (%08x)", nm ? nm : "?", h);
    }
}
static void AiFrame(void)
{
    uint32_t cue = g_aiCue;
    g_aiCue = 0;
    if (!g_boss.entity || !g_aiOn || g_rowsHooked == 1) return;   /* 0.8.0: its rows decide */
    float me[3], p[3];
    uint8_t d[24];
    if (!PlayerPose(me, NULL) || !Descriptor(g_boss.entity, d) || !UnitNode(Word(d + 12), 0, p)) return;
    float m = sqrtf(Dist2(p, me));
    if (!g_aiLast) g_aiLast = g_now;
    if (!cue && !(g_now - g_aiLast > QUIET && m < 45.0f)) return;
    if (g_lockOn && BossTarget() != atomic_load(&g_avatar)) return;   /* only while it is targeting you */
    if (!CanStrike())
    {
        static double told;
        if (g_now - told > 3) { told = g_now; Log("its own attack waits: it %s", g_cantWhy); }
        return;
    }
    int fit[8], n = 0;
    for (int i = 0; i < NMOVES; i++)
        if (g_now >= g_moves[i].ready && m >= g_moves[i].minM && m <= g_moves[i].maxM) fit[n++] = i;
    if (!n) return;
    int i = fit[rand() % n];
    if (!g_moves[i].start()) return;
    g_moves[i].ready = g_now + g_moves[i].cooldown;
    g_moves[i].used++;
    g_aiLast = g_now;
    if (cue) Log("its AI opened fire (%u): it uses its %s at you, %.0f m away (%u times)", cue, g_moves[i].name, m, g_moves[i].used);
    else Log("its AI was quiet %.0f s: it uses its %s at you, %.0f m away (%u times)", QUIET, g_moves[i].name, m, g_moves[i].used);
}

/* ---- 2.0.0: the mod's brain ---- */
static int g_brainOn = 1, g_brained;
static uint32_t g_brainTarget;
static double g_brainRetarget, g_brainTold;
static float g_brainGoal[3];
static volatile LONG g_brainSkips, g_brainDestsRefused;
typedef void (*StateFn)(uintptr_t a, uintptr_t mgr, uint32_t index, uint32_t state, float dt);
static StateFn s_state;
typedef void (*SetDestFn)(void* unused, uint32_t entity, const float* pos);
static SetDestFn s_dest;
static int g_ourDest;
typedef void (*FaceFn)(void* unused, const void* info, const float* dir);
static FaceFn s_face;
typedef void (*SpeedFn)(void* unused, uint32_t entity, float speed);   /* the speed in xmm2 */
static SpeedFn s_speed;
static double g_brainOffSince, g_brainStatusAt;
static int g_brainRootTurns;
/* she has no walk animation to carry her, so the motion job's one position write is pushed toward her goal */
static HfFn_MoveObject s_move;
static volatile uint32_t g_slideEntity;
static volatile float g_slideV[2];
static double g_brainTurnAt, g_brainMovedAt;
static float g_brainFrom[2];
/* in the air: written by the frame, read by the motion job */
static volatile LONG g_flying;
static volatile float g_flyV[2], g_flyZ, g_flyTo[2];
static volatile LONG g_flyBlink;   /* 1: her next move is a jump to g_flyTo */
static volatile LONG g_flyMode = -1, g_flySlid;
typedef void (*SetRotFn)(uintptr_t rotations, uint32_t entity, const float* quat);
static SetRotFn s_setRot;
static void FlyMove(uint8_t* mm, uint32_t index, float dt, uint64_t r9, uint64_t s5, uint64_t s6)
{
    float* row = (float*)(*(uint8_t**)(mm + 0x48D0) + (uintptr_t)index * 0xA4);
    uint8_t* src = *(uint8_t**)(mm + 0x48D8) + (uintptr_t)index * 0x2C;
    float src0[2];
    memcpy(src0, src, sizeof src0);
    float* rec = (float*)(*(uint8_t**)(mm + 0x48C8) + (uintptr_t)index * 0x84);
    int32_t mode;
    memcpy(&mode, src + 0x1C, 4);
    g_flyMode = mode;
    rec[0] = rec[1] = rec[2] = 0;   /* her falling speed: kept, it throws her down the moment she is let go */
    s_move(mm, index, dt, r9, s5, s6);
    rec[0] = rec[1] = rec[2] = 0;
    if (*(const int32_t*)((uint8_t*)rec + 0x3C) != -1) return;   /* rides a parent */
    row[0] = src0[0] + g_flyV[0] * dt; row[1] = src0[1] + g_flyV[1] * dt; row[2] = g_flyZ;
    if (InterlockedExchange(&g_flyBlink, 0)) { row[0] = g_flyTo[0]; row[1] = g_flyTo[1]; }
    memcpy(src, row, 12);
    g_flySlid++;
}
static void MoveDetour(void* motion, uint32_t index, float dt, uint64_t r9, uint64_t s5, uint64_t s6)
{
    if (g_flying && g_boss.entity && motion && dt > 0 && dt <= 0.1f)
    {
        const uint8_t* const* all = *(const uint8_t* const**)((uint8_t*)motion + 0x48B8);
        const uint8_t* mine = all ? all[index] : NULL;
        if (mine && *(const uint32_t*)(mine + 8) == g_boss.entity) { FlyMove((uint8_t*)motion, index, dt, r9, s5, s6); return; }
    }
    s_move(motion, index, dt, r9, s5, s6);
    uint32_t e = g_slideEntity;
    float vx = g_slideV[0], vy = g_slideV[1];
    if (!e || !motion || (!vx && !vy) || dt <= 0 || dt > 0.1f) return;
    const uint8_t* const* objects = *(const uint8_t* const**)((uint8_t*)motion + 0x48B8);
    const uint8_t* object = objects ? objects[index] : NULL;
    if (!object || *(const uint32_t*)(object + 8) != e) return;
    float* row = (float*)(*(uint8_t**)((uint8_t*)motion + 0x48D0) + (uintptr_t)index * 0xA4);
    row[0] += vx * dt; row[1] += vy * dt;
    /* motion starts each frame from the source row: move it too, unless she rides a parent */
    if (*(const int32_t*)(*(uint8_t**)((uint8_t*)motion + 0x48C8) + (uintptr_t)index * 0x84 + 0x3C) == -1)
    {
        float* src = (float*)(*(uint8_t**)((uint8_t*)motion + 0x48D8) + (uintptr_t)index * 0x2C);
        src[0] = row[0]; src[1] = row[1];
    }
}
static int Brained(uint32_t e) { return g_brainOn && g_brained && e && e == g_boss.entity && Alive(e); }
static void StateDetour(uintptr_t a, uintptr_t mgr, uint32_t index, uint32_t state, float dt)
{
    if (g_brained && g_boss.entity && mgr)
    {
        uintptr_t infos = Pointer(mgr + 0x2348), info = infos ? Pointer(infos + 8u * index) : 0;
        uint32_t e = 0;
        if (info && ReadAt(info + 8, &e, 4) && Brained(e)) { InterlockedIncrement(&g_brainSkips); return; }
    }
    s_state(a, mgr, index, state, dt);
}
static void DestDetour(void* unused, uint32_t entity, const float* pos)
{
    if (!g_ourDest && Brained(entity)) { InterlockedIncrement(&g_brainDestsRefused); return; }
    s_dest(unused, entity, pos);
}
static void HookBrain(void)
{
    if (hf->code_matches(game + 0xAA9B20, "40 56 48 83 EC 40 41 83 C1 FE 48 8B F2 41 83 F9 0D") && !hf->hook(self, game + 0xAA9B20, (void*)StateDetour, (void**)&s_state) &&
        hf->code_matches(game + 0x5B36C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 50") && !hf->hook(self, game + 0x5B36C0, (void*)DestDetour, (void**)&s_dest))
        Log("brain: the AiEnemy update and the destination setter hooked");
    else { g_brainOn = 0; Log("brain: OFF (its hooks are not the reviewed code): the boss runs the hybrid"); }
    if (hf->code_matches(game + 0x5B3430, "40 53 48 83 EC 30 3B 15")) s_speed = (SpeedFn)(game + 0x5B3430);
    if (hf->code_matches(game + 0x7F10D0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 30")) s_face = (FaceFn)(game + 0x7F10D0);
    else Log("brain: the face step is not the reviewed code: the boss will not turn");
}
/* the boss and a body's position: its root, and its body centre for aiming */
static int PosOf(uint32_t e, float out[3])
{
    uint8_t d[24];
    return e && Descriptor(e, d) && UnitNode(Word(d + 12), 0, out);
}
/* the nearest of you and the enemies the mod has seen spawn, alive and within 60 m */
static uint32_t FightTarget(void);
static int Skipped(uint32_t e);
static uint32_t PickTarget(const float at[3])
{
    uint32_t set = FightTarget();
    if (set && Alive(set)) return set;
    uint32_t me = atomic_load(&g_avatar), best = 0;
    float bd = 60.0f * 60.0f, p[3];
    if (me && Alive(me) && PosOf(me, p) && Dist2(p, at) < bd) { best = me; bd = Dist2(p, at); }
    for (int i = 0; i < FOES; i++)
    {
        uint32_t e = g_foe[i];
        uint8_t d[24];
        if (!e || Skipped(e) || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !Alive(e) || !PosOf(e, p)) continue;
        float d2 = Dist2(p, at);
        if (d2 < bd) { best = e; bd = d2; }
    }
    return best;
}
static float FacingErr(uint32_t unit, float dx, float dy)
{
    float hip[3], ahead[3];
    float n = sqrtf(dx * dx + dy * dy);
    /* boss_aim (joint 11) sits 2 m ahead of boss (joint 10) along her facing */
    if (n < 0.1f || !UnitNode(unit, 10, hip) || !UnitNode(unit, 11, ahead)) return 180;
    float fx = ahead[0] - hip[0], fy = ahead[1] - hip[1], fn = sqrtf(fx * fx + fy * fy);
    if (fn < 0.01f) return 180;
    float c = (fx * dx + fy * dy) / (fn * n);
    return acosf(c < -1 ? -1 : c > 1 ? 1 : c) * 57.29578f;
}
/* ---- 2.1.0: in the air ---- */
static volatile LONG g_myShots;
#define FLY_UP (g_flyOn ? 4.0f : 0.05f)   /* over the ground */
#define FLY_SPEED 6.0f
#define FLY_ACCEL 7.0f
#define FLY_TURN 3.5f      /* radians a second */
enum { FLY_GLIDE, FLY_HOLD, FLY_SHOOT, FLY_DASH, FLY_LUNGE };
static struct
{
    int on, state;
    double since, last, next, status;
    float spot[3], z, yaw, v[2], from[3];
    unsigned glides, late, shots, blind;
    int up, turned;
    float drift, holdAt[2];   /* how far she moved while shooting: should be 0 */
} g_fly;
/* the ground under a point, looked for from `up` over it; `z` itself when nothing is met */
static float GroundZ(const float at[3], float z, float up, uint32_t unit)
{
    uint32_t id;
    float from[3] = {at[0], at[1], z + up}, down[3] = {0, 0, -1};
    if (!WorldId(&id)) return z;
    float d = FirstWall(id, from, down, 60, unit, 0, UnitOf(atomic_load(&g_avatar)), NULL);
    return d <= 60 ? from[2] - d : z;
}
static int Clear(const float a[3], const float b[3], uint32_t unit, uint32_t target)
{
    uint32_t id;
    float dir[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, n = sqrtf(Dist2(a, b));
    if (n < 1.5f || !WorldId(&id)) return 1;
    for (int i = 0; i < 3; i++) dir[i] /= n;
    int hit = 0;
    float d = FirstWall(id, a, dir, n, unit, UnitOf(target), 0, &hit);
    return hit || d > n - 1.0f;
}
/* a spot around the target: reached in a straight line and seeing it, or the last one tried */
static int AvatarEntity(uint32_t e) { uint8_t d[24]; return Descriptor(e, d) && Quad(d) == AVATAR; }
static void FlySpot(const float p[3], const float t[3], uint32_t unit, uint32_t target)
{
    float base = atan2f(p[1] - t[1], p[0] - t[0]), side = rand() & 1 ? 1.0f : -1.0f;
    int ok = 0;
    for (int i = 0; i < 8 && !ok; i++)
    {
        float turn = (0.5f + 0.35f * (float)(i / 2) + 0.4f * (float)rand() / RAND_MAX) * (i & 1 ? -side : side);
        float r = 14 + 8.0f * (float)rand() / RAND_MAX;
        float s[3] = {t[0] + cosf(base + turn) * r, t[1] + sinf(base + turn) * r, t[2]};
        s[2] = GroundZ(s, t[2], 12, unit) + FLY_UP;
        if (g_flyOn && s[2] < t[2] + 2.5f) s[2] = t[2] + 2.5f;
        memcpy(g_fly.spot, s, sizeof s);
        float chest[3] = {p[0], p[1], p[2] + 0.8f}, there[3] = {s[0], s[1], s[2] + 0.8f}, seen[3] = {t[0], t[1], t[2] + 1.2f};
        ok = Clear(chest, there, unit, 0) && (AvatarEntity(target) || Clear(there, seen, unit, target));   /* a Helldiver may hide */
    }
    if (!ok) g_fly.blind++;
    g_fly.glides++;
    memcpy(g_fly.from, p, sizeof g_fly.from);
    Log("flight: glide %u to %.0f %.0f %.0f, %.0f m away%s", g_fly.glides, (double)g_fly.spot[0], (double)g_fly.spot[1], (double)g_fly.spot[2],
        (double)sqrtf(Dist2(p, g_fly.spot)), ok ? "" : " (no clear one found)");
}
#include "fight.h"
static int Skipped(uint32_t e) { return e == g_fight.skip && g_now < g_fight.skipUntil; }
static float IshFollow(void) { return c_ishFollow; }
static uint32_t GunRound(void) { return g_gunIn ? g_gunRound : 0; }
static void FlyState(int state) { g_fly.state = state; g_fly.since = g_now; }
static void FlyStop(void)
{
    InterlockedExchange(&g_flying, 0);
    if (g_fly.on) Log("flight: off after %u glides (%u late, %u without a clear way), %u attacks", g_fly.glides, g_fly.late, g_fly.blind, g_fly.shots);
    memset(&g_fly, 0, sizeof g_fly);
}
/* Gone from here and there at once, facing them */
static void BlinkTo(const float at[3], const float* t)
{
    g_fly.v[0] = g_fly.v[1] = g_flyV[0] = g_flyV[1] = 0;
    memcpy(g_fly.spot, at, sizeof g_fly.spot);
    g_fly.z = g_flyZ = at[2];
    g_flyTo[0] = at[0]; g_flyTo[1] = at[1];
    InterlockedExchange(&g_flyBlink, 1);
    if (t) g_fly.yaw = remainderf(atan2f(t[1] - at[1], t[0] - at[0]) - 1.5707963f, 6.2831853f);
    FlyState(FLY_HOLD);
}
/* A place `reach` m from them, `way` radians round, with nothing between, 1.5 m up; nearer or further round if it must */
static int PlaceBy(const float t[3], float way, float reach, float room, uint32_t unit, uint32_t target, float out[3])
{
    static const float kTurn[] = {0, 0.4f, -0.4f, 0.8f, -0.8f};
    float seen[3] = {t[0], t[1], t[2] + 1.2f};
    for (int i = 0; i < 10; i++)
    {
        float a = way + kTurn[i % 5] * room, r = i < 5 ? reach : reach * 0.6f;
        float s[3] = {t[0] + cosf(a) * r, t[1] + sinf(a) * r, t[2]};
        s[2] = GroundZ(s, t[2], 6, unit) + 1.5f;
        if (fabsf(s[2] - t[2]) > 5) continue;
        float eye[3] = {s[0], s[1], s[2] + 0.8f};
        if (Clear(seen, eye, unit, target)) { memcpy(out, s, 12); return 1; }
    }
    return 0;
}
static void SkyStart(void)
{
    g_fight.skyDue = 0;
    g_fight.skies++;
    g_fight.skyAt = 0;
    g_fight.skyTo[0] = NAN;
    g_fight.dash[0] = g_fight.dash[1] = 0;
    g_brainTarget = 0;
    FightStep(F_SKY);
    FlyState(FLY_LUNGE);
    Log("fight: SKYBOUND");
}
static void SkyOver(const float p[3], const float* t, uint32_t unit, int step)
{
    g_fight.skyReady = g_now + c_skyCd;
    g_fight.seenPulls = (int)g_pulls;
    FightStep(step);
    FlySpot(p, t ? t : p, unit, g_brainTarget);
    FlyState(FLY_GLIDE);
}
/* Skybound: the rush, the strike, the throw and its shots */
static void SkyFrame(uint32_t unit, const float p[3], const float* t)
{
    uint32_t me = atomic_load(&g_avatar);
    double t0 = g_now - g_fight.since;
    if (!me || !Alive(me)) { SkyOver(p, t, unit, F_IDLE); return; }
    if (!t || g_brainTarget != me) return;
    if (g_fight.step == F_SKY)
    {
        /* she goes for where they stood as she set off, so moving away beats it (Yui) */
        if (isnan(g_fight.skyTo[0])) memcpy(g_fight.skyTo, t, sizeof g_fight.skyTo);
        const float* to = g_fight.skyTo;
        float dx = to[0] - p[0], dy = to[1] - p[1], dist = sqrtf(dx * dx + dy * dy);
        g_fly.spot[0] = p[0]; g_fly.spot[1] = p[1]; g_fly.spot[2] = to[2] + 0.2f;
        int there = dist < 1.8f && fabsf(p[2] - to[2]) < 1.5f, late = t0 > c_skyChase;
        if (!g_fight.skyAt)
        {
            float v = there || late ? 0 : fminf(c_skySpeed, 2 + 6 * dist);
            g_fight.dash[0] = dist > 0.05f && dist > 1.2f ? dx / dist * v : 0;
            g_fight.dash[1] = dist > 0.05f && dist > 1.2f ? dy / dist * v : 0;
            if (there || late) g_fight.skyAt = g_now + (late ? 0 : c_skyWind);
            return;
        }
        if (g_now < g_fight.skyAt) return;
        float up[3] = {0, 0, c_skyUp};
        dx = t[0] - p[0]; dy = t[1] - p[1];
        dist = sqrtf(dx * dx + dy * dy);
        if (dist <= c_skyReach && fabsf(p[2] - t[2]) < 2.5f && Throw(me, up))
        {
            Log("fight: Skybound LANDS, %.1f m away: thrown up", (double)dist);
            g_fight.apex = g_fight.from = t[2];
            g_fight.skyShots = 0;
            g_fight.skyAt = g_now + 0.45;
            FightStep(F_THROW);
            FlyState(FLY_HOLD);
            return;
        }
        Log("fight: Skybound misses, %.1f m away: smoke and back off", (double)dist);
        Smoke(p);
        SkyOver(p, t, unit, F_SMOKE);
        return;
    }
    /* thrown: a shot at the head at a time */
    float head[3];
    if (!UnitNode(UnitOf(me), NODE_HEAD, head)) return;
    if (head[2] > g_fight.apex) g_fight.apex = head[2];
    if (g_fight.skyShots < c_skyShots)
    {
        if (g_now < g_fight.skyAt) return;
        float hand[3] = {p[0], p[1], p[2] + 1}, way[3] = {head[0] - hand[0], head[1] - hand[1], head[2] - hand[2]};
        float n = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        for (int i = 0; i < 3 && n > 0.1f; i++) hand[i] += 0.6f * way[i] / n;
        FireHers(hand, way, GUN);
        g_fight.skyShots++;
        g_fight.skyAt = g_now + 0.35;
        g_fight.skyHurtsUntil = g_now + 0.3;
        return;
    }
    if (g_now < g_fight.skyAt + 0.4) return;
    Log("fight: Skybound over: thrown %.1f m up, %u of its shots landed so far", (double)(g_fight.apex - g_fight.from), g_fight.skyHits);
    SkyOver(p, t, unit, F_IDLE);
}
/* The two smoke moves: smoke, gone, then the sure shots from behind or a Skybound from any side */
static void SmokeMove(int ambush, const float p[3])
{
    float me[3];
    uint32_t you = atomic_load(&g_avatar);
    if (!PosOf(you, me)) return;
    g_fight.smokeReady = g_now + c_smokeCd;
    g_fight.gone = 0;
    g_brainTarget = 0;
    Smoke(ambush ? me : p);
    FightStep(ambush ? F_AMBUSH : F_BLINK);
    FlyState(FLY_HOLD);
    Log("fight: smoke at %s", ambush ? "you" : "her feet");
}
static void SmokeMoveFrame(uint32_t unit, const float p[3], const float* t)
{
    uint32_t you = atomic_load(&g_avatar);
    double t0 = g_now - g_fight.since;
    float at[3], me[3], aim[3];
    if (!you || !Alive(you)) { SkyOver(p, t, unit, F_IDLE); return; }
    if (!g_fight.gone)
    {
        if (t0 < c_hide || !t || g_brainTarget != you) return;
        if (!PlayerPose(me, aim)) return;
        int ambush = g_fight.step == F_AMBUSH;
        float way = ambush ? 6.2831853f * rand() / RAND_MAX : atan2f(-aim[1], -aim[0]);
        if (!PlaceBy(me, way, ambush ? c_ambush : c_behind, ambush ? 4 : 1, unit, you, at))
        {
            Log("fight: no free place %s: she stays", ambush ? "round you" : "behind you");
            SkyOver(p, t, unit, F_IDLE);
            return;
        }
        BlinkTo(at, me);
        Log("fight: she is %s, %.1f m away", ambush ? "round you" : "behind you", (double)sqrtf(Dist2(at, me)));
        if (ambush) { g_fight.ambushes++; SkyStart(); return; }
        g_fight.blinks++;
        g_fight.gone = 1;
        g_fight.since = g_now;
        return;
    }
    if (g_fight.firing)
    {
        if (g_barrageLeft > 0) return;
        Log("fight: her sure shots over: %u of %d did not follow you lying down", g_fightLost, c_blinkShots);
        SkyOver(p, t, unit, F_IDLE);
        return;
    }
    if (t0 < c_pause) return;
    g_fightLost = 0;
    g_fight.firing = StartGun(P_SURE, c_blinkShots, 0, 1, 60.0f / c_rpm);
    FlyState(FLY_SHOOT);
}
/* A clear line to an enemy before she fires: 1 yes (always for a Helldiver: they may take cover), 0 she moves for one,
 * -1 none found after `most` moves */
static int FindLine(uint32_t unit, const float p[3], const float* t, int most)
{
    float eye[3] = {p[0], p[1], p[2] + 1.0f}, seen[3] = {t[0], t[1], t[2] + 1.0f};
    if (g_fly.state == FLY_GLIDE) return 0;
    if (AvatarEntity(g_brainTarget) || Clear(eye, seen, unit, g_brainTarget)) return 1;
    if (g_fight.moved >= most) return -1;
    g_fight.moved++;
    FlySpot(p, t, unit, g_brainTarget);
    FlyState(FLY_GLIDE);
    return 0;
}
/* The fight's steps, each frame she is up */
static void FightFlight(uint32_t unit, const float p[3], const float* t, float err)
{
    double t0 = g_now - g_fight.since;
    float gap = 60.0f / c_rpm;
    switch (g_fight.step)
    {
    case F_DROP:
        if (fabsf(g_fly.z - g_fly.spot[2]) > 0.3f && t0 < 15) return;
        if (!g_gunIn && t0 < 15) return;
        FightTargets(p, unit);
        FightStep(F_SWEEP);
        g_brainTarget = 0;
        return;
    case F_SWEEP:
        if (g_fight.firing)
        {
            if (g_barrageLeft > 0) return;
            g_fight.sweeps++;
            g_fight.next++;
            FightStep(F_SWEEP);
            g_brainTarget = 0;
            return;
        }
        if (g_fight.next >= g_fight.ntodo) { g_brainTarget = 0; FightStep(F_IDLE); g_fight.since = g_now - c_idle + 1.5; return; }
        if (!Alive(g_fight.todo[g_fight.next]) || (t0 > 4 + 7 * g_fight.moved && g_fly.state != FLY_GLIDE)) { g_fight.next++; g_brainTarget = 0; g_fight.since = g_now; return; }
        if (!t || g_brainTarget != g_fight.todo[g_fight.next] || err > 12 || t0 < 0.5) return;
        switch (FindLine(unit, p, t, 2))
        {
        case 0: return;
        case -1: g_fight.next++; g_brainTarget = 0; FightStep(F_SWEEP); return;
        }
        g_fight.firing = StartGun(P_ARC, (int)(c_sweepS * c_passes / gap), c_arc, c_passes, gap);
        FlyState(FLY_SHOOT);
        return;
    case F_BURST:
        if (g_fight.firing)
        {
            if (g_barrageLeft > 0) return;
            g_fight.bursts++;
            if (g_fight.phase >= 3 && g_now >= g_fight.llReady)
            {
                g_fight.lls++;
                g_fight.llReady = g_now + c_llCd;
                g_fight.llUntil = g_now + c_llS;
                Log("fight: Lock & Load: another burst at once");
                FightStep(F_BURST);
                FlyState(FLY_HOLD);
                return;
            }
            g_fight.seenPulls = (int)g_pulls;
            FightStep(F_IDLE);
            FlySpot(p, t ? t : p, unit, g_brainTarget);
            FlyState(FLY_GLIDE);
            return;
        }
        if (g_fly.state != FLY_HOLD || !t) { if (g_fly.state == FLY_SHOOT) FlyState(FLY_HOLD); return; }
        if (err > 12 && t0 < 3) return;
        switch (FindLine(unit, p, t, 3))
        {
        case 0: return;
        case -1:
            g_fight.skip = g_brainTarget;
            g_fight.skipUntil = g_now + 15;
            Log("fight: no clear line to enemy %u: left alone for 15 s", g_brainTarget);
            g_brainTarget = 0;
            FightStep(F_BURST);
            return;
        }
        g_fight.firing = StartGun(P_SHOTS, c_shots, c_spread, 1, gap);
        FlyState(FLY_SHOOT);
        return;
    case F_ISH:
        g_fight.ishHurtsUntil = g_fight.firing ? g_now + 0.6 : 0;
        if (g_fight.firing)
        {
            if (g_barrageLeft > 0) return;
            g_fight.ishes++;
            g_fight.ishReady = g_now + c_ishCd;
            g_fight.seenPulls = (int)g_pulls;
            FightStep(F_IDLE);
            FlySpot(p, t ? t : p, unit, g_brainTarget);
            FlyState(FLY_GLIDE);
            return;
        }
        if (!t || g_fly.state == FLY_GLIDE) return;
        if (err > 12 && t0 < 15) return;
        g_fight.firing = StartGun(P_ISH, (int)(c_ishS * c_ishRate), c_ishCone, 1, 1 / c_ishRate);
        if (g_fight.firing) Log("fight: ISHBOSHETH");
        FlyState(FLY_SHOOT);
        return;
    case F_IDLE:
        if (g_fight.phase >= 3 && g_now >= g_fight.ishReady && g_fly.state != FLY_DASH) { FightStep(F_ISH); FlyState(FLY_HOLD); g_brainTarget = 0; return; }
        if (g_fly.state == FLY_SHOOT) FlyState(FLY_HOLD);
        if (g_fly.state == FLY_DASH) return;
        if (g_fight.phase >= 2)
        {
            float me[3], near2 = c_skyRange * c_skyRange;
            uint32_t you = atomic_load(&g_avatar);
            int close = you && Alive(you) && PosOf(you, me) && (me[0] - p[0]) * (me[0] - p[0]) + (me[1] - p[1]) * (me[1] - p[1]) < near2;
            if (g_fight.skyDue || (close && g_now >= g_fight.skyReady)) { SkyStart(); return; }
        }
        if (FightDodge(p, t, unit)) { FlyState(FLY_DASH); return; }
        if (t0 < c_idle || g_fly.state != FLY_HOLD || !t) return;
        if (g_fight.phase >= 2 && g_now >= g_fight.smokeReady && atomic_load(&g_avatar) && Alive(atomic_load(&g_avatar)))
        {
            SmokeMove(g_fight.ambushNext, p);
            g_fight.ambushNext = !g_fight.ambushNext;
            return;
        }
        FightStep(F_BURST);
        return;
    case F_SKY:
    case F_THROW:
        SkyFrame(unit, p, t);
        return;
    case F_BLINK:
    case F_AMBUSH:
        SmokeMoveFrame(unit, p, t);
        return;
    case F_SMOKE:
        if (t0 < c_skyWait || g_fly.state == FLY_GLIDE) return;
        FightStep(F_SPRAY);
        return;
    case F_SPRAY:
        if (g_fight.firing)
        {
            if (g_barrageLeft > 0) return;
            FightStep(F_TIRED);
            g_fight.tiredFor = c_tired0 + (c_tired1 > c_tired0 ? c_tired1 - c_tired0 : 0) * rand() / RAND_MAX;
            Log("fight: tired for %.1f s", g_fight.tiredFor);
            FlyState(FLY_HOLD);
            return;
        }
        if (!t || (err > 12 && t0 < 3)) return;
        g_fight.firing = StartGun(P_SHOTS, c_spray, c_spraySpread, 1, gap);
        FlyState(FLY_SHOOT);
        return;
    case F_TIRED:
        g_fight.seenPulls = (int)g_pulls;
        if (t0 >= g_fight.tiredFor) FightStep(F_IDLE);
        return;
    case F_WON:
        if (g_fly.state != FLY_HOLD) FlyState(FLY_HOLD);
        return;
    }
}
static void FlyFrame(uint32_t unit, const float p[3], const float* t)
{
    float dt = (float)(g_now - g_fly.last);
    if (!g_fly.on)
    {
        memset(&g_fly, 0, sizeof g_fly);
        g_fly.on = 1;
        g_fly.up = g_flyOn;
        g_fly.z = p[2];
        g_fly.yaw = t ? atan2f(t[1] - p[1], t[0] - p[0]) - 1.5707963f : 0;
        memcpy(g_fly.spot, p, sizeof g_fly.spot);
        g_fly.spot[2] = GroundZ(p, p[2], 1.5f, unit) + FLY_UP;
        g_fly.next = g_now + 2;   /* up first */
        if (g_fight.on && g_fight.step == F_DROP) g_fly.z = g_fly.spot[2] + c_drop;
        FlyState(FLY_HOLD);
        dt = 0;
        Log("flight: up from %.1f to %.1f (raycast %s)", (double)p[2], (double)g_fly.spot[2], g_raycast ? "ready" : "OFF: she does not see walls or ground");
    }
    g_fly.last = g_now;
    if (g_fly.up != g_flyOn || !g_flyOn)
    {
        g_fly.up = g_flyOn;
        g_fly.spot[2] = GroundZ(p, p[2], 1.5f, unit) + FLY_UP;
    }
    if (dt > 0.1f) dt = 0.1f;
    float dx = g_fly.spot[0] - p[0], dy = g_fly.spot[1] - p[1], left = sqrtf(dx * dx + dy * dy), want[2] = {0, 0};
    float tx = t ? t[0] - p[0] : 0, ty = t ? t[1] - p[1] : 0, dist = sqrtf(tx * tx + ty * ty), err = 180;
    if (g_fly.state == FLY_GLIDE)
    {
        float v = fminf(FLY_SPEED, 0.4f + 1.6f * left);
        if (left > 0.01f) { want[0] = dx / left * v; want[1] = dy / left * v; }
        int late = g_now - g_fly.since > 7;
        if (left < 0.5f || late)
        {
            if (late) g_fly.late++;
            Log("flight: %s after %.1f s, %.1f m gone, %.1f m short", late ? "LATE (blocked?), stops here" : "there", g_now - g_fly.since,
                (double)sqrtf(Dist2(p, g_fly.from)), (double)left);
            want[0] = want[1] = 0;
            g_fly.next = g_now + 0.6;
            FlyState(FLY_HOLD);
        }
    }
    float ax = want[0] - g_fly.v[0], ay = want[1] - g_fly.v[1], a = sqrtf(ax * ax + ay * ay), step = FLY_ACCEL * dt;
    if (g_fly.state != FLY_GLIDE) step *= 2;
    if (a > step && a > 0) { ax *= step / a; ay *= step / a; }
    g_fly.v[0] += ax; g_fly.v[1] += ay;
    if (g_fly.state == FLY_LUNGE) memcpy(g_fly.v, g_fight.dash, sizeof g_fly.v);
    if (g_fly.state == FLY_DASH)
    {
        int over = g_now >= g_fight.dodgeUntil;
        for (int i = 0; i < 2; i++) g_fly.v[i] = over ? 0 : g_fight.dash[i];
        if (over) { memcpy(g_fly.spot, p, 8); g_fly.spot[2] = GroundZ(p, p[2], 1.5f, unit) + FLY_UP; FlyState(FLY_HOLD); }
    }
    float dz = g_fly.spot[2] - g_fly.z, up = (g_fight.on && g_fight.step == F_DROP ? 4.5f : g_fly.state == FLY_LUNGE ? 9.0f : 2.5f) * dt;
    g_fly.z += dz > up ? up : dz < -up ? -up : dz;
    if (t && dist > 0.5f)
    {
        float wantYaw = atan2f(ty, tx) - 1.5707963f, d = remainderf(wantYaw - g_fly.yaw, 6.2831853f), most = FLY_TURN * dt;
        g_fly.yaw = remainderf(g_fly.yaw + (d > most ? most : d < -most ? -most : d), 6.2831853f);
        err = FacingErr(unit, tx, ty);
    }
    g_flyV[0] = g_fly.v[0]; g_flyV[1] = g_fly.v[1];
    /* a slow bob, held while she shoots */
    static float bob;
    if (!g_flyOn) bob = 0;
    else if (g_fly.state != FLY_SHOOT) bob = 0.12f * sinf((float)fmod(g_now * 1.8, 6.2831853));
    g_flyZ = g_fly.z + bob;
    InterlockedExchange(&g_flying, 1);
    /* the rotation manager keeps and writes her turn; her AI character's wanted facing is kept the same */
    uintptr_t rotations = Pointer(game + 0x33264A0);
    uint32_t ri;
    if (s_setRot && rotations && Lookup(rotations + 0x38, g_boss.entity, 1u << 16, &ri))
    {
        float q[4] = {0, 0, sinf(g_fly.yaw / 2), cosf(g_fly.yaw / 2)};
        s_setRot(rotations, g_boss.entity, q);
        g_fly.turned++;
    }
    if (s_face)
    {
        uint8_t info[16] = {0};
        float dir[3] = {-sinf(g_fly.yaw), cosf(g_fly.yaw), 0};
        memcpy(info + 8, &g_boss.entity, 4);
        s_face(NULL, info, dir);
    }

    if (g_now >= g_fly.status)
    {
        g_fly.status = g_now + 2;
        Log("flight: %s at %.1f %.1f %.1f (wanted height %.1f), %.1f m/s, target %u %.0f m, %.0f deg off; motion mode %ld, slid %ld, turned %d; trigger pulls since the last line %ld, your hits on her so far %u",
            g_fly.state == FLY_GLIDE ? "gliding" : g_fly.state == FLY_SHOOT ? "SHOOTING" : g_fly.state == FLY_DASH ? "dodging" : g_fly.state == FLY_LUNGE ? "RUSHING" : "holding", (double)p[0], (double)p[1], (double)p[2], (double)g_flyZ,
            (double)sqrtf(g_fly.v[0] * g_fly.v[0] + g_fly.v[1] * g_fly.v[1]), g_brainTarget, (double)dist, (double)err, (long)g_flyMode, (long)g_flySlid, g_fly.turned,
            (long)InterlockedExchange(&g_myShots, 0), g_boss.fromPlayer);
    }
    if (g_fight.on) { FightFlight(unit, p, t, err); return; }
    if (g_barrageLeft > 0 && g_fly.state != FLY_SHOOT)   /* a pattern from the key: she stops for it too */
    {
        g_fly.drift = 0;
        g_fly.holdAt[0] = p[0]; g_fly.holdAt[1] = p[1];
        FlyState(FLY_SHOOT);
    }
    if (g_fly.state == FLY_SHOOT)
    {
        float hx = p[0] - g_fly.holdAt[0], hy = p[1] - g_fly.holdAt[1], h = sqrtf(hx * hx + hy * hy);
        if (h > g_fly.drift) g_fly.drift = h;
        if (g_barrageLeft > 0 || g_now - g_fly.since < 1.2) return;
        Log("flight: attack over, she moved %.2f m while shooting", (double)g_fly.drift);
        g_fly.next = g_now + 0.5;
        g_fly.shots++;
        FlySpot(p, t ? t : p, unit, g_brainTarget);
        FlyState(FLY_GLIDE);
        return;
    }
    if (g_fly.state != FLY_HOLD || g_now < g_fly.next || !t) return;
    if (dist > 45 || !g_aiOn) { FlySpot(p, t, unit, g_brainTarget); FlyState(FLY_GLIDE); return; }
    if (err > 25)
    {
        if (g_now - g_fly.since < 5) return;
        Log("flight: still %.0f deg off after 5 s: attacks anyway", (double)err);
    }
    int fit[8], n = 0;
    for (int i = 0; i < NMOVES; i++)
        if (g_now >= g_moves[i].ready && dist >= g_moves[i].minM && dist <= g_moves[i].maxM) fit[n++] = i;
    int i = n ? fit[rand() % n] : -1;
    if (i < 0 || !g_moves[i].start())
    {
        if (g_now - g_fly.since > 3) { FlySpot(p, t, unit, g_brainTarget); FlyState(FLY_GLIDE); }
        return;
    }
    g_barrageAi = 0;
    g_moves[i].ready = g_now + g_moves[i].cooldown * 0.5;   /* the glides space them out already */
    g_moves[i].used++;
    g_fly.drift = 0;
    g_fly.holdAt[0] = p[0]; g_fly.holdAt[1] = p[1];
    FlyState(FLY_SHOOT);
    Log("flight: holds and fires its %s at %s, %.0f m, %.0f deg off", g_moves[i].name, g_brainTarget == atomic_load(&g_avatar) ? "you" : "an enemy", (double)dist, (double)err);
}
static void KeyFly(void)
{
    g_flyOn = !g_flyOn;
    int flyer = g_bossRes == g_hinaFlyRes;
    Log("Ctrl+Alt+F: %s", g_flyOn ? "up in the air" : flyer ? "down at the ground" : "down, on foot");
    if (!g_flyOn && !flyer) FlyStop();
}
static void BrainFrame(void)
{
    uint8_t d[24];
    float p[3], t[3];
    if (!g_boss.entity || !g_brainOn || !s_state || !Alive(g_boss.entity) || !Descriptor(g_boss.entity, d) || !UnitNode(Word(d + 12), 0, p)) { g_slideEntity = 0; if (g_fly.on) FlyStop(); return; }
    uint32_t unit = Word(d + 12);
    if (!g_brained)
    {
        HfFn_SetBehaviour set = hf_fn_SetBehaviour(self);
        if (set) set(NULL, g_boss.entity, 22u);
        g_brained = 1;
        memset(g_brainGoal, 0, sizeof g_brainGoal);
        g_brainOffSince = 0;
        if (s_speed) s_speed(NULL, g_boss.entity, 4.0f);
        Log("brain: the boss's own AI is off (its update skipped, its behaviour idle): the mod drives it");
    }
    if (g_now >= g_brainRetarget || !g_brainTarget || !Alive(g_brainTarget))
    {
        uint32_t was = g_brainTarget;
        g_brainTarget = PickTarget(p);
        g_brainRetarget = g_now + 2;
        if (g_brainTarget != was) Log("brain: target %u (%s)", g_brainTarget, !g_brainTarget ? "none" : g_brainTarget == atomic_load(&g_avatar) ? "you" : "an enemy");
    }
    uint32_t me = atomic_load(&g_avatar);
    g_aim = g_brainTarget == me ? 0 : g_brainTarget;
    int seen = g_brainTarget && PosOf(g_brainTarget, t);
    if ((g_flyOn || g_bossRes == g_hinaFlyRes) && s_move)
    {
        g_slideEntity = 0;
        FlyFrame(unit, p, seen ? t : NULL);
        return;
    }
    if (!seen) { g_slideEntity = 0; return; }
    float dx = t[0] - p[0], dy = t[1] - p[1], dist = sqrtf(dx * dx + dy * dy);
    /* keep 12-20 m: walk to 16 m of it along the line between them */
    _Alignas(16) float goal[4] = {p[0], p[1], p[2], 0};
    if (dist > 20 || dist < 12)
    {
        float k = (dist - 16) / (dist > 0.1f ? dist : 0.1f);
        goal[0] = p[0] + dx * k; goal[1] = p[1] + dy * k; goal[2] = t[2];
    }
    float gx = goal[0] - g_brainGoal[0], gy = goal[1] - g_brainGoal[1];
    if (gx * gx + gy * gy > 4 && s_dest)
    {
        memcpy(g_brainGoal, goal, 12);
        g_ourDest = 1;
        s_dest(NULL, g_boss.entity, goal);
        g_ourDest = 0;
    }
    /* slide 4 m/s toward the goal until within 1.5 m (MoveDetour applies it) */
    {
        float gx2 = g_brainGoal[0] - p[0], gy2 = g_brainGoal[1] - p[1], gd = sqrtf(gx2 * gx2 + gy2 * gy2);
        int go = s_move && (g_brainGoal[0] || g_brainGoal[1]) && gd > 1.5f;
        g_slideV[0] = go ? gx2 / gd * 4.0f : 0; g_slideV[1] = go ? gy2 / gd * 4.0f : 0;
        g_slideEntity = g_boss.entity;
    }
    if (s_face && dist > 0.5f)
    {
        uint8_t info[16] = {0};
        float dir[3] = {dx / dist, dy / dist, 0};
        memcpy(info + 8, &g_boss.entity, 4);
        s_face(NULL, info, dir);
    }
    float err = FacingErr(unit, dx, dy);
    /* the face step alone has not turned her: her root straight at the target */
    if (err > 25)
    {
        if (!g_brainOffSince) g_brainOffSince = g_now;
        if (g_now - g_brainOffSince > 1.5 && g_now >= g_brainTurnAt)
        {
            HfFn_UnitTeleportLocalRotation turn = hf_fn_UnitTeleportLocalRotation(self);
            float yaw = atan2f(dy, dx) - 1.5707963f, q[4] = {0, 0, sinf(yaw / 2), cosf(yaw / 2)};
            if (turn) { turn(unit, 0, q); g_brainRootTurns++; g_brainTurnAt = g_now + 0.25; }
        }
    }
    else g_brainOffSince = 0;
    if (g_now >= g_brainStatusAt)
    {
        uint8_t nav[0xA8];
        uintptr_t nm = Pointer(game + 0x3326418), recs, rec = 0;
        uint32_t ni;
        if (nm && Lookup(nm + 0x30, g_boss.entity, 1048576, &ni) && ni < 65536 && (recs = Pointer(nm + 0x50))) rec = recs + 0xA8u * ni;
        int hasNav = rec && ReadAt(rec, nav, sizeof nav);
        float mx = p[0] - g_brainFrom[0], my = p[1] - g_brainFrom[1];
        Log("brain: moved %.1f m in %.0f s", (double)sqrtf(mx * mx + my * my), g_brainMovedAt ? g_now - g_brainMovedAt : 0.0);
        g_brainFrom[0] = p[0]; g_brainFrom[1] = p[1]; g_brainMovedAt = g_now;
        g_brainStatusAt = g_now + 2;
        Log("brain: target %u %.0f m, %.0f deg off (root turned %d times); goal %.0f %.0f, nav %s dest %.0f %.0f active %u speed %.1f; %ld updates skipped, %ld destinations refused",
            g_brainTarget, (double)dist, (double)err, g_brainRootTurns, (double)g_brainGoal[0], (double)g_brainGoal[1], hasNav ? "read" : "NONE",
            hasNav ? (double)*(float*)(nav + 0x60) : 0.0, hasNav ? (double)*(float*)(nav + 0x64) : 0.0, hasNav ? Word(nav + 0x10) : 0,
            hasNav ? (double)*(float*)(nav + 0x94) : 0.0, (long)g_brainSkips, (long)g_brainDestsRefused);
    }
    if (err > 25 || !g_aiOn || g_barrageLeft > 0 || g_grenWhen) return;
    int fit[8], n = 0;
    for (int i = 0; i < NMOVES; i++)
        if (g_now >= g_moves[i].ready && dist >= g_moves[i].minM && dist <= g_moves[i].maxM) fit[n++] = i;
    if (!n) return;
    int i = fit[rand() % n];
    if (!g_moves[i].start()) return;
    g_barrageAi = 0;   /* the brain's: not cut short by its AI's line of sight checks */
    g_moves[i].ready = g_now + g_moves[i].cooldown;
    g_moves[i].used++;
    Log("brain: its %s at %s, %.0f m, %.0f deg off (%u times)", g_moves[i].name, g_brainTarget == me ? "you" : "an enemy", dist, err, g_moves[i].used);
    if (g_now - g_brainTold > 10)
    {
        g_brainTold = g_now;
        Log("brain: %ld updates skipped, %ld other destinations refused", (long)g_brainSkips, (long)g_brainDestsRefused);
    }
}
static void KeyBrain(void)
{
    g_brainOn = !g_brainOn;
    Log("Ctrl+Alt+M: the brain %s", g_brainOn ? "on (from the next spawn)" : "off: the boss gets its AI back (1.0.3's hybrid)");
    if (!g_brainOn) g_brained = 0;
}
static void KeyAi(void)
{
    g_aiOn = !g_aiOn;
    g_rowsOn = g_aiOn;
    Log("Ctrl+Alt+B: its own attack rows %s", g_aiOn ? "on" : "off");
}

/* ---- the boss ---- */
/* 2.1.4: her body beside a plain SEAF's: where it is, its filter, its engine record and physics body */
static uint32_t g_bodySeaf;
static double g_bodyNext;
static unsigned g_bodyTold;
static void BodyLog(uint32_t e, const char* what)
{
    uint8_t d[24], header[56], rec[64], body[160];
    float p[3] = {0}, a[3] = {0};
    uint32_t index = 0;
    HfFn_UnitActorByName by = hf_fn_UnitActorByName(self);
    if (!e || !by || !Descriptor(e, d) || !UnitNode(Word(d + 12), 0, p)) return;
    uint32_t unit = Word(d + 12), id = by(unit, 0x645BE750u, &index);
    if (id == ~0u) { Log("body of %s %u: none", what, e); return; }
    float me[3], aim[3];
    uint32_t wid;
    if (PlayerPose(me, aim) && WorldId(&wid))
    {
        for (int k = 0; k < 4; k++)
        {
            float from[3] = {me[0], me[1], me[2] + 1.6f}, dir[3] = {p[0] - me[0], p[1] - me[1], p[2] + 0.3f + 0.5f * k - from[2]};
            float len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
            if (len < 1) break;
            for (int i = 0; i < 3; i++) dir[i] /= len;
            uint8_t hits[16 * 44];
            memset(hits, 0, sizeof hits);
            uint32_t n = g_raycast(wid, from, dir, len + 3, 2, 1, 0, 0x80000009u, UnitOf(atomic_load(&g_avatar)), hits, 16), on = 0;
            for (uint32_t i = 0; i < n && i < 16; i++) if (Word(hits + 44u * i + 28) == unit) on = 1;
            char l[600] = "";
            for (uint32_t i = 0; i < n && i < 16 && k == 1; i++)
            {
                float hd;
                memcpy(&hd, hits + 44u * i + 24, 4);
                uint32_t hu = Word(hits + 44u * i + 28), ha = Word(hits + 44u * i + 32);
                uintptr_t o = hu ? UnitObject(hu) : 0;
                (void)o;
                if (fabsf(hd - len) < 2.0f && strlen(l) < 520) snprintf(l + strlen(l), sizeof l - strlen(l), " [%.2f unit %08X actor %08X filter %08X]", (double)(hd - len), hu, ha, ActorFilter(ha, hu));
            }
            if (k == 1) Log("  within 2 m of %s:%s", what, l);
            Log("  a ray from you at %.1f m up %s %s: %u hits, %s", 0.3 + 0.5 * k, what, on ? "MEETS it" : "misses it", n, on ? "yes" : "no");
        }
    }
    Log("  hits on the boss: calculated %ld, blasts dispatched %ld, emitted %ld", (long)g_calcHits, (long)g_blastHits, (long)g_emitHits);
    uintptr_t api = Pointer(game + 0x3326338);
    typedef void (*PosFn)(uint32_t actor, float* out);
    PosFn pos = api ? (PosFn)Pointer(api + 0x50) : NULL;
    if (pos) pos(id, a);
    Log("body of %s %u (unit %08X at %.1f %.1f %.1f): actor %08X at %.1f %.1f %.1f, filter %08X", what, e, unit, (double)p[0], (double)p[1], (double)p[2], id, (double)a[0], (double)a[1], (double)a[2], ActorFilter(id, unit));
    uint32_t world = id >> 30, layout, stride, data;
    uintptr_t pool = exe + 0x2369B00 + 64u * ((id >> 28 & 3) + 10 * world);
    if (!ReadAt(pool, header, 56)) return;
    layout = Word(header + 28); stride = layout & 65535; data = layout >> 24;
    if (!ReadAt((uintptr_t)Quad(header) + (uintptr_t)(id & Word(header + 40)) * stride + data, rec, 64)) return;
    char t[700] = "";
    for (int i = 0; i < 16; i++) snprintf(t + strlen(t), sizeof t - strlen(t), " %08X", Word(rec + 4 * i));
    Log("  record:%s", t);
    uintptr_t physics = Pointer(exe + 0x27BA8A8 + 176u * world), bodies = physics ? Pointer(physics + 24) : 0;
    if (!bodies || !ReadAt(bodies + 160u * (Word(rec + 20) & 0xFFFFFF), body, 160)) return;
    t[0] = 0;
    for (int i = 0; i < 40; i++) snprintf(t + strlen(t), sizeof t - strlen(t), " %08X", Word(body + 4 * i));
    Log("  physics body:%s", t);
}
static void BodyFrame(void)
{
    if (g_now < g_bodyNext || g_bodyTold > 40) return;
    g_bodyNext = g_now + 3;
    if (g_boss.entity) { BodyLog(g_boss.entity, "the boss"); g_bodyTold++; }
    if (g_bodySeaf) { BodyLog(g_bodySeaf, "a plain SEAF"); if (!Alive(g_bodySeaf)) g_bodySeaf = 0; g_bodyTold++; }
}
static void Report(const char* why)
{
    uint8_t d[24];
    float p[3], me[3] = {0};
    uint32_t mask = 0;
    char per[64];
    int haveMe = PlayerPose(me, NULL);
    if (!Descriptor(g_boss.entity, d) || Quad(d) != g_bossRes || !UnitNode(Word(d + 12), 0, p)) { Log("boss %u: gone (%s)", g_boss.entity, why); g_boss.entity = 0; return; }
    int has = MaskOf(g_boss.entity, &mask);
    PerceiverText(g_boss.entity, per, sizeof per);
    Log("boss %u (%s): %.1f m from you, moved %.1f m; mask %s%u (wanted %u, rewritten %u times), %s; hit you %u, hit others %u; "
        "hit by you %u, by others %u; damage taken %.0f (after the 1/20, 1/100 from others on its own side); stuns refused %ld, staggers refused %ld, downs refused %ld, hits with push/stagger cleared %ld; spawns held %ld",
        g_boss.entity, why, haveMe ? sqrtf(Dist2(p, me)) : -1.0f, sqrtf(Dist2(p, g_boss.start)), has ? "" : "? ", mask, g_boss.mask,
        g_boss.rewrites, per, g_boss.toPlayer, g_boss.toOthers, g_boss.fromPlayer, g_boss.fromOthers, g_boss.taken, (long)g_stunsRefused, (long)g_staggersRefused, (long)g_downsRefused, (long)g_pushesRefused, (long)g_spawnsHeld);
    char ref[200] = "";
    static long shown;
    long total = 0;
    for (int i = 0; i < 16; i++) total += g_refused[i].n;
    if (total == shown) return;
    shown = total;
    for (int i = 0; i < 16 && g_refused[i].ability && strlen(ref) < 180; i++)
    {
        char one[24];
        snprintf(one, sizeof one, " %u x%ld", g_refused[i].ability, (long)g_refused[i].n);
        strcat(ref, one);
    }
    if (ref[0]) Log("  its reactions refused:%s", ref);
}

static void BossFrame(void)
{
    if (!g_boss.entity) return;
    if (g_now >= g_boss.nextCheck)
    {
        uint32_t m = 0;
        g_boss.nextCheck = g_now + 0.5;
        if (MaskOf(g_boss.entity, &m) && m != g_boss.mask)
        {
            Log("boss %u: its mask became %u: written back to %u", g_boss.entity, m, g_boss.mask);
            SetSide(g_boss.entity, g_boss.mask);
            g_boss.rewrites++;
        }
    }
    if (g_now >= g_boss.next && g_now <= g_boss.until) { g_boss.next = g_now + 1; Report("watch"); }
}

/* You on a side of your own (P): the SEAF keeps its own side and the enemies theirs, so all three fight each other.
 * 0.3.2's boss on the enemy's side still escorted you and never fired: this tries whether a SEAF shoots a Helldiver
 * that shares no side with it. */
#define MY_SIDE 16u
static uint32_t g_meOrig;
static int g_meAlone, g_meRewrites, g_meAuto;
static double g_meCheck;
static void KeySide(void)
{
    uint32_t me = atomic_load(&g_avatar), m = 0;
    if (!me) { Log("Ctrl+Alt+P: you are not readable (fire a shot first)"); return; }
    if (!g_meAlone)
    {
        if (!MaskOf(me, &m)) { Log("Ctrl+Alt+P: your side is not readable"); return; }
        if (!SetSide(me, MY_SIDE)) { Log("Ctrl+Alt+P: your side could not be written"); return; }
        g_meOrig = m; g_meAlone = 1; g_meRewrites = 0;
        Log("Ctrl+Alt+P: you %u: mask %u -> %u, a side of your own (SEAF, your sentries and the enemies may all shoot you); P again puts you back", me, m, MY_SIDE);
    }
    else
    {
        int ok = SetSide(me, g_meOrig);
        Log("Ctrl+Alt+P: you %u: back to mask %u%s (rewritten %d times while alone)", me, g_meOrig, ok ? "" : " (NOT written)", g_meRewrites);
        g_meAlone = 0;
    }
}
static void SideFrame(void)
{
    if (!g_meAlone || g_now < g_meCheck) return;
    g_meCheck = g_now + 0.5;
    uint32_t me = atomic_load(&g_avatar), m = 0;
    if (me && MaskOf(me, &m) && m != MY_SIDE && SetSide(me, MY_SIDE))
    {
        g_meRewrites++;
        if (g_meRewrites <= 5) Log("your side had gone back to mask %u: %u written again", m, MY_SIDE);
    }
}
static void KeySpawn(int rogue)
{
    float me[3], aim[3];
    uint64_t res = 0;
    if (g_boss.entity) { Log("Ctrl+Alt+H: a boss is out already (Ctrl+Alt+J takes it away)"); return; }
    int model = KbUnitLoaded(hf->resource_hash(HINA_UNIT));
    uint32_t stride = 0;
    /* its own behaviour record is there only if the game's entity data took the flying entity */
    int flyer = g_flyOn && g_hinaFlyRes && hf->component_record && hf->component_record("BehaviorComponentData", g_hinaFlyRes, &stride);
    g_bossRes = !g_hinaRes || !model ? SEAF : flyer ? g_hinaFlyRes : g_hinaRes;
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    Log("her body for hits: %s", can && (can(UINT64_C(0x5F7203C8F280DAB8), hf->resource_hash(HINA_UNIT)) & 1) ? "loaded" : "NOT loaded: shots go through her");
    Log("the boss will be: %s", g_bossRes == SEAF ? "a plain SEAF" : flyer ? "Hina with the Watcher's movement" : g_flyOn ? "Hina with the SEAF's movement, lifted (the flying entity is not there)" : "Hina on foot");
    if (g_bossRes == SEAF) Log("the boss: %s, so a plain SEAF", g_hinaRes ? "Hina's model is not loaded (is the Hina Boss Model pack on?)" : "Hina's entity copy was refused");
    if (!PlayerPose(me, aim)) { Log("Ctrl+Alt+H: you are not readable (fire a shot first)"); return; }
    g_pendingMask = 2;
    uint32_t enemy = 0;
    int known = EnemyMask(&enemy, &res);
    if (!rogue && !g_meAlone)
    {
        /* 0.3.3: a SEAF fights a Helldiver only when they share no side, so the fight puts you on a side of your own
         * and gives you back yours when the boss is gone */
        KeySide();
        g_meAuto = g_meAlone;
    }
    if (!rogue && g_meAlone)
    {
        g_pendingMask = 1;
        Log("Ctrl+Alt+H: you are on a side of your own: the boss keeps the SEAF's side (mask 1)");
    }
    else if (!rogue)
    {
        if (known) { g_pendingMask = enemy; Log("Ctrl+Alt+H: the nearest enemy (0x%016llX) has mask %u: the boss joins it", (unsigned long long)res, enemy); }
        else Log("Ctrl+Alt+H: no enemy known nearby: the boss takes mask 2");
    }
    else
    {
        static const uint32_t kBits[3] = {2, 4, 8};
        g_pendingMask = 0;
        for (int i = 0; i < 3 && !g_pendingMask; i++) if (!known || !(enemy & kBits[i])) g_pendingMask = kBits[i];
        Log("Ctrl+Alt+G: the nearest enemy %s mask %u: the boss takes mask %u, a side of its own", known ? "has" : "(none known; taken as)",
            known ? enemy : 0, g_pendingMask);
    }
    g_pendingRogue = rogue;
    float h = sqrtf(aim[0] * aim[0] + aim[1] * aim[1]);
    if (h < 0.01f) { aim[0] = 1; aim[1] = 0; h = 1; }
    g_pendingAt[0] = me[0] + aim[0] / h * 20; g_pendingAt[1] = me[1] + aim[1] / h * 20; g_pendingAt[2] = me[2] + 1;
    g_pending = 1;
    g_pendingUntil = g_now + 6;
}

static void SpawnFrame(void)
{
    if (!g_pending) return;
    int r = KbLoadFor(g_bossRes);
    if (r == HF_PACKAGE_LOADING && g_now < g_pendingUntil) return;
    g_pending = 0;
    if (r != HF_PACKAGE_RESIDENT) { Log("boss: the SEAF trooper's package did not load (%d)", r); return; }
    uint32_t e = KbSpawnEntity(g_bossRes, g_pendingAt, g_bossRes == SEAF ? "the boss (a SEAF)" : "the boss (Hina)");
    if (!e) return;
    uint32_t before = 0;
    char per[64];
    int had = MaskOf(e, &before);
    FlyStop();
    memset(&g_boss, 0, sizeof g_boss);
    g_brained = 0;
    g_brainTarget = 0;
    g_boss.entity = e;
    g_boss.mask = g_pendingMask;
    g_boss.rogue = g_pendingRogue;
    g_boss.until = g_now + 120;
    FightStart();
    memcpy(g_boss.start, g_pendingAt, sizeof g_boss.start);
    int ok = SetSide(e, g_pendingMask);
    PerceiverText(e, per, sizeof per);
    {
        uint8_t bd[24];
        HfFn_UnitActorByName actor = hf_fn_UnitActorByName(self);
        uint32_t index = 0, a = actor && Descriptor(e, bd) ? actor(Word(bd + 12), 0x645BE750u, &index) : ~0u;
        Log("her body in the world: %s (actor %08X)", a == ~0u ? "NONE" : "there", a);
    }
    Log("boss %u spawned at %.1f %.1f %.1f: mask %s%u -> %u (%s), %s", e, g_pendingAt[0], g_pendingAt[1], g_pendingAt[2],
        had ? "" : "(not yet in the faction map) ", before, g_pendingMask, ok ? "written" : "NOT written: retried every 0.5 s", per);
}

#include "planet.h"

static void KeyRemove(void)
{
    if (!g_boss.entity) { Log("Ctrl+Alt+J: no boss out"); return; }
    Report("taken away");
    if (!KbRemoveEntity(g_boss.entity, g_bossRes)) Log("Ctrl+Alt+J: boss %u could not be taken away", g_boss.entity);
    g_boss.entity = 0;
    g_brained = 0;
    FlyStop();
}

/* ---- events ---- */
static uint32_t EntityOfNet(uint32_t net) { return NetOk(net) && hf->entity_of_network ? hf->entity_of_network(self, net) : 0; }
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamagePreEvent* e = (HfDamagePreEvent*)info;
    HfDamageEvent* d = &e->damage;
    if (!g_boss.entity) return;
    uint32_t me = atomic_load(&g_avatar);
    uint32_t dealer = EntityOfNet(d->dealer), owner = EntityOfNet(d->owner);
    int byMe = me && (dealer == me || owner == me || Mine(d->dealer));
    int byBoss = dealer == g_boss.entity || owner == g_boss.entity;
    if (d->target == g_boss.entity && !byBoss)
    {
        if (byMe) g_boss.fromPlayer++; else g_boss.fromOthers++;
        if (g_fight.on) d->amount = FightHurt(d->amount, byMe || (owner && AvatarEntity(owner)));
        else d->amount *= byMe || !g_boss.rogue ? TOUGHNESS : 0.01f;
        g_boss.taken += d->amount;
    }
    else if (byBoss && d->target == g_boss.entity) { d->amount = 0; g_boss.own++; }
    else if (byBoss)
    {
        d->amount = FightDealt(d->target, d->amount);
        if (d->target == me) { g_boss.toPlayer++; g_boss.dealt += d->amount; if (g_boss.toPlayer <= 24) Log("hit you: kind %u, %.0f damage", d->kind, (double)d->amount); } else g_boss.toOthers++;
    }
}
/* A hit on the boss that names no player shows no hit marker. This machine's player gets the credit for the hits that are
 * theirs: the marker is drawn on their own machine only, so in co-op each machine does it for its own player. */
#define PLAYER_LIST 0x3326468   /* game.dll: the avatars, this machine's first; +0x88 how many are its own, +0x2C8 their peers */
static uint32_t g_credited;
static void Credit(uint32_t* ev)
{
    uint32_t me = atomic_load(&g_avatar), own = 0;
    uint64_t peer = 0;
    if (!g_boss.entity || !me || ev[6] || ev[7] || ev[0] != g_boss.entity) return;
    if (EntityOfNet(ev[5]) != me && EntityOfNet(ev[4]) != me && !Mine(ev[4])) return;
    uintptr_t list = Pointer(game + PLAYER_LIST);
    if (!list || !ReadAt(list + 0x88, &own, 4) || !own || !ReadAt(list + 0x2C8, &peer, 8) || !peer) return;
    memcpy(ev + 6, &peer, 8);
    if (!g_credited++) Log("a hit on the boss named no player: credited to you from now on");
}
static HfFn_ConsumeDamageEvent s_eat;
static uint64_t EatDetour(void* sys, uint8_t* ev, uint64_t r8, uint64_t r9, uint64_t s5, uint64_t s6)
{
    Credit((uint32_t*)ev);
    return s_eat(sys, ev, r8, r9, s5, s6);
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    uint32_t v = ((const HfKillEvent*)info)->victim;
    DropFoe(v);
    if (v == g_boss.entity && v) { Report("killed"); g_boss.entity = 0; }
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource == SEAF) g_bodySeaf = s->entity;
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[9];
    g_now += dt;
    if (!game) return;
    uintptr_t pool = Pointer(game + 0x347CEA8);
    uint8_t running = 0;
    int was = g_inMission;
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    PlanetFrame();
    if (!g_inMission)
    {
        if (was) { memset(&g_fight, 0, sizeof g_fight); g_gunIn = 0; BarFrame(); memset(g_foe, 0, sizeof g_foe); memset(&g_boss, 0, sizeof g_boss); HeldForget(); FlyStop(); g_brained = 0; g_pending = 0; g_roundIn = g_blastIn = g_boltsIn = 0; g_grenWhen = 0; g_barrageLeft = 0; g_lastEnemyAbility = 0; g_meAlone = 0; g_meAuto = 0; }
        return;
    }
    /* No Ctrl+Alt press reached 0.3.1 in a mission: each letter's press is logged with what was held, so the next
     * log shows whether the letters arrive and which modifier is missing. */
    static int rawPrev[9];
    static int rawTold;
    static const char kLetters[9] = {'H', 'J', 'K', 'L', 'G', 'P', 'V', 'B', 'N'};
    int focused = Focused(), ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0, alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0,
        shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    for (int i = 0; i < 9; i++)
    {
        int down = (GetAsyncKeyState(kLetters[i]) & 0x8000) != 0;
        if (down && !rawPrev[i] && rawTold < 200)
        {
            rawTold++;
            Log("key %c down: game window %s, Ctrl %s, Alt %s, Shift %s%s", kLetters[i], focused ? "in front" : "not in front", ctrl ? "held" : "not held",
                alt ? "held" : "not held", shift ? "held" : "not held", focused && ctrl && (alt || shift) ? ": taken" : ": not a probe key (needs the game in front, Ctrl, and Alt or Shift)");
        }
        rawPrev[i] = down;
    }
    int mods = focused && ctrl && (alt || shift);
    int k[9] = {mods && (GetAsyncKeyState('H') & 0x8000), mods && (GetAsyncKeyState('J') & 0x8000),
                mods && (GetAsyncKeyState('K') & 0x8000), mods && (GetAsyncKeyState('L') & 0x8000),
                mods && (GetAsyncKeyState('G') & 0x8000), mods && (GetAsyncKeyState('P') & 0x8000),
                mods && (GetAsyncKeyState('V') & 0x8000), mods && (GetAsyncKeyState('B') & 0x8000),
                mods && (GetAsyncKeyState('N') & 0x8000)};
    if (k[0] && !prev[0]) KeySpawn(0);
    if (k[4] && !prev[4]) KeySpawn(1);
    if (k[1] && !prev[1]) KeyRemove();
    if (k[2] && !prev[2]) KeyList();
    if (k[3] && !prev[3]) KeyOwnAbility();
    if (k[6] && !prev[6]) KeyBarrage();
    if (k[5] && !prev[5]) KeySide();
    if (k[7] && !prev[7]) KeyAi();
    if (k[8] && !prev[8]) KeyLock();
    memcpy(prev, k, sizeof prev);
    {
        static int mPrev;
        int m = mods && (GetAsyncKeyState('M') & 0x8000);
        if (m && !mPrev) KeyBrain();
        mPrev = m;
        static int lPrev;
        int l = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
        if (l && !lPrev && g_boss.entity) { InterlockedIncrement(&g_myShots); InterlockedIncrement(&g_pulls); }
        lPrev = l;
        static int fPrev;
        int f = mods && (GetAsyncKeyState('F') & 0x8000);
        if (f && !fPrev) KeyFly();
        fPrev = f;
        if (mods && (GetAsyncKeyState('O') & 0x8000) && !g_planetSkip) { g_planetSkip = 1; Log("planet: Ctrl+Alt+O: the main objectives count as done"); }
    }
    DrainAbilities();
    SpawnFrame();
    BossFrame();
    BodyFrame();
    SideFrame();
    LockFrame();
    AnimWatch();
    PickWatch();
    MarkFrame();
    if (!g_brainOn) AiFrame();
    BrainFrame();
    BoltsFrame();
    GunFrame();
    FightHealth();
    if (g_fight.step == F_WON && g_fight.on && g_boss.entity && g_now - g_fight.wonAt > 4) { Log("fight: she leaves"); KeyRemove(); }
    SmokeFrame();
    PileFrame();
    BarFrame();
    HeldFrame(dt);
    BarrageFrame();
    GrenadeFrame();
    if (g_meAuto && g_meAlone && !g_boss.entity && !g_pending)
    {
        g_meAuto = 0;
        Log("the boss is gone: your side back");
        KeySide();
    }
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("REFUSED: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    KbOffInstall();
    HookRows();
    HookReact();
    HookCalc();
    HookBrain();
    ThrowInit();
    RewardInit();
    PlanetHook();
    if (hf->code_matches(game + 0x61E440, "48 8B C4 53 55 48 81 EC B8 00 00 00 3B 15 ?? ?? ?? ?? 49 8B E8 48 8B D9 0F 84")) s_setRot = (SetRotFn)(game + 0x61E440);
    Log("flight: the rotation setter is %s", s_setRot ? "ready" : "NOT the reviewed code: she will not turn");
    if (hf->code_matches(game + 0x8D61C0, "41 56 48 83 ec 20 3b 15 ?? ?? ?? ?? 45 8b f0 4c 8b 15 e2 0a a5 02") &&
        hf->code_matches(game + 0x8D625B, "ba bf 2c 08 d7 49 8b 82 78 20 01 00 44 89 34 88"))
        g_setMask = (SetMaskFn)(game + 0x8D61C0);
    if (hf->code_matches(game + 0x886070, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 48 89 7c 24 20 41 56 41 57 44 8b 05 ?? ?? ?? ?? 45 33 d2 48 8b 1d af 04 aa 02"))
        g_syncPerceiver = (SyncPerceiverFn)(game + 0x886070);
    if (!g_startByName && !s_start && hf->code_matches(game + 0x7CAF40, "4c 8b dc 49 89 5b 18 55 56 57 41 55 41 56 48 81 ec b0 00 00 00 48 8b 05"))
    {
        if (hf->hook(self, game + 0x7CAF40, (void*)StartDetour, (void**)&s_start)) Log("StartAbility could not be hooked");
        else Log("StartAbility hooked (by address)");
    }
    Log("faction setter %s, perceiver sync %s", g_setMask ? "ready" : "off (not the reviewed code)", g_syncPerceiver ? "ready" : "off (not the reviewed code)");
    Log("ready (Ctrl+Shift works in place of Ctrl+Alt): in a mission, fire a shot, then Ctrl+Alt+H spawns the boss 20 m ahead, Ctrl+Alt+J takes it away; Ctrl+Alt+F flight on or off; "
        "Ctrl+Alt+G spawns it on a side of its own, Ctrl+Alt+K lists the abilities seen, Ctrl+Alt+L has the boss start its own abilities in turn, Ctrl+Alt+V fires the next pattern at you, Ctrl+Alt+B turns its AI's own attacks off and on, Ctrl+Alt+N its lock on you; Ctrl+Alt+P puts you on a side of your own");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Boss Probe " VERSION ": Hina on the SEAF's legs and eyes, her own attacks and animations (research)");
    g_hinaRes = api->register_entity(mod, &kHina);
    Log(g_hinaRes ? "Hina's entity copy: 0x%016llX on " HINA_UNIT : "Hina's entity copy was refused (0x%016llX)", (unsigned long long)g_hinaRes);
    g_hinaFlyRes = api->register_entity(mod, &kHinaFly);
    Log(g_hinaFlyRes ? "Hina's flying copy: 0x%016llX" : "Hina's flying copy was refused (0x%016llX): the walking one is lifted", (unsigned long long)g_hinaFlyRes);
    BoltsInit(api, mod);
    FightConfig();
    PlanetInit(api, mod);
    GunInit(api, mod);
    BarInit(api, mod);
    if (hf_hook_StartAbility(mod, (HfFn_StartAbility)StartDetour, (HfFn_StartAbility*)&s_start, 0)) Log("StartAbility by name refused: hooked by address once the game loads");
    else { g_startByName = 1; Log("StartAbility hooked by name"); }
    if (hf_hook_ApplyStatus(mod, StatusDetour, &s_status, 0)) Log("ApplyStatus by name refused: it can still be stunned");
    else Log("stun-proof: ApplyStatus hooked by name");
    if (hf_hook_MoveObject(mod, MoveDetour, &s_move, 0)) { s_move = NULL; Log("MoveObject by name refused: the brain cannot walk her"); }
    else Log("walk: MoveObject hooked by name");
    if (hf_hook_ConsumeDamageEvent(mod, EatDetour, &s_eat, 0)) Log("hit events could not be hooked: her hits may show no hit marker");
    if (hf_hook_SetLifeState(mod, LifeDetour, &s_life, 0)) Log("SetLifeState by name refused: she can still be downed");
    else Log("down-proof: SetLifeState hooked by name");
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    int ok = api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) && api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) &&
             api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
