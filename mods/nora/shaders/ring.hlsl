// A blast of hers: a ring of dark light thrown out, torn at its edge, with a violet flash in its middle. k: how far it has gone.
#include "nora_math.hlsli"

Out main(In i)
{
    float2 p; float k;
    Card(i, p, k);
    float t = hf_time(), rad = length(p), a = atan2(p.y, p.x), o = 1.0 - (1.0 - k) * (1.0 - k) * (1.0 - k);
    float at = 0.12 + 0.74 * o, n = Noise(float2(cos(a), sin(a)) * 3.0 + k * 2.0) - 0.5;
    float r = (rad - at + n * 0.10 * o) / lerp(0.10, 0.03, o), ring = exp(-r * r), fade = (1.0 - k) * (1.0 - smoothstep(0.86, 0.92, rad));
    float wisps = saturate(Noise(float2(a * 4.0, rad * 5.0 - k * 6.0)) * 1.7 - 0.8) * (1.0 - smoothstep(at - 0.05, at + 0.02, rad)) * smoothstep(0.05, 0.3, rad);
    float flash = exp(-rad * rad * lerp(22.0, 40.0, k)) * saturate(1.0 - k * 3.0);
    float2 way = rad > 0.001 ? p / rad : float2(0.0, 0.0);
    float3 scene = hf_scene(hf_bend(i, hf_screen(i), float2(way.x, -way.y) * 0.03 * ring * fade));
    float light = clamp(Luma(scene), 0.15, 2.0), power = 3.0 + light * 2.0;
    float3 c = lerp(scene, float3(0.02, 0.0, 0.05) * light, wisps * 0.7 * fade);
    c += (VIOLET * (ring * 1.6 + wisps * 0.5) + PALE * flash * 1.3 + PALE * pow(ring, 6.0) * 0.8) * power * fade;
    return Show(i, scene, c);
}
