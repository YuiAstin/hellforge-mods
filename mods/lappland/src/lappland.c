/* Lappland (yui.lappland): Lappland the Decadenza's kit from Arknights (a Lord Guard) for your own Helldiver (solo or
 * host), built on the kit base (kitbase/, docs/kit-base.md, docs/lappland-design.md). First build: her trait, her
 * talent and her two skills' effects, with any melee weapon. Her own sword, Wolf's Path and her parry come later.
 *
 *   Lord (trait): each melee swing also sends a slash forward: slash_share of the swing's damage to the first
 *     slash_targets enemies ahead, the way the camera looks, within slash_reach m that the swing itself did not hit.
 *   Spiritual Destruction (talent): an enemy her swing or slash hits is silenced for silence_seconds s: its special
 *     abilities (calls, summons, leaps, charges, spit) cannot be used, its plain attacks stay.
 *   Sundial (key_s1, default Z: her swords, a later build): charged by her hits; at s1_hits it turns on by itself until
 *     she dies: s1_mult more melee and slash damage, s1_resist of the hits on her cancelled.
 *   Wolf Spirit (key_s2, default X): charged by her hits (s2_hits); X starts s2_seconds s of s2_mult more damage,
 *     slashes at full damage on s2_targets enemies, and her hits through armour (s2_ap).
 *   Wolf's Path (key_s3, default C): a later build.
 *
 * Research credit: the kit base's (Helldiver Survival Rework by enochlophobianumerophobia, MIT; HD2Runtime by
 * SkyeShade). See THIRD_PARTY_NOTICES.md. */
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_content.h"

#define VERSION "0.1.1"
#define BUILD "25480438"

#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_body.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_options.h"
#include "kitbase/kb_roster.h"

KB_ROSTER_EXPORTS(lappland)
KB_OPTIONS_EXPORTS(lappland)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_slashReach = 15, s_slashAngle = 8, s_slashShare = 0.8f, s_slashDelay = 0.4f, s_slashBase = 110, s_slashAp = 3;
static int s_slashTargets = 1;
static float s_silenceSeconds = 5;
static int s_silenceCalls = 1;   /* a silenced enemy's call for reinforcements comes to nothing */
static int s_s1Hits = 30;
static float s_s1Mult = 0.7f, s_s1Resist = 0.4f;
static int s_s2Hits = 17, s_s2Targets = 2;
static float s_s2Seconds = 20, s_s2Mult = 1.2f, s_s2Ap = 10;
static int s_optionsKey = 0x78;   /* options_key: the key that opens the options screen (120: F9; 0: none) */
static const KbSetting kSettings[] = {
    KB_F("slash_reach", s_slashReach, 0, 60), KB_F("slash_angle", s_slashAngle, 1, 45), KB_F("slash_share", s_slashShare, 0, 5),
    KB_I("slash_targets", s_slashTargets, 1, 8), KB_F("slash_delay", s_slashDelay, 0, 2), KB_F("slash_base", s_slashBase, 1, 100000),
    KB_F("slash_ap", s_slashAp, 0, 12),
    KB_F("silence_seconds", s_silenceSeconds, 0, 60), KB_I("silence_calls", s_silenceCalls, 0, 1),
    KB_I("s1_hits", s_s1Hits, 1, 1000), KB_F("s1_mult", s_s1Mult, 0, 10), KB_F("s1_resist", s_s1Resist, 0, 1),
    KB_I("s2_hits", s_s2Hits, 1, 1000), KB_F("s2_seconds", s_s2Seconds, 1, 600), KB_F("s2_mult", s_s2Mult, 0, 10),
    KB_I("s2_targets", s_s2Targets, 1, 8), KB_F("s2_ap", s_s2Ap, 0, 12),
    KB_I("options_key", s_optionsKey, 0, 255),
    KB_F("hp_mult", s_hpMult, 0.1, 10), KB_F("stamina_mult", s_staminaMult, 0.1, 20), KB_I("hellbomb_on_exhaustion", s_hellbomb, 0, 1),
};

/* The default lappland.ini: tools/inigen.py writes the file from this text (the mod never writes it) */
static __attribute__((unused)) void DefaultIni(FILE* f)
{
fprintf(f, "; Lappland %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q), or Shift, Ctrl or Alt alone. The game still sees the keys too, so pick ones it leaves alone.\n"
               "; key_s1 (her swords) and key_s3 (Wolf's Path) come in a later build.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; Lord: each melee swing also sends a slash forward: slash_share of the swing's damage (0.8: 80%%) to the first\n"
               "; slash_targets enemies within slash_angle degrees of the way you look and slash_reach m of her that the swing\n"
               "; itself did not hit. It goes out when the blade lands, or slash_delay s into a swing that hits nothing.\n"
               "; slash_base: the swing's damage until a hit has shown it. slash_ap: the slash's armour penetration (3: medium;\n"
               "; 0: light).\n"
               "slash_reach = %g\nslash_angle = %g\nslash_share = %g\nslash_targets = %d\nslash_delay = %g\nslash_base = %g\nslash_ap = %g\n"
               "; Spiritual Destruction: an enemy her swing or slash hits is silenced for silence_seconds s: its special\n"
               "; abilities cannot be used, its plain attacks stay. silence_calls (1): a silenced enemy's call brings no\n"
               "; reinforcements either.\n"
               "silence_seconds = %g\nsilence_calls = %d\n"
               "; Sundial: each of her melee or slash hits charges it; at s1_hits it turns on by itself and stays until she\n"
               "; dies: s1_mult more melee and slash damage (0.7: +70%%), and s1_resist of the hits on her cancelled (0.4: 40%%;\n"
               "; not fire, gas or acid over time).\n"
               "s1_hits = %d\ns1_mult = %g\ns1_resist = %g\n"
               "; Wolf Spirit: charged by s2_hits of her hits, started with key_s2 for s2_seconds s: s2_mult more damage\n"
               "; (1.2: +120%%), each slash at the swing's full damage on s2_targets enemies, and her melee and slash hits\n"
               "; with the armour penetration s2_ap (10: through any armour; 0: as they are).\n"
               "s2_hits = %d\ns2_seconds = %g\ns2_mult = %g\ns2_targets = %d\ns2_ap = %g\n"
               "; The options screen's key (120: F9; 0: none).\noptions_key = %d\n"
               "; Her body: hp_mult times a Helldiver's health, stamina_mult times her sprint.\n"
               "hp_mult = 1\nstamina_mult = 1\nhellbomb_on_exhaustion = 0\n",
        VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label,
        (double)s_slashReach, (double)s_slashAngle, (double)s_slashShare, s_slashTargets, (double)s_slashDelay, (double)s_slashBase, (double)s_slashAp,
        (double)s_silenceSeconds, s_silenceCalls,
        s_s1Hits, (double)s_s1Mult, (double)s_s1Resist,
        s_s2Hits, (double)s_s2Seconds, (double)s_s2Mult, s_s2Targets, (double)s_s2Ap, s_optionsKey);
}

/* ---- state ---------------------------------------------------------------------------------------------------- */
static uint64_t g_heldRes;
static uint32_t g_tickType;        /* her damage round (a Liberator round copy): the slash's damage */
static int g_s1Charge, g_s2Charge;
static atomic_int g_sundialOn, g_wolfOn;   /* read by the damage and hit code (other threads) */
static double g_wolfUntil;
static unsigned g_swings, g_meleeHits, g_slashes, g_slashHits, g_ticks, g_tickHits, g_silences, g_cuts, g_resisted, g_wolves, g_pierced;
static atomic_uint g_callsRefused;
static uint32_t g_role = ~0u, g_players = ~0u;
static int Wolf(void) { return atomic_load(&g_wolfOn); }
/* her damage bonus: Sundial's and Wolf Spirit's add up, as attack bonuses do in Arknights */
static double Mult(void) { return 1 + (atomic_load(&g_sundialOn) ? s_s1Mult : 0) + (Wolf() ? s_s2Mult : 0); }
static uint64_t FoeRes(uint32_t e) { for (int k = 0; k < FOES; k++) if (e && g_foe[k] == e) return g_foeRes[k]; return 0; }
static int Pos(uint32_t e, float p[3]) { uint8_t d[24]; return e && Descriptor(e, d) && UnitNode(Word(d + 12), 0, p); }

/* ---- her damage: a round of hers spawned over an enemy, its hit set to the amount (HellForge has no call that deals
 * damage: Mostima's, Ascalon's and Loreley's way) ------------------------------------------------------------------- */
#define TICKS 64
static struct { uint32_t e; int left; double until; int32_t amount; } g_tick[TICKS];
static int Hurt(uint32_t e, double amount)
{
    float q[3];
    if (!g_tickType || amount < 1 || !TargetPos(e, 0, q)) return 0;
    float from[3] = {q[0], q[1], q[2] + 1.5f}, dir[3] = {0, 0, -1};
    int slot = -1;
    for (int j = 0; j < TICKS; j++) if (g_tick[j].e == e) { slot = j; break; }
    for (int j = 0; j < TICKS && slot < 0; j++) if (!g_tick[j].e || g_tick[j].until < g_now) slot = j;
    if (slot < 0) return 0;
    if (g_tick[slot].e != e) { g_tick[slot].e = e; g_tick[slot].left = 0; }
    int r = hf->spawn_projectile(self, g_tickType, from, dir);
    if (r != HF_ACT_DONE && r != HF_ACT_REQUESTED && r != HF_ACT_QUEUED) return 0;
    g_tick[slot].left++;
    g_tick[slot].until = g_now + 2;
    g_tick[slot].amount = (int32_t)fmin(amount, 2e9);
    g_ticks++;
    return 1;
}

/* ---- abilities: the ability manager's record of an entity (game.dll+0x3326640: a map at +0x18 of 8-byte slots
 * {entity, index}, +0x20 slots, +0x24 the empty key, +0x28 the hash's multiplier; records at +0x38, 0xE0 bytes each:
 * +0 the ability, +8 its time so far, +0x10 whether it runs) ----------------------------------------------------- */
#define ABILITIES 0x3326640u
static int AbilityIndex(uintptr_t mgr, uint32_t e, uint32_t* index)
{
    uint32_t head[3]; /* slots, empty key, multiplier */
    uintptr_t table = mgr ? Pointer(mgr + 0x18) : 0;
    if (!table || !ReadAt(mgr + 0x20, head, sizeof head) || !head[0] || (head[0] & (head[0] - 1)) || head[0] > (1u << 20) || e == head[1]) return 0;
    for (uint32_t i = 0; i < head[0]; i++)
    {
        uint32_t slot[2];
        if (!ReadAt(table + (uintptr_t)((i + e * head[2]) & (head[0] - 1)) * 8, slot, sizeof slot)) return 0;
        if (slot[0] == e) { if (index) *index = slot[1]; return slot[1] < (1u << 20); }
        if (slot[0] == head[1]) return 0;
    }
    return 0;
}
static int RunningAbility(uint32_t e, uint32_t* id, float* elapsed)
{
    uintptr_t mgr = Pointer(game + ABILITIES), recs;
    uint32_t idx = 0;
    uint8_t active = 0;
    if (!e || !AbilityIndex(mgr, e, &idx) || !(recs = Pointer(mgr + 0x38))) return 0;
    uintptr_t rec = recs + 0xE0ull * idx;
    if (!ReadAt(rec, id, 4) || !ReadAt(rec + 8, elapsed, 4) || !ReadAt(rec + 0x10, &active, 1)) return 0;
    return active != 0;
}
/* The game's interrupt, as a stagger uses it. It reads the entity's record without checking that there is one, so it is
 * only called for an entity the manager holds (Silence Probe 0.1.0 crashed on an enemy without abilities). */
typedef void (*InterruptFn)(void* mgr, uint32_t entity, int a, int b);
static InterruptFn g_interrupt;
static int Interrupt(uint32_t e)
{
    uintptr_t mgr = Pointer(game + ABILITIES);
    if (!g_interrupt || !mgr || !e || !AbilityIndex(mgr, e, NULL)) return 0;
    g_interrupt((void*)mgr, e, 2, 1);
    return 1;
}
/* a Helldiver's melee swings (Ascalon's list: the melee weapons' swing sets, the rifle butt, the bayonet) */
static int MeleeAbility(uint32_t a)
{
    return (a >= 1 && a <= 6) || a == 12 || a == 13 || a == 16 || a == 17 || a == 18 || a == 19 || (a >= 22 && a <= 31) || (a >= 39 && a <= 49) ||
           a == 74 || (a >= 81 && a <= 84);
}

/* ---- Spiritual Destruction: silence -----------------------------------------------------------------------------
 * An enemy's own ability options, per entity (the combat behaviour's update, game.dll+0xAA42D0; Silence Probe 0.6 to
 * 0.7). The behaviour manager [game+0x33266C8] maps entities to an index (+0x2330 a map of 8-byte slots, +0x2338 slots,
 * +0x233C the empty key, +0x2340 the hash's multiplier) and keeps 0xA50 bytes of combat state per index (+0x2350):
 *   +0x50 its option rows (0x60 bytes each, the kind's shared table), +0x58 how many, +0x9C a cooldown per option in
 *   seconds, counted down each frame.
 * The behaviour only chooses an option whose cooldown is at 0, so an option held above 0 is one this enemy cannot use:
 * nothing starts, nothing is refused, and no other enemy of its kind is touched. */
#define BEHAVIOURS 0x33266C8u
static uintptr_t CombatState(uint32_t e)
{
    uintptr_t mgr = Pointer(game + BEHAVIOURS), table = mgr ? Pointer(mgr + 0x2330) : 0, states = mgr ? Pointer(mgr + 0x2350) : 0;
    uint32_t head[3]; /* slots, empty key, multiplier */
    if (!table || !states || !ReadAt(mgr + 0x2338, head, sizeof head) || !head[0] || (head[0] & (head[0] - 1)) || head[0] > (1u << 20)) return 0;
    for (uint32_t i = 0; i < head[0]; i++)
    {
        uint32_t slot[2];
        if (!ReadAt(table + (uintptr_t)((i + e * head[2]) & (head[0] - 1)) * 8, slot, sizeof slot)) return 0;
        if (slot[0] == e) return slot[1] < (1u << 20) ? states + (uintptr_t)slot[1] * 0xA50 : 0;
        if (slot[0] == head[1]) return 0;
    }
    return 0;
}
/* Which options are special abilities, from their own rows (Yui: whatever has a timer). A plain attack comes back
 * within a few seconds and is its enemy's alone. A special has a long cooldown (4 s or more at its longest,
 * +0x24..+0x30), or shares a slot with the others of its group (+0x44: one caller at a time), or locks an area for a
 * while (+0x54): calls, summons, leaps, charges and spit carry at least one of these in every table read so far. */
static int SpecialRow(const uint32_t w[24])
{
    float f[24];
    memcpy(f, w, sizeof f);
    float longest = f[9];
    for (int k = 10; k <= 12; k++) if (f[k] > longest) longest = f[k];
    return w[17] != 0 || w[21] != 0 || longest >= 4.0f;
}
/* each enemy kind's options, read once: its abilities and which of them are special */
#define KINDS 96
#define OPTIONS 24
typedef struct KindOptions { uint64_t res; uint32_t n, special; uint32_t id[OPTIONS]; } KindOptions;
static KindOptions g_kind[KINDS];
static KindOptions* KindOf(uint64_t res, uintptr_t state)
{
    KindOptions* k = NULL;
    for (int i = 0; i < KINDS; i++)
    {
        if (g_kind[i].res == res) return &g_kind[i];
        if (!g_kind[i].res) { k = &g_kind[i]; break; }
    }
    uint32_t count = 0;
    uintptr_t rows = state ? Pointer(state + 0x50) : 0;
    if (!k || !rows || !ReadAt(state + 0x58, &count, 4) || !count || count > OPTIONS) return NULL;
    KindOptions o = {res, count, 0, {0}};
    char text[400];
    int at = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t w[24];
        if (!ReadAt(rows + (uintptr_t)i * 0x60, w, sizeof w)) return NULL;
        o.id[i] = w[0];
        if (SpecialRow(w)) o.special |= 1u << i;
        if (at < (int)sizeof text - 16) at += snprintf(text + at, sizeof text - at, " %u%s", w[0], SpecialRow(w) ? "*" : "");
    }
    *k = o;
    Log("silence: enemy kind %016llx has %u ability options (* special, held while silenced):%s%s", (unsigned long long)res, count, text,
        count > 16 ? "; the ones past 16 have no cooldown to hold and are interrupted instead" : "");
    return k;
}

#define SILENT 64
static _Atomic uint32_t g_silent[SILENT];
static uint64_t g_silentRes[SILENT];
static double g_silentUntil[SILENT], g_silentCutAt[SILENT];
static float g_silentAt[SILENT][3];   /* where each silenced enemy stands, for the request hook (another thread) */
static int Joiner(void) { return g_role == HF_SESSION_JOINER; }
/* Her options held on cooldown: the kind's specials (all 16 until its table has been read), from the moment the enemy
 * has a combat state: it chooses in the same update that sets its options (Probe 0.6.1: held later, each enemy's first
 * ability got through). hf->write is heavy, so a cooldown is put to 2 s and rewritten when it falls under 1 s; near the
 * silence's end it is left to run out with it. */
static void HoldOptions(int k)
{
    uint32_t e = atomic_load(&g_silent[k]);
    uintptr_t st = CombatState(e);
    if (!st) return;
    KindOptions* kind = KindOf(g_silentRes[k], st);
    uint32_t mask = kind ? kind->special : 0xFFFFFFFFu, slots = kind && kind->n < 16 ? kind->n : 16;
    float left = (float)(g_silentUntil[k] - g_now), want = left < 2.0f ? left : 2.0f, floor_ = left < 1.0f ? left : 1.0f;
    for (uint32_t i = 0; i < slots && want > 0.05f; i++)
    {
        float cd = 0;
        if (!(mask >> i & 1) || !ReadAt(st + 0x9C + i * 4, &cd, 4) || cd >= floor_) continue;
        hf->write(st + 0x9C + i * 4, &want, 4);
    }
    /* a special that runs all the same (started before her hit, or an option past the 16 cooldowns): interrupted, as a
     * stagger would, at most twice a second */
    uint32_t id = 0;
    float el = 0;
    if (!kind || g_now - g_silentCutAt[k] < 0.5 || !RunningAbility(e, &id, &el)) return;
    for (uint32_t i = 0; i < kind->n; i++)
        if ((kind->special >> i & 1) && (kind->id[i] == id || kind->id[i] == (id & 0xFFF)))
        {
            g_silentCutAt[k] = g_now;
            if (Interrupt(e) && g_cuts++ < 30) Log("silence: ability %u of entity %u (kind %016llx) was running: interrupted", id, e, (unsigned long long)g_silentRes[k]);
            return;
        }
}
static void Silence(uint32_t e)
{
    uint64_t res = FoeRes(e);
    if (!res || s_silenceSeconds <= 0 || Joiner()) return;
    int slot = -1;
    for (int k = 0; k < SILENT; k++) if (atomic_load(&g_silent[k]) == e) { slot = k; break; }
    for (int k = 0; k < SILENT && slot < 0; k++) if (!atomic_load(&g_silent[k])) slot = k;
    if (slot < 0) return;
    int fresh = atomic_load(&g_silent[slot]) != e;
    g_silentRes[slot] = res;
    g_silentUntil[slot] = g_now + s_silenceSeconds;
    if (fresh) { g_silentCutAt[slot] = 0; Pos(e, g_silentAt[slot]); }
    atomic_store(&g_silent[slot], e);
    HoldOptions(slot);
    /* (its entity, to set beside other mods' logs of the same moment) */
    if (fresh && g_silences++ < 60) Log("Spiritual Destruction: entity %u (kind %016llx) silenced for %.0f s", e, (unsigned long long)res, (double)s_silenceSeconds);
}
static void SilenceFrame(void)
{
    for (int k = 0; k < SILENT; k++)
    {
        uint32_t e = atomic_load(&g_silent[k]);
        uint8_t d[24];
        if (!e) continue;
        if (g_now >= g_silentUntil[k] || !Descriptor(e, d) || Quad(d) != g_silentRes[k]) { atomic_store(&g_silent[k], 0); continue; }
        UnitNode(Word(d + 12), 0, g_silentAt[k]);
        HoldOptions(k);
    }
}
/* A silenced enemy's call brings nothing: an alerted enemy's behaviour asks the director for an encounter
 * (game.dll+0x957390, docs/research/game-director.md), and the breach or drop comes from that; the call it plays is
 * only its look. The request comes from where its caller stands (Probe 0.4.0: 0.0 m, three cases), so one from within
 * 2 m of a silenced enemy is refused the game's own way: its "no entity" id in *out, out returned (0x957BB8). */
typedef uint32_t* (*EncounterRequestFn)(void* director, uint32_t* out, const float* position, void* params);
static EncounterRequestFn o_request;
static uint32_t* DRequest(void* director, uint32_t* out, const float* position, void* params)
{
    int refuse = 0;
    for (int k = 0; k < SILENT && !refuse && position && s_silenceCalls && kb_kit_on; k++)
    {
        if (!atomic_load_explicit(&g_silent[k], memory_order_relaxed)) continue;
        float dx = g_silentAt[k][0] - position[0], dy = g_silentAt[k][1] - position[1], dz = g_silentAt[k][2] - position[2];
        refuse = dx * dx + dy * dy + dz * dz < 2.0f * 2.0f;
    }
    if (!refuse) return o_request(director, out, position, params);
    atomic_fetch_add(&g_callsRefused, 1);
    uint32_t none = 0;
    ReadAt(game + 0x3483C4C, &none, 4);
    if (out) *out = none;
    return out;
}

/* ---- her hits, from the damage event to the game thread --------------------------------------------------------- */
#define HITQ 64
typedef struct HerHit { uint32_t e; int32_t base; int slash; } HerHit;
static HerHit g_hitQ[HITQ];
static atomic_uint g_hitIn, g_hitOut;
static void QueueHit(uint32_t e, int32_t base, int slash)
{
    HerHit* h = &g_hitQ[atomic_fetch_add(&g_hitIn, 1) % HITQ];
    h->e = e;
    h->base = base;
    h->slash = slash;
}
/* each hit charges Sundial until it is on, and Wolf Spirit while it is off */
static void Charge(void)
{
    if (!atomic_load(&g_sundialOn) && ++g_s1Charge >= s_s1Hits)
    {
        atomic_store(&g_sundialOn, 1);
        Log("Sundial: on until she dies (%d hits): +%.0f%% damage, %.0f%% of the hits on her cancelled", s_s1Hits, (double)s_s1Mult * 100, (double)s_s1Resist * 100);
    }
    if (!Wolf() && g_s2Charge < s_s2Hits && ++g_s2Charge >= s_s2Hits) Log("Wolf Spirit: charged (%d hits): %s starts it", s_s2Hits, s_keys[1].label);
}
static void WolfSpirit(void)
{
    if (Wolf()) return;
    if (g_s2Charge < s_s2Hits) { Log("Wolf Spirit: %d of %d hits", g_s2Charge, s_s2Hits); return; }
    g_s2Charge = 0;
    g_wolfUntil = g_now + s_s2Seconds;
    atomic_store(&g_wolfOn, 1);
    g_wolves++;
    Log("Wolf Spirit: on for %.0f s: +%.0f%% damage, slashes at full damage on %d enemies, armour penetration %.0f", (double)s_s2Seconds,
        (double)s_s2Mult * 100, s_s2Targets, (double)s_s2Ap);
}

/* ---- Lord: the swing and its slash -------------------------------------------------------------------------------
 * A swing is told from her ability record: a melee ability that starts, or starts over. Its slash goes out when the
 * blade lands, or slash_delay s into a swing that hits nothing, to the enemies ahead of her the swing itself has not
 * hit. A melee hit with no swing known (a weapon whose swing is not in the list) starts one of its own, so every
 * weapon's hits send slashes. */
#define SWING_HITS 12
static struct { int active, pending; uint32_t id; float elapsed; double at; int32_t base; uint32_t hit[SWING_HITS]; int nhit; } g_swing;
static int32_t g_swingDamage;   /* her held weapon's last melee hit, before her bonuses */
static void Slash(void)
{
    g_swing.pending = 0;
    float me[3], aim[3], cam[3], look[3];
    if (s_slashReach <= 0 || !PlayerPose(me, aim)) return;
    if (!View(cam, look, NULL))
    {
        memcpy(look, aim, sizeof look);
        cam[0] = me[0]; cam[1] = me[1]; cam[2] = me[2] + 1.5f;
    }
    /* The slash runs along the ground the way the camera looks: its heading only. A swing is not aimed, and the camera of
     * a Helldiver who is not aiming looks down at the ground a few metres ahead, so a cone about its own line passed
     * over every enemy further out (0.1.0: no slash past 5 m). */
    float hx = look[0], hy = look[1], hn = sqrtf(hx * hx + hy * hy);
    if (!(hn > 0.05f)) { hx = aim[0]; hy = aim[1]; hn = sqrtf(hx * hx + hy * hy); }
    if (!(hn > 0.05f)) return;
    hx /= hn;
    hy /= hn;
    float chest[3] = {me[0], me[1], me[2] + 1.2f};
    struct { uint32_t e; float d; } c[8];
    int nc = 0, known = 0, reach = 0, ahead = 0, blocked = 0, refused = 0;
    float nearD = 1e30f, nearOff = 0, nearSide = 0, nearUp = 0;
    for (int k = 0; k < FOES; k++)
    {
        uint32_t e = g_foe[k];
        float q[3];
        int swung = 0;
        for (int j = 0; j < g_swing.nhit; j++) swung |= g_swing.hit[j] == e;
        if (!e || swung || !TargetPos(e, g_foeRes[k], q)) continue;
        known++;
        float vx = q[0] - chest[0], vy = q[1] - chest[1], vz = q[2] - chest[2], flat2 = vx * vx + vy * vy, d2 = flat2 + vz * vz;
        if (d2 > s_slashReach * s_slashReach) continue;
        reach++;
        float along = vx * hx + vy * hy, side = fabsf(vx * hy - vy * hx), off = along > 0 ? atan2f(side, along) * 57.29578f : 180;
        if (d2 < nearD) { nearD = d2; nearOff = off; nearSide = side; nearUp = vz; }
        /* ahead of her: within slash_angle of the heading, or within a metre of its line (a big enemy up close), and
         * not far above or below the ground the slash runs on */
        if (along <= 0 || (off > s_slashAngle && side > 1.0f) || fabsf(vz) > 2.0f + 0.25f * sqrtf(flat2) || !Alive(e)) continue;
        ahead++;
        if (nc == 8 && d2 >= c[7].d) continue;
        int at = nc < 8 ? nc++ : 7;
        while (at > 0 && c[at - 1].d > d2) { c[at] = c[at - 1]; at--; }
        c[at].e = e;
        c[at].d = d2;
    }
    int wolf = Wolf(), want = wolf ? s_s2Targets : s_slashTargets, sent = 0;
    double base = g_swing.base > 0 ? g_swing.base : g_swingDamage > 0 ? g_swingDamage : s_slashBase;
    double amount = base * (wolf ? 1.0 : s_slashShare) * Mult();
    for (int i = 0; i < nc && sent < want; i++)
    {
        float root[3];
        if (!Pos(c[i].e, root) || !InSight(cam, look, root, c[i].e)) { blocked++; continue; }
        if (!Hurt(c[i].e, amount)) { refused++; continue; }
        sent++;
        if (g_slashes++ < 40) Log("Lord: a slash of %.0f to an enemy %.1f m away (the swing's damage %.0f%s)", amount, sqrt(c[i].d), base, wolf ? ", Wolf Spirit" : "");
    }
    /* a slash that reached nobody says why (a log of what was hit alone cannot show what was passed over) */
    static unsigned told;
    if (sent || told++ >= 40) return;
    if (!reach) Log("Lord: a slash reached nobody: %d enemies known, none within %.0f m (the swing hit %d)", known, (double)s_slashReach, g_swing.nhit);
    else
        Log("Lord: a slash reached nobody: %d enemies known, %d within %.0f m, %d of them ahead (%d out of sight, %d refused); the nearest is %.1f m away, "
            "%.0f degrees off her heading, %.1f m to its side, %.1f m %s her chest (the swing hit %d)",
            known, reach, (double)s_slashReach, ahead, blocked, refused, sqrt(nearD), (double)nearOff, (double)nearSide, fabs(nearUp), nearUp < 0 ? "below" : "above", g_swing.nhit);
}
static void SwingFrame(void)
{
    uint32_t me = atomic_load(&g_avatar), id = 0;
    float el = 0;
    int act = g_alive && RunningAbility(me, &id, &el) && MeleeAbility(id);
    if (act && (!g_swing.active || id != g_swing.id || el + 0.05f < g_swing.elapsed))
    {
        if (g_swing.pending) Slash();   /* the swing before, cut short by this one */
        g_swing.at = g_now;
        g_swing.pending = 1;
        g_swing.nhit = 0;
        g_swing.base = 0;
        if (g_swings++ < 12) Log("Lord: a swing (melee ability %u)", id);
    }
    g_swing.active = act;
    g_swing.id = id;
    g_swing.elapsed = el;
    if (g_swing.pending && g_now - g_swing.at >= s_slashDelay) Slash();
}
static void HitsFrame(void)
{
    unsigned in = atomic_load(&g_hitIn), out = atomic_load(&g_hitOut);
    if (in - out > HITQ) out = in - HITQ;
    for (; out != in; out++)
    {
        HerHit h = g_hitQ[out % HITQ];
        if (h.slash) g_slashHits++;
        else
        {
            g_meleeHits++;
            g_swingDamage = h.base;
            if (!g_swing.active && g_now - g_swing.at > 0.6)
            {
                /* no swing of hers is known for this hit: one of its own, its slash at once */
                uint32_t id = 0;
                float el = 0;
                static unsigned told;
                if (RunningAbility(atomic_load(&g_avatar), &id, &el) && told++ < 8) Log("Lord: a melee hit while ability %u runs, which is not in the swing list", id);
                g_swing.at = g_now;
                g_swing.pending = 1;
                g_swing.nhit = 0;
                g_swing.base = 0;
            }
            if (h.base > g_swing.base) g_swing.base = h.base;
            if (g_swing.nhit < SWING_HITS) g_swing.hit[g_swing.nhit++] = h.e;
        }
        Charge();
        Silence(h.e);
    }
    atomic_store(&g_hitOut, in);
    /* the blade has landed: its slash goes out with it, past the enemies it hit */
    if (g_swing.pending && g_swing.nhit) Slash();
}

/* ---- her readout: Sundial's and Wolf Spirit's charge over the game, until she has a HUD (0.1.0: nothing said Wolf
 * Spirit was charged, so it was never started). A screen of HellForge's overlay host that is always open and takes no
 * input, as Portals' minimap icons are; drawn on the render thread from the game thread's numbers. ---------------- */
static void ReadoutBar(const HfDraw* d, float x, float y, float w, const char* name, const char* value, float f, HfColour c)
{
    d->text(x, y - 15, name, 13, HF_FACE_TITLE, HF_ALIGN_LEFT, c);
    d->text(x + w, y - 15, value, 13, HF_FACE_TITLE, HF_ALIGN_RIGHT, c);
    d->rect(x, y - 3, x + w, y + 3, HF_RGBA(10, 12, 16, 170), 0, 0);
    if (f > 0) d->rect(x, y - 3, x + w * (f > 1 ? 1 : f), y + 3, c, 0, 0);
}
static int ReadoutDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    if (in->closing) return 0;
    if (!g_inMission || !kb_kit_on || !g_alive || !game) return 1;
    static float t;
    t += dt > 0 && dt < 1 ? dt : 0;
    const HfColour steel = HF_RGBA(206, 214, 226, 230), hot = HF_RGBA(240, 110, 70, 240);
    float w = 200, gap = 28, x = d->width / 2 - w - gap / 2, y = 1012;
    char text[40];
    int s1 = g_s1Charge, s2 = g_s2Charge, n1 = s_s1Hits, n2 = s_s2Hits;
    if (atomic_load(&g_sundialOn)) ReadoutBar(d, x, y, w, "SUNDIAL", "ON", 1, hot);
    else { snprintf(text, sizeof text, "%d / %d", s1, n1); ReadoutBar(d, x, y, w, "SUNDIAL", text, n1 > 0 ? (float)s1 / (float)n1 : 0, steel); }
    x += w + gap;
    if (Wolf())
    {
        double left = g_wolfUntil - g_now;
        snprintf(text, sizeof text, "%.0f s", left > 0 ? left : 0);
        ReadoutBar(d, x, y, w, "WOLF SPIRIT", text, s_s2Seconds > 0 ? (float)(left / s_s2Seconds) : 0, hot);
    }
    else if (s2 >= n2)
    {
        /* charged: her key, pulsing */
        snprintf(text, sizeof text, "PRESS %s", s_keys[1].label);
        ReadoutBar(d, x, y, w, "WOLF SPIRIT", text, 1, HF_RGBA(240, 110, 70, (int)(150 + 90 * sinf(t * 6))));
    }
    else { snprintf(text, sizeof text, "%d / %d", s2, n2); ReadoutBar(d, x, y, w, "WOLF SPIRIT", text, n2 > 0 ? (float)s2 / (float)n2 : 0, steel); }
    return 1;
}
static void ReadoutInstall(void)
{
    static int once;
    if (once++) return;
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || !hf->add_screen || !hf->screen_show) { Log("readout: this HellForge has no screens: her charges show in the log only"); return; }
    HfScreen screen = {sizeof screen, "Lappland's charges", 0, 0, NULL, ReadoutDraw, NULL, NULL};
    int id = hf->add_screen(self, &screen);
    if (!id) { Log("readout: the screen was refused: her charges show in the log only"); return; }
    hf->screen_show(self, id, 1);
}

/* ---- the hit code (another thread): her armour penetration --------------------------------------------------------
 * A slash is no bullet: its round has slash_ap for the game's calculation of its hit, put back after (the kit base
 * restores it): the hit's penetration by impact angle (+0x9C, +0xA0, +0xA4), as Ascalon's mark raises its ticks'. In
 * Wolf Spirit her melee and slash hits have s2_ap (Arts damage: armour does not turn it). */
static void HitBefore(KbHitCall* c)
{
    int wolf = Wolf();
    if (c->kind != KB_HIT_CALC || (s_slashAp <= 0 && !(wolf && s_s2Ap > 0))) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t h[HIT_SIZE];
    if (!me || !ReadAt((uintptr_t)c->hit, h, sizeof h)) return;
    uint32_t kind = Word(h), target = Word(h + 0x20), dealer = Word(h + 0x80), owner = Word(h + 0x100);
    if (!target || target == me || !(dealer == me || (owner == me && (!dealer || Mine(dealer))))) return;
    float ap = 0;
    if (kind == 0)
    {
        int owed = 0;
        for (int i = 0; i < TICKS && !owed; i++) owed = g_tick[i].e == target && g_tick[i].left > 0;
        if (!owed) return;
        ap = wolf && s_s2Ap > s_slashAp ? s_s2Ap : s_slashAp;
    }
    else if ((kind == 5 || kind == 6 || kind == 7) && wolf) ap = s_s2Ap;
    if (ap <= 0) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;   /* not the reviewed layout */
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = c->saved[k] > ap ? c->saved[k] : ap;
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
    g_pierced++;
}

/* ---- the damage event ------------------------------------------------------------------------------------------- */
static uint32_t g_rng = 0x9E3779B9u;
static float Chance(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (float)(g_rng >> 8) * (1.0f / 16777216.0f); }
/* Sundial: a share of the hits on her cancelled (her chance to resist Physical damage): hits, not damage over time
 * (kind 2: fire, gas, acid) */
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    (void)me;
    if (!atomic_load(&g_sundialOn) || d->kind == 2 || d->amount <= 0 || Chance() >= s_s1Resist) return;
    e->cancel = 1;
    if (g_resisted++ < 20) Log("Sundial: a hit of %d on her cancelled", d->amount);
}
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (e->cancel || d->amount <= 0 || d->target == me) return;
    /* a slash landing: her damage round on an enemy it was spawned over */
    if (d->kind == 0 && MineHit(d))
        for (int j = 0; j < TICKS; j++)
            if (g_tick[j].e == d->target && g_tick[j].left > 0 && g_tick[j].until >= g_now)
            {
                g_tick[j].left--;
                d->amount = g_tick[j].amount > 0 ? g_tick[j].amount : 1;
                g_tickHits++;
                QueueHit(d->target, 0, 1);
                return;
            }
    /* her melee, told as Voymastina and Ascalon tell it: a hit of hers of kind 5, 6 or 7 (impact, ability, flat) that
     * lands within 6 m of her, on anything but a Helldiver or a friend */
    float mePos[3];
    uint8_t tid[24];
    if (!(d->kind == 5 || d->kind == 6 || d->kind == 7) || !MineHit(d) || !PlayerPose(mePos, NULL) || Dist2(d->position, mePos) >= 6.0f * 6.0f) return;
    if (!Descriptor(d->target, tid) || Quad(tid) == AVATAR || FriendRes(Quad(tid))) return;
    int32_t base = d->amount;
    double mult = Mult();
    if (mult != 1) ScaleDamage(d, mult);
    /* only an enemy charges her skills, is silenced and is passed over by the swing's slash (not a crate or a fence) */
    if (!FoeKind(Quad(tid))) return;
    AddFoe(d->target, Quad(tid));
    QueueHit(d->target, base, 0);
}

/* ---- events ------------------------------------------------------------------------------------------------------ */
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    DropFoe(k->victim);
    for (int i = 0; i < SILENT; i++) { uint32_t v = k->victim; atomic_compare_exchange_strong(&g_silent[i], &v, 0); }
}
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
static void OnHeld(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar && w->avatar == atomic_load(&g_avatar) && w->resource != g_heldRes) { g_heldRes = w->resource; g_swingDamage = 0; }
    OnWeapon(mod, info, user);
}
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (info->kind == HF_ON_PLAYER_SPAWN)
    {
        if (p->entity && p->entity != atomic_load(&g_avatar)) { atomic_store(&g_avatar, p->entity); g_avatarNet = 0; }
        g_alive = 1;
        LearnNet();
        return;
    }
    g_alive = 0;
    /* Sundial lasts until she dies; her charges start again with her */
    if (atomic_exchange(&g_sundialOn, 0)) Log("Sundial: off (she is down)");
    atomic_store(&g_wolfOn, 0);
    g_s1Charge = g_s2Charge = 0;
    g_swing.pending = 0;
}
/* Co-op, for bug reports: whether this machine is solo, the host or a joiner. Enemies' abilities run on the host, so
 * her silence works solo and as the host; a joiner's does not reach it yet. */
static const char* RoleName(uint32_t r) { return r == HF_SESSION_HOST ? "host" : r == HF_SESSION_JOINER ? "joiner" : "solo"; }
static void SessionFrame(int force)
{
    static double at;
    if (!force && g_now < at) return;
    at = g_now + 2;
    HfSession ses;
    memset(&ses, 0, sizeof ses);
    if (hf->session) hf->session(self, &ses);
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(self);
    uint32_t n = 0;
    if (!pm || !ReadAt(pm + 0x84, &n, 4) || n > 4) n = 0;
    if (force || ses.role != g_role || n != g_players)
        Log("co-op: %s, %u player%s in the lobby%s%s", RoleName(ses.role), n, n == 1 ? "" : "s", hf->session ? "" : " (no session API: read as solo)",
            ses.role == HF_SESSION_JOINER ? ": as a joiner her silence does not reach the host yet" : "");
    g_role = ses.role;
    g_players = n;
}
/* her Helldiver's network id from the player list (Hina 0.1.4: no spawn event of hers may name it) */
static void NetFromPlayers(void)
{
    static double at;
    if (g_now < at) return;
    at = g_now + 1;
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(self), lu = (uintptr_t)hf_global_LocalUser(self);
    uint64_t mine = 0, peer = 0;
    uint32_t count = 0, net = 0;
    if (!pm || !lu || !ReadAt(lu + 0xB398, &mine, 8) || !mine || !ReadAt(pm + 0x84, &count, 4) || count > 4) return;
    for (uint32_t i = 0; i < count; i++)
        if (ReadAt(pm + 0x2C8 + 0x38u * i, &peer, 8) && peer == mine && ReadAt(pm + 0x3A8 + 0x20u * i, &net, 4) && NetOk(net))
        {
            g_avatarNet = net;
            return;
        }
}

static void Reset(const char* why)
{
    int start = !strcmp(why, "mission start");
    if (start) KitDecide();
    if (start) g_role = g_players = ~0u;   /* logged again at the mission's first frame */
    if (g_swings || g_meleeHits || g_slashes)
        Log("%s (%s, %u players): %u swings, %u melee hits; %u slashes sent, %u landed (%u damage rounds, %u landed); %u silences, %u running abilities "
            "interrupted, %u calls for reinforcements refused; Wolf Spirit %u times; %u hits on her cancelled by Sundial; %u hits given her armour penetration",
            why, RoleName(g_role), g_players == ~0u ? 0 : g_players, g_swings, g_meleeHits, g_slashes, g_slashHits, g_ticks, g_tickHits, g_silences, g_cuts,
            atomic_load(&g_callsRefused), g_wolves, g_resisted, g_pierced);
    Body(start);
    g_swings = g_meleeHits = g_slashes = g_slashHits = g_ticks = g_tickHits = g_silences = g_cuts = g_resisted = g_wolves = g_pierced = 0;
    atomic_store(&g_callsRefused, 0);
    g_s1Charge = g_s2Charge = 0;
    atomic_store(&g_sundialOn, 0);
    atomic_store(&g_wolfOn, 0);
    g_wolfUntil = 0;
    g_swingDamage = 0;
    memset(&g_swing, 0, sizeof g_swing);
    memset(g_tick, 0, sizeof g_tick);
    for (int k = 0; k < SILENT; k++) atomic_store(&g_silent[k], 0);
    atomic_store(&g_hitOut, atomic_load(&g_hitIn));
    if (start) g_avatarNet = 0;
    memset(g_foe, 0, sizeof g_foe);
    memset(g_foeRes, 0, sizeof g_foeRes);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gameSize = 0, exeSize = 0;
    uintptr_t g = hf->module_base("game.dll", &gameSize), x = hf->module_base("helldivers2.exe", &exeSize);
    if (!g || !x || gameSize != 74727424u || exeSize != 60719104u) { Log("REFUSED: the game's modules are not build " BUILD "'s: her kit stays off"); return; }
    game = g;
    exe = x;
    HitsInstall("her hits");
    KbWorldInstall();
    g_staminaOk = hf->code_matches(game + 0xA50E2D, "f3 42 0f 11 8c 11 54 78 54 00");
    /* the interrupt and its one caller, as reviewed (Silence Probe) */
    if (hf->code_matches(game + 0x7CB610, "44 89 4c 24 20 44 89 44 24 18 53 55 56 57 41 55 41 56 41 57 48 81 ec a0 00 00 00 33 f6 8b da 3b 15") &&
        hf->code_matches(game + 0x941FAC, "48 8b 0d 8d 46 9e 02 41 b9 01 00 00 00 8b d3 45 8d 41 01 e8"))
        g_interrupt = (InterruptFn)(game + 0x7CB610);
    if (!hf->code_matches(game + 0x957390, "40 55 53 41 55 41 56 41 57 48 8d ac 24 a0 f6 ff ff 48 81 ec 60 0a 00 00") ||
        hf->hook_ex(self, game + 0x957390, (void*)DRequest, (void**)&o_request, 0) || !o_request)
    {
        o_request = NULL;
        Log("silence: the call for reinforcements could not be reached: a silenced enemy's call still brings them");
    }
    ReadoutInstall();
    Log("ready: silence %s, a running special %s; Wolf Spirit on %s", o_request ? "stops calls for reinforcements" : "leaves calls for reinforcements",
        g_interrupt ? "is interrupted" : "runs out (the interrupt is not the reviewed code)", s_keys[1].label);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();   /* the options screen's changes, in a mission or not */
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission || !game || !kb_kit_on) return;   /* (standing by: another kit is picked) */
    MyItems();
    SessionFrame(0);
    if (!NetOk(g_avatarNet)) NetFromPlayers();
    if (Wolf() && g_now >= g_wolfUntil) { atomic_store(&g_wolfOn, 0); Log("Wolf Spirit: over; its charge starts again"); }
    static int prev[3], armed[3];
    static double downAt[3];
    int focused = Focused();
    int mods = focused ? ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? KM_SHIFT : 0) | ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? KM_CTRL : 0) |
                         ((GetAsyncKeyState(VK_MENU) & 0x8000) ? KM_ALT : 0) : 0;
    for (int i = 0; i < 3; i++)
    {
        int own = s_keys[i].vk == VK_SHIFT ? KM_SHIFT : s_keys[i].vk == VK_CONTROL ? KM_CTRL : s_keys[i].vk == VK_MENU ? KM_ALT : 0;
        int down = focused && (GetAsyncKeyState(s_keys[i].vk) & 0x8000) != 0 && (mods & ~own) == s_keys[i].mods;
        static unsigned long long fired[3];
        int press = 0;
        if (own)
        {
            /* a modifier alone (Ctrl): on its release, unless a combo of it went off meanwhile */
            if (down && !prev[i]) { armed[i] = 1; downAt[i] = g_now; }
            if (!down && prev[i] && armed[i] && g_now - downAt[i] < 0.6) press = 1;
            if (!down) armed[i] = 0;
        }
        else if (down && !prev[i])
        {
            press = 1;
            for (int j = 0; j < 3; j++) armed[j] = 0;
        }
        if (press && GetTickCount64() - fired[i] > 300 && g_alive && atomic_load(&g_avatar) && (fired[i] = GetTickCount64(), 1))
        {
            static unsigned told;
            if (i == 1) WolfSpirit();
            else if (told++ < 4) Log("%s: %s is not in this build yet", s_keys[i].label, i == 0 ? "her swords" : "Wolf's Path");
        }
        prev[i] = down;
    }
    SwingFrame();
    HitsFrame();
    SilenceFrame();
    Exhaustion();
    static unsigned refusedTold;
    unsigned refused = atomic_load(&g_callsRefused);
    if (refused != refusedTold) { refusedTold = refused; if (refused && refused <= 30) Log("silence: a silenced enemy's call for reinforcements came to nothing (%u this mission)", refused); }
}

/* ---- settings read and set by name (the options screen) ----------------------------------------------------------- */
static const KbOption kOptions[] = {
    {"slash_reach", &s_slashReach, NULL}, {"slash_angle", &s_slashAngle, NULL}, {"slash_share", &s_slashShare, NULL}, {"slash_targets", NULL, &s_slashTargets},
    {"slash_delay", &s_slashDelay, NULL}, {"slash_base", &s_slashBase, NULL}, {"slash_ap", &s_slashAp, NULL},
    {"silence_seconds", &s_silenceSeconds, NULL}, {"silence_calls", NULL, &s_silenceCalls},
    {"s1_hits", NULL, &s_s1Hits}, {"s1_mult", &s_s1Mult, NULL}, {"s1_resist", &s_s1Resist, NULL},
    {"s2_hits", NULL, &s_s2Hits}, {"s2_seconds", &s_s2Seconds, NULL}, {"s2_mult", &s_s2Mult, NULL}, {"s2_targets", NULL, &s_s2Targets}, {"s2_ap", &s_s2Ap, NULL},
    {"hp_mult", &s_hpMult, NULL}, {"stamina_mult", &s_staminaMult, NULL},
};
HF_MOD_EXPORT int lappland_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int lappland_option_set(const char* name, double value) { return OptionSet(name, value); }

#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
/* the options screen's SKILLS view: {setting} her value, {setting%} as a percentage */
static const KbOpSkill kSkills[] = {
    {-1, "LORD", "Each melee swing also sends a slash forward: {slash_share%} of the swing's damage to the first enemy ahead, "
        "the way you look, within {slash_reach} m that the swing itself did not hit. Any melee weapon will do.", NULL},
    {-1, "SPIRITUAL DESTRUCTION", "An enemy her swing or slash hits is silenced for {silence_seconds} s: no call for reinforcements, "
        "summon, leap, charge or spit. Its plain attacks stay.", NULL},
    {0, "SUNDIAL", "Each of her melee and slash hits charges it. At {s1_hits} hits it turns on by itself and stays until she dies: "
        "{s1_mult%} more melee and slash damage, and {s1_resist%} of the hits on her are cancelled. Her own swords on this key come "
        "in a later build.", NULL},
    {1, "WOLF SPIRIT", "Charged by {s2_hits} of her hits. Press to start {s2_seconds} s of {s2_mult%} more damage: each slash deals "
        "the swing's full damage to {s2_targets} enemies, and her hits go through armour. Its charge starts again when it ends.", NULL},
    {2, "WOLF'S PATH", "A dash that cuts and silences everything on its path. Not in this build yet.", NULL},
};
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    RosterJoin("lappland", "Lappland");
    kb_ini = "lappland.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    KB_SETTINGS(kSettings);
    KB_OPTIONS(kOptions);
    kb_damage_taken = DamageTaken;
    kb_damage_dealt = DamageDealt;
    kb_hit_before = HitBefore;
    /* her body: Arknights rules, a Helldiver's own, no T-Doll Hellbomb */
    s_hpMult = 1.0f;
    s_staminaMult = 1.0f;
    s_hellbomb = 0;
    LoadSettings();
    kb_op_skills = kSkills;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Arknights. A Lord whose swings reach out, and whose hits silence what they touch.";
    kb_op_portrait = kOpIcon;   /* (her icon until a portrait of her own) */
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "lappland", "Lappland", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, s_optionsKey);
    api->log(mod, "Lappland %s: her swings send slashes and silence; Wolf Spirit on %s", VERSION, s_keys[1].label);
    if (s_badKey) api->log(mod, "lappland.ini: a key could not be read (bits %d: s1, s2, s3); its default stays", s_badKey);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* her damage round: a copy of the Liberator's */
    HfProjectile tick = {sizeof tick};
    tick.base = 7;
    tick.name = "yui/lappland/slash";
    g_tickType = api->add_projectile(mod, &tick);
    if (!g_tickType) api->log(mod, "her damage round was refused: her slashes deal no damage");
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Lappland stays off");
    return 0;
}
