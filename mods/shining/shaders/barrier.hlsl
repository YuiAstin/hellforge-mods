// Shining's barrier (Auto Protect), after her skill art, sampled by Antigravity (claude-tools/shining/barrier_sample.json
// on Yui's PC): a clear ball of indigo night; a honeycomb of pointy-topped cells, about 13 across, its thin lines nearly
// unseen in the inner half, pale champagne from there and peach-gold in the outer fifth; a thin pale-yellow outline (2.7%
// of the radius) with a peach glow inside it (5%); a pale ring where it meets the ground.
// All maths, no pictures (as Macchiato's Frost Barrier is drawn), on HellForge's "refract" host: the scene behind shows
// through, darker and bluer. The barrier's strength left is read from the unit's turn about its upright, which a ball
// does not show (src/shining.c): 20 degrees whole to 170 gone. Cells go dark one by one as it drains.
// Creed Field (0.28.0; Yui: "reuse the barrier but add some stars that float upward like her reference image"): the same
// ball with her art's gold four-pointed stars, each with its thin ring, rising through it. The turn says so: 185 is
// Creed Field alone (the honeycomb fainter, nothing drains), 200 to 350 is the barrier, whole to gone, inside the field.
#include "hellforge_shader_refract.hlsli"

float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
float Luma(float3 c) { return dot(c, float3(0.21, 0.72, 0.07)); }

// A honeycomb of pointy-topped cells 1 across (flat to flat): xy the place within the cell, zw the cell.
float4 HexCell(float2 p)
{
    float2 s = float2(1.0, 1.7320508);
    float2 a = (floor(p / s) + 0.5) * s, b = (floor((p - s * 0.5) / s) + 0.5) * s + s * 0.5;
    float2 da = p - a, db = p - b;
    float pick = step(dot(da, da), dot(db, db));
    return float4(lerp(db, da, pick), lerp(b, a, pick));
}
// 0 at a cell's middle, 0.5 on its edge
float HexEdge(float2 h)
{
    h = abs(h);
    return max(h.x, dot(h, float2(0.5, 0.8660254)));
}
// a small four-pointed light, 1 at its middle
float Glint(float2 p)
{
    p = abs(p);
    float cross_ = max(0.0, 1.0 - (p.x * 9.0 + p.y)) + max(0.0, 1.0 - (p.y * 9.0 + p.x));
    return saturate(cross_) * saturate(1.0 - dot(p, p));
}

Out main(In i)
{
    float3 n = hf_normal(i), to = normalize(hf_camera() - i.world);
    float turn = frac(atan2(n.y, n.x) / 6.2831853 - hf_uv(i).x + 2.0) * 360.0;
    float field = step(176.0, turn), alone = field * step(turn, 194.0);
    float left = lerp(1.0 - saturate((turn - lerp(20.0, 200.0, field)) / 150.0), 1.0, alone);
    float3 R = hf_camera_right(), U = hf_camera_up();
    float2 q = float2(dot(n, R), dot(n, U));
    float facing = saturate(dot(n, to)), edge = 1.0 - facing, t = hf_time();
    float2 screen = hf_screen(i);
    float3 back = hf_scene(hf_bend(i, screen, float2(q.x, -q.y) * 0.006 * edge * edge));
    float light = clamp(Luma(back), 0.05, 6.0);

    // the honeycomb: laid on the ball as seen (cells smaller toward the rim, as on a ball), about thirteen across
    float r = sqrt(saturate(1.0 - facing * facing));             // 0 in the middle of the ball as seen, 1 on its outline
    float2 p = q / (1.0 + facing) * 10.5;
    float4 cell = HexCell(p);
    float d = HexEdge(cell.xy), thin = fwidth(d) * 1.2 + 0.003;
    float h = Hash(cell.zw);
    float line_ = smoothstep(0.5 - 0.022 - thin, 0.5 - 0.022 + thin, d);
    float soft = smoothstep(0.36, 0.5, d);
    float mid = smoothstep(0.42, 0.62, r), outer = smoothstep(0.72, 0.92, r);
    float lit = step(h, left);                                   // this cell still stands
    float breathe = 0.82 + 0.18 * sin(t * 1.1 + h * 6.2831853);
    float worn = 1.0 - 0.45 * (1.0 - left) * (0.5 + 0.5 * sin(t * 9.0 + h * 40.0));   // under 3 flashes a second

    float3 indigo = float3(0.035, 0.035, 0.10), champagne = float3(1.0, 0.82, 0.58), peach = float3(1.0, 0.55, 0.20), pale = float3(1.0, 0.80, 0.34);
    // the night inside: what is behind, darker and bluer, with a little indigo of its own
    float3 c = back * lerp(float3(1.0, 1.0, 1.0), float3(0.52, 0.54, 0.92), 0.30 + 0.22 * r);
    c += indigo * (light * 0.8 + 0.25) * (0.5 + 0.5 * r);
    // small lights in it
    float2 g = p * 2.7, gc = floor(g);
    float gh = Hash(gc + 17.0);
    float star = step(0.94, gh) * Glint((frac(g) - 0.5) * 2.6) * (0.5 + 0.5 * sin(t * (0.8 + gh) + gh * 50.0));
    c += champagne * (light * 0.8 + 0.2) * 0.35 * star;
    // the lines, and the soft shoulder beside them
    float weight = (0.07 + 0.40 * mid + 0.53 * outer) * breathe * worn * (0.30 + 0.70 * lit) * (1.0 - 0.55 * alone);
    c += lerp(champagne, peach, outer) * (light * 1.2 + 0.30) * (0.85 * line_ + 0.20 * soft * soft) * weight;
    // the outline: thin and pale yellow, peach inside it
    float rim = smoothstep(0.955, 0.985, r), band = smoothstep(0.86, 0.975, r);
    c += peach * (light * 0.9 + 0.25) * 0.85 * band * band;
    c += pale * (light * 1.4 + 0.45) * 1.15 * rim;
    // where it meets the ground and whatever stands in it: a pale ring with an amber shoulder
    float gap = hf_scene_depth(screen) - hf_view_depth(i.world);
    c += pale * (light * 1.2 + 0.35) * 1.2 * saturate(1.0 - gap / 0.05);
    c += peach * (light * 0.8 + 0.2) * 0.5 * saturate(1.0 - gap / 0.22);
    // Creed Field's stars: columns of them rising through the ball as seen, each a four-pointed gold light, taller than
    // wide, with a thin ring round its middle; they come in at the bottom and go out toward the top and the outline
    float3 gold = float3(1.0, 0.66, 0.16);
    float stars = 0.0;
    for (int k = 0; k < 2; k++)
    {
        float scale = k == 0 ? 2.2 : 3.6, speed = k == 0 ? 0.16 : 0.24;
        float2 sp = float2(q.x * scale + k * 0.37, q.y * scale * 0.62 - t * speed * scale * 0.62);
        float2 sc = floor(sp);
        float sh = Hash(sc + 31.0 + k * 7.0), sh2 = Hash(sc + 5.0 + k * 13.0);
        float2 o = (frac(sp) - 0.5 - (float2(sh2, sh) - 0.5) * 0.45) * float2(1.0, 1.0 / 0.62);
        float size = (k == 0 ? 0.58 : 0.36) * (0.65 + 0.7 * sh2);
        float2 a2 = abs(o) / size;
        float ray = max(0.0, 1.0 - (a2.x * 7.5 + a2.y * 0.9)) + max(0.0, 1.0 - (a2.y * 10.0 + a2.x * 1.6));
        float core = exp(-dot(a2, a2) * 26.0);
        float ringD = abs(length(a2) - 0.24);
        float ring = smoothstep(0.045, 0.0, ringD) * 0.8;
        float twinkle = 0.65 + 0.35 * sin(t * (1.6 + sh * 2.0) + sh2 * 40.0);
        stars += step(0.30, sh) * (saturate(ray) * 1.4 + core * 1.8 + ring) * twinkle;
    }
    float up = smoothstep(-0.95, -0.55, q.y) * smoothstep(0.98, 0.62, q.y) * smoothstep(0.98, 0.84, r);
    c += gold * (light * 3.2 + 2.0) * stars * up * field;
    c += peach * (light * 0.6 + 0.12) * 0.25 * field * smoothstep(-0.2, -0.95, q.y) * smoothstep(0.97, 0.7, r);   // a warm floor they rise from
    return hf_refract(i, c);
}
