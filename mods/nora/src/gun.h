/* Yuhui: her submachine gun in the armory, a copy of the SMG-37 Defender (free with the game) with its own round and
 * damage. Its model is the Defender's until she has one of her own. */
static uint32_t g_gun, g_gunDamage, g_gunRound;
static void GunRounds(HfMod* mod, HfEvent event, void* user)
{
    HfDamageInfo* d = g_gunDamage ? (HfDamageInfo*)hf->damage_row(g_gunDamage) : NULL;
    if (!d) { Log("Yuhui: its damage row was not found: it hits as the Defender"); return; }
    Log("Yuhui: damage %d / %d, armour penetration %u -> %d / %d, %d", d->standard_damage, d->durable_damage, d->armor_penetration[0], s_gunDamage, s_gunDurable, s_gunAp);
    d->standard_damage = s_gunDamage;
    d->durable_damage = s_gunDurable;
    for (int i = 0; i < 3; i++) d->armor_penetration[i] = (uint32_t)s_gunAp;
}
static void GunReady(HfMod* mod, HfEvent event, void* user)
{
    uint32_t sp = 0, sm = 0;
    uint64_t res = hf->weapon_entity(g_gun);
    HfProjectileWeapon* pw = (HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", res, &sp);
    HfWeaponMagazine* mag = (HfWeaponMagazine*)hf->component_record("WeaponMagazineComponentData", res, &sm);
    if (pw && sp >= sizeof *pw)
    {
        Log("Yuhui: %.0f rounds a minute -> %d", (double)pw->fire_rate[1], s_gunRpm);
        for (int i = 0; i < 3; i++) if (pw->fire_rate[i] > 0) pw->fire_rate[i] = (float)s_gunRpm;
    }
    if (mag && sm >= sizeof *mag)
    {
        Log("Yuhui: magazine %u -> %d", mag->capacity, s_gunMagazine);
        mag->capacity = (uint32_t)s_gunMagazine;
    }
    if (!pw || !mag) Log("Yuhui: a record of its own is missing (rounds %d, magazine %d): that part stays the Defender's", pw != 0, mag != 0);
}
static void GunAdd(const HfApi* api, HfMod* mod)
{
    static const char* const own[] = {"ProjectileWeaponComponentData", "WeaponMagazineComponentData", NULL};
    HfDamage dmg = {sizeof dmg};
    dmg.base = HF_DAMAGE_SMG37_DEFENDER;
    dmg.name = "yui/nora/yuhui_damage";
    g_gunDamage = api->add_damage(mod, &dmg);
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_SMG37_DEFENDER;
    round.name = "yui/nora/yuhui_round";
    round.damage = g_gunDamage;
    g_gunRound = g_gunDamage ? api->add_projectile(mod, &round) : 0;
    HfWeapon w = {sizeof w};
    w.base = HF_ITEM_SMG37_DEFENDER;
    w.unit = "yui/nora/yuhui";   /* the Defender's unit under its own name (hellforge-data.json) */
    w.designation = "Yuhui";
    w.name = "Rain at Dusk";
    w.description = "Nora's submachine gun: light, one-handed, and quicker than the Defender it is built on.";
    w.own_components = own;
    w.projectile = g_gunRound;
    g_gun = api->add_weapon(mod, &w);
    if (!g_gun) { api->log(mod, "Yuhui: not added (HellForge's log says why)"); return; }
    if (api->on(mod, HF_EVENT_PROJECTILES_READY, GunRounds, NULL) || api->on(mod, HF_EVENT_ENTITIES_READY, GunReady, NULL)) api->log(mod, "Yuhui: its numbers can't be set");
    api->log(mod, "Yuhui: armory weapon %08x", g_gun);
}
