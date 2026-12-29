// The hex between its two bursts: rings and motes drawn in to its middle, faster as the second burst nears. k: how near it is.
#include "nora_math.hlsli"

Out main(In i)
{
    float2 p; float k;
    Card(i, p, k);
    float rad = length(p), a = atan2(p.y, p.x), edge = 1.0 - smoothstep(0.84, 0.92, rad), turn = k * k * 9.0;
    float c1 = 0.0;
    for (int j = 0; j < 3; j++)   // three rings on their way in
    {
        float g = frac(k * k * 4.0 + k + j / 3.0), at = 0.86 * (1.0 - g), w = (rad - at) / 0.018;
        c1 += exp(-w * w) * smoothstep(0.0, 0.25, g) * (1.0 - smoothstep(0.85, 1.0, g));
    }
    // a seal: two crossed squares that turn and draw together
    float size = lerp(0.62, 0.20, k * k);
    float2 q = Turn(p, turn);
    float seal = 0.0;
    for (int m = 0; m < 2; m++)
    {
        float2 z = abs(Turn(q, m * 0.7853982));
        float w2 = (max(z.x, z.y) - size * 0.8) / 0.012;
        seal += exp(-w2 * w2);
    }
    // motes on their way in: a round one in some cells of a ring-shaped grid
    float2 g2 = float2((a + turn * 0.3 + 3.1415927) * 7.0, (rad + k * 1.6) * 11.0), cell = floor(g2), at2 = frac(g2) - 0.5;
    float2 off = (float2(Hash(cell), Hash(cell + 5.3)) - 0.5) * 0.5, m2 = (at2 - off) * float2(rad * 11.0 / 7.0, 1.0);
    float motes = step(0.86, Hash(cell + 2.7)) * exp(-dot(m2, m2) * 90.0) * smoothstep(0.1, 0.3, rad);
    float heart = exp(-rad * rad * 60.0) * (0.3 + 2.2 * k * k);
    float3 scene = hf_scene(hf_bend(i, hf_screen(i), float2(-p.x, p.y) * 0.05 * k * exp(-rad * 4.0)));
    float light = clamp(Luma(scene), 0.15, 2.0), power = (2.5 + light * 1.8) * (0.55 + 0.9 * k);
    float3 c = lerp(scene, scene * 0.45, (1.0 - smoothstep(0.0, size, rad)) * k * 0.8);
    c += (VIOLET * (c1 * 0.7 + seal * 1.1 + motes * 1.6) + PALE * (heart + seal * 0.35)) * power * edge;
    return Show(i, scene, c);
}
