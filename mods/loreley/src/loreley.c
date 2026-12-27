/* Loreley (yui.loreley): Loreley's kit from Girls' Frontline 2 (the rifle Doll, Burn support) as abilities on keys, for
 * your own Helldiver (solo or host), built on the kit base (kitbase/, docs/kit-base.md, docs/loreley-design.md).
 *
 *   Searing Brand (key_s1, default Z): her own rifle in her support slot (a copy of the APW-1 Anti-Materiel Rifle, no
 *     armory entry), Z again for her own support weapon back. Each of its hits deals s1_mult times and sets the enemy on
 *     fire. With Glowing Embers: embers_mult times more, and insight_seconds of insight_mult on her rifle's hits after.
 *   Red-Bound Declaration (key_s2, default X): incendiary rounds (the Breaker Incendiary's) from her: s2_aimed at each
 *     enemy she sees within s2_reach m, s2_rounds more in a random dome; each hit s2_mult times and sets it on fire. With Glowing Embers: embers_mult times more, and the ground under the enemies within
 *     s2_radius m burns (s2_ground explosion).
 *   Dolorous Grace (key_s3, default C): Ranger Mk.II where she aims (s3_range m at most): s3_damage to each enemy within
 *     s3_radius m and the ground there burning. The Ranger is a device: nothing hits it and it never moves on its own.
 *     It pulses every ranger_pulse s for ranger_seconds s: ranger_damage to each enemy within ranger_radius m, set on
 *     fire, and fire damage on them ranger_amp times. Helldivers in its reach take no fire damage. C while it is out
 *     moves it. Joint Immortality: she and the nearest Helldiver within 20 m each get one save from a killing hit.
 *   Searing Flame: her fire's damage and her skills' hits fill it; at flame_max, Glowing Embers for embers_seconds.
 *   Queen's Largesse (passive): rifle_bonus more damage with a sniper, marksman or anti-materiel rifle; Flawless Blaze
 *     cancels blaze_hits hits every blaze_window s on her and the Helldivers within blaze_range m; her cooldowns run
 *     ranger_haste faster while the Ranger is out.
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

#define VERSION "0.1.22"
#define BUILD "25480438"

#define KB_OWN_SLOTS 32   /* her fire blasts come in groups */
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_act.h"
#include "kitbase/kb_body.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_guard.h"
#include "kitbase/kb_allies.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_options.h"
#include "kitbase/kb_roster.h"
/* kb_wield.h and kb_world.h both define ResOf (the same read); kb_wield's is renamed while it is included */
#define ResOf ResOfWield
#include "kitbase/kb_wield.h"
#undef ResOf

KB_ROSTER_EXPORTS(loreley)
KB_OPTIONS_EXPORTS(loreley)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_s1Mult = 1, s_embersMult = 2, s_insightSeconds = 5, s_insightMult = 1.5f;
/* her rifle as a DSR-50: few rounds, heavy hits, a bolt worked after each shot */
static float s_rifleDamage = 2000, s_rifleDurable = 2000, s_rifleRpm = 40;   /* 40: the Constitution's 1.5 s bolt pull fits between shots */
static int s_rifleMagazine = 3, s_rifleBolt = 2693;   /* 2693: the R-2124 Constitution's bolt action (a rifle's bolt pull); 2660 the R-36 Eruptor's */
/* her rifle as Hina's gun: rifle_rounds rounds in all (its magazines), gone once spent or once it leaves her hands
 * (rifle_grace s on another weapon), then rifle_cooldown s before Z gives it again. The bolt's sound, through Windows
 * (as Orbital Thunderstorm's thunder) at rifle_bolt_volume times the game's Master x SFX volume: sounds/bolt_up.wav
 * rifle_bolt_delay s after each shot, sounds/bolt_back.wav rifle_bolt_delay2 s after it, timed to the bolt's motion. */
static int s_rifleRounds = 15;
static float s_rifleCd = 30, s_rifleGrace = 0.5f, s_boltDelay = 0.6f, s_boltDelay2 = 0.3f, s_boltVolume = 0.2f;
static float s_s2Cd = 15, s_s2Radius = 12, s_s2Mult = 2;
static int s_s2Rounds = 60, s_s2Aimed = 3;
static float s_s2Reach = 30;
static int s_s2Ground = 69;   /* HF_EXPLOSION_G13_INCENDIARY_IMPACT_DETONATION (a number: tools/inigen.py compiles the defaults alone) */
static float s_s3Cd = 60, s_s3Range = 25, s_s3Radius = 9, s_s3Damage = 900;
static float s_rangerSeconds = 40, s_rangerPulse = 3, s_rangerRadius = 12, s_rangerDamage = 150, s_rangerAmp = 1.3f, s_rangerFlame = 3;
/* Incineration: burning ground left by Red-Bound Declaration with Glowing Embers (around her) and by Dolorous Grace
 * (where the Ranger lands): incin_seconds of incin_damage a second to each enemy in it, set on fire */
static float s_incinSeconds = 10, s_incinDamage = 120, s_incinRadius = 4;
/* its debuffs on the enemies that stay in it: Overburn (overburn_damage at once and every second, to it and the enemies
 * within 3 m) and Conflagration (fire damage on it conflag_mult times), each for debuff_seconds */
static float s_debuffSeconds = 6, s_overburnDamage = 60, s_conflagMult = 1.2f;
static float s_flameMax = 35, s_flameBurn = 1, s_flameHit = 3, s_embersSeconds = 10;
static float s_rifleBonus = 0.1f, s_blazeHits = 3, s_blazeWindow = 10, s_blazeRange = 20, s_rangerHaste = 0.25f;
static float s_saveRange = 20, s_saveSeconds = 3, s_saveShare = 0.4f;
static float s_fireBuildup = 100;
static int s_fireStatus = 5, s_fireElement = -1;
static int s_optionsKey = 0x78;   /* options_key: the key that opens the options screen (120: F9; 0: none) */
static const KbSetting kSettings[] = {
    KB_F("s1_mult", s_s1Mult, 0, 20), KB_F("embers_mult", s_embersMult, 1, 10), KB_F("insight_seconds", s_insightSeconds, 0, 60),
    KB_F("insight_mult", s_insightMult, 1, 10), KB_I("rifle_rounds", s_rifleRounds, 1, 1000), KB_F("rifle_cooldown", s_rifleCd, 0, 600),
    KB_F("rifle_grace", s_rifleGrace, 0, 10), KB_F("rifle_bolt_delay", s_boltDelay, 0, 3), KB_F("rifle_bolt_delay2", s_boltDelay2, 0, 3), KB_F("rifle_bolt_volume", s_boltVolume, 0, 4),
    KB_F("rifle_damage", s_rifleDamage, 1, 100000), KB_F("rifle_durable", s_rifleDurable, 1, 100000), KB_F("rifle_rpm", s_rifleRpm, 5, 1000),
    KB_I("rifle_magazine", s_rifleMagazine, 1, 100), KB_I("rifle_bolt", s_rifleBolt, 0, 100000),

    KB_F("s2_cooldown", s_s2Cd, 0, 600), KB_F("s2_radius", s_s2Radius, 2, 40), KB_F("s2_mult", s_s2Mult, 0, 50), KB_I("s2_rounds", s_s2Rounds, 0, 400), KB_F("s2_reach", s_s2Reach, 0, 80), KB_I("s2_aimed", s_s2Aimed, 0, 20), KB_I("s2_ground", s_s2Ground, 0, 100000),
    KB_F("s3_cooldown", s_s3Cd, 0, 600), KB_F("s3_range", s_s3Range, 5, 100), KB_F("s3_radius", s_s3Radius, 1, 30), KB_F("s3_damage", s_s3Damage, 0, 100000),
    KB_F("ranger_seconds", s_rangerSeconds, 5, 600), KB_F("ranger_pulse", s_rangerPulse, 0.5f, 30), KB_F("ranger_radius", s_rangerRadius, 2, 40),
    KB_F("ranger_damage", s_rangerDamage, 0, 100000), KB_F("ranger_amp", s_rangerAmp, 1, 10), KB_F("ranger_flame", s_rangerFlame, 0, 100),
    KB_F("incin_seconds", s_incinSeconds, 0, 120), KB_F("incin_damage", s_incinDamage, 0, 100000), KB_F("incin_radius", s_incinRadius, 1, 30),
    KB_F("debuff_seconds", s_debuffSeconds, 0, 60), KB_F("overburn_damage", s_overburnDamage, 0, 100000), KB_F("conflag_mult", s_conflagMult, 1, 10),
    KB_F("flame_max", s_flameMax, 1, 1000), KB_F("flame_burn", s_flameBurn, 0, 100), KB_F("flame_hit", s_flameHit, 0, 100), KB_F("embers_seconds", s_embersSeconds, 0, 120),
    KB_F("rifle_bonus", s_rifleBonus, 0, 5), KB_F("blaze_hits", s_blazeHits, 0, 50), KB_F("blaze_window", s_blazeWindow, 1, 120), KB_F("blaze_range", s_blazeRange, 0, 100),
    KB_F("ranger_haste", s_rangerHaste, 0, 3), KB_F("save_range", s_saveRange, 0, 100), KB_F("save_seconds", s_saveSeconds, 0, 30), KB_F("save_share", s_saveShare, 0, 1),
    KB_F("fire_buildup", s_fireBuildup, 0, 1000), KB_I("fire_status", s_fireStatus, 1, 255), KB_I("fire_element", s_fireElement, -1, 255),
    KB_I("options_key", s_optionsKey, 0, 255),
    KB_F("hp_mult", s_hpMult, 0.1, 10), KB_F("stamina_mult", s_staminaMult, 0.1, 20), KB_I("hellbomb_on_exhaustion", s_hellbomb, 0, 1),
    KB_I("hellbomb_explosion", s_hellbombRow, 0, 100000), KB_F("hellbomb_hold", s_hellbombHold, 0, 10),
};

/* The default loreley.ini: tools/inigen.py writes the file from this text (the mod never writes it) */
static __attribute__((unused)) void DefaultIni(FILE* f)
{
fprintf(f, "; Loreley %s. Keys: a letter, digit, F1-F24, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q), or Shift, Ctrl or Alt alone. The game still sees the keys too, so pick ones it leaves alone.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; Searing Brand: Z puts her rifle in her hands (Z again: her own support weapon back). Its hits deal s1_mult times\n"
               "; and set the enemy on fire. With Glowing Embers: embers_mult times more, then insight_seconds s of insight_mult\n"
               "; on her rifle's hits. Her rifle holds rifle_rounds rounds in all; spent, or rifle_grace s on another weapon, it\n"
               "; is gone, and Z gives it again after rifle_cooldown s. The bolt's sound: sounds/bolt_up.wav rifle_bolt_delay s\n"
               "; after each shot, sounds/bolt_back.wav rifle_bolt_delay2 s after the shot, at rifle_bolt_volume times the game's volume.\n"
               "; Her rifle, a DSR-50: rifle_damage per hit (rifle_durable on durable parts), rifle_magazine rounds, rifle_rpm\n"
               "; shots a minute, and the ability rifle_bolt after each shot (2693: the R-2124 Constitution's bolt pull; 2660 the R-36 Eruptor's; 0 none).\n"
               "; These take effect when the game starts.\n"
               "s1_mult = %g\nembers_mult = %g\ninsight_seconds = %g\ninsight_mult = %g\nrifle_rounds = %d\nrifle_cooldown = %g\n"
               "rifle_grace = %g\nrifle_bolt_delay = %g\nrifle_bolt_delay2 = %g\nrifle_bolt_volume = %g\n"
               "rifle_damage = %g\nrifle_durable = %g\nrifle_magazine = %d\nrifle_rpm = %g\nrifle_bolt = %d\n"

               "; Red-Bound Declaration: incendiary rounds (the Breaker Incendiary's) from her: s2_aimed at each enemy she can see\n"
               "; within s2_reach m, and s2_rounds in random directions in a dome. Each hit deals s2_mult times and sets the enemy\n"
               "; on fire. With Glowing Embers: embers_mult times more, and the ground under the enemies within s2_radius m burns\n"
               "; (s2_ground: an explosion row, 69 the G-13's; 0 none).\n"
               "s2_cooldown = %g\ns2_radius = %g\ns2_mult = %g\ns2_rounds = %d\ns2_reach = %g\ns2_aimed = %d\ns2_ground = %d\n"
               "; Dolorous Grace: Ranger Mk.II where she aims (s3_range m at most), s3_damage to each enemy within s3_radius m and\n"
               "; the ground there burning. For ranger_seconds s it pulses every ranger_pulse s: ranger_damage to each enemy within\n"
               "; ranger_radius m, set on fire, fire damage on them ranger_amp times, ranger_flame Searing Flame a pulse that\n"
               "; reaches one. Helldivers in its reach take no fire damage. C while it is out moves it.\n"
               "s3_cooldown = %g\ns3_range = %g\ns3_radius = %g\ns3_damage = %g\n"
               "ranger_seconds = %g\nranger_pulse = %g\nranger_radius = %g\nranger_damage = %g\nranger_amp = %g\nranger_flame = %g\n"
               "; Incineration: burning ground left by Red-Bound Declaration with Glowing Embers (incin_radius m at each enemy its\n"
               "; rounds hit) and by Dolorous Grace (where the Ranger lands, s3_radius m): incin_seconds s of incin_damage a second\n"
               "; to each enemy in it, set on fire, and debuff_seconds s of Overburn (overburn_damage at once and every second, to\n"
               "; it and the enemies within 3 m) and Conflagration (fire damage on it conflag_mult times). Helldivers in it take no\n"
               "; fire damage. s2_ground: its look (an explosion row; 0 none).\n"
               "incin_seconds = %g\nincin_damage = %g\nincin_radius = %g\ndebuff_seconds = %g\noverburn_damage = %g\nconflag_mult = %g\n"
               "; Searing Flame: flame_burn a second for each enemy her fire burns, flame_hit for each of her skills' hits. At\n"
               "; flame_max: Glowing Embers for embers_seconds s.\n"
               "flame_max = %g\nflame_burn = %g\nflame_hit = %g\nembers_seconds = %g\n"
               "; Queen's Largesse: rifle_bonus more damage with a sniper, marksman or anti-materiel rifle (0.1: +10%%). Flawless\n"
               "; Blaze: blaze_hits hits cancelled every blaze_window s, on her and the Helldivers within blaze_range m. While the\n"
               "; Ranger is out her cooldowns run ranger_haste faster.\n"
               "rifle_bonus = %g\nblaze_hits = %g\nblaze_window = %g\nblaze_range = %g\nranger_haste = %g\n"
               "; Joint Immortality (on Dolorous Grace): she and the nearest Helldiver within save_range m each get one save: a\n"
               "; killing hit is cancelled, then save_seconds s of damage at save_share (0.4: 60%% less).\n"
               "save_range = %g\nsave_seconds = %g\nsave_share = %g\n"
               "; Fire: the status fire_status (5: fire), fire_buildup of build-up a time. fire_element: the damage element of\n"
               "; fire (-1: learned from the first fire she lights; the log names it).\n"
               "fire_buildup = %g\nfire_status = %d\nfire_element = %d\n"
               "; The options screen's key (120: F9; 0: none).\noptions_key = %d\n"
               "; The T-Doll's body: hp_mult times a Helldiver's health, stamina_mult times her sprint before the bar empties.\n"
               "hp_mult = 1.5\nstamina_mult = 2\n"
               "; If her stamina ever runs out, hellbomb_on_exhaustion (1) sets off hellbomb_explosion (125: the B-100 Portable\n"
               "; Hellbomb's) on her, once the bar has stayed empty hellbomb_hold s (it flickers to 0 at times).\n"
               "hellbomb_on_exhaustion = 1\nhellbomb_explosion = 125\nhellbomb_hold = 0.5\n",
        VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label,
        (double)s_s1Mult, (double)s_embersMult, (double)s_insightSeconds, (double)s_insightMult, s_rifleRounds, (double)s_rifleCd,
        (double)s_rifleGrace, (double)s_boltDelay, (double)s_boltDelay2, (double)s_boltVolume,
        (double)s_rifleDamage, (double)s_rifleDurable, s_rifleMagazine, (double)s_rifleRpm, s_rifleBolt,
        (double)s_s2Cd, (double)s_s2Radius, (double)s_s2Mult, s_s2Rounds, (double)s_s2Reach, s_s2Aimed, s_s2Ground,
        (double)s_s3Cd, (double)s_s3Range, (double)s_s3Radius, (double)s_s3Damage,
        (double)s_rangerSeconds, (double)s_rangerPulse, (double)s_rangerRadius, (double)s_rangerDamage, (double)s_rangerAmp, (double)s_rangerFlame,
        (double)s_incinSeconds, (double)s_incinDamage, (double)s_incinRadius, (double)s_debuffSeconds, (double)s_overburnDamage, (double)s_conflagMult,
        (double)s_flameMax, (double)s_flameBurn, (double)s_flameHit, (double)s_embersSeconds,
        (double)s_rifleBonus, (double)s_blazeHits, (double)s_blazeWindow, (double)s_blazeRange, (double)s_rangerHaste,
        (double)s_saveRange, (double)s_saveSeconds, (double)s_saveShare,
        (double)s_fireBuildup, s_fireStatus, s_fireElement, s_optionsKey);
}

/* ---- state ---------------------------------------------------------------------------------------------------- */
static double g_s2Left, g_s3Left;
static double g_embersUntil, g_insightUntil;
static double g_flame;
static unsigned g_casts[3], g_brands, g_ignites, g_ticks, g_tickHits, g_pulses, g_embers, g_blazed, g_saved, g_fireFree, g_amped, g_spared;
static uint64_t g_heldRes;
static uint64_t g_rifleEntity;
static HfWeaponData* g_rifleWd;
static HfWeaponMagazine* g_rifleMag;   /* her rifle's WeaponMagazine record: its spares come from it */
static uint32_t g_tickType;                 /* her damage round (a Liberator round copy) */
static uint32_t g_domeType;                 /* Red-Bound Declaration's round (a Breaker Incendiary pellet copy) */
static uint64_t g_domePkg;
static double g_domeAt;                     /* her last dome: its hits are hers for 2 s */
static unsigned g_domeHits;
static uint32_t g_lookBlast, g_lookPulse;   /* no-damage looks: her blast, the Ranger's pulse */
static int g_fireElem = -1;
static int Embers(void) { return g_embersUntil > g_now; }

/* a blast of hers, for the kit base's hit hooks (another thread): its hits on her are zeroed (kb_hits.h OwnBlast) */
static void KbOwn(const float at[3])
{
    unsigned k = g_ownNext++ % KB_OWN_SLOTS;
    memcpy(g_ownPos[k], at, 12);
    atomic_store(&g_ownEmp[k], 0);
    atomic_store(&g_ownMs[k], GetTickCount64());
}
typedef struct Blast_ { float p[3]; double at; } Blast_;
#define OWNB 64
static Blast_ g_own[OWNB];
static unsigned g_ownN;
static struct { uint32_t type; float p[3]; double until; } g_retry[32];
static int g_retryN;
static void Noted(const float at[3])
{
    Blast_* o = &g_own[g_ownN++ % OWNB];
    memcpy(o->p, at, 12);
    o->at = g_now;
    KbOwn(at);
}
static void BlastAt(uint32_t type, const float at[3])
{
    if (!type) return;
    int r = KbBlast(type, at);
    if (r == HF_ACT_WAITING) { if (g_retryN < 32) { g_retry[g_retryN].type = type; memcpy(g_retry[g_retryN].p, at, 12); g_retry[g_retryN++].until = g_now + 2; } return; }
    if (r == HF_ACT_DONE || r == HF_ACT_REQUESTED || r == HF_ACT_QUEUED) Noted(at);
}
static void RetryFrame(void)
{
    for (int i = 0; i < g_retryN; i++)
    {
        int r = KbBlast(g_retry[i].type, g_retry[i].p);
        if (r != HF_ACT_WAITING || g_now > g_retry[i].until)
        {
            if (r == HF_ACT_DONE || r == HF_ACT_REQUESTED || r == HF_ACT_QUEUED) Noted(g_retry[i].p);
            g_retry[i--] = g_retry[--g_retryN];
        }
    }
}
static int NearOwnBlast(const float at[3])
{
    for (int i = 0; i < OWNB; i++) if (g_own[i].at > 0 && g_now - g_own[i].at <= 1.5 && Dist2(at, g_own[i].p) <= 12.0f * 12.0f) return 1;
    return 0;
}

/* ---- fire: what she lit, what burns, the Ranger's reach on it --------------------------------------------------- */
#define HEAT 256
typedef struct Heat { uint32_t e; double litAt, flameAt, rangerUntil, overburnUntil, overburnNext, conflagUntil; } Heat;
static Heat g_heat[HEAT];
static Heat* HeatOf(uint32_t e, int add)
{
    Heat* spare = NULL;
    for (int i = 0; i < HEAT; i++)
    {
        if (g_heat[i].e == e) return &g_heat[i];
        if (!spare || g_heat[i].litAt < spare->litAt) spare = &g_heat[i];
    }
    if (!add || !e) return NULL;
    memset(spare, 0, sizeof *spare);
    spare->e = e;
    return spare;
}
static void Flame(double points, const char* why)
{
    if (points <= 0 || Embers()) return;
    g_flame += points;
    if (g_flame < s_flameMax) return;
    g_flame = 0;
    g_embersUntil = g_now + s_embersSeconds;
    g_embers++;
    Log("Glowing Embers: on for %.0f s (%s)", (double)s_embersSeconds, why);
}
static void Ignite(uint32_t e)
{
    if (!e || s_fireBuildup <= 0 || !hf->apply_status) return;
    Heat* h = HeatOf(e, 1);
    if (h) h->litAt = g_now;
    Act("her fire", KbStatus(e, (uint32_t)s_fireStatus, s_fireBuildup > 1000 ? 1000 : s_fireBuildup));
    g_ignites++;
}
static int IsFire(const HfDamageEvent* d)
{
    if (g_fireElem < 0 || (int)d->element != g_fireElem) return 0;
    return d->kind == 2 || g_fireElem != 0;
}
static int FoeIndex(uint32_t e) { for (int k = 0; k < FOES; k++) if (e && g_foe[k] == e) return k; return -1; }

/* ---- her damage: a round of hers spawned over an enemy, its hit set to the amount (HellForge has no call that deals
 * damage: Mostima's and Ascalon's way) -------------------------------------------------------------------------------- */
#define TICKS 64
static struct { uint32_t e; int left; double until; int32_t amount; } g_tick[TICKS];
static void Hurt(uint32_t e, double amount)
{
    uint8_t d[24];
    float p[3];
    if (!g_tickType || amount < 1 || !Descriptor(e, d) || !UnitNode(Word(d + 12), 0, p)) return;
    float q[3] = {p[0], p[1], p[2] + 1}, off[3];
    if (BodyOffset(Word(d + 12), p, off)) { q[0] = p[0] + off[0]; q[1] = p[1] + off[1]; q[2] = p[2] + off[2]; }
    float from[3] = {q[0], q[1], q[2] + 1.5f}, dir[3] = {0, 0, -1};
    int slot = -1;
    for (int j = 0; j < TICKS; j++) if (g_tick[j].e == e) { slot = j; break; }
    for (int j = 0; j < TICKS && slot < 0; j++) if (!g_tick[j].e || g_tick[j].until < g_now) slot = j;
    if (slot < 0) return;
    if (g_tick[slot].e != e) { g_tick[slot].e = e; g_tick[slot].left = 0; }
    int r = KbShot(g_tickType, from, dir);
    if (r != HF_ACT_DONE && r != HF_ACT_REQUESTED && r != HF_ACT_QUEUED) return;
    g_tick[slot].left++;
    g_tick[slot].until = g_now + 2;
    g_tick[slot].amount = (int32_t)fmin(amount, 2e9);
    g_ticks++;
}

/* the living enemies within r m of a point, nearest first not needed: up to max */
static int FoesNear(const float at[3], float r, uint32_t* out, int max)
{
    int n = 0;
    for (int k = 0; k < FOES && n < max; k++)
    {
        uint32_t e = g_foe[k];
        uint8_t d[24];
        float p[3];
        if (!e || !Descriptor(e, d) || Quad(d) != g_foeRes[k] || !UnitNode(Word(d + 12), 0, p) || Dist2(p, at) > r * r || !Alive(e)) continue;
        out[n++] = e;
    }
    return n;
}
static int Pos(uint32_t e, float p[3]) { uint8_t d[24]; return e && Descriptor(e, d) && UnitNode(Word(d + 12), 0, p); }

/* ---- the Helldivers near her (game thread), read by the damage event ------------------------------------------- */
#define NEARBY 8
typedef struct Near { uint32_t e; float p[3]; int save; double guardUntil; } Near;
static Near g_near[NEARBY];
static int g_nnear;
static double g_blazeLeft, g_blazeRefill;
static Near* NearOf(uint32_t e) { for (int i = 0; i < g_nnear; i++) if (g_near[i].e == e) return &g_near[i]; return NULL; }
static void NearFrame(void)
{
    Near keep[NEARBY];
    int n = 0;
    uint32_t me = atomic_load(&g_avatar);
    float mp[3];
    if (!Pos(me, mp)) { g_nnear = 0; return; }
    /* her first, then her allies that are Helldivers (their saves and guards carried over) */
    for (int i = -1; i < KB_ALLIES && n < NEARBY; i++)
    {
        uint32_t e = i < 0 ? me : g_ally[i].e;
        uint8_t d[24];
        float p[3];
        if (!e || (i >= 0 && (g_ally[i].res != AVATAR || e == me)) || !Descriptor(e, d) || Quad(d) != AVATAR || !UnitNode(Word(d + 12), 0, p)) continue;
        Near* was = NearOf(e);
        Near* k = &keep[n++];
        memset(k, 0, sizeof *k);
        if (was) *k = *was;
        k->e = e;
        memcpy(k->p, p, 12);
    }
    memcpy(g_near, keep, sizeof(Near) * (size_t)n);
    g_nnear = n;
    /* Flawless Blaze's hits come back as a whole every blaze_window s */
    if (g_now >= g_blazeRefill) { g_blazeLeft = s_blazeHits; g_blazeRefill = g_now + s_blazeWindow; }
}

/* ---- the bolt's sound: sounds/bolt.wav through Windows (waveOut), as Orbital Thunderstorm's thunder ----------------
 * A HellForge ability's own sound (start_event, the APW-1's bank events) played nothing on her rifle, so the sound is a
 * WAV of the mod's own at the game's Master x SFX volume (its user_settings.config, re-read now and then). */
typedef struct Wav { uint8_t* pcm; uint32_t bytes; WAVEFORMATEX fmt; } Wav;
static Wav g_bolt[2];   /* the bolt lifted; drawn back */
#define VOICES 4
typedef struct Voice { HWAVEOUT out; WAVEHDR hdr; int16_t* buf; double started; } Voice;
static Voice g_voice[VOICES];
static struct
{
    MMRESULT (WINAPI* open)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD);
    MMRESULT (WINAPI* prepare)(HWAVEOUT, LPWAVEHDR, UINT);
    MMRESULT (WINAPI* unprepare)(HWAVEOUT, LPWAVEHDR, UINT);
    MMRESULT (WINAPI* write)(HWAVEOUT, LPWAVEHDR, UINT);
    MMRESULT (WINAPI* reset)(HWAVEOUT);
} wo;
static char g_userSettings[MAX_PATH];
static unsigned g_bolts;
static uint32_t Le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int LoadWav(Wav* w, const char* file)
{
    char path[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s\\sounds\\%s", hf->mod_folder(self), file);
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t* b = size > 44 && size < (8 << 20) ? malloc((size_t)size) : NULL;
    int ok = 0;
    if (b && fread(b, 1, (size_t)size, f) == (size_t)size && !memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WAVE", 4))
    {
        uint32_t at = 12, pcm16 = 0;
        while (at + 8 <= (uint32_t)size)
        {
            uint32_t len = Le32(b + at + 4);
            if (!memcmp(b + at, "fmt ", 4) && len >= 16)
            {
                pcm16 = b[at + 8] == 1 && b[at + 22] == 16;
                w->fmt.wFormatTag = WAVE_FORMAT_PCM;
                w->fmt.nChannels = (WORD)(b[at + 10] | b[at + 11] << 8);
                w->fmt.nSamplesPerSec = Le32(b + at + 12);
                w->fmt.wBitsPerSample = 16;
                w->fmt.nBlockAlign = (WORD)(w->fmt.nChannels * 2);
                w->fmt.nAvgBytesPerSec = w->fmt.nSamplesPerSec * w->fmt.nBlockAlign;
            }
            if (!memcmp(b + at, "data", 4) && pcm16)
            {
                uint32_t n = len <= (uint32_t)size - (at + 8) ? len : (uint32_t)size - (at + 8);
                w->pcm = malloc(n);
                if (w->pcm) { memcpy(w->pcm, b + at + 8, n); w->bytes = n & ~3u; ok = 1; }
                break;
            }
            at += 8 + len + (len & 1);
        }
    }
    free(b);
    fclose(f);
    return ok;
}
/* the newest user_settings.config of HellForge's profiles (<installation>\userdata\profiles\<profile>\) */
static void FindUserSettings(void)
{
    char pattern[MAX_PATH], best[MAX_PATH] = "";
    FILETIME newest = {0, 0};
    WIN32_FIND_DATAA fd;
    snprintf(pattern, sizeof pattern, "%s\\..\\..\\userdata\\profiles\\*", hf->mod_folder(self));
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        char path[MAX_PATH];
        WIN32_FILE_ATTRIBUTE_DATA a;
        snprintf(path, sizeof path, "%s\\..\\..\\userdata\\profiles\\%s\\user_settings.config", hf->mod_folder(self), fd.cFileName);
        if (GetFileAttributesExA(path, GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &newest) > 0) { newest = a.ftLastWriteTime; memcpy(best, path, sizeof best); }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    memcpy(g_userSettings, best, sizeof best);
}
static float GameVolume(void)
{
    static char text[16384];
    float master = 1, sfx = 1;
    FILE* f = g_userSettings[0] ? fopen(g_userSettings, "rb") : NULL;
    if (!f) return 1;
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    for (char* line = text; line && *line; line = strchr(line, '\n'), line = line ? line + 1 : NULL)
    {
        float v;
        if (sscanf(line, "audio_volume = %f", &v) == 1) master = v;
        else if (sscanf(line, "sfx_volume = %f", &v) == 1) sfx = v;
    }
    if (master > 1.5f) master /= 100;
    if (sfx > 1.5f) sfx /= 100;
    float v = master * sfx;
    return v < 0 ? 0 : v > 1 ? 1 : v;
}
static int Busy(const Voice* v) { return v->out && (v->hdr.dwFlags & WHDR_PREPARED) && !(v->hdr.dwFlags & WHDR_DONE); }
static void VoiceStop(Voice* v)
{
    if (!v->out || !(v->hdr.dwFlags & WHDR_PREPARED)) return;
    if (!(v->hdr.dwFlags & WHDR_DONE)) wo.reset(v->out);
    wo.unprepare(v->out, &v->hdr, sizeof v->hdr);
}
/* finished buffers given back (polled each frame: waveOut must not be called from its own callback) */
static void Voices(void)
{
    for (int i = 0; i < VOICES; i++)
        if (g_voice[i].out && (g_voice[i].hdr.dwFlags & WHDR_DONE)) VoiceStop(&g_voice[i]);
}
static void BoltSound(int k)
{
    const Wav* w = &g_bolt[k];
    static float volume = -1;
    static double volumeAt = -100;
    if (!w->pcm || s_boltVolume <= 0 || !wo.open) return;
    if (g_now - volumeAt > 10 || g_now < volumeAt) { volume = GameVolume(); volumeAt = g_now; }
    float gain = s_boltVolume * volume;
    if (gain <= 0.001f) return;
    Voice* v = NULL;
    for (int i = 0; i < VOICES && !v; i++) if (v = &g_voice[i], !v->out || Busy(v)) v = NULL;
    if (!v)
    {
        v = &g_voice[0];
        for (int i = 1; i < VOICES; i++) if (g_voice[i].out && g_voice[i].started < v->started) v = &g_voice[i];
    }
    if (!v->out || !v->buf) return;
    VoiceStop(v);
    const int16_t* src = (const int16_t*)w->pcm;
    for (uint32_t i = 0, n = w->bytes / 2; i < n; i++)
    {
        float x = src[i] * gain;
        v->buf[i] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
    }
    memset(&v->hdr, 0, sizeof v->hdr);
    v->hdr.lpData = (LPSTR)v->buf;
    v->hdr.dwBufferLength = w->bytes;
    v->started = g_now;
    if (wo.prepare(v->out, &v->hdr, sizeof v->hdr) != MMSYSERR_NOERROR) return;
    if (wo.write(v->out, &v->hdr, sizeof v->hdr) != MMSYSERR_NOERROR) wo.unprepare(v->out, &v->hdr, sizeof v->hdr);
    else g_bolts++;
}
static void BoltSoundInit(void)
{
    HMODULE winmm = LoadLibraryA("winmm.dll");
    if (winmm)
    {
        wo.prepare = (void*)GetProcAddress(winmm, "waveOutPrepareHeader");
        wo.unprepare = (void*)GetProcAddress(winmm, "waveOutUnprepareHeader");
        wo.write = (void*)GetProcAddress(winmm, "waveOutWrite");
        wo.reset = (void*)GetProcAddress(winmm, "waveOutReset");
        wo.open = (void*)GetProcAddress(winmm, "waveOutOpen");
        if (!wo.prepare || !wo.unprepare || !wo.write || !wo.reset) wo.open = NULL;
    }
    if (!wo.open) { Log("bolt sound: winmm's waveOut not found: no bolt sound"); return; }
    int up = LoadWav(&g_bolt[0], "bolt_up.wav"), back = LoadWav(&g_bolt[1], "bolt_back.wav");
    if (!up && !back) { Log("bolt sound: no sounds\\bolt_up.wav or bolt_back.wav (16-bit PCM): no bolt sound"); return; }
    if (up && back && memcmp(&g_bolt[0].fmt, &g_bolt[1].fmt, sizeof g_bolt[0].fmt)) { Log("bolt sound: bolt_up.wav and bolt_back.wav differ in format: bolt_back.wav left out"); free(g_bolt[1].pcm); memset(&g_bolt[1], 0, sizeof g_bolt[1]); back = 0; }
    const Wav* fmt = up ? &g_bolt[0] : &g_bolt[1];
    uint32_t most = g_bolt[0].bytes > g_bolt[1].bytes ? g_bolt[0].bytes : g_bolt[1].bytes;
    FindUserSettings();
    /* every voice's device opened now: opening one at a shot would hold the game up and the sound late */
    int opened = 0;
    for (int i = 0; i < VOICES; i++)
    {
        Voice* v = &g_voice[i];
        v->buf = malloc(most);
        if (v->buf && wo.open(&v->out, WAVE_MAPPER, &fmt->fmt, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) opened++;
        else v->out = NULL;
    }
    Log("bolt sound: %s, %s; %d of %d voices open; the game's volume (Master x SFX) reads %.2f", up ? "bolt_up.wav" : "no bolt_up.wav",
        back ? "bolt_back.wav" : "no bolt_back.wav", opened, VOICES, (double)GameVolume());
}

/* ---- Z: Searing Brand, her rifle in her support slot -------------------------------------------------------------
 * The swap is kitbase wield's (Mostima's wand, Hina's gun): the rifle spawned at her feet with its package loaded, the
 * inventory's take into the slot (it drops what the slot held, removed after) and her switch request. Back: a new
 * support weapon of her own kind the same way, or, without one, the rifle dropped and removed. */
enum { W_IDLE, W_PACKAGE, W_PUTAWAY, W_SPAWNED, W_HELD, W_BACKPACKAGE, W_BACKSPAWNED };
static int g_pool, g_lastMag = -1;      /* her rounds left in all; the magazine at the last frame */
static double g_emptySince, g_awaySince, g_boltAt, g_boltAt2, g_s1Left;
static atomic_int g_shotsIn;   /* her rifle's shots, from the shots-fired stat (another thread) */
static int g_shotsSeen;
static double g_shotAt, g_dropAt;
static int g_w;
static uint32_t g_rifle, g_wOld, g_wNew, g_wSel;
static uint64_t g_wOldRes, g_wPkg, g_riflePkg;
static double g_wAt, g_wSwapAt, g_wMadeAt;
static unsigned g_frame, g_wMadeFrame;
static struct { uint32_t e; uint64_t res; double at; } g_wGone[4];
/* her spare magazines as the game counts them (-1: unread) */
static int Spares(uint32_t w)
{
    HfFn_OwnSpareAmmo own = hf_fn_OwnSpareAmmo(self);
    void* wm = hf_global_WeaponManager(self);
    return own && wm && w ? (int)own(wm, w) : -1;
}
/* An ammo box or resupply adds the magazines it gave to her count of rounds. The magazine reading is not used for that:
 * on her rifle it read 0 with rounds still in it. */
static HfFn_MagazineRefill s_magRefill;
static void MagRefillDetour(uint64_t unused, uint32_t weapon, float scale)
{
    int before = weapon && weapon == g_rifle ? Spares(weapon) : -1;
    s_magRefill(unused, weapon, scale);
    int after = before >= 0 ? Spares(weapon) : -1;
    if (after > before && before >= 0)
    {
        g_pool += (after - before) * s_rifleMagazine;
        Log("her rifle: refilled, spares %d -> %d, %d rounds counted", before, after, g_pool);
    }
}
static void RemoveNow(uint32_t e, uint64_t res)
{
    HfFn_RemoveEntity remove = hf_fn_RemoveEntity(self);
    void* em = hf_global_EntityManager(self);
    if (e && ResOf(e) == res && remove && em) remove(em, e);
}
static void RemoveLater(uint32_t e, uint64_t res)
{
    for (int i = 0; i < 4; i++)
        if (!g_wGone[i].e) { g_wGone[i].e = e; g_wGone[i].res = res; g_wGone[i].at = g_now + 0.5; return; }
    RemoveNow(e, res);
}
static void GoneFrame(void)
{
    for (int i = 0; i < 4; i++)
        if (g_wGone[i].e && g_now >= g_wGone[i].at) { RemoveNow(g_wGone[i].e, g_wGone[i].res); g_wGone[i].e = 0; }
}
static void RifleAbort(const char* why)
{
    if (g_w == W_IDLE) return;
    Log("her rifle: stopped (%s)", why);
    if (g_inMission && g_rifle) RemoveNow(g_rifle, g_rifleEntity);
    g_rifle = g_wNew = 0;
    g_w = W_IDLE;
}
static void RifleOut(void)
{
    uint32_t me = atomic_load(&g_avatar), slots[8] = {0};
    uintptr_t rec;
    if (g_s1Left > 0) { Log("Searing Brand: %.1f s of cooldown left", g_s1Left); return; }
    if (!g_rifleEntity || !WieldReady()) { Log("her rifle: the swap is off (no rifle, or the game's code is not the reviewed one)"); return; }
    if (!(rec = InventoryRecord(me)) || !ReadAt(rec, slots, sizeof slots)) { Log("her rifle: her inventory was not found"); return; }
    g_wSel = slots[7] >= 1 && slots[7] <= 3 ? slots[7] : 1;
    g_wOld = slots[2];
    g_wOldRes = ResOf(g_wOld);
    if (!g_riflePkg && !LoadoutPackage(HF_ENTITY_APW1_ANTIMATERIEL_RIFLE, &g_riflePkg)) g_riflePkg = ~0ull;
    g_wPkg = g_riflePkg == ~0ull ? 0 : g_riflePkg;
    g_w = W_PACKAGE;
    g_wAt = g_now + 8;
    g_casts[0]++;
    Log("her rifle: out (her selection %u, her support weapon %u, %016llx)", g_wSel, g_wOld, (unsigned long long)g_wOldRes);
}
static void RifleBack(void)
{
    g_s1Left = s_rifleCd;
    g_wPkg = 0;
    if (g_wOldRes && !LoadoutPackage(g_wOldRes, &g_wPkg)) g_wPkg = 0;
    g_w = W_BACKPACKAGE;
    g_wAt = g_now + 8;
    Log("her rifle: back (her support weapon %016llx)", (unsigned long long)g_wOldRes);
}
static void ZPress(void)
{
    if (g_now < g_wSwapAt + 1.5) return;   /* a swap a moment ago: let it settle */
    if (g_w == W_IDLE) RifleOut();
    else if (g_w == W_HELD) RifleBack();
}
static void RifleFrame(void)
{
    uint32_t me = atomic_load(&g_avatar);
    GoneFrame();
    if (g_w == W_IDLE) return;
    uintptr_t rec = InventoryRecord(me);
    if (!g_alive || !rec) { RifleAbort("she is down or gone"); return; }
    switch (g_w)
    {
    case W_PACKAGE:
    case W_BACKPACKAGE:
    {
        int st = g_wPkg ? hf->load_package(self, g_wPkg) : HF_PACKAGE_RESIDENT;
        if (st == HF_PACKAGE_LOADING) { if (g_now > g_wAt) RifleAbort("a package did not load"); break; }
        if (g_w == W_PACKAGE)
        {
            if (!(g_rifle = SpawnNear(g_rifleEntity, "her rifle"))) { RifleAbort("no rifle came"); break; }
            g_w = W_SPAWNED;
        }
        else if (g_wOldRes)
        {
            if (!(g_wNew = SpawnNear(g_wOldRes, "a support weapon of her own kind"))) { g_wOldRes = 0; break; }
            g_w = W_BACKSPAWNED;
        }
        else
        {
            WieldDrop(me, g_rifle, 0x8);
            RemoveLater(g_rifle, g_rifleEntity);
            g_rifle = 0;
            WieldAsk(g_wSel == 3 ? 1 : g_wSel, "her own weapon back in hand");
            g_w = W_IDLE;
            g_wSwapAt = g_now;
            Log("her rifle: put away (she had no support weapon)");
            break;
        }
        /* its spawn has to finish before it is taken (taken in its spawn frame a gun stays where it was made), but a
         * spawned gun reads the frame it is asked for: two frames and readable, as Hina's, not a flat 0.75 s */
        g_wMadeAt = g_now;
        g_wMadeFrame = g_frame;
        break;
    }
    case W_SPAWNED:
    {
        if (g_frame < g_wMadeFrame + 2 || (ResOf(g_rifle) != g_rifleEntity && g_now < g_wMadeAt + 1.5)) break;
        if (ResOf(g_rifle) != g_rifleEntity) { RifleAbort("the rifle does not read as one"); break; }
        /* a support weapon in her hands is put away first (Hina's gun: taken while held, the swap misbehaved) */
        uint32_t sel = 0;
        ReadAt(rec + 0x1C, &sel, 4);
        if (sel == 3 && g_wOld) { WieldAsk(1, "her support weapon put away first"); g_w = W_PUTAWAY; g_wAt = g_now + 0.8; g_wMadeAt = g_now; break; }
        g_w = W_PUTAWAY;
        g_wAt = g_wMadeAt = g_now;
        /* fall through */
    }
    case W_PUTAWAY:
    {
        uint32_t sel = 0;
        ReadAt(rec + 0x1C, &sel, 4);
        /* on as soon as her selection reads the primary (0.1 s at least), as Hina's; 0.8 s at most */
        if (g_now < g_wAt && !(sel == 1 && g_now >= g_wMadeAt + 0.1)) break;
        WieldTake(me, g_rifle, KB_SLOT_SUPPORT);   /* drops her support weapon */
        if (g_wOld) RemoveLater(g_wOld, g_wOldRes);
        WieldAsk(KB_SLOT_SUPPORT, "her rifle in hand");
        /* her spare magazines (a spawned weapon carries none): one resupply's worth; ammo boxes refill it like any gun */
        {
            HfFn_WeaponRefill refill = hf_fn_WeaponRefill(self);
            if (refill) refill(0, g_rifle, 1.0f);
        }
        g_pool = s_rifleRounds;
        g_lastMag = -1;
        atomic_store(&g_shotsIn, 0);
        g_shotsSeen = 0;
        g_shotAt = g_dropAt = 0;
        g_emptySince = g_awaySince = 0;
        g_w = W_HELD;
        g_wSwapAt = g_now;
        Log("her rifle: in her hands (%u), %d rounds", g_rifle, MagRounds(g_rifle));
        break;
    }
    case W_HELD:
    {
        uint32_t support = 0, sel = 0;
        if (ResOf(g_rifle) != g_rifleEntity) { RifleAbort("the rifle is gone"); g_s1Left = s_rifleCd; break; }
        ReadAt(rec + 8, &support, 4);
        ReadAt(rec + 0x1C, &sel, 4);
        if (support != g_rifle && g_now > g_wSwapAt + 1)
        {
            Log("her rifle: no longer in her support slot (dropped or swapped): gone");
            RemoveLater(g_rifle, g_rifleEntity);
            g_rifle = 0; g_w = W_IDLE; g_s1Left = s_rifleCd;
            break;
        }
        /* each shot: one of her rounds spent (the game's shots fired, which count the chambered round too). The bolt's
         * sound comes with a round drawn from the magazine into the chamber (the magazine one less): the shot fired with
         * the magazine already empty leaves her rifle empty, and a reload follows instead (0.1.11 played: the
         * second-to-last shot, which chambers the last round, had no sound) */
        /* A shot and a magazine one less within half a second of each other make a bolt: a reload's chambering takes one
         * from the magazine with no shot (0.1.12 played: the sound on reloads). */
        int m = MagRounds(g_rifle), shots = atomic_exchange(&g_shotsIn, 0);
        if (shots > 0 && shots < 20) { g_pool -= shots; g_shotsSeen = 1; g_shotAt = g_now; }
        {
            static int lastM = -2, lastSp = -2;
            int sp = Spares(g_rifle);
            if (m != lastM || sp != lastSp) { Log("her rifle: magazine reads %d, spares %d, %d rounds counted", m, sp, g_pool); lastM = m; lastSp = sp; }
        }
        if (m >= 0)
        {
            if (g_lastMag >= 0 && m < g_lastMag && g_lastMag - m <= 8)
            {
                if (!g_shotsSeen) g_shotAt = g_now;
                g_dropAt = g_now;
            }
            g_lastMag = m;
        }
        if (g_shotAt > 0 && g_dropAt > 0 && fabs(g_shotAt - g_dropAt) <= 0.5)
        {
            double at = g_shotAt < g_dropAt ? g_shotAt : g_dropAt;
            g_boltAt = at + s_boltDelay;
            g_boltAt2 = at + s_boltDelay2;
            g_shotAt = g_dropAt = 0;
        }
        if (g_shotAt > 0 && g_now - g_shotAt > 0.5) g_shotAt = 0;   /* a shot with no round drawn: the last, a reload next */
        if (g_dropAt > 0 && g_now - g_dropAt > 0.5) g_dropAt = 0;   /* a round drawn with no shot: a reload's chambering */
        if (g_pool <= 0)
        {
            /* spent: once the last shot's bolt and recoil are over */
            if (!g_emptySince) g_emptySince = g_now;
            else if (g_now - g_emptySince > 1.0) { Log("her rifle: its rounds are spent"); RifleBack(); }
            break;
        }
        /* out of her hands: her primary or secondary held for rifle_grace s (a stratagem, a grenade, an item: not) */
        if (sel == 1 || sel == 2)
        {
            if (!g_awaySince) g_awaySince = g_now;
            else if (g_now - g_awaySince > s_rifleGrace) { g_wSel = sel; Log("her rifle: she switched to another weapon: gone (%d rounds left)", g_pool); RifleBack(); }
        }
        else g_awaySince = 0;
        break;
    }
    case W_BACKSPAWNED:
        if (g_frame < g_wMadeFrame + 2 || (ResOf(g_wNew) != g_wOldRes && g_now < g_wMadeAt + 1.5)) break;
        if (ResOf(g_wNew) != g_wOldRes) { Log("her rifle: her new support weapon does not read as one: the rifle stays"); g_w = W_HELD; break; }
        WieldTake(me, g_wNew, KB_SLOT_SUPPORT);   /* drops the rifle */
        RemoveLater(g_rifle, g_rifleEntity);
        FillUp(g_wNew);
        WieldAsk(g_wSel, "her own weapon back in hand");
        Log("her rifle: put away, her support weapon %u back", g_wNew);
        g_wSwapAt = g_now;
        g_rifle = g_wNew = 0;
        g_w = W_IDLE;
        break;
    default: g_w = W_IDLE;
    }
}

/* ---- Incineration: burning ground ------------------------------------------------------------------------------ */
#define ZONES 32
typedef struct Zone { float p[3], r; double until, next, lookAt; } Zone;
static Zone g_zone[ZONES];
static unsigned g_zones, g_zoneTicks, g_overburns, g_overburnHits;
static void Incinerate(const float at[3], float r, const char* why)
{
    if (s_incinSeconds <= 0) return;
    Zone* z = &g_zone[0];
    for (int i = 0; i < ZONES; i++) if (g_zone[i].until < z->until) z = &g_zone[i];
    memcpy(z->p, at, 12);
    z->r = r;
    z->until = g_now + s_incinSeconds;
    z->next = g_now + 1;
    z->lookAt = 0;
    g_zones++;
    Log("Incineration: %.0f m of burning ground for %.0f s (%s)", (double)r, (double)s_incinSeconds, why);
}
static void ZoneFrame(void)
{
    for (int i = 0; i < ZONES; i++)
    {
        Zone* z = &g_zone[i];
        if (z->until <= g_now) continue;
        /* its look: flames at a few points in it, every second */
        if (s_s2Ground > 0 && g_now >= z->lookAt)
        {
            z->lookAt = g_now + 1;
            int n = 1 + (int)(z->r / 4);
            for (int k = 0; k < n; k++)
            {
                float a = 6.2831853f * (float)rand() / RAND_MAX, d = z->r * sqrtf((float)rand() / RAND_MAX);
                float q[3] = {z->p[0] + cosf(a) * d, z->p[1] + sinf(a) * d, z->p[2]};
                BlastAt(g_lookPulse && s_s2Ground == 69 ? g_lookPulse : (uint32_t)s_s2Ground, q);
            }
        }
        if (g_now < z->next) continue;
        z->next = g_now + 1;
        uint32_t foes[64];
        int n = FoesNear(z->p, z->r, foes, 64);
        for (int k = 0; k < n; k++)
        {
            Ignite(foes[k]);
            Hurt(foes[k], s_incinDamage);
            Heat* h = HeatOf(foes[k], 1);
            if (!h || s_debuffSeconds <= 0) continue;
            if (h->overburnUntil <= g_now) { h->overburnNext = g_now; g_overburns++; }   /* Overburn's first damage: at once */
            h->overburnUntil = h->conflagUntil = g_now + s_debuffSeconds;
        }
        g_zoneTicks++;
    }
}
/* Overburn: overburn_damage to the enemy and the enemies within 3 m of it, at once and every second while it lasts */
static void OverburnFrame(void)
{
    if (s_overburnDamage <= 0) return;
    for (int i = 0; i < HEAT; i++)
    {
        Heat* h = &g_heat[i];
        if (!h->e || h->overburnUntil <= g_now || g_now < h->overburnNext) continue;
        h->overburnNext = g_now + 1;
        float p[3];
        if (!Pos(h->e, p) || !Alive(h->e)) { h->overburnUntil = 0; continue; }
        uint32_t around[16];
        int n = FoesNear(p, 3, around, 16);
        for (int k = 0; k < n; k++) Hurt(around[k], s_overburnDamage);
        g_overburnHits += (unsigned)n;
    }
}
/* where her dome's rounds hit enemies under Glowing Embers (the damage event's thread), made Incineration here */
#define HITQ 64
static float g_hitQ[HITQ][3];
static atomic_uint g_hitIn, g_hitOut;
static int g_domeEmbers;
static void HitQueueFrame(void)
{
    unsigned in = atomic_load(&g_hitIn), out = atomic_load(&g_hitOut);
    if (in - out > HITQ) out = in - HITQ;
    for (; out != in; out++)
    {
        const float* p = g_hitQ[out % HITQ];
        int taken = 0;   /* one patch per spot: none within its radius already started this cast */
        for (int i = 0; i < ZONES && !taken; i++)
            if (g_zone[i].until > g_now && g_now - (g_zone[i].until - s_incinSeconds) < 2.5 && Dist2(p, g_zone[i].p) <= s_incinRadius * s_incinRadius) taken = 1;
        if (!taken) Incinerate(p, s_incinRadius, "a dome round's hit with Glowing Embers");
    }
    atomic_store(&g_hitOut, out);
}
static int InZone(const float p[3])
{
    for (int i = 0; i < ZONES; i++)
        if (g_zone[i].until > g_now && Dist2(p, g_zone[i].p) <= (g_zone[i].r + 1) * (g_zone[i].r + 1)) return 1;
    return 0;
}

/* ---- X: Red-Bound Declaration: a dome of incendiary rounds from her --------------------------------------------
 * The rounds are the Breaker Incendiary's pellet (its package loaded first): the game sets the enemies they hit on fire
 * itself. They start 0.8 m out from her chest, so none hits her. */
static int g_domePending;
static double g_domeUntil;
static void Dome(void)
{
    float me[3], aim[3];
    if (!PlayerPose(me, aim)) { g_domePending = 0; return; }
    if (g_domePkg && hf->load_package(self, g_domePkg) == HF_PACKAGE_LOADING)
    {
        if (g_now > g_domeUntil) { g_domePending = 0; Log("Red-Bound Declaration: the Breaker Incendiary's package did not load"); }
        return;
    }
    g_domePending = 0;
    float c[3] = {me[0], me[1], me[2] + 1.2f};
    int fired = 0, aimed = 0, targets = 0, embers = Embers();
    /* at each enemy within s2_reach m she can see: s2_aimed rounds at its body, a little spread (Koleda's way) */
    uint32_t foes[64], id = 0, meUnit = UnitOf(atomic_load(&g_avatar));
    int nf = FoesNear(me, s_s2Reach, foes, 64), world = WorldId(&id);
    for (int i = 0; i < nf; i++)
    {
        uint8_t d[24];
        float p[3], off[3];
        if (!Descriptor(foes[i], d) || !UnitNode(Word(d + 12), 0, p)) continue;
        if (BodyOffset(Word(d + 12), p, off)) for (int k = 0; k < 3; k++) p[k] += off[k];
        else p[2] += 1;
        float to[3] = {p[0] - c[0], p[1] - c[1], p[2] - c[2]}, len = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (len < 0.5f) continue;
        for (int k = 0; k < 3; k++) to[k] /= len;
        if (world)
        {
            int hit = 0;
            float w = FirstWall(id, c, to, len, meUnit, Word(d + 12), 0, &hit);
            if (w < len - 0.5f && !hit) continue;   /* behind a wall */
        }
        targets++;
        for (int j = 0; j < s_s2Aimed; j++)
        {
            float dir[3];
            for (int k = 0; k < 3; k++) dir[k] = to[k] + 0.0524f * ((float)rand() / RAND_MAX - 0.5f);
            float m = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
            for (int k = 0; k < 3; k++) dir[k] /= m;
            float from[3] = {c[0] + dir[0] * 0.8f, c[1] + dir[1] * 0.8f, c[2] + dir[2] * 0.8f};
            int st = KbShot(g_domeType, from, dir);
            if (st == HF_ACT_DONE || st == HF_ACT_REQUESTED || st == HF_ACT_QUEUED) aimed++;
        }
    }
    /* the dome: s2_rounds in random directions, from 20 degrees below level up, most of them low */
    for (int j = 0; j < s_s2Rounds; j++)
    {
        float u = (float)rand() / RAND_MAX, az = 6.2831853f * (float)rand() / RAND_MAX;
        float el = (-20 + 100 * u * u) * 0.0174533f;
        float dir[3] = {cosf(el) * cosf(az), cosf(el) * sinf(az), sinf(el)};
        float from[3] = {c[0] + dir[0] * 0.8f, c[1] + dir[1] * 0.8f, c[2] + dir[2] * 0.8f};
        int st = KbShot(g_domeType, from, dir);
        if (st == HF_ACT_DONE || st == HF_ACT_REQUESTED || st == HF_ACT_QUEUED) fired++;
    }
    g_domeAt = g_now;
    Noted(me);   /* her own rounds spare the Helldivers next to her */
    g_domeEmbers = embers;   /* its hits then leave Incineration where they land */
    Log("Red-Bound Declaration: %d rounds at %d enemies within %.0f m, %d in a dome%s", aimed, targets, (double)s_s2Reach, fired, embers ? " (Glowing Embers: stronger hits, Incineration around her)" : "");
}
static void RedBound(void)
{
    if (g_s2Left > 0) { Log("Red-Bound Declaration: %.1f s of cooldown left", g_s2Left); return; }
    if (!g_domeType) { Log("Red-Bound Declaration: its round was refused at start"); return; }
    if (!g_domePkg && !LoadoutPackage(HF_ENTITY_SG225IE_BREAKER_INCENDIARY, &g_domePkg)) g_domePkg = 0;
    g_domePending = 1;
    g_domeUntil = g_now + 3;
    g_s2Left = s_s2Cd;
    g_casts[1]++;
    Dome();
}

/* ---- C: Dolorous Grace, Ranger Mk.II ------------------------------------------------------------------------------ */
static int g_rangerOn;
static float g_rangerAt[3];
static double g_rangerUntil, g_rangerNext;
/* FirstWall, with the zone faces skipped too: they sit some 2 m over the ground across smoke and brush, and stopped her
 * aim right in front of her. *filt and *unit: what it stopped on. */
static float AimRay(uint32_t id, const float from[3], const float dir[3], float len, uint32_t me, uint32_t* filt, uint32_t* unit)
{
    uint8_t hits[32 * 44];
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, from, dir, len, 2, 1, 0, 0x80000009u, me, hits, 32);
    if (n > 32) n = 32;
    float best = len + 1;
    *filt = *unit = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        float d;
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t hu = Word(hits + 44u * i + 28);
        if (!isfinite(d) || d < 1.2f || d >= best || (hu && hu == me)) continue;
        uint32_t f = ActorFilter(Word(hits + 44u * i + 32), hu);
        if (f == FILTER_FOLIAGE || f == FILTER_ZONE || (hu && (f == FILTER_BODY || f == FILTER_RAGDOLL || FoeUnit(hu)))) continue;
        best = d; *filt = f; *unit = hu;
    }
    return best;
}
/* where she aims: what her crosshair meets, s3_range m from her at most (on the level she stands, past it) */
static int AimPoint(float range, float out[3])
{
    float me[3], aim[3], cam[3], fwd[3];
    int fp;
    if (!PlayerPose(me, aim)) return 0;
    if (!View(cam, fwd, &fp)) { memcpy(cam, me, 12); memcpy(fwd, aim, 12); }
    float len = range + 10;
    uint32_t id;
    int hit = 0;
    if (WorldId(&id))
    {
        uint32_t f, u;
        float w = AimRay(id, cam, fwd, len, UnitOf(atomic_load(&g_avatar)), &f, &u);
        if (w < len) { len = w; hit = 1; }
        for (int k = 0; k < 3; k++) out[k] = cam[k] + fwd[k] * len;
        float ex = out[0] - me[0], ey = out[1] - me[1];
        if (hit && ex * ex + ey * ey < 25) Log("her aim: stopped %.1f m from her (filter %08x, unit %u)", sqrtf(ex * ex + ey * ey), f, u);
    }
    for (int k = 0; k < 3; k++) out[k] = cam[k] + fwd[k] * len;
    float dx = out[0] - me[0], dy = out[1] - me[1], h = sqrtf(dx * dx + dy * dy);
    if (h > range || !hit)
    {
        float fx = fwd[0], fy = fwd[1], fh = sqrtf(fx * fx + fy * fy);
        if (fh < 0.01f) { fx = 1; fy = 0; fh = 1; }
        float r = h > range || !hit ? range : h;
        out[0] = me[0] + fx / fh * r; out[1] = me[1] + fy / fh * r; out[2] = me[2];
    }
    return 1;
}
static void Pulse(int first)
{
    uint32_t foes[64];
    int n = FoesNear(g_rangerAt, s_rangerRadius, foes, 64);
    for (int i = 0; i < n; i++)
    {
        Heat* h = HeatOf(foes[i], 1);
        if (h) h->rangerUntil = g_now + s_rangerPulse + 0.5;
        Ignite(foes[i]);
        if (!first) Hurt(foes[i], s_rangerDamage);
    }
    if (n && !first) Flame(s_rangerFlame, "Ranger Mk.II");
    if (g_lookPulse) BlastAt(g_lookPulse, g_rangerAt);
    g_pulses++;
}
static void GrantSaves(void)
{
    Near* me = NearOf(atomic_load(&g_avatar));
    Near* ally = NULL;
    float best = s_saveRange * s_saveRange;
    if (!me) return;
    me->save = 1;
    for (int i = 0; i < g_nnear; i++)
    {
        Near* k = &g_near[i];
        if (k == me) continue;
        float d2 = Dist2(k->p, me->p);
        if (d2 <= best) { best = d2; ally = k; }
    }
    if (ally) ally->save = 1;
    Log("Joint Immortality: her save%s", ally ? " and the nearest Helldiver's" : " (no Helldiver near)");
}
static void DolorousGrace(void)
{
    float at[3];
    if (g_rangerOn && g_s3Left > 0)
    {
        static double movedAt;
        if (g_now < movedAt + 1) return;
        if (!AimPoint(s_s3Range, at)) return;
        movedAt = g_now;
        memcpy(g_rangerAt, at, 12);
        Pulse(1);
        Log("Ranger Mk.II: moved to %.1f %.1f %.1f", at[0], at[1], at[2]);
        return;
    }
    if (g_s3Left > 0) { Log("Dolorous Grace: %.1f s of cooldown left", g_s3Left); return; }
    if (!AimPoint(s_s3Range, at)) return;
    uint32_t foes[64];
    int n = FoesNear(at, s_s3Radius, foes, 64);
    for (int i = 0; i < n; i++) { Ignite(foes[i]); Hurt(foes[i], s_s3Damage); }
    if (g_lookBlast) BlastAt(g_lookBlast, at);
    Incinerate(at, s_s3Radius, "Dolorous Grace");
    Flame(s_flameHit * n, "Dolorous Grace");
    memcpy(g_rangerAt, at, 12);
    g_rangerOn = 1;
    g_rangerUntil = g_now + s_rangerSeconds;
    g_rangerNext = g_now + s_rangerPulse;
    Pulse(1);
    GrantSaves();
    g_s3Left = s_s3Cd;
    g_casts[2]++;
    Log("Dolorous Grace: %d enemies hit, Ranger Mk.II at %.1f %.1f %.1f for %.0f s", n, at[0], at[1], at[2], (double)s_rangerSeconds);
}
static void RangerFrame(void)
{
    if (!g_rangerOn) return;
    if (g_now >= g_rangerUntil) { g_rangerOn = 0; Log("Ranger Mk.II: gone (%u pulses)", g_pulses); return; }
    if (g_now < g_rangerNext) return;
    g_rangerNext = g_now + s_rangerPulse;
    Pulse(0);
}

/* ---- the damage event ------------------------------------------------------------------------------------------- */
static int Rifle(uint64_t res)
{
    static const uint64_t kRifles[] = {HF_ENTITY_R63_DILIGENCE, HF_ENTITY_R63CS_DILIGENCE_COUNTER_SNIPER, HF_ENTITY_R6_DEADEYE,
                                       HF_ENTITY_R2_AMENDMENT, HF_ENTITY_R2124_CONSTITUTION, HF_ENTITY_R40K_HOTSHOT_MARKSMAN_RIFLE,
                                       HF_ENTITY_PLAS39_ACCELERATOR_RIFLE, HF_ENTITY_RS422_RAILGUN, HF_ENTITY_APW1_ANTIMATERIEL_RIFLE};
    if (res && res == g_rifleEntity) return 1;
    for (unsigned i = 0; i < sizeof kRifles / sizeof kRifles[0]; i++) if (res == kRifles[i]) return 1;
    return 0;
}
/* a Helldiver near her (her too) where the Ranger reaches */
static int InRanger(const Near* k) { return g_rangerOn && Dist2(k->p, g_rangerAt) <= s_rangerRadius * s_rangerRadius; }
/* Her fire never touches Helldivers (in GFL2 her skills hit enemies only): where their fire damage is cancelled (her own
 * rounds, the Ranger's reach, her burning ground) the fire statuses are refused too, so no one there is set alight. The
 * game's status build-up (game.dll+0x699E40) is hooked, as Vector's fire immunity does. */
typedef void (*AddStatusFn)(void*, uint32_t, uint32_t, uint32_t, float, uint32_t, uint64_t);
static AddStatusFn o_addStatus;
static unsigned g_statusRefused;
static int FireStatusId(uint32_t st) { return st == 5u || st == 6u || st == 32u || st == 67u; }   /* fire, fire panic, burning heavy, flamer slowed */
static void DAddStatus(void* m, uint32_t e, uint32_t st, uint32_t r9, float buildup, uint32_t from, uint64_t z)
{
    if (g_inMission && kb_kit_on && e && FireStatusId(st))
    {
        Near* k = NearOf(e);
        uint32_t me = atomic_load(&g_avatar);
        if (k && (from == me || NearOwnBlast(k->p) || InRanger(k) || InZone(k->p))) { g_statusRefused++; return; }
    }
    o_addStatus(m, e, st, r9, buildup, from, z);
}
static void StatusInstall(void)
{
    if (!hf->code_matches(game + 0x699E40, "40 55 53 57 41 55 41 57 48 8d 6c 24 d0 48 81 ec 30 01 00 00"))
    { Log("status guard off: game.dll+0x699E40 is not the reviewed code (her fire can set Helldivers alight)"); return; }
    if (hf->hook(self, game + 0x699E40, (void*)DAddStatus, (void**)&o_addStatus)) { Log("status guard off: the hook could not be placed"); return; }
    Log("status guard ready: her fire sets no Helldiver alight");
}
/* Her own Hellbomb (the T-Doll body run dry) is meant to kill her: for a moment after it her guards stand aside */
static double g_boomAt = -1;
static void HellbombFired(const float pos[3])
{
    (void)pos;
    g_boomAt = g_now;
    Log("out of stamina: Joint Immortality and Flawless Blaze stand aside for her Hellbomb");
}
static void DamageSeen(HfDamagePreEvent* e, HfDamageEvent* d)
{
    uint32_t me = atomic_load(&g_avatar);
    /* what element fire is: damage over time on what she just lit */
    if (g_fireElem < 0 && d->kind == 2 && d->amount > 0)
    {
        Heat* h = HeatOf(d->target, 0);
        if (h && g_now - h->litAt <= 1.5)
        {
            g_fireElem = (int)d->element;
            Log("fire's damage element learned: %d (fire_element = %d in loreley.ini skips the learning)", g_fireElem, g_fireElem);
        }
    }
    if (d->amount <= 0 && d->amount != -1) return;
    Near* k = NearOf(d->target);
    uint8_t t[24];
    if (k || d->target == me || (Descriptor(d->target, t) && (Quad(t) == AVATAR || FriendRes(Quad(t)))))
    {
        /* her own blasts spare the Helldivers and their friends */
        if (NearOwnBlast(d->position)) { e->cancel = 1; g_spared++; return; }
        if (!k) return;
        if (d->target == me && g_boomAt >= 0 && g_now - g_boomAt < 2) return;   /* her Hellbomb: no save, no Blaze */
        /* the Ranger's reach: no fire damage on a Helldiver */
        if (IsFire(d) && (InRanger(k) || InZone(k->p))) { e->cancel = 1; g_fireFree++; return; }
        /* Joint Immortality: a killing hit cancelled, once */
        int32_t hp = 0;
        if (k->save && HealthOf(d->target, &hp, NULL) && GuardFatal(d, hp))
        {
            k->save = 0;
            k->guardUntil = g_now + s_saveSeconds;
            e->cancel = 1;
            g_saved++;
            Log("Joint Immortality: a killing hit on %s cancelled (%d against %d health)", d->target == me ? "her" : "a Helldiver near her", d->amount, hp);
            return;
        }
        if (k->guardUntil > g_now && d->amount > 0) { GuardShare(e, d, s_saveShare); if (e->cancel) return; }
        /* Flawless Blaze: a hit (not damage over time) on her or a Helldiver within blaze_range of her */
        Near* mine = NearOf(me);
        if (d->kind != 2 && d->amount > 0 && g_blazeLeft >= 1 && mine && Dist2(k->p, mine->p) <= s_blazeRange * s_blazeRange)
        {
            g_blazeLeft -= 1;
            e->cancel = 1;
            if (g_blazed++ < 20) Log("Flawless Blaze: a hit of %d on %s cancelled (%.0f left)", d->amount, d->target == me ? "her" : "a Helldiver near her", g_blazeLeft);
        }
        return;
    }
    /* fire on an enemy: Searing Flame, and the Ranger's reach */
    if (!IsFire(d) || d->amount <= 0 || FoeIndex(d->target) < 0) return;
    Heat* h = HeatOf(d->target, 1);
    if (!h) return;
    if (g_now - h->flameAt >= 1) { h->flameAt = g_now; Flame(s_flameBurn, "her fire"); }
    double amp = 1;
    if (h->rangerUntil > g_now) amp *= s_rangerAmp;
    if (h->conflagUntil > g_now) amp *= s_conflagMult;   /* Conflagration */
    if (amp != 1) { ScaleDamage(d, amp); g_amped++; }
}
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me) { (void)e; (void)d; (void)me; }
static void DamageDealt(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    if (e->cancel || d->amount <= 0 || d->target == me) return;
    /* her damage round on an enemy it was spawned over */
    if (d->kind == 0 && MineHit(d))
        for (int j = 0; j < TICKS; j++)
            if (g_tick[j].e == d->target && g_tick[j].left > 0 && g_tick[j].until >= g_now)
            {
                g_tick[j].left--;
                d->amount = g_tick[j].amount > 0 ? g_tick[j].amount : 1;
                g_tickHits++;
                return;
            }
    /* a round of her dome */
    if (d->kind == 0 && MineHit(d) && g_now - g_domeAt <= 2 && FoeIndex(d->target) >= 0)
    {
        ScaleDamage(d, s_s2Mult * (Embers() ? s_embersMult : 1));
        Heat* h = HeatOf(d->target, 1);
        if (!h || g_now - h->litAt > 0.5) Ignite(d->target);   /* the pellet's own fire does not always catch */
        if (g_domeHits++ % 4 == 0) Flame(s_flameHit, "Red-Bound Declaration");
        if (g_domeEmbers)
        {
            unsigned k = atomic_fetch_add(&g_hitIn, 1);
            memcpy(g_hitQ[k % HITQ], d->position, 12);
        }
        return;
    }
    if (!IsShot(d) || FoeIndex(d->target) < 0) return;
    NoteTarget(d);
    double mult = 1;
    if (Rifle(g_heldRes)) mult *= 1 + s_rifleBonus;
    if (g_rifleEntity && g_heldRes == g_rifleEntity)
    {
        /* Searing Brand */
        mult *= s_s1Mult;
        if (Embers()) { mult *= s_embersMult; g_insightUntil = g_now + s_insightSeconds; }
        else if (g_insightUntil > g_now) mult *= s_insightMult;
        Ignite(d->target);
        Flame(s_flameHit, "Searing Brand");
        g_brands++;
    }
    if (mult != 1) ScaleDamage(d, mult);
}

/* ---- events ------------------------------------------------------------------------------------------------------ */
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    DropFoe(k->victim);
    AllyKill(k->victim);
    Heat* h = HeatOf(k->victim, 0);
    if (h) memset(h, 0, sizeof *h);
    if (k->victim == g_lastTarget) g_lastTarget = 0;
}
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    AllySpawn(s->entity, s->resource);
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); return; }
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void OnHeld(HfMod* mod, const HfEventInfo* info, void* user)
{
    g_heldRes = ((const HfWeaponEvent*)info)->resource;
    OnWeapon(mod, info, user);
}
static void OnStat(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfStatEvent* st = (const HfStatEvent*)info;
    if (st->stat != HF_STAT_SHOTS || !g_rifleEntity) return;
    for (uint32_t i = 0; i < st->count && i < HF_STAT_SOURCES; i++)
        if (st->sources[i].resource == g_rifleEntity && st->sources[i].added > 0) atomic_fetch_add(&g_shotsIn, st->sources[i].added);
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
    }
    else { g_alive = 0; RifleAbort("she is down"); }
}
/* Co-op, for bug reports: whether this machine is solo, the host or a joiner, and how many players the lobby has. Her
 * skills run on her own machine only; a joiner's spawns and hits go through the host. */
static uint32_t g_role = ~0u, g_players = ~0u;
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
        Log("co-op: %s, %u player%s in the lobby%s", RoleName(ses.role), n, n == 1 ? "" : "s", hf->session ? "" : " (no session API: read as solo)");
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
    if (g_casts[0] || g_casts[1] || g_casts[2])
        Log("%s (%s, %u players): rifle out %u times (%u Searing Brand hits); Red-Bound Declaration %u; Dolorous Grace %u (%u pulses); %u fires lit, %u damage rounds (%u landed), "
            "Glowing Embers %u; Flawless Blaze %u, saves %u, %u fire hits spared in the Ranger's reach, %u fire hits amplified, %u of her blasts' hits on Helldivers cancelled, %u fire statuses on Helldivers refused; fire's element %d",
            why, RoleName(g_role), g_players == ~0u ? 0 : g_players, g_casts[0], g_brands, g_casts[1], g_casts[2], g_pulses, g_ignites, g_ticks, g_tickHits, g_embers, g_blazed, g_saved, g_fireFree, g_amped, g_spared, g_statusRefused, g_fireElem);
    Body(start);
    if (start && s_hellbomb && s_hellbombRow == 125 && !hf->load_package(self, UINT64_C(0x346D785D6CA13FF4))) Log("the Hellbomb's package could not be loaded ahead");
    RifleAbort(why);
    memset(g_wGone, 0, sizeof g_wGone);   /* a new mission's entities are not the last one's */
    g_wSwapAt = 0;
    memset(g_casts, 0, sizeof g_casts);
    g_brands = g_ignites = g_ticks = g_tickHits = g_pulses = g_embers = g_blazed = g_saved = g_fireFree = g_amped = g_spared = 0;
    g_statusRefused = 0;
    g_domePending = 0;
    g_domeAt = 0;
    g_domeHits = 0;
    g_s1Left = g_boltAt = g_boltAt2 = 0;
    g_s2Left = g_s3Left = g_embersUntil = g_insightUntil = g_flame = 0;
    g_rangerOn = 0;
    memset(g_zone, 0, sizeof g_zone);
    g_zones = g_zoneTicks = g_overburns = g_overburnHits = 0;
    g_domeEmbers = 0;
    atomic_store(&g_hitOut, atomic_load(&g_hitIn));
    g_blazeLeft = s_blazeHits;
    g_blazeRefill = 0;
    memset(g_tick, 0, sizeof g_tick);
    memset(g_heat, 0, sizeof g_heat);
    memset(g_own, 0, sizeof g_own);
    memset(g_near, 0, sizeof g_near);
    g_nnear = 0;
    g_retryN = 0;
    g_lastTarget = 0;
    AllyClear();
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
    StatusInstall();
    if (hf_hook_MagazineRefill(self, MagRefillDetour, &s_magRefill, 0)) { s_magRefill = NULL; Log("her rifle: the refill hook was refused: ammo boxes do not add to her count"); }
    BoltSoundInit();
    KbWorldInstall();
    /* the T-Doll body's Hellbomb and the HUD's low-stamina warning read her stamina through this pin (StaminaNow) */
    g_staminaOk = hf->code_matches(game + 0xA50E2D, "f3 42 0f 11 8c 11 54 78 54 00");
    Log(g_staminaOk ? "stamina readable (the game's stamina write is the reviewed code)" : "stamina off: its code is not the reviewed one (no Hellbomb, no warning)");
    WieldPins();
    Log("ready: Searing Brand on %s, Red-Bound Declaration on %s, Dolorous Grace on %s", s_keys[0].label, s_keys[1].label, s_keys[2].label);
}

/* ---- for the HUD (read by the Loreley HUD addon through LuaJIT's ffi; layout version 1, the same struct in loreley_hud.lua) */
typedef struct LoreleyHud
{
    uint32_t version, in_mission;
    float cd[3], cd_max[3];            /* seconds left, full cooldowns: Searing Brand (none), Red-Bound Declaration, Dolorous Grace */
    uint32_t rifle_on, rounds, rounds_max;
    float flame, flame_max;            /* Searing Flame */
    float embers_left, insight_left;   /* Glowing Embers, Insight: seconds left */
    uint32_t ranger_on;
    float ranger_left;
    float blaze_left, blaze_max;       /* Flawless Blaze: hits left to cancel */
    uint32_t saves;                    /* Joint Immortality: saves held by her and the Helldivers near her */
    uint32_t keys[3];
    char key_label[3][24];
    float stamina;                     /* her stamina 0..1 (-1: none): the Hellbomb warning */
    uint32_t hellbomb;                 /* hellbomb_on_exhaustion */
} LoreleyHud;
static LoreleyHud g_hud = {1};
HF_MOD_EXPORT LoreleyHud* loreley_hud_state(void)
{
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    g_hud.cd[0] = g_w == W_IDLE ? (float)fmax(0, g_s1Left) : 0; g_hud.cd_max[0] = s_rifleCd > 0 ? s_rifleCd : 1;
    g_hud.cd[1] = (float)fmax(0, g_s2Left); g_hud.cd_max[1] = s_s2Cd > 0 ? s_s2Cd : 1;
    g_hud.cd[2] = g_rangerOn ? 0 : (float)fmax(0, g_s3Left); g_hud.cd_max[2] = s_s3Cd > 0 ? s_s3Cd : 1;
    g_hud.rifle_on = (uint32_t)(g_w == W_HELD);
    g_hud.rounds = (uint32_t)(g_w == W_HELD && g_pool > 0 ? g_pool : 0);   /* her rounds left in all */
    g_hud.rounds_max = (uint32_t)s_rifleRounds;
    g_hud.flame = (float)g_flame;
    g_hud.flame_max = s_flameMax;
    g_hud.embers_left = (float)fmax(0, g_embersUntil - g_now);
    g_hud.insight_left = (float)fmax(0, g_insightUntil - g_now);
    g_hud.ranger_on = (uint32_t)g_rangerOn;
    g_hud.ranger_left = g_rangerOn ? (float)fmax(0, g_rangerUntil - g_now) : 0;
    g_hud.blaze_left = (float)g_blazeLeft;
    g_hud.blaze_max = s_blazeHits;
    uint32_t saves = 0;
    for (int i = 0; i < g_nnear; i++) saves += g_near[i].save ? 1 : 0;
    g_hud.saves = saves;
    g_hud.stamina = g_inMission && g_alive ? StaminaNow() : -1;
    g_hud.hellbomb = (uint32_t)(s_hellbomb != 0);
    for (int i = 0; i < 3; i++)
    {
        g_hud.keys[i] = (uint32_t)s_keys[i].vk;
        memcpy(g_hud.key_label[i], s_keys[i].label, sizeof g_hud.key_label[i]);
    }
    return &g_hud;
}
/* in-game key bindings: the HUD registers her three skills with Mod Bindings Menu and passes each press here */
static atomic_int g_bindPress;
HF_MOD_EXPORT int loreley_input(unsigned version, int skill)
{
    if (version != 1) return 0;
    if (skill >= 1 && skill <= 3) atomic_fetch_or(&g_bindPress, 1 << (skill - 1));
    return 1;
}
HF_MOD_EXPORT int loreley_key(unsigned version, int skill, int* vk, int* mods)
{
    if (version != 1 || skill < 1 || skill > 3 || !vk || !mods) return 0;
    *vk = s_keys[skill - 1].vk;
    *mods = s_keys[skill - 1].mods;
    return 1;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    KbOptionsTick();   /* the options screen's changes, in a mission or not */
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    g_frame++;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission || !game || !kb_kit_on) return;   /* (standing by: another kit is picked) */
    MyItems();
    SessionFrame(0);
    if (!NetOk(g_avatarNet)) NetFromPlayers();
    double rate = 1 + (g_rangerOn ? s_rangerHaste : 0);
    g_s1Left = fmax(0, g_s1Left - dt * rate);
    g_s2Left = fmax(0, g_s2Left - dt * rate);
    g_s3Left = fmax(0, g_s3Left - dt * rate);
    int presses = atomic_exchange(&g_bindPress, 0);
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
        if (presses & (1 << i)) press = 1;
        if (press && GetTickCount64() - fired[i] > 300 && g_alive && atomic_load(&g_avatar) && (fired[i] = GetTickCount64(), 1))
        {
            if (i == 0) ZPress();
            else if (i == 1) RedBound();
            else DolorousGrace();
        }
        prev[i] = down;
    }
    Voices();
    if (g_boltAt > 0 && g_now >= g_boltAt) { g_boltAt = 0; BoltSound(0); }
    if (g_boltAt2 > 0 && g_now >= g_boltAt2) { g_boltAt2 = 0; BoltSound(1); }
    NearFrame();
    RetryFrame();
    RifleFrame();
    RangerFrame();
    HitQueueFrame();
    ZoneFrame();
    OverburnFrame();
    Exhaustion();
    if (g_domePending) Dome();
}

/* ---- settings read and set by name (the options screen) ----------------------------------------------------------- */
static const KbOption kOptions[] = {
    {"s1_mult", &s_s1Mult, NULL}, {"embers_mult", &s_embersMult, NULL}, {"insight_seconds", &s_insightSeconds, NULL}, {"insight_mult", &s_insightMult, NULL},
    {"rifle_rounds", NULL, &s_rifleRounds}, {"rifle_cooldown", &s_rifleCd, NULL}, {"rifle_grace", &s_rifleGrace, NULL},
    {"rifle_bolt_delay", &s_boltDelay, NULL}, {"rifle_bolt_delay2", &s_boltDelay2, NULL}, {"rifle_bolt_volume", &s_boltVolume, NULL},
    {"s2_cooldown", &s_s2Cd, NULL}, {"s2_radius", &s_s2Radius, NULL}, {"s2_mult", &s_s2Mult, NULL}, {"s2_rounds", NULL, &s_s2Rounds}, {"s2_reach", &s_s2Reach, NULL}, {"s2_aimed", NULL, &s_s2Aimed}, {"s2_ground", NULL, &s_s2Ground},
    {"s3_cooldown", &s_s3Cd, NULL}, {"s3_range", &s_s3Range, NULL}, {"s3_radius", &s_s3Radius, NULL}, {"s3_damage", &s_s3Damage, NULL},
    {"ranger_seconds", &s_rangerSeconds, NULL}, {"ranger_pulse", &s_rangerPulse, NULL}, {"ranger_radius", &s_rangerRadius, NULL},
    {"ranger_damage", &s_rangerDamage, NULL}, {"ranger_amp", &s_rangerAmp, NULL}, {"ranger_flame", &s_rangerFlame, NULL},
    {"flame_max", &s_flameMax, NULL}, {"flame_burn", &s_flameBurn, NULL}, {"flame_hit", &s_flameHit, NULL}, {"embers_seconds", &s_embersSeconds, NULL},
    {"rifle_bonus", &s_rifleBonus, NULL}, {"blaze_hits", &s_blazeHits, NULL}, {"blaze_window", &s_blazeWindow, NULL}, {"blaze_range", &s_blazeRange, NULL},
    {"ranger_haste", &s_rangerHaste, NULL}, {"save_range", &s_saveRange, NULL}, {"save_seconds", &s_saveSeconds, NULL}, {"save_share", &s_saveShare, NULL},
    {"hellbomb_on_exhaustion", NULL, &s_hellbomb}, {"hp_mult", &s_hpMult, NULL}, {"stamina_mult", &s_staminaMult, NULL},
};
static void OptionAfter(const char* name, int changed) { (void)name; (void)changed; if (g_blazeLeft > s_blazeHits) g_blazeLeft = s_blazeHits; }
HF_MOD_EXPORT int loreley_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int loreley_option_set(const char* name, double value) { return OptionSet(name, value); }

static uint32_t g_rifleRound, g_rifleDamageId;
static void RoundsReady(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* d = g_rifleDamageId ? (HfDamageInfo*)hf->damage_row(g_rifleDamageId) : NULL;
    if (!d) { Log("her rifle: its damage row was not found: the APW-1's damage stays"); return; }
    Log("her rifle: damage %d / %d -> %.0f / %.0f", d->standard_damage, d->durable_damage, (double)s_rifleDamage, (double)s_rifleDurable);
    d->standard_damage = (int32_t)s_rifleDamage;
    d->durable_damage = (int32_t)s_rifleDurable;
}
static void RifleReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t st = 0, sm = 0, sd = 0;
    HfProjectileWeapon* pw = (HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", g_rifleEntity, &st);
    HfWeaponMagazine* mag = (HfWeaponMagazine*)hf->component_record("WeaponMagazineComponentData", g_rifleEntity, &sm);
    HfWeaponData* wd = (HfWeaponData*)hf->component_record("WeaponDataComponentData", g_rifleEntity, &sd);
    if (pw && st >= sizeof *pw)
    {
        if (g_rifleRound) pw->projectile = g_rifleRound;
        Log("her rifle: %.0f rounds a minute -> %.0f%s", (double)pw->fire_rate[1], (double)s_rifleRpm, g_rifleRound ? ", its own round" : "");
        for (int i = 0; i < 3; i++) pw->fire_rate[i] = s_rifleRpm;
    }
    else Log("her rifle: no ProjectileWeapon record of its own: the APW-1's round and rate stay");
    if (mag && sm >= sizeof *mag)
    {
        /* rifle_rounds in all: a full magazine and enough spares for the rest */
        uint32_t spares = (uint32_t)((s_rifleRounds + s_rifleMagazine - 1) / s_rifleMagazine) - 1;
        Log("her rifle: magazine %u -> %d, spares %u / %u -> %u", mag->capacity, s_rifleMagazine, mag->starting_magazines, mag->max_magazines, spares);
        mag->capacity = (uint32_t)s_rifleMagazine;
        /* a weapon copies its magazine record when it is made, so its spares are set here, before any spawn */
        mag->starting_magazines = mag->max_magazines = mag->magazines_from_supply = spares;
        g_rifleMag = mag;
    }
    else Log("her rifle: no WeaponMagazine record of its own: 7 rounds stay");
    if (wd && sd >= sizeof *wd)
    {
        g_rifleWd = wd;
        Log("her rifle: fire ability %u -> %d (the bolt worked after each shot); +0x8C %u -> 3", wd->fire_ability, s_rifleBolt, wd->burst_rounds);
        wd->fire_ability = (uint32_t)s_rifleBolt;
        /* +0x8C 3: a bolt action (the R-2124 Constitution's value, as the Scope of Authority backport's R-40 gives its copy
         * for the Constitution's bolt pull to play) */
        wd->burst_rounds = 3;
    }
    else Log("her rifle: no WeaponData record of its own: no bolt cycle");
    if (s_fireElement >= 0) g_fireElem = s_fireElement;
}
#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
/* the options screen's SKILLS view: {setting} her value, {setting%} as a percentage */
static const KbOpSkill kSkills[] = {
    {0, "SEARING BRAND", "Press to take her rifle, Nighttide Nocturne, in hand; press again for your own support weapon back. Each hit "
        "deals {rifle_damage} damage times {s1_mult} and sets the enemy on fire; {rifle_rounds} rounds in all, {rifle_magazine} a magazine, a bolt worked after each shot. Spent or put away, it comes again after {rifle_cooldown} s. With Glowing Embers its hits deal {embers_mult} times more, "
        "and for {insight_seconds} s after, {insight_mult} times."},
    {1, "RED-BOUND DECLARATION", "Incendiary rounds burst out from her: {s2_aimed} at each enemy she can see within {s2_reach} m, and "
        "{s2_rounds} more in a dome. Each hit deals {s2_mult} times its "
        "damage and sets the enemy on fire. With Glowing Embers its hits deal {embers_mult} times more, and leave Incineration "
        "where they hit: {incin_seconds} s of burning ground. Cooldown {s2_cooldown} s."},
    {2, "DOLOROUS GRACE", "Calls Ranger Mk.II where she aims: {s3_damage} damage to each enemy within {s3_radius} m, and Incineration burns "
        "the ground there for {incin_seconds} s ({incin_damage} a second). For {ranger_seconds} s it pulses every {ranger_pulse} s: {ranger_damage} damage to the enemies within "
        "{ranger_radius} m, set on fire, and they take {ranger_amp} times fire damage. Helldivers in its reach take no fire "
        "damage and do not catch fire. Press again to move it. Joint Immortality: she and the nearest Helldiver each survive one killing hit. "
        "Cooldown {s3_cooldown} s."},
    {-1, "INCINERATION", "Burning ground for {incin_seconds} s: {incin_damage} damage a second to each enemy in it, kept on fire. "
        "Enemies that stay in it get Overburn ({overburn_damage} at once and every second, to it and the enemies around it) "
        "and Conflagration (fire damage on it {conflag_mult} times), for {debuff_seconds} s. Helldivers in it take no fire damage and do not catch fire."},
    {-1, "SEARING FLAME", "Her fire and her skills' hits fill it. At {flame_max}, Glowing Embers for {embers_seconds} s."},
    {-1, "QUEEN'S LARGESSE", "Sniper, marksman and anti-materiel rifles deal {rifle_bonus%} more in her hands. Flawless Blaze: "
        "{blaze_hits} hits cancelled every {blaze_window} s on her and the Helldivers within {blaze_range} m. While the Ranger is "
        "out her cooldowns run {ranger_haste%} faster."},
    {-1, "T-DOLL BODY", "{hp_mult} times a Helldiver's health and {stamina_mult} times the sprint. If her stamina ever runs "
        "out, a Hellbomb goes off on her (the T-Doll Hellbomb switch in the settings).", NULL},
};
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, global) + sizeof api->global) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    RosterJoin("loreley", "Loreley");
    KbActInit();   /* co-op: a joiner's explosions, projectiles and statuses are asked of the host */
    kb_ini = "loreley.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    KB_SETTINGS(kSettings);
    KB_OPTIONS(kOptions);
    kb_option_after = OptionAfter;
    kb_damage_seen = DamageSeen;
    kb_damage_taken = DamageTaken;
    kb_hellbomb_fired = HellbombFired;
    kb_damage_dealt = DamageDealt;
    LoadSettings();
    if (s_fireElement >= 0) g_fireElem = s_fireElement;
    g_blazeLeft = s_blazeHits;
    kb_op_skills = kSkills;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Girls' Frontline 2. A rifle support who sets the field alight and keeps her squad standing.";
    kb_op_portrait = kOpIcon;
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "loreley", "Loreley", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, s_optionsKey);
    api->log(mod, "Loreley %s: keys %s / %s / %s (Searing Brand, Red-Bound Declaration, Dolorous Grace)", VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label);
    if (s_badKey) api->log(mod, "loreley.ini: a key could not be read (bits %d: s1, s2, s3); its default stays", s_badKey);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    /* her looks: the G-10 Incendiary's blast and the G-13's, with no damage and no push */
    HfDamage none = {sizeof none};
    none.base = 335;   /* the Frag's damage, scaled to nothing */
    none.name = "yui/loreley/look_damage";
    none.scale = 0.0001f;
    uint32_t noDamage = api->add_damage ? api->add_damage(mod, &none) : 0;
    if (noDamage)
    {
        HfExplosion look = {sizeof look};
        look.base = HF_EXPLOSION_G10_INCENDIARY_DETONATION;
        look.name = "yui/loreley/look_blast";
        look.damage = noDamage;
        look.shockwave_radius = 0.05f;
        g_lookBlast = api->add_explosion(mod, &look);
        HfExplosion pulse = {sizeof pulse};
        pulse.base = HF_EXPLOSION_G13_INCENDIARY_IMPACT_DETONATION;
        pulse.name = "yui/loreley/look_pulse";
        pulse.damage = noDamage;
        pulse.shockwave_radius = 0.05f;
        g_lookPulse = api->add_explosion(mod, &pulse);
    }
    if (!g_lookBlast || !g_lookPulse) api->log(mod, "her looks were refused: her skills show nothing of their own");
    /* her rifle: an entity copy of the APW-1, not an arsenal weapon (no armory entry, in no loadout) */
    HfEntity rifle = {sizeof rifle};
    rifle.base = HF_ENTITY_APW1_ANTIMATERIEL_RIFLE;
    rifle.name = "yui/loreley/rifle";
    rifle.own_all = 1;
    rifle.designation = "LRL-1";
    rifle.title = "Nighttide Nocturne";
    rifle.description = "Loreley's anti-materiel rifle. Its hits set the enemy on fire.";
    /* her round: the APW-1's, with damage of its own (set when the rows are ready) */
    HfDamage dmg = {sizeof dmg};
    dmg.base = HF_DAMAGE_APW1_ANTIMATERIEL_RIFLE;
    dmg.name = "yui/loreley/rifle_damage";
    g_rifleDamageId = api->add_damage ? api->add_damage(mod, &dmg) : 0;
    if (g_rifleDamageId)
    {
        HfProjectile round = {sizeof round};
        round.base = HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE;
        round.name = "yui/loreley/rifle_round";
        round.damage = g_rifleDamageId;
        g_rifleRound = api->add_projectile(mod, &round);
        if (api->on(mod, HF_EVENT_PROJECTILES_READY, RoundsReady, NULL)) api->log(mod, "her rifle: no PROJECTILES_READY: its damage stays the APW-1's");
    }
    g_rifleEntity = api->add_entity ? api->add_entity(mod, &rifle) : 0;
    if (g_rifleEntity && api->on(mod, HF_EVENT_ENTITIES_READY, RifleReady, NULL)) api->log(mod, "her rifle: no ENTITIES_READY");
    api->log(mod, g_rifleEntity ? "her rifle is entity %016llx" : "her rifle was not added: Searing Brand is off", (unsigned long long)g_rifleEntity);
    /* her damage round: a copy of the Liberator's */
    HfProjectile tick = {sizeof tick};
    tick.base = 7;
    tick.name = "yui/loreley/tick";
    g_tickType = api->add_projectile(mod, &tick);
    if (!g_tickType) api->log(mod, "her damage round was refused: her skills set fire but deal no damage of their own");
    HfProjectile dome = {sizeof dome};
    dome.base = HF_PROJECTILE_SG225IE_BREAKER_INCENDIARY;
    dome.name = "yui/loreley/dome";
    g_domeType = api->add_projectile(mod, &dome);
    if (!g_domeType) api->log(mod, "her dome round was refused: Red-Bound Declaration is off");
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnHeld, NULL, 0) && api->subscribe(mod, HF_ON_STAT, OnStat, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Loreley stays off");
    return 0;
}
