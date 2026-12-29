// The burning sphere a great fireball leaves: a ball of violet fire that can be seen through, its flames climbing round it, bright at its
// outline. k: how much of its time is over (it swells up at first and gutters out at the end).
#include "nora_math.hlsli"

Out main(In i)
{
    float2 p; float k;
    Card(i, p, k);
    float t = hf_time(), rad = length(p), size = 0.9 * smoothstep(-0.02, 0.05, k), alive = 1.0 - smoothstep(0.88, 1.0, k);
    float2 q = p / max(size, 0.01);
    float r2 = dot(q, q), inside = 1.0 - smoothstep(0.96, 1.0, r2), z = sqrt(saturate(1.0 - r2));
    // flames on its near and its far side, wrapped round the ball and climbing
    float a = atan2(q.x, z + 0.15), b = atan2(q.x, -z - 0.15);
    float near1 = Noise(float2(a * 3.0 + 4.0, q.y * 3.2 - t * 1.5)) * 0.62 + Noise(float2(a * 7.0, q.y * 7.0 - t * 2.9)) * 0.38;
    float far1 = Noise(float2(b * 3.0 + 11.0, q.y * 3.2 - t * 1.2));
    float gutter = lerp(0.30, 0.0, alive), low = 0.5 - 0.5 * q.y;
    float fire = smoothstep(0.50 + gutter, 0.86 + gutter, near1 + low * 0.14), back = smoothstep(0.58 + gutter, 0.95, far1 + low * 0.10);
    float veins = exp(-abs(near1 - 0.56) * 34.0), rim = pow(saturate(1.0 - z), 3.0);
    float edge = (rad - size) / 0.022, line1 = exp(-edge * edge) * (0.5 + near1);
    float2 way = rad > 0.001 ? p / rad : float2(0.0, 0.0);
    float3 scene = hf_scene(hf_bend(i, hf_screen(i), float2(way.x, -way.y) * 0.014 * rim * inside * alive));
    float light = clamp(Luma(scene), 0.15, 2.0), power = (2.4 + light * 1.7) * alive;
    float3 c = lerp(scene, float3(0.03, 0.0, 0.07) * light, inside * alive * (0.16 + 0.30 * rim + 0.25 * fire));
    c += (VIOLET * (fire * 0.75 + back * 0.28 + rim * 0.55 + 0.05) + PALE * (veins * 0.30 + fire * fire * 0.45) + ROSE * fire * low * 0.35) * power * inside;
    c += (VIOLET * 0.9 + PALE * 0.5) * line1 * power * (1.0 - smoothstep(0.92, 0.98, rad));
    return Show(i, scene, c);
}
