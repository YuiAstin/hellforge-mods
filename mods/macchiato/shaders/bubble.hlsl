// Macchiato's Frost Barrier: a snow globe. Clear glass with a thin bright edge and a glint; fine snow inside, rising and
// falling slowly; a few flakes that sink, rise again and turn; snow lying in the bottom. Damage shows as cracks of light
// between plates of ice: the sphere's turn about its upright is the damage, 45 degrees whole, 225 gone (src/fx.h).
// Everything is laid out from the surface's direction, so the turn moves nothing.
#include "ice_math.hlsli"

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
float3 Hash33(float3 p)
{
    return frac(sin(float3(dot(p, float3(127.1, 311.7, 74.7)), dot(p, float3(269.5, 183.3, 246.1)), dot(p, float3(113.5, 271.9, 124.6)))) * 43758.5453);
}
// plates of ice: how far x is from the line between its plate and the next (0 on the line)
float Plates(float3 x)
{
    float3 c = floor(x), f = frac(x);
    float f1 = 8.0, f2 = 8.0;
    for (int k = -1; k <= 1; k++)
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++)
            {
                float3 g = float3(i, j, k), r = g + Hash33(c + g) - f;
                float d = dot(r, r);
                f2 = min(f2, max(f1, d));
                f1 = min(f1, d);
            }
    return sqrt(f2) - sqrt(f1);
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
    // the snow: each sheet cuts the globe at a depth; each column of it rises and falls in its own time
    float snow = 0.0;
    for (int s = 0; s < 5; s++)
    {
        float d = -0.66 + 0.33 * s;
        float3 P = (R * q.x + U * q.y + F * d) * 13.0;
        float col = Hash3(float3(floor(P.xy), 7.0));
        P.z += 4.2 * sin(t * (0.35 + 0.2 * frac(col * 7.3)) + col * 6.2831853);
        float3 c = floor(P), f = frac(P) - 0.5;
        float h = Hash3(c);
        float3 o = (float3(h, frac(h * 17.3), frac(h * 41.7)) - 0.5) * 0.5;
        o.xy += 0.10 * float2(sin(t * 0.7 + h * 40.0), cos(t * 0.6 + h * 23.0));
        float3 dl = f - o;
        dl -= F * dot(dl, F) * 0.7;
        float size = 0.065 + 0.05 * frac(h * 91.1);
        snow += step(dot(q, q) + d * d, 0.90) * step(0.5, h) * (1.0 - smoothstep(size * 0.35, size, length(dl)));
    }
    // a few flakes, each sinking and rising again on its own line
    float flake = 0.0;
    for (int m = 0; m < 5; m++)
    {
        float h = Hash(float2(m, 2.0)), h2 = Hash(float2(m, 9.0));
        float2 at = float2((h - 0.5) * 1.15 + 0.07 * sin(t * 0.8 + h * 20.0), 0.55 * sin(t * (0.5 + 0.3 * h2) + h * 6.2831853));
        float2 gp = Turn(q - at, t * 0.5 * (h2 > 0.5 ? 1.0 : -1.0) + h * 6.0) / (0.09 + 0.05 * h2);
        flake = max(flake, Flake(gp) * step(dot(gp, gp), 1.1));
    }
    flake *= 1.0 - smoothstep(0.62, 0.80, dot(q, q));
    // the glass
    float3 c = back * lerp(float3(1.0, 1.0, 1.0), float3(0.84, 0.94, 1.0), 0.2 + 0.7 * rim);
    c += float3(0.7, 0.9, 1.0) * (light * 0.9 + 0.15) * (rim * rim * edge * 1.3 + 0.10 * rim);
    float g1 = saturate(dot(n, normalize(U * 0.62 - F * 0.62 - R * 0.48)));
    g1 *= g1; g1 *= g1; g1 *= g1; g1 *= g1; g1 *= g1;
    c += float3(1.0, 1.0, 1.0) * (light * 1.2 + 0.3) * 0.55 * g1;
    float bed = 1.0 - smoothstep(-0.88, -0.66, n.z + 0.05 * sin(n.x * 9.0) * sin(n.y * 7.0));
    c = lerp(c, float3(0.86, 0.95, 1.0) * (light * 1.5 + 0.35), 0.85 * bed);
    c += float3(0.9, 0.97, 1.0) * (light * 1.6 + 0.4) * (0.75 * saturate(snow) + 0.9 * flake) * (1.0 - bed);
    // the damage: cracks between the plates, spreading from where it began, wider and whiter as it nears breaking
    float line_ = Plates(n * 2.4 + 3.7), thin = fwidth(line_) * 1.5;
    float begun = smoothstep(-0.15, 0.0, hurt * 1.2 - (0.5 + 0.5 * sin(n.x * 3.1 + 1.0) * sin(n.y * 2.7 + 2.0) * sin(n.z * 3.3 + 0.5)));
    float wide = 0.012 + 0.035 * hurt;
    float crack = (1.0 - smoothstep(wide, wide + thin, line_)) * begun * step(0.001, hurt);
    float glow = (1.0 - smoothstep(wide, wide + 0.18, line_)) * begun * hurt;
    c += float3(0.6, 0.93, 1.0) * (light * 1.1 + 0.35) * (crack + 0.15 * glow) * (0.7 + rim);
    float gap = hf_scene_depth(screen) - hf_view_depth(i.world);
    c += float3(0.6, 0.9, 1.0) * (light * 0.5 + 0.1) * 0.8 * saturate(1.0 - gap / 0.12);
    return hf_refract(i, c);
}
