/* Her spirits and what they look like. One list of wisps for the spirit (Z), the bolt (X) and the hunters (C), of every
 * player: the machine of the player who called one flies it and sets off its blasts; the others are told of it once (MSG_WISP) and
 * fly a picture of it, and are told when it bursts (MSG_BURST), which also names the blast as hers, so it spares Helldivers.
 *
 * Drawn by this mod's own shaders on cards turned to the camera (HellForge's "refract" host; unit calls, the card's pose and
 * the number read back from its roll are Macchiato's, fx.h there). */
enum { W_NONE, W_SPIRIT, W_BOLT, W_HUNTER };
#define WISPS 40
#define RINGS 24
#define LINES 10
#define MSG_WISP 0x31574E4Fu    /* "ONW1" */
#define MSG_BURST 0x31424E4Fu   /* "ONB1" */
typedef struct { uint32_t kind, id, target; float from[3], to[3], speed, seconds; } MsgWisp;   /* kind | 0x100: gone */
typedef struct { uint32_t what; float at[3], radius, from[3]; } MsgBurst;   /* what: 0 a blast, 1 the hex's gathering, 2 a line from `from` */
typedef struct Wisp
{
    int kind, mine, shown;
    uint32_t id, unit, target, caster;
    float p[3], to[3], v[3], speed, wobble;
    double born, until, next, dash;
} Wisp;
static Wisp g_wisp[WISPS];
static uint32_t g_wispId;
static struct { uint32_t unit; int shown, gather; double start; float at[3], r, seconds; } g_ring[RINGS];
static struct { uint32_t unit; int shown; double start; float from[3], to[3]; } g_line[LINES];

#define UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
static HfFn_WorldSpawnUnit s_spawnUnit;
static HfFn_MainWorld s_mainWorld;
static HfFn_UnitSetUnitVisibility s_unitShow;
static HfFn_UnitSetLocalPose s_setPose;
static HfFn_CanGetResource s_canGet;
static int g_fxReady;
static uint64_t g_wispRes, g_ringRes, g_gatherRes, g_lineRes;
static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static void WispInstall(void)
{
    s_spawnUnit = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    s_mainWorld = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    s_unitShow = (HfFn_UnitSetUnitVisibility)Fn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    s_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    s_canGet = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    if (hf->resource_hash)
    {
        g_wispRes = hf->resource_hash("yui/nora/wisp");
        g_ringRes = hf->resource_hash("yui/nora/ring");
        g_gatherRes = hf->resource_hash("yui/nora/gather");
        g_lineRes = hf->resource_hash("yui/nora/line");
    }
    g_fxReady = s_spawnUnit && s_mainWorld && s_unitShow && s_setPose && s_canGet && g_wispRes && g_ringRes && g_gatherRes && g_lineRes;
}
/* a pose is 16 floats: the unit's x, y and z axes, its place, its size on each axis, 0 */
static uint32_t FxSpawn(uint64_t res, const float l[16])
{
    static unsigned told;
    void* world = g_fxReady && (s_canGet(UNIT_TYPE, res) & 1) ? s_mainWorld() : NULL;
    float at[16] = {l[0], l[1], l[2], 0, l[3], l[4], l[5], 0, l[6], l[7], l[8], 0, l[9], l[10], l[11], 1};
    uint64_t r = res, name = 0;
    uint32_t unit = 0;
    void* u = world ? s_spawnUnit(world, &r, &name, at, 0, 0, 1, 0) : NULL;
    if ((!u || !ReadAt((uintptr_t)u + 8, &unit, 4) || !unit) && told++ < 4) Log("her spirits: a picture did not spawn (the mod's data did not build: the session's log says why)");
    return unit;
}
static void FxShow(uint32_t unit, int* shown, int on) { if (unit && *shown != on) { s_unitShow(unit, (uint8_t)on, 1); *shown = on; } }
/* a card at `at` facing this machine's camera, `w` across, rolled to tell its shader p (0 to 1) */
static int FacePose(const float at[3], float w, float p, float out[16])
{
    float cam[3], fwd[3], roll = 0.1745329f + 2.7925268f * fminf(fmaxf(p, 0), 1);
    if (!View(cam, fwd, NULL)) return 0;
    float right[3] = {fwd[1], -fwd[0], 0}, h = sqrtf(right[0] * right[0] + right[1] * right[1]);
    if (!(h > 0.01f)) return 0;
    right[0] /= h; right[1] /= h;
    float up[3] = {right[1] * fwd[2] - right[2] * fwd[1], right[2] * fwd[0] - right[0] * fwd[2], right[0] * fwd[1] - right[1] * fwd[0]};
    float c = cosf(roll), s = sinf(roll), x[3], z[3];
    for (int k = 0; k < 3; k++) { x[k] = c * right[k] + s * up[k]; z[k] = c * up[k] - s * right[k]; }
    float pose[16] = {x[0], x[1], x[2], fwd[0], fwd[1], fwd[2], z[0], z[1], z[2], at[0], at[1], at[2], w, 1, w, 0};
    memcpy(out, pose, sizeof pose);
    return 1;
}
static int LinePose(int i, float p, float out[16])
{
    float cam[3], fwd[3], x[3], v[3], z[3], y[3], len = 0, far_ = 0, n = 0;
    if (!View(cam, fwd, NULL)) return 0;
    for (int k = 0; k < 3; k++) { x[k] = g_line[i].to[k] - g_line[i].from[k]; len += x[k] * x[k]; v[k] = (g_line[i].from[k] + g_line[i].to[k]) * 0.5f - cam[k]; far_ += v[k] * v[k]; }
    len = sqrtf(len); far_ = sqrtf(far_);
    if (!(len > 0.3f) || !(far_ > 0.01f)) return 0;
    for (int k = 0; k < 3; k++) { x[k] /= len; v[k] /= far_; }
    z[0] = x[1] * v[2] - x[2] * v[1]; z[1] = x[2] * v[0] - x[0] * v[2]; z[2] = x[0] * v[1] - x[1] * v[0];
    n = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (!(n > 0.004f)) return 0;
    for (int k = 0; k < 3; k++) z[k] /= n;
    y[0] = z[1] * x[2] - z[2] * x[1]; y[1] = z[2] * x[0] - z[0] * x[2]; y[2] = z[0] * x[1] - z[1] * x[0];
    float w = fminf(fmaxf(far_ * 0.035f, 0.2f), 1.2f) * (1 - p * p);
    float pose[16] = {x[0], x[1], x[2], y[0], y[1], y[2], z[0], z[1], z[2], (g_line[i].from[0] + g_line[i].to[0]) * 0.5f, (g_line[i].from[1] + g_line[i].to[1]) * 0.5f,
                      (g_line[i].from[2] + g_line[i].to[2]) * 0.5f, len / 0.9238f, 1, fmaxf(w, 0.004f) / 0.36f, 0};
    memcpy(out, pose, sizeof pose);
    return 1;
}
#define LINE_SECONDS 0.45
static void LineDraw(const float from[3], const float to[3])
{
    int slot = 0;
    for (int i = 0; i < LINES; i++) if (g_line[i].start < g_line[slot].start) slot = i;
    memcpy(g_line[slot].from, from, 12);
    memcpy(g_line[slot].to, to, 12);
    g_line[slot].start = g_now;
}
/* a ring thrown out to r (gather: drawn in from r instead, over `seconds`) */
static void RingDraw(const float at[3], float r, int gather, float seconds)
{
    int slot = -1;
    for (int i = 0; i < RINGS; i++)   /* a unit draws one of the two pictures: the slots are split */
        if ((i < 6) == (gather != 0) && (slot < 0 || g_ring[i].start < g_ring[slot].start)) slot = i;
    memcpy(g_ring[slot].at, at, 12);
    g_ring[slot].r = r;
    g_ring[slot].gather = gather;
    g_ring[slot].seconds = seconds;
    g_ring[slot].start = g_now;
}
static void WispPuff(const float at[3]) { float p[3] = {at[0], at[1], at[2] + 0.15f}; RingDraw(p, 1.1f, 0, 0.35f); }

/* ---- her blasts: they spare every Helldiver and friend (Mostima's test), on every machine that knows of them ------- */
#define OWNB 64
static struct { float p[3], r; double at; } g_own[OWNB];
static unsigned g_ownN, g_blasts, g_spared;
static void OwnBlastAt(const float at[3], float r)
{
    unsigned k = g_ownNext++ % KB_OWN_SLOTS;
    memcpy(g_ownPos[k], at, 12);
    atomic_store(&g_ownEmp[k], 0);
    atomic_store(&g_ownMs[k], GetTickCount64());
    k = g_ownN++ % OWNB;
    memcpy(g_own[k].p, at, 12);
    g_own[k].r = r;
    g_own[k].at = g_now;
}
static int NearOwnBlast(const float at[3])
{
    for (int i = 0; i < OWNB; i++) if (g_own[i].at > 0 && g_now - g_own[i].at <= 1.0 && Dist2(at, g_own[i].p) <= (g_own[i].r + 3) * (g_own[i].r + 3)) return 1;
    return 0;
}
static struct { uint32_t type; float p[3], r; double until; } g_retry[32];
static int g_retryN;
/* the others learn of the blast before the host is asked for it, so it spares them */
static void BlastTell(const float at[3], float r)
{
    MsgBurst m = {0, {at[0], at[1], at[2]}, r, {0, 0, 0}};
    if (KbInCoop()) KbSend(HF_TO_ALL, MSG_BURST, &m, sizeof m);
}
static void BlastAt(uint32_t type, const float at[3], float r)
{
    OwnBlastAt(at, r);
    RingDraw(at, r, 0, 0.5f);
    BlastTell(at, r);
    int a = type ? KbBlast(type, at) : 0;
    if (a == HF_ACT_WAITING && g_retryN < 32) { g_retry[g_retryN].type = type; memcpy(g_retry[g_retryN].p, at, 12); g_retry[g_retryN].r = r; g_retry[g_retryN++].until = g_now + 2; return; }
    if (Act("a blast of hers", a)) g_blasts++;
}
static void RetryFrame(void)
{
    for (int i = 0; i < g_retryN; i++)
    {
        int a = KbBlast(g_retry[i].type, g_retry[i].p);
        if (a == HF_ACT_WAITING && g_now <= g_retry[i].until) continue;
        if (a != HF_ACT_WAITING) { OwnBlastAt(g_retry[i].p, g_retry[i].r); g_blasts++; }
        g_retry[i] = g_retry[--g_retryN];
        i--;
    }
}

/* ---- the list ----------------------------------------------------------------------------------------------------- */
static Wisp* WispNew(int kind)
{
    for (int i = 0; i < WISPS; i++)
        if (!g_wisp[i].kind)
        {
            uint32_t unit = g_wisp[i].unit;
            int shown = g_wisp[i].shown;
            memset(&g_wisp[i], 0, sizeof g_wisp[i]);
            g_wisp[i].unit = unit; g_wisp[i].shown = shown;
            g_wisp[i].kind = kind;
            g_wisp[i].born = g_now;
            g_wisp[i].wobble = (float)i * 1.7f;
            return &g_wisp[i];
        }
    return NULL;
}
static void WispTell(const Wisp* w)
{
    MsgWisp m = {(uint32_t)w->kind, w->id, w->target ? NetOf(w->target) : 0, {w->p[0], w->p[1], w->p[2]}, {w->to[0], w->to[1], w->to[2]}, w->speed, (float)(w->until - g_now)};
    if (KbInCoop()) KbSend(HF_TO_ALL, MSG_WISP, &m, sizeof m);
}
static Wisp* WispStart(int kind, const float from[3], const float to[3], uint32_t target, float speed, float seconds)
{
    Wisp* w = WispNew(kind);
    if (!w) return NULL;
    w->mine = 1;
    w->id = ++g_wispId;
    w->caster = atomic_load(&g_avatar);
    w->target = target;
    w->speed = speed;
    w->until = g_now + seconds;
    memcpy(w->p, from, 12);
    memcpy(w->to, to, 12);
    WispTell(w);
    return w;
}
static void WispEnd(Wisp* w)
{
    if (w->mine && KbInCoop()) { MsgWisp m = {(uint32_t)w->kind | 0x100u, w->id, 0, {w->p[0], w->p[1], w->p[2]}, {0, 0, 0}, 0, 0}; KbSend(HF_TO_ALL, MSG_WISP, &m, sizeof m); }
    w->kind = W_NONE;
}
static void WispMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    MsgWisp m;
    float at[3];
    (void)peer; (void)bytes;
    memcpy(&m, payload, sizeof m);
    if (!caster || caster == atomic_load(&g_avatar)) return;
    if (m.kind & 0x100u) { for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind && !g_wisp[i].mine && g_wisp[i].caster == caster && g_wisp[i].id == m.id) g_wisp[i].kind = W_NONE; return; }
    if (m.kind < W_SPIRIT || m.kind > W_HUNTER || !KbFinite(m.from, 3) || !KbFinite(m.to, 3) || !isfinite(m.speed) || !isfinite(m.seconds)) return;
    if (m.speed < 0 || m.speed > 200 || m.seconds < 0 || m.seconds > 600 || !UnitNode(UnitOf(caster), 0, at) || Dist2(at, m.from) > 30 * 30 || Dist2(at, m.to) > 300 * 300) return;
    Wisp* w = NULL;
    for (int i = 0; i < WISPS; i++) if (g_wisp[i].kind == (int)m.kind && !g_wisp[i].mine && g_wisp[i].caster == caster && g_wisp[i].id == m.id) w = &g_wisp[i];
    if (w) { memcpy(w->to, m.to, 12); w->until = g_now + m.seconds; return; }   /* the spirit, sent somewhere else */
    if (!(w = WispNew((int)m.kind))) return;
    w->id = m.id; w->caster = caster; w->speed = m.speed; w->until = g_now + m.seconds;
    w->target = m.target ? EntityOfNet(m.target) : 0;
    memcpy(w->p, m.from, 12);
    memcpy(w->to, m.to, 12);
}
static void BurstMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    MsgBurst m;
    float at[3];
    (void)peer; (void)bytes;
    memcpy(&m, payload, sizeof m);
    if (!caster || caster == atomic_load(&g_avatar) || !KbFinite(m.at, 3) || !KbFinite(m.from, 3) || !isfinite(m.radius) || m.radius < 0 || m.radius > 30) return;
    if (!UnitNode(UnitOf(caster), 0, at) || Dist2(at, m.at) > 300 * 300) return;
    if (m.what == 0) { OwnBlastAt(m.at, m.radius); RingDraw(m.at, m.radius, 0, 0.5f); }
    else if (m.what == 1) RingDraw(m.at, m.radius, 1, 2);
    else if (m.what == 2) LineDraw(m.from, m.at);
}
/* toward a place at no more than `speed`; 1 when there */
static int WispGo(Wisp* w, const float to[3], float speed, float dt)
{
    float d[3] = {to[0] - w->p[0], to[1] - w->p[1], to[2] - w->p[2]}, n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), step = speed * dt;
    if (n <= step || n < 0.02f) { memcpy(w->p, to, 12); return 1; }
    for (int k = 0; k < 3; k++) w->p[k] += d[k] / n * step;
    return 0;
}
/* the others' wisps: a picture that flies as told */
static void WispFar(Wisp* w, float dt)
{
    float q[3];
    if (g_now >= w->until) { w->kind = W_NONE; return; }
    if (w->kind == W_HUNTER && w->target && TargetPos(w->target, 0, q)) WispGo(w, q, Dist2(q, w->p) < 36 ? w->speed * 2.3f : w->speed, dt);
    else WispGo(w, w->to, w->speed, dt);
}
static void WispDraw(void)
{
    float l[16];
    if (!g_fxReady) return;
    for (int i = 0; i < WISPS; i++)
    {
        Wisp* w = &g_wisp[i];
        int on = 0;
        if (w->kind)
        {
            float age = (float)(g_now - w->born), left = (float)(w->until - g_now), t = (float)g_now + w->wobble;
            float at[3] = {w->p[0], w->p[1], w->p[2] + (w->kind == W_BOLT ? 0 : 0.12f * sinf(t * 2.1f))};
            float size = (w->kind == W_SPIRIT ? 1.7f : w->kind == W_BOLT ? 1.5f : 1.15f) * s_wispSize * fminf(1, 0.2f + age * 4) * fminf(1, fmaxf(left, 0) * 2 + 0.15f);
            on = FacePose(at, size, w->kind == W_SPIRIT ? 0.1f : w->kind == W_BOLT ? 0.9f : 0.5f, l);   /* the shader's look: calm, angry, sharp */
            if (on && !w->unit) { w->unit = FxSpawn(g_wispRes, l); w->shown = w->unit != 0; }
            if (on && w->unit) s_setPose(w->unit, 0, l);
        }
        FxShow(w->unit, &w->shown, on);
    }
    for (int i = 0; i < RINGS; i++)
    {
        float p = g_ring[i].start > 0 ? (float)((g_now - g_ring[i].start) / g_ring[i].seconds) : 1;
        int on = p >= 0 && p < 1 && FacePose(g_ring[i].at, g_ring[i].r * 2.1f, p, l);
        if (on && !g_ring[i].unit) { g_ring[i].unit = FxSpawn(g_ring[i].gather ? g_gatherRes : g_ringRes, l); g_ring[i].shown = g_ring[i].unit != 0; }
        if (on && g_ring[i].unit) s_setPose(g_ring[i].unit, 0, l);
        FxShow(g_ring[i].unit, &g_ring[i].shown, on);
    }
    for (int i = 0; i < LINES; i++)
    {
        float p = g_line[i].start > 0 ? (float)((g_now - g_line[i].start) / LINE_SECONDS) : 1;
        int on = p >= 0 && p < 1 && LinePose(i, p, l);
        if (on && !g_line[i].unit) { g_line[i].unit = FxSpawn(g_lineRes, l); g_line[i].shown = g_line[i].unit != 0; }
        if (on && g_line[i].unit) s_setPose(g_line[i].unit, 0, l);
        FxShow(g_line[i].unit, &g_line[i].shown, on);
    }
}
/* a mission's end takes its world's units with it: nothing kept, nothing touched */
static void WispForget(void)
{
    memset(g_wisp, 0, sizeof g_wisp);
    memset(g_ring, 0, sizeof g_ring);
    memset(g_line, 0, sizeof g_line);
    memset(g_own, 0, sizeof g_own);
    g_retryN = 0;
}
