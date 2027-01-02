/* The bar at the top: her health, then the shield as the part that grows back, with the phases' marks, in a frame. Its pictures are the mod's `bar` folder, made by tools/hina_bar.py; without them, or with bar_style 0, plain boxes. */
#define BAR_W 640.0f
#define BAR_H 22.0f
#define BAR_PX 2.0f      /* the fillings' pixels for a unit of the screen */
typedef struct { uint8_t* file; uint32_t w, h; float box[4]; HfImage* image; } BarPic;   /* box: the opening in the frame, 0 to 1 */
static BarPic g_barPic[3];   /* frame, health, shield: read by the game's thread, made into pictures by the one that draws */
static atomic_int g_barRead;
static int g_barScreen, g_barOpen;
static State g_barWon;   /* a win stays up a little longer than she does */
static int BarRead(const char* name, BarPic* b)
{
    char path[MAX_PATH];
    long n = 0;
    snprintf(path, sizeof path, "%s\\bar\\%s.rgba", hf->mod_folder(self), name);
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    if (!fseek(f, 0, SEEK_END)) n = ftell(f);
    rewind(f);
    b->file = n > 24 && n < 16 << 20 ? malloc((size_t)n) : NULL;
    int ok = b->file && fread(b->file, 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    if (ok) { memcpy(&b->w, b->file, 4); memcpy(&b->h, b->file + 4, 4); memcpy(b->box, b->file + 8, 16); }
    return ok && b->w && b->h && b->w <= 4096 && b->h <= 1024 && (uint64_t)b->w * b->h * 4 + 24 == (uint64_t)n && b->box[2] - b->box[0] > 0.1f && b->box[3] - b->box[1] > 0.05f;
}
static void BarLoad(void)
{
    if (atomic_load(&g_barRead)) return;
    int ok = c_barStyle && BarRead("frame", &g_barPic[0]) && BarRead("health", &g_barPic[1]) && BarRead("shield", &g_barPic[2]);
    if (c_barStyle && !ok) Log("her bar: no pictures in the mod's bar folder: the plain one");
    atomic_store(&g_barRead, ok ? 1 : -1);
}
static int BarPics(const HfDraw* d)
{
    int r = atomic_load(&g_barRead);
    if (r != 1) return r == 2;
    for (int i = 0; i < 3; i++)
    {
        g_barPic[i].image = d->image_create((int)g_barPic[i].w, (int)g_barPic[i].h, g_barPic[i].file + 24);
        free(g_barPic[i].file);
        g_barPic[i].file = NULL;
    }
    r = g_barPic[0].image && g_barPic[1].image && g_barPic[2].image ? 2 : -1;
    atomic_store(&g_barRead, r);
    return r == 2;
}
/* from one share of the bar to another: a colour, or a filling, which repeats along it, `drift` units further on */
static void BarPart(const HfDraw* d, float x, float y, float from, float to, const BarPic* pic, float drift, uint32_t colour)
{
    if (to <= from) return;
    if (!pic) { d->rect(x + BAR_W * from, y, x + BAR_W * to, y + BAR_H, colour, 0, 0); return; }
    const float wide = (float)pic->w / BAR_PX, a = BAR_W * from, b = BAR_W * to;
    for (float at = floorf((a - drift) / wide) * wide + drift; at < b; at += wide)
    {
        float l = fmaxf(a, at), r = fminf(b, at + wide);
        if (r <= l) continue;
        HfRect box = {x + l, y, x + r, y + BAR_H}, part = {(l - at) / wide, 0, (r - at) / wide, 1};
        d->image(pic->image, &box, &part, HF_RGBA(255, 255, 255, 255));
    }
}
static int BarDraw(void* user, const HfDraw* d, const HfInput* input, float dt)
{
    const State s = g_state.phase ? g_state : g_barWon;
    if (input->closing || !s.phase) return !input->closing;
    const int pics = BarPics(d);
    float x = d->width / 2 - BAR_W / 2, y = 128, all = s.hpMax + s.shieldMax, hp = fmaxf(0, s.hp / all), sum = fminf(1, fmaxf(hp, (s.hp + s.shield) / all));
    static float slow = 1, flow;
    char text[32];
    if (pics) flow = fmodf(flow + dt * 24, (float)g_barPic[1].w / BAR_PX);   /* her health streams along */
    if (sum > slow) slow = sum; else slow += (sum - slow) * fminf(1, dt * 2);
    d->rect(x, y, x + BAR_W, y + BAR_H, HF_RGBA(10, 10, 16, pics ? 235 : 190), 0, 0);
    BarPart(d, x, y, sum, slow, NULL, 0, HF_RGBA(240, 235, 250, 150));
    BarPart(d, x, y, hp, sum, pics ? &g_barPic[2] : NULL, 0, HF_RGBA(120, 200, 255, 235));
    BarPart(d, x, y, 0, hp, pics ? &g_barPic[1] : NULL, flow, HF_RGBA(150, 70, 215, 245));
    const float marks[3] = {s.at2, s.at3, s.win};
    for (int i = 0; i < 3; i++) d->rect(x + BAR_W * marks[i] / 100 - 1, y, x + BAR_W * marks[i] / 100 + 1, y + BAR_H, HF_RGBA(255, 255, 255, 190), 0, 0);
    if (pics)
    {
        const float* o = g_barPic[0].box;
        float w = BAR_W / (o[2] - o[0]), h = BAR_H / (o[3] - o[1]);
        HfRect box = {x - o[0] * w, y - o[1] * h, x + (1 - o[0]) * w, y + (1 - o[1]) * h};
        d->image(g_barPic[0].image, &box, NULL, HF_RGBA(255, 255, 255, 255));
    }
    float in = pics ? 40.0f : 0, up = pics ? 27.0f : 16.0f;   /* clear of the frame's ends */
    d->text(x + in, y - up, "SORASAKI HINA", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, HF_RGBA(235, 225, 245, 255));
    snprintf(text, sizeof text, s.won ? "DEFEATED" : "PHASE %d", s.phase);
    d->text(x + BAR_W - in, y - up, text, 16, HF_FACE_TITLE, HF_ALIGN_RIGHT, HF_RGBA(200, 170, 240, 255));
    static const char *const names[LIMBS] = {"L ARM", "R ARM", "L LEG", "R LEG"};   /* dim while whole, lit once broken */
    for (int i = 0; i < LIMBS; i++) d->text(x + in + 74 * (float)i, y + (pics ? 47 : 35), names[i], 13, HF_FACE_TITLE, HF_ALIGN_LEFT, s.broken >> i & 1 ? HF_RGBA(255, 150, 70, 255) : HF_RGBA(200, 195, 215, 110));
    return 1;
}
static void BarInit(const HfApi* api, HfMod* mod)
{
    HfScreen s = {sizeof s, "Hina's boss bar", 0, 0, NULL, BarDraw, NULL, NULL};
    g_barScreen = api->add_screen(mod, &s);
}
static void BarFrame(void)
{
    static double won;
    if (g_state.won) { if (!g_barWon.won) won = g_now; g_barWon = g_state; }
    else if (g_state.phase || !g_inMission || g_now - won > 5) memset(&g_barWon, 0, sizeof g_barWon);
    int want = g_barScreen && g_inMission && (g_barWon.won ? g_now - won < 5 : g_state.phase && g_state.step != F_WAIT);
    if (want == g_barOpen) return;
    g_barOpen = want;
    if (want) BarLoad();
    hf->screen_show(self, g_barScreen, want);
}
