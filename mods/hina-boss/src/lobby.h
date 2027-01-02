/* The lobby's side of the fight: her state shared by the host, followed by the others; hits sent back. */
typedef struct { uint32_t magic, fight, net; uint8_t phase, step, won, broken; float hp, shield, hpMax, shieldMax, at2, at3, win; } State;
_Static_assert(sizeof(State) <= HF_SHARE_VALUE_MAX, "a shared row holds 64 bytes");
#define STATE_ROW 1
static State g_state;      /* what the bar shows, on every machine; phase 0: no fight */
static int g_rowOut, g_saw, g_paid;
static double g_rowAt, g_poseOut, g_hitAt;
static NetHit g_hitOut;
static struct { NetPose p; double when, offSince; int have, pull; float worst; unsigned pulls; } g_follow;

/* a win, for this machine's player: each pays its own */
static void Won(void) { if (g_paid) return; g_paid = 1; RewardWin(); GiveMod(); }

/* ---- the host ---- */
static uint8_t LimbsBroken(void) { uint8_t b = 0; for (int i = 0; i < LIMBS; i++) b |= (uint8_t)((g_fight.limb[i] <= 0) << i); return b; }
static void ShareFrame(void)
{
    static State sent;
    if (g_boss.entity && g_fight.phase)
    {
        g_state = (State){NET_MAGIC, g_boss.fight, NetOf(g_boss.entity), (uint8_t)g_fight.phase, (uint8_t)g_fight.step, g_fight.step == F_WON, LimbsBroken(),
                          fmaxf(0, g_fight.hp), g_fight.shield, c_hp, c_shield, c_at2, c_at3, c_win};
        if (g_state.won) Won();
    }
    else memset(&g_state, 0, sizeof g_state);
    if (!g_lobby) { g_rowOut = 0; return; }
    if (!g_state.phase)
    {
        if (g_rowOut) hf->share_set(self, STATE_ROW, NULL, 0);
        g_rowOut = 0;
        return;
    }
    int now = !g_rowOut || g_state.won != sent.won || g_state.phase != sent.phase || g_state.broken != sent.broken || g_state.fight != sent.fight;
    if (now || (g_now >= g_rowAt && memcmp(&g_state, &sent, sizeof sent)))
    {
        g_rowAt = g_now + 0.25;
        if (!hf->share_set(self, STATE_ROW, &g_state, sizeof g_state)) { sent = g_state; g_rowOut = 1; }
    }
    if (g_now >= g_poseOut)
    {
        NetPose p = {{0}, g_fly.yaw, NetOf(g_target)};
        g_poseOut = g_now + 0.1;
        if (PosOf(g_boss.entity, p.at)) Tell(HF_TO_ALL, M_POSE, &p, sizeof p);
    }
}

/* ---- the others ---- */
/* The game carries her place to the others. Should it fall behind what the host says for long, she is brought there. */
static void FollowPose(void)
{
    float p[3];
    const NetPose* h = &g_follow.p;
    if (!g_follow.have || g_now - g_follow.when > 1 || !PosOf(g_boss.entity, p)) { InterlockedExchange(&g_flying, 0); g_follow.pull = 0; return; }
    float d = sqrtf(Dist2(p, h->at));
    if (d > g_follow.worst) g_follow.worst = d;
    if (d <= 2) g_follow.offSince = g_now;
    if (!g_follow.pull && g_now - g_follow.offSince > 0.7) { g_follow.pull = 1; g_follow.pulls++; }
    if (d < 0.4f) g_follow.pull = 0;
    if (!g_follow.pull) { InterlockedExchange(&g_flying, 0); return; }
    if (d > 6) { g_flyTo[0] = h->at[0]; g_flyTo[1] = h->at[1]; InterlockedExchange(&g_flyBlink, 1); }
    g_flyV[0] = (h->at[0] - p[0]) * 4; g_flyV[1] = (h->at[1] - p[1]) * 4;
    g_flyZ = h->at[2];
    InterlockedExchange(&g_flying, 1);
    Turn(h->yaw);
}
static void FollowEnd(void)
{
    if (g_boss.fight) Log("the host's fight is over here: she was at most %.1f m off the host's word, brought back %u times; %u rounds of hers fired here, %u refused", (double)g_follow.worst, g_follow.pulls, g_volley.fired, g_volley.refused);
    InterlockedExchange(&g_flying, 0);
    memset(&g_boss, 0, sizeof g_boss);
    memset(&g_state, 0, sizeof g_state);
    memset(&g_follow, 0, sizeof g_follow);
    memset(&g_volley, 0, sizeof g_volley);
    g_smoke.due = 0;
    g_target = 0;
    memset(&g_hitOut, 0, sizeof g_hitOut);
}
static void FollowFrame(void)
{
    State s;
    uint8_t d[24];
    if (hf->share_get(self, STATE_ROW, &s, sizeof s) != sizeof s || s.magic != NET_MAGIC || !s.phase) { if (g_boss.fight) FollowEnd(); return; }
    if (s.fight != g_boss.fight)
    {
        FollowEnd();
        g_boss.fight = s.fight;
        g_saw = g_paid = 0;
        g_follow.offSince = g_now;
        Log("the host's fight has begun: phase %u", s.phase);
    }
    g_state = s;
    uint32_t e = EntityOfNet(s.net);
    int here = e && Descriptor(e, d) && Quad(d) == g_res;
    g_boss.entity = here ? e : 0;
    g_boss.unit = here ? Word(d + 12) : 0;
    if (!s.won) g_saw = 1;
    else { g_den.won = 1; if (g_saw) Won(); }   /* not for who joins after it */
    if (g_boss.entity) { g_target = g_follow.have ? EntityOfNet(g_follow.p.target) : 0; FollowPose(); }
    if (HitAny(&g_hitOut) && g_now >= g_hitAt)
    {
        g_hitAt = g_now + 0.2;
        Tell(HF_TO_HOST, M_HIT, &g_hitOut, sizeof g_hitOut);
        memset(&g_hitOut, 0, sizeof g_hitOut);
    }
}
/* The host left and this machine is the new one: the fight goes on from what was shared */
static void Adopt(void)
{
    State s = g_state;
    uint32_t e = g_boss.entity;
    if (!s.phase || !e || hf->is_authority(self, e) != 1) { if (g_boss.fight) FollowEnd(); return; }
    memset(&g_follow, 0, sizeof g_follow);
    FightStart();
    FlyStop();
    g_fight.hp = s.hp;
    g_fight.shield = s.shield;
    g_fight.phase = s.phase;
    for (int i = 0; i < LIMBS; i++) if (s.broken >> i & 1) g_fight.limb[i] = 0;
    FightStep(s.won ? F_WON : s.step == F_WAIT ? F_WAIT : F_IDLE);
    Log("the host left: she is this game's now, phase %u, %.0f health, %.0f shield", s.phase, (double)s.hp, (double)s.shield);
}

static void OnMessage(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)info;
    const uint8_t* b = e->data + sizeof(NetHead);
    NetHead h;
    if (e->bytes < sizeof h) return;
    memcpy(&h, e->data, sizeof h);
    uint32_t n = e->bytes - (uint32_t)sizeof h;
    if (h.magic != NET_MAGIC || !g_boss.fight || h.fight != g_boss.fight || !g_inMission) return;
    if (g_lead)
    {
        if (h.kind == M_HIT && n == sizeof(NetHit)) { NetHit a; memcpy(&a, b, sizeof a); if (HitSane(&a)) FightHurt(&a, 1); }
        else if (h.kind == M_THROWN && n == 4) { const Player* v = PlayerOf(g_fight.victim); int32_t r; memcpy(&r, b, 4); if (v && v->peer == e->from && g_fight.asked) g_fight.thrown = r != 0; }
        return;
    }
    if (h.kind == M_POSE && n == sizeof(NetPose))
    {
        NetPose p;
        memcpy(&p, b, sizeof p);
        if (isfinite(p.at[0] + p.at[1] + p.at[2] + p.yaw)) { g_follow.p = p; g_follow.when = g_now; g_follow.have = 1; }
    }
    else if (h.kind == M_VOLLEY && n == sizeof(Volley))
    {
        Volley v;
        memcpy(&v, b, sizeof v);
        if (v.shape <= V_SURE && v.each && v.each <= 6 && v.volleys && isfinite(v.width + v.buff) && v.gap > 0.005f && v.gap < 5) VolleyPlay(&v, EntityOfNet(v.target));
    }
    else if (h.kind == M_STOP) g_volley.left = 0;
    else if (h.kind == M_HEAD && n == 4) { uint32_t t; memcpy(&t, b, 4); HeadShot(EntityOfNet(t)); }
    else if (h.kind == M_SMOKE && n == 12) { float at[3]; memcpy(at, b, 12); if (isfinite(at[0] + at[1] + at[2])) SmokeAt(at); }
    else if (h.kind == M_THROW && n == sizeof(NetThrow))
    {
        NetThrow t;
        memcpy(&t, b, sizeof t);
        const Player* v = PlayerOf(EntityOfNet(t.target));
        int32_t r = v && v->local && isfinite(t.up) && t.up > 0 && t.up <= 40 ? Throw(v->entity, t.up) : 0;
        Tell(HF_TO_HOST, M_THROWN, &r, sizeof r);
    }
}
/* does she run (run.h)? Who leads her knows; the others go by her speed, lower in Skybound, where she only ever rushes or stands */
static int RunWanted(float v) { return g_fly.on ? RunsNow() : v > (g_state.step == F_SKY ? RUN_SKY : RUN_FROM) && v < 60; }   /* faster is a blink */
