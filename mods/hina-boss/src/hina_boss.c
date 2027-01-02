/* Hina Boss (yui.hina-boss): Sorasaki Hina as a boss, on a planet of her own.
 *
 * What is where:
 *   config.h   the numbers of hina-boss.ini          players.h  every Helldiver in the lobby
 *   net.h      what the lobby's copies tell each other: read it first for co-op
 *   guard.h    what the game may not do to her        volley.h   her rounds, played alike on every machine
 *   gun.h      the gun in her hands                   flight.h   how she moves
 *   sound.h    its sounds
 *   parts.h    her head, body and limbs: what a hit is worth
 *   fight.h    the fight itself (the host's)          lobby.h    her state shared and followed
 *   planet.h   Gehenna, and when she comes            reward.h   what a win pays      bar.h  her health
 *
 * She is the SEAF trooper's records on her own model, with the Watcher's flying movement; none of the trooper's AI or
 * animations run. Her model is the Hina Boss Model pack: without it she does not come. */
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"
#include "hellforge_net.h"

#define VERSION "0.1.21"
#define BUILD "25480438"
#include "kitbase/kb_core.h"
#include "kitbase/kb_player.h"
#include "kitbase/kb_friends.h"
#include "kitbase/kb_world.h"
#include "kitbase/kb_spawn.h"
#include "kitbase/kb_offhand.h"

#define TROOPER UINT64_C(0x75F7E96AF7DCD303)   /* cha_battlefront_seaf, the SEAF trooper */
#define HINA_UNIT "yui/hina-boss/hina"
/* The Illuminate's side, who are never on her planet: the bots, the SEAF and the players' sentries fight her, and the game's
 * own seekers take her. On 16, which no one is on, she was free for all too, but the game's eyes pass over that one side. */
#define HER_SIDE 8u
#define HER_SIZE 2u    /* as a Devastator's: what every lock-on weapon takes */
static const HfSet kHealthSet[] = {{HF_FIELD(Health, health), HF_I32(2000)}, {0}};
/* Every component of the trooper, one by one, and no base: the character kits take a copy of a SEAF for a friend, and so
 * would neither hit her nor count her as an enemy. 318, how it moves, is the flying Watcher's; 125, being pinged (up to
 * 300 m), is the War Strider's: a SEAF has none. */
#define P(n) {"#" #n, TROOPER}
static const HfEntityPart kParts[] = {
    P(3), P(12), P(23), P(50), P(52), P(59), P(77), P(88), P(89), P(90),
    P(104), P(107), P(121), P(122), P(129), P(137), P(146), P(152), P(158), P(159),
    P(181), P(189), P(191), P(192), P(198), P(207), P(218), P(220), P(224), P(230),
    P(234), P(235), P(241), P(244), P(257), P(262), P(263), P(273), P(275), P(280),
    P(282), P(284), P(287), P(290), P(302), P(303), P(307), P(310), P(311), P(322),
    {"#318", HF_ENTITY_WATCHER}, {"#125", HF_ENTITY_WAR_STRIDER}, {0}};
#undef P
static const HfEntityDef kHina = {.size = sizeof(HfEntityDef), .name = "yui/hina-boss/hina_flying", .unit = HINA_UNIT, .behaviour_id = 22u, .parts = kParts, .set = kHealthSet};
static HfRef g_res;

/* her, on every machine: entity 0 while she is not here; fight: this fight's number, the same for the whole lobby */
static struct { uint32_t entity, unit, fight; double check, since; } g_boss;
static uint32_t g_target;            /* whom she aims at */
static int g_canLead;
static struct { int due; double until; float at[3]; } g_come;
#include "parts.h"
/* the fight, on the machine that leads; phase 0: none */
static struct
{
    int phase, step, firing, moved, ntodo, nextTodo, skyDue, skyShots, ambushNext, gone, asked, thrown;
    float hp, shield, limb[LIMBS], lost, byPlayers, skyTo[3], dash[2], tiredFor;
    double since, last, hurtAt, retarget, dodgeUntil, dodgeReady, ishReady, skyReady, skyAt, askedAt, smokeReady, llReady, llUntil, skipUntil;
    uint32_t todo[32], skip, victim, hits;   /* hits: players', since her last dodge */
    unsigned dodges, dodged, bursts, sweeps, ishes, skies, landed, blinks, ambushes, lls;
    int out;                  /* beaten, and gone in her smoke */
    float leapFrom, leapTo;
} g_fight;
#include "config.h"
#include "players.h"
#include "net.h"
#include "guard.h"
#include "volley.h"
#include "den.h"
#include "flight.h"
#include "fight.h"
#include "reward.h"
#include "lobby.h"
#include "bar.h"

/* ---- sides ---- */
typedef void (*SetMaskFn)(void* unused, uint32_t entity, uint32_t mask);
typedef void (*SyncFn)(void* unused, uint32_t entity);
static SetMaskFn g_setMask;
static SyncFn g_syncPerceiver;
static int MaskOf(uint32_t e, uint32_t* mask)
{
    uintptr_t fm = Pointer(game + 0x3326CB8), masks = fm ? Pointer(fm + 0x12078) : 0;
    uint32_t i;
    return masks && Lookup(fm + 0x12050, e, 1u << 20, &i) && i <= 1u << 20 && ReadAt(masks + 4u * i, mask, 4);
}
static void SetSide(uint32_t e, uint32_t mask)
{
    uintptr_t pm = Pointer(game + 0x3326548);
    uint32_t was, i;
    if (!g_setMask || !MaskOf(e, &was)) return;
    g_setMask(NULL, e, mask);
    if (g_syncPerceiver && pm && Lookup(pm + 0x30, e, 1u << 16, &i)) g_syncPerceiver(NULL, e);
}
/* Her size class, in her own health record (+0x28: 0 a soldier's, 1 to 3 the bigger enemies'). Lock-on weapons only take
 * sizes they list, and the trooper's 0 is on none of them. Beaten she is nobody's target: 0 again. On every machine: each
 * player's weapon looks for its targets there. */
static void SetSize(const uint8_t* d, uint32_t size)
{
    HfFn_HealthSettings of = hf_fn_HealthSettings(self);
    uint8_t* mine = of ? (uint8_t*)of((void*)d) : NULL;
    uint8_t troopers[24] = {0};   /* entity 0, none: its type's record */
    uint32_t was;
    if (!mine || !ReadAt((uintptr_t)mine + 0x28, &was, 4) || was == size || was > 3) return;
    memcpy(troopers, &(uint64_t){TROOPER}, 8);
    if (of(troopers) == mine) { static int said; if (!said) Log("weapons cannot lock on to her: her health record is the trooper's"); said = 1; return; }
    memcpy(mine + 0x28, &size, 4);
    Log("her size class %u -> %u", was, size);
}

/* ---- she comes and goes (the machine that leads) ---- */
static int CanCome(void)
{
    if (!g_canLead || !g_res || !s_move) { Log("she cannot come: part of the game's code is not the reviewed one"); return 0; }
    if (!KbUnitLoaded(hf->resource_hash(HINA_UNIT))) { Log("she cannot come: her model is not loaded (is the Hina Boss Model pack on?)"); return 0; }
    return 1;
}
static int Come(void)
{
    float p[3], f[2];
    uint32_t e = atomic_load(&g_avatar);
    if (g_boss.entity || g_come.due || !g_lead || !CanCome()) return 0;
    if (!Alive(e) || !PosOf(e, p)) { float any[3] = {0}; e = AnyPlayer(any, 1e5f, 1); if (!PosOf(e, p)) return 0; }
    if (!Facing(e, f)) { f[0] = 1; f[1] = 0; }
    g_come.at[0] = p[0] + f[0] * 20; g_come.at[1] = p[1] + f[1] * 20; g_come.at[2] = p[2] + 1;
    g_come.due = 1;
    g_come.until = g_now + 6;
    return 1;
}
static void ComeFrame(void)
{
    if (!g_come.due) return;
    int r = KbLoadFor(g_res);
    if (r == HF_PACKAGE_LOADING && g_now < g_come.until) return;
    g_come.due = 0;
    if (r != HF_PACKAGE_RESIDENT) { Log("she cannot come: the trooper's package did not load (%d)", r); return; }
    uint32_t e = KbSpawnEntity(g_res, g_come.at, "Hina");
    if (!e) return;
    FlyStop();
    memset(&g_boss, 0, sizeof g_boss);
    memset(&g_volley, 0, sizeof g_volley);
    g_boss.entity = e;
    g_boss.unit = UnitOf(e);
    g_boss.fight = (GetTickCount() ^ (uint32_t)(uintptr_t)&g_boss) | 1u;
    g_boss.since = g_now;
    g_target = 0;
    g_paid = 0;
    FightStart();
    if (g_den.on) FightStep(F_WAIT);
    SetSide(e, HER_SIDE);
    Log("she comes: entity %u, network %u, at %.1f %.1f %.1f, %d player(s), %s", e, NetOf(e), (double)g_come.at[0], (double)g_come.at[1], (double)g_come.at[2], g_players, g_lobby ? "shared with the lobby" : "solo");
}
static void Leave(const char* why)
{
    if (!g_boss.entity) return;
    Log("she leaves (%s) after %.0f s; %u rounds fired, %u refused; %u messages, %u not sent", why, g_now - g_boss.since, g_volley.fired, g_volley.refused, g_netSent, g_netLost);
    Log("her spots: %u looked for, %u times none with a clear line; %u times she fired at cover; %u shots heard", g_spots.asked, g_spots.blind, g_spots.hidden, g_gunFx.heard);
    memset(&g_spots, 0, sizeof g_spots);
    KbRemoveEntity(g_boss.entity, g_res);
    FlyStop();
    memset(&g_boss, 0, sizeof g_boss);
    memset(&g_fight, 0, sizeof g_fight);
    memset(&g_volley, 0, sizeof g_volley);
    g_target = 0;
}
static void SheFrame(void)
{
    uint8_t d[24];
    uint32_t m = 0;
    if (!g_boss.entity) return;
    if (!Descriptor(g_boss.entity, d) || Quad(d) != g_res) { g_boss.entity = 0; Log("she is gone from the world"); FlyStop(); memset(&g_fight, 0, sizeof g_fight); g_volley.left = 0; return; }
    g_boss.unit = Word(d + 12);
    uint32_t side = g_fight.step == F_WON ? 0 : HER_SIDE;   /* beaten she is on no side, so nobody shoots at her */
    if (g_now >= g_boss.check) { g_boss.check = g_now + 0.5; if (MaskOf(g_boss.entity, &m) && m != side) SetSide(g_boss.entity, side); SetSize(d, side ? HER_SIZE : 0); }
    LeadFrame();
    FightHealth();
}
/* For the Gehenna Dungeon, on its host, every frame of its mission: she is at `spot`, facing north, and keeps to `box`
 * (x0 y0 x1 y1); wake: a Helldiver is in there. Says -1 she cannot come, 0 not there yet, 1 waiting, 2 fighting, 3 beaten */
HF_MOD_EXPORT int hina_boss_den(const float* spot, const float* box, int wake)
{
    if (!game || !g_inMission || !g_lead) return 0;
    g_den.on = 1;
    memcpy(g_den.spot, spot, sizeof g_den.spot);
    memcpy(g_den.box, box, sizeof g_den.box);
    memcpy(g_den.row, g_denRow, sizeof g_den.row);
    g_den.rows = g_denRowN;
    if (g_fight.step == F_WON && g_boss.entity) return 2;   /* till she is gone */
    if (g_den.won) return 3;
    if (!g_boss.entity)
    {
        if (g_come.due || g_now < g_den.next) return 0;
        if (g_den.tries >= 8) return -1;
        g_den.tries++;
        g_den.next = g_now + 4;
        if (!CanCome()) return 0;
        memcpy(g_come.at, spot, sizeof g_come.at);
        g_come.due = 1;
        g_come.until = g_now + 6;
        return 0;
    }
    if (g_fight.step != F_WAIT) return 2;
    if (wake) FightWake("a Helldiver came in");
    return 1;
}
/* The hall's rows of columns, 6 numbers each: the line's x, the first arch's middle and the step to the next (y), how many, how
 * far off an arch's middle she may pass, how far off the line that counts. Called once, before hina_boss_den */
HF_MOD_EXPORT int hina_boss_den_rows(const float (*rows)[6], int n)
{
    if (!rows || n < 0 || n > 4) return 0;
    g_denRowN = n;
    for (int i = 0; i < n; i++) g_denRow[i] = (DenRow){rows[i][0], rows[i][1], rows[i][2], rows[i][4], rows[i][5], (int)rows[i][3]};
    return 1;
}
#include "planet.h"

/* ---- events ---- */
/* The way the hit now being dealt was going, and the part it met (EatDetour reads them from the game's event; HfDamageEvent
 * has neither) */
static struct { float at[3], way[3]; int part; } g_hitWay;
/* A round that goes through her reports each part of her it passes: the Orbital Railcannon's six, 10,000 each. Her body, her
 * head and her broken limbs share one health, so there one round is one hit: only what a part takes over the most so far counts. Same dealer, same frame, same line: a shotgun's pellets
 * each have a line of their own. */
static float OnceARound(const HfDamageEvent* d, float amount)
{
    static struct { double when; uint32_t dealer; float at[3], way[3], most; unsigned parts; } last[16];
    static unsigned next;
    if ((d->kind != 0 && d->kind != 3) || amount <= 0 || memcmp(g_hitWay.at, d->position, sizeof g_hitWay.at)) return amount;
    for (int i = 0; i < 16; i++)
    {
        float v[3], along = 0, off = 0, same = 0;
        if (last[i].when != g_now || last[i].dealer != d->dealer) continue;
        for (int k = 0; k < 3; k++) { v[k] = d->position[k] - last[i].at[k]; along += v[k] * g_hitWay.way[k]; same += last[i].way[k] * g_hitWay.way[k]; }
        for (int k = 0; k < 3; k++) { float s = v[k] - along * g_hitWay.way[k]; off += s * s; }
        if (same < 0.999999f || off > 0.03f * 0.03f) continue;
        float more = fmaxf(0, amount - last[i].most);
        last[i].most += more;
        if (++last[i].parts == 2 && amount >= 1000) Log("a round of %.0f goes through her: counted once", (double)last[i].most);
        return more;
    }
    unsigned n = next++ & 15;
    last[n].when = g_now; last[n].dealer = d->dealer; last[n].most = amount; last[n].parts = 1;
    memcpy(last[n].at, d->position, sizeof last[n].at);
    memcpy(last[n].way, g_hitWay.way, sizeof last[n].way);
    return amount;
}
/* has it eyes of its own: a sentry, a guard dog, a seeker. A Helldiver and what they hold have none */
static int HasEyes(uint32_t e)
{
    uintptr_t pm = Pointer(game + 0x3326548);
    uint32_t i;
    return pm && Lookup(pm + 0x30, e, 1u << 16, &i);
}
static int Broken(int limb) { return g_lead ? g_fight.limb[limb] <= 0 : (g_state.broken >> limb) & 1; }
static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    HfDamageEvent* d = &((HfDamagePreEvent*)info)->damage;
    if (!g_boss.entity) return;
    uint32_t me = atomic_load(&g_avatar), dealer = EntityOfNet(d->dealer), owner = EntityOfNet(d->owner);
    int hers = dealer == g_boss.entity || owner == g_boss.entity;
    if (d->target != g_boss.entity) { if (hers) d->amount = (int32_t)RoundHurts(d->target, (float)d->amount); return; }
    /* on her: each machine counts its own player's hits, and the one that leads the enemies' too (net.h) */
    NetHit h = {0};
    int here = !memcmp(g_hitWay.at, d->position, sizeof g_hitWay.at), part = here ? g_hitWay.part : PART_BODY;
    float amount = fmaxf(0, (float)d->amount);
    d->amount = 0;
    if (hers) return;
    if (d->kind != 0 && d->kind != 3) part = PART_BODY;
    static uint32_t fight, seen;   /* the first hit on each part, a line each */
    if (fight != g_boss.fight) { fight = g_boss.fight; seen = 0; }
    if (!(seen >> (part + 2) & 1)) { seen |= 1u << (part + 2); Log("first hit on her %s: %.0f", part == PART_BODY ? "body" : part == PART_HEAD ? "head" : kLimb[part], (double)amount); }
    if (part >= 0 && !Broken(part)) h.limb[part] = amount;
    else h.body = OnceARound(d, part == PART_HEAD ? amount + c_headBonus * fminf(amount, (float)c_headHealth) : amount);
    int mine = (me && (dealer == me || owner == me || Mine(d->dealer))) || (d->creditor && d->creditor == MyPeer());
    if (mine && HitAny(&h))
    {
        static double at;
        uint32_t hit = d->kind != 2 && g_now != at && !HasEyes(dealer);   /* one a frame: a shotgun's pellets are one hit. Burning (2) is none, nor is a sentry's: under one she would dodge without end */
        if (hit) at = g_now;
        h.hits = hit;
        if (g_lead) FightHurt(&h, 1);
        else { g_hitOut.body += h.body; for (int i = 0; i < LIMBS; i++) g_hitOut.limb[i] += h.limb[i]; g_hitOut.hits += hit; }
    }
    else if (!mine && g_lead && !d->creditor && !AvatarEntity(owner)) FightHurt(&h, 0);
}
/* A hit on her that names no player shows no hit marker: this machine's player gets the credit for theirs */
static HfFn_ConsumeDamageEvent s_eat;
static uint64_t EatDetour(void* sys, uint8_t* ev, uint64_t r8, uint64_t r9, uint64_t s5, uint64_t s6)
{
    uint32_t* e = (uint32_t*)ev;
    uint32_t me = atomic_load(&g_avatar);
    if (g_boss.entity && e[0] == g_boss.entity) { memcpy(g_hitWay.at, ev + 0x50, 12); memcpy(g_hitWay.way, ev + 0x44, 12); g_hitWay.part = PartNamed(PieceName(e[3])); }
    if (g_boss.entity && me && e[0] == g_boss.entity && !e[6] && !e[7] && (EntityOfNet(e[5]) == me || EntityOfNet(e[4]) == me || Mine(e[4])))
    {
        uint64_t peer = MyPeer();
        if (peer) memcpy(e + 6, &peer, 8);
    }
    return s_eat(sys, ev, r8, r9, s5, s6);
}
static void OnKill(HfMod* mod, const HfEventInfo* info, void* user) { DropFoe(((const HfKillEvent*)info)->victim); }
static void OnSpawn(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)info;
    if (s->resource != AVATAR && s->resource != g_res && FoeKind(s->resource)) AddFoe(s->entity, s->resource);
}

/* ---- the frame ---- */
static void Keys(void)
{
    static int come, done;
    int front = Focused(), mods = front && c_testKeys && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000);
    int h = mods && (GetAsyncKeyState('H') & 0x8000), o = mods && (GetAsyncKeyState('O') & 0x8000);
    if (h && !come) { if (g_boss.entity && g_lead) Leave("test key"); else Come(); }
    if (o && !done) g_planetSkip = 1;
    come = h; done = o;
}
static void Forget(void)   /* the mission is over: the world and all in it went with it */
{
    if (g_boss.fight) Log("the mission ended with her in it");
    FlyStop();
    HeldForget();
    memset(&g_boss, 0, sizeof g_boss);
    memset(&g_fight, 0, sizeof g_fight);
    memset(&g_volley, 0, sizeof g_volley);
    memset(&g_follow, 0, sizeof g_follow);
    memset(&g_state, 0, sizeof g_state);
    memset(&g_come, 0, sizeof g_come);
    memset(&g_den, 0, sizeof g_den);
    memset(g_foe, 0, sizeof g_foe);
    g_smoke.due = g_roundIn = 0;
    g_target = 0;
    memset(&g_hitOut, 0, sizeof g_hitOut);
}
static void Tick(HfMod* mod, float dt, void* user)
{
    uintptr_t pool;
    uint8_t running = 0;
    int was = g_inMission, led = g_lead;
    g_now += dt;
    if (!game) return;
    uint32_t role = Role();
    g_lead = role != HF_SESSION_JOINER;
    g_lobby = role != HF_SESSION_SOLO;
    pool = Pointer(game + 0x347CEA8);
    g_inMission = pool && ReadAt(pool + 0x28, &running, 1) && running == 1;
    GuardFrame();
    if (g_inMission) PlayersFrame();
    else if (was) Forget();
    if (g_inMission && g_lead && !led) Adopt();
    PlanetFrame();
    if (g_inMission)
    {
        Keys();
        if (g_lead)
        {
            ComeFrame();
            SheFrame();
            if (g_fight.step == F_WON && g_boss.entity && (g_fight.out || g_now - g_fight.since > 4)) Leave("beaten");
        }
        else FollowFrame();
        RoundFrame();
        VolleyFrame();
        SmokeFrame();
        HeldFrame(dt);
    }
    if (g_lead) ShareFrame();
    BarFrame();
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    uintptr_t g = hf->module_base("game.dll", &gs), x = hf->module_base("helldivers2.exe", &xs);
    if (!g || !x || gs != 74727424u || xs != 60719104u) { Log("OFF: not build " BUILD); return; }
    game = g;
    exe = x;
    KbWorldInstall();
    KbOffInstall();
    KbSpawnInstall();
    g_canLead = GuardInstall();
    FlyInstall();
    ThrowInstall();
    if (hf->code_matches(game + 0x8D61C0, "41 56 48 83 ec 20 3b 15 ?? ?? ?? ?? 45 8b f0 4c 8b 15 e2 0a a5 02")) g_setMask = (SetMaskFn)(game + 0x8D61C0);
    if (hf->code_matches(game + 0x886070, "48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18 48 89 7c 24 20 41 56 41 57 44 8b 05 ?? ?? ?? ?? 45 33 d2 48 8b 1d af 04 aa 02")) g_syncPerceiver = (SyncFn)(game + 0x886070);
    if (!KbRewardInit("hinaBossReward")) Log("rewards: OFF (the mission report could not be hooked)");
    PlanetInstall();
    Log("ready: %s, planet %s", g_canLead ? "she can come" : "she CANNOT come", s_planetParse ? c_planetName : "off");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 17 || api->size < offsetof(HfApi, rpc_send) + sizeof api->rpc_send || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    Log("Hina Boss " VERSION);
    ConfigRead();
    g_res = api->register_entity(mod, &kHina);
    if (!g_res) Log("her entity was refused");
    PlanetInit(api, mod);
    RoundInit(api, mod);
    BarInit(api, mod);
    if (hf_hook_StartAbility(mod, (HfFn_StartAbility)StartDetour, (HfFn_StartAbility*)&s_start, 0)) Log("her flinches: OFF (StartAbility was refused)");
    if (hf_hook_ApplyStatus(mod, StatusDetour, &s_status, 0)) Log("her stuns: OFF (ApplyStatus was refused)");
    if (hf_hook_SetLifeState(mod, LifeDetour, &s_life, 0)) Log("her downing: OFF (SetLifeState was refused)");
    if (hf_hook_MoveObject(mod, MoveDetour, &s_move, 0)) { s_move = NULL; Log("her flight: OFF (MoveObject was refused)"); }
    if (hf_hook_ConsumeDamageEvent(mod, EatDetour, &s_eat, 0)) Log("hit markers on her: OFF");
    int ok = !api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL) && !api->on(mod, HF_EVENT_PROJECTILES_READY, RoundRows, NULL) && api->subscribe(mod, HF_ON_KILL, OnKill, NULL, 0) &&
             api->subscribe(mod, HF_ON_SPAWN, OnSpawn, NULL, 0) && api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) && api->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 0) &&
             api->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) && api->on_game_thread(mod, Tick, NULL);
    if (!ok) Log("events or the game thread are unavailable");
    return 0;
}
