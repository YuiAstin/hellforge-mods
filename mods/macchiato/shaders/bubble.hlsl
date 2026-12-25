// Macchiato's Frost Barrier: a snow globe. Clear glass with a thin bright edge and a glint, snow drifting slowly up and
// down inside in six sheets, a few big flakes turning near the front, snow lying in the bottom. Damage shows as
// lit cracks in the glass: the sphere's turn about its upright is the damage, 45 degrees whole, 225 gone (src/fx.h).
// Everything is laid out from the surface's direction, so the turn moves nothing.
#include "ice_cracks.hlsli"
#include "ice.hlsli"

float Hash3(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
float Seg(float2 p, float2 a, float2 b)
{
    float2 pa = p - a, ba = b - a;
    return length(pa - ba * saturate(dot(pa, ba) / dot(ba, ba)));
}
// a six-armed flake, 1 from its middle to its tips
float Flake(float2 p)
{
    float r = length(p), a = atan2(p.y, p.x);
    a = abs(frac(a / 1.0471976 + 0.5) - 0.5) * 1.0471976;
    float2 q = float2(cos(a), sin(a)) * r;
    float d = min(Seg(q, float2(0.0, 0.0), float2(0.95, 0.0)), min(Seg(q, float2(0.45, 0.0), float2(0.62, 0.29)), Seg(q, float2(0.70, 0.0), float2(0.80, 0.17))));
    return 1.0 - smoothstep(0.03, 0.075, d);
}
// one flake to a cell of `g` in some, bobbing and turning slowly
float Flakes(float2 g, float t, float seed)
{
    float gh = Hash3(float3(floor(g), seed));
    float2 gp = frac(g) - 0.5 - (float2(gh, frac(gh * 13.7)) - 0.5) * 0.2 - float2(0.04 * sin(t * 0.5 + gh * 9.0), 0.10 * sin(t * 0.33 + gh * 30.0));
    float sn, cs;
    sincos(t * 0.25 * (gh > 0.5 ? 1.0 : -1.0) + gh * 6.0, sn, cs);
    gp = float2(gp.x * cs - gp.y * sn, gp.x * sn + gp.y * cs) / (0.17 + 0.09 * frac(gh * 5.1));
    return step(0.4, gh) * Flake(gp) * step(dot(gp, gp), 1.1);
}

Out main(In i)
{
    float3 n = hf_normal(i), to = normalize(hf_camera() - i.world);
    float turn = frac(atan2(n.y, n.x) / 6.2831853 - hf_uv(i).x + 2.0) * 360.0;
    float hurt = saturate((turn - 45.0) / 180.0);
    float3 R = hf_camera_right(), U = hf_camera_up(), F = hf_camera_forward();
    float2 q = float2(dot(n, R), dot(n, U));
    float edge = 1.0 - saturate(dot(n, to)), rim = edge * edge, t = hf_time();
    float2 screen = hf_screen(i);
    float3 back = hf_scene(hf_bend(i, screen, float2(q.x, -q.y) * 0.014 * rim));
    float light = clamp(Luma(back), 0.05, 6.0);
    // the snow: each sheet cuts the globe at a depth; a column of it drifts up or down, each speck swaying in its cell
    float snow = 0.0;
    for (int s = 0; s < 6; s++)
    {
        float d = -0.70 + 0.28 * s;
        float3 P = (R * q.x + U * q.y + F * d) * 5.0;
        float col = Hash3(float3(floor(P.xy), 7.0));
        P.z += t * (col > 0.5 ? 1.0 : -1.0) * (0.25 + 0.35 * frac(col * 7.3));
        float3 c = floor(P), f = frac(P) - 0.5;
        float h = Hash3(c);
        float3 o = (float3(h, frac(h * 17.3), frac(h * 41.7)) - 0.5) * 0.4;
        o.xy += 0.10 * float2(sin(t * 0.7 + h * 40.0), cos(t * 0.6 + h * 23.0));
        float3 dl = f - o;
        dl -= F * dot(dl, F) * 0.7;
        float size = 0.10 + 0.09 * frac(h * 91.1);
        snow += step(dot(q, q) + d * d, 0.90) * step(0.22, h) * (1.0 - smoothstep(size * 0.35, size, length(dl)));
    }
    // a few big flakes, in two sheets
    float flake = (Flakes(q * 1.5 + float2(0.3, 0.1), t, 3.0) + 0.7 * Flakes(q * 2.1 + float2(0.8, 0.45), t * 0.8, 11.0)) * step(dot(q, q), 0.70);
    // the glass
    float3 c = back * lerp(float3(1.0, 1.0, 1.0), float3(0.84, 0.94, 1.0), 0.2 + 0.7 * rim);
    float e5 = rim * rim * edge;
    c += float3(0.7, 0.9, 1.0) * (light * 0.9 + 0.15) * (e5 * 1.3 + 0.10 * rim);
    float g1 = saturate(dot(n, normalize(U * 0.62 - F * 0.62 - R * 0.48)));
    g1 *= g1; g1 *= g1; g1 *= g1; g1 *= g1; g1 *= g1;
    c += float3(1.0, 1.0, 1.0) * (light * 1.2 + 0.3) * 0.55 * g1;
    float3 w = abs(n) * abs(n);
    w = w * w * w;
    w /= w.x + w.y + w.z;
    float ice = Picture(n.yz * 0.55) * w.x + Picture(n.xz * 0.55 + 0.37) * w.y + Picture(n.xy * 0.55 + 0.71) * w.z;
    float bed = (1.0 - smoothstep(-0.88, -0.62, n.z)) * (0.75 + 0.25 * ice);
    c = lerp(c, float3(0.86, 0.95, 1.0) * (light * 1.5 + 0.35), 0.85 * bed);
    c += float3(0.9, 0.97, 1.0) * (light * 1.6 + 0.4) * (0.8 * saturate(snow) + 0.9 * flake) * (1.0 - bed);
    // the damage: more of the cracks light up, whiter as it nears breaking
    float from = lerp(1.02, 0.45, hurt), crack = smoothstep(from, from + 0.10, ice) * hurt;
    c += float3(0.55, 0.92, 1.0) * crack * (light * 0.9 + 0.3) * (0.6 + rim);
    float gap = hf_scene_depth(screen) - hf_view_depth(i.world);
    c += float3(0.6, 0.9, 1.0) * (light * 0.5 + 0.1) * 0.8 * saturate(1.0 - gap / 0.12);
    return hf_refract(i, c);
}
