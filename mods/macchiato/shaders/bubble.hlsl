// Macchiato's Frost Barrier: clear in the middle, so she can be seen and seen through, iced over toward its edge, bending the
// scene behind; cracks light up and spread as it takes damage. The sphere's turn about its upright is the damage: 45
// degrees whole, 225 gone (src/fx.h). The ice is laid on by the world's directions, so the turn does not move it.
#define ICE_PICTURE "ice_barrier.hlsli"
#include "ice.hlsli"

Out main(In i)
{
    float3 n = hf_normal(i), to = normalize(hf_camera() - i.world);
    float turn = frac(atan2(n.y, n.x) / 6.2831853 - hf_uv(i).x + 2.0) * 360.0;
    float hurt = saturate((turn - 45.0) / 180.0);
    float3 w = pow(abs(n), 6.0);
    w /= w.x + w.y + w.z;
    float2 at = n.yz * w.x + n.xz * w.y + n.xy * w.z;
    float ice = Picture(n.yz * 0.55) * w.x + Picture(n.xz * 0.55 + 0.37) * w.y + Picture(n.xy * 0.55 + 0.71) * w.z;
    float edge = 1.0 - saturate(dot(n, to));
    float rim = edge * edge;
    float ridge = smoothstep(0.55, 0.9, ice), frost = smoothstep(0.12, 0.55, ice);
    // the scene behind, bent by the ice's thickness and more toward the edge
    float2 screen = hf_screen(i), side = float2(dot(n, hf_camera_right()), -dot(n, hf_camera_up()));
    float3 back = hf_scene(hf_bend(i, screen, side * (0.010 * rim + 0.012 * (ice - 0.35) * (0.3 + rim))));
    float light = clamp(Luma(back), 0.05, 6.0);
    float cover = saturate(0.05 + 0.17 * frost + 0.30 * ridge + rim * (0.38 + 0.55 * frost + 0.45 * ridge));
    float3 tone = lerp(float3(0.22, 0.50, 0.58), float3(0.88, 0.98, 1.0), saturate(ice * 1.2));
    float3 c = lerp(back * lerp(float3(1, 1, 1), float3(0.80, 0.95, 1.0), 0.5 + 0.5 * rim), tone * (light * 1.6 + 0.12), cover);
    // the damage: more of the ice's lines light up, whiter as it nears breaking
    float from = lerp(1.02, 0.50, hurt), crack = smoothstep(from, from + 0.10, ice) * hurt;
    c += float3(0.55, 0.92, 1.0) * crack * (light * 0.9 + 0.25) * (0.5 + rim);
    // frost where it meets the ground, and a thin bright outline
    float gap = hf_scene_depth(screen) - hf_view_depth(i.world);
    c += float3(0.6, 0.9, 1.0) * (light * 0.5 + 0.1) * (0.8 * saturate(1.0 - gap / 0.12) + pow(edge, 7.0));
    return hf_refract(i, c);
}
