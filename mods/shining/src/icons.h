/* The game's own stratagem icons for her screen (0.8.0), with nothing of the game's shipped in the mod: the icons are
 * vector drawings in a XAML dictionary of the game's UI (content/ui/shared/resources/generated_icons/stratagem_icons:
 * a DataTemplate of filled Paths on a 256 x 256 canvas for each, and a DataTrigger from each stratagem's own name to
 * its template). The loaded resource is read from the engine (ResourceManagerGet: +0 its length, +16 its text), and
 * each icon she can use is drawn here into a 64 x 64 picture: the path data's M L H V C Z (and their relative forms)
 * flattened and filled by scanline with the nonzero rule, one sample row per canvas unit and exact coverage across.
 * IconsLoad runs on the game thread once; the pictures are made on the screen's own thread from the finished pixels. */
#define ICON 64
#define TYPE_XAML 0x46BC82AAE9AE0565ull
#define NAME_ICONS 0x7C6E2910B1A074A6ull   /* content/ui/shared/resources/generated_icons/stratagem_icons */
static uint8_t* g_iconPx[NSTRAT];
static atomic_int g_iconReady[NSTRAT];
static atomic_int g_iconsDone;

typedef struct IcEdge { float x0, y0, x1, y1; } IcEdge;
static IcEdge* g_icEdges;
static int g_icN, g_icCap;
static void IcLine(float x0, float y0, float x1, float y1)
{
    if (y0 == y1) return;
    if (g_icN == g_icCap)
    {
        int cap = g_icCap ? g_icCap * 2 : 4096;
        IcEdge* e = (IcEdge*)realloc(g_icEdges, (size_t)cap * sizeof *e);
        if (!e) return;
        g_icEdges = e; g_icCap = cap;
    }
    g_icEdges[g_icN++] = (IcEdge){x0, y0, x1, y1};
}
static const char* IcNum(const char* s, const char* end, float* v)
{
    while (s < end && (*s == ' ' || *s == ',' || *s == '\n' || *s == '\r' || *s == '\t')) s++;
    if (s >= end) return NULL;
    char* stop = NULL;
    char buf[40];
    size_t n = (size_t)(end - s) < sizeof buf - 1 ? (size_t)(end - s) : sizeof buf - 1;
    memcpy(buf, s, n); buf[n] = 0;
    *v = strtof(buf, &stop);
    return stop == buf ? NULL : s + (stop - buf);
}
/* One path's data into edges, each point passed through the path's matrix (m: a b c d tx ty about the origin o). */
static void IcPath(const char* s, const char* end, const float m[6], const float o[2])
{
    float cx = 0, cy = 0, sx = 0, sy = 0, a[6];
    char cmd = 0;
    #define IC_T(X, Y, OX, OY) do { float px = (X) - o[0], py = (Y) - o[1]; OX = o[0] + m[0] * px + m[2] * py + m[4]; OY = o[1] + m[1] * px + m[3] * py + m[5]; } while (0)
    while (s < end)
    {
        while (s < end && (*s == ' ' || *s == ',' || *s == '\n' || *s == '\r' || *s == '\t')) s++;
        if (s >= end) break;
        if ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z'))
        {
            cmd = *s++;
            if (cmd == 'F') { float skip; const char* t = IcNum(s, end, &skip); if (t) s = t; cmd = 0; continue; }
            if (cmd == 'Z' || cmd == 'z')
            {
                float ax, ay, bx, by;
                IC_T(cx, cy, ax, ay); IC_T(sx, sy, bx, by);
                IcLine(ax, ay, bx, by);
                cx = sx; cy = sy;
                continue;
            }
        }
        int rel = cmd >= 'a', need = 0;
        char c = rel ? (char)(cmd - 32) : cmd;
        need = c == 'M' || c == 'L' ? 2 : c == 'H' || c == 'V' ? 1 : c == 'C' ? 6 : 0;
        if (!need) return;   /* a command this does not know: the path is left as far as it got */
        for (int i = 0; i < need; i++) { s = IcNum(s, end, &a[i]); if (!s) return; }
        float nx = cx, ny = cy, ax, ay, bx, by;
        if (c == 'H') nx = rel ? cx + a[0] : a[0];
        else if (c == 'V') ny = rel ? cy + a[0] : a[0];
        else if (c == 'C')
        {
            float x1 = a[0] + (rel ? cx : 0), y1 = a[1] + (rel ? cy : 0), x2 = a[2] + (rel ? cx : 0), y2 = a[3] + (rel ? cy : 0);
            nx = a[4] + (rel ? cx : 0); ny = a[5] + (rel ? cy : 0);
            float lx = cx, ly = cy;
            for (int k = 1; k <= 10; k++)
            {
                float t = k / 10.0f, u = 1 - t;
                float qx = u * u * u * cx + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * nx, qy = u * u * u * cy + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * ny;
                IC_T(lx, ly, ax, ay); IC_T(qx, qy, bx, by);
                IcLine(ax, ay, bx, by);
                lx = qx; ly = qy;
            }
            cx = nx; cy = ny;
            continue;
        }
        else { nx = a[0] + (rel ? cx : 0); ny = a[1] + (rel ? cy : 0); }
        if (c == 'M') { cx = sx = nx; cy = sy = ny; cmd = rel ? 'l' : 'L'; continue; }
        IC_T(cx, cy, ax, ay); IC_T(nx, ny, bx, by);
        IcLine(ax, ay, bx, by);
        cx = nx; cy = ny;
    }
    #undef IC_T
}
typedef struct IcCross { float x; int w; } IcCross;
static int IcCmp(const void* a, const void* b) { float x = ((const IcCross*)a)->x, y = ((const IcCross*)b)->x; return x < y ? -1 : x > y; }
/* The edges gathered, filled into acc (ICON x ICON premultiplied RGBA floats) in one colour. size: the canvas's. */
static void IcFill(float* acc, float size, const float rgba[4])
{
    static float cov[ICON * ICON];
    static IcCross cross[2048];
    int rows = ICON * 4;
    float unit = size / (float)rows, cell = size / ICON;
    memset(cov, 0, sizeof cov);
    for (int r = 0; r < rows; r++)
    {
        float y = (r + 0.5f) * unit;
        int n = 0, w = 0;
        for (int i = 0; i < g_icN && n < 2048; i++)
        {
            const IcEdge* e = &g_icEdges[i];
            if ((e->y0 <= y) == (e->y1 <= y)) continue;
            cross[n].x = e->x0 + (y - e->y0) / (e->y1 - e->y0) * (e->x1 - e->x0);
            cross[n++].w = e->y1 > e->y0 ? 1 : -1;
        }
        qsort(cross, (size_t)n, sizeof cross[0], IcCmp);
        for (int i = 0; i + 1 < n; i++)
        {
            w += cross[i].w;
            if (!w) continue;
            float xa = cross[i].x < 0 ? 0 : cross[i].x, xb = cross[i + 1].x > size ? size : cross[i + 1].x;
            if (xb <= xa) continue;
            int c0 = (int)(xa / cell), c1 = (int)(xb / cell);
            if (c1 >= ICON) c1 = ICON - 1;
            for (int c = c0; c <= c1; c++)
            {
                float lo = c * cell > xa ? c * cell : xa, hi = (c + 1) * cell < xb ? (c + 1) * cell : xb;
                if (hi > lo) cov[(r / 4) * ICON + c] += (hi - lo) / cell * 0.25f;
            }
        }
    }
    for (int i = 0; i < ICON * ICON; i++)
    {
        float a = (cov[i] > 1 ? 1 : cov[i]) * rgba[3];
        if (a <= 0) continue;
        for (int k = 0; k < 3; k++) acc[i * 4 + k] = rgba[k] * a + acc[i * 4 + k] * (1 - a);
        acc[i * 4 + 3] = a + acc[i * 4 + 3] * (1 - a);
    }
}
static const char* IcFind(const char* s, const char* end, const char* what)
{
    size_t n = strlen(what);
    for (; s + n <= end; s++) if (*s == what[0] && !memcmp(s, what, n)) return s;
    return NULL;
}
/* An attribute's value inside one tag: its start, and *len. */
static const char* IcAttr(const char* tag, const char* tagEnd, const char* name, size_t* len)
{
    char key[40];
    snprintf(key, sizeof key, " %s=\"", name);
    const char* v = IcFind(tag, tagEnd, key);
    if (!v) return NULL;
    v += strlen(key);
    const char* q = memchr(v, '"', (size_t)(tagEnd - v));
    if (!q) return NULL;
    *len = (size_t)(q - v);
    return v;
}
static float IcAttrF(const char* tag, const char* tagEnd, const char* name, float fallback)
{
    size_t n = 0;
    float v = fallback;
    const char* a = IcAttr(tag, tagEnd, name, &n);
    if (a) IcNum(a, a + n, &v);
    return v;
}
static int IcHex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0; }
/* One icon: the template of that key drawn into px (ICON x ICON RGBA8, straight alpha). 0: no such template. */
static int IcDraw(const char* x, const char* end, const char* key, uint8_t* px)
{
    char open[96];
    static float acc[ICON * ICON * 4];
    snprintf(open, sizeof open, "<DataTemplate x:Key=\"%s\">", key);
    const char* t = IcFind(x, end, open);
    if (!t) return 0;
    const char* tEnd = IcFind(t, end, "</DataTemplate>");
    if (!tEnd) return 0;
    float size = 256, cw = 256, ch = 256;
    const char* canvas = IcFind(t, tEnd, "<Canvas ");
    if (canvas) { const char* ce = memchr(canvas, '>', (size_t)(tEnd - canvas)); if (ce) { cw = IcAttrF(canvas, ce, "Width", 256); ch = IcAttrF(canvas, ce, "Height", cw); } }
    if (!(cw >= 8 && cw <= 4096)) cw = 256;
    if (!(ch >= 8 && ch <= 4096)) ch = cw;
    size = cw > ch ? cw : ch;   /* a canvas that is not square (the medal's) sits in the middle of a square one */
    memset(acc, 0, sizeof acc);
    for (const char* p = IcFind(t, tEnd, "<Path "); p; p = IcFind(p + 6, tEnd, "<Path "))
    {
        const char* pe = memchr(p, '>', (size_t)(tEnd - p));
        size_t fl = 0, dl = 0;
        if (!pe) break;
        const char* fill = IcAttr(p, pe, "Fill", &fl);
        const char* data = IcAttr(p, pe, "Data", &dl);
        if (fill && fl == 5 && !memcmp(fill, "black", 5)) { fill = "#FF000000"; fl = 9; }
        if (!fill || !data || fl != 9 || fill[0] != '#') continue;
        /* the tile behind every icon: the whole canvas in one colour. Her screen draws its own. */
        if (IcAttrF(p, pe, "Width", 0) >= size - 1 && IcAttrF(p, pe, "Height", 0) >= size - 1) continue;
        float m[6] = {1, 0, 0, 1, 0, 0}, o[2] = {IcAttrF(p, pe, "Canvas.Left", 0) + (size - cw) / 2, IcAttrF(p, pe, "Canvas.Top", 0) + (size - ch) / 2};
        if (pe[-1] != '/')
        {
            const char* close = IcFind(pe, tEnd, "</Path>");
            const char* mt = close ? IcFind(pe, close, "Matrix=\"") : NULL;
            if (mt) { const char* s = mt + 8; for (int i = 0; i < 6 && s; i++) s = IcNum(s, close, &m[i]); if (!s) { m[0] = m[3] = 1; m[1] = m[2] = m[4] = m[5] = 0; } }
        }
        float rgba[4];
        rgba[3] = (float)(IcHex(fill[1]) * 16 + IcHex(fill[2])) / 255.0f;
        for (int k = 0; k < 3; k++) rgba[k] = (float)(IcHex(fill[3 + k * 2]) * 16 + IcHex(fill[4 + k * 2])) / 255.0f;
        g_icN = 0;
        IcPath(data, data + dl, m, o);
        IcFill(acc, size, rgba);
    }
    int any = 0;
    for (int i = 0; i < ICON * ICON; i++)
    {
        float a = acc[i * 4 + 3];
        for (int k = 0; k < 3; k++) { float v = a > 0.001f ? acc[i * 4 + k] / a : 0; px[i * 4 + k] = (uint8_t)(v >= 1 ? 255 : v <= 0 ? 0 : v * 255 + 0.5f); }
        px[i * 4 + 3] = (uint8_t)(a >= 1 ? 255 : a <= 0 ? 0 : a * 255 + 0.5f);
        any |= px[i * 4 + 3] != 0;
    }
    return any;
}
/* One of the game's XAML dictionaries as text (malloc'd, zero-ended), NULL when it is not what was reviewed; *wait is
 * set while the game has not loaded it yet. Game thread. */
static char* IcDict(uint64_t name, uint32_t* length, int* wait)
{
    HfFn_ResourceManagerGet get = hf_fn_ResourceManagerGet(self);
    HfFn_CanGetResource can = hf_fn_CanGetResource(self);
    uint64_t type = TYPE_XAML;
    uintptr_t mgr = Pointer(Pointer(exe + 0x1A10208) + 0x3F8), res;
    uint32_t len = 0;
    *wait = 0;
    if (!get || !can || !mgr) return NULL;
    if (!can(type, name)) { *wait = 1; return NULL; }
    res = (uintptr_t)get((void*)mgr, &type, &name, NULL);
    if (!res || !ReadAt(res, &len, 4)) return NULL;
    if (len < 500 || len > 8u * 1024 * 1024)
    {
        /* the currency dictionary is held another way: its file as text from the start, the length in front of it
         * no longer a number (its 0xFF byte reads as U+FFFD). Read from "<ResourceDictionary" to its closing tag. */
        char head[96];
        uint32_t from = 0, cap = 256 * 1024, got = 0;
        if (!ReadAt(res, head, sizeof head)) return NULL;
        while (from + 19 <= sizeof head && memcmp(head + from, "<ResourceDictionary", 19)) from++;
        if (from + 19 > sizeof head) { static int said; if (said++ < 2) Log("icons: dictionary %016llx is not text where it was looked for", (unsigned long long)name); return NULL; }
        char* t = (char*)malloc(cap + 1);
        if (!t) return NULL;
        while (got < cap)
        {
            uint32_t step = 1024;
            if (!ReadAt(res + from + got, t + got, step)) break;
            t[got + step] = 0;
            const char* close = strstr(t + (got > 32 ? got - 32 : 0), "</ResourceDictionary>");
            size_t text = strlen(t + got);
            if (close) { got = (uint32_t)(close - t) + 21; break; }
            if (text < step) { got += (uint32_t)text; break; }
            got += step;
        }
        if (got < 500) { free(t); return NULL; }
        t[got] = 0;
        *length = got;
        return t;
    }
    char* x = (char*)malloc(len + 1);
    if (!x) return NULL;
    for (uint32_t at = 0; at < len; at += 4096)
        if (!ReadAt(res + 16 + at, x + at, len - at < 4096 ? len - at : 4096)) { free(x); return NULL; }
    x[len] = 0;
    if (memcmp(x, "<ResourceDictionary", 19)) { free(x); return NULL; }
    *length = len;
    return x;
}
/* The five currencies' own icons (0.11.0; Yui: "use the game's own icons of those resources"): the requisition and
 * medal templates of generated_icons/currency_icons, the three samples of generated_icons/sample_icons. */
#define NAME_CURRENCY 0x7DB31550D264126Full   /* content/ui/shared/resources/generated_icons/currency_icons */
#define NAME_SAMPLES 0x72A67F1B1A186503ull    /* content/ui/shared/resources/generated_icons/sample_icons */
static uint8_t g_curPx[5][ICON * ICON * 4];
static atomic_int g_curReady[5];
static int CurrencyIcons(int last)
{
    static const char* const keys[5] = {"CurrencyRequisitions", "SampleCommon", "SampleRare", "SampleSuper", "CurrencyMedal"};
    int have = 0, wait = 0;
    for (int part = 0; part < 2; part++)
    {
        uint32_t len = 0;
        int need = 0;
        for (int k = 0; k < 5; k++) need |= (k >= 1 && k <= 3) == part && !atomic_load(&g_curReady[k]);
        char* x = need ? IcDict(part ? NAME_SAMPLES : NAME_CURRENCY, &len, &wait) : NULL;
        if (!x) continue;   /* not loaded yet (the game says it can be had before it is): asked again */
        for (int k = 0; k < 5; k++)
            if ((k >= 1 && k <= 3) == part && !atomic_load(&g_curReady[k]))
            {
                static int said;
                if (IcDraw(x, x + len, keys[k], g_curPx[k])) atomic_store(&g_curReady[k], 1);
                else if (said++ < 4) Log("icons: %s was not drawn from its dictionary (%u bytes)", keys[k], len);
            }
        free(x);
    }
    for (int k = 0; k < 5; k++) have += atomic_load(&g_curReady[k]);
    if (have == 5 || last) Log("icons: %d of the 5 currency icons drawn from the game's own dictionaries%s", have, have == 5 ? "" : ": the others show as words");
    return have == 5;
}
#include "icontex.h"
/* Game thread, once the game's UI resources are in: 1 done (with or without icons), 0 ask again. */
static int IconsLoad(void)
{
    uint32_t len = 0;
    int wait = 0;
    char* x = IcDict(NAME_ICONS, &len, &wait);
    if (!x) { if (wait) return 0; Log("icons: the game's icon dictionary is not in reach or not what was reviewed: her screen shows names only"); return 1; }
    const char* end = x + len;
    int made = 0, missing = 0;
    char lacking[600];
    size_t nl = 0;
    lacking[0] = 0;
    int textured = 0;
    unsigned long long t0 = GetTickCount64();
    /* 0.29.0: the picker's own texture first, for every stratagem her screen lists; the vector drawing only where it
     * is not there (a mod's stratagem, another game build) */
    for (int i = 0; i < NSTRAT; i++)
    {
        static const uint8_t kSection[5][3] = {{0xCC, 0x58, 0x48}, {0xCC, 0xBD, 0x66}, {0x45, 0xAC, 0xC8}, {0x66, 0x94, 0x50}, {0xCC, 0xBD, 0x66}};   /* offensive, mission, supply, defensive, special */
        uint32_t type = (uint32_t)kStrats[i].type, hud = 0;
        uintptr_t row = type && type < 1200 ? Pointer(game + ROWS + (uintptr_t)type * 8) : 0;
        uint64_t icon = 0;
        uint8_t* px;
        if (g_stGroup[i] == G_NONE || !row || !ReadAt(row + 0xB0, &icon, 8) || !icon || !ReadAt(row + 0xB8, &hud, 4)) continue;
        if (!(px = (uint8_t*)malloc(ICON * ICON * 4))) break;
        if (!TxIcon(icon, kSection[hud < 5 ? hud : 4], px)) { free(px); continue; }
        g_iconPx[i] = px;
        atomic_store(&g_iconReady[i], 1);
        textured++;
    }
    Log("icons: the game's data %s; %d textures read in %llu ms", tx_index ? "reads" : "does NOT read (bundles.nxa)", textured, GetTickCount64() - t0);
    TxClose();
    for (int i = 0; i < NSTRAT; i++)
    {
        char trig[112], key[64];
        if (atomic_load(&g_iconReady[i])) continue;
        if (!kStrats[i].id[0] || g_stGroup[i] == G_NONE) continue;
        snprintf(trig, sizeof trig, "Value=\"%s\">", kStrats[i].id);
        const char* t = IcFind(x, end, trig);
        const char* k = t ? IcFind(t, t + 400 < end ? t + 400 : end, "{DynamicResource ") : NULL;
        const char* ke = k ? memchr(k, '}', (size_t)(end - k)) : NULL;
        /* three the dictionary has a picture for but no trigger of that name (0.17.0; Yui: "some stratagem is missing
         * its icon"): by its key */
        const char* own = kStrats[i].type == 25 ? "StratagemWeaponAutocannon" : kStrats[i].type == 26 ? "StratagemVehicleFrv" : kStrats[i].type == 62 ? "StratagemOrbitalBarragewalking" : NULL;
        if (!k || !ke || (size_t)(ke - k - 17) >= sizeof key)
        {
            if (!own) { missing++; if (nl < sizeof lacking) nl += (size_t)snprintf(lacking + nl, sizeof lacking - nl, "%s%s", nl ? ", " : "", kStrats[i].name); continue; }
            snprintf(key, sizeof key, "%s", own);
        }
        else { memcpy(key, k + 17, (size_t)(ke - k - 17)); key[ke - k - 17] = 0; }
        uint8_t* px = (uint8_t*)malloc(ICON * ICON * 4);
        if (!px) break;
        if (!IcDraw(x, end, key, px)) { free(px); missing++; if (nl < sizeof lacking) nl += (size_t)snprintf(lacking + nl, sizeof lacking - nl, "%s%s (%s not drawn)", nl ? ", " : "", kStrats[i].name, key); continue; }
        g_iconPx[i] = px;
        atomic_store(&g_iconReady[i], 1);
        made++;
    }
    free(x);
    free(g_icEdges); g_icEdges = NULL; g_icN = g_icCap = 0;
    Log("icons: %d from the textures the game's own picker shows, %d drawn from its icon dictionary, %d without one%s%s", textured, made, missing, missing ? ": " : "", lacking);
    return 1;
}
