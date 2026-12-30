/* Her part of the Gehenna Dungeon: she waits in the Great Hall, wakes when a Helldiver comes in (or hurts her), stays in the hall
 * while she fights, and once beaten comes down and stays there. The dungeon's host asks for it every frame (hina_boss_den in
 * hina_boss.c); nobody else does, so outside the dungeon none of this is on. */
static struct { int on, tries, won, down; float spot[3], box[4]; double next; } g_den;   /* box: x0 y0 x1 y1 */
static int DenHas(const float p[3]) { return !g_den.on || (p[0] >= g_den.box[0] && p[1] >= g_den.box[1] && p[0] <= g_den.box[2] && p[1] <= g_den.box[3]); }
static void DenHold(float p[3])
{
    if (!g_den.on) return;
    for (int i = 0; i < 2; i++) p[i] = p[i] < g_den.box[i] ? g_den.box[i] : p[i] > g_den.box[i + 2] ? g_den.box[i + 2] : p[i];
}
