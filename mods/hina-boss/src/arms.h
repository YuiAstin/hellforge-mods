/* Her arms follow her gun: each frame the gun's direction decides where both hands go, and the arms are bent to reach.
 *
 * The hold (kJoint) is the one she had as an animation: her hands keep their places on the gun as it was there. Her chest and head turn part of the way with it. These joints are
 * not in animations/hina.json, so nothing else writes them. Quaternions are x, y, z, w; a child's turn is its parent's
 * times its own. */
enum { J_CHEST, J_NECK, J_HEAD, J_R_CLAVICLE, J_R_SHOULDER, J_R_ELBOW, J_R_HAND, J_L_CLAVICLE, J_L_SHOULDER, J_L_ELBOW, J_L_HAND, JOINTS };
typedef struct { const char* name; int parent; float p[3], q[4]; } Joint;   /* parent -1: spine2 */
static const Joint kJoint[JOINTS] = {
    {"chest", -1, {0.08711f, 0, 0.01433f}, {-0.39007f, -0.07616f, -0.05503f, 0.91598f}},
    {"neck", 0, {0.13667f, 0, -0.03174f}, {-0.99088f, 0.00297f, -0.08507f, 0.10449f}},
    {"head", 1, {0.06219f, 0, 0.00777f}, {0.3739f, -0.04909f, 0.02288f, 0.92588f}},
    {"r_clavicle", 0, {0.07406f, 0.03141f, -0.04441f}, {0.43262f, 0.39678f, 0.57982f, 0.565f}},
    {"r_shoulder", 3, {0.05404f, 0.02755f, 0.00006f}, {0.09367f, 0.35758f, 0.54648f, 0.75148f}},
    {"r_elbow", 4, {0.1294f, -0.01521f, -0.01479f}, {0.15919f, 0.20958f, 0.50605f, 0.82137f}},
    {"r_hand", 5, {0.12171f, -0.0978f, -0.00109f}, {0.18026f, 0.01967f, 0.1134f, 0.97686f}},
    {"l_clavicle", 0, {0.07406f, -0.03141f, -0.04441f}, {-0.36515f, 0.57213f, -0.36893f, 0.635f}},
    {"l_shoulder", 7, {0.05404f, -0.02755f, 0.00006f}, {-0.32031f, 0.69777f, -0.60671f, 0.20595f}},
    {"l_elbow", 8, {0.1294f, 0.01521f, -0.01479f}, {-0.20295f, 0.40583f, -0.6194f, 0.64066f}},
    {"l_hand", 9, {0.12171f, 0.09659f, -0.0154f}, {0.59346f, 0.05922f, 0.8003f, 0.06183f}},
};
static const float kRun[JOINTS][4] = {   /* her dodge: the same joints, arms swept back, the gun aimed behind her */
    {0, -0.27821f, 0, 0.96052f},
    {0.99235f, 0, -0.12348f, 0},
    {0, -0.29296f, 0, 0.95612f},
    {0.36514f, 0.57214f, 0.36894f, 0.63499f},
    {-0.13215f, 0.48327f, 0.29265f, 0.81446f},
    {0.03695f, 0.11708f, 0.11889f, 0.98529f},
    {-0.71251f, 0.68433f, 0.14705f, 0.04894f},
    {-0.36515f, 0.57213f, -0.36893f, 0.635f},
    {0.23766f, 0.48987f, -0.15422f, 0.82448f},
    {0.1129f, 0.1531f, -0.14012f, 0.97169f},
    {-0.21756f, -0.06371f, 0.26401f, 0.9375f},
};
static const Joint kAttach = {"attach_hand_r", J_R_HAND, {0.04173f, -0.0051f, -0.04527f}, {-0.57937f, -0.43732f, -0.44205f, 0.52694f}};
#define ARM_CHEST 0.35f     /* how much of the gun's turn her chest takes, then her head */
#define ARM_HEAD 0.7f
#define ARM_SWING 0.4f      /* how much of it her right hand takes round her */
#define ARM_KICK 0.03f      /* how far back a shot pushes the gun (m) */
typedef struct { float p[3], q[4]; } Xf;

static void QMul(const float a[4], const float b[4], float out[4])
{
    float r[4] = {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                  a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
    float n = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
    for (int k = 0; k < 4; k++) out[k] = r[k] / n;
}
static void QInv(const float q[4], float out[4]) { out[0] = -q[0]; out[1] = -q[1]; out[2] = -q[2]; out[3] = q[3]; }
static void QTurn(const float q[4], const float v[3], float out[3])
{
    float t[3] = {2 * (q[1] * v[2] - q[2] * v[1]), 2 * (q[2] * v[0] - q[0] * v[2]), 2 * (q[0] * v[1] - q[1] * v[0])};
    float r[3] = {v[0] + q[3] * t[0] + q[1] * t[2] - q[2] * t[1], v[1] + q[3] * t[1] + q[2] * t[0] - q[0] * t[2], v[2] + q[3] * t[2] + q[0] * t[1] - q[1] * t[0]};
    memcpy(out, r, sizeof r);
}
/* the rows of a pose are the turned axes */
static void QRows(const float q[4], float m[9])
{
    static const float e[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (int r = 0; r < 3; r++) QTurn(q, e[r], m + 3 * r);
}
static void QOfRows(const float m[9], float q[4])
{
    float t = m[0] + m[4] + m[8];
    if (t > 0) { q[3] = t + 1; q[0] = m[5] - m[7]; q[1] = m[6] - m[2]; q[2] = m[1] - m[3]; }
    else
    {
        int i = m[4] > m[0] ? 1 : 0;
        if (m[8] > m[4 * i]) i = 2;
        int j = (i + 1) % 3, k = (i + 2) % 3;
        q[i] = 1 + m[4 * i] - m[4 * j] - m[4 * k];
        q[j] = m[3 * i + j] + m[3 * j + i];
        q[k] = m[3 * i + k] + m[3 * k + i];
        q[3] = m[3 * j + k] - m[3 * k + j];
    }
    float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (int k = 0; k < 4; k++) q[k] /= n;
}
/* the shortest turn from a to b (any lengths) */
static void QArc(const float a[3], const float b[3], float q[4])
{
    float la = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]), lb = sqrtf(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]), n = 0;
    q[0] = a[1] * b[2] - a[2] * b[1]; q[1] = a[2] * b[0] - a[0] * b[2]; q[2] = a[0] * b[1] - a[1] * b[0];
    q[3] = la * lb + a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    for (int k = 0; k < 4; k++) n += q[k] * q[k];
    n = sqrtf(n);
    if (n < 1e-6f) { q[0] = q[1] = q[2] = 0; q[3] = 1; return; }
    for (int k = 0; k < 4; k++) q[k] /= n;
}
/* the part s of a turn */
static void QPart(const float q[4], float s, float out[4])
{
    float w = q[3] < 0 ? -1.0f : 1.0f, n = 0, r[4] = {s * w * q[0], s * w * q[1], s * w * q[2], 1 - s + s * w * q[3]};
    for (int k = 0; k < 4; k++) n += r[k] * r[k];
    n = sqrtf(n);
    for (int k = 0; k < 4; k++) out[k] = r[k] / n;
}
static void XfChild(const Xf* parent, const float p[3], const float q[4], float scale, Xf* out)
{
    float v[3];
    Xf r;
    QTurn(parent->q, p, v);
    for (int k = 0; k < 3; k++) r.p[k] = parent->p[k] + scale * v[k];
    QMul(parent->q, q, r.q);
    *out = r;
}
/* the hold as it stands on spine2 now, before anything turns */
static void ArmsHold(const Xf* spine, float scale, Xf g[JOINTS], Xf* attach)
{
    for (int i = 0; i < JOINTS; i++) XfChild(kJoint[i].parent < 0 ? spine : &g[kJoint[i].parent], kJoint[i].p, kJoint[i].q, scale, &g[i]);
    XfChild(&g[J_R_HAND], kAttach.p, kAttach.q, scale, attach);
}
/* An arm bent to put its hand at `to`: the elbow stays on the side the hold has it (turned by `turn`). h: the hold */
static void ArmBend(const Xf h[JOINTS], int shoulder, const float turn[4], const float to[3], Xf g[JOINTS])
{
    int elbow = shoulder + 1, hand = shoulder + 2;
    const float* s = g[shoulder].p;
    float u0[3], l0[3], d[3], u[3], l[3], a = 0, b = 0, n = 0, dot = 0, side[3], sn = 0, arc[4], q[4];
    for (int k = 0; k < 3; k++) { u0[k] = h[elbow].p[k] - h[shoulder].p[k]; l0[k] = h[hand].p[k] - h[elbow].p[k]; d[k] = to[k] - s[k]; a += u0[k] * u0[k]; b += l0[k] * l0[k]; n += d[k] * d[k]; }
    a = sqrtf(a); b = sqrtf(b); n = sqrtf(n);
    for (int k = 0; k < 3; k++) d[k] /= n;
    n = fminf(fmaxf(n, fabsf(a - b) * 1.02f), (a + b) * 0.998f);
    QTurn(turn, u0, u);
    QTurn(turn, l0, l);
    for (int k = 0; k < 3; k++) dot += u[k] * d[k];
    for (int k = 0; k < 3; k++) { side[k] = u[k] - dot * d[k]; sn += side[k] * side[k]; }
    sn = sqrtf(sn);
    float along = (a * a - b * b + n * n) / (2 * n), out = sqrtf(fmaxf(0, a * a - along * along)), e[3], w[3];
    for (int k = 0; k < 3; k++) { e[k] = along * d[k] + (sn > 1e-4f ? out * side[k] / sn : 0); w[k] = n * d[k] - e[k]; g[elbow].p[k] = s[k] + e[k]; g[hand].p[k] = s[k] + n * d[k]; }
    QArc(u, e, arc); QMul(turn, h[shoulder].q, q); QMul(arc, q, g[shoulder].q);
    QArc(l, w, arc); QMul(turn, h[elbow].q, q); QMul(arc, q, g[elbow].q);
}
/* The arms for a gun turned by `turn` from the hold and pushed by `push`: every joint in the world, and her right
 * hand's gun joint. */
static void ArmsSolve(const Xf* spine, float scale, const float turn[4], const float push[3], Xf g[JOINTS], Xf* attach)
{
    Xf h[JOINTS], a0;
    float part[4], half[4], swing[4], mid0[3], mid[3], to[2][3];
    static const int kShoulder[2] = {J_R_SHOULDER, J_L_SHOULDER};
    ArmsHold(spine, scale, h, &a0);
    memcpy(g, h, sizeof h);
    QPart(turn, ARM_CHEST, part);
    QPart(turn, ARM_SWING, swing);
    QMul(part, h[J_CHEST].q, g[J_CHEST].q);
    XfChild(&g[J_CHEST], kJoint[J_NECK].p, kJoint[J_NECK].q, scale, &g[J_NECK]);
    XfChild(&g[J_NECK], kJoint[J_HEAD].p, kJoint[J_HEAD].q, scale, &g[J_HEAD]);
    QPart(turn, ARM_HEAD, half);
    QMul(half, h[J_HEAD].q, g[J_HEAD].q);
    for (int i = 0; i < 2; i++)
    {
        int c = kShoulder[i] - 1, s = kShoulder[i];
        XfChild(&g[J_CHEST], kJoint[c].p, kJoint[c].q, scale, &g[c]);
        XfChild(&g[c], kJoint[s].p, kJoint[s].q, scale, &g[s]);
    }
    for (int k = 0; k < 3; k++) { mid0[k] = (h[J_R_SHOULDER].p[k] + h[J_L_SHOULDER].p[k]) / 2; mid[k] = (g[J_R_SHOULDER].p[k] + g[J_L_SHOULDER].p[k]) / 2 + push[k]; }
    for (int i = 0; i < 2; i++)
    {
        /* the right hand swings a little way round her, and the gun turns in it: swung all the way, a gun pointed down goes
         * behind her. The left keeps its place on the gun */
        const float *p = h[kShoulder[i] + 2].p, *from = i ? h[J_R_HAND].p : mid0, *at = i ? to[0] : mid;
        float v[3] = {p[0] - from[0], p[1] - from[1], p[2] - from[2]};
        QTurn(i ? turn : swing, v, v);
        for (int k = 0; k < 3; k++) to[i][k] = at[k] + v[k];
    }
    /* out of an arm's reach: both hands, and so the gun, come nearer */
    for (int turnAgain = 0; turnAgain < 6; turnAgain++)
        for (int i = 0; i < 2; i++)
        {
            int s = kShoulder[i];
            float reach = 0.995f * (sqrtf(Dist2(h[s].p, h[s + 1].p)) + sqrtf(Dist2(h[s + 1].p, h[s + 2].p))), n = sqrtf(Dist2(to[i], g[s].p));
            if (n <= reach) continue;
            for (int k = 0; k < 3; k++) { float by = (g[s].p[k] - to[i][k]) * (1 - reach / n); to[0][k] += by; to[1][k] += by; }
        }
    for (int i = 0; i < 2; i++) { int s = kShoulder[i]; ArmBend(h, s, turn, to[i], g); QMul(turn, h[s + 2].q, g[s + 2].q); }
    XfChild(&g[J_R_HAND], kAttach.p, kAttach.q, scale, attach);
}

/* `part` of the way from what was solved to the run (kRun) */
static void ArmsRun(const Xf* spine, float scale, float part, Xf g[JOINTS], Xf* attach)
{
    Xf was[JOINTS];
    memcpy(was, g, sizeof was);
    for (int i = 0; i < JOINTS; i++)
    {
        const Xf *up0 = kJoint[i].parent < 0 ? spine : &was[kJoint[i].parent], *up = kJoint[i].parent < 0 ? spine : &g[kJoint[i].parent];
        float inv[4], q[4], n = 0, dot = 0;
        QInv(up0->q, inv);
        QMul(inv, was[i].q, q);
        for (int k = 0; k < 4; k++) dot += q[k] * kRun[i][k];
        for (int k = 0; k < 4; k++) { q[k] += part * ((dot < 0 ? -kRun[i][k] : kRun[i][k]) - q[k]); n += q[k] * q[k]; }
        n = sqrtf(n);
        for (int k = 0; k < 4; k++) q[k] /= n;
        XfChild(up, kJoint[i].p, q, scale, &g[i]);
    }
    XfChild(&g[J_R_HAND], kAttach.p, kAttach.q, scale, attach);
}

/* ---- on her unit ---- */
static struct { uint32_t unit; int spine, node[JOINTS], ok; } g_arms;
static int ArmsReady(uint32_t unit)
{
    if (g_arms.unit == unit) return g_arms.ok;
    memset(&g_arms, 0, sizeof g_arms);
    g_arms.unit = unit;
    uint32_t spine = KbOffName("spine2");
    if (!(kb_offHas(unit, spine) & 1)) { Log("her arms: no joint spine2"); return 0; }
    g_arms.spine = (int)kb_offNode(unit, spine);
    for (int i = 0; i < JOINTS; i++)
    {
        uint32_t name = KbOffName(kJoint[i].name);
        if (!(kb_offHas(unit, name) & 1)) { Log("her arms: no joint %s", kJoint[i].name); return 0; }
        g_arms.node[i] = (int)kb_offNode(unit, name);
    }
    Log("her arms follow her gun");
    return g_arms.ok = 1;
}
static int ArmsSpine(uint32_t unit, Xf* out, float* scale)
{
    const float* w = kb_offWorldPose(unit, g_arms.spine);
    float m[9];
    if (!w) return 0;
    *scale = sqrtf(w[4] * w[4] + w[5] * w[5] + w[6] * w[6]);
    if (!(*scale > 0.1f && *scale < 10)) return 0;
    for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) m[3 * r + k] = w[4 * r + k] / *scale;
    QOfRows(m, out->q);
    memcpy(out->p, w + 12, sizeof out->p);
    return 1;
}
static void ArmsWrite(uint32_t unit, const Xf* spine, const Xf g[JOINTS])
{
    for (int i = 0; i < JOINTS; i++)
    {
        const Xf* up = kJoint[i].parent < 0 ? spine : &g[kJoint[i].parent];
        float inv[4], q[4], pose[16] = {0};
        QInv(up->q, inv);
        QMul(inv, g[i].q, q);
        QRows(q, pose);
        memcpy(pose + 9, kJoint[i].p, sizeof kJoint[i].p);
        pose[12] = pose[13] = pose[14] = 1;
        kb_offSetPose(unit, g_arms.node[i], pose);
    }
}
