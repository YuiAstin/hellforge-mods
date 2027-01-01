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
/* Eyes for a mod's boss. The game's perception (0x887760) passes over anything whose side is exactly 16, and that is a side a
 * mod may give a boss so that everyone fights it (Hina Boss): she only noticed it when it hurt her, never saw it, and never
 * turned to it. Whoever is on side 16, alive, within 60 m and in a clear line from her head is written into her perceiver's
 * own list the way the game writes what its eyes see (0x886A70: +0x10 the time, +0x30 seen now, +0x4C the eye's bit); what she
 * does about it is her AI's. The time is the game's own clock ([game+0x3326348] +0x18, us). */
static void TrigEyes(uint32_t she, double now)
{
    static struct { uint32_t e; float at[3]; } seen[4];
    static int n;
    static double scanAt;
    static uint32_t said;
    uintptr_t m, masks, descs, recs, beh, pr, clock;
    uint32_t i, count = 0, eyes = 0, bits = 0, key = 0;
    uint64_t t = 0;
    if (now >= scanAt)
    {
        scanAt = now + 0.25;
        n = 0;
        if ((m = Pointer(game + 0x3326CB8)) && (masks = Pointer(m + 0x12078)) && (descs = Pointer(m + 0x12068)) && ReadAt(m + 0x12040, &count, 4) && count <= 8192)
        {
            static uint32_t mask[8192];
            if (count && ReadAt(masks, mask, 4u * count))
                for (i = 0; i < count && n < 4; i++)
                {
                    uintptr_t d;
                    uint32_t e = 0;
                    float p[3];
                    if (mask[i] != 16 || !(d = Pointer(descs + 8ull * i)) || !ReadAt(d + 8, &e, 4) || !e || e == she || !ArAlive(e) || !UnitPos(e, p)) continue;
                    if (Dist2(p, g_shePos) > 3600 || !SheSees(p)) continue;
                    seen[n].e = e;
                    memcpy(seen[n].at, p, 12);
                    seen[n++].at[2] += 1.1f;
                }
        }
    }
    if (!n || !(beh = Pointer(game + 0x3326740)) || !Lookup(beh + 0x40, she, 1048576, &i) || !(recs = Pointer(beh + 0x60)) || !ReadAt(recs + 0x1F8ull * i + 0x68, &key, 4)) return;
    if (!(m = Pointer(game + 0x3326548)) || !(recs = Pointer(m + 0x50)) || (!Lookup(m + 0x30, key, 1048576, &i) && !Lookup(m + 0x30, she, 1048576, &i)) || i >= 16384) return;
    pr = recs + 0x13F8ull * i;
    if (!ReadAt(pr, &eyes, 4) || !eyes || eyes > 32 || !(clock = Pointer(game + 0x3326348)) || !ReadAt(clock + 0x18, &t, 8) || !t) return;
    for (uint32_t k = 0; k < eyes; k++) { uint32_t b; if (ReadAt(pr + 8 + 8ull * k, &b, 4)) bits |= 1u << (b & 31); }
    for (int s = 0; s < n; s++)
    {
        uint8_t ent[0x50];
        uint32_t c = 0, k;
        if (!ArAlive(seen[s].e) || !ReadAt(pr + 0x310, &c, 4) || c > 16) continue;
        for (k = 0; k < c; k++) if (ReadAt(pr + 0x318 + 0x50ull * k, ent, sizeof ent) && Word(ent) == seen[s].e) break;
        if (k == c)
        {
            if (c == 16) continue;
            memset(ent, 0, sizeof ent);
            memcpy(ent, &seen[s].e, 4);
            float score = -1;
            memcpy(ent + 0x44, &score, 4);
        }
        if (!ent[0x30]) memcpy(ent + 0x18, &t, 8);
        uint32_t sense = Word(ent + 0x4C) | bits;
        float at[3], full = 1;
        if (UnitPos(seen[s].e, at)) at[2] += 1.1f; else memcpy(at, seen[s].at, 12);
        memcpy(ent + 4, at, 12);
        memcpy(ent + 0x10, &t, 8);
        ent[0x30] = 1;
        memcpy(ent + 0x40, &full, 4);
        memcpy(ent + 0x4C, &sense, 4);
        hf->write(pr + 0x318 + 0x50ull * k, ent, sizeof ent);
        if (k == c) { c++; hf->write(pr + 0x310, &c, 4); }
        if (said != seen[s].e) { said = seen[s].e; Log("her eyes: entity %u on side 16 is seen (the game passes over that side): %d m, entry %u of %u, eyes %u, bits %x", said, (int)sqrtf(Dist2(at, g_shePos)), k, c, eyes, bits); }
    }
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
    if (!g_trigOk || !s_arRelease || !g_arMine || !she || !ArAlive(she)) { mine = 0; return; }
    TrigEyes(she, now);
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
        if (now >= tellAt) { tellAt = now + 0.2; Log("aim: %.1f degrees off %u at %.0f m, clear %d (%s), press %d, holding %d%s", (double)deg, target, (double)reach, clear, g_trigWhy, ArPressed(she), g_arHoldGun != 0, mine ? " hers" : "");
            uintptr_t bm = Pointer(game + 0x3326740), br;
            uint32_t bi, w[20];
            static uint32_t dumped; static int dumps;
            if (dumped != target) { dumped = target; dumps = 0; }
            if (dumps < 4 && bm && Lookup(bm + 0x40, she, 1048576, &bi) && (br = Pointer(bm + 0x60)) && ReadAt(br + 0x1F8ull * bi + 0x18, w, sizeof w)) { dumps++; Log("entry %u: %08x %08x %08x %08x | %08x %08x %08x %08x | %08x %08x %08x %08x | %08x %08x %08x %08x | %08x %08x %08x %08x", w[0], w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]); }
        }
    }
    if (g_arHoldGun == gun)
    {
        float c1, c2, c3;
        if (ArCharges(gun, &c1, &c2, &c3) == 1) { g_arHoldStop = !clear || deg > 25 ? 2 : deg > 3 + 57.3f * 0.6f / (reach > 3 ? reach : 3); g_arHoldAsk = now; return; }
        if (!clear || deg > 12) g_arHoldStop = 1;
        else if (mine) g_arHoldAsk = now;
        return;
    }
    if (g_arHoldGun || now < g_arHoldRest || now - aiAt < 0.6) return;
    float ca, cb, cc;
    int charges = ArCharges(gun, &ca, &cb, &cc), builds = charges ? charges : ArBuildUp(gun, &hot);
    if (charges) hot = 0;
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
