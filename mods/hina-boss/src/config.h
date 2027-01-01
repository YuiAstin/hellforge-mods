/* The fight's numbers, from hina-boss.ini. */
static int c_passes = 3, c_enemies = 16, c_shots = 5, c_ap = 10, c_damage = 90, c_durable = 53, c_skyShots = 3, c_spray = 250, c_blinkShots = 20, c_testKeys;
static int c_dodgeHits = 5, c_barStyle = 1;
static int c_wings = 1, c_hair = 1;
static float c_wingStiff = 60, c_wingDamp = 6, c_wingDrag = 1, c_wingCone = 25, c_hairStiff = 70, c_hairDamp = 5, c_hairDrag = 1.2f, c_hairHang = 0.6f, c_hairCone = 35, c_hairBreeze = 1.5f;
static float c_hp = 40000, c_shield = 40000, c_rate = 300, c_wait = 300, c_share = 1, c_at2 = 90, c_at3 = 50, c_win = 25, c_rpm = 1200, c_gunVolume = 1, c_gunHeard = 250, c_speed = 200, c_drop = 14, c_arc = 30,
             c_sweepS = 1.2f, c_spread = 2, c_idle = 10, c_idle2 = 5, c_far = 8, c_dash = 26, c_rest, c_ishS = 10, c_ishCd = 30, c_ishCone = 30, c_ishRounds = 60, c_ishHealth = 20, c_ishDamage = 572,
             c_ishFollow = 3, c_skyRange = 4, c_skyCd = 15, c_skySpeed = 14, c_skyChase = 4, c_skyWind = 0.35f, c_skyReach = 3, c_skyUp = 13, c_skyHealth = 20, c_skyLeast = 25,
             c_skyWait = 10, c_spraySpread = 4, c_tired0 = 4, c_tired1 = 8, c_smokeCd = 20, c_hide = 1, c_behind = 7, c_pause = 0.8f, c_prone = 0.75f, c_ambush = 14, c_llCd = 60,
             c_llBuff = 0.21f, c_llS = 16;
static int c_payReq = 50000, c_payCommon = 50, c_payRare = 25, c_paySuper = 15, c_payMedals = 25, c_payMod = 1;
static int c_planet = 1, c_planetIndex = 264, c_planetOwner = 3, c_planetSeed = 1;
static float c_planetX = -0.39f, c_planetY = -0.65f, c_planetWait = 8;
static char c_planetName[48] = "GEHENNA";
static const struct { const char* name; float* f; int* i; float lo, hi; } kConfig[] = {
    {"planet", NULL, &c_planet, 0, 1}, {"planet_index", NULL, &c_planetIndex, 1, 500}, {"planet_seed", NULL, &c_planetSeed, 0, 999999}, {"planet_owner", NULL, &c_planetOwner, 2, 4}, {"planet_x", &c_planetX, NULL, -1, 1},
    {"planet_y", &c_planetY, NULL, -1, 1}, {"planet_wait", &c_planetWait, NULL, 0, 120},
    {"boss_hp", &c_hp, NULL, 100, 1e7f}, {"boss_shield", &c_shield, NULL, 0, 1e7f}, {"shield_rate", &c_rate, NULL, 0, 1e6f},
    {"head_bonus", &c_headBonus, NULL, 0, 10}, {"head_health", NULL, &c_headHealth, 0, 1000000}, {"limb_health", NULL, &c_limbHealth, 0, 1000000}, {"limb_share", &c_limbShare, NULL, 0, 10},
    {"shield_wait", &c_wait, NULL, 0, 3600}, {"enemy_share", &c_share, NULL, 0, 1}, {"phase2_at", &c_at2, NULL, 0, 100}, {"phase3_at", &c_at3, NULL, 0, 100},
    {"win_at", &c_win, NULL, 0, 99}, {"gun_damage", NULL, &c_damage, 0, 5000}, {"gun_durable", NULL, &c_durable, 0, 5000}, {"gun_ap", NULL, &c_ap, 0, 10},
    {"bar_style", NULL, &c_barStyle, 0, 1}, {"gun_volume", &c_gunVolume, NULL, 0, 4}, {"gun_heard", &c_gunHeard, NULL, 20, 1000}, {"gun_rpm", &c_rpm, NULL, 60, 6000}, {"gun_speed", &c_speed, NULL, 10, 2000}, {"drop_from", &c_drop, NULL, 0, 60}, {"sweep_passes", NULL, &c_passes, 1, 10},
    {"sweep_arc", &c_arc, NULL, 1, 180}, {"sweep_seconds", &c_sweepS, NULL, 0.2f, 10}, {"sweep_enemies", NULL, &c_enemies, 0, 16}, {"burst_shots", NULL, &c_shots, 1, 200},
    {"burst_spread", &c_spread, NULL, 0, 45}, {"burst_idle", &c_idle, NULL, 0, 120}, {"burst_idle2", &c_idle2, NULL, 0, 120}, {"dodge_hits", NULL, &c_dodgeHits, 0, 1000}, {"dodge_far", &c_far, NULL, 1, 30}, {"dodge_speed", &c_dash, NULL, 5, 60},
    {"dodge_rest", &c_rest, NULL, 0, 60}, {"ish_seconds", &c_ishS, NULL, 1, 30}, {"ish_cooldown", &c_ishCd, NULL, 0, 600}, {"ish_cone", &c_ishCone, NULL, 1, 90},
    {"ish_rounds", &c_ishRounds, NULL, 1, 120}, {"ish_health", &c_ishHealth, NULL, 0, 100}, {"ish_damage", &c_ishDamage, NULL, 0, 10000}, {"ish_follow", &c_ishFollow, NULL, 0, 30},
    {"sky_range", &c_skyRange, NULL, 0, 30}, {"sky_cooldown", &c_skyCd, NULL, 0, 600}, {"sky_speed", &c_skySpeed, NULL, 1, 60}, {"sky_chase", &c_skyChase, NULL, 0.5f, 20},
    {"sky_windup", &c_skyWind, NULL, 0, 3}, {"sky_reach", &c_skyReach, NULL, 1, 10}, {"sky_up", &c_skyUp, NULL, 1, 40}, {"sky_shots", NULL, &c_skyShots, 0, 20},
    {"sky_health", &c_skyHealth, NULL, 0, 100}, {"sky_least", &c_skyLeast, NULL, 0, 10000}, {"sky_wait", &c_skyWait, NULL, 0, 60}, {"spray_shots", NULL, &c_spray, 1, 2000},
    {"smoke_cooldown", &c_smokeCd, NULL, 0, 600}, {"smoke_hide", &c_hide, NULL, 0, 10}, {"blink_behind", &c_behind, NULL, 2, 30}, {"blink_pause", &c_pause, NULL, 0, 5},
    {"blink_shots", NULL, &c_blinkShots, 1, 500}, {"prone_head", &c_prone, NULL, 0, 2}, {"ambush_from", &c_ambush, NULL, 3, 40},
    {"ll_cooldown", &c_llCd, NULL, 0, 600}, {"ll_buff", &c_llBuff, NULL, 0, 5}, {"ll_seconds", &c_llS, NULL, 0, 120},
    {"reward_requisition", NULL, &c_payReq, 0, 50000}, {"reward_common", NULL, &c_payCommon, 0, 500}, {"reward_rare", NULL, &c_payRare, 0, 250}, {"reward_super", NULL, &c_paySuper, 0, 100}, {"reward_medals", NULL, &c_payMedals, 0, 250}, {"reward_mod", NULL, &c_payMod, 0, 1},
    {"spray_spread", &c_spraySpread, NULL, 0, 45}, {"tired_least", &c_tired0, NULL, 0, 60}, {"tired_most", &c_tired1, NULL, 0, 60},
    {"wings", NULL, &c_wings, 0, 1}, {"wing_stiff", &c_wingStiff, NULL, 1, 500},
    {"wing_damp", &c_wingDamp, NULL, 0, 100}, {"wing_drag", &c_wingDrag, NULL, 0, 20}, {"hair", NULL, &c_hair, 0, 1}, {"hair_stiff", &c_hairStiff, NULL, 1, 1000}, {"hair_damp", &c_hairDamp, NULL, 0, 100},
    {"hair_drag", &c_hairDrag, NULL, 0, 20}, {"hair_hang", &c_hairHang, NULL, 0, 1}, {"hair_cone", &c_hairCone, NULL, 1, 120}, {"hair_breeze", &c_hairBreeze, NULL, 0, 20}, {"wing_cone", &c_wingCone, NULL, 1, 120},
    {"test_keys", NULL, &c_testKeys, 0, 1},
};
static void ConfigRead(void)
{
    char path[MAX_PATH * 2], line[256], key[64];
    snprintf(path, sizeof path, "%s\\hina-boss.ini", hf->mod_folder(self));
    FILE* f = fopen(path, "r");
    if (!f) { Log("no hina-boss.ini: the built-in numbers"); return; }
    int n = 0;
    while (fgets(line, sizeof line, f))
    {
        char* c = strchr(line, ';');
        if (c) *c = 0;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        if (sscanf(line, " %63s", key) != 1) continue;
        if (!strcmp(key, "planet_name")) { if (sscanf(eq + 1, " %47[^\r\n]", c_planetName) == 1) n++; continue; }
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
    Log("%d settings read from hina-boss.ini", n);
}
