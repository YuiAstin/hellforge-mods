/* What her ice looks like: the bubble of her Frost Barrier and the burst of a shattered enemy (or of the barrier, broken).
 * Both are units of this mod drawn by its own shaders (shaders/, HellForge's "refract" host: the scene behind, bent and iced
 * over; all maths, no pictures, so they are sharp at any size), spawned on this machine only and posed each frame. A shader gets no numbers from a mod, so each reads one back from
 * how its unit is turned, which its round shape does not show: the bubble's damage from its turn about its upright, the
 * burst's progress from its card's roll.
 *
 * Co-op: a thaw told by the machine that shattered an enemy (cold.h) plays the burst on the others; the barrier is told
 * by MsgBarrier. Unit calls, FacePose and the card pool are Lappland's (this repo). */
#define FX_BURSTS 12
#define FX_BUBBLES 4
#define FX_TRACERS 8
#define MSG_TRACER 0x3154434Du    /* "MCT1" */
typedef struct { float from[3], to[3]; } MsgTracer;
#define MSG_BARRIER 0x3142434Du   /* "MCB1" */
typedef struct { float seconds, left; } MsgBarrier;   /* left: share of the barrier, 0 to 1; seconds 0: gone, and left < 0: broken */
#define UNIT_TYPE UINT64_C(0xE0A48D0BE9A7453F)
static HfFn_WorldSpawnUnit s_spawnUnit;
static HfFn_MainWorld s_mainWorld;
static HfFn_UnitSetUnitVisibility s_unitShow;
static HfFn_UnitSetLocalPose s_setPose;
static HfFn_CanGetResource s_canGet;
static int g_fxReady;
static uint64_t g_bubbleRes, g_burstRes, g_tracerRes;
static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static void FxInstall(void)
{
    s_spawnUnit = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    s_mainWorld = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    s_unitShow = (HfFn_UnitSetUnitVisibility)Fn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    s_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    s_canGet = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    g_bubbleRes = hf->resource_hash ? hf->resource_hash("yui/macchiato/frost_bubble") : 0;
    g_burstRes = hf->resource_hash ? hf->resource_hash("yui/macchiato/ice_burst") : 0;
    g_tracerRes = hf->resource_hash ? hf->resource_hash("yui/macchiato/alert_tracer") : 0;
    g_fxReady = s_spawnUnit && s_mainWorld && s_unitShow && s_setPose && s_canGet && g_bubbleRes && g_burstRes;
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
    if (!u || !ReadAt((uintptr_t)u + 8, &unit, 4) || !unit) { if (told++ < 3) Log("her ice: %s did not spawn (the mod's data did not build: the session's log says why)", res == g_burstRes ? "a burst" : res == g_tracerRes ? "a tracer" : "the bubble"); return 0; }
    return unit;
}
static struct { uint32_t unit; int shown; double start; float at[3], size; } g_burst[FX_BURSTS];
static struct { uint32_t unit, avatar; int shown; double since, until; float left; } g_bubble[FX_BUBBLES];   /* 0: her own */
/* a card at `at` facing this machine's camera, `w` across, rolled by `roll` (radians) */
static int FacePose(const float at[3], float w, float roll, float out[16])
{
    float cam[3], fwd[3];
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
/* Alert's shot: a white and blue line from her to what she answers, thinning away in TRACER_SECONDS (its round itself is
 * unseen). A card along the line, turned to this machine's camera; its width is all that changes, so its shader needs no number. */
#define TRACER_SECONDS 0.8
static struct { uint32_t unit; int shown; double start; float from[3], to[3]; } g_tracer[FX_TRACERS];
static int TracerPose(int i, float p, float out[16])
{
    float cam[3], fwd[3], x[3], v[3], z[3], y[3], len = 0, far_ = 0, n = 0;
    if (!View(cam, fwd, NULL)) return 0;
    for (int k = 0; k < 3; k++) { x[k] = g_tracer[i].to[k] - g_tracer[i].from[k]; len += x[k] * x[k]; v[k] = (g_tracer[i].from[k] + g_tracer[i].to[k]) * 0.5f - cam[k]; far_ += v[k] * v[k]; }
    len = sqrtf(len); far_ = sqrtf(far_);
    if (!(len > 0.3f) || !(far_ > 0.01f)) return 0;
    for (int k = 0; k < 3; k++) { x[k] /= len; v[k] /= far_; }
    z[0] = x[1] * v[2] - x[2] * v[1]; z[1] = x[2] * v[0] - x[0] * v[2]; z[2] = x[0] * v[1] - x[1] * v[0];
    n = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (!(n > 0.004f)) return 0;   /* seen end on: nothing to show */
    for (int k = 0; k < 3; k++) z[k] /= n;
    y[0] = z[1] * x[2] - z[2] * x[1]; y[1] = z[2] * x[0] - z[0] * x[2]; y[2] = z[0] * x[1] - z[1] * x[0];
    /* as wide on the screen at any distance, within reason */
    float w = fminf(fmaxf(far_ * 0.04f, 0.25f), 1.4f) * (1 - p * p);
    /* the burst's own card (eight sides, 0.92 across), stretched: its middle band is the line (shaders/tracer.hlsl) */
    float pose[16] = {x[0], x[1], x[2], y[0], y[1], y[2], z[0], z[1], z[2], (g_tracer[i].from[0] + g_tracer[i].to[0]) * 0.5f, (g_tracer[i].from[1] + g_tracer[i].to[1]) * 0.5f,
                      (g_tracer[i].from[2] + g_tracer[i].to[2]) * 0.5f, len / 0.9238f, 1, fmaxf(w, 0.004f) / 0.36f, 0};
    memcpy(out, pose, sizeof pose);
    return 1;
}
static void Tracer(const float from[3], const float to[3])
{
    float l[16];
    int slot = 0;
    if (!s_tracerFx || !g_fxReady || !g_tracerRes) return;
    for (int i = 0; i < FX_TRACERS; i++)
    {
        if (!g_tracer[i].shown) { slot = i; if (g_tracer[i].unit) break; }
        else if (g_tracer[slot].shown && g_tracer[i].start < g_tracer[slot].start) slot = i;
    }
    memcpy(g_tracer[slot].from, from, 12);
    /* beside and under her eyes, not out of them: aiming down her sights she would see it end on, as nothing */
    float sx = to[1] - from[1], sy = from[0] - to[0], sn = sqrtf(sx * sx + sy * sy);
    if (sn > 0.01f) { g_tracer[slot].from[0] += sx / sn * 0.30f; g_tracer[slot].from[1] += sy / sn * 0.30f; }
    g_tracer[slot].from[2] -= 0.22f;
    memcpy(g_tracer[slot].to, to, 12);
    g_tracer[slot].start = g_now;
    if (!TracerPose(slot, 0, l)) { static unsigned no; if (no++ < 3) Log("Alert's tracer: no pose (the camera is not known, or it is seen end on)"); return; }
    if (!g_tracer[slot].unit && !(g_tracer[slot].unit = FxSpawn(g_tracerRes, l))) return;
    s_setPose(g_tracer[slot].unit, 0, l);
    if (!g_tracer[slot].shown) { s_unitShow(g_tracer[slot].unit, 1, 1); g_tracer[slot].shown = 1; }
    static unsigned told;
    if (told++ < 6) Log("Alert's tracer: unit %08x, %.1f m long, from %.1f %.1f %.1f", g_tracer[slot].unit, (double)l[12], (double)from[0], (double)from[1], (double)from[2]);
}
static void (*fx_tracer_heard)(uint32_t caster);   /* (the kit's: the shot's sound at whoever fired) */
static void TracerMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    MsgTracer m;
    float at[3];
    uint8_t d[24];
    (void)peer; (void)bytes;
    memcpy(&m, payload, sizeof m);
    for (int k = 0; k < 3; k++) if (!isfinite(m.from[k]) || !isfinite(m.to[k])) return;
    /* from the sender's own Helldiver, and no farther than Alert reaches */
    if (!caster || caster == atomic_load(&g_avatar) || !Descriptor(caster, d) || !UnitNode(Word(d + 12), 0, at) || Dist2(m.from, at) > 5 * 5 || Dist2(m.from, m.to) > 600 * 600) return;
    Tracer(m.from, m.to);
    if (fx_tracer_heard) fx_tracer_heard(caster);
}
#define BURST_SECONDS 0.55
static float BurstRoll(float p) { return 0.1745329f + 2.7925268f * p; }   /* 10 to 170 degrees: the shader's progress */
static void Burst(const float at[3], float size)
{
    float l[16];
    int slot = 0;
    if (!s_shatterFx || !g_fxReady || !FacePose(at, size * 0.7f, BurstRoll(0), l)) return;
    for (int i = 0; i < FX_BURSTS; i++)
    {
        /* a burst already here (an enemy shattered by a shell and its blast): one is enough */
        if (g_burst[i].shown && g_now - g_burst[i].start < 0.25 && Dist2(g_burst[i].at, at) < 1) return;
        if (!g_burst[i].shown) { slot = i; if (g_burst[i].unit) break; }
        else if (g_burst[slot].shown && g_burst[i].start < g_burst[slot].start) slot = i;
    }
    if (!g_burst[slot].unit && !(g_burst[slot].unit = FxSpawn(g_burstRes, l))) return;
    memcpy(g_burst[slot].at, at, 12);
    g_burst[slot].size = size < 0.8f ? 0.8f : size > 9 ? 9 : size;
    g_burst[slot].start = g_now;
    s_setPose(g_burst[slot].unit, 0, l);
    if (!g_burst[slot].shown) { s_unitShow(g_burst[slot].unit, 1, 1); g_burst[slot].shown = 1; }
}
/* a shattered enemy's: at its middle, as wide as it is tall and some more */
static void BurstEnemy(uint32_t e)
{
    uint8_t d[24];
    float root[3];
    if (!Descriptor(e, d) || !UnitNode(Word(d + 12), 0, root)) return;
    float top = UnitTop(Word(d + 12), root);
    if (!(top > 0.5f)) top = 1.8f;
    if (top > 9) top = 9;
    root[2] += top * 0.55f;
    Burst(root, top * s_burstSize);
}
static void BubbleSet(int i, uint32_t avatar, float seconds, float left)
{
    if (!g_bubble[i].avatar || g_bubble[i].avatar != avatar || g_bubble[i].until <= g_now) g_bubble[i].since = g_now;
    g_bubble[i].avatar = avatar;
    g_bubble[i].until = g_now + seconds;
    g_bubble[i].left = left;
}
static void BubbleBreak(uint32_t avatar)
{
    uint8_t d[24];
    float p[3];
    for (int i = 0; i < FX_BUBBLES; i++) if (g_bubble[i].avatar == avatar) g_bubble[i].until = 0;
    if (!s_barrierFx || !Descriptor(avatar, d) || !UnitNode(Word(d + 12), 0, p)) return;
    p[2] += 0.95f;
    Burst(p, 3.2f * s_bubbleSize);
}
static void BarrierMessage(uint64_t peer, uint32_t caster, const void* payload, uint32_t bytes)
{
    MsgBarrier m;
    (void)peer; (void)bytes;
    memcpy(&m, payload, sizeof m);
    if (!caster || caster == atomic_load(&g_avatar) || !isfinite(m.seconds) || !isfinite(m.left) || m.seconds < 0 || m.seconds > 600 || m.left > 1) return;
    if (m.left < 0) { BubbleBreak(caster); return; }
    int at = -1;
    for (int i = 1; i < FX_BUBBLES; i++) if (g_bubble[i].avatar == caster) at = i;
    for (int i = 1; i < FX_BUBBLES && at < 0; i++) if (g_bubble[i].until <= g_now) at = i;
    if (at > 0) BubbleSet(at, caster, m.seconds, m.left);
}
/* each frame: her own barrier (left: its share, 0 none), and what the others told */
static void FxFrame(float left, double until)
{
    static float told = -2;
    static double toldAt;
    uint32_t me = atomic_load(&g_avatar);
    float l[16];
    if (left > 0) BubbleSet(0, me, (float)(until - g_now), left);
    else g_bubble[0].until = 0;
    if (KbInCoop() && ((left > 0) != (told > 0) || (left > 0 && fabsf(left - told) > 0.1f && g_now - toldAt > 0.3)))
    {
        MsgBarrier m = {left > 0 ? (float)(until - g_now) : 0, left > 0 ? left : 0};
        KbSend(HF_TO_ALL, MSG_BARRIER, &m, sizeof m);
        told = left; toldAt = g_now;
    }
    if (!g_fxReady) return;
    for (int i = 0; i < FX_BURSTS; i++)
    {
        if (!g_burst[i].unit || !g_burst[i].shown) continue;
        float p = (float)((g_now - g_burst[i].start) / BURST_SECONDS);
        if (p >= 1 || p < 0) { s_unitShow(g_burst[i].unit, 0, 1); g_burst[i].shown = 0; continue; }
        if (FacePose(g_burst[i].at, g_burst[i].size * (0.7f + 0.3f * p * (2 - p)), BurstRoll(p), l)) s_setPose(g_burst[i].unit, 0, l);
    }
    for (int i = 0; i < FX_TRACERS; i++)
    {
        if (!g_tracer[i].unit || !g_tracer[i].shown) continue;
        float p = (float)((g_now - g_tracer[i].start) / TRACER_SECONDS);
        if (p >= 1 || p < 0 || !TracerPose(i, p, l)) { s_unitShow(g_tracer[i].unit, 0, 1); g_tracer[i].shown = 0; continue; }
        s_setPose(g_tracer[i].unit, 0, l);
    }
    for (int i = 0; i < FX_BUBBLES; i++)
    {
        uint8_t d[24];
        float root[3];
        int on = s_barrierFx && g_bubble[i].avatar && g_bubble[i].until > g_now && Descriptor(g_bubble[i].avatar, d) && UnitNode(Word(d + 12), 0, root);
        if (on)
        {
            float in = (float)((g_now - g_bubble[i].since) / 0.25), out = (float)((g_bubble[i].until - g_now) / 0.3);
            float grow = in < 1 ? 0.3f + 0.7f * in * (2 - in) : 1, r = s_bubbleSize * grow * (out < 1 ? 0.6f + 0.4f * out : 1);
            float turn = 0.7853982f + 3.1415927f * (1 - fminf(fmaxf(g_bubble[i].left, 0), 1)), c = cosf(turn), s = sinf(turn);   /* the shader's damage: 45 to 225 degrees */
            float pose[16] = {c, s, 0, -s, c, 0, 0, 0, 1, root[0], root[1], root[2] + 0.95f, r, r, r * 1.12f, 0};
            memcpy(l, pose, sizeof l);
            if (!g_bubble[i].unit && !(g_bubble[i].unit = FxSpawn(g_bubbleRes, l))) { g_bubble[i].until = 0; continue; }
            s_setPose(g_bubble[i].unit, 0, l);
        }
        if (g_bubble[i].unit && g_bubble[i].shown != on) { s_unitShow(g_bubble[i].unit, (uint8_t)on, 1); g_bubble[i].shown = on; }
    }
}
/* a mission's end takes its world's units with it: nothing kept, nothing touched */
static void FxForget(void) { memset(g_burst, 0, sizeof g_burst); memset(g_bubble, 0, sizeof g_bubble); memset(g_tracer, 0, sizeof g_tracer); }
