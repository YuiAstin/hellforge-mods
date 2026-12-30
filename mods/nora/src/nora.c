/* Nora (yui.nora): Nora's kit from Strinova as abilities on keys for your own Helldiver: a sorceress who sends spirits.
 * Built on the kit base (kitbase/, docs/kit-base.md); the design is docs/nora-design.md.
 *
 *   jump.h    Void Step                      wisps.h   the spirits of every player: how they fly and look, and her blasts
 *   skills.h  the three skills               gun.h     Yuhui, her submachine gun in the armory
 *
 *   Spirit Pursuit (key_s1, Z)    a spirit that glides straight on and bounces off walls and steep ground like a puck, shows the
 *     squad the enemies around it and spits small fire at the nearest one it sees; pressed again it turns towards where she
 *     aims. The cooldown starts when it is gone
 *   Piercing Hex (key_s2, X)      the spirit (without one: she) throws a great ball of fire at where she aims, through walls; it
 *     bursts on an enemy, at the end of its way or at her key, and leaves a sphere that burns and slows for zone_seconds
 *   Shadow Hunt (key_s3, C)       hunt_count spirits, each after the heaviest enemy no other is after; they burst on it, and
 *     what the burst reaches loses track of the squad
 *   Void Step (key_jump, Space)   she jumps, and twice more in the air
 *
 * Co-op: her machine flies her spirits and moves her; the blasts, the slow and what enemies sense are the host's, asked of
 * it by a joiner; every machine draws every player's spirits.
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

#define VERSION "0.2.4"
#define BUILD "25480438"

#define KB_KEYS 4         /* her three skills, and the jump */
#define KB_OWN_SLOTS 24   /* (eight hunters and the hex at once) */
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_parts.h"
#include "kitbase/kb_act.h"
#include "kitbase/kb_body.h"
#include "kitbase/kb_hits.h"
#include "kitbase/kb_damage.h"
#include "kitbase/kb_guard.h"
#include "kitbase/kb_stealth.h"
#include "kitbase/kb_settings.h"
#include "kitbase/kb_options.h"
#include "kitbase/kb_roster.h"

KB_ROSTER_EXPORTS(nora)
KB_OPTIONS_EXPORTS(nora)

/* ---- settings ------------------------------------------------------------------------------------------------- */
static float s_s1Cd = 25, s_spiritSeconds = 40, s_spiritSpeed = 10, s_spiritReach = 60, s_spiritSight = 35, s_spiritRange = 20, s_spiritEvery = 2, s_spiritRadius = 2.5f, s_fireSpeed = 28;
static int s_spiritDamage = 150;
static float s_s2Cd = 25, s_hexReach = 60, s_hexSpeed = 30, s_hexTouch = 2, s_hexRadius = 6, s_hexSlow = 60, s_zoneSeconds = 6, s_zoneEvery = 0.5f;
static int s_hexDamage = 300, s_zoneDamage = 60, s_hexAp = 4;
static float s_s3Cd = 120, s_huntRange = 50, s_huntSpeed = 12, s_huntSeconds = 15, s_huntRadius = 5, s_huntDaze = 4, s_huntWait = 9.5f;
static int s_huntCount = 8, s_huntDamage = 500, s_huntAp = 3;
static float s_jumpHeight = 1.2f, s_jumpHeight2 = 1.2f, s_jumpHeight3 = 2, s_jumpRecharge = 6, s_airSpeed = 4.5f;
static int s_leaveVault = 1;
static int s_gunDamage = 80, s_gunDurable = 20, s_gunAp = 2, s_gunMagazine = 45, s_gunRpm = 900;
static float s_wispSize = 1;

static const KbSetting kSettings[] = {
    KB_F("s1_cooldown", s_s1Cd, 0, 600), KB_F("spirit_seconds", s_spiritSeconds, 1, 600), KB_F("spirit_speed", s_spiritSpeed, 1, 100), KB_F("spirit_reach", s_spiritReach, 5, 200),
    KB_F("spirit_sight", s_spiritSight, 0, 200), KB_F("spirit_range", s_spiritRange, 0, 200), KB_F("spirit_every", s_spiritEvery, 0.2, 60), KB_I("spirit_damage", s_spiritDamage, 0, 100000),
    KB_F("spirit_radius", s_spiritRadius, 0.5, 20), KB_F("fire_speed", s_fireSpeed, 5, 200),
    KB_F("s2_cooldown", s_s2Cd, 0, 600), KB_F("hex_reach", s_hexReach, 5, 300), KB_F("hex_speed", s_hexSpeed, 5, 200), KB_F("hex_touch", s_hexTouch, 0.2, 10),
    KB_F("hex_radius", s_hexRadius, 0.5, 20), KB_F("hex_slow", s_hexSlow, 0, 1000), KB_F("zone_seconds", s_zoneSeconds, 0, 60), KB_F("zone_every", s_zoneEvery, 0.1, 10),
    KB_I("hex_damage", s_hexDamage, 0, 100000), KB_I("zone_damage", s_zoneDamage, 0, 100000), KB_I("hex_ap", s_hexAp, 0, 10),
    KB_F("s3_cooldown", s_s3Cd, 0, 3600), KB_I("hunt_count", s_huntCount, 1, 20), KB_F("hunt_range", s_huntRange, 5, 90), KB_F("hunt_speed", s_huntSpeed, 1, 60),
    KB_F("hunt_seconds", s_huntSeconds, 1, 120), KB_F("hunt_radius", s_huntRadius, 0.5, 20), KB_F("hunt_daze", s_huntDaze, 0, 20), KB_F("hunt_wait", s_huntWait, 0, 60),
    KB_I("hunt_damage", s_huntDamage, 0, 100000), KB_I("hunt_ap", s_huntAp, 0, 10),
    KB_F("jump_height", s_jumpHeight, 0.2, 10), KB_F("jump_height2", s_jumpHeight2, 0.2, 10), KB_F("jump_height3", s_jumpHeight3, 0.2, 10), KB_F("jump_recharge", s_jumpRecharge, 0, 120),
    KB_F("air_speed", s_airSpeed, 0, 9), KB_I("leave_vault", s_leaveVault, 0, 1),
    KB_I("gun_damage", s_gunDamage, 1, 100000), KB_I("gun_durable", s_gunDurable, 0, 100000), KB_I("gun_ap", s_gunAp, 0, 10), KB_I("gun_magazine", s_gunMagazine, 1, 300), KB_I("gun_rpm", s_gunRpm, 60, 2000),
    KB_F("wisp_size", s_wispSize, 0.2, 4),
    KB_F("hp_mult", s_hpMult, 0.1, 10), KB_F("stamina_mult", s_staminaMult, 0.1, 20),
};
static __attribute__((unused)) void DefaultIni(FILE* f)
{
    fprintf(f, "; Nora %s. Keys: a letter, digit, F1-F24, Space, Mouse3, Mouse4 or Mouse5, with Shift+, Ctrl+ or Alt+ in front for a\n"
               "; combo (Shift+Q). The game still sees the keys too (Shift sprints, R reloads), so pick ones it leaves alone.\n"
               "key_s1 = %s\nkey_s2 = %s\nkey_s3 = %s\n"
               "; Void Step: her jump, and up to two more in the air. On Space (the game's vault), leave_vault 1 leaves a ledge right in\n"
               "; front of her to the game. Heights in m; the third jump takes a charge that fills in jump_recharge s; air_speed (m/s) is how\n"
               "; fast a jump in the air at least goes the way you hold.\n"
               "key_jump = %s\nleave_vault = %d\njump_height = %g\njump_height2 = %g\njump_height3 = %g\njump_recharge = %g\nair_speed = %g\n"
               "; Spirit Pursuit: the cooldown (from when the spirit is gone); how long it stays, its speed and how far from her it turns\n"
               "; back; within spirit_sight m of it enemies are marked for the squad, and it spits at the nearest it sees within\n"
               "; spirit_range m every spirit_every s, a small fireball that flies fire_speed m/s (spirit_damage over spirit_radius m: from\n"
               "; the next start of the game).\n"
               "s1_cooldown = %g\nspirit_seconds = %g\nspirit_speed = %g\nspirit_reach = %g\nspirit_sight = %g\nspirit_range = %g\nspirit_every = %g\nspirit_damage = %d\nspirit_radius = %g\nfire_speed = %g\n"
               "; Piercing Hex: the spirit throws a great fireball at what she aims at within hex_reach m, at hex_speed m/s, through walls. It\n"
               "; bursts within hex_touch m of an enemy for hex_damage and leaves a sphere of hex_radius m that burns for zone_seconds s:\n"
               "; zone_damage every zone_every s, and a slow (hex_slow: how strongly). hex_ap is the armour penetration of both (damage,\n"
               "; hex_ap and hex_radius: from the next start of the game).\n"
               "s2_cooldown = %g\nhex_reach = %g\nhex_speed = %g\nhex_touch = %g\nhex_radius = %g\nhex_slow = %g\nhex_damage = %d\nzone_seconds = %g\nzone_every = %g\nzone_damage = %d\nhex_ap = %d\n"
               "; Shadow Hunt: hunt_count spirits after the heaviest enemies within hunt_range m, for hunt_seconds s at hunt_speed m/s. Each\n"
               "; burst deals hunt_damage with armour penetration hunt_ap over hunt_radius m (from the next start of the game), and what it\n"
               "; reaches loses track of the squad for hunt_daze s. With too few enemies near, the rest wait hunt_wait s for more.\n"
               "s3_cooldown = %g\nhunt_count = %d\nhunt_range = %g\nhunt_speed = %g\nhunt_seconds = %g\nhunt_radius = %g\nhunt_daze = %g\nhunt_wait = %g\nhunt_damage = %d\nhunt_ap = %d\n"
               "; Yuhui, her submachine gun in the armory (from the next start of the game).\n"
               "gun_damage = %d\ngun_durable = %d\ngun_ap = %d\ngun_magazine = %d\ngun_rpm = %d\n"
               "; How big her spirits look.\nwisp_size = %g\n"
               "; Her body: times a Helldiver's health and sprint.\nhp_mult = %g\nstamina_mult = %g\n",
            VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label, s_keys[3].label[0] ? s_keys[3].label : "Space", s_leaveVault, (double)s_jumpHeight, (double)s_jumpHeight2, (double)s_jumpHeight3, (double)s_jumpRecharge, (double)s_airSpeed,
            (double)s_s1Cd, (double)s_spiritSeconds, (double)s_spiritSpeed, (double)s_spiritReach, (double)s_spiritSight, (double)s_spiritRange, (double)s_spiritEvery, s_spiritDamage, (double)s_spiritRadius, (double)s_fireSpeed,
            (double)s_s2Cd, (double)s_hexReach, (double)s_hexSpeed, (double)s_hexTouch, (double)s_hexRadius, (double)s_hexSlow, s_hexDamage, (double)s_zoneSeconds, (double)s_zoneEvery, s_zoneDamage, s_hexAp,
            (double)s_s3Cd, s_huntCount, (double)s_huntRange, (double)s_huntSpeed, (double)s_huntSeconds, (double)s_huntRadius, (double)s_huntDaze, (double)s_huntWait, s_huntDamage, s_huntAp,
            s_gunDamage, s_gunDurable, s_gunAp, s_gunMagazine, s_gunRpm, (double)s_wispSize, (double)s_hpMult, (double)s_staminaMult);
}

/* ---- state ---------------------------------------------------------------------------------------------------- */
static double g_cd[3];
static unsigned g_casts[3], g_shots, g_hunted;
#include "wisps.h"
#include "jump.h"
#include "skills.h"
#include "gun.h"

/* ---- the damage event: her blasts spare every Helldiver and friend, on a machine that plays another kit too -------------- */
static void OnHurt(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamagePreEvent* e = (HfDamagePreEvent*)(void*)info;
    HfDamageEvent* d = &e->damage;
    uint8_t t[24];
    if (g_inMission && !e->cancel && d->kind == 4 && d->amount && Descriptor(d->target, t) && (Quad(t) == AVATAR || FriendRes(Quad(t))) && NearOwnBlast(d->position)) { e->cancel = 1; g_spared++; return; }
    OnDamagePre(mod, info, user);
}
static void DamageTaken(HfDamagePreEvent* e, HfDamageEvent* d, uint32_t me)
{
    static unsigned told;
    if (!JumpSpares(d)) return;
    e->cancel = 1;
    if (told++ < 6) Log("Void Step: her landing spared her %d damage", d->amount);
}

/* ---- events ------------------------------------------------------------------------------------------------------ */
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR) { if (FoeKind(s->resource)) AddFoe(s->entity, s->resource); else if (FriendRes(s->resource)) PalAdd(s->entity); return; }
    DiverAdd(s->entity);
    if (!s->authority) return;
    g_spawnEntity[g_spawnNext % 8] = s->entity;
    g_spawnNet[g_spawnNext % 8] = s->network;
    g_spawnNext++;
    LearnNet();
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)info;
    DropFoe(k->victim);
    if (k->victim == g_lastTarget) g_lastTarget = 0;
}
static void OnPlayer(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (!p->local) return;
    JumpForget();
    if (info->kind != HF_ON_PLAYER_SPAWN) { g_alive = 0; return; }
    if (p->entity && p->entity != atomic_load(&g_avatar)) { atomic_store(&g_avatar, p->entity); g_avatarNet = 0; }
    g_alive = 1;
    LearnNet();
}
static void Reset(const char* why)
{
    int start = !strcmp(why, "mission start");
    if (start) KitDecide();
    if (g_casts[0] || g_casts[1] || g_casts[2] || g_jumps[0])
        Log("%s: casts %u / %u / %u; %u spirit shots, %u hunters burst, %u enemies lost track; %u blasts, %u hits on friends spared; jumps %u / %u / %u, %u landings",
            why, g_casts[0], g_casts[1], g_casts[2], g_shots, g_hunted, g_dazes, g_blasts, g_spared, g_jumps[0], g_jumps[1], g_jumps[2], g_lands);
    Body(start);
    memset(g_cd, 0, sizeof g_cd);
    memset(g_casts, 0, sizeof g_casts);
    memset(g_jumps, 0, sizeof g_jumps);
    g_shots = g_hunted = g_dazes = g_blasts = g_spared = g_lands = 0;
    g_lastTarget = 0;
    if (!start) { memset(g_diver, 0, sizeof g_diver); memset(g_pal, 0, sizeof g_pal); }
    SkillsForget();
    WispForget();
    JumpForget();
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
    WispInstall();
    JumpInstall();
    g_staminaOk = hf->code_matches(game + 0xA50E2D, "f3 42 0f 11 8c 11 54 78 54 00");
}

/* ---- for the HUD --------------------------------------------------------------------------------------------------- */
typedef struct NoraHud
{
    uint32_t version, in_mission;
    float cd[3], cd_max[3];            /* seconds left, full cooldowns */
    float spirit_left;                 /* the spirit's seconds */
    uint32_t bolt, hunters, hunt_waiting, jumps;
    float charge;                      /* the third jump's, 0 to 1 */
    uint32_t keys[3];
    char key_label[3][24];
} NoraHud;
static NoraHud g_hud = {1};
static float g_viewOut[6];
static volatile int g_viewOk;
static float g_markOut[48][5];         /* enemies a spirit shows: x, y, z, metres to her, health */
static volatile int g_nmark;
static void HudFrame(void)
{
    int n = 0, fp;
    float me[3];
    if (!PlayerPose(me, NULL)) me[0] = me[1] = me[2] = 0;
    for (int i = 0; i < g_nnear && n < 48; i++)
    {
        float q[3];
        int in = 0;
        for (int k = 0; k < g_nspots; k++) in |= Dist2(g_near[i].p, g_spots[k]) < s_spiritSight * s_spiritSight;
        if (!in || !Alive(g_near[i].e) || !TargetPos(g_near[i].e, 0, q)) continue;
        memcpy(g_markOut[n], q, 12);
        g_markOut[n][3] = sqrtf(Dist2(q, me));
        g_markOut[n++][4] = (float)g_near[i].hp;
    }
    g_nmark = n;
    g_viewOk = View(g_viewOut, g_viewOut + 3, &fp);
}
/* (whatever kit this player picked: a squadmate's spirit shows them too) */
HF_MOD_EXPORT int nora_marks(unsigned version, float* out, int max)
{
    if (version != 1 || !out || max <= 0 || !g_inMission) return 0;
    int n = g_nmark < max ? g_nmark : max;
    memcpy(out, g_markOut, (size_t)n * 20);
    return n;
}
HF_MOD_EXPORT int nora_view(unsigned version, float* out)
{
    if (version != 1 || !out || !g_viewOk || !g_inMission) return 0;
    memcpy(out, g_viewOut, 24);
    return 1;
}
HF_MOD_EXPORT NoraHud* nora_hud_state(void)
{
    float m[3] = {s_s1Cd, s_s2Cd, s_s3Cd};
    Wisp* s = Spirit();
    g_hud.in_mission = (uint32_t)(g_inMission && g_alive && kb_kit_on);
    for (int i = 0; i < 3; i++)
    {
        g_hud.cd[i] = (float)fmax(0, g_cd[i] - g_now);
        g_hud.cd_max[i] = m[i];
        g_hud.keys[i] = (uint32_t)s_keys[i].vk;
        memcpy(g_hud.key_label[i], s_keys[i].label, sizeof g_hud.key_label[i]);
    }
    g_hud.spirit_left = s ? (float)fmax(0, s->until - g_now) : 0;
    g_hud.bolt = Bolt() != NULL;
    g_hud.hunters = 0;
    for (int i = 0; i < WISPS; i++) g_hud.hunters += g_wisp[i].kind == W_HUNTER && g_wisp[i].mine;
    g_hud.hunt_waiting = (uint32_t)g_huntLeft;
    g_hud.jumps = (uint32_t)g_air.n;
    g_hud.charge = (float)g_charge;
    return &g_hud;
}
static atomic_int g_bindPress;
HF_MOD_EXPORT int nora_input(unsigned version, int skill)
{
    if (version != 1) return 0;
    if (skill >= 1 && skill <= 3) atomic_fetch_or(&g_bindPress, 1 << (skill - 1));
    return 1;
}
HF_MOD_EXPORT int nora_key(unsigned version, int skill, int* vk, int* mods)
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
    if (!(dt > 0 && dt < 1)) dt = 0;
    g_now += dt;
    int inMission = hf->game_state(self) == HF_STATE_MISSION;
    if (inMission != g_inMission) { Reset(inMission ? "mission start" : "mission end"); g_inMission = inMission; }
    if (!g_inMission) return;
    /* what every machine does for every player's spirits, whatever kit is picked here */
    for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind && !g_wisp[i].mine) WispFar(&g_wisp[i], dt);
    NearFrame();
    DazeFrame();
    if (!kb_kit_on) { WispDraw(); HudFrame(); return; }
    MyItems();
    static int prev[4];
    static unsigned long long fired[4];
    int focused = Focused(), presses = atomic_exchange(&g_bindPress, 0);
    int mods = focused ? ((GetAsyncKeyState(VK_SHIFT) & 0x8000) ? KM_SHIFT : 0) | ((GetAsyncKeyState(VK_CONTROL) & 0x8000) ? KM_CTRL : 0) |
                         ((GetAsyncKeyState(VK_MENU) & 0x8000) ? KM_ALT : 0) : 0;
    MaskFrame();
    if (g_alive) JumpFrame(dt);
    for (int i = 0; i < 4; i++)
    {
        if (!s_keys[i].vk) continue;
        int own = s_keys[i].vk == VK_SHIFT ? KM_SHIFT : s_keys[i].vk == VK_CONTROL ? KM_CTRL : s_keys[i].vk == VK_MENU ? KM_ALT : 0;
        /* (the jump works while she sprints: Shift held with it is no other key) */
        int held = i == 3 && !(s_keys[i].mods & KM_SHIFT) ? mods & ~KM_SHIFT : mods;
        int down = focused && (GetAsyncKeyState(s_keys[i].vk) & 0x8000) != 0 && (held & ~own) == s_keys[i].mods;
        int press = (down && !prev[i]) || (presses >> i & 1);
        prev[i] = down;
        if (!press || GetTickCount64() - fired[i] <= (i == 3 ? 120u : 300u) || !g_alive || !atomic_load(&g_avatar)) continue;
        fired[i] = GetTickCount64();
        if (i == 0) SpiritKey();
        else if (i == 1) HexKey();
        else if (i == 2) HuntKey();
        else Jump();
    }
    SkillsFrame(dt);
    RetryFrame();
    WispDraw();
    HudFrame();
    atomic_exchange(&g_ownStopped, 0);
    atomic_exchange(&g_kdStopped, 0);
}

/* ---- options ------------------------------------------------------------------------------------------------------- */
static const KbOption kOptions[] = {
    {"s1_cooldown", &s_s1Cd, NULL}, {"spirit_seconds", &s_spiritSeconds, NULL}, {"spirit_every", &s_spiritEvery, NULL}, {"spirit_sight", &s_spiritSight, NULL},
    {"s2_cooldown", &s_s2Cd, NULL}, {"hex_reach", &s_hexReach, NULL}, {"zone_seconds", &s_zoneSeconds, NULL},
    {"s3_cooldown", &s_s3Cd, NULL}, {"hunt_count", NULL, &s_huntCount}, {"hunt_daze", &s_huntDaze, NULL},
    {"jump_height", &s_jumpHeight, NULL}, {"jump_height3", &s_jumpHeight3, NULL}, {"jump_recharge", &s_jumpRecharge, NULL},
    {"hp_mult", &s_hpMult, NULL}, {"stamina_mult", &s_staminaMult, NULL},
};
HF_MOD_EXPORT int nora_option_get(const char* name, double* out) { return OptionGet(name, out); }
HF_MOD_EXPORT int nora_option_set(const char* name, double value) { return OptionSet(name, value); }

#include "kit_options.h"   /* kOpRows: the options screen's rows (kitbase/kb_options.h) */
#include "kit_icon.h"      /* kOpIcon, KB_OP_ACCENT */
static const KbOpSkill kSkills[] = {
    {0, "SPIRIT PURSUIT", "A spirit glides straight ahead for {spirit_seconds} s and bounces off walls and steep ground. Enemies within {spirit_sight} m of it are "
        "marked for the squad, and it spits a small fireball at the nearest one every {spirit_every} s. Press again to turn it. Cooldown {s1_cooldown} s once it is gone.", NULL},
    {1, "PIERCING HEX", "The spirit throws a great fireball at what she aims at, through walls; without a spirit she throws it herself. It bursts on an "
        "enemy, at the end of its way, or at her key, and leaves a sphere that burns and slows for {zone_seconds} s. Cooldown {s2_cooldown} s.", NULL},
    {2, "SHADOW HUNT", "Up to {hunt_count} spirits go after the heaviest enemies within {hunt_range} m and burst on them. What a burst reaches loses track "
        "of the squad for {hunt_daze} s. With too few enemies near, the rest wait for more. Cooldown {s3_cooldown} s.", NULL},
    {3, "VOID STEP", "She jumps, and up to twice more in the air, the way you hold. The third jump takes a charge that fills in {jump_recharge} s. Her "
        "own landings do not hurt her.", NULL},
};
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    s_hpMult = 1;
    s_staminaMult = 1;
    s_hellbomb = 0;
    RosterJoin("nora", "Nora");
    KbActInit();   /* co-op: a joiner's blasts and statuses are asked of the host */
    KbMsgOn(MSG_WISP, "wisp", sizeof(MsgWisp), sizeof(MsgWisp), WispMessage);
    KbMsgOn(MSG_BURST, "burst", sizeof(MsgBurst), sizeof(MsgBurst), BurstMessage);
    KbMsgOn(MSG_DAZE, "daze", sizeof(MsgDaze), sizeof(MsgDaze), DazeMessage);
    kb_ini = "nora.ini";
    kb_key_names[0] = "key_s1";
    kb_key_names[1] = "key_s2";
    kb_key_names[2] = "key_s3";
    kb_key_names[3] = "key_jump";
    ParseKey("Space", &s_keys[3]);
    KB_SETTINGS(kSettings);
    KB_OPTIONS(kOptions);
    kb_damage_taken = DamageTaken;
    if (!api || api->version < 13 || api->size < offsetof(HfApi, code_matches) + sizeof api->code_matches) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    LoadSettings();
    kb_op_skills = kSkills;
    kb_op_nskills = (int)(sizeof kSkills / sizeof kSkills[0]);
    kb_op_role = "Strinova. A sorceress of the Scissors: her spirits find the enemy, pass through walls and hunt the heaviest down.";
    kb_op_portrait = kOpIcon;
    kb_op_portrait_size = KB_OP_ICON;
    KbOptionsStart(api, mod, "nora", "Nora", VERSION, kOpRows, (int)(sizeof kOpRows / sizeof kOpRows[0]), kOpIcon, KB_OP_ICON, KB_OP_ACCENT, -1);
    api->log(mod, "Nora %s: keys %s / %s / %s (Spirit Pursuit, Piercing Hex, Shadow Hunt), jump %s", VERSION, s_keys[0].label, s_keys[1].label, s_keys[2].label, s_keys[3].label);
    if (s_badKey) api->log(mod, "nora.ini: a key could not be read (bits %d: s1, s2, s3, jump); its default stays", s_badKey);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    GunAdd(api, mod);
    BlastsAdd(api, mod);
    int ok = api->subscribe(mod, HF_ON_DAMAGE_PRE, OnHurt, NULL, 0) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnPlayer, NULL, 0) &&
             api->subscribe(mod, HF_ON_PLAYER_DOWN, OnPlayer, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) &&
             api->on_game_thread(mod, Tick, NULL);
    if (!ok) api->log(mod, "events or the game thread are unavailable: Nora stays off");
    return 0;
}
