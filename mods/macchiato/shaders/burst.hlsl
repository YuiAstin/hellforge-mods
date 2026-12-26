// A block of ice breaking: three rings of glowing shards thrown out from the middle, each a pointed sliver with a lit and
// a shaded facet, tumbling and shrinking as it flies; a cold halo about them; cracks of light at the start, a ring that bends the scene, a short cold flash.
// The card is round and rolls: its roll against the camera is how far the burst has gone (10 degrees to 170, src/fx.h),
// and the picture is turned back by as much.
#include "ice_math.hlsli"

// The shards of one ring at p: x how much of the pixel one covers, y its shade. `dist` how far out they are, `len` their length.
float2 Shards(float2 p, float count, float seed, float dist, float len, float k, float px)
{
    float id0 = floor((atan2(p.y, p.x) / 6.2831853 + 0.5) * count);
    float2 best = float2(0.0, 0.0);
    for (int j = -1; j <= 1; j++)   // a shard may lean over its neighbours' share of the ring
    {
        float id = id0 + j, key = fmod(id + count, count);
        float h = Hash(float2(key, seed)), h2 = Hash(float2(key, seed + 3.1)), h3 = Hash(float2(key, seed + 7.7));
        float2 q = Turn(p, -((id + 0.5 + (h - 0.5) * 0.5) / count - 0.5) * 6.2831853);   // x out from the middle, y across
        q.x -= dist * (0.55 + 0.75 * h2);
        q = Turn(q, (h3 - 0.5) * 3.2 * k);
        float size = len * (0.6 + 0.8 * h3) * (1.0 - 0.45 * k), wide = size * (0.16 + 0.16 * h);
        float u = q.x / size, v = q.y / wide;
        // a sliver: blunt behind, long and pointed ahead
        float edge = (u < 0.0 ? 1.0 + u / 0.4 : 1.0 - u) - abs(v);
        float cover = smoothstep(0.0, 2.0 * px / wide, edge);
        float shade = (v > 0.0 ? 0.95 : 0.5) + 0.3 * (h2 - 0.5) - 0.25 * saturate(-u * 2.0);
        if (cover > best.x) best = float2(cover, shade);
    }
    return best;
}

Out main(In i)
{
    float2 uv = hf_uv(i), ux = ddx(uv), uy = ddy(uv);
    float3 along = (ddx(i.world) * uy.y - ddy(i.world) * ux.y) * (ux.x * uy.y - ux.y * uy.x < 0.0 ? -1.0 : 1.0);
    float roll = atan2(dot(along, hf_camera_up()), dot(along, hf_camera_right()));
    float k = saturate((roll - 0.1745329) / 2.7925268);
    float2 p = Turn((uv - 0.5) * 2.0, roll);
    float px = 2.0 * max(length(ux), length(uy));   // a pixel, in p's units
    float rad = length(p), o = 1.0 - (1.0 - k) * (1.0 - k) * (1.0 - k);
    float2 big = Shards(p, 9.0, 1.0, 0.10 + 0.52 * o, 0.34, k, px);
    float2 mid = Shards(Turn(p, 0.4), 14.0, 5.0, 0.10 + 0.70 * o, 0.20, k, px);
    float2 bit = Shards(Turn(p, 1.3), 24.0, 9.0, 0.08 + 0.86 * o, 0.09, k, px);
    float ringAt = 0.15 + 0.8 * o, rd = (rad - ringAt) / 0.07, ring = exp(-rd * rd) * (1.0 - k);
    float2 way = rad > 0.001 ? p / rad : float2(0.0, 0.0);
    float3 back = hf_scene(hf_bend(i, hf_screen(i), float2(way.x, -way.y) * (0.022 * ring + 0.014 * max(big.x, mid.x)) * (1.0 - smoothstep(0.80, 0.92, rad))));
    float light = clamp(Luma(back), 0.08, 6.0);
    float fade = (1.0 - smoothstep(0.65, 1.0, k)) * (1.0 - smoothstep(0.84, 0.92, rad));
    float3 deep = float3(0.10, 0.36, 0.46), pale = float3(0.95, 1.0, 1.0), c = back;
    c = lerp(c, lerp(deep, pale, bit.y) * (light * 1.4 + 0.25), bit.x * fade * 0.8);
    c = lerp(c, lerp(deep, pale, mid.y) * (light * 1.6 + 0.30), mid.x * fade * 0.9);
    // the biggest catch a warm light on their lit side now and then
    float3 lit = lerp(lerp(deep, pale, big.y), float3(1.0, 0.74, 0.48), 0.5 * step(0.9, big.y) * step(0.6, Hash(float2(floor((atan2(p.y, p.x) / 6.2831853 + 0.5) * 9.0), 2.0))));
    c = lerp(c, lit * (light * 1.8 + 0.35), big.x * fade * 0.94);
    // cracks of light out of the middle as it starts
    float a = atan2(p.y, p.x) * 3.0, n = lerp(Hash(float2(floor(a), 4.0)), Hash(float2(floor(a) + 1.0, 4.0)), smoothstep(0.0, 1.0, frac(a)));
    float reach = 0.25 + 0.7 * saturate(k * 4.0), rays = smoothstep(0.55, 0.85, n) * (1.0 - smoothstep(reach * 0.3, reach, rad)) * saturate(1.0 - k * 3.5);
    // the ice glows: each shard by its own light, and a cold halo about where they fly
    float lifeGlow = (1.0 - k) * (1.0 - k), hr = (rad - (0.12 + 0.55 * o)) / 0.38;
    c += float3(0.45, 0.85, 1.0) * fade * (7.0 * big.x * big.y + 5.0 * mid.x * mid.y + 4.0 * bit.x) * (0.4 + 0.6 * lifeGlow);
    c += float3(0.35, 0.75, 1.0) * 3.5 * exp(-hr * hr) * lifeGlow * (1.0 - smoothstep(0.55, 0.90, rad));   // gone before the card's eight sides
    c += float3(0.6, 0.93, 1.0) * (light * 1.5 + 0.4) * (0.35 * ring + rays + (1.0 - smoothstep(0.0, 0.5, rad)) * saturate(1.0 - k * 4.5)) * (1.0 - smoothstep(0.84, 0.92, rad));
    return hf_refract(i, c);
}
