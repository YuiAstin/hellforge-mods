/* Macchiato (yui.macchiato): Makiatto's kit from Girls' Frontline 2 (WA 2000) as abilities on keys for your own Helldiver:
 * a sniper who freezes an enemy, then breaks it with a shot on its weak spot. Built on the kit base (kitbase/,
 * docs/kit-base.md); the design is docs/macchiato-design.md.
 *
 *   rifle.h   her WA 2000 in the armory, and which rifles count
 *   weak.h    an enemy's weak spots
 *   cold.h    Frozen, Frigid and the shatter            hold.h   how a Frigid enemy is held
 *   fx.h      the barrier's bubble, the shatter's burst
 *
 *   Cold Precision Shot (key_s1, Z)      her next s1_shots rifle shots deal s1_mult and make what they hit Frozen (Frigid
 *     if it was close to it); each that lands gives Cold Conviction (+conviction_mult, up to 3), cleared by her other skills
 *   Professional Tactics (key_s2, X)     her next rifle shot deals s2_mult and staggers; 2 stacks of Standard Approach (each cuts
 *     the next blast on her by approach_cut); +s2_conf Confectance
 *   Absolute Mental Defense (key_s3, C)  Frost Barrier: a shield of barrier_amount for barrier_seconds; the enemy that breaks it is Frigid.
 *     Alert: while it holds, an enemy within alert_range that picks her as its target (or hits her) is shot and Frozen
 *   Battlefield Insight (passive)        weak spots take insight_weakspot more from her rifle; Frozen enemies frozen_bonus more; above
 *     steady_health of her health she cannot be knocked down and Alert reaches insight_range farther
 *   Confectance: full, her next Cold Precision hit makes its target Frigid at once
 *
 * Co-op: each machine raises its own player's hits; the cold on enemies is told to every machine (cold.h); rounds and
 * statuses go through the host (kb_act.h).
 *
 * Research credit: the kit base's (Helldiver Survival Rework by enochlophobianumerophobia, MIT; HD2Runtime by SkyeShade).
 * See THIRD_PARTY_NOTICES.md. */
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
#include "hellforge_functions.h"

#define VERSION "0.1.28"
#define BUILD "25480438"

#define KB_KEYS 4   /* her three skills, and her rifle's key (key_rifle) */
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_frozen.h"
#include "kitbase/kb_parts.h"
#include "kitbase/kb_allies.h"
#include "kitbase/kb_act.h"
#include "kitbase/kb_body.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_guard.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_options.h"
#include "kitbase/kb_roster.h"
/* kb_wield.h and kb_world.h both define ResOf (the same read); kb_wield's is renamed while it is included */
#define ResOf ResOfWield
#include "kitbase/kb_wield.h"
#undef ResOf

KB_ROSTER_EXPORTS(macchiato)
KB_OPTIONS_EXPORTS(macchiato)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_s1Cd = 12, s_s1Mult = 1.6f, s_conviction = 0.1f, s_chillCold = 50, s_chillShot = 15;
static int s_s1Shots = 3, s_convictionMax = 3, s_anyGun = 0;
static float s_s2Cd = 15, s_s2Mult = 1.3f, s_s2Stagger = 60, s_approachCut = 0.25f;
static int s_s2Conf = 4, s_confMax = 6;
static float s_s3Cd = 45, s_barrier = 300, s_barrierSeconds = 20, s_alertRange = 27, s_alertDamage = 300, s_alertEvery = 2;
static int s_alertPer = 2;
static float s_insightWeak = 0.4f, s_frozenBonus = 0.2f, s_steadyHealth = 0.8f, s_insightRange = 3;
static float s_frozenAp = 3;       /* Battlefield Insight: her rifle's shots on a Frozen or Frigid enemy pierce this much more armour */
static float s_callCd = 0;   /* (0.1.27: 30 s, and with no sign of it the key seemed to fail: Yui) */
static float s_frozenSeconds = 8, s_frigidSeconds = 5, s_shatterMult = 8, s_holdShare = 0.98f, s_stunBuildup = 200, s_slowBuildup = 60;
static int s_waDamage = 380, s_waDurable = 120, s_waAp = 4, s_waMagazine = 5, s_waSpares = 12, s_waRpm = 180;
static float s_waRecoil = 0.6f;
static int s_alertSound = 1, s_barrierFx = 1, s_shatterFx = 1, s_tracerFx = 1, s_testKeys = 0;   /* (test_keys = 1 in the ini: J shows her effects ahead of the camera) */
static float s_bubbleSize = 1.15f, s_burstSize = 1.92f;

static const KbSetting kSettings[] = {
    KB_F("s1_cooldown", s_s1Cd, 0, 600), KB_I("s1_shots", s_s1Shots, 1, 30), KB_F("s1_mult", s_s1Mult, 1, 20),
    KB_F("conviction_mult", s_conviction, 0, 5), KB_I("conviction_max", s_convictionMax, 0, 20), KB_I("any_gun", s_anyGun, 0, 1),
    KB_F("s2_cooldown", s_s2Cd, 0, 600), KB_F("s2_mult", s_s2Mult, 1, 20), KB_F("s2_stagger", s_s2Stagger, 0, 500), KB_F("approach_cut", s_approachCut, 0, 0.33f),
    KB_I("s2_conf", s_s2Conf, 0, 50), KB_I("conf_max", s_confMax, 1, 50),
    KB_F("s3_cooldown", s_s3Cd, 0, 3600), KB_F("barrier_amount", s_barrier, 0, 100000), KB_F("barrier_seconds", s_barrierSeconds, 1, 600),
    KB_F("alert_range", s_alertRange, 0, 500), KB_F("alert_damage", s_alertDamage, 0, 100000), KB_I("alert_per", s_alertPer, 1, 20), KB_F("alert_every", s_alertEvery, 0.1f, 60),
    KB_F("insight_weakspot", s_insightWeak, 0, 20), KB_F("steady_health", s_steadyHealth, 0, 1.01f), KB_F("insight_range", s_insightRange, 0, 100),
    KB_F("frozen_bonus", s_frozenBonus, 0, 20), KB_F("frozen_seconds", s_frozenSeconds, 0.5f, 60), KB_F("frigid_seconds", s_frigidSeconds, 0.5f, 60),
    KB_F("shatter_mult", s_shatterMult, 1, 50), KB_F("chill_cold", s_chillCold, 0, 100), KB_F("chill_shot", s_chillShot, 0, 100),
    KB_F("frozen_ap", s_frozenAp, 0, 10), KB_F("rifle_key_cooldown", s_callCd, 0, 600),
    KB_F("hold_share", s_holdShare, 0, 0.99f), KB_F("stun_buildup", s_stunBuildup, 0, 1000), KB_F("slow_buildup", s_slowBuildup, 0, 1000),
    KB_I("barrier_fx", s_barrierFx, 0, 1), KB_I("shatter_fx", s_shatterFx, 0, 1), KB_I("tracer_fx", s_tracerFx, 0, 1), KB_I("alert_sound", s_alertSound, 0, 1), KB_I("test_keys", s_testKeys, 0, 1), KB_F("bubble_size", s_bubbleSize, 0.5f, 4), KB_F("burst_size", s_burstSize, 0.3f, 5),
    KB_I("wa_damage", s_waDamage, 1, 100000), KB_I("wa_durable", s_waDurable, 0, 100000), KB_I("wa_ap", s_waAp, 0, 10), KB_I("wa_magazine", s_waMagazine, 1, 200),
    KB_I("wa_spares", s_waSpares, 0, 100), KB_I("wa_rpm", s_waRpm, 30, 1200), KB_F("wa_recoil", s_waRecoil, 0, 5),
    KB_F("hp_mult", s_hpMult, 0.1, 10), KB_F("stamina_mult", s_staminaMult, 0.1, 20), KB_I("hellbomb_on_exhaustion", s_hellbomb, 0, 1),
    KB_I("hellbomb_explosion", s_hellbombRow, 0, 100000), KB_F("hellbomb_hold", s_hellbombHold, 0, 10),
};
static __attribute__((unused)) void DefaultIni(FILE* f)
{
    fprintf(f, "; Macchiato %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q). The game still sees the keys too (Shift sprints, R reloads), so pick ones it leaves alone.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; key_rifle (none until you bind one): puts her WA 2000 in her support slot, for a loadout without it, and pressed\n"
               "; again gives her a support weapon of her own kind back; rifle_key_cooldown s after it is put away or lost.\n"
               "key_rifle = %s\nrifle_key_cooldown = %g\n"
               "; Her skills and passives work with a sniper, marksman or anti-materiel rifle in hand; any_gun = 1: with any gun.\n"
               "any_gun = %d\n"
               "; Cold Precision Shot: cooldown; her next s1_shots shots that hit deal s1_mult times and freeze. Each gives a stack of Cold\n"
               "; Conviction: conviction_mult more damage a stack (0.1: +10%%), up to conviction_max, cleared by her other skills.\n"
               "s1_cooldown = %g\ns1_shots = %d\ns1_mult = %g\nconviction_mult = %g\nconviction_max = %d\n"
               "; Professional Tactics: cooldown; her next shot that hits deals s2_mult times with a stagger of s2_stagger. 2 stacks of\n"
               "; Standard Approach (up to 3): the next explosion on her is cut by approach_cut a stack (0.25: 25%%), one stack a hit.\n"
               "; It gives s2_conf Confectance (at most conf_max): full, her next Cold Precision hit freezes its target solid.\n"
               "s2_cooldown = %g\ns2_mult = %g\ns2_stagger = %g\napproach_cut = %g\ns2_conf = %d\nconf_max = %d\n"
               "; Absolute Mental Defense: cooldown; a shield of barrier_amount for barrier_seconds; whoever breaks it is frozen solid.\n"
               "; While it holds, an enemy within alert_range m that picks her as its target (or hits her) is shot for alert_damage and\n"
               "; Frozen: at most alert_per shots every alert_every s, the same enemy no more often than that.\n"
               "s3_cooldown = %g\nbarrier_amount = %g\nbarrier_seconds = %g\nalert_range = %g\nalert_damage = %g\nalert_per = %d\nalert_every = %g\n"
               "; Battlefield Insight: weak spots take insight_weakspot more from her rifle (0.4: +40%%). Above steady_health of her\n"
               "; health (0.8: 80%%; 1.01: never) she cannot be knocked down and Alert reaches insight_range m farther.\n"
               "insight_weakspot = %g\nsteady_health = %g\ninsight_range = %g\n"
               "; The cold. Frozen (frozen_seconds): slowed (slow_buildup), and she deals frozen_bonus more to it. More cold on a Frozen\n"
               "; enemy, chill_cold a Cold Precision hit and chill_shot any other shot, makes it Frigid at 100: for frigid_seconds it\n"
               "; stands almost still (hold_share of its speed gone, a stun of stun_buildup) and shrugs off every hit but an explosion or\n"
               "; her rifle on a weak spot: that one deals shatter_mult times and thaws it. Her rifle's shots on a Frozen or Frigid enemy\n"
               "; pierce frozen_ap more armour (her passive: its stability does not count).\n"
               "frozen_seconds = %g\nfrozen_bonus = %g\nfrozen_ap = %g\nchill_cold = %g\nchill_shot = %g\nfrigid_seconds = %g\nshatter_mult = %g\nhold_share = %g\nstun_buildup = %g\nslow_buildup = %g\n"
               "; Her ice: barrier_fx the snow globe of her barrier (1 shown), shatter_fx the burst of a shattered enemy, tracer_fx the\n"
               "; white line and the blast of Alert's shot, and their sizes: the globe's radius in metres, the burst's width over its enemy's height.\n"
               "; alert_sound 1: each of Alert's shots is heard, as her rifle's.\n"
               "barrier_fx = %d\nshatter_fx = %d\ntracer_fx = %d\nalert_sound = %d\nbubble_size = %g\nburst_size = %g\n"
               "; Her WA 2000 (in the armory; from the next start of the game): damage, to durable parts, armour penetration, rounds,\n"
               "; spare magazines, rounds a minute, and its recoil as a share of the R-63 Diligence's.\n"
               "wa_damage = %d\nwa_durable = %d\nwa_ap = %d\nwa_magazine = %d\nwa_spares = %d\nwa_rpm = %d\nwa_recoil = %g\n"
               "; Her body: hp_mult times a Helldiver's health, stamina_mult times her sprint. hellbomb_on_exhaustion 1 sets off a\n"
               "; Hellbomb on her if she runs her stamina dry (a T-Doll's price).\n"
               "hp_mult = 1.5\nstamina_mult = 2\nhellbomb_on_exhaustion = 1\n",
            VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label, s_keys[3].label[0] ? s_keys[3].label : "none", (double)s_callCd, s_anyGun, (double)s_s1Cd, s_s1Shots, (double)s_s1Mult, (double)s_conviction, s_convictionMax,
            (double)s_s2Cd, (double)s_s2Mult, (double)s_s2Stagger, (double)s_approachCut, s_s2Conf, s_confMax, (double)s_s3Cd, (double)s_barrier, (double)s_barrierSeconds,
            (double)s_alertRange, (double)s_alertDamage, s_alertPer, (double)s_alertEvery, (double)s_insightWeak, (double)s_steadyHealth, (double)s_insightRange,
            (double)s_frozenSeconds, (double)s_frozenBonus, (double)s_frozenAp, (double)s_chillCold, (double)s_chillShot, (double)s_frigidSeconds, (double)s_shatterMult, (double)s_holdShare,
            (double)s_stunBuildup, (double)s_slowBuildup, s_barrierFx, s_shatterFx, s_tracerFx, s_alertSound, (double)s_bubbleSize, (double)s_burstSize, s_waDamage, s_waDurable, s_waAp, s_waMagazine, s_waSpares, s_waRpm, (double)s_waRecoil);
}

/* ---- state ---------------------------------------------------------------------------------------------------- */
static double g_cd[3];
static int g_coldLeft, g_tacticsLeft, g_conviction, g_approach, g_conf, g_rifleHeld;
static double g_barrierUntil;
static float g_healthMost;
static unsigned g_casts[3], g_coldHits, g_weakHits, g_answers, g_broke;
#include "weak.h"
/* the hold on the enemies that are Frigid now (kitbase/kb_frozen.h) */
static int FrigidList(uint32_t* out, int max);
static void HoldFrame(void)
{
    uint32_t list[KB_HOLD_MAX];
    KbHoldFrame(list, FrigidList(list, KB_HOLD_MAX), s_holdShare);
}
#include "fx.h"
#include "cold.h"
#include "rifle.h"
#include "call.h"

static void Confect(int n) { g_conf += n; if (g_conf > s_confMax) g_conf = s_confMax; if (g_conf < 0) g_conf = 0; }

/* ---- Absolute Mental Defense: the barrier and Alert -------------------------------------------------------------- */
static KbAlly* Barrier(void)
{
    KbAlly* a = g_now < g_barrierUntil ? AllyOf(atomic_load(&g_avatar)) : NULL;
    return a && a->pool >= 1 ? a : NULL;
}
static uint32_t g_answerRound, g_answerDamage, g_answerBlast, g_answerBlastDamage;
static uint32_t g_answered[8];       /* enemies an answer is on its way to: that hit is not one of her shots */
static double g_answeredUntil[8];
static double g_answerAt[20];        /* when the last answers went out */
static void AnswerDamage(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* d = g_answerDamage ? (HfDamageInfo*)hf->damage_row(g_answerDamage) : NULL;
    if (!d) { Log("Alert: its damage row was not found: it hits as the Diligence"); return; }
    d->standard_damage = (int32_t)s_alertDamage;
    d->durable_damage = (int32_t)(s_alertDamage / 3);
    for (int i = 0; i < 3; i++) d->armor_penetration[i] = (uint32_t)s_waAp;
    /* the round itself is unseen: her white tracer is drawn in its place (fx.h) */
    HfProjectileSettings* row = (HfProjectileSettings*)hf->projectile_row(g_answerRound);
    if (row && s_tracerFx) { row->spawn_effect = 0; row->flight_effect = 0; }
    /* where it lands: Hoshino's high-explosive blast to look at, harming and pushing nothing (a blast that dealt any
     * damage would shatter a Frigid enemy: cold.h) */
    HfDamageInfo* b = g_answerBlastDamage ? (HfDamageInfo*)hf->damage_row(g_answerBlastDamage) : NULL;
    if (b) { b->standard_damage = b->durable_damage = 0; b->demolition = b->stagger = b->push_force = 0; }
}
/* The sound source on a unit's root node. The API's "unit source" (+0x590) makes one with every call and it stays until the
 * unit goes: one for every shot filled the unit's list, and after about 1000 the game closed. So one is made and kept, and
 * another only once the game no longer knows it, as the game does for its own weapons (0x614A16). */
static void* UnitSound(HfWwiseApi* api, uintptr_t world, uint64_t unit)
{
    static uintptr_t inWorld;
    static uint64_t ofUnit;
    static uint32_t source;
    void* (*objectOf)(void*, uint32_t) = (void* (*)(void*, uint32_t))api->source_object;
    void* o = ofUnit == unit && inWorld == world ? objectOf((void*)world, source) : NULL;
    if (o && o != (void*)(intptr_t)-1) return o;
    source = ((uint32_t (*)(void*, uint64_t, uint32_t))api->unit_source)((void*)world, unit, 0);
    if (source == UINT32_MAX) { ofUnit = 0; return NULL; }
    ofUnit = unit; inWorld = world;
    o = objectOf((void*)world, source);
    return o == (void*)(intptr_t)-1 ? NULL : o;
}
/* Alert's shot is heard: her rifle's own firing sound, posted at her as the game posts a weapon's shot (Hoshino's left
 * gun, this repo: the Wwise source on her unit's root node, else the world's default source). The rifle in her hands
 * when it is one of hers (its sounds are loaded), else her WA 2000's. Heard on this machine; the others play it when
 * told of the tracer. */
static uint64_t g_heldRes;
static void RifleSound(uint32_t entity)
{
    static uint64_t eventOf;
    static uint32_t event;
    static unsigned told;
    uint64_t res = g_rifleHeld && g_heldRes ? g_heldRes : g_waRes;
    if (!s_alertSound || !res) return;
    if (res != eventOf)
    {
        HfField sf = HF_FIELD(ProjectileWeapon, fire_single_audio_event);
        HfLiveValue lv;
        memset(&lv, 0, sizeof lv);
        eventOf = res;
        event = hf->get_live(self, res, &sf, &lv) && lv.now.number > 0 ? (uint32_t)lv.now.number : 0;
        Log("Alert's sound: %016llx's firing sound is %08x", (unsigned long long)res, event);
    }
    HfWwiseApi* api = hf_global_WwiseApi(self);
    HfGame* g = hf_global_Game(self);
    uintptr_t world = g ? (uintptr_t)g->wwise_world : 0;
    if (!api || !world || !event || !api->post) { if (told++ < 2) Log("Alert's sound: none (%s)", event ? "the game's sound system was not found" : "the rifle names no firing sound"); return; }
    void* object = NULL;
    HfFn_EntityDescriptor desc = hf_fn_EntityDescriptor(self);
    const uint8_t* d = entity && desc ? desc(entity) : NULL;
    uint32_t index = 0, flags = 0;
    uintptr_t eng = game ? Pointer(game + 0x3326308u) : 0, ut = eng ? Pointer(eng + 0x18) : 0, unitOf = ut ? Pointer(ut + 0x748) : 0;
    if (d && ReadAt((uintptr_t)d + 0xC, &index, 4) && ReadAt((uintptr_t)d + 0x14, &flags, 4) && (flags & 1) && unitOf && api->unit_source && api->source_object)
    {
        uint64_t u = ((uint64_t (*)(uint32_t))unitOf)(index);
        if (u) object = UnitSound(api, world, u);
    }
    int at = object != NULL;
    if (!object)
    {
        uint32_t source = 0;
        if (!ReadAt(world + 0x4148, &source, 4) || !source) { if (told++ < 2) Log("Alert's sound: none (no source to play it from)"); return; }
        object = (void*)(uintptr_t)source;
    }
    ((uint64_t (*)(void*, uint32_t, void*, uint64_t))api->post)((void*)world, event, object, 0);
    if (told++ < 3) Log("Alert's sound: %08x posted %s", event, at ? "at her" : "on the world's default source");
}
static int Answer(uint32_t e, const char* what)
{
    float q[3], me[3], from[3], dir[3];
    uint8_t d[24];
    int k = FoeIndex(e), slot = -1;
    static unsigned why;
    /* (her barrier was up when the hit landed: DamageTaken asked for this, also for the hit that broke it) */
    if (k < 0 || !Alive(e) || !TargetPos(e, g_foeRes[k], q) || !PlayerPose(me, NULL)) { if (why++ < 8) Log("Alert: no answer to entity %u: %s", e, k < 0 ? "not an enemy it knows" : "it or she has no place"); return 0; }
    float reach = s_alertRange + (s_steady ? s_insightRange : 0);
    if (Dist2(q, me) > reach * reach) { if (why++ < 8) Log("Alert: no answer to entity %u: %.0f m away, Alert reaches %.0f m", e, (double)sqrtf(Dist2(q, me)), (double)reach); return 0; }
    for (int i = 0; i < s_alertPer && i < 20; i++) if (g_now - g_answerAt[i] >= s_alertEvery) slot = i;
    if (slot < 0 || !g_answerRound || !Descriptor(atomic_load(&g_avatar), d) || !UnitNode(Word(d + 12), NODE_HEAD, from)) { if (slot >= 0 && why++ < 8) Log("Alert: no answer to entity %u: %s", e, g_answerRound ? "her head was not found" : "it has no round"); return 0; }
    for (int i = 0; i < 3; i++) dir[i] = q[i] - from[i];
    float n = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!(n > 0.5f)) return 0;
    for (int i = 0; i < 3; i++) { dir[i] /= n; from[i] += dir[i] * 1.2f; }   /* clear of her own body */
    int free_ = 0;
    for (int i = 0; i < 8; i++) if (g_answeredUntil[i] < g_answeredUntil[free_]) free_ = i;
    g_answered[free_] = e;
    g_answeredUntil[free_] = g_now + 0.5;
    int r = KbShot(g_answerRound, from, dir);
    if (r == HF_ACT_WAITING || !Act("Alert's round", r)) { g_answeredUntil[free_] = 0; return 0; }
    g_answerAt[slot] = g_now;
    g_answers++;
    Tracer(from, q);
    RifleSound(atomic_load(&g_avatar));
    if (s_tracerFx && g_answerBlast)
    {
        static unsigned blasts;
        int br = KbBlast(g_answerBlast, q);
        if (blasts++ < 6) Log("Alert's blast: type %u at %.1f %.1f %.1f, answer %d", g_answerBlast, (double)q[0], (double)q[1], (double)q[2], br);
        /* its blast is hers: it does not stagger her when the enemy is at arm's length (the own-blast guard, kb_hits.h) */
        unsigned own = g_ownNext++ % KB_OWN_SLOTS;
        memcpy(g_ownPos[own], q, 12);
        atomic_store(&g_ownEmp[own], 0);
        atomic_store(&g_ownMs[own], GetTickCount64());
    }
    if (KbInCoop()) { MsgTracer m; memcpy(m.from, from, 12); memcpy(m.to, q, 12); KbSend(HF_TO_ALL, MSG_TRACER, &m, sizeof m); }
    Chill(e, s_chillCold, "Alert");
    static unsigned told;
    if (told++ < 16) Log("Alert: entity %u %s from %.0f m: answered", e, what, (double)sqrtf(Dist2(q, me)));
    return 1;
}
/* What an enemy is after: its behaviour record's target (the layout Lost Contact reads, HD2Runtime's research by SkyeShade:
 * [game+0x3326740]: map +0x40, count +0x20, records +0x60, 0x1F8 each, +0x18 the target). *known: it has a record here
 * (a joiner's machine has none: the host thinks for the enemies, and there Alert answers hits only). */
static uint32_t FoeTarget(uint32_t e, int* known)
{
    uintptr_t m = Pointer(game + 0x3326740), recs;
    uint32_t i, count = 0, t = 0;
    if (!m || !Lookup(m + 0x40, e, 1048576, &i) || !ReadAt(m + 0x20, &count, 4) || i >= count || i >= 16384 || !(recs = Pointer(m + 0x60))) return 0;
    *known = 1;
    return ReadAt(recs + 0x1F8ull * i + 0x18, &t, 4) ? t : 0;
}
/* Alert: while her barrier holds, the enemies within reach that have picked her as their target are shot, the one waiting
 * longest first (then the nearest), each no more often than alert_every; walls are respected. */
#define ALERT_SEEN 48
static struct { uint32_t e; double at; } g_alertSeen[ALERT_SEEN];
static void AlertFrame(void)
{
    static double next;
    static unsigned told, blind;
    uint32_t me = atomic_load(&g_avatar);
    float at[3], head[3];
    uint8_t d[24];
    if (g_now < next || !Barrier() || !PlayerPose(at, NULL) || !Descriptor(me, d) || !UnitNode(Word(d + 12), NODE_HEAD, head)) return;
    next = g_now + 0.15;
    float reach = s_alertRange + (s_steady ? s_insightRange : 0);
    int known = 0, after = 0;
    for (int shots = 0; shots < s_alertPer; shots++)
    {
        int best = -1, bestSeen = -1;
        double bestAt = 1e300;
        float bestD = 1e30f;
        for (int k = 0; k < FOES; k++)
        {
            uint32_t e = g_foe[k];
            float q[3], dir[3];
            if (!e || FoeTarget(e, &known) != me || !Alive(e) || !TargetPos(e, g_foeRes[k], q)) continue;
            float d2 = Dist2(q, at);
            if (!shots) after++;
            if (d2 > reach * reach) continue;
            int seen = -1;
            for (int j = 0; j < ALERT_SEEN; j++) if (g_alertSeen[j].e == e) seen = j;
            double last = seen >= 0 ? g_alertSeen[seen].at : -1e9;
            if (g_now - last < s_alertEvery || (last > bestAt) || (last == bestAt && d2 >= bestD)) continue;
            for (int j = 0; j < 3; j++) dir[j] = q[j] - head[j];
            if (!InSight(head, dir, q, e)) continue;
            best = k; bestSeen = seen; bestAt = last; bestD = d2;
        }
        if (best < 0) break;
        if (bestSeen < 0) { bestSeen = 0; for (int j = 1; j < ALERT_SEEN; j++) if (g_alertSeen[j].at < g_alertSeen[bestSeen].at) bestSeen = j; }
        g_alertSeen[bestSeen].e = g_foe[best];
        g_alertSeen[bestSeen].at = g_now;
        if (!Answer(g_foe[best], "is after her")) break;   /* (no round to spare just now: the next look) */
    }
    if (after && told++ < 6) Log("Alert: %d enemies are after her (reach %.0f m)", after, (double)reach);
    int any = 0;
    for (int k = 0; k < FOES; k++) any |= g_foe[k] != 0;
    if (!known && any && blind++ < 2) Log("Alert: the enemies' targets cannot be read here (a joiner's machine, or the game changed): it answers hits only");
}
static int Answered(uint32_t e)
{
    for (int i = 0; i < 8; i++) if (g_answered[i] == e && g_answeredUntil[i] > g_now) { g_answeredUntil[i] = 0; return 1; }
    return 0;
}
/* the enemy behind a hit on her: its owner or dealer, or what that is worn or held by */
static uint32_t Attacker(const HfDamageEvent* d)
{
    uint32_t who[2] = {EntityOfNet(d->owner), EntityOfNet(d->dealer)}, of = 0;
    for (int i = 0; i < 2; i++) if (who[i]) { if (FoeIndex(who[i]) >= 0) return who[i]; uint8_t t[24]; if (Descriptor(who[i], t) && FoeEntity(who[i], Quad(t), &of) && FoeIndex(of) >= 0) return of; }
    return 0;
}

/* ---- the damage event ------------------------------------------------------------------------------------------- */
static int g_shattered;   /* the hit being dealt now shattered its target (OnDamagePre calls Seen, then Dealt) */
static int HerShot(const HfDamageEvent* d) { return IsShot(d) && g_rifleHeld; }
static void DamageSeen(HfDamagePreEvent* e, HfDamageEvent* d)
{
    g_shattered = 0;
    if (FoeIndex(d->target) < 0) return;
    int what = ColdHit(e, d, HerShot(d) && WeakSpot(d));
    g_shattered = what == 2;
    /* her shot on a Frigid enemy is shrugged off, and its cold still lands: Frigid starts over */
    if (what == 1 && HerShot(d)) Later(d->target, DO_CHILL, s_chillShot, "her shot on it");
    if (what == 2 && !HerShot(d)) Shattered(d, d->kind == 4 ? "an explosion" : "a shell's direct hit");
}
static double g_boomAt = -10;
static void HellbombFired(const float pos[3]) { (void)pos; g_boomAt = g_now; }
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (e->cancel || d->amount <= 0 || g_now - g_boomAt < 2) return;   /* (the Hellbomb is a T-Doll's price: nothing keeps it off) */
    if (d->kind == 4 && g_approach > 0)
    {
        GuardShare(e, d, 1 - s_approachCut * g_approach);
        g_approach--;
        if (e->cancel) return;
    }
    KbAlly* b = Barrier();
    if (!b) return;
    uint32_t who = Attacker(d);
    AllyAbsorb(e, d);
    if (who) Later(who, DO_ANSWER, 0, NULL);
    else { static unsigned unknown; if (unknown++ < 8) Log("Alert: a hit on her barrier (kind %u, %d damage) from no enemy it can name: owner %u, dealer %u", d->kind, d->amount, d->owner, d->dealer); }
    if (b->pool >= 1) return;
    b->pool = 0;
    Later(me, DO_BROKEN, 0, NULL);
    g_barrierUntil = 0;
    g_broke++;
    if (who) Later(who, DO_FRIGID, 0, "it broke her Frost Barrier");
}
static uint32_t g_shotTarget, g_coldTarget;
static double g_shotAt = -1, g_coldAt = -10, g_shotMult = 1;
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (e->cancel || d->amount <= 0 || !HerShot(d) || FoeIndex(d->target) < 0) return;
    /* a round through two parts of one enemy is two hits in one frame: one shot of hers, raised the same */
    int same = d->target == g_shotTarget && g_shotAt == g_now;
    if (!same)
    {
        if (Answered(d->target)) { if (g_shattered) Shattered(d, "a hit of hers"); return; }   /* (a shatter is told and numbered whatever dealt it) */
        g_shotTarget = d->target;
        g_shotAt = g_now;
        double m = 1 + (double)s_conviction * g_conviction;
        if (!g_shattered && Frozen(d->target)) m *= 1 + s_frozenBonus;
        if (g_tacticsLeft > 0) { g_tacticsLeft--; m *= s_s2Mult; }
        if (g_coldLeft > 0)
        {
            g_coldLeft--;
            g_coldHits++;
            m *= s_s1Mult;
            g_coldTarget = d->target;
            g_coldAt = g_now;
            if (g_conviction < s_convictionMax) g_conviction++;
            if (!g_shattered)
            {
                if (g_conf >= s_confMax) { g_conf = 0; Later(d->target, DO_FRIGID, 0, "Cold Precision Shot with full Confectance"); }
                else Later(d->target, DO_CHILL, s_chillCold, "Cold Precision Shot");
            }
            Confect(1);
        }
        else if (!g_shattered && Frozen(d->target)) Later(d->target, DO_CHILL, s_chillShot, "her shots");
        g_shotMult = m;
    }
    int weak = WeakSpot(d);
    if (weak && !same) g_weakHits++;
    ScaleDamage(d, g_shotMult * (weak ? 1 + s_insightWeak : 1));
    if (g_shattered) Shattered(d, "her rifle on a weak spot");
    NoteTarget(d);
}
/* Battlefield Insight: her rifle's shots on a Frozen or Frigid enemy pierce frozen_ap more armour, for the game's
 * calculation of that hit and then put back (the kit base restores it), as the Executor's skill raises his (hit +0x9C,
 * +0xA0, +0xA4: the penetration by impact angle). In GFL2 her shots ignore a Frozen target's stability. */
static _Atomic unsigned g_pierced;
static void HitBefore(KbHitCall* c)
{
    if (c->kind != KB_HIT_CALC || s_frozenAp <= 0 || !g_inMission || !kb_kit_on || !g_rifleHeld) return;
    uint32_t me = atomic_load(&g_avatar);
    uint8_t h[HIT_SIZE];
    if (!me || !ReadAt((uintptr_t)c->hit, h, sizeof h)) return;
    uint32_t kind = Word(h), target = Word(h + 0x20), dealer = Word(h + 0x80), owner = Word(h + 0x100);
    if (!target || target == me || !(kind == 0 || kind == 1 || kind == 3)) return;
    if (!(dealer == me || (owner == me && (!dealer || Mine(dealer))))) return;
    if (!Frozen(target) && !Frigid(target)) return;
    memcpy(c->saved, h + 0x9C, 12);
    for (int k = 0; k < 3; k++) if (!(c->saved[k] >= 0 && c->saved[k] <= 12)) return;   /* not the reviewed layout */
    float up[3];
    for (int k = 0; k < 3; k++) up[k] = c->saved[k] + s_frozenAp;
    memcpy((uint8_t*)c->hit + 0x9C, up, 12);
    c->restore = 1;
    if (atomic_fetch_add(&g_pierced, 1) < 3) Log("Battlefield Insight: a shot on a cold enemy (entity %u) pierces %.0f more armour (%.0f -> %.0f)", target, (double)s_frozenAp, (double)c->saved[0], (double)up[0]);
}
/* the hit code (kb_hits.h): the part each hit of hers met; and Professional Tactics' stagger */
static void HitAfter(KbHitCall* c)
{
    uint8_t h[HIT_SIZE];
    if (!g_inMission || c->kind != KB_HIT_CALC || !ReadAt((uintptr_t)c->hit, h, sizeof h) || !Word(h + 0x20)) return;
    if (atomic_load(&g_hookTarget) != Word(h + 0x20) || memcmp(g_hookPos, h + 0x34, 12)) return;   /* not hers (Observe) */
    NoteHitPart(h);
    if (g_tacticsLeft > 0 && g_rifleHeld && c->out)
    {
        static unsigned told;
        uint32_t was = Word((uint8_t*)c->out + 0x0C), now = (uint32_t)s_s2Stagger;
        float f;
        memcpy(&f, &was, 4);
        /* a whole number or a float, whichever this field holds */
        int real = was > 100000;
        if (real) { float v = s_s2Stagger; if (f < v) memcpy((uint8_t*)c->out + 0x0C, &v, 4); }
        else if (was < now) memcpy((uint8_t*)c->out + 0x0C, &now, 4);
        if (told++ < 3) Log("Professional Tactics: stagger %g -> %g", real ? (double)f : (double)was, (double)s_s2Stagger);
    }
}

/* ---- the skills ------------------------------------------------------------------------------------------------- */
static void ColdPrecision(void)
{
    if (g_now < g_cd[0]) return;
    g_cd[0] = g_now + s_s1Cd;
    g_coldLeft = s_s1Shots;
    g_casts[0]++;
    Log("Cold Precision Shot: her next %d shots%s", s_s1Shots, g_rifleHeld ? "" : " (no sniper or marksman rifle in hand: they wait for one)");
}
static void Tactics(void)
{
    if (g_now < g_cd[1]) return;
    g_cd[1] = g_now + s_s2Cd;
    g_tacticsLeft = 1;
    g_conviction = 0;
    g_approach = g_approach + 2 > 3 ? 3 : g_approach + 2;
    Confect(s_s2Conf);
    g_casts[1]++;
    Log("Professional Tactics: her next shot, Standard Approach %d, Confectance %d", g_approach, g_conf);
}
static void MentalDefense(void)
{
    KbAlly* a = AllyOf(atomic_load(&g_avatar));
    if (g_now < g_cd[2]) return;
    if (!a) { AllySpawn(atomic_load(&g_avatar), AVATAR); a = AllyOf(atomic_load(&g_avatar)); }
    if (!a) return;
    g_cd[2] = g_now + s_s3Cd;
    a->pool = s_barrier;
    g_barrierUntil = g_now + s_barrierSeconds;
    g_conviction = 0;
    g_casts[2]++;
    Log("Absolute Mental Defense: a barrier of %.0f for %.0f s, Alert within %.0f m", (double)s_barrier, (double)s_barrierSeconds,
        (double)(s_alertRange + (s_steady ? s_insightRange : 0)));
}
static void PassiveFrame(void)
{
    int32_t hp = 0;
    KbAlly* a = AllyOf(atomic_load(&g_avatar));
    if (a && a->pool > 0 && g_now >= g_barrierUntil) a->pool = 0;   /* its time is up */
    if (!HealthOf(atomic_load(&g_avatar), &hp, NULL)) { s_steady = 0; return; }
    if (hp > g_healthMost) g_healthMost = (float)hp;
    s_steady = hp > 0 && hp >= s_steadyHealth * g_healthMost;
}
static void DoFrame(void)
{
    unsigned in = atomic_load(&g_doIn);
    for (; g_doOut != in; g_doOut++)
    {
        uint32_t e = g_do[g_doOut % DOS].e;
        const char* why = g_do[g_doOut % DOS].why;
        switch (g_do[g_doOut % DOS].what)
        {
        case DO_CHILL: Chill(e, g_do[g_doOut % DOS].amount, why); break;
        case DO_FRIGID: MakeFrigid(e, why); break;
        case DO_THAW: ColdTell(e, 0, 0); BurstEnemy(e); break;
        case DO_ANSWER: Answer(e, "hit her"); break;
        case DO_BROKEN:
            BubbleBreak(e);
            if (KbInCoop()) { MsgBarrier m = {0, -1}; KbSend(HF_TO_ALL, MSG_BARRIER, &m, sizeof m); }
            break;
        }
    }
}

/* ---- events ------------------------------------------------------------------------------------------------------ */
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    AllySpawn(s->entity, s->resource);
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    if (k->victim && k->victim == g_coldTarget && g_now - g_coldAt <= 1) { g_coldTarget = 0; Confect(1); }   /* (her helix) */
    DropFoe(k->victim);
    AllyKill(k->victim);
    Cold* c = ColdOf(k->victim, 0);
    if (c) memset(c, 0, sizeof *c);
    if (k->victim == g_lastTarget) g_lastTarget = 0;
}
static void OnHeld(HfMod* mod, const HfEventInfo* info, void* user)
{
    uint64_t res = ((const HfWeaponEvent*)info)->resource;
    static uint64_t told;
    g_rifleHeld = Rifle(res);
    g_heldRes = res;
    if (res && res != told && kb_kit_on) { told = res; Log("in hand: %016llx, %s", (unsigned long long)res, g_rifleHeld ? "a rifle of hers" : "no sniper or marksman rifle: her skills wait"); }
    OnWeapon(mod, info, user);
}
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    if (info->kind != HF_ON_PLAYER_SPAWN) { g_alive = 0; g_barrierUntil = 0; g_approach = g_conviction = 0; return; }
    if (p->entity && p->entity != atomic_load(&g_avatar)) { atomic_store(&g_avatar, p->entity); g_avatarNet = 0; }
    g_alive = 1;
    g_healthMost = 0;
    LearnNet();
}
static void Reset(const char* why)
{
    int start = !strcmp(why, "mission start");
    g_w = W_IDLE; g_called = g_wNew = 0; g_callLeft = 0; memset(g_wGone, 0, sizeof g_wGone);   /* (her called rifle went with the mission) */
    if (start) KitDecide();
    if (g_casts[0] || g_casts[1] || g_casts[2])
        Log("%s: casts %u / %u / %u; %u Cold Precision hits, %u weak-spot hits, %u enemies Frigid, %u shattered, %u hits shrugged off, %u answered by Alert, %u barriers broken",
            why, g_casts[0], g_casts[1], g_casts[2], g_coldHits, g_weakHits, g_freezes, g_shatters, g_shrugged, g_answers, g_broke);
    Body(start);
    if (start && s_hellbomb && s_hellbombRow == 125 && !hf->load_package(self, UINT64_C(0x346D785D6CA13FF4))) Log("the Hellbomb's package could not be loaded ahead");
    if (!start) AllyClear();   /* (allies spawn before the mission's first frame: kept at its start) */
    g_boomPending = 0;
    g_boomArmed = 0;
    memset(g_cd, 0, sizeof g_cd);
    memset(g_casts, 0, sizeof g_casts);
    memset(g_cold, 0, sizeof g_cold);
    memset(g_answeredUntil, 0, sizeof g_answeredUntil);
    memset(g_alertSeen, 0, sizeof g_alertSeen);
    for (int i = 0; i < 20; i++) g_answerAt[i] = -100;
    g_coldHits = g_weakHits = g_freezes = g_shatters = g_shrugged = g_answers = g_broke = 0;
    g_coldLeft = g_tacticsLeft = g_conviction = g_approach = g_conf = 0;
    g_barrierUntil = 0;
    g_healthMost = 0;
    g_doOut = atomic_load(&g_doIn);
    g_lastTarget = 0;
    s_steady = 0;
    HoldFrame();   /* lets go of everything */
    FxForget();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gameSize = 0, exeSize = 0;
    uintptr_t g = hf->module_base("game.dll", &gameSize), x = hf->module_base("helldivers2.exe", &exeSize);
    if (!g || !x || gameSize != 74727424u || exeSize != 60719104u) { Log("REFUSED: the game's modules are not build " BUILD "'s: her kit stays off"); return; }
    game = g;
    exe = x;
    HitsInstall("own-blast guard");
    KbWorldInstall();
    KbHoldInstall();
    if (!WieldPins()) Log("her rifle on its key: off (the inventory's code is not the reviewed one)");
    FxInstall();
    g_staminaOk = hf->code_matches(game + 0xA50E2D, "f3 42 0f 11 8c 11 54 78 54 00");
}

/* ---- for the HUD --------------------------------------------------------------------------------------------------- */
typedef struct MacchiatoHud
{
    uint32_t version, in_mission;
    float cd[3], cd_max[3];            /* seconds left, full cooldowns */
    uint32_t cold_left, tactics_left;  /* shots waiting: Cold Precision, Professional Tactics */
    uint32_t conf, conf_max, conviction, approach, rifle;
    float barrier, barrier_left;
    uint32_t keys[3];
    char key_label[3][24];
    float stamina;                     /* her stamina bar 0-1 (-1: unread), for the low-stamina warning */
    uint32_t hellbomb;
} MacchiatoHud;
static MacchiatoHud g_hud = {1};
static float g_viewOut[6];
static volatile int g_viewOk;
/* the cold enemies: x, y, z of the chest, seconds left, 1 Frozen / 2 Frigid */
static float g_coldOut[32][5];
static volatile int g_ncold;
static void HudFrame(void)
{
    int n = 0, fp;
    for (int pass = 2; pass > 0; pass--)
        for (int i = 0; i < COLD && n < 32; i++)
        {
            Cold* c = &g_cold[i];
            float p[3];
            double until = pass == 2 ? c->frigidUntil : c->frigidUntil > g_now ? 0 : c->frozenUntil;
            if (!c->e || until <= g_now || !TargetPos(c->e, 0, p)) continue;
            memcpy(g_coldOut[n], p, 12);
            g_coldOut[n][3] = (float)(until - g_now);
            g_coldOut[n++][4] = (float)pass;
        }
    g_ncold = n;
    g_viewOk = View(g_viewOut, g_viewOut + 3, &fp);
}
HF_MOD_EXPORT int macchiato_cold(unsigned version, float* out, int max)
{
    if (version != 1 || !out || max <= 0 || !g_inMission || !kb_kit_on) return 0;
    int n = g_ncold < max ? g_ncold : max;
    memcpy(out, g_coldOut, (size_t)n * 20);
    return n;
}
/* the shatter hits since `after` (a sequence number), 5 floats each (x, y, z, damage, sequence): how many */
HF_MOD_EXPORT int macchiato_shatters(unsigned version, unsigned after, float* out, int max)
{
    return version == 1 && g_inMission ? KbShatters(after, out, max) : 0;
}
HF_MOD_EXPORT int macchiato_view(unsigned version, float* out)
{
    if (version != 1 || !out || !g_viewOk || !g_inMission) return 0;
    memcpy(out, g_viewOut, 24);
    return 1;
}
HF_MOD_EXPORT MacchiatoHud* macchiato_hud_state(void)
{
    KbAlly* b = Barrier();
    float m[3] = {s_s1Cd, s_s2Cd, s_s3Cd};
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    for (int i = 0; i < 3; i++)
    {
        g_hud.cd[i] = (float)fmax(0, g_cd[i] - g_now);
        g_hud.cd_max[i] = m[i];
        g_hud.keys[i] = (uint32_t)s_keys[i].vk;
        memcpy(g_hud.key_label[i], s_keys[i].label, sizeof g_hud.key_label[i]);
    }
    g_hud.cold_left = (uint32_t)g_coldLeft; g_hud.tactics_left = (uint32_t)g_tacticsLeft;
    g_hud.conf = (uint32_t)g_conf; g_hud.conf_max = (uint32_t)s_confMax;
    g_hud.conviction = (uint32_t)g_conviction; g_hud.approach = (uint32_t)g_approach; g_hud.rifle = (uint32_t)g_rifleHeld;
    g_hud.barrier = b ? (float)b->pool : 0;
    g_hud.barrier_left = b ? (float)(g_barrierUntil - g_now) : 0;
    g_hud.stamina = g_inMission && g_alive ? StaminaNow() : -1;
    g_hud.hellbomb = (uint32_t)(s_hellbomb != 0);
    return &g_hud;
}
static atomic_int g_bindPress;
HF_MOD_EXPORT int macchiato_input(unsigned version, int skill)
{
    if (version != 1) return 0;
    if (skill >= 1 && skill <= 3) atomic_fetch_or(&g_bindPress, 1 << (skill - 1));
    return 1;
}
HF_MOD_EXPORT int macchiato_key(unsigned version, int skill, int* vk, int* mods)
{
    if (version != 1 || skill < 1 || skill > 3 || !vk || !mods) return 0;
    *vk = s_keys[skill - 1].vk;
    *mods = s_keys[skill - 1].mods;
    return 1;
}

/* ---- the frame -------------------------------------------------------------------------------------------------- */
static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();   /* the options screen's changes, in a mission or not */
    g_now += dt > 0 && dt < 1 ? dt : 0;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission || !kb_kit_on) return;
    MyItems();
    static int prev[4];
    static unsigned long long fired[4];
    CallFrame(dt);
    int focused = Focused(), presses = atomic_exchange(&g_bindPress, 0);
    int mods = focused ? ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? KM_SHIFT : 0) | ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? KM_CTRL : 0) |
                         ((GetAsyncKeyState(VK_MENU) & 0x8000) ? KM_ALT : 0) : 0;
    for (int i = 0; i < 4; i++)
    {
        if (!s_keys[i].vk) continue;   /* (her rifle's key, until it is bound) */
        int own = s_keys[i].vk == VK_SHIFT ? KM_SHIFT : s_keys[i].vk == VK_CONTROL ? KM_CTRL : s_keys[i].vk == VK_MENU ? KM_ALT : 0;
        int down = focused && (GetAsyncKeyState(s_keys[i].vk) & 0x8000) != 0 && (mods & ~own) == s_keys[i].mods;
        int press = (down && !prev[i]) || (presses >> i & 1);
        prev[i] = down;
        if (!press || GetTickCount64() - fired[i] <= 300 || !g_alive || !atomic_load(&g_avatar)) continue;
        fired[i] = GetTickCount64();
        if (i == 0) ColdPrecision();
        else if (i == 1) Tactics();
        else if (i == 2) MentalDefense();
        else CallPress();
    }
    /* test_keys: J shows her three effects ahead of the camera, with no enemy needed (not F4: the armour system's panel) */
    static int f4;
    int f4now = s_testKeys && focused && (GetAsyncKeyState('J') & 0x8000) != 0;
    if (f4now && !f4)
    {
        float cam[3], fwd[3], a[3], b[3], c[3];
        if (View(cam, fwd, NULL))
        {
            for (int k = 0; k < 3; k++) { a[k] = cam[k] + fwd[k] * 3 + (k == 2 ? -0.4f : 0); b[k] = cam[k] + fwd[k] * 16; c[k] = cam[k] + fwd[k] * 7; }
            a[0] += fwd[1] * 0.8f; a[1] -= fwd[0] * 0.8f;
            Tracer(a, b);
            Burst(c, 3.0f);
            int br = g_answerBlast ? KbBlast(g_answerBlast, b) : -99;
            Log("test (J): a tracer from 3 m to 16 m ahead, a burst at 7 m, a blast at 16 m (answer %d); effects ready %d", br, g_fxReady);
        }
        else Log("test (J): the camera is not known");
    }
    f4 = f4now;
    WeakFrame();
    if (g_alive) PassiveFrame();
    if (g_alive) AlertFrame();
    DoFrame();
    HoldFrame();
    KbAlly* barrier = Barrier();
    FxFrame(barrier && s_barrier > 0 ? (float)fmin(barrier->pool / s_barrier, 1) : 0, g_barrierUntil);
    HudFrame();
    Exhaustion();
    atomic_exchange(&g_ownStopped, 0);
    atomic_exchange(&g_kdStopped, 0);
}

/* ---- options ------------------------------------------------------------------------------------------------------- */
static const KbOption kOptions[] = {
    {"s1_cooldown", &s_s1Cd, NULL}, {"s1_shots", NULL, &s_s1Shots}, {"s1_mult", &s_s1Mult, NULL}, {"conviction_mult", &s_conviction, NULL},
    {"s2_cooldown", &s_s2Cd, NULL}, {"s2_mult", &s_s2Mult, NULL}, {"approach_cut", &s_approachCut, NULL}, {"conf_max", NULL, &s_confMax},
    {"s3_cooldown", &s_s3Cd, NULL}, {"barrier_amount", &s_barrier, NULL}, {"barrier_seconds", &s_barrierSeconds, NULL}, {"alert_range", &s_alertRange, NULL},
    {"insight_weakspot", &s_insightWeak, NULL}, {"frozen_seconds", &s_frozenSeconds, NULL}, {"frigid_seconds", &s_frigidSeconds, NULL}, {"shatter_mult", &s_shatterMult, NULL},
    {"hp_mult", &s_hpMult, NULL}, {"stamina_mult", &s_staminaMult, NULL}, {"hellbomb_on_exhaustion", NULL, &s_hellbomb},
};
static void OptionAfter(const char* name, int changed)
{
    (void)changed;
    if (!strcmp(name, "any_gun")) { int sel = 0; for (int i = 1; i <= 3; i++) if (g_weapon[i]) sel = i; if (s_anyGun || !sel) g_rifleHeld = s_anyGun; }   /* (else from her next draw) */
}
HF_MOD_EXPORT int macchiato_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int macchiato_option_set(const char* name, double value) { return OptionSet(name, value); }

#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
static const KbOpSkill kSkills[] = {
    {0, "COLD PRECISION SHOT", "Her next {s1_shots} rifle shots deal {s1_mult} times their damage and freeze what they hit. Each one gives Cold "
        "Conviction: {conviction_mult%} more damage, up to {conviction_max} stacks, lost when she uses another skill. Cooldown {s1_cooldown} s.", NULL},
    {1, "PROFESSIONAL TACTICS", "Her next rifle shot deals {s2_mult} times its damage and staggers. She gains 2 stacks of Standard Approach: "
        "each cuts the next explosion on her by {approach_cut%}. Gives {s2_conf} Confectance. Cooldown {s2_cooldown} s.", NULL},
    {2, "ABSOLUTE MENTAL DEFENSE", "A Frost Barrier that takes {barrier_amount} damage, for {barrier_seconds} s at most. While it holds, she shoots and freezes "
        "enemies within {alert_range} m that pick her as their target. Whoever breaks it is frozen solid. Cooldown {s3_cooldown} s.", NULL},
    {-1, "FROZEN, THEN FRIGID", "A Frozen enemy is slowed and takes {frozen_bonus%} more from her. More of her cold makes it Frigid for {frigid_seconds} s: it "
        "stands almost still and shrugs off everything but an explosion or her shot on a weak spot, which deals {shatter_mult} times. "
        "Her shots and Alert on a Frigid enemy start its {frigid_seconds} s over. Her rifle's shots on a Frozen or Frigid enemy pierce "
        "{frozen_ap} more armour.", NULL},
    {-1, "BATTLEFIELD INSIGHT", "Weak spots take {insight_weakspot%} more from her rifle. Above {steady_health%} health she cannot be knocked down, and "
        "Alert reaches {insight_range} m farther.", NULL},
    {-1, "CONFECTANCE", "At {conf_max}, her next Cold Precision hit freezes its target solid at once.", NULL},
    {-1, "T-DOLL BODY", "{hp_mult} times a Helldiver's health and {stamina_mult} times the sprint. If her stamina ever runs "
        "out, a Hellbomb goes off on her (the T-Doll Hellbomb switch in the settings).", NULL},
};
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    RosterJoin("macchiato", "Macchiato");
    KbActInit();   /* co-op: a joiner's rounds and statuses are asked of the host */
    KbMsgOn(MSG_COLD, "cold", sizeof(MsgCold), sizeof(MsgCold), ColdMessage);
    fx_tracer_heard = RifleSound;
    KbMsgOn(MSG_TRACER, "tracer", sizeof(MsgTracer), sizeof(MsgTracer), TracerMessage);
    KbMsgOn(MSG_BARRIER, "barrier", sizeof(MsgBarrier), sizeof(MsgBarrier), BarrierMessage);
    kb_ini = "macchiato.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    kb_key_names[3] = "key_rifle";
    ParseKey("none", &s_keys[3]);   /* no key until the player binds one (V, 0.1.22's, is the game's stim) */
    KB_SETTINGS(kSettings);
    KB_OPTIONS(kOptions);
    kb_option_after = OptionAfter;
    kb_damage_seen = DamageSeen;
    kb_damage_taken = DamageTaken;
    kb_damage_dealt = DamageDealt;
    kb_hit_after = HitAfter;
    kb_hit_before = HitBefore;
    kb_hellbomb_fired = HellbombFired;
    if (!api || api->version < 13 || api->size < offsetof(HfApi, code_matches) + sizeof api->code_matches) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    LoadSettings();
    kb_op_skills = kSkills;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Girls' Frontline 2. A sniper who freezes her target solid, then breaks it with one shot on its weak spot.";
    kb_op_portrait = kOpIcon;   /* (her icon until a portrait of her own) */
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "macchiato", "Macchiato", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, -1);
    api->log(mod, "Macchiato %s: keys %s / %s / %s (Cold Precision Shot, Professional Tactics, Absolute Mental Defense)", VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label);
    if (s_badKey) api->log(mod, "macchiato.ini: a key could not be read (bits %d: s1, s2, s3); its default stays", s_badKey);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    WaAdd(api, mod);
    HfDamage dmg = {sizeof dmg};
    dmg.base = HF_DAMAGE_R63_DILIGENCE;
    dmg.name = "yui/macchiato/alert_damage";
    g_answerDamage = api->add_damage(mod, &dmg);
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_R63_DILIGENCE;
    round.name = "yui/macchiato/alert_round";
    round.damage = g_answerDamage;
    HfDamage soft = {sizeof soft};
    soft.base = HF_DAMAGE_EAGLE_110MM_ROCKET_PODS_AND_1_OTHER_367;
    soft.name = "yui/macchiato/alert_blast_damage";
    g_answerBlastDamage = api->add_damage(mod, &soft);
    HfExplosion blast = {sizeof blast};
    blast.base = HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT;
    blast.name = "yui/macchiato/alert_blast";
    blast.damage = g_answerBlastDamage;
    blast.inner_radius = 0.5f;
    blast.outer_radius = 1.0f;
    blast.shockwave_radius = 1.0f;
    g_answerBlast = g_answerBlastDamage ? api->add_explosion(mod, &blast) : 0;
    g_answerRound = g_answerDamage ? api->add_projectile(mod, &round) : 0;
    if (!g_answerRound || api->on(mod, HF_EVENT_PROJECTILES_READY, AnswerDamage, NULL)) api->log(mod, "Alert: its round was refused: she does not shoot back");
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Macchiato stays off");
    return 0;
}
