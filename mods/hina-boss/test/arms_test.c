/* src/arms.h without the game: her hands stay on the gun wherever it points.
 *   gcc -std=gnu11 -O1 -I../src -o arms_test arms_test.c -lm && ./arms_test [dump]   (dump: joint places, to draw) */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static float Dist2(const float* a, const float* b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; }
static void Log(const char* f, ...) { (void)f; }
static uint32_t KbOffName(const char* s) { return s[0]; }
static uint8_t kb_offHas(uint32_t u, uint32_t n) { return 1; }
static uint32_t kb_offNode(uint32_t u, uint32_t n) { static uint32_t i; return i++ % 16; }
static float g_pose[16][16];
static const float* kb_offWorldPose(uint32_t u, int32_t n) { return g_pose[n]; }
static void kb_offSetPose(uint32_t u, int32_t n, const float* p) { memcpy(g_pose[n], p, 64); }
#include "arms.h"
static const float kGunHold[9] = {0.97972f, -0.18156f, 0.08475f, 0.19333f, 0.96769f, -0.16187f, -0.05262f, 0.17498f, 0.98317f};   /* gun.h's */
static const float* kBarrel = kGunHold + 3;
static int g_fails;
#define CHECK(c, ...) do { if (!(c)) { g_fails++; printf("FAIL %d  ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static void Axes(const float d[3], float a[9])
{
    float n = sqrtf(d[0] * d[0] + d[1] * d[1]);
    a[0] = d[1] / n; a[1] = -d[0] / n; a[2] = 0; memcpy(a + 3, d, 12);
    a[6] = a[1] * d[2]; a[7] = -a[0] * d[2]; a[8] = a[0] * d[1] - a[1] * d[0];
}
int main(int argc, char** argv)
{
    /* spine2 as it stands when the hold points the gun level along +y */
    Xf spine = {{0, 0, 1}, {0, 0, 0, 1}}, h[JOINTS], g[JOINTS], a0, a;
    float level[4], back4[4];
    ArmsHold(&spine, 1.3f, h, &a0);
    QOfRows(kGunHold, level); QInv(level, level); QInv(a0.q, back4); QMul(level, back4, spine.q);
    ArmsHold(&spine, 1.3f, h, &a0);
    float ahead[3];
    QTurn(a0.q, kBarrel, ahead);
    printf("hold: barrel %.2f %.2f %.2f, right hand %.2f %.2f %.2f, left %.2f %.2f %.2f, head %.2f %.2f %.2f, hands %.3f apart\n", ahead[0], ahead[1], ahead[2], h[J_R_HAND].p[0], h[J_R_HAND].p[1], h[J_R_HAND].p[2],
           h[J_L_HAND].p[0], h[J_L_HAND].p[1], h[J_L_HAND].p[2], h[J_HEAD].p[0], h[J_HEAD].p[1], h[J_HEAD].p[2], sqrtf(Dist2(h[J_R_HAND].p, h[J_L_HAND].p)));
    float rel0[3], inv[4], push[3] = {0}, most = 0, moved = 0;
    { float v[3]; for (int k = 0; k < 3; k++) v[k] = h[J_L_HAND].p[k] - h[J_R_HAND].p[k]; QInv(h[J_R_HAND].q, inv); QTurn(inv, v, rel0); }
    for (int pitch = -80; pitch <= 80; pitch += 10) for (int yaw = -40; yaw <= 40; yaw += 20)
    {
        float y = atan2f(ahead[1], ahead[0]) + yaw * 0.0174533f, e = pitch * 0.0174533f, d[3] = {cosf(e) * cosf(y), cosf(e) * sinf(y), sinf(e)}, A[9], B[9], qa[4], qb[4], turn[4], got[3];
        Axes(ahead, A); Axes(d, B); QOfRows(A, qa); QOfRows(B, qb);
        float back[9]; QRows(qb, back); for (int k = 0; k < 9; k++) CHECK(fabsf(back[k] - B[k]) < 1e-4f, "quaternion of a pose");
        QInv(qa, qa); QMul(qb, qa, turn);
        QTurn(turn, ahead, got);
        CHECK(Dist2(got, d) < 1e-6f, "the turn misses the direction");
        ArmsSolve(&spine, 1.3f, turn, push, g, &a);
        QTurn(a.q, kBarrel, got);
        CHECK(Dist2(got, d) < 1e-6f, "pitch %d yaw %d: the gun points %.2f %.2f %.2f", pitch, yaw, got[0], got[1], got[2]);
        float v[3], rel[3];
        for (int k = 0; k < 3; k++) v[k] = g[J_L_HAND].p[k] - g[J_R_HAND].p[k];
        QInv(g[J_R_HAND].q, inv); QTurn(inv, v, rel);
        float off = sqrtf(Dist2(rel, rel0));
        if (off > most) most = off;
        for (int i = 0; i < JOINTS; i++) if (kJoint[i].parent >= 0) { float l0 = sqrtf(Dist2(h[i].p, h[kJoint[i].parent].p)), l1 = sqrtf(Dist2(g[i].p, g[kJoint[i].parent].p)); CHECK(fabsf(l0 - l1) < 0.002f, "pitch %d yaw %d: %s's bone is %.3f, not %.3f", pitch, yaw, kJoint[i].name, l1, l0); }
        /* what is written, read back joint by joint */
        g_arms.unit = 0; ArmsReady(1); ArmsWrite(1, &spine, g);
        Xf c[JOINTS];
        for (int i = 0; i < JOINTS; i++) { float q[4]; QOfRows(g_pose[g_arms.node[i]], q); XfChild(kJoint[i].parent < 0 ? &spine : &c[kJoint[i].parent], g_pose[g_arms.node[i]] + 9, q, 1.3f, &c[i]); float w = sqrtf(Dist2(c[i].p, g[i].p)); if (w > moved) moved = w; }
        if (argc > 1 && !yaw) { printf("D %d", pitch); for (int i = 0; i < JOINTS; i++) printf(" %.4f %.4f %.4f", c[i].p[0], c[i].p[1], c[i].p[2]); printf(" %.4f %.4f %.4f %.4f %.4f %.4f\n", a.p[0], a.p[1], a.p[2], d[0], d[1], d[2]); }
    }
    CHECK(most < 0.02f, "her left hand slides %.3f m along the gun", most);
    CHECK(moved < 0.004f, "what is written is %.4f m off", moved);
    printf("%s: the left hand at most %.1f mm off its place, the written pose %.1f mm\n", g_fails ? "FAILED" : "all passed", most * 1000, moved * 1000);
    return g_fails != 0;
}
