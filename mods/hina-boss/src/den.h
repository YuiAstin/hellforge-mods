/* Her part of the Gehenna Dungeon: she waits in the Great Hall, wakes when a Helldiver comes in (or hurts her) and stays in the
 * hall while she fights. The dungeon's host asks for it every frame (hina_boss_den in hina_boss.c); nobody else does, so
 * outside the dungeon none of this is on.
 *
 * The hall has an arcade down each side (hina_boss_den_rows): a row of columns along y with arches between them. She goes
 * through an arch by its middle, and nowhere else: what is over the columns looks solid but stops no ray. */
typedef struct { float x, first, step, half, thick; int n; } DenRow;   /* the line, the first arch's middle, from one to the next; how far off a middle she may be, and how far off the line that counts */
static struct { int on, tries, won, rows; float spot[3], box[4]; DenRow row[4]; double next; } g_den;   /* box: x0 y0 x1 y1 */
static DenRow g_denRow[4];   /* as the dungeon gave them: kept from one mission to the next */
static int g_denRowN;
static int DenArch(const DenRow* r, float y)   /* the arch nearest to y */
{
    int i = (int)floorf((y - r->first) / r->step + 0.5f);
    return i < 0 ? 0 : i >= r->n ? r->n - 1 : i;
}
static float DenMid(const DenRow* r, int i) { return r->first + r->step * (float)i; }
/* is the straight way from a to b clear of this row's columns? */
static int DenPast(const DenRow* r, const float a[2], const float b[2])
{
    float u0 = 0, u1 = 1, dx = b[0] - a[0], lo = r->x - r->thick, hi = r->x + r->thick;
    if (fabsf(dx) < 1e-4f) { if (a[0] <= lo || a[0] >= hi) return 1; }
    else
    {
        float s = (lo - a[0]) / dx, e = (hi - a[0]) / dx;
        u0 = fmaxf(0, fminf(s, e)); u1 = fminf(1, fmaxf(s, e));
        if (u0 >= u1) return 1;
    }
    float y0 = a[1] + (b[1] - a[1]) * u0, y1 = a[1] + (b[1] - a[1]) * u1, mid = DenMid(r, DenArch(r, (y0 + y1) / 2));
    return fabsf(y0 - mid) <= r->half && fabsf(y1 - mid) <= r->half;
}
static int DenWay(const float a[2], const float b[2])
{
    for (int i = 0; g_den.on && i < g_den.rows; i++) if (!DenPast(&g_den.row[i], a, b)) return 0;
    return 1;
}
static int DenHas(const float p[3]) { return !g_den.on || (p[0] >= g_den.box[0] && p[1] >= g_den.box[1] && p[0] <= g_den.box[2] && p[1] <= g_den.box[3] && DenWay(p, p)); }
/* into the hall, and off a column to the side it is on */
static void DenHold(float p[3])
{
    if (!g_den.on) return;
    for (int i = 0; i < 2; i++) p[i] = p[i] < g_den.box[i] ? g_den.box[i] : p[i] > g_den.box[i + 2] ? g_den.box[i + 2] : p[i];
    for (int i = 0; i < g_den.rows; i++) if (!DenPast(&g_den.row[i], p, p)) p[0] = g_den.row[i].x + (p[0] < g_den.row[i].x ? -1.01f : 1.01f) * g_den.row[i].thick;
}
/* Where to head now to get from p to `to`: straight there, or to the arch that is least out of the way: before it first, then
 * through. Asked anew each frame, it needs no memory. 1: there is a turn on the way */
static int DenNext(const float p[2], const float to[2], float out[2])
{
    const DenRow* r = NULL;
    out[0] = to[0]; out[1] = to[1];
    for (int i = 0; g_den.on && i < g_den.rows; i++) if (!DenPast(&g_den.row[i], p, to) && (!r || fabsf(g_den.row[i].x - p[0]) < fabsf(r->x - p[0]))) r = &g_den.row[i];
    if (!r) return 0;
    float here = p[0] < r->x ? -1.0f : 1.0f, there = to[0] < r->x ? -1.0f : 1.0f, best = 1e9f, off = r->thick + 0.3f;
    int arch = DenArch(r, p[1]);
    if (fabsf(p[0] - r->x) < r->thick && DenPast(r, p, p)) {}   /* she is in one: out of it first */
    else if (fabsf(to[0] - r->x) < r->thick) arch = DenArch(r, to[1]);   /* it ends in one */
    else
        for (int i = 0; i < r->n; i++)
        {
            float y = DenMid(r, i), d = hypotf(p[0] - r->x, p[1] - y) + hypotf(to[0] - r->x, to[1] - y);
            if (d < best) { best = d; arch = i; }
        }
    out[1] = DenMid(r, arch);
    out[0] = r->x + there * off;
    if (!DenPast(r, p, out)) out[0] = r->x + here * off;
    return 1;
}
