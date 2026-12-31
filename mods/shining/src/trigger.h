/* Her own trigger finger. A SEAF medic's AI turns her and her gun to her target, but it pulls the trigger only now and then
 * (8 s without a shot at a Hulk beside her, in the game), and never at a boss a mod built on a small enemy's records (Hina
 * Boss: three fights, not one shot). So with her support weapon in hand, and with either gun against such a boss, the
 * trigger is pulled here once her AI has been quiet for a moment: the game's own press (0x786BE0) while the gun points at the
 * target, nothing solid is between them and no Helldiver is near the line. arsenal.h's ArHold lets it go.
 * Include after stratagems.h. */
#ifndef TRIGGER_H
#define TRIGGER_H
static int g_trigOk = -1;
static const char* g_trigWhy = "";
static float TrigReach(uint32_t gun)     /* the farthest it is worth firing, m: guns.h's longest range, 70 at most */
{
    uint8_t d[24];
    uint64_t r = Descriptor(gun, d) ? Quad(d) : 0;
    for (int i = 0; i < GUNS; i++) if (r && kGuns[i].resource == r) return kGuns[i].max < 70 ? kGuns[i].max : 70;
    return 40;
}
/* 1 clear; 0 not. *deg: how far the gun points off the target */
static int TrigClear(uint32_t gun, uint32_t target, float* deg, float* reach)
{
    float to[3], from[3] = {g_shePos[0], g_shePos[1], g_shePos[2] + 1.4f}, a, b, v[3], len = 0;
    *deg = 180; *reach = 0;
    g_trigWhy = "no place";
    if (!UnitPos(target, to)) return 0;
    float (*degrees)(void*, uint32_t, const float*) = (float (*)(void*, uint32_t, const float*))(game + 0x7582D0);
    to[2] += 1.0f; a = degrees(NULL, gun, to);
    to[2] += 1.2f; b = degrees(NULL, gun, to);
    *deg = a < b ? a : b;
    to[2] -= 0.7f;
    for (int k = 0; k < 3; k++) { v[k] = to[k] - from[k]; len += v[k] * v[k]; }
    *reach = len = sqrtf(len);
    g_trigWhy = "too near";
    if (len < 1.5f) return 0;
    g_trigWhy = "a Helldiver in the way";
    for (int k = 0; k < 3; k++) v[k] /= len;
    for (int i = 0; i < 8; i++)          /* a Helldiver within 1.2 m of the line, up to 5 m behind the target */
    {
        if (g_divers[i].hp <= 0) continue;
        float w[3] = {g_divers[i].pos[0] - from[0], g_divers[i].pos[1] - from[1], g_divers[i].pos[2] + 1 - from[2]}, along = w[0] * v[0] + w[1] * v[1] + w[2] * v[2], off = 0;
        if (along < 0 || along > len + 5) continue;
        for (int k = 0; k < 3; k++) { float s = w[k] - along * v[k]; off += s * s; }
        if (off < 1.2f * 1.2f) return 0;
    }
    to[2] -= 1.2f;                       /* SheSees looks 1.2 m above the place */
    int sees = SheSees(to);
    g_trigWhy = sees ? "yes" : "a wall";
    return sees;
}
static void TrigSide(void)      /* the test word "side <n>" */
{
    uintptr_t m, masks;
    uint32_t n = 0, v;
    if (!g_testSide || !(m = Pointer(game + 0x3326CB8)) || !(masks = Pointer(m + 0x12078)) || !ReadAt(m + 0x12040, &n, 4) || n > 65536) return;
    for (uint32_t i = 0; i < n; i++) if (ReadAt(masks + 4ull * i, &v, 4) && v == 16) { v = (uint32_t)g_testSide; hf->write(masks + 4ull * i, &v, 4); }
}
static void TrigFrame(uint32_t she, double now)
{
    static double lookAt, aiAt, sayAt, since;
    static uint32_t pulls, lastGun, whyN[4];
    static int mine;                     /* the press now down is this one's */
    if (g_trigOk < 0)
    {
        g_trigOk = hf->code_matches(game + 0x786BE0, "48 89 4C 24 08 53 55 56 57 41 54 48 83 EC 30 48 8B 3D ?? ?? ?? ?? 45 33 C9 3B 15") && hf->code_matches(game + 0x7582D0, "4C 8B DC 48 81 EC 88 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 30 3B 15");
        if (!g_trigOk) Log("her finger: the game's trigger is not the reviewed code: only her AI pulls it");
    }
    TrigSide();
    if (!g_trigOk || !s_arRelease || !g_arMine || !she || !ArAlive(she)) { mine = 0; return; }
    if (!g_arHoldGun) mine = 0;
    if (!mine && ArPressed(she)) aiAt = now;         /* her AI's own */
    if (now < lookAt) return;
    lookAt = now + 0.1;
    uint32_t item[4], sel, gun = ArWielded(she), target = ArTargetOf(she);
    uintptr_t inv = ArInv(she);
    if (!gun || !inv || !ReadAt(inv, item, 16) || !ReadAt(inv + 0x1C, &sel, 4) || !target || !ArAlive(target)) return;
    if (!((sel == 3 && gun == item[2]) || (sel == 1 && gun == item[0] && ArClass(target) == 0 && ArHealth(target) >= 800))) return;
    if (gun != lastGun) { lastGun = gun; since = now; }
    if (now - since < 0.6 || ArEquipState(gun) != 0) return;
    float deg, reach, hot;
    int clear = TrigClear(gun, target, &deg, &reach), near_ = reach < TrigReach(gun);
    if (g_arWield == 3)     /* test: her aim, five times a second */
    {
        static double tellAt;
        if (now >= tellAt) { tellAt = now + 0.2; Log("aim: %.1f degrees off %u at %.0f m, clear %d (%s), press %d, holding %d%s", (double)deg, target, (double)reach, clear, g_trigWhy, ArPressed(she), g_arHoldGun != 0, mine ? " hers" : ""); }
    }
    if (g_arHoldGun == gun)
    {
        if (!clear || deg > 12) g_arHoldStop = 1;
        else if (mine) g_arHoldAsk = now;
        return;
    }
    if (g_arHoldGun || now < g_arHoldRest || now - aiAt < 0.6) return;
    int builds = ArBuildUp(gun, &hot);
    float most = 3 + 57.3f * 0.6f / (reach > 3 ? reach : 3);
    int why = !clear ? 1 : !near_ ? 2 : deg > most ? 3 : 0;
    whyN[why]++;
    if (now >= sayAt) { sayAt = now + 10; Log("her finger: %u pulls of its own; looks: %u good, %u not clear, %u too far, %u not on it (now %.1f degrees off, %.0f m)", pulls, whyN[0], whyN[1], whyN[2], whyN[3], (double)deg, (double)reach); }
    if (why || hot > 0.5f || !((uint8_t (*)(uintptr_t, uint32_t))(game + 0x744AD0))((uintptr_t)hf_global_WeaponManager(self), gun)) return;
    ((void (*)(uintptr_t, uint32_t, uint32_t))(game + 0x786BE0))(Pointer(game + 0x3326420), she, 0);
    pulls++;
    mine = 1;
    g_arHoldGun = gun;
    g_arHoldAt = g_arHoldAsk = now;
    g_arHoldStop = 0;
    g_arHoldUp = builds ? 0 : now;
    g_arBurst = builds ? 2 : 0.3;
}
#endif
