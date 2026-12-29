/* The wings' spring by itself: it settles a little below rest, trails a dash and comes back, and never leaves its cone.
 * cc -O2 -o wings_test test/wings_test.c -lm && ./wings_test */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static float c_wingStiff = 60, c_wingDamp = 7, c_wingFall = 0.5f, c_wingCone = 35, c_wingLength = 0.35f;
#define WINGS_STEP_ONLY
#include "../src/wings.h"
int main(void)
{
    float o[3] = {0, 0, 10}, r[3] = {1, 0, 0}, tip[3] = {c_wingLength, 0, 10}, vel[3] = {0, 0, 0}, len = c_wingLength, worst = 1, most = 0;
    int bad = 0;
    for (int f = 0; f < 600; f++)   /* 10 s at 60 a second, 2 steps a frame; a dash of 26 m/s from 3.0 s to 3.3 s */
    {
        float t = f / 60.0f;
        if (t >= 3 && t < 3.3f) o[1] += 26 / 60.0f;
        for (int s = 0; s < 2; s++) WingStep(tip, vel, o, r, len, 1 / 120.0f);
        float d[3] = {tip[0] - o[0], tip[1] - o[1], tip[2] - o[2]}, n = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), c = d[0] / n;
        if (!(n == n) || fabsf(n - len) > 1e-3f) bad++;
        if (c < worst) worst = c;
        if (t > 3 && t < 3.4f && -d[1] > most) most = -d[1];
        if (f == 170) printf("at rest: tip %.3f %.3f %.3f below rest by %.1f degrees\n", d[0], d[1], d[2], acos(c) * 57.2958);
        if (f == 599) printf("10 s: back to %.1f degrees from rest, speed %.3f\n", acos(c) * 57.2958, sqrt(vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2]));
    }
    printf("in the dash it trailed %.3f m sideways; furthest from rest %.1f degrees (cone %g); rod length wrong in %d frames\n", most, acos(worst) * 57.2958, c_wingCone, bad);
    return bad || acos(worst) * 57.2958 > c_wingCone + 0.5 ? 1 : 0;
}
