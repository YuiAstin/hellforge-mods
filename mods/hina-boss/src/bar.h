/* The bar at the top: her health, then the shield as the part that grows back, with the phases' marks. */
static int g_barScreen, g_barOpen;
static int BarDraw(void* user, const HfDraw* d, const HfInput* input, float dt)
{
    const State s = g_state;
    if (input->closing || !s.phase) return !input->closing;
    float w = 640, x = d->width / 2 - w / 2, y = 118, all = s.hpMax + s.shieldMax, hp = fmaxf(0, s.hp / all), sum = fmaxf(hp, (s.hp + s.shield) / all);
    static float slow = 1;
    char text[32];
    if (sum > slow) slow = sum; else slow += (sum - slow) * fminf(1, dt * 2);
    d->text(x, y - 16, "SORASAKI HINA", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, HF_RGBA(235, 225, 245, 255));
    snprintf(text, sizeof text, s.won ? "DEFEATED" : "PHASE %d", s.phase);
    d->text(x + w, y - 16, text, 16, HF_FACE_TITLE, HF_ALIGN_RIGHT, HF_RGBA(200, 170, 240, 255));
    d->rect(x, y + 3, x + w, y + 17, HF_RGBA(10, 10, 16, 190), 0, 0);
    d->rect(x, y + 3, x + w * slow, y + 17, HF_RGBA(240, 235, 250, 150), 0, 0);
    if (sum > hp) d->rect(x + w * hp, y + 3, x + w * sum, y + 17, HF_RGBA(120, 200, 255, 235), 0, 0);
    d->rect(x, y + 3, x + w * hp, y + 17, HF_RGBA(150, 70, 215, 245), 0, 0);
    const float marks[3] = {s.at2, s.at3, s.win};
    for (int i = 0; i < 3; i++) d->rect(x + w * marks[i] / 100 - 1, y + 1, x + w * marks[i] / 100 + 1, y + 19, HF_RGBA(255, 255, 255, 200), 0, 0);
    static const char *const names[LIMBS] = {"L ARM", "R ARM", "L LEG", "R LEG"};   /* dim while whole, lit once broken */
    for (int i = 0; i < LIMBS; i++) d->text(x + 74 * (float)i, y + 34, names[i], 13, HF_FACE_TITLE, HF_ALIGN_LEFT, s.broken >> i & 1 ? HF_RGBA(255, 150, 70, 255) : HF_RGBA(200, 195, 215, 110));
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
    if (!g_state.won) won = g_now;   /* (she stays in the dungeon after a win: the bar does not) */
    int want = g_barScreen && g_state.phase && g_inMission && g_state.step != F_WAIT && g_now - won < 6;
    if (want == g_barOpen) return;
    g_barOpen = want;
    hf->screen_show(self, g_barScreen, want);
}
