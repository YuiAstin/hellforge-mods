/* Her WA 2000: a weapon of its own in the armory (a copy of the R-63 Diligence under its own unit), with its own round,
 * damage and magazine. Its model is its own (models/wa2000.glb, CREDITS.txt); the Diligence's attachments (its optic,
 * with the lens and reticle, and its magazine) are drawn at the model's joints, in the armory as in a mission. */
static uint32_t g_wa, g_waDamage, g_waRound;
static uint64_t g_waRes;
static void WaRounds(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* d = g_waDamage ? (HfDamageInfo*)hf->damage_row(g_waDamage) : NULL;
    if (!d) { Log("WA 2000: its damage row was not found: it hits as the Diligence"); return; }
    Log("WA 2000: damage %d / %d -> %d / %d, armour penetration %u %u %u %u -> %d", d->standard_damage, d->durable_damage, s_waDamage, s_waDurable,
        d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3], s_waAp);
    d->standard_damage = s_waDamage;
    d->durable_damage = s_waDurable;
    for (int i = 0; i < 3; i++) d->armor_penetration[i] = (uint32_t)s_waAp;
}
/* The armory's trait line follows its armour penetration. A mod weapon's loadout entry ({id, type, 0, five traits}, 32
 * bytes) is HellForge's own record in the game's table 29 ([[game + 0x346BF98] + 0xF12478 + 8 * 29]: an index, then the records), which
 * no lookup by entity finds; it is found by its id. The game's own weapons carry 11ef4115 (light) at penetration 2, b7e2c047
 * (medium) at 3 and 273e3c6d (heavy: the Senator's and the Eruptor's, seen in the armory) at 4. */
static void WaTrait(void)
{
    uint64_t size = 0;
    uintptr_t g = hf->module_base("game.dll", &size), state = g && size == 74727424u ? Pointer(g + 0x346BF98u) : 0,
        t = state ? Pointer(state + 0xF12478u + 8 * 29) : 0;
    for (uint32_t o = 0; t && o < 0x10000; o += 4)
    {
        uint32_t w[4];
        if (!ReadAt(t + o, w, 16)) break;
        if (w[0] != g_wa || w[1] != 1 || w[2] != 0 || (w[3] != 0x11ef4115u && w[3] != 0xb7e2c047u && w[3] != 0x273e3c6du)) continue;
        uint32_t trait = s_waAp >= 4 ? 0x273e3c6du : s_waAp == 3 ? 0xb7e2c047u : 0x11ef4115u;
        *(volatile uint32_t*)(t + o + 12) = trait;
        Log("WA 2000: armory trait %08x -> %08x (armour penetration %d)", w[3], trait, s_waAp);
        return;
    }
    Log("WA 2000: its loadout entry was not found: the armory shows the Diligence's trait");
}
static void WaReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t sp = 0, sm = 0, sd = 0;
    g_waRes = hf->weapon_entity(g_wa);
    HfProjectileWeapon* pw = (HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", g_waRes, &sp);
    HfWeaponMagazine* mag = (HfWeaponMagazine*)hf->component_record("WeaponMagazineComponentData", g_waRes, &sm);
    HfWeaponData* wd = (HfWeaponData*)hf->component_record("WeaponDataComponentData", g_waRes, &sd);
    if (pw && sp >= sizeof *pw)
    {
        Log("WA 2000: %.0f rounds a minute -> %d", (double)pw->fire_rate[1], s_waRpm);
        for (int i = 0; i < 3; i++) if (pw->fire_rate[i] > 0) pw->fire_rate[i] = (float)s_waRpm;
    }
    if (mag && sm >= sizeof *mag)
    {
        Log("WA 2000: magazine %u -> %d, spares %u / %u -> %d", mag->capacity, s_waMagazine, mag->starting_magazines, mag->max_magazines, s_waSpares);
        mag->capacity = (uint32_t)s_waMagazine;
        mag->starting_magazines = mag->max_magazines = (uint32_t)s_waSpares;
        mag->magazines_from_supply = (uint32_t)((s_waSpares + 1) / 2);
    }
    if (wd && sd >= sizeof *wd)
    {
        wd->recoil_drift_horizontal *= s_waRecoil; wd->recoil_drift_vertical *= s_waRecoil;
        wd->recoil_climb_horizontal *= s_waRecoil; wd->recoil_climb_vertical *= s_waRecoil;
    }
    {
        uint32_t sc = 0;
        uintptr_t cr = hf->component_record("WeaponCustomizationComponentData", g_waRes, &sc);
        if (cr && sc >= sizeof(HfWeaponCustomization))
        {
            HfWeaponCustomization* c = (HfWeaponCustomization*)cr;
            for (int i = 0; i < 10; i++) if (c->defaults[2 * i] || c->slots[i]) Log("WA 2000: customization %d: default slot %u item %08x; open slot %u", i, c->defaults[2 * i], c->defaults[2 * i + 1], c->slots[i]);
            Log("WA 2000: units: optics %016llx magazine %016llx second %016llx muzzle %016llx underbarrel %016llx", (unsigned long long)c->optics_unit, (unsigned long long)c->magazine_unit,
                (unsigned long long)c->magazine_secondary_unit, (unsigned long long)c->muzzle_unit, (unsigned long long)c->underbarrel_entity);
        }
    }
    WaTrait();
    /* its customization record is left whole: with the paint slot taken off it (0.1.14), the armory's customize screen
     * crashed the game on opening (game.dll+0x149370c, reading a null) */
    if (!pw || !mag || !wd) Log("WA 2000: a record of its own is missing (rounds %d, magazine %d, handling %d): that part stays the Diligence's", pw != 0, mag != 0, wd != 0);
}
static void WaAdd(const HfApi* api, HfMod* mod)
{
    static const char* const own[] = {"ProjectileWeaponComponentData", "WeaponMagazineComponentData", "WeaponDataComponentData", NULL};
    HfDamage dmg = {sizeof dmg};
    dmg.base = HF_DAMAGE_R63_DILIGENCE;
    dmg.name = "yui/macchiato/wa2000_damage";
    g_waDamage = api->add_damage(mod, &dmg);
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_R63_DILIGENCE;
    round.name = "yui/macchiato/wa2000_round";
    round.damage = g_waDamage;
    g_waRound = g_waDamage ? api->add_projectile(mod, &round) : 0;
    HfWeapon w = {sizeof w};
    w.base = HF_ITEM_R63_DILIGENCE;
    w.unit = "yui/macchiato/wa2000";
    w.designation = "WA 2000";
    w.name = "Bittersweet Caramel";
    w.description = "Macchiato's rifle: semi-automatic, .300 Winchester Magnum, 5 rounds. It hits harder and pierces more than the Diligence, fires slower and kicks less.";
    w.own_components = own;
    w.projectile = g_waRound;
    g_wa = api->add_weapon(mod, &w);
    if (!g_wa) { api->log(mod, "WA 2000: not added (HellForge's log says why): her skills work with any sniper or marksman rifle"); return; }
    if (api->on(mod, HF_EVENT_PROJECTILES_READY, WaRounds, NULL) || api->on(mod, HF_EVENT_ENTITIES_READY, WaReady, NULL)) api->log(mod, "WA 2000: its numbers can't be set");
    /* its own 5-round magazine in place of the Diligence's (the weapon's magazine unit, drawn at attach_mag) */
    if (hf_set(mod, api->weapon_entity(g_wa), WeaponCustomization, magazine_unit, HF_U64(api->resource_hash("yui/macchiato/wa2000_mag"))))
        api->log(mod, "WA 2000: its own magazine was not set: the Diligence's is drawn");
    api->log(mod, "WA 2000: armory weapon %08x", g_wa);
}
/* ---- a sniper or marksman rifle? (Lemuen's test: by the weapon, or by its round for other mods' copies) ----------- */
static uint32_t RoundOf(uint64_t res)
{
    HfField proj = HF_FIELD(ProjectileWeapon, projectile);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    return hf->get_live(self, res, &proj, &v) ? (uint32_t)v.base.number : 0;
}
static int Rifle(uint64_t res)
{
    static const uint64_t kRifles[] = {HF_ENTITY_R63_DILIGENCE, HF_ENTITY_R63CS_DILIGENCE_COUNTER_SNIPER, HF_ENTITY_R6_DEADEYE,
                                       HF_ENTITY_R2_AMENDMENT, HF_ENTITY_R2124_CONSTITUTION, HF_ENTITY_R40K_HOTSHOT_MARKSMAN_RIFLE,
                                       HF_ENTITY_PLAS39_ACCELERATOR_RIFLE, HF_ENTITY_RS422_RAILGUN, 0x41F2DEF484634B59ull, 0x245CB793C32F3FBCull};
    if (!res) return 0;
    if (s_anyGun || (g_waRes && res == g_waRes)) return 1;
    for (unsigned i = 0; i < sizeof kRifles / sizeof kRifles[0]; i++) if (res == kRifles[i]) return 1;
    uint32_t r = RoundOf(res);
    if (!r) return 0;
    if (r == HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE) return 1;
    for (unsigned i = 0; i < 8; i++) if (RoundOf(kRifles[i]) == r) return 1;
    return 0;
}
