/* Her skills: the spirit (Z), its great fireball (X), the hunt (C). Her machine flies them (wisps.h) and sets off the blasts
 * (kb_act.h: a joiner's through the host). */
enum { B_SPIRIT, B_HEX, B_ZONE, B_HUNT, BLASTS };
static uint32_t g_blastType[BLASTS], g_blastDamage[BLASTS];
static const char* const kBlastName[BLASTS] = {"yui/nora/spirit", "yui/nora/hex", "yui/nora/zone", "yui/nora/hunt"};

/* ---- the enemies near her and her spirits, four times a second: each whole enemy once (kb_parts.h) -------------------- */
#define NEARS 160
typedef struct { uint32_t e; int32_t hp; float p[3]; } Near;
static Near g_near[NEARS];
static int g_nnear;
/* an enemy that acts, not what one wore or carried (a dead Devastator's shield is hunted by nobody) */
static int Acts(uint64_t res)
{
    static struct { uint64_t res; int acts; } c[64];
    static unsigned next;
    uint32_t stride;
    for (int i = 0; i < 64; i++) if (res && c[i].res == res) return c[i].acts;
    int a = hf->component_record("BehaviorComponentData", res, &stride) != 0;
    c[next % 64].res = res; c[next++ % 64].acts = a;
    return a;
}
static double g_nearAt = -1;
static float g_spots[8][3];   /* every spirit's place, hers and the squad's */
static int g_nspots;
static void NearFrame(void)
{
    float me[3];
    g_nspots = 0;
    for (int i = 0; i < WISPS && g_nspots < 8; i++) if (g_wisp[i].kind == W_SPIRIT) memcpy(g_spots[g_nspots++], g_wisp[i].p, 12);
    if (g_now - g_nearAt < 0.25 && g_now >= g_nearAt) return;
    g_nearAt = g_now;
    g_nnear = 0;
    if (!PlayerPose(me, NULL)) return;
    for (int k = 0; k < FOES && g_nnear < NEARS; k++)
    {
        uint32_t e = g_foe[k];
        float q[3];
        int32_t hp = 0;
        if (!e || !EntityPos(e, q)) continue;
        int in = Dist2(q, me) < 90 * 90;
        for (int i = 0; i < g_nspots && !in; i++) in = Dist2(q, g_spots[i]) < 60 * 60;
        if (!in || !Alive(e)) continue;
        uint32_t w = WholeOf(e, g_foeRes[k]);
        int seen = 0;
        for (int i = 0; i < g_nnear; i++) seen |= g_near[i].e == w;
        if (seen || !Acts(ResOf(w)) || !Alive(w) || !TargetPos(w, 0, q)) continue;
        HealthOf(w, &hp, NULL);
        g_near[g_nnear].e = w;
        g_near[g_nnear].hp = hp;
        memcpy(g_near[g_nnear++].p, q, 12);
    }
}

/* ---- enemies that lose track of the squad (the hunt): their target and what they sense of every Helldiver, taken away each
 * frame. Enemies think on the host: a joiner asks it. */
#define DAZED 64
#define MSG_DAZE 0x31444E4Fu   /* "OND1" */
typedef struct { uint32_t net; float seconds; } MsgDaze;
static struct { uint32_t e; double until; } g_daze[DAZED];
static uint32_t g_diver[8];
static unsigned g_dazes;
static void Daze(uint32_t e, float seconds)
{
    int slot = 0;
    if (!e || seconds <= 0) return;
    if (!KbActsForAll()) { MsgDaze m = {NetOf(e), seconds}; if (m.net) KbSend(HF_TO_HOST, MSG_DAZE, &m, sizeof m); return; }
    for (int i = 0; i < DAZED; i++) { if (g_daze[i].e == e) { slot = i; break; } if (g_daze[i].until < g_daze[slot].until) slot = i; }
    g_daze[slot].e = e;
    g_daze[slot].until = g_now + seconds;
    g_dazes++;
}
static void DazeMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    MsgDaze m;
    (void)peer; (void)bytes;
    memcpy(&m, payload, sizeof m);
    uint32_t e = EntityOfNet(m.net);
    uint8_t d[24];
    if (!caster || !e || !KbActsForAll() || !isfinite(m.seconds) || m.seconds < 0 || m.seconds > 20 || !Descriptor(e, d) || !FoeKind(Quad(d))) return;
    Daze(e, m.seconds);
}
static void DazeFrame(void)
{
    static const uint32_t z = 0;
    static const uint64_t z8 = 0;
    for (int i = 0; i < DAZED; i++)
    {
        uint32_t e = g_daze[i].e, target = 0;
        if (!e) continue;
        if (g_now >= g_daze[i].until || !Alive(e)) { g_daze[i].e = 0; g_daze[i].until = 0; continue; }
        uintptr_t br = Behaviour(e), pr = Perception(e);
        if (br && ReadAt(br + 0x18, &target, 4) && target && ResOf(target) == AVATAR) { hf->write(br + 0x18, &z, 4); hf->write(br + 0x78, &z, 4); hf->write(br + 0x98, &z8, 8); }
        /* its own senses only: a perceiver it shares with a squad would blind those the blast did not reach */
        for (int k = 0; k < 8 && pr; k++) if (g_diver[k]) ForgetIn(pr, g_diver[k]);
    }
}
static void DiverAdd(uint32_t e)
{
    for (int i = 0; i < 8; i++) if (g_diver[i] == e) return;
    for (int i = 0; i < 8; i++) if (!g_diver[i] || ResOf(g_diver[i]) != AVATAR) { g_diver[i] = e; return; }
}

/* ---- where she aims --------------------------------------------------------------------------------------------------- */
static int AimPoint(float reach, float out[3], float dir[3])
{
    float cam[3], fwd[3];
    uint32_t id;
    if (!View(cam, fwd, NULL)) return 0;
    float d = reach;
    if (WorldId(&id)) { float w = FirstWall(id, cam, fwd, reach, UnitOf(atomic_load(&g_avatar)), 0, 0, NULL); if (w <= reach) d = fmaxf(w - 0.4f, 1); }
    for (int k = 0; k < 3; k++) out[k] = cam[k] + fwd[k] * d;
    if (dir) memcpy(dir, fwd, 12);
    return 1;
}
static int Hands(float out[3])
{
    uint32_t u = UnitOf(atomic_load(&g_avatar));
    if (!UnitNode(u, NODE_HEAD, out)) return 0;
    out[2] -= 0.25f;
    return 1;
}

/* ---- Z: Spirit Pursuit ------------------------------------------------------------------------------------------------- */
/* It glides like a puck on a table: straight on, at one height over the ground, and off what stops it like light off a mirror.
 * Gentle slopes are the table; walls, cliffs and steep ground (over some 45 degrees) are its edge, and so is spirit_reach m from her. */
#define PUCK 0.7f       /* its radius */
#define HOVER 1.5f
/* the squad and its SEAF: the spirit passes them, as it does the enemies */
static uint32_t g_pal[32];
static unsigned g_palN;
static void PalAdd(uint32_t e) { for (int i = 0; i < 32; i++) if (g_pal[i] == e) return; g_pal[g_palN++ % 32] = e; }
static int PalUnit(uint32_t u)
{
    for (int i = 0; i < 32; i++) if (g_pal[i] && UnitOf(g_pal[i]) == u) return 1;
    for (int i = 0; i < 8; i++) if (g_diver[i] && UnitOf(g_diver[i]) == u) return 1;
    return 0;
}
static unsigned g_bounces;
static uint32_t g_metUnit, g_metFilter;
/* the first thing in the way that stops a body: its distance (len + 1: none; -1: no raycast), and which way it faces */
static float FlyRay(const float from[3], const float dir[3], float len, float normal[3])
{
    uint8_t hits[16 * 44];
    uint32_t id, me = UnitOf(atomic_load(&g_avatar));
    float best = len + 1;
    if (!WorldId(&id)) return -1;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_raycast(id, from, dir, len, 2, 1, 0, 0x80000009u, me, hits, 16);
    if (n > 16) n = 16;
    for (uint32_t i = 0; i < n; i++)
    {
        float d, m[3];
        memcpy(&d, hits + 44u * i + 24, 4);
        uint32_t hu = Word(hits + 44u * i + 28);
        if (!isfinite(d) || d < 0 || d >= best || (hu && hu == me)) continue;
        uint32_t f = ActorFilter(Word(hits + 44u * i + 32), hu);
        if (f == FILTER_FOLIAGE || f == FILTER_ZONE || (hu && (f == FILTER_BODY || f == FILTER_RAGDOLL || FoeUnit(hu) || PalUnit(hu)))) continue;
        best = d; g_metUnit = hu; g_metFilter = f;
        memcpy(m, hits + 44u * i + 12, 12);
        float l = m[0] * m[0] + m[1] * m[1] + m[2] * m[2];
        /* (no direction that makes sense: as if met head on) */
        if (!(l > 0.9f && l < 1.1f) || m[0] * dir[0] + m[1] * dir[1] + m[2] * dir[2] > 0) { static unsigned told; if (told++ < 4) Log("a hit without a face: %.2f %.2f %.2f", (double)m[0], (double)m[1], (double)m[2]); for (int k = 0; k < 3; k++) m[k] = -dir[k]; }
        memcpy(normal, m, 12);
    }
    return best;
}
static Wisp* Spirit(void) { for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind == W_SPIRIT && g_wisp[i].mine) return &g_wisp[i]; return NULL; }
static int Flat(float v[3]) { float l = sqrtf(v[0] * v[0] + v[1] * v[1]); if (!(l > 0.01f)) return 0; v[0] /= l; v[1] /= l; v[2] = 0; return 1; }
/* the others: where it is and where it glides on to (they fly it straight until the next word) */
static void SpiritTell(Wisp* w) { for (int k = 0; k < 3; k++) w->to[k] = w->p[k] + w->v[k] * w->speed * 3; WispTell(w); w->dash = g_now; }
static void SpiritKey(void)
{
    float at[3], from[3], v[3];
    Wisp* w = Spirit();
    if (!w && g_now < g_cd[0]) return;
    if (!AimPoint(s_spiritReach, at, v) || !Hands(from)) { Log("Spirit Pursuit: her view was not found (%s)", g_viewWhy); return; }
    if (w)
    {
        for (int k = 0; k < 3; k++) v[k] = at[k] - w->p[k];
        if (!Flat(v)) return;
        memcpy(w->v, v, 12);
        SpiritTell(w);
        Log("Spirit Pursuit: turned towards %.1f %.1f", (double)at[0], (double)at[1]);
        return;
    }
    if (!Flat(v) || !(w = WispStart(W_SPIRIT, from, at, 0, s_spiritSpeed, s_spiritSeconds))) return;
    memcpy(w->v, v, 12);
    SpiritTell(w);
    w->next = g_now + 0.6;
    g_bounces = 0;
    g_casts[0]++;
    Log("Spirit Pursuit: a spirit for %.0f s from %.1f %.1f %.1f, going %.2f %.2f", (double)s_spiritSeconds, (double)from[0], (double)from[1], (double)from[2], (double)v[0], (double)v[1]);
}
static void SpiritFly(Wisp* w, float dt)
{
    float step = w->speed * dt, n[3], me[3], was[2] = {w->v[0], w->v[1]};
    float d = FlyRay(w->p, w->v, step + PUCK, n);
    uint32_t unit = g_metUnit, filter = g_metFilter;
    if (d >= 0 && d <= step + PUCK && n[2] < 0.7f)
    {
        float c = 0;
        step = fmaxf(0, d - PUCK);
        for (int k = 0; k < 3; k++) w->p[k] += w->v[k] * step;
        if (!Flat(n)) { n[0] = -w->v[0]; n[1] = -w->v[1]; }
        c = w->v[0] * n[0] + w->v[1] * n[1];
        if (c < 0) { w->v[0] -= 2 * c * n[0]; w->v[1] -= 2 * c * n[1]; }
        else { w->v[0] = n[0]; w->v[1] = n[1]; }
        Flat(w->v);
    }
    else for (int k = 0; k < 3; k++) w->p[k] += w->v[k] * step;
    /* the edge of the table round her */
    if (PlayerPose(me, NULL) && Dist2(me, w->p) > s_spiritReach * s_spiritReach)
    {
        float o[3] = {w->p[0] - me[0], w->p[1] - me[1], 0};
        if (Flat(o)) { float c = w->v[0] * o[0] + w->v[1] * o[1]; if (c > 0) { w->v[0] -= 2 * c * o[0]; w->v[1] -= 2 * c * o[1]; Flat(w->v); } }
    }
    /* its height over the ground: up at once, down no faster than it glides */
    float top[3] = {w->p[0], w->p[1], w->p[2] + 1}, down[3] = {0, 0, -1};
    d = FlyRay(top, down, 40, n);
    if (d >= 0 && d <= 40)
    {
        float z = top[2] - d + HOVER, most = w->speed * dt;
        w->p[2] += z > w->p[2] ? fminf(z - w->p[2], most * 2) : fmaxf(z - w->p[2], -most);
    }
    int turned = was[0] * w->v[0] + was[1] * w->v[1] < 0.999f;
    if (turned)
    {
        if (g_bounces++ < 12) Log("Spirit Pursuit: bounced at %.1f %.1f %.1f, going %.2f %.2f -> %.2f %.2f (unit %08x, filter %08x)", (double)w->p[0], (double)w->p[1], (double)w->p[2], (double)was[0], (double)was[1], (double)w->v[0], (double)w->v[1], unit, filter);
        RingDraw(w->p, 0.9f, 0, 0.3f);
    }
    if ((turned && g_now - w->dash > 0.05) || g_now - w->dash > 1) SpiritTell(w);
}
static void SpiritStep(Wisp* w, float dt)
{
    static unsigned told;
    if (g_now >= w->until) { Log("Spirit Pursuit: the spirit is gone (%u bounces, %u shots)", g_bounces, g_shots); WispEnd(w); g_cd[0] = g_now + s_s1Cd; return; }
    if (dt > 0) SpiritFly(w, dt);
    if (g_now < w->next) return;
    int best = -1;
    float bd = s_spiritRange * s_spiritRange;
    for (int i = 0; i < g_nnear; i++)
    {
        float d2 = Dist2(g_near[i].p, w->p), dir[3], n = sqrtf(d2);
        if (d2 >= bd || !Alive(g_near[i].e)) continue;
        for (int k = 0; k < 3; k++) dir[k] = (g_near[i].p[k] - w->p[k]) / fmaxf(n, 0.01f);
        if (n > 2 && !InSight(w->p, dir, g_near[i].p, g_near[i].e)) continue;
        best = i; bd = d2;
    }
    if (best < 0) { w->next = g_now + 0.25; return; }
    float q[3];
    w->next = g_now + s_spiritEvery;
    if (!TargetPos(g_near[best].e, 0, q) || !WispStart(W_FIRE, w->p, q, g_near[best].e, s_fireSpeed, 3)) return;
    g_shots++;
    if (told++ < 12) Log("Spirit Pursuit: spits at entity %u, %.0f m from the spirit", g_near[best].e, (double)sqrtf(bd));
}
/* the small fire it spits: after its enemy, to where that one last was when it dies first */
static void FireStep(Wisp* w, float dt)
{
    float q[3];
    if (w->target && Alive(w->target) && TargetPos(w->target, 0, q)) memcpy(w->to, q, 12);
    if (!WispGo(w, w->to, w->speed, dt) && Dist2(w->to, w->p) > 0.6f * 0.6f && g_now < w->until) return;
    float at[3] = {w->p[0], w->p[1], w->p[2]};
    WispEnd(w);
    BlastAt(g_blastType[B_SPIRIT], at, s_spiritRadius);
}

/* ---- X: Piercing Hex: the spirit (without one: she herself) throws a great ball of fire, which leaves a burning sphere ------ */
static struct { int on; float at[3]; double until, next; unsigned ticks; } g_zone[4];
static Wisp* Bolt(void) { for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind == W_BOLT && g_wisp[i].mine) return &g_wisp[i]; return NULL; }
static void HexBurst(Wisp* w, const char* how)
{
    float at[3] = {w->p[0], w->p[1], w->p[2]};
    int slot = 0;
    WispEnd(w);
    BlastAt(g_blastType[B_HEX], at, s_hexRadius);
    for (int i = 0; i < 4; i++) { if (!g_zone[i].on) { slot = i; break; } if (g_zone[i].until < g_zone[slot].until) slot = i; }
    g_zone[slot].on = 1;
    memcpy(g_zone[slot].at, at, 12);
    g_zone[slot].until = g_now + s_zoneSeconds;
    g_zone[slot].next = g_now + s_zoneEvery;
    g_zone[slot].ticks = 0;
    RingDraw(at, s_hexRadius, 1, s_zoneSeconds);
    if (KbInCoop()) { MsgBurst m = {1, {at[0], at[1], at[2]}, s_hexRadius, {s_zoneSeconds, 0, 0}}; KbSend(HF_TO_ALL, MSG_BURST, &m, sizeof m); }
    Log("Piercing Hex: bursts (%s) at %.1f %.1f %.1f and burns %.1f s", how, (double)at[0], (double)at[1], (double)at[2], (double)s_zoneSeconds);
}
static void HexKey(void)
{
    float from[3], to[3], cam[3], fwd[3], d;
    Wisp *w = Bolt(), *s = Spirit();
    if (w) { if (g_now - w->born >= 0.3) HexBurst(w, "her key"); return; }
    if (g_now < g_cd[1]) return;
    if (!View(cam, fwd, NULL) || !AimPoint(s_hexReach, to, NULL) || !Hands(from)) { Log("Piercing Hex: her view was not found (%s)", g_viewWhy); return; }
    if (s) memcpy(from, s->p, 12);
    /* an enemy under her aim, or it would pass him on its way from the spirit to the wall behind him */
    float along = sqrtf(Dist2(to, cam));
    uint32_t e = 0;
    for (int i = 0; i < g_nnear; i++)
    {
        float t = 0, off = 0;
        for (int k = 0; k < 3; k++) t += (g_near[i].p[k] - cam[k]) * fwd[k];
        for (int k = 0; k < 3; k++) { float o = g_near[i].p[k] - cam[k] - fwd[k] * t; off += o * o; }
        if (t < 2 || t >= along || off > (1 + t * 0.03f) * (1 + t * 0.03f) || !Alive(g_near[i].e)) continue;
        along = t; e = g_near[i].e; memcpy(to, g_near[i].p, 12);
    }
    d = sqrtf(Dist2(to, from));
    if (!WispStart(W_BOLT, from, to, 0, s_hexSpeed, d / s_hexSpeed + 1)) return;
    g_cd[1] = g_now + s_s2Cd;
    g_casts[1]++;
    Log("Piercing Hex: %s throws it %.0f m at %.0f m/s, %s %u", s ? "the spirit" : "she", (double)d, (double)s_hexSpeed, e ? "at entity" : "at her aim", e);
}
static void BoltStep(Wisp* w, float dt)
{
    float was[3] = {w->p[0], w->p[1], w->p[2]};
    int there = WispGo(w, w->to, w->speed, dt);
    float seg[3] = {w->p[0] - was[0], w->p[1] - was[1], w->p[2] - was[2]}, len2 = seg[0] * seg[0] + seg[1] * seg[1] + seg[2] * seg[2];
    /* the first enemy it comes within hex_touch m of, walls or not */
    for (int i = 0; i < g_nnear; i++)
    {
        float q[3], t = 0, c[3];
        if (!Alive(g_near[i].e) || !TargetPos(g_near[i].e, 0, q)) continue;
        if (len2 > 1e-6f) t = ((q[0] - was[0]) * seg[0] + (q[1] - was[1]) * seg[1] + (q[2] - was[2]) * seg[2]) / len2;
        t = fminf(fmaxf(t, 0), 1);
        for (int k = 0; k < 3; k++) c[k] = was[k] + seg[k] * t;
        if (Dist2(c, q) > s_hexTouch * s_hexTouch) continue;
        memcpy(w->p, c, 12);
        HexBurst(w, "met an enemy");
        return;
    }
    if (there || g_now >= w->until) HexBurst(w, "the end of its way");
}
static void HexFrame(void)
{
    for (int z = 0; z < 4; z++)
    {
        if (!g_zone[z].on) continue;
        if (g_now >= g_zone[z].next && g_now <= g_zone[z].until + 0.01)
        {
            g_zone[z].next += s_zoneEvery;
            BlastQuiet(g_blastType[B_ZONE], g_zone[z].at, s_hexRadius);
            if (g_zone[z].ticks++ % 2 == 0 && s_hexSlow > 0)
                for (int i = 0; i < g_nnear; i++)
                    if (Dist2(g_near[i].p, g_zone[z].at) < (s_hexRadius + 0.8f) * (s_hexRadius + 0.8f) && Alive(g_near[i].e)) Act("the fire's slow", KbStatus(g_near[i].e, HF_STATUS_FLAMER_SLOWED, s_hexSlow));
        }
        if (g_now > g_zone[z].until) { g_zone[z].on = 0; Log("Piercing Hex: the sphere is out after %u ticks", g_zone[z].ticks); }
    }
}

/* ---- C: Shadow Hunt -------------------------------------------------------------------------------------------------------- */
static double g_huntUntil;   /* no enemy near when she called it: the spirits still to come wait this long for one */
static int g_huntLeft;
static int Hunted(uint32_t e) { for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind == W_HUNTER && g_wisp[i].mine && g_wisp[i].target == e) return 1; return 0; }
/* the heaviest enemy within range no hunter is after (again: one already hunted, when there is no other) */
static uint32_t Prey(const float at[3], int again)
{
    int best = -1;
    for (int i = 0; i < g_nnear; i++)
        if (Dist2(g_near[i].p, at) <= s_huntRange * s_huntRange && (again || !Hunted(g_near[i].e)) && Alive(g_near[i].e) && (best < 0 || g_near[i].hp > g_near[best].hp)) best = i;
    return best < 0 ? 0 : g_near[best].e;
}
static int HuntCall(void)
{
    float from[3], me[3];
    int n = 0;
    if (!PlayerPose(me, NULL) || !Hands(from)) return 0;
    while (g_huntLeft > 0)
    {
        uint32_t e = Prey(me, 0);
        if (!e) break;
        float a = 0.785398f * (float)(g_huntLeft % 8), at[3] = {from[0] + cosf(a) * 1.4f, from[1] + sinf(a) * 1.4f, from[2] + 0.5f};
        if (!WispStart(W_HUNTER, at, at, e, s_huntSpeed, s_huntSeconds)) break;
        g_huntLeft--;
        n++;
    }
    return n;
}
static void HuntKey(void)
{
    if (g_now < g_cd[2]) return;
    g_cd[2] = g_now + s_s3Cd;
    g_huntLeft = s_huntCount;
    g_huntUntil = g_now + s_huntWait;
    g_casts[2]++;
    int n = HuntCall();
    Log("Shadow Hunt: %d spirits out of %d%s", n, s_huntCount, g_huntLeft ? "; the rest wait for more enemies" : "");
}
static void HunterStep(Wisp* w, float dt)
{
    float q[3];
    static unsigned told;
    if (!w->target || !Alive(w->target) || !TargetPos(w->target, 0, q))
    {
        uint32_t e = Prey(w->p, 0);
        if (!e) e = Prey(w->p, 1);
        w->target = e;
        if (!e || !TargetPos(e, 0, q)) { if (g_now >= w->until) WispEnd(w); return; }
        WispTell(w);
    }
    if (g_now >= w->until) { WispEnd(w); return; }
    float d2 = Dist2(q, w->p);
    if (!w->dash && d2 < 36) w->dash = g_now;
    /* it swerves a little on its way, straight once it dashes */
    if (!w->dash) { float t = (float)g_now * 3 + w->wobble; q[0] += 1.5f * cosf(t); q[1] += 1.5f * sinf(t); q[2] += 1; }
    if (g_now - w->born < 0.35) return;
    WispGo(w, q, w->dash ? w->speed * 2.3f : w->speed, dt);
    if (!w->dash || Dist2(q, w->p) > 1.0f) return;
    float at[3] = {w->p[0], w->p[1], w->p[2]};
    uint32_t e = w->target;
    int dazed = 0;
    WispEnd(w);
    BlastAt(g_blastType[B_HUNT], at, s_huntRadius);
    for (int i = 0; i < g_nnear; i++) if (Dist2(g_near[i].p, at) < (s_huntRadius + 0.5f) * (s_huntRadius + 0.5f)) { Daze(g_near[i].e, s_huntDaze); dazed++; }
    g_hunted++;
    if (told++ < 24) Log("Shadow Hunt: a spirit burst on entity %u; %d lose track of the squad for %.0f s", e, dazed, (double)s_huntDaze);
}
static void SkillsFrame(float dt)
{
    if (g_huntLeft > 0) { if (g_now >= g_huntUntil) g_huntLeft = 0; else if (g_nnear) HuntCall(); }
    for (int i = 0; i < WISPS; i++)
    {
        Wisp* w = &g_wisp[i];
        if (w->kind && w->mine) { if (w->kind == W_SPIRIT) SpiritStep(w, dt); else if (w->kind == W_BOLT) BoltStep(w, dt); else if (w->kind == W_FIRE) FireStep(w, dt); else HunterStep(w, dt); }
    }
    HexFrame();
}
static void SkillsForget(void)
{
    memset(g_zone, 0, sizeof g_zone);
    memset(g_daze, 0, sizeof g_daze);
    g_huntLeft = 0;
    g_nnear = g_nspots = 0;
    g_nearAt = -1;
}

/* ---- her blasts: rows of this mod's own (copies: the game's are untouched) ------------------------------------------------- */
static void BlastRows(HfMod* mod, HfEvent event, void* user)
{
    const int dmg[BLASTS] = {s_spiritDamage, s_hexDamage, s_zoneDamage, s_huntDamage}, ap[BLASTS] = {3, s_hexAp, s_hexAp, s_huntAp};
    const float push[BLASTS] = {5, 25, 0, 15};
    for (int i = 0; i < BLASTS; i++)
    {
        HfDamageInfo* d = g_blastDamage[i] ? (HfDamageInfo*)hf->damage_row(g_blastDamage[i]) : NULL;
        if (!d) { Log("%s: its damage row was not found", kBlastName[i]); continue; }
        d->standard_damage = dmg[i];
        d->durable_damage = dmg[i] / (i == B_SPIRIT ? 2 : 1);
        for (int k = 0; k < 4; k++) d->armor_penetration[k] = (uint32_t)ap[i];
        d->stagger = d->push_force = (uint32_t)push[i];
        d->demolition = i == B_HEX ? 30 : i == B_ZONE ? 0 : 10;
        Log("%s: %d damage, armour penetration %d", kBlastName[i], dmg[i], ap[i]);
    }
    /* a tick of the sphere twice a second: without the blast's picture (its row's particles, +0x38; the row is this mod's own) */
    static const uint64_t none = 0;
    uint8_t row[152];
    uintptr_t z = g_blastType[B_ZONE] && hf->explosion_row ? (uintptr_t)hf->explosion_row(g_blastType[B_ZONE]) : 0;
    if (!z || !ReadAt(z, row, sizeof row)) { Log("the sphere's row was not found: its ticks look like blasts"); return; }
    char hex[2 * 152 + 1];
    for (int i = 0; i < 152; i++) snprintf(hex + 2 * i, 3, "%02x", row[i]);
    Log("the sphere's row: %s", hex);
    hf->write(z + 0x38, &none, 8);
}
static void BlastsAdd(const HfApi* api, HfMod* mod)
{
    const uint32_t base[BLASTS] = {HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT, HF_EXPLOSION_G12_HIGH_EXPLOSIVE_DETONATION, HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT, HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT};
    const float r[BLASTS] = {s_spiritRadius, s_hexRadius, s_hexRadius, s_huntRadius};
    static char names[BLASTS][48];
    for (int i = 0; i < BLASTS; i++)
    {
        snprintf(names[i], sizeof names[i], "%s_damage", kBlastName[i]);
        HfDamage d = {sizeof d};
        d.base = i == B_HEX ? HF_DAMAGE_G12_HIGH_EXPLOSIVE_DETONATION : HF_DAMAGE_EAGLE_110MM_ROCKET_PODS_AND_1_OTHER_367;
        d.name = names[i];
        g_blastDamage[i] = api->add_damage(mod, &d);
        HfExplosion x = {sizeof x};
        x.base = base[i];
        x.name = kBlastName[i];
        x.damage = g_blastDamage[i];
        x.inner_radius = r[i] * (i == B_ZONE ? 0.95f : 0.4f);
        x.outer_radius = r[i];
        x.shockwave_radius = r[i];
        g_blastType[i] = g_blastDamage[i] ? api->add_explosion(mod, &x) : 0;
        if (!g_blastType[i]) api->log(mod, "%s: refused: that blast does nothing", kBlastName[i]);
    }
    if (api->on(mod, HF_EVENT_PROJECTILES_READY, BlastRows, NULL)) api->log(mod, "her blasts' numbers can't be set");
}
