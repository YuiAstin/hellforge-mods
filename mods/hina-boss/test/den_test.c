/* Her ways through the Great Hall's arches: from anywhere to anywhere she gets there, and never through a column.
 *   cc -O2 -o den_test test/den_test.c -lm && ./den_test */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/den.h"
int main(void)
{
    static const DenRow rows[2] = {{-15, 53, 6.6667f, 1.9f, 1.35f, 6}, {15, 53, 6.6667f, 1.9f, 1.35f, 6}};
    static const float box[4] = {-24.5f, 51.7f, 24.5f, 87.7f};
    int lost = 0, through = 0, turned = 0, runs = 200000;
    float longest = 0, nearest = 9;
    g_den.on = 1; g_den.rows = 2;
    memcpy(g_den.row, rows, sizeof rows); memcpy(g_den.box, box, sizeof box);
    for (int i = 0; i < runs; i++)
    {
        float p[3] = {-30 + 60.0f * rand() / RAND_MAX, 48 + 42.0f * rand() / RAND_MAX, 0}, to[3] = {-30 + 60.0f * rand() / RAND_MAX, 48 + 42.0f * rand() / RAND_MAX, 0}, gone = 0;
        int glide = i & 1, bent = 0;   /* glide: with her inertia; else the rush */
        float v[2] = {0, 0}, dt = 1 / 60.0f;
        DenHold(p); DenHold(to);
        if (!DenHas(p) || !DenHas(to)) { puts("DenHold left a place she may not be at"); return 1; }
        float straight = hypotf(to[0] - p[0], to[1] - p[1]);
        int k = 0;
        for (; k < 60 * 30; k++)
        {
            float way[2];
            int turn = DenNext(p, to, way);
            bent |= turn;
            float dx = way[0] - p[0], dy = way[1] - p[1], left = fmaxf(0.01f, hypotf(dx, dy));
            if (!turn && left < 0.5f) break;
            float s = glide ? fminf(6, (turn ? 2.0f : 0.4f) + 1.6f * left) : 14, want[2] = {dx / left * s, dy / left * s};
            if (glide)
            {
                float ax = want[0] - v[0], ay = want[1] - v[1], a = hypotf(ax, ay), step = 7 * dt;
                if (a > step) { ax *= step / a; ay *= step / a; }
                v[0] += ax; v[1] += ay;
            }
            else { v[0] = want[0]; v[1] = want[1]; }
            p[0] += v[0] * dt; p[1] += v[1] * dt;
            gone += hypotf(v[0], v[1]) * dt;
            for (int r = 0; r < 2; r++) for (int c = 0; c < 7; c++)
            {
                float d = hypotf(p[0] - rows[r].x, p[1] - (rows[r].first + rows[r].step * ((float)c - 0.5f)));
                if (d < nearest) nearest = d;
                if (d < 0.7f) { through++; k = 60 * 60; }   /* a column is 0.55 m round */
            }
        }
        turned += bent;
        lost += k == 60 * 30;
        if (straight > 1 && gone - straight > longest) longest = gone - straight;
    }
    printf("%d ways, %d of them by an arch: %d never got there, %d through a column (nearest to one's middle %.2f m); longest way round %.1f m\n", runs, turned, lost, through, (double)nearest, (double)longest);
    return lost || through;
}
