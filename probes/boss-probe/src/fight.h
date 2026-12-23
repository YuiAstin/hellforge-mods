/* Yui's boss fight (3.0.0; docs/hina-boss-design.md): her health, shield and phases, and what she does in them.
 * Phase 1 is whole. Phase 2 still plays phase 1's burst; phase 3 opens with Ishbosheth and repeats it between bursts. */
static int c_fight = 1, c_passes = 3, c_enemies = 16, c_shots = 5, c_ap = 5, c_damage = 90, c_durable = 53;
static float c_hp = 40000, c_shield = 40000, c_rate = 300, c_wait = 300, c_share = 1, c_at2 = 90, c_at3 = 50, c_win = 25, c_rpm = 1200, c_speed = 200,
             c_drop = 14, c_arc = 30, c_sweepS = 1.2f, c_spread = 2, c_idle = 10, c_far = 8, c_dash = 26, c_rest, c_ishS = 10, c_ishCd = 30, c_ishCone = 30, c_ishRate = 10, c_ishHealth = 20, c_ishDamage = 572, c_ishFollow = 3;
static const struct { const char* name; float* f; int* i; float lo, hi; } kConfig[] = {
    {"fight", NULL, &c_fight, 0, 1}, {"boss_hp", &c_hp, NULL, 100, 1e7f}, {"boss_shield", &c_shield, NULL, 0, 1e7f}, {"shield_rate", &c_rate, NULL, 0, 1e6f},
    {"shield_wait", &c_wait, NULL, 0, 3600}, {"enemy_share", &c_share, NULL, 0, 1}, {"phase2_at", &c_at2, NULL, 0, 100}, {"phase3_at", &c_at3, NULL, 0, 100},
    {"win_at", &c_win, NULL, 0, 99}, {"gun_damage", NULL, &c_damage, 0, 5000}, {"gun_durable", NULL, &c_durable, 0, 5000}, {"gun_ap", NULL, &c_ap, 0, 10},
    {"gun_rpm", &c_rpm, NULL, 60, 6000}, {"gun_speed", &c_speed, NULL, 10, 2000}, {"drop_from", &c_drop, NULL, 0, 60}, {"sweep_passes", NULL, &c_passes, 1, 10},
    {"sweep_arc", &c_arc, NULL, 1, 180}, {"sweep_seconds", &c_sweepS, NULL, 0.2f, 10}, {"sweep_enemies", NULL, &c_enemies, 0, 16}, {"burst_shots", NULL, &c_shots, 1, 200},
    {"burst_spread", &c_spread, NULL, 0, 45}, {"burst_idle", &c_idle, NULL, 0, 120}, {"dodge_far", &c_far, NULL, 1, 30}, {"dodge_speed", &c_dash, NULL, 5, 60},
    {"dodge_rest", &c_rest, NULL, 0, 60}, {"ish_seconds", &c_ishS, NULL, 1, 30}, {"ish_cooldown", &c_ishCd, NULL, 0, 600}, {"ish_cone", &c_ishCone, NULL, 1, 90},
    {"ish_rate", &c_ishRate, NULL, 1, 20}, {"ish_health", &c_ishHealth, NULL, 0, 100}, {"ish_damage", &c_ishDamage, NULL, 0, 10000}, {"ish_follow", &c_ishFollow, NULL, 0, 30},
};
static void FightConfig(void)
{
    char path[MAX_PATH * 2], line[256], key[64];
    snprintf(path, sizeof path, "%s\\boss-probe.ini", hf->mod_folder(self));
    FILE* f = fopen(path, "r");
    if (!f) { Log("fight: no boss-probe.ini: the built-in numbers"); return; }
    int n = 0;
    while (fgets(line, sizeof line, f))
    {
        char* c = strchr(line, ';');
        if (c) *c = 0;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        if (sscanf(line, " %63s", key) != 1) continue;
        float v = strtof(eq + 1, &c);
        if (c == eq + 1 || !isfinite(v)) continue;
        for (size_t i = 0; i < sizeof kConfig / sizeof kConfig[0]; i++)
        {
            if (strcmp(kConfig[i].name, key)) continue;
            v = v < kConfig[i].lo ? kConfig[i].lo : v > kConfig[i].hi ? kConfig[i].hi : v;
            if (kConfig[i].f) *kConfig[i].f = v; else *kConfig[i].i = (int)v;
            n++;
        }
    }
    fclose(f);
    Log("fight: %d settings read from boss-probe.ini", n);
}

/* ---- her machine gun: a tracer with the playable Hina's numbers ---- */
static uint32_t g_gunRound, g_gunHurt;
static int g_gunIn, g_gunRow;
static void GunInit(const HfApi* api, HfMod* mod)
{
    HfDamage hurt = {sizeof hurt};
    hurt.base = HF_DAMAGE_EXO45_PATRIOT_EXOSUIT_RIGHT_GUN_AND_1_OTHER;   /* the MG-43's, as her kit's */
    hurt.name = "yui/hina-boss/gun_damage";
    g_gunHurt = api->add_damage(mod, &hurt);
    HfProjectile p = {sizeof p};
    p.base = 226u;   /* the APW-1's: a trail that can be seen coming, as her kit's Ishbosheth */
    p.name = "yui/hina-boss/gun_round";
    p.damage = g_gunHurt;
    g_gunRound = api->add_projectile(mod, &p);
}
static void GunRows(void)
{
    HfDamageInfo* d = g_gunHurt ? (HfDamageInfo*)hf->damage_row(g_gunHurt) : NULL;
    HfProjectileSettings* r = g_gunRound ? (HfProjectileSettings*)hf->projectile_row(g_gunRound) : NULL;
    if (d)
    {
        d->standard_damage = c_damage;
        d->durable_damage = c_durable;
        for (int a = 0; a < 4; a++) d->armor_penetration[a] = (uint32_t)(a < 3 ? c_ap : c_ap > 2 ? c_ap - 2 : c_ap);
    }
    if (r) { r->velocity = c_speed; r->drag = r->gravity = 0; }
    g_gunRow = d && r;
    Log("fight: her gun's round %s", g_gunRow ? "ready" : "NOT found: she fires her old bolts");
}
static void GunFrame(void)
{
    if (g_gunIn || !g_gunRow || !g_boss.entity) return;
    if (KbLoadFor(HF_ENTITY_APW1_ANTIMATERIEL_RIFLE) == HF_PACKAGE_RESIDENT) { g_gunIn = 1; Log("fight: her gun's tracers are loaded"); }
}

/* ---- health, shield, phases ---- */
enum { F_DROP, F_SWEEP, F_BURST, F_IDLE, F_ISH, F_WON };
static struct
{
    int on, phase, step;
    float hp, shield, lost;
    double since, hurtAt, dodgeUntil, dodgeReady, wonAt, ishReady, ishHurtsUntil;
    uint32_t todo[17];
    int ntodo, next, moved, firing, refilling, seenPulls;
    unsigned dodges, dodgedHits, bursts, sweeps, ishes, ishHits;
    float dash[2], aimYaw;
} g_fight;
static volatile LONG g_pulls;   /* the local player's trigger pulls */
static void FightStep(int step) { g_fight.step = step; g_fight.since = g_now; g_fight.firing = 0; }
static void FightStart(void)
{
    memset(&g_fight, 0, sizeof g_fight);
    if (!c_fight) return;
    g_fight.on = g_fight.phase = 1;
    g_fight.hp = c_hp;
    g_fight.shield = c_shield;
    g_fight.hurtAt = g_now;
    g_fight.seenPulls = g_pulls;
    FightStep(F_DROP);
    Log("fight: phase 1, %.0f health, %.0f shield", (double)c_hp, (double)c_shield);
}
/* A hit on her: the shield first, then her health. What the game takes is only a trace, so the fight ends by this count
 * and the hit marker still shows (none for a hit of 0: she dodged it). */
static float FightHurt(float amount, int players)
{
    if (g_fight.step == F_WON) return 0;
    if (g_now < g_fight.dodgeUntil) { g_fight.dodgedHits++; return 0; }
    if (amount <= 0) return 0;
    if (!players) amount *= c_share;
    g_fight.hurtAt = g_now;
    float s = amount < g_fight.shield ? amount : g_fight.shield;
    g_fight.shield -= s;
    g_fight.hp -= amount - s;
    g_fight.lost += amount;
    return 0.01f;
}
static void FightHealth(void)
{
    if (!g_fight.on || !g_boss.entity || g_fight.step == F_WON) return;
    static double last;
    float dt = (float)(g_now - last);
    last = g_now;
    int refill = g_now - g_fight.hurtAt >= c_wait && g_fight.shield < c_shield;
    if (refill && dt > 0 && dt < 1) g_fight.shield = fminf(c_shield, g_fight.shield + c_rate * dt);
    if (refill != g_fight.refilling) { g_fight.refilling = refill; Log("fight: her shield %s at %.0f", refill ? "refills" : "stops refilling", (double)g_fight.shield); }
    float pct = g_fight.hp / c_hp * 100;
    int phase = pct <= c_at3 ? 3 : pct <= c_at2 ? 2 : 1;
    if (phase > g_fight.phase) { g_fight.phase = phase; Log("fight: PHASE %d at %.0f%% health", phase, (double)pct); }
    if (pct <= c_win)
    {
        g_barrageLeft = 0;
        FightStep(F_WON);
        g_fight.wonAt = g_now;
        Log("fight: WON: %.0f damage taken, %u sweeps, %u bursts, %u Ishbosheths (%u hits), %u dodges (%u hits dodged)", (double)g_fight.lost, g_fight.sweeps, g_fight.bursts, g_fight.ishes, g_fight.ishHits, g_fight.dodges, g_fight.dodgedHits);
    }
}
/* a Helldiver's full health, with what the kits do to it (125 when it cannot be read) */
static float FullHealth(void)
{
    HfField f = HF_FIELD(Health, health);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    return hf->get_live(self, AVATAR, &f, &v) && v.now.number >= 1 && v.now.number < 1e6 ? (float)v.now.number : 125;
}
/* A hit of Ishbosheth's: a share of a Helldiver's full health, rounded up; anything else takes its flat damage */
static float FightDealt(uint32_t target, float amount)
{
    if (!g_fight.on || g_now > g_fight.ishHurtsUntil || amount <= 0) return amount;
    g_fight.ishHits++;
    return AvatarEntity(target) ? ceilf(FullHealth() * c_ishHealth / 100) : c_ishDamage;
}
/* who the opening sweeps go to: the nearest enemies she sees, then you */
static void FightTargets(const float p[3], uint32_t unit)
{
    struct { uint32_t e; float d; } seen[FOES];
    int n = 0;
    float eye[3] = {p[0], p[1], p[2] + 1.2f}, t[3];
    uint32_t me = atomic_load(&g_avatar);
    for (int i = 0; i < FOES; i++)
    {
        uint8_t d[24];
        uint32_t e = g_foe[i];
        if (!e || e == g_boss.entity || !Descriptor(e, d) || Quad(d) != g_foeRes[i] || !Alive(e) || !PosOf(e, t)) continue;
        float d2 = Dist2(p, t);
        t[2] += 1.2f;
        if (d2 > 3600 || !Clear(eye, t, unit, e)) continue;
        int at = n++;
        while (at > 0 && seen[at - 1].d > d2) { seen[at] = seen[at - 1]; at--; }
        seen[at].e = e; seen[at].d = d2;
    }
    g_fight.ntodo = g_fight.next = 0;
    for (int i = 0; i < n && i < c_enemies; i++) g_fight.todo[g_fight.ntodo++] = seen[i].e;
    if (me && Alive(me)) g_fight.todo[g_fight.ntodo++] = me;
    Log("fight: the opening: %d enemies seen, sweeps for %d targets", n, g_fight.ntodo);
}
/* the target now: the sweep's own, a Helldiver for Ishbosheth, else 0 (the brain's nearest) */
static uint32_t FightTarget(void)
{
    if (g_fight.on && g_fight.step == F_ISH) return atomic_load(&g_avatar);
    return g_fight.on && g_fight.step == F_SWEEP && g_fight.next < g_fight.ntodo ? g_fight.todo[g_fight.next] : 0;
}
/* A trigger pulled while she idles: she dashes the way that is free (sideways first) and nothing hurts her until she
 * stops. Returns 1 with the dash in g_fight.dash. */
static int FightDodge(const float p[3], const float* t, uint32_t unit)
{
    int pulls = (int)g_pulls, pulled = pulls != g_fight.seenPulls;
    g_fight.seenPulls = pulls;
    if (!pulled || g_now < g_fight.dodgeReady || !t) return 0;
    float ahead = atan2f(t[1] - p[1], t[0] - p[0]), side = rand() & 1 ? 1.0f : -1.0f, chest[3] = {p[0], p[1], p[2] + 0.8f};
    static const float kWays[] = {90, -90, 60, -60, 120, -120, 150, -150};
    for (int i = 0; i < 8; i++)
    {
        float a = ahead + side * kWays[i] * 0.01745329f, to[3] = {p[0] + cosf(a) * (c_far + 1), p[1] + sinf(a) * (c_far + 1), chest[2]};
        if (!Clear(chest, to, unit, 0)) continue;
        g_fight.dash[0] = cosf(a) * c_dash;
        g_fight.dash[1] = sinf(a) * c_dash;
        g_fight.dodgeUntil = g_now + c_far / c_dash;
        g_fight.dodgeReady = g_fight.dodgeUntil + c_rest;
        g_fight.dodges++;
        return 1;
    }
    return 0;
}

/* ---- the bar at the top: her shield over her health, with the phases' marks ---- */
static int g_barScreen, g_barOpen;
static int BarDraw(void* user, const HfDraw* d, const HfInput* input, float dt)
{
    if (input->closing) return 0;
    float w = 640, x = d->width / 2 - w / 2, y = 118, hp = g_fight.hp / c_hp, sh = c_shield > 0 ? g_fight.shield / c_shield : 0;
    static float slow = 1;
    char text[64];
    if (hp < 0) hp = 0;
    if (hp > slow) slow = hp; else slow += (hp - slow) * fminf(1, dt * 2);
    d->text(x, y - 16, "SORASAKI HINA", 20, HF_FACE_TITLE, HF_ALIGN_LEFT, HF_RGBA(235, 225, 245, 255));
    snprintf(text, sizeof text, g_fight.step == F_WON ? "DEFEATED" : "PHASE %d", g_fight.phase);
    d->text(x + w, y - 16, text, 16, HF_FACE_TITLE, HF_ALIGN_RIGHT, HF_RGBA(200, 170, 240, 255));
    d->rect(x, y, x + w, y + 5, HF_RGBA(10, 10, 16, 190), 0, 0);
    if (sh > 0) d->rect(x, y, x + w * sh, y + 5, HF_RGBA(120, 200, 255, 235), 0, 0);
    d->rect(x, y + 7, x + w, y + 19, HF_RGBA(10, 10, 16, 190), 0, 0);
    d->rect(x, y + 7, x + w * slow, y + 19, HF_RGBA(240, 235, 250, 150), 0, 0);
    d->rect(x, y + 7, x + w * hp, y + 19, HF_RGBA(150, 70, 215, 245), 0, 0);
    const float marks[3] = {c_at2, c_at3, c_win};
    for (int i = 0; i < 3; i++) d->rect(x + w * marks[i] / 100 - 1, y + 5, x + w * marks[i] / 100 + 1, y + 21, HF_RGBA(255, 255, 255, 200), 0, 0);
    return 1;
}
static void BarInit(const HfApi* api, HfMod* mod)
{
    if (api->size < offsetof(HfApi, screen_show) + sizeof api->screen_show || !api->add_screen) return;
    HfScreen s = {sizeof s, "Hina's boss bar", 0, 0, NULL, BarDraw, NULL, NULL};
    g_barScreen = api->add_screen(mod, &s);
}
static void BarFrame(void)
{
    int want = g_barScreen && g_fight.on && g_boss.entity && g_inMission;
    if (want == g_barOpen || !g_barScreen) return;
    g_barOpen = want;
    hf->screen_show(self, g_barScreen, want);
}
