/* How she moves: she floats, glides to a spot, holds still, dashes and rushes.
 *
 * She has no walk animation and nothing in the game flies a trooper, so her place is written in the game's own per-object
 * motion step, on the machine that runs her; the game carries it to the others. Written by the frame, read by that step. */
#define FLY_UP 4.0f        /* over the ground */
#define FLY_SPEED 6.0f
#define FLY_ACCEL 7.0f
#define FLY_TURN 3.5f      /* radians a second */
enum { FLY_GLIDE, FLY_HOLD, FLY_SHOOT, FLY_DASH, FLY_LUNGE, FLY_LEAP };
static struct { int on, state; double since, last; float spot[3], z, yaw, v[2]; } g_fly;
/* she runs whenever she goes fast: her dodge, and the rush of Skybound till she stands before them */
static int RunsNow(void) { return g_fly.state == FLY_DASH || (g_fly.state == FLY_LUNGE && g_fly.v[0] * g_fly.v[0] + g_fly.v[1] * g_fly.v[1] > 9); }
static struct { unsigned asked, blind, hidden; } g_spots;   /* spots looked for; none that sees them; fired at one behind cover */
static volatile LONG g_flying, g_flyBlink;   /* g_flyBlink 1: her next step is a jump to g_flyTo */
static volatile float g_flyV[2], g_flyZ, g_flyTo[2];
static HfFn_MoveObject s_move;
typedef void (*SetRotFn)(uintptr_t rotations, uint32_t entity, const float* quat);
static SetRotFn s_setRot;
typedef void (*FaceFn)(void* unused, const void* info, const float* dir);
static FaceFn s_face;
static void MoveDetour(void* motion, uint32_t index, float dt, uint64_t r9, uint64_t s5, uint64_t s6)
{
    uint8_t* mm = (uint8_t*)motion;
    const uint8_t* const* all = g_flying && g_boss.entity && motion && dt > 0 && dt <= 0.1f ? *(const uint8_t* const**)(mm + 0x48B8) : NULL;
    const uint8_t* mine = all ? all[index] : NULL;
    if (!mine || *(const uint32_t*)(mine + 8) != g_boss.entity) { s_move(motion, index, dt, r9, s5, s6); return; }
    float* row = (float*)(*(uint8_t**)(mm + 0x48D0) + (uintptr_t)index * 0xA4);
    uint8_t* src = *(uint8_t**)(mm + 0x48D8) + (uintptr_t)index * 0x2C;
    float* rec = (float*)(*(uint8_t**)(mm + 0x48C8) + (uintptr_t)index * 0x84);
    float was[2];
    memcpy(was, src, sizeof was);
    rec[0] = rec[1] = rec[2] = 0;   /* her falling speed: kept, it throws her down the moment she is let go */
    s_move(motion, index, dt, r9, s5, s6);
    rec[0] = rec[1] = rec[2] = 0;
    if (*(const int32_t*)((uint8_t*)rec + 0x3C) != -1) return;   /* rides a parent */
    row[0] = was[0] + g_flyV[0] * dt; row[1] = was[1] + g_flyV[1] * dt; row[2] = g_flyZ;
    if (InterlockedExchange(&g_flyBlink, 0)) { row[0] = g_flyTo[0]; row[1] = g_flyTo[1]; }
    memcpy(src, row, 12);
}
static void FlyState(int state) { g_fly.state = state; g_fly.since = g_now; }
static void FlyStop(void) { InterlockedExchange(&g_flying, 0); memset(&g_fly, 0, sizeof g_fly); }
static float FacingErr(uint32_t unit, float dx, float dy)
{
    float hip[3], ahead[3], n = sqrtf(dx * dx + dy * dy);
    /* boss_aim (joint 11) sits 2 m ahead of boss (joint 10) along her facing */
    if (n < 0.1f || !UnitNode(unit, 10, hip) || !UnitNode(unit, 11, ahead)) return 180;
    float fx = ahead[0] - hip[0], fy = ahead[1] - hip[1], fn = sqrtf(fx * fx + fy * fy);
    if (fn < 0.01f) return 180;
    float c = (fx * dx + fy * dy) / (fn * n);
    return acosf(c < -1 ? -1 : c > 1 ? 1 : c) * 57.29578f;
}
/* the ground under a point, looked for from `up` over it; `z` itself when nothing is met */
static float GroundZ(const float at[3], float z, float up, uint32_t unit)
{
    uint32_t id;
    float from[3] = {at[0], at[1], z + up}, down[3] = {0, 0, -1};
    if (!WorldId(&id)) return z;
    float d = FirstWall(id, from, down, 60, unit, 0, UnitOf(atomic_load(&g_avatar)), NULL);
    return d <= 60 ? from[2] - d : z;
}
static int Clear(const float a[3], const float b[3], uint32_t unit, uint32_t target)
{
    uint32_t id;
    float dir[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, n = sqrtf(Dist2(a, b));
    if (n < 1.5f || !WorldId(&id)) return 1;
    for (int i = 0; i < 3; i++) dir[i] /= n;
    int hit = 0;
    float d = FirstWall(id, a, dir, n, unit, UnitOf(target), 0, &hit);
    return hit || d > n - 1.0f;
}
/* Clear over a width: `w` m to either side of the line as well, so a pillar's edge counts */
static int ClearWide(const float a[3], const float b[3], float w, uint32_t unit, uint32_t target)
{
    float dx = b[0] - a[0], dy = b[1] - a[1], n = sqrtf(dx * dx + dy * dy);
    if (!Clear(a, b, unit, target)) return 0;
    if (n < 1.5f) return 1;
    for (int k = -1; k <= 1; k += 2)
    {
        float ox = -dy / n * w * (float)k, oy = dx / n * w * (float)k, c[3] = {a[0] + ox, a[1] + oy, a[2]}, e[3] = {b[0] + ox, b[1] + oy, b[2]};
        if (!Clear(c, e, unit, target)) return 0;
    }
    return 1;
}
/* from a place of hers to their chest, as wide as her shots stray */
static int Sees(const float s[3], const float t[3], uint32_t unit, uint32_t target)
{
    float eye[3] = {s[0], s[1], s[2] + 1.0f}, seen[3] = {t[0], t[1], t[2] + 1.1f};
    return ClearWide(eye, seen, 0.4f, unit, target);
}
/* The next spot round the target: one she sees them from, reached in a straight line. With none, she stays if she sees them from
 * where she is; else the last one she can reach. */
static void FlySpot(const float p[3], const float t[3], uint32_t unit, uint32_t target)
{
    float base = atan2f(p[1] - t[1], p[0] - t[0]), side = rand() & 1 ? 1.0f : -1.0f, chest[3] = {p[0], p[1], p[2] + 0.8f}, reach[3];
    int reached = 0;
    g_spots.asked++;
    for (int i = 0; i < 16; i++)   /* wider round them with each pair, and nearer to them in the second half */
    {
        float turn = (0.5f + 0.35f * (float)(i / 2) + 0.4f * (float)rand() / RAND_MAX) * (i & 1 ? -side : side), r = (i < 8 ? 14 : 8) + 8.0f * (float)rand() / RAND_MAX;
        float s[3] = {t[0] + cosf(base + turn) * r, t[1] + sinf(base + turn) * r, t[2]};
        DenHold(s);
        s[2] = fmaxf(GroundZ(s, t[2], g_den.on ? 6 : 12, unit) + FLY_UP, t[2] + 2.5f);   /* (the hall's aisles have a roof at 9.5 m) */
        float there[3] = {s[0], s[1], s[2] + 0.8f};
        if (i == 0) memcpy(g_fly.spot, s, sizeof s);
        if (DenWay(p, s) && !ClearWide(chest, there, 0.6f, unit, 0)) continue;   /* (else she goes round by an arch) */
        if (Sees(s, t, unit, target)) { memcpy(g_fly.spot, s, sizeof s); return; }
        memcpy(reach, s, sizeof s);
        reached = 1;
    }
    g_spots.blind++;
    if (Sees(p, t, unit, target)) { memcpy(g_fly.spot, p, 8); g_fly.spot[2] = GroundZ(p, p[2], 1.5f, unit) + FLY_UP; }
    else if (reached) memcpy(g_fly.spot, reach, sizeof reach);
}
/* a place `reach` m from them, `way` radians round, with nothing between, 1.5 m up; nearer or further round if it must, in the end on any side */
static int PlaceBy(const float t[3], float way, float reach, float room, uint32_t unit, uint32_t target, float out[3])
{
    static const float kTurn[] = {0, 0.4f, -0.4f, 0.8f, -0.8f};
    float seen[3] = {t[0], t[1], t[2] + 1.2f};
    for (int i = 0; i < 58; i++)
    {
        int k = i - 10;
        float a = way + (k < 0 ? kTurn[i % 5] * room : 0.3926991f * (float)((k % 16 + 1) / 2) * (k & 1 ? 1.0f : -1.0f)), r = i < 5 ? reach : k < 0 ? reach * 0.6f : reach * (1 - 0.25f * (float)(k / 16)), s[3] = {t[0] + cosf(a) * r, t[1] + sinf(a) * r, t[2]};
        s[2] = GroundZ(s, t[2], 6, unit) + 1.5f;
        float eye[3] = {s[0], s[1], s[2] + 0.8f};
        if (DenHas(s) && fabsf(s[2] - t[2]) <= 5 && Clear(seen, eye, unit, target)) { memcpy(out, s, 12); return 1; }
    }
    return 0;
}
/* gone from here and there at once, facing them */
static void BlinkTo(const float at[3], const float t[3])
{
    g_fly.v[0] = g_fly.v[1] = g_flyV[0] = g_flyV[1] = 0;
    memcpy(g_fly.spot, at, sizeof g_fly.spot);
    g_fly.z = g_flyZ = at[2];
    g_flyTo[0] = at[0]; g_flyTo[1] = at[1];
    InterlockedExchange(&g_flyBlink, 1);
    g_fly.yaw = remainderf(atan2f(t[1] - at[1], t[0] - at[0]) - 1.5707963f, 6.2831853f);
    FlyState(FLY_HOLD);
}
/* her turn, in the rotation manager, which writes it to her body; her AI character's wanted facing is kept the same */
static void Turn(float yaw)
{
    uintptr_t rotations = Pointer(game + 0x33264A0);
    uint32_t ri;
    if (s_setRot && rotations && Lookup(rotations + 0x38, g_boss.entity, 1u << 16, &ri))
    {
        float q[4] = {0, 0, sinf(yaw / 2), cosf(yaw / 2)};
        s_setRot(rotations, g_boss.entity, q);
    }
    if (s_face)
    {
        uint8_t info[16] = {0};
        float dir[3] = {-sinf(yaw), cosf(yaw), 0};
        memcpy(info + 8, &g_boss.entity, 4);
        s_face(NULL, info, dir);
    }
}
static void FlyInstall(void)
{
    if (hf->code_matches(game + 0x61E440, "48 8B C4 53 55 48 81 EC B8 00 00 00 3B 15 ?? ?? ?? ?? 49 8B E8 48 8B D9 0F 84")) s_setRot = (SetRotFn)(game + 0x61E440);
    if (hf->code_matches(game + 0x7F10D0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 30")) s_face = (FaceFn)(game + 0x7F10D0);
    if (!s_setRot && !s_face) Log("her turning: OFF (not the reviewed code)");
}
