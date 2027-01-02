/* The fight (docs/hina-boss-design.md): her health, shield and phases, and what she does in them. Runs on the machine
 * that leads (net.h) only.
 *
 * Phase 1: the opening sweeps, then bursts with rests between. Phase 2 opens with Skybound and adds the two smoke moves;
 * phase 3 opens with Ishbosheth, repeats it, and adds Lock & Load to her bursts. */
enum { F_DROP, F_SWEEP, F_BURST, F_IDLE, F_ISH, F_SKY, F_THROW, F_SMOKE, F_SPRAY, F_BLINK, F_AMBUSH, F_TIRED, F_WON, F_WAIT };
/* ---- the throw ----
 * The game's own: action 100 (0xA747D0 on a Helldiver's ragdoll controller) lets the body go limp, as an enemy that lets go
 * of a Helldiver does, and rpc_ragdoll_set_velocity (0xBEE440) gives it its speed on every machine. It is not a knockdown,
 * so nothing that stops knockdowns stops it. Only the Helldiver's own machine can do it. */
#define AVATARS 0x3326D20
typedef uint8_t (*RagdollFn)(uintptr_t controller, const void* why);
typedef void (*RagdollSpeedFn)(void* unused, uint32_t entity, const float* v);
static RagdollFn g_ragdoll;
static RagdollSpeedFn g_ragdollSpeed;
static uint32_t g_ragdollAt, g_avatarStride;   /* read from the game's own call, since HellForge can move them */
static void ThrowInstall(void)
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
    else Log("Skybound's throw: OFF (not the reviewed code): it always misses");
}
static int Throw(uint32_t e, float up)
{
    uintptr_t avatars = Pointer(game + AVATARS);
    uint32_t i, owner = 0;
    float v[3] = {0, 0, up};
    if (!g_ragdoll || !avatars || !Lookup(avatars + 0xF8, e, 1u << 16, &i) || i > 64) return 0;
    uintptr_t c = avatars + g_ragdollAt + (uintptr_t)i * g_avatarStride;
    if (!ReadAt(c + 0x398, &owner, 4) || owner != e || !g_ragdoll(c, NULL)) { Log("Skybound: the game refused the throw (seated, down, or already limp)"); return 0; }
    g_ragdollSpeed(NULL, e, v);
    return 1;
}

/* ---- smoke: the G-3's, let off on every machine ---- */
#define SMOKE_BLAST 28u
static struct { int due; float at[3]; double until; } g_smoke;
static void SmokeAt(const float at[3]) { memcpy(g_smoke.at, at, 12); g_smoke.at[2] += 0.2f; g_smoke.due = 1; g_smoke.until = g_now + 3; }
static void SmokeFrame(void)
{
    if (!g_smoke.due || !g_boss.entity) return;
    if (g_now > g_smoke.until) { g_smoke.due = 0; return; }
    if (KbLoadFor(HF_ENTITY_G3_SMOKE) != HF_PACKAGE_RESIDENT) return;
    if (g_lead)
    {
        int r = hf->spawn_explosion(self, SMOKE_BLAST, g_smoke.at);
        if (r == HF_ACT_WAITING) return;
    }
    else   /* HellForge lets only the host ask for one: here it is the game's own request, seen on this machine */
    {
        uintptr_t queue = Pointer(game + 0x346D558);
        uint32_t n = 0;
        HfFn_RequestExplosion blast = hf_fn_RequestExplosion(self);
        if (blast && queue && ReadAt(queue + 0x20, &n, 4) && n < 256) blast((void*)queue, g_smoke.at, SMOKE_BLAST, g_boss.entity, g_boss.entity, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0);
    }
    g_smoke.due = 0;
}
static void Smoke(const float at[3]) { SmokeAt(at); Tell(HF_TO_ALL, M_SMOKE, at, 12); }

/* ---- health, shield, phases ---- */
static void FightStep(int step) { g_fight.step = step; g_fight.since = g_now; g_fight.firing = g_fight.moved = 0; }
static void FightStart(void)
{
    memset(&g_fight, 0, sizeof g_fight);
    g_fight.phase = 1;
    g_fight.hp = c_hp;
    g_fight.shield = c_shield;
    for (int i = 0; i < LIMBS; i++) g_fight.limb[i] = (float)c_limbHealth;
    g_fight.hurtAt = g_fight.last = g_now;
    FightStep(F_DROP);
}
/* in the dungeon: she was waiting (den.h) */
static void FightWake(const char* why)
{
    if (g_fight.step != F_WAIT) return;
    g_fly.spot[2] += FLY_UP;
    FightStep(F_DROP);
    Log("she wakes: %s", why);
}
/* A hit on her, counted here: the shield first, then her health. The game itself takes nothing. */
static void FightHurt(const NetHit* h, int players)
{
    if (!g_fight.phase || g_fight.step == F_WON || !HitAny(h)) return;
    if (g_fight.step == F_WAIT && !players) return;   /* Gehenna's fire falls on the hall too */
    if (g_now < g_fight.dodgeUntil || g_fight.step == F_SKY || g_fight.step == F_THROW) { g_fight.dodged++; return; }
    float side = players ? 1 : c_share, amount = h->body * side;
    for (int i = 0; i < LIMBS; i++)
    {
        float took = fminf(h->limb[i] * side, g_fight.limb[i]);
        if (took <= 0) continue;
        g_fight.limb[i] -= took;
        amount += took * c_limbShare;
        if (g_fight.limb[i] > 0) continue;
        g_fight.limb[i] = 0;
        Log("her %s is broken: it counts in full from now on", kLimb[i]);
    }
    if (amount <= 0) return;
    if (g_fight.step == F_WAIT) FightWake("hurt");
    g_fight.hurtAt = g_now;
    float s = fminf(amount, g_fight.shield);
    g_fight.shield -= s;
    g_fight.hp -= amount - s;
    g_fight.lost += amount;
    if (!players) return;
    g_fight.byPlayers += amount;
    g_fight.hits += h->hits;
}
static void FightHealth(void)
{
    float dt = (float)(g_now - g_fight.last);
    g_fight.last = g_now;
    if (g_fight.step == F_WON) return;
    if (g_now - g_fight.hurtAt >= c_wait && dt > 0 && dt < 1) g_fight.shield = fminf(c_shield, g_fight.shield + c_rate * dt);
    float pct = (g_fight.hp + g_fight.shield) / (c_hp + c_shield) * 100;   /* the shield is health that grows back */
    int phase = pct <= c_at3 ? 3 : pct <= c_at2 ? 2 : 1;
    if (phase > g_fight.phase) { if (g_fight.phase < 2) g_fight.skyDue = 1; g_fight.phase = phase; Log("phase %d at %.0f%% health", phase, (double)pct); }
    if (pct > c_win) return;
    g_volley.left = 0;
    Tell(HF_TO_ALL, M_STOP, NULL, 0);
    g_den.won = 1;
    g_fight.gone = g_fight.out = 0;
    FightStep(F_WON);
    Log("WON: %.0f damage, %.0f of it by players; %u sweeps, %u bursts, %u Ishbosheths, %u Skybounds (%u landed), %u blinks, %u ambushes, %u Lock & Loads, %u dodges (%u hits dodged)", (double)g_fight.lost,
        (double)g_fight.byPlayers, g_fight.sweeps, g_fight.bursts, g_fight.ishes, g_fight.skies, g_fight.landed, g_fight.blinks, g_fight.ambushes, g_fight.lls, g_fight.dodges, g_fight.dodged);
}

/* ---- whom she goes for ---- */
static int FoeAt(int i, float at[3])
{
    uint8_t d[24];
    uint32_t e = g_foe[i];
    return e && e != g_boss.entity && !(e == g_fight.skip && g_now < g_fight.skipUntil) && Descriptor(e, d) && Quad(d) == g_foeRes[i] && Alive(e) && UnitNode(Word(d + 12), 0, at);
}
/* the opening's targets: the nearest enemies she sees, then every Helldiver */
static void FightTargets(const float p[3], uint32_t unit)
{
    struct { uint32_t e; float d; } seen[FOES];
    float eye[3] = {p[0], p[1], p[2] + 1.2f}, t[3];
    int n = 0;
    for (int i = 0; i < FOES; i++)
    {
        if (!FoeAt(i, t)) continue;
        float d2 = Dist2(p, t);
        t[2] += 1.2f;
        if (d2 > 3600 || !Clear(eye, t, unit, g_foe[i])) continue;
        int at = n++;
        while (at > 0 && seen[at - 1].d > d2) { seen[at] = seen[at - 1]; at--; }
        seen[at].e = g_foe[i]; seen[at].d = d2;
    }
    g_fight.ntodo = g_fight.nextTodo = 0;
    for (int i = 0; i < n && i < c_enemies; i++) g_fight.todo[g_fight.ntodo++] = seen[i].e;
    for (int i = 0; i < g_players; i++) if (Alive(g_player[i].entity)) g_fight.todo[g_fight.ntodo++] = g_player[i].entity;
    Log("the opening: %d enemies seen, sweeps for %d targets", n, g_fight.ntodo);
}
static uint32_t PickTarget(const float at[3])
{
    uint32_t set = g_fight.step >= F_ISH && g_fight.step <= F_AMBUSH ? g_fight.victim : g_fight.step == F_SWEEP && g_fight.nextTodo < g_fight.ntodo ? g_fight.todo[g_fight.nextTodo] : 0;
    if (set && Alive(set)) return set;
    uint32_t best = AnyPlayer(at, 60, 1);
    float bd = 60.0f * 60.0f, p[3];
    if (best && PosOf(best, p)) bd = Dist2(p, at);
    for (int i = 0; i < FOES; i++) if (FoeAt(i, p) && Dist2(p, at) < bd) { best = g_foe[i]; bd = Dist2(p, at); }
    return best;
}
/* Every dodge_hits hits by players, once she idles: she dashes the way that is free (sideways first) and nothing hurts her until she stops */
static int Dodge(const float p[3], const float* t, uint32_t unit)
{
    static const float kWays[] = {90, -90, 60, -60, 120, -120, 150, -150};
    if (!c_dodgeHits || g_fight.hits < (uint32_t)c_dodgeHits || g_now < g_fight.dodgeReady || !t) return 0;
    float ahead = atan2f(t[1] - p[1], t[0] - p[0]), side = rand() & 1 ? 1.0f : -1.0f, chest[3] = {p[0], p[1], p[2] + 0.8f};
    for (int i = 0; i < 8; i++)
    {
        float a = ahead + side * kWays[i] * 0.01745329f, to[3] = {p[0] + cosf(a) * (c_far + 1), p[1] + sinf(a) * (c_far + 1), chest[2]};
        if (!DenHas(to) || !DenWay(p, to) || !Clear(chest, to, unit, 0)) continue;
        g_fight.dash[0] = cosf(a) * c_dash;
        g_fight.dash[1] = sinf(a) * c_dash;
        g_fight.dodgeUntil = g_now + c_far / c_dash;
        g_fight.dodgeReady = g_fight.dodgeUntil + c_rest;
        g_fight.dodges++;
        Log("she dodges (%u hits)", g_fight.hits);
        g_fight.hits = 0;
        return 1;
    }
    return 0;
}

/* ---- her moves ---- */
/* between her moves (s): shorter from phase 2 on */
static double Idle(void) { return g_fight.phase >= 2 ? c_idle2 : c_idle; }
static void Rest(const float p[3], const float* t, uint32_t unit, int step)   /* after a move: off to another spot */
{
    FightStep(step);
    FlySpot(p, t ? t : p, unit, g_target);
    FlyState(FLY_GLIDE);
}
static void SkyStart(uint32_t victim)
{
    g_fight.skyDue = g_fight.asked = 0;
    g_fight.skies++;
    g_fight.skyAt = 0;
    g_fight.skyTo[0] = NAN;
    g_fight.dash[0] = g_fight.dash[1] = 0;
    g_fight.victim = victim;
    g_target = 0;
    FightStep(F_SKY);
    FlyState(FLY_LUNGE);
    Log("Skybound");
}
static void SkyOver(const float p[3], const float* t, uint32_t unit, int step) { g_fight.skyReady = g_now + c_skyCd; Rest(p, t, unit, step); }
/* the throw, on the machine of whom it throws; the answer comes in g_fight.thrown */
static void AskThrow(void)
{
    const Player* v = PlayerOf(g_fight.victim);
    NetThrow m = {NetOf(g_fight.victim), c_skyUp};
    g_fight.asked = 1;
    g_fight.askedAt = g_now;
    g_fight.thrown = -1;
    if (!v || v->local) g_fight.thrown = Throw(g_fight.victim, c_skyUp);
    else Tell(v->peer, M_THROW, &m, sizeof m);
}
/* Skybound: the rush to where they stood as she set off (so moving away beats it), the strike, the throw and its shots */
static void SkyFrame(uint32_t unit, const float p[3], const float* t)
{
    double t0 = g_now - g_fight.since;
    if (!Alive(g_fight.victim)) { SkyOver(p, t, unit, F_IDLE); return; }
    if (!t || g_target != g_fight.victim) return;
    if (g_fight.step == F_SKY)
    {
        if (isnan(g_fight.skyTo[0])) { memcpy(g_fight.skyTo, t, sizeof g_fight.skyTo); DenHold(g_fight.skyTo); }
        const float* to = g_fight.skyTo;
        float dx = to[0] - p[0], dy = to[1] - p[1], dist = sqrtf(dx * dx + dy * dy);
        g_fly.spot[0] = p[0]; g_fly.spot[1] = p[1]; g_fly.spot[2] = to[2] + 0.2f;
        int there = dist < 1.8f && fabsf(p[2] - to[2]) < 1.5f, late = t0 > c_skyChase;
        if (!g_fight.skyAt)
        {
            float v = there || late || dist <= 1.2f ? 0 : fminf(c_skySpeed, 2 + 6 * dist), way[2], left;
            if (DenNext(p, to, way)) { dx = way[0] - p[0]; dy = way[1] - p[1]; }   /* by an arch of the hall */
            left = fmaxf(0.01f, sqrtf(dx * dx + dy * dy));
            g_fight.dash[0] = v ? dx / left * v : 0;
            g_fight.dash[1] = v ? dy / left * v : 0;
            if (there || late) g_fight.skyAt = g_now + (late ? 0 : c_skyWind);
            return;
        }
        if (g_now < g_fight.skyAt) return;
        dx = t[0] - p[0]; dy = t[1] - p[1];
        if (!g_fight.asked && sqrtf(dx * dx + dy * dy) <= c_skyReach && fabsf(p[2] - t[2]) < 2.5f) AskThrow();
        if (g_fight.asked && g_fight.thrown < 0 && g_now - g_fight.askedAt < 0.6) return;
        if (g_fight.asked && g_fight.thrown > 0)
        {
            g_fight.landed++;
            g_fight.skyShots = 0;
            Log("Skybound lands: thrown up");
            g_fight.skyAt = g_now + 0.45;
            FightStep(F_THROW);
            FlyState(FLY_HOLD);
            return;
        }
        Log("Skybound misses: %s, %.1f m away, %.1f m over them", g_fight.asked ? "no throw" : "out of reach", (double)sqrtf(dx * dx + dy * dy), (double)(p[2] - t[2]));
        Smoke(p);
        SkyOver(p, t, unit, F_SMOKE);
        return;
    }
    if (g_now < g_fight.skyAt) return;
    if (g_fight.skyShots < c_skyShots)   /* thrown: a shot at the head at a time */
    {
        uint32_t net = NetOf(g_fight.victim);
        HeadShot(g_fight.victim);
        Tell(HF_TO_ALL, M_HEAD, &net, sizeof net);
        g_fight.skyAt = g_now + (++g_fight.skyShots < c_skyShots ? 0.35 : 0.75);
        return;
    }
    SkyOver(p, t, unit, F_IDLE);
}
/* The two smoke moves: smoke, gone, then the sure shots from behind or a Skybound from any side */
static void SmokeMove(int ambush, uint32_t victim, const float p[3])
{
    float at[3];
    if (!PosOf(victim, at)) return;
    g_fight.smokeReady = g_now + c_smokeCd;
    g_fight.gone = 0;
    g_fight.victim = victim;
    g_target = 0;
    Smoke(ambush ? at : p);
    FightStep(ambush ? F_AMBUSH : F_BLINK);
    FlyState(FLY_HOLD);
}
static void SmokeMoveFrame(uint32_t unit, const float p[3], const float* t)
{
    double t0 = g_now - g_fight.since;
    float at[3], you[3], face[2];
    if (!Alive(g_fight.victim)) { SkyOver(p, t, unit, F_IDLE); return; }
    if (!g_fight.gone)
    {
        int ambush = g_fight.step == F_AMBUSH;
        if (t0 < c_hide || !t || g_target != g_fight.victim || !PosOf(g_fight.victim, you)) return;
        float way = ambush || !Facing(g_fight.victim, face) ? 6.2831853f * (float)rand() / RAND_MAX : atan2f(-face[1], -face[0]);
        if (!PlaceBy(you, way, ambush ? c_ambush : c_behind, ambush ? 4 : 1, unit, g_fight.victim, at))
        {
            Log("the smoke move: no room round them for her, she shoots");   /* at once: she has rested */
            FightStep(F_BURST);
            return;
        }
        BlinkTo(at, you);
        Log("the smoke move: she is %s, %.1f m away", ambush ? "round them" : "behind them", (double)sqrtf(Dist2(at, you)));
        if (ambush) { g_fight.ambushes++; SkyStart(g_fight.victim); return; }
        g_fight.blinks++;
        g_fight.gone = 1;
        g_fight.since = g_now;
        return;
    }
    if (g_fight.firing) { if (g_volley.left <= 0) SkyOver(p, t, unit, F_IDLE); return; }
    if (t0 < c_pause) return;
    g_fight.firing = VolleyStart(V_SURE, c_blinkShots, 0, 1, 60.0f / c_rpm);
    FlyState(FLY_SHOOT);
}
/* A clear line before she fires: 1 yes, 0 she moves for one, -1 none found after `most` moves. A Helldiver may take cover: after
 * `most` moves (2 at the most) she fires at the cover. */
static int FindLine(uint32_t unit, const float p[3], const float* t, int most)
{
    int diver = AvatarEntity(g_target) != 0;
    if (g_fly.state == FLY_GLIDE) return 0;
    if (Sees(p, t, unit, g_target)) return 1;
    if (g_fight.moved >= (diver && most > 2 ? 2 : most)) { g_spots.hidden += (unsigned)diver; return diver ? 1 : -1; }
    g_fight.moved++;
    FlySpot(p, t, unit, g_target);
    FlyState(FLY_GLIDE);
    return 0;
}
/* Beaten: she leaps back from them, a smoke going off where she lands, and is gone in it (g_fight.out, for hina_boss.c) */
#define LEAP_FAR 9.0f
#define LEAP_S 0.75f
#define LEAP_UP 1.5f
static void WonFrame(uint32_t unit, const float p[3], const float* t)
{
    static const float kWays[] = {0, 25, -25, 50, -50, 75, -75, 100, -100};
    double t0 = g_now - g_fight.since;
    if (g_fight.gone)
    {
        if (g_fly.state != FLY_LEAP && t0 >= 0.5) g_fight.out = 1;
        return;
    }
    if (g_fly.state != FLY_HOLD) FlyState(FLY_HOLD);
    if (t0 < 0.4) return;
    float away = t ? atan2f(p[1] - t[1], p[0] - t[0]) : g_fly.yaw - 1.5707963f, chest[3] = {p[0], p[1], p[2] + 0.8f}, dist = 0, a = away;
    for (int i = 0; i < 18 && dist <= 0; i++)   /* straight back first; then half as dist */
    {
        float f = i < 9 ? LEAP_FAR : LEAP_FAR / 2, to[3];
        a = away + kWays[i % 9] * 0.01745329f;
        to[0] = p[0] + cosf(a) * (f + 1); to[1] = p[1] + sinf(a) * (f + 1); to[2] = chest[2];
        if (DenHas(to) && DenWay(p, to) && Clear(chest, to, unit, 0)) dist = f;
    }
    float land[3] = {p[0] + cosf(a) * dist, p[1] + sinf(a) * dist, p[2]};
    g_fight.dash[0] = cosf(a) * dist / LEAP_S;
    g_fight.dash[1] = sinf(a) * dist / LEAP_S;
    g_fight.leapFrom = g_fly.z;
    g_fight.leapTo = land[2] = GroundZ(land, p[2], 1.5f, unit);
    Smoke(land);
    g_fight.gone = 1;
    g_fight.since = g_now;
    FlyState(FLY_LEAP);
    Log("beaten: she leaps %.1f m back, %.0f degrees off straight, into her smoke", (double)dist, (double)fabsf(remainderf(a - away, 6.2831853f)) * 57.29578);
}
/* what she does next, each frame */
static void FightFrame(uint32_t unit, const float p[3], const float* t, float err)
{
    double t0 = g_now - g_fight.since;
    float gap = 60.0f / c_rpm;
    uint32_t victim;
    switch (g_fight.step)
    {
    case F_DROP:
        if ((fabsf(g_fly.z - g_fly.spot[2]) > 0.3f || !g_roundIn) && t0 < 15) return;
        if (!g_roundIn) Log("her gun's rounds did not load");
        FightTargets(p, unit);
        FightStep(F_SWEEP);
        g_target = 0;
        return;
    case F_SWEEP:
        if (g_fight.firing)
        {
            if (g_volley.left > 0) return;
            g_fight.sweeps++;
            g_fight.nextTodo++;
            FightStep(F_SWEEP);
            g_target = 0;
            return;
        }
        if (g_fight.nextTodo >= g_fight.ntodo) { g_target = 0; FightStep(F_IDLE); g_fight.since = g_now - fmax(0, Idle() - 1.5); return; }
        if (!Alive(g_fight.todo[g_fight.nextTodo]) || (t0 > 4 + 7 * g_fight.moved && g_fly.state != FLY_GLIDE)) { g_fight.nextTodo++; g_target = 0; g_fight.since = g_now; return; }
        if (!t || g_target != g_fight.todo[g_fight.nextTodo] || err > 12 || t0 < 0.5) return;
        switch (FindLine(unit, p, t, 2))
        {
        case 0: return;
        case -1: g_fight.nextTodo++; g_target = 0; FightStep(F_SWEEP); return;
        }
        g_fight.firing = VolleyStart(V_SWEEP, (int)(c_sweepS * (float)c_passes / gap), c_arc, c_passes, gap);
        FlyState(FLY_SHOOT);
        return;
    case F_BURST:
        if (g_fight.firing)
        {
            if (g_volley.left > 0) return;
            g_fight.bursts++;
            if (g_fight.phase < 3 || g_now < g_fight.llReady) { Rest(p, t, unit, F_IDLE); return; }
            g_fight.lls++;   /* Lock & Load: another burst at once, and more damage for a while */
            g_fight.llReady = g_now + c_llCd;
            g_fight.llUntil = g_now + c_llS;
            FightStep(F_BURST);
            FlyState(FLY_HOLD);
            return;
        }
        if (g_fly.state != FLY_HOLD || !t) { if (g_fly.state == FLY_SHOOT) FlyState(FLY_HOLD); return; }
        if (err > 12 && t0 < 3) return;
        switch (FindLine(unit, p, t, 3))
        {
        case 0: return;
        case -1:   /* left alone for a while */
            g_fight.skip = g_target;
            g_fight.skipUntil = g_now + 15;
            g_target = 0;
            FightStep(F_BURST);
            return;
        }
        g_fight.firing = VolleyStart(V_BURST, c_shots, c_spread, 1, gap);
        FlyState(FLY_SHOOT);
        return;
    case F_ISH:
        if (g_fight.firing)
        {
            if (g_volley.left > 0) return;
            g_fight.ishes++;
            g_fight.ishReady = g_now + c_ishCd;
            Rest(p, t, unit, F_IDLE);
            return;
        }
        if (!t || g_fly.state == FLY_GLIDE || (err > 12 && t0 < 15)) return;
        if (!FindLine(unit, p, t, 1)) return;
        Log("Ishbosheth");
        g_fight.firing = VolleyStart(V_ISH, (int)(c_ishS * c_ishRounds), 2 * c_ishCone, 1, 1 / c_ishRounds);
        FlyState(FLY_SHOOT);
        return;
    case F_IDLE:
        if (g_fly.state == FLY_SHOOT) FlyState(FLY_HOLD);
        if (g_fly.state == FLY_DASH) return;
        if (g_fight.phase >= 3 && g_now >= g_fight.ishReady && (victim = AnyPlayer(p, 80, 0)) != 0) { g_fight.victim = victim; FightStep(F_ISH); FlyState(FLY_HOLD); g_target = 0; return; }
        if (g_fight.phase >= 2)
        {
            float you[3];
            victim = AnyPlayer(p, 80, 1);
            int close = victim && PosOf(victim, you) && (you[0] - p[0]) * (you[0] - p[0]) + (you[1] - p[1]) * (you[1] - p[1]) < c_skyRange * c_skyRange;
            if (victim && (g_fight.skyDue || (close && g_now >= g_fight.skyReady))) { SkyStart(close ? victim : AnyPlayer(p, 80, 0)); return; }
        }
        if (Dodge(p, t, unit)) { FlyState(FLY_DASH); return; }
        if (t0 < Idle() || g_fly.state != FLY_HOLD || !t) return;
        if (g_fight.phase >= 2 && g_now >= g_fight.smokeReady && (victim = AnyPlayer(p, 80, 0)) != 0) { SmokeMove(g_fight.ambushNext, victim, p); g_fight.ambushNext = !g_fight.ambushNext; return; }
        FightStep(F_BURST);
        return;
    case F_SKY:
    case F_THROW: SkyFrame(unit, p, t); return;
    case F_BLINK:
    case F_AMBUSH: SmokeMoveFrame(unit, p, t); return;
    case F_SMOKE:
        if (t0 >= c_skyWait && g_fly.state != FLY_GLIDE) FightStep(F_SPRAY);
        return;
    case F_SPRAY:
        if (g_fight.firing)
        {
            if (g_volley.left > 0) return;
            FightStep(F_TIRED);
            g_fight.tiredFor = c_tired0 + fmaxf(0, c_tired1 - c_tired0) * (float)rand() / RAND_MAX;
            FlyState(FLY_HOLD);
            return;
        }
        if (!t || (err > 12 && t0 < 3)) return;
        if (!FindLine(unit, p, t, 1)) return;
        g_fight.firing = VolleyStart(V_BURST, c_spray, c_spraySpread, 1, gap);
        FlyState(FLY_SHOOT);
        return;
    case F_TIRED:
        g_fight.hits = 0;
        if (t0 >= g_fight.tiredFor) { FightStep(F_IDLE); g_fight.since = g_now - Idle(); }   /* that was her rest */
        return;
    case F_WAIT: return;
    case F_WON:
        WonFrame(unit, p, t);
        return;
    }
}
/* her flight and her next step */
static void LeadFrame(void)
{
    uint8_t d[24];
    float p[3], at[3], *t = NULL, err = 180;
    if (!Descriptor(g_boss.entity, d) || !UnitNode(Word(d + 12), 0, p)) return;
    uint32_t unit = Word(d + 12);
    if (!g_fly.on)
    {
        HfFn_SetBehaviour set = hf_fn_SetBehaviour(self);
        if (set) set(NULL, g_boss.entity, 22u);   /* the trooper's behaviour: idle */
        memset(&g_fly, 0, sizeof g_fly);
        g_fly.on = 1;
        g_fly.last = g_now;
        memcpy(g_fly.spot, p, sizeof g_fly.spot);
        g_fly.spot[2] = GroundZ(p, p[2], 1.5f, unit) + (g_fight.step == F_WAIT ? 0 : FLY_UP);
        g_fly.z = g_fight.step == F_DROP ? g_fly.spot[2] + c_drop : p[2];
        FlyState(FLY_HOLD);
    }
    if ((g_now >= g_fight.retarget && g_volley.left <= 0) || !g_target || !Alive(g_target)) { g_target = PickTarget(p); g_fight.retarget = g_now + 2; }
    if (g_fight.step == F_WAIT) g_target = 0;
    if (g_fight.step == F_WON) g_target = AnyPlayer(p, 200, 1);
    if (g_target && PosOf(g_target, at)) t = at;
    float dt = fminf((float)(g_now - g_fly.last), 0.1f), want[2] = {0, 0}, dx = g_fly.spot[0] - p[0], dy = g_fly.spot[1] - p[1], left = sqrtf(dx * dx + dy * dy);
    g_fly.last = g_now;
    if (g_fly.state == FLY_GLIDE)
    {
        float way[2];
        int turn = DenNext(p, g_fly.spot, way);   /* by an arch of the hall */
        if ((left < 0.5f && !turn) || g_now - g_fly.since > (g_den.on ? 14 : 7)) FlyState(FLY_HOLD);
        else
        {
            dx = way[0] - p[0]; dy = way[1] - p[1];
            left = fmaxf(0.01f, sqrtf(dx * dx + dy * dy));
            float v = fminf(FLY_SPEED, (turn ? 2.0f : 0.4f) + 1.6f * left);
            want[0] = dx / left * v; want[1] = dy / left * v;
        }
    }
    float ax = want[0] - g_fly.v[0], ay = want[1] - g_fly.v[1], a = sqrtf(ax * ax + ay * ay), step = FLY_ACCEL * dt * (g_fly.state == FLY_GLIDE ? 1 : 2);
    if (a > step && a > 0) { ax *= step / a; ay *= step / a; }
    g_fly.v[0] += ax; g_fly.v[1] += ay;
    if (g_fly.state == FLY_LUNGE) memcpy(g_fly.v, g_fight.dash, sizeof g_fly.v);
    if (g_fly.state == FLY_LEAP)   /* an arc down to the ground */
    {
        float u = fminf(1, (float)(g_now - g_fly.since) / LEAP_S);
        for (int i = 0; i < 2; i++) g_fly.v[i] = u < 1 ? g_fight.dash[i] : 0;
        g_fly.z = g_fly.spot[2] = g_fight.leapFrom + (g_fight.leapTo - g_fight.leapFrom) * u * u + 4 * LEAP_UP * u * (1 - u);
        if (u >= 1) { memcpy(g_fly.spot, p, 8); FlyState(FLY_HOLD); g_fight.since = g_now; }
    }
    if (g_fly.state == FLY_DASH)
    {
        int over = g_now >= g_fight.dodgeUntil;
        for (int i = 0; i < 2; i++) g_fly.v[i] = over ? 0 : g_fight.dash[i];
        if (over) { memcpy(g_fly.spot, p, 8); g_fly.spot[2] = GroundZ(p, p[2], 1.5f, unit) + FLY_UP; FlyState(FLY_HOLD); }
    }
    float dz = g_fly.spot[2] - g_fly.z, up = (g_fight.step == F_DROP ? 4.5f : g_fly.state == FLY_LUNGE ? 9.0f : 2.5f) * dt;
    g_fly.z += dz > up ? up : dz < -up ? -up : dz;
    if (RunsNow()) g_fly.yaw = remainderf(atan2f(g_fight.dash[1], g_fight.dash[0]) - 1.5707963f, 6.2831853f);   /* she runs the way she goes */
    else if (t)
    {
        float tx = t[0] - p[0], ty = t[1] - p[1];
        if (tx * tx + ty * ty > 0.25f)
        {
            float off = remainderf(atan2f(ty, tx) - 1.5707963f - g_fly.yaw, 6.2831853f), most = (g_now - g_fight.dodgeUntil < 0.6 ? 4 : 1) * FLY_TURN * dt;
            g_fly.yaw = remainderf(g_fly.yaw + (off > most ? most : off < -most ? -most : off), 6.2831853f);
            err = FacingErr(unit, tx, ty);
        }
    }
    static float bob;   /* a slow bob, held while she shoots */
    if (g_fight.step == F_WAIT || g_fight.step == F_WON) bob = 0;
    else if (g_fly.state != FLY_SHOOT) bob = 0.12f * sinf((float)fmod(g_now * 1.8, 6.2831853));
    g_flyV[0] = g_fly.v[0]; g_flyV[1] = g_fly.v[1];
    g_flyZ = g_fly.z + bob;
    InterlockedExchange(&g_flying, 1);
    Turn(g_fly.yaw);
    FightFrame(unit, p, t, err);
}
