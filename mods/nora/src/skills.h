/* Her skills: the spirit (Z), the piercing hex (X), the hunt (C). Her machine flies them (wisps.h) and sets off the blasts
 * (kb_act.h: a joiner's through the host). */
enum { B_SPIRIT, B_HEX1, B_HEX2, B_HUNT, BLASTS };
static uint32_t g_blastType[BLASTS], g_blastDamage[BLASTS];
static const char* const kBlastName[BLASTS] = {"yui/nora/spirit", "yui/nora/hex_first", "yui/nora/hex_second", "yui/nora/hunt"};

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
static Wisp* Spirit(void) { for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind == W_SPIRIT && g_wisp[i].mine) return &g_wisp[i]; return NULL; }
static void SpiritKey(void)
{
    float at[3], from[3];
    Wisp* w = Spirit();
    if (!w && g_now < g_cd[0]) return;
    if (!AimPoint(s_spiritReach, at, NULL) || !Hands(from)) { Log("Spirit Pursuit: her view was not found (%s)", g_viewWhy); return; }
    at[2] += 1.6f;
    if (w) { memcpy(w->to, at, 12); WispTell(w); Log("Spirit Pursuit: sent to %.1f %.1f %.1f", (double)at[0], (double)at[1], (double)at[2]); return; }
    if (!(w = WispStart(W_SPIRIT, from, at, 0, s_spiritSpeed, s_spiritSeconds))) return;
    w->next = g_now + 0.6;
    g_casts[0]++;
    Log("Spirit Pursuit: a spirit for %.0f s, to %.1f %.1f %.1f (%.0f m off)", (double)s_spiritSeconds, (double)at[0], (double)at[1], (double)at[2], (double)sqrtf(Dist2(at, from)));
}
static void SpiritStep(Wisp* w, float dt)
{
    static unsigned told;
    if (g_now >= w->until) { Log("Spirit Pursuit: the spirit is gone (%u shots)", g_shots); WispEnd(w); g_cd[0] = g_now + s_s1Cd; return; }
    WispGo(w, w->to, w->speed, dt);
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
    if (!TargetPos(g_near[best].e, 0, q)) return;
    LineDraw(w->p, q);
    if (KbInCoop()) { MsgBurst m = {2, {q[0], q[1], q[2]}, 1, {w->p[0], w->p[1], w->p[2]}}; KbSend(HF_TO_ALL, MSG_BURST, &m, sizeof m); }
    BlastAt(g_blastType[B_SPIRIT], q, s_spiritRadius);
    g_shots++;
    if (told++ < 12) Log("Spirit Pursuit: a shot at entity %u, %.0f m from the spirit", g_near[best].e, (double)sqrtf(bd));
}

/* ---- X: Piercing Hex ------------------------------------------------------------------------------------------------------ */
static struct { int on; float at[3]; double when; } g_hexNext[4];
static Wisp* Bolt(void) { for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind == W_BOLT && g_wisp[i].mine) return &g_wisp[i]; return NULL; }
static void HexBurst(Wisp* w, const char* how)
{
    float at[3] = {w->p[0], w->p[1], w->p[2]};
    int slowed = 0;
    WispEnd(w);
    BlastAt(g_blastType[B_HEX1], at, s_hexRadius);
    for (int i = 0; i < g_nnear; i++)
        if (Dist2(g_near[i].p, at) < (s_hexRadius + 0.8f) * (s_hexRadius + 0.8f) && Alive(g_near[i].e) && s_hexSlow > 0)
        {
            Act("the hex's slow", KbStatus(g_near[i].e, HF_STATUS_FLAMER_SLOWED, s_hexSlow));
            slowed++;
        }
    for (int i = 0; i < 4; i++) if (!g_hexNext[i].on) { g_hexNext[i].on = 1; memcpy(g_hexNext[i].at, at, 12); g_hexNext[i].when = g_now + s_hexDelay; break; }
    RingDraw(at, s_hexRadius, 1, s_hexDelay);
    if (KbInCoop()) { MsgBurst m = {1, {at[0], at[1], at[2]}, s_hexRadius, {0, 0, 0}}; KbSend(HF_TO_ALL, MSG_BURST, &m, sizeof m); }
    Log("Piercing Hex: bursts (%s) at %.1f %.1f %.1f, %d slowed", how, (double)at[0], (double)at[1], (double)at[2], slowed);
}
static void HexKey(void)
{
    float from[3], to[3], cam[3], fwd[3], d = 0;
    Wisp* w = Bolt();
    if (w) { if (g_now - w->born >= 0.3) HexBurst(w, "her key"); return; }
    if (g_now < g_cd[1]) return;
    if (!View(cam, fwd, NULL) || !Hands(from)) { Log("Piercing Hex: her view was not found (%s)", g_viewWhy); return; }
    for (int k = 0; k < 3; k++) { to[k] = cam[k] + fwd[k] * (s_hexReach + 4); d += (to[k] - from[k]) * (to[k] - from[k]); }
    d = sqrtf(d);
    for (int k = 0; k < 3; k++) to[k] = from[k] + (to[k] - from[k]) / d * s_hexReach;
    if (!WispStart(W_BOLT, from, to, 0, s_hexSpeed, s_hexReach / s_hexSpeed + 1)) return;
    g_cd[1] = g_now + s_s2Cd;
    g_casts[1]++;
    Log("Piercing Hex: a bolt, %.0f m at %.0f m/s", (double)s_hexReach, (double)s_hexSpeed);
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
    for (int i = 0; i < 4; i++)
        if (g_hexNext[i].on && g_now >= g_hexNext[i].when) { g_hexNext[i].on = 0; BlastAt(g_blastType[B_HEX2], g_hexNext[i].at, s_hexRadius); Log("Piercing Hex: the second burst"); }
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
        if (w->kind && w->mine) { if (w->kind == W_SPIRIT) SpiritStep(w, dt); else if (w->kind == W_BOLT) BoltStep(w, dt); else HunterStep(w, dt); }
    }
    HexFrame();
}
static void SkillsForget(void)
{
    memset(g_hexNext, 0, sizeof g_hexNext);
    memset(g_daze, 0, sizeof g_daze);
    g_huntLeft = 0;
    g_nnear = g_nspots = 0;
    g_nearAt = -1;
}

/* ---- her blasts: rows of this mod's own (copies: the game's are untouched) ------------------------------------------------- */
static void BlastRows(HfMod* mod, HfEvent event, void* user)
{
    const int dmg[BLASTS] = {s_spiritDamage, s_hexDamage1, s_hexDamage2, s_huntDamage}, ap[BLASTS] = {3, 3, s_hexAp, s_huntAp};
    const float push[BLASTS] = {5, 10, 25, 15};
    for (int i = 0; i < BLASTS; i++)
    {
        HfDamageInfo* d = g_blastDamage[i] ? (HfDamageInfo*)hf->damage_row(g_blastDamage[i]) : NULL;
        if (!d) { Log("%s: its damage row was not found", kBlastName[i]); continue; }
        d->standard_damage = dmg[i];
        d->durable_damage = dmg[i] / (i == B_HEX2 || i == B_HUNT ? 1 : 2);
        for (int k = 0; k < 4; k++) d->armor_penetration[k] = (uint32_t)ap[i];
        d->stagger = d->push_force = (uint32_t)push[i];
        d->demolition = i == B_HEX2 ? 30 : 10;
        Log("%s: %d damage, armour penetration %d", kBlastName[i], dmg[i], ap[i]);
    }
}
static void BlastsAdd(const HfApi* api, HfMod* mod)
{
    const uint32_t base[BLASTS] = {HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT, HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT, HF_EXPLOSION_G12_HIGH_EXPLOSIVE_DETONATION, HF_EXPLOSION_ORBITAL_GATLING_BARRAGE_SHELL_IMPACT};
    const float r[BLASTS] = {s_spiritRadius, s_hexRadius, s_hexRadius, s_huntRadius};
    static char names[BLASTS][48];
    for (int i = 0; i < BLASTS; i++)
    {
        snprintf(names[i], sizeof names[i], "%s_damage", kBlastName[i]);
        HfDamage d = {sizeof d};
        d.base = i == B_HEX2 ? HF_DAMAGE_G12_HIGH_EXPLOSIVE_DETONATION : HF_DAMAGE_EAGLE_110MM_ROCKET_PODS_AND_1_OTHER_367;
        d.name = names[i];
        g_blastDamage[i] = api->add_damage(mod, &d);
        HfExplosion x = {sizeof x};
        x.base = base[i];
        x.name = kBlastName[i];
        x.damage = g_blastDamage[i];
        x.inner_radius = r[i] * 0.4f;
        x.outer_radius = r[i];
        x.shockwave_radius = r[i];
        g_blastType[i] = g_blastDamage[i] ? api->add_explosion(mod, &x) : 0;
        if (!g_blastType[i]) api->log(mod, "%s: refused: that blast does nothing", kBlastName[i]);
    }
    if (api->on(mod, HF_EVENT_PROJECTILES_READY, BlastRows, NULL)) api->log(mod, "her blasts' numbers can't be set");
}
