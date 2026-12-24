/* Yui's boss fight (3.0.0; docs/hina-boss-design.md): her health, shield and phases, and what she does in them.
 * Phase 1 is whole. Phase 2 opens with Skybound and uses it again up close; phase 3 opens
 * with Ishbosheth and repeats it. Both play phase 1's burst between. */
static int c_fight = 1, c_passes = 3, c_enemies = 16, c_shots = 5, c_ap = 10, c_damage = 90, c_durable = 53;
static float c_hp = 40000, c_shield = 40000, c_rate = 300, c_wait = 300, c_share = 1, c_at2 = 90, c_at3 = 50, c_win = 25, c_rpm = 1200, c_speed = 200,
             c_drop = 14, c_arc = 30, c_sweepS = 1.2f, c_spread = 2, c_idle = 10, c_far = 8, c_dash = 26, c_rest, c_ishS = 10, c_ishCd = 30, c_ishCone = 30, c_ishRate = 10, c_ishHealth = 20, c_ishDamage = 572, c_ishFollow = 3,
             c_skyRange = 4, c_skyCd = 15, c_skySpeed = 14, c_skyChase = 4, c_skyWind = 0.35f, c_skyReach = 3, c_skyUp = 13, c_skyHealth = 20, c_skyLeast = 25,
             c_skyWait = 10, c_spraySpread = 4, c_tired0 = 4, c_tired1 = 8,
             c_smokeCd = 20, c_hide = 1, c_behind = 7, c_pause = 0.8f, c_prone = 0.75f, c_ambush = 14, c_llCd = 60, c_llBuff = 0.21f, c_llS = 16;
static int c_skyShots = 3, c_spray = 250, c_blinkShots = 20;
#include "reward.h"
/* her planet (planet.h) */
static int c_planet = 1, c_planetIndex = 264, c_planetOwner = 3, c_planetSeed = 1;
static float c_planetX = -0.39f, c_planetY = -0.65f, c_planetWait = 8;
static char c_planetName[48] = "GEHENNA";
static const struct { const char* name; float* f; int* i; float lo, hi; } kConfig[] = {
    {"planet", NULL, &c_planet, 0, 1}, {"planet_index", NULL, &c_planetIndex, 1, 500}, {"planet_seed", NULL, &c_planetSeed, 0, 999999}, {"planet_owner", NULL, &c_planetOwner, 2, 4}, {"planet_x", &c_planetX, NULL, -1, 1},
    {"planet_y", &c_planetY, NULL, -1, 1}, {"planet_wait", &c_planetWait, NULL, 0, 120},
    {"fight", NULL, &c_fight, 0, 1}, {"boss_hp", &c_hp, NULL, 100, 1e7f}, {"boss_shield", &c_shield, NULL, 0, 1e7f}, {"shield_rate", &c_rate, NULL, 0, 1e6f},
    {"shield_wait", &c_wait, NULL, 0, 3600}, {"enemy_share", &c_share, NULL, 0, 1}, {"phase2_at", &c_at2, NULL, 0, 100}, {"phase3_at", &c_at3, NULL, 0, 100},
    {"win_at", &c_win, NULL, 0, 99}, {"gun_damage", NULL, &c_damage, 0, 5000}, {"gun_durable", NULL, &c_durable, 0, 5000}, {"gun_ap", NULL, &c_ap, 0, 10},
    {"gun_rpm", &c_rpm, NULL, 60, 6000}, {"gun_speed", &c_speed, NULL, 10, 2000}, {"drop_from", &c_drop, NULL, 0, 60}, {"sweep_passes", NULL, &c_passes, 1, 10},
    {"sweep_arc", &c_arc, NULL, 1, 180}, {"sweep_seconds", &c_sweepS, NULL, 0.2f, 10}, {"sweep_enemies", NULL, &c_enemies, 0, 16}, {"burst_shots", NULL, &c_shots, 1, 200},
    {"burst_spread", &c_spread, NULL, 0, 45}, {"burst_idle", &c_idle, NULL, 0, 120}, {"dodge_far", &c_far, NULL, 1, 30}, {"dodge_speed", &c_dash, NULL, 5, 60},
    {"dodge_rest", &c_rest, NULL, 0, 60}, {"ish_seconds", &c_ishS, NULL, 1, 30}, {"ish_cooldown", &c_ishCd, NULL, 0, 600}, {"ish_cone", &c_ishCone, NULL, 1, 90},
    {"ish_rate", &c_ishRate, NULL, 1, 20}, {"ish_health", &c_ishHealth, NULL, 0, 100}, {"ish_damage", &c_ishDamage, NULL, 0, 10000}, {"ish_follow", &c_ishFollow, NULL, 0, 30},
    {"sky_range", &c_skyRange, NULL, 0, 30}, {"sky_cooldown", &c_skyCd, NULL, 0, 600}, {"sky_speed", &c_skySpeed, NULL, 1, 60}, {"sky_chase", &c_skyChase, NULL, 0.5f, 20},
    {"sky_windup", &c_skyWind, NULL, 0, 3}, {"sky_reach", &c_skyReach, NULL, 1, 10}, {"sky_up", &c_skyUp, NULL, 1, 40}, {"sky_shots", NULL, &c_skyShots, 0, 20},
    {"sky_health", &c_skyHealth, NULL, 0, 100}, {"sky_least", &c_skyLeast, NULL, 0, 10000}, {"sky_wait", &c_skyWait, NULL, 0, 60}, {"spray_shots", NULL, &c_spray, 1, 2000},
    {"smoke_cooldown", &c_smokeCd, NULL, 0, 600}, {"smoke_hide", &c_hide, NULL, 0, 10}, {"blink_behind", &c_behind, NULL, 2, 30}, {"blink_pause", &c_pause, NULL, 0, 5},
    {"blink_shots", NULL, &c_blinkShots, 1, 500}, {"prone_head", &c_prone, NULL, 0, 2}, {"ambush_from", &c_ambush, NULL, 3, 40},
    {"ll_cooldown", &c_llCd, NULL, 0, 600}, {"ll_buff", &c_llBuff, NULL, 0, 5}, {"ll_seconds", &c_llS, NULL, 0, 120},
    {"reward_requisition", NULL, &c_payReq, 0, 50000}, {"reward_common", NULL, &c_payCommon, 0, 500}, {"reward_rare", NULL, &c_payRare, 0, 250}, {"reward_super", NULL, &c_paySuper, 0, 100}, {"reward_medals", NULL, &c_payMedals, 0, 250}, {"reward_piles", NULL, &c_payPiles, 0, 40}, {"reward_mod", NULL, &c_payMod, 0, 1},
    {"spray_spread", &c_spraySpread, NULL, 0, 45}, {"tired_least", &c_tired0, NULL, 0, 60}, {"tired_most", &c_tired1, NULL, 0, 60},
};
static void FightConfig(void)
{
    char path[MAX_PATH * 2], line[256], key[64];
    snprintf(path, sizeof path, "%s\\boss-probe.ini", hf->mod_folder(self));
    FILE* f = fopen(path, "r");
    if (!f) { Log("fight: no boss-probe.ini: the built-in numbers"); return; }
    int n = 0;
    while (fgets(line, sizeof line, f))
    {
        char* c = strchr(line, ';');
        if (c) *c = 0;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        if (sscanf(line, " %63s", key) != 1) continue;
        if (!strcmp(key, "planet_name")) { if (sscanf(eq + 1, " %47[^\r\n]", c_planetName) == 1) n++; continue; }
        float v = strtof(eq + 1, &c);
        if (c == eq + 1 || !isfinite(v)) continue;
        for (size_t i = 0; i < sizeof kConfig / sizeof kConfig[0]; i++)
        {
            if (strcmp(kConfig[i].name, key)) continue;
            v = v < kConfig[i].lo ? kConfig[i].lo : v > kConfig[i].hi ? kConfig[i].hi : v;
            if (kConfig[i].f) *kConfig[i].f = v; else *kConfig[i].i = (int)v;
            n++;
        }
    }
    fclose(f);
    Log("fight: %d settings read from boss-probe.ini", n);
}

/* ---- her machine gun: a tracer with the playable Hina's numbers ---- */
static uint32_t g_gunRound, g_gunHurt;
static int g_gunIn, g_gunRow;
static void GunInit(const HfApi* api, HfMod* mod)
{
    HfDamage hurt = {sizeof hurt};
    hurt.base = HF_DAMAGE_EXO45_PATRIOT_EXOSUIT_RIGHT_GUN_AND_1_OTHER;   /* the MG-43's, as her kit's */
    hurt.name = "yui/hina-boss/gun_damage";
    g_gunHurt = api->add_damage(mod, &hurt);
    HfProjectile p = {sizeof p};
    p.base = 226u;   /* the APW-1's: a trail that can be seen coming, as her kit's Ishbosheth */
    p.name = "yui/hina-boss/gun_round";
    p.damage = g_gunHurt;
    g_gunRound = api->add_projectile(mod, &p);
}
static void GunRows(void)
{
    HfDamageInfo* d = g_gunHurt ? (HfDamageInfo*)hf->damage_row(g_gunHurt) : NULL;
    HfProjectileSettings* r = g_gunRound ? (HfProjectileSettings*)hf->projectile_row(g_gunRound) : NULL;
    if (d)
    {
        d->standard_damage = c_damage;
        d->durable_damage = c_durable;
        for (int a = 0; a < 4; a++) d->armor_penetration[a] = (uint32_t)c_ap;
    }
    if (r) { r->velocity = c_speed; r->drag = r->gravity = 0; }
    g_gunRow = d && r;
    Log("fight: her gun's round %s", g_gunRow ? "ready" : "NOT found: she fires her old bolts");
}
static void GunFrame(void)
{
    if (g_gunIn || !g_gunRow || !g_boss.entity) return;
    if (KbLoadFor(HF_ENTITY_APW1_ANTIMATERIEL_RIFLE) == HF_PACKAGE_RESIDENT) { g_gunIn = 1; Log("fight: her gun's tracers are loaded"); }
}

/* ---- health, shield, phases ---- */
enum { F_DROP, F_SWEEP, F_BURST, F_IDLE, F_ISH, F_SKY, F_THROW, F_SMOKE, F_SPRAY, F_BLINK, F_AMBUSH, F_TIRED, F_WON };
static struct
{
    int on, phase, step;
    float hp, shield, lost;
    double since, hurtAt, dodgeUntil, dodgeReady, wonAt, ishReady, ishHurtsUntil, skyReady, skyHurtsUntil, skyAt, tiredFor, smokeReady, llReady, llUntil;
    uint32_t todo[17];
    int ntodo, next, moved, firing, refilling, seenPulls;
    unsigned dodges, dodgedHits, bursts, sweeps, ishes, ishHits, skies, skyHits;
    int skyDue, skyShots, smokeDue, ambushNext, gone;
    unsigned blinks, ambushes, lls;
    float smokeAt[3], skyTo[3], apex, from;
    uint32_t skip;       /* an enemy she found no clear line to, left alone until skipUntil */
    double skipUntil;
    float dash[2], aimYaw;
} g_fight;
static volatile LONG g_pulls;   /* the local player's trigger pulls */
static void FightStep(int step) { g_fight.step = step; g_fight.since = g_now; g_fight.firing = g_fight.moved = 0; }
static void FightStart(void)
{
    memset(&g_fight, 0, sizeof g_fight);
    if (!c_fight) return;
    g_fight.on = g_fight.phase = 1;
    g_fight.hp = c_hp;
    g_fight.shield = c_shield;
    g_fight.hurtAt = g_now;
    g_fight.seenPulls = g_pulls;
    FightStep(F_DROP);
    Log("fight: phase 1, %.0f health, %.0f shield", (double)c_hp, (double)c_shield);
}
/* A hit on her: the shield first, then her health. What the game takes is only a trace, so the fight ends by this count
 * and the hit marker still shows (none for a hit of 0: she dodged it). */
static float FightHurt(float amount, int players)
{
    if (g_fight.step == F_WON) return 0;
    if (g_now < g_fight.dodgeUntil || g_fight.step == F_SKY || g_fight.step == F_THROW) { g_fight.dodgedHits++; return 0; }
    if (amount <= 0) return 0;
    if (!players) amount *= c_share;
    g_fight.hurtAt = g_now;
    float s = amount < g_fight.shield ? amount : g_fight.shield;
    g_fight.shield -= s;
    g_fight.hp -= amount - s;
    g_fight.lost += amount;
    return 0.01f;
}
static void PileStart(void);
static void FightHealth(void)
{
    if (!g_fight.on || !g_boss.entity || g_fight.step == F_WON) return;
    static double last;
    float dt = (float)(g_now - last);
    last = g_now;
    int refill = g_now - g_fight.hurtAt >= c_wait && g_fight.shield < c_shield;
    if (refill && dt > 0 && dt < 1) g_fight.shield = fminf(c_shield, g_fight.shield + c_rate * dt);
    if (refill != g_fight.refilling) { g_fight.refilling = refill; Log("fight: her shield %s at %.0f", refill ? "refills" : "stops refilling", (double)g_fight.shield); }
    float pct = (g_fight.hp + g_fight.shield) / (c_hp + c_shield) * 100;   /* the shield is health that grows back */
    int phase = pct <= c_at3 ? 3 : pct <= c_at2 ? 2 : 1;
    if (phase > g_fight.phase) { if (g_fight.phase < 2) g_fight.skyDue = 1; g_fight.phase = phase; Log("fight: PHASE %d at %.0f%% health", phase, (double)pct); }
    if (pct <= c_win)
    {
        g_barrageLeft = 0;
        FightStep(F_WON);
        g_fight.wonAt = g_now;
        RewardWin();
        PileStart();
        GiveMod();
        Log("fight: WON: %.0f damage taken, %u sweeps, %u bursts, %u Ishbosheths (%u hits), %u Skybounds (%u shots landed), %u blinks, %u ambushes, %u Lock & Loads, %u dodges (%u hits dodged)", (double)g_fight.lost, g_fight.sweeps, g_fight.bursts, g_fight.ishes, g_fight.ishHits, g_fight.skies, g_fight.skyHits, g_fight.blinks, g_fight.ambushes, g_fight.lls, g_fight.dodges, g_fight.dodgedHits);
    }
}
/* a Helldiver's full health, with what the kits do to it (125 when it cannot be read) */
static float FullHealth(void)
{
    HfField f = HF_FIELD(Health, health);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    return hf->get_live(self, AVATAR, &f, &v) && v.now.number >= 1 && v.now.number < 1e6 ? (float)v.now.number : 125;
}
/* A hit of Ishbosheth's or Skybound's: a share of a Helldiver's full health, rounded up; anything else takes its flat damage */
static float FightDealt(uint32_t target, float amount)
{
    if (g_fight.on && g_now <= g_fight.skyHurtsUntil && amount > 0 && AvatarEntity(target))
    {
        g_fight.skyHits++;
        return ceilf(fmaxf(FullHealth() * c_skyHealth / 100, c_skyLeast));
    }
    if (!g_fight.on || amount <= 0) return amount;
    if (g_now > g_fight.ishHurtsUntil) return g_now < g_fight.llUntil ? amount * (1 + c_llBuff) : amount;
    g_fight.ishHits++;
    return AvatarEntity(target) ? ceilf(FullHealth() * c_ishHealth / 100) : c_ishDamage;
}
/* who the opening sweeps go to: the nearest enemies she sees, then you */
static void FightTargets(const float p[3], uint32_t unit)
{
    struct { uint32_t e; float d; } seen[FOES];
    int n = 0;
    float eye[3] = {p[0], p[1], p[2] + 1.2f}, t[3];
    uint32_t me = atomic_load(&g_avatar);
    for (int i = 0; i < FOES; i++)
    {
        uint8_t d[24];
        uint32_t e = g_foe[i];
        if (!e || e == g_boss.entity || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !Alive(e) || !PosOf(e, t)) continue;
        float d2 = Dist2(p, t);
        t[2] += 1.2f;
        if (d2 > 3600 || !Clear(eye, t, unit, e)) continue;
        int at = n++;
        while (at > 0 && seen[at - 1].d > d2) { seen[at] = seen[at - 1]; at--; }
        seen[at].e = e; seen[at].d = d2;
    }
    g_fight.ntodo = g_fight.next = 0;
    for (int i = 0; i < n && i < c_enemies; i++) g_fight.todo[g_fight.ntodo++] = seen[i].e;
    if (me && Alive(me)) g_fight.todo[g_fight.ntodo++] = me;
    Log("fight: the opening: %d enemies seen, sweeps for %d targets", n, g_fight.ntodo);
}
/* the target now: the sweep's own, a Helldiver for Ishbosheth, else 0 (the brain's nearest) */
static uint32_t FightTarget(void)
{
    if (g_fight.on && g_fight.step >= F_ISH && g_fight.step <= F_AMBUSH) return atomic_load(&g_avatar);
    return g_fight.on && g_fight.step == F_SWEEP && g_fight.next < g_fight.ntodo ? g_fight.todo[g_fight.next] : 0;
}
/* A trigger pulled while she idles: she dashes the way that is free (sideways first) and nothing hurts her until she
 * stops. Returns 1 with the dash in g_fight.dash. */
static int FightDodge(const float p[3], const float* t, uint32_t unit)
{
    int pulls = (int)g_pulls, pulled = pulls != g_fight.seenPulls;
    g_fight.seenPulls = pulls;
    if (!pulled || g_now < g_fight.dodgeReady || !t) return 0;
    float ahead = atan2f(t[1] - p[1], t[0] - p[0]), side = rand() & 1 ? 1.0f : -1.0f, chest[3] = {p[0], p[1], p[2] + 0.8f};
    static const float kWays[] = {90, -90, 60, -60, 120, -120, 150, -150};
    for (int i = 0; i < 8; i++)
    {
        float a = ahead + side * kWays[i] * 0.01745329f, to[3] = {p[0] + cosf(a) * (c_far + 1), p[1] + sinf(a) * (c_far + 1), chest[2]};
        if (!Clear(chest, to, unit, 0)) continue;
        g_fight.dash[0] = cosf(a) * c_dash;
        g_fight.dash[1] = sinf(a) * c_dash;
        g_fight.dodgeUntil = g_now + c_far / c_dash;
        g_fight.dodgeReady = g_fight.dodgeUntil + c_rest;
        g_fight.dodges++;
        return 1;
    }
    return 0;
}

/* ---- Skybound ----
 * The throw is the game's own: action 100 (0xA747D0 on a Helldiver's ragdoll controller) lets the body go limp, as an
 * enemy that lets go of a Helldiver does, and rpc_ragdoll_set_velocity (0xBEE440) gives it its speed on every machine.
 * It is not a knockdown, so nothing that stops knockdowns stops it. Only a Helldiver of this machine can be thrown. */
#define AVATARS 0x3326D20
typedef uint8_t (*RagdollFn)(uintptr_t controller, const void* why);
typedef void (*RagdollSpeedFn)(void* unused, uint32_t entity, const float* v);
static RagdollFn g_ragdoll;
static RagdollSpeedFn g_ragdollSpeed;
static uint32_t g_ragdollAt, g_avatarStride;   /* read from the game's own call, since HellForge can move them */
static void ThrowInit(void)
{
    uint8_t b[24];
    if (hf->code_matches(game + 0xA747D0, "48 89 5c 24 08 57 48 83 ec 20 48 8b fa 48 8b d9 e8 1b ff ff ff 84 c0 75 24 48 8b cb e8 5f 00 00 00 84 c0 74 18") &&
        hf->code_matches(game + 0xBEE440, "40 53 48 83 ec 40 8b ca 49 8b d8 e8 ?? ?? ?? ?? 41 b9 02 00 00 00 c7 44 24 20 01 00 00 00") &&
        hf->code_matches(game + 0x63BB19, "8b c7 49 81 c1 ?? ?? ?? ?? 48 69 c8 ?? ?? ?? ?? 33 d2 49 03 c9 e8") && ReadAt(game + 0x63BB19, b, sizeof b))
    {
        g_ragdollAt = Word(b + 5);
        g_avatarStride = Word(b + 12);
        g_ragdoll = (RagdollFn)(game + 0xA747D0);
        g_ragdollSpeed = (RagdollSpeedFn)(game + 0xBEE440);
    }
    Log("Skybound: the throw is %s (controller +0x%X, stride 0x%X)", g_ragdoll ? "ready" : "OFF: not the reviewed code, so it only strikes", g_ragdollAt, g_avatarStride);
}
static int Throw(uint32_t e, const float v[3])
{
    uintptr_t avatars = Pointer(game + AVATARS);
    uint32_t i, owner = 0;
    if (!g_ragdoll || !avatars || !Lookup(avatars + 0xF8, e, 1u << 16, &i) || i > 64) return 0;
    uintptr_t c = avatars + g_ragdollAt + (uintptr_t)i * g_avatarStride;
    if (!ReadAt(c + 0x398, &owner, 4) || owner != e) { Log("Skybound: the ragdoll controller is not where it should be"); return 0; }
    if (!g_ragdoll(c, NULL)) { Log("Skybound: the game refused the throw (seated, down, or already limp)"); return 0; }
    g_ragdollSpeed(NULL, e, v);
    return 1;
}
#define SMOKE_BLAST 28u   /* the G-3 Smoke's */
static void SmokeFrame(void)
{
    if (!g_fight.smokeDue || !g_boss.entity) return;
    int r = hf->spawn_explosion(self, SMOKE_BLAST, g_fight.smokeAt);
    if (r == HF_ACT_WAITING) return;
    g_fight.smokeDue = 0;
    Log("fight: her smoke %s", r ? "goes off" : "was refused");
}
/* Is the local player lying down: the head low over the feet (a dive too)? */
static int LyingDown(void)
{
    float feet[3], head[3];
    uint32_t u = UnitOf(atomic_load(&g_avatar));
    return u && UnitNode(u, 0, feet) && UnitNode(u, NODE_HEAD, head) && head[2] - feet[2] < c_prone;
}
static void Smoke(const float at[3]) { memcpy(g_fight.smokeAt, at, sizeof g_fight.smokeAt); g_fight.smokeAt[2] += 0.2f; g_fight.smokeDue = 1; }

/* ---- the Forge Credits she drops ----
 * The game's own piles, on the ground round where she lost, or round the player when a wall, a fence or a drop is in
 * between. Off by default: the game reports a pile (and so has it paid) only when
 * its place is on the list level generation made (0x12E6CE0), and these are not on it. */
static struct { int left, n, asked; float at[3]; uint32_t unit; double next, until; } g_piles;
/* The piles' package is one the game loads only for a mission with such a pile in it, and hf->load_package does not know
 * it: asked of the game itself, once a win. */
static int PilePackage(void)
{
    uint64_t pkg = KbPackageOf(HF_ENTITY_SUPER_CREDITS);
    HfFn_PackageHasLoaded loaded = hf_fn_PackageHasLoaded(self);
    HfFn_RequestPackages request = hf_fn_RequestPackages(self);
    HfPackageSystem* system = hf_global_PackageSystem(self);
    if (!pkg) return HF_PACKAGE_RESIDENT;
    if (!loaded || !request || !system) return 0;
    if (loaded(pkg) == 1) return HF_PACKAGE_RESIDENT;
    if (!g_piles.asked)
    {
        /* the game's list of held packages has no overflow path: ask only while a quarter of it is free */
        uint32_t used = 0;
        for (uint32_t i = 0; i < system->capacity && system->capacity <= 65536; i++)
        {
            uint64_t key = 0;
            if (ReadAt((uintptr_t)system->map + 16 * (uintptr_t)i, &key, 8) && key) used++;
        }
        if (!used || used * 4 >= system->capacity * 3) return 0;
        g_piles.asked = 1;
        request(system, &pkg, 1);
    }
    return HF_PACKAGE_LOADING;
}
static void PileStart(void)
{
    float p[3], me[3];
    uint32_t you = atomic_load(&g_avatar);
    memset(&g_piles, 0, sizeof g_piles);
    if (c_payPiles < 1 || !PosOf(g_boss.entity, p)) return;
    g_piles.unit = UnitOf(g_boss.entity);
    p[2] = GroundZ(p, p[2], 1.5f, g_piles.unit);
    if (you && Alive(you) && PosOf(you, me))
    {
        float from[3] = {me[0], me[1], me[2] + 0.6f}, to[3] = {p[0], p[1], p[2] + 0.6f};
        if (fabsf(p[2] - me[2]) > 5 || !Clear(from, to, UnitOf(you), 0)) memcpy(p, me, sizeof p);
    }
    memcpy(g_piles.at, p, sizeof p);
    g_piles.left = c_payPiles;
    g_piles.until = g_now + 20;
}
static void PileFrame(void)
{
    if (g_piles.left < 1 || g_now < g_piles.next) return;
    if (!g_inMission || g_now > g_piles.until) { Log("reward: %d piles could not be dropped", g_piles.left); g_piles.left = 0; return; }
    int r = PilePackage();
    if (r == HF_PACKAGE_LOADING) return;
    if (r != HF_PACKAGE_RESIDENT) { Log("reward: the piles' package did not load (%d)", r); g_piles.left = 0; return; }
    /* a widening spiral: no two in one place */
    float a = 2.4f * (float)g_piles.n, reach = 1.2f + 0.35f * (float)g_piles.n;
    float s[3] = {g_piles.at[0] + cosf(a) * reach, g_piles.at[1] + sinf(a) * reach, g_piles.at[2]};
    s[2] = GroundZ(s, s[2], 2, g_piles.unit) + 0.15f;
    if (fabsf(s[2] - g_piles.at[2]) > 3) s[2] = g_piles.at[2] + 0.15f;
    uint32_t e = KbSpawnEntity(HF_ENTITY_SUPER_CREDITS, s, "a pile of Forge Credits");
    g_piles.n++;
    g_piles.left--;
    g_piles.next = g_now + 0.12;
    if (!g_piles.left) Log("reward: %d piles of Forge Credits dropped at %.1f %.1f %.1f (the last is entity %u)", g_piles.n, (double)g_piles.at[0], (double)g_piles.at[1], (double)g_piles.at[2], e);
}

/* ---- the bar at the top: her health, then the shield as the part that grows back, with the phases' marks ---- */
static int g_barScreen, g_barOpen;
static int BarDraw(void* user, const HfDraw* d, const HfInput* input, float dt)
{
    if (input->closing) return 0;
    float w = 640, x = d->width / 2 - w / 2, y = 118, all = c_hp + c_shield, hp = g_fight.hp / all, sum = (g_fight.hp + g_fight.shield) / all;
    static float slow = 1;
    char text[64];
    if (hp < 0) hp = 0;
    if (sum < hp) sum = hp;
    if (sum > slow) slow = sum; else slow += (sum - slow) * fminf(1, dt * 2);
    d->text(x, y - 16, "SORASAKI HINA", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, HF_RGBA(235, 225, 245, 255));
    snprintf(text, sizeof text, g_fight.step == F_WON ? "DEFEATED" : "PHASE %d", g_fight.phase);
    d->text(x + w, y - 16, text, 16, HF_FACE_TITLE, HF_ALIGN_RIGHT, HF_RGBA(200, 170, 240, 255));
    d->rect(x, y + 3, x + w, y + 17, HF_RGBA(10, 10, 16, 190), 0, 0);
    d->rect(x, y + 3, x + w * slow, y + 17, HF_RGBA(240, 235, 250, 150), 0, 0);
    if (sum > hp) d->rect(x + w * hp, y + 3, x + w * sum, y + 17, HF_RGBA(120, 200, 255, 235), 0, 0);
    d->rect(x, y + 3, x + w * hp, y + 17, HF_RGBA(150, 70, 215, 245), 0, 0);
    const float marks[3] = {c_at2, c_at3, c_win};
    for (int i = 0; i < 3; i++) d->rect(x + w * marks[i] / 100 - 1, y + 1, x + w * marks[i] / 100 + 1, y + 19, HF_RGBA(255, 255, 255, 200), 0, 0);
    return 1;
}
static void BarInit(const HfApi* api, HfMod* mod)
{
    if (api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show || !api->add_screen) return;
    HfScreen s = {sizeof s, "Hina's boss bar", 0, 0, NULL, BarDraw, NULL, NULL};
    g_barScreen = api->add_screen(mod, &s);
}
static void BarFrame(void)
{
    int want = g_barScreen && g_fight.on && g_boss.entity && g_inMission;
    if (want == g_barOpen || !g_barScreen) return;
    g_barOpen = want;
    hf->screen_show(self, g_barScreen, want);
}
