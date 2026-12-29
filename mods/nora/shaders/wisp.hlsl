// One of her spirits: a dark heart with a burning rim, a slit of light for an eye, and flames that lick upward and trail. k says which: 0.1 the calm
// one she sends to watch, 0.5 a hunter (rose, restless), 0.9 a ball of fire (the great one she throws and the small ones a spirit spits).
#include "nora_math.hlsli"

Out main(In i)
{
    float2 p; float k;
    Card(i, p, k);
    float t = hf_time(), angry = smoothstep(0.3, 0.5, k) * (1.0 - smoothstep(0.6, 0.8, k)), sharp = smoothstep(0.7, 0.9, k);
    float3 hue = lerp(lerp(VIOLET, ROSE, angry), PALE, sharp * 0.6);
    float rad = length(p), edge = 1.0 - smoothstep(0.74, 0.92, rad);
    // flames: the shape drawn up and torn by two layers of noise climbing it
    float2 q = p; q.y += 0.12;
    float lick = saturate(q.y + 0.15);
    q.x += (Noise(float2(p.x * 3.0 + 7.0, p.y * 2.6 - t * 2.2)) - 0.5) * 0.55 * lick;
    float tall = q.y > 0.0 ? 1.65 : 1.0;
    float body = length(float2(q.x * (1.0 + lick * 0.9), q.y / tall));
    float torn = (Noise(p * 5.0 + float2(0.0, -t * 3.1)) - 0.5) * 0.16 + (Noise(p * 11.0 + float2(3.0, -t * 5.0)) - 0.5) * 0.07;
    float d = body - 0.34 - torn * (0.4 + lick);
    float heart = 1.0 - smoothstep(-0.13, -0.05, d), rim = exp(-abs(d + 0.03) * 22.0), glow = exp(-max(d, 0.0) * 7.0);
    // its eye: a slit, two for a hunter
    float2 e = p - float2(0.05 * sin(t * 0.7), -0.06);
    e.x = lerp(e.x, abs(e.x) - 0.10, angry);
    e = Turn(e, angry * 0.5);
    float eye = exp(-(e.x * e.x * lerp(160.0, 90.0, angry) + e.y * e.y * 900.0)) * step(0.06, frac(t * 0.23 + 0.5));
    // a ball of fire: a white heart, a boiling skin and tongues that lick up off it
    float boil = Noise(p * 4.5 + float2(2.0, -t * 5.0)) * 0.6 + Noise(p * 10.0 + float2(5.0, -t * 9.0)) * 0.4;
    float ball = length(float2(p.x, p.y > 0.0 ? p.y * 0.72 : p.y)) - 0.40 - (boil - 0.5) * lerp(0.16, 0.42, saturate(p.y + 0.3));
    float skin = 1.0 - smoothstep(-0.10, 0.03, ball), hot = 1.0 - smoothstep(-0.42, -0.12, ball), halo = exp(-max(ball, 0.0) * 8.0);
    float3 scene = hf_scene(hf_bend(i, hf_screen(i), p * 0.02 * glow * edge));
    float light = clamp(Luma(scene), 0.15, 2.0), power = 3.0 + light * 2.0;
    float3 c = lerp(scene, float3(0.015, 0.0, 0.04) * light, heart * 0.92 * (1.0 - sharp) * edge);
    c += hue * power * (rim * 1.7 + glow * glow * 0.55) * (1.0 - sharp) * edge;
    c += lerp(PALE, float3(1.0, 0.8, 0.9), angry) * power * 2.4 * eye * (1.0 - sharp) * edge;
    c = lerp(c, scene * 0.5, skin * sharp * edge * 0.8);
    c += (VIOLET * (skin * (0.8 + boil * 1.2) + halo * halo * 0.7) + ROSE * skin * boil * 0.6 + PALE * hot * (0.7 + boil) * 1.5) * power * sharp * edge;
    return Show(i, scene, c);
}
