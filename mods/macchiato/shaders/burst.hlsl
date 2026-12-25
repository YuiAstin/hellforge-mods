// A block of ice breaking: shards thrown out from the middle in two layers, a ring that bends the scene, and a short cold
// flash. The card is round and rolls: its roll against the camera is how far the burst has gone (10 degrees to 170,
// src/fx.h), and the picture is turned back by as much.
#include "ice_shatter.hlsli"
#include "ice.hlsli"

float Shards(float2 p, float size)
{
    float2 q = p / size;
    return all(abs(q) < 0.98) ? Picture(q * 0.5 + 0.5) : 0.0;
}
float2 Turn(float2 p, float a) { float s, c; sincos(a, s, c); return float2(p.x * c - p.y * s, p.x * s + p.y * c); }

Out main(In i)
{
    float2 uv = hf_uv(i), ux = ddx(uv), uy = ddy(uv);
    float3 along = (ddx(i.world) * uy.y - ddy(i.world) * ux.y) * (ux.x * uy.y - ux.y * uy.x < 0.0 ? -1.0 : 1.0);
    float roll = atan2(dot(along, hf_camera_up()), dot(along, hf_camera_right()));
    float k = saturate((roll - 0.1745329) / 2.7925268);
    float2 p = Turn((uv - 0.5) * 2.0, roll);
    float rad = length(p), out_ = 1.0 - (1.0 - k) * (1.0 - k) * (1.0 - k);
    float near_ = Shards(p, 0.40 + 0.58 * out_), far_ = Shards(Turn(p, 2.1), 0.28 + 0.50 * out_);
    // the shards thin from their edges in as they go
    float gone = 0.12 + 0.75 * smoothstep(0.35, 1.0, k);
    float a = smoothstep(gone, gone + 0.12, near_), b = smoothstep(gone, gone + 0.12, far_) * (1.0 - a);
    float hole = 0.62 * smoothstep(0.2, 1.0, k);   // the middle empties as they fly
    a *= smoothstep(hole - 0.22, hole + 0.02, rad);
    b *= smoothstep(hole - 0.30, hole - 0.05, rad);
    float ringAt = 0.15 + 0.8 * out_, ring = exp(-((rad - ringAt) / 0.07) * ((rad - ringAt) / 0.07)) * (1.0 - k);
    float2 screen = hf_screen(i), way = rad > 0.001 ? p / rad : float2(0, 0);
    float3 back = hf_scene(hf_bend(i, screen, float2(way.x, -way.y) * (0.022 * ring + 0.012 * a * near_)));
    float light = clamp(Luma(back), 0.08, 6.0);
    float3 c = back;
    float fade = (1.0 - smoothstep(0.7, 1.0, k)) * smoothstep(1.0, 0.92, rad);
    float3 far_tone = lerp(float3(0.10, 0.34, 0.42), float3(0.55, 0.85, 0.92), far_);
    float3 near_tone = lerp(float3(0.20, 0.50, 0.58), float3(0.95, 1.0, 1.0), near_);
    // a few of the brightest facets catch a warm light
    float warm = smoothstep(0.80, 0.95, near_) * step(0.72, frac(sin(floor(atan2(p.y, p.x) * 3.5) * 12.9898) * 43758.5453));
    near_tone = lerp(near_tone, float3(1.0, 0.72, 0.45), warm * 0.6);
    c = lerp(c, far_tone * (light * 1.2 + 0.15), b * fade * 0.75);
    c = lerp(c, near_tone * (light * 1.8 + 0.35), a * fade * 0.92);
    c += float3(0.6, 0.93, 1.0) * (light * 1.5 + 0.4) * (0.35 * ring + smoothstep(0.55, 0.0, rad) * saturate(1.0 - k * 4.5)) * smoothstep(1.0, 0.92, rad);
    return hf_refract(i, c);
}
