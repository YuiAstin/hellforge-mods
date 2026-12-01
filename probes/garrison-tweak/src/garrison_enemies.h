/* Enemy entity resources (HD2Runtime's enemy catalogue and its event entities, build 25480438), sorted by resource.
 * fixed: 1 for turrets, cannons, dropships, fabricators, emplacements and flyers (never moved or swapped: a Gunship
 * swapped to a Factory Strider crashed at game.dll+0x8AB625, a lookup of a flyer's part the strider has not); faction: 1
 * Terminids, 2 Automatons, 3 Illuminate, 0 not known. */
typedef struct GtEnemy { uint64_t resource; uint8_t fixed, faction; } GtEnemy;
static const GtEnemy g_enemies[] = {
    {0x0002BA767DF856F3ull, 0, 2}, /* Marauder (Marauder) */
    {0x021EAECF4CA267DCull, 0, 0}, /* cha_seaf_civ (cha_seaf_civ) */
    {0x089833D2880D9E06ull, 0, 2}, /* unnamed_entity_0034 */
    {0x08E6FFC2474287BDull, 0, 3}, /* illuminate_guy_staff_tier_2 (illuminate_ */
    {0x09DFB04B2E578BC3ull, 0, 2}, /* unnamed_entity_0040 */
    {0x09FE0BE51A23396Cull, 0, 2}, /* cyborg_elite_female (cyborg_elite_female */
    {0x0AB7B92B131C228Cull, 0, 1}, /* Rupture Charger (Rupture Charger) */
    {0x0ADC9F9173AD8E1Dull, 0, 3}, /* corrupted_v2 (corrupted_v2) */
    {0x10081ACEF6163EF6ull, 0, 1}, /* warrior_acid (warrior_acid) */
    {0x137988CEA16458F7ull, 0, 2}, /* lieutenant_suppressor (lieutenant_suppre */
    {0x14453B8FCB040099ull, 0, 0}, /* cha_battlefront_seaf_medic (cha_battlefr */
    {0x16023E554FEE830Eull, 0, 2}, /* tank_hull_mg (tank_hull_mg) */
    {0x1897BDD32105D2DCull, 0, 2}, /* lieutenant_ivory_legion_assault (lieuten */
    {0x19E18B46EC55D94Aull, 0, 3}, /* illuminate_attack_ship (illuminate_attac */
    {0x1A7FCDFF98C664B0ull, 0, 1}, /* Charger (Charger) */
    {0x1B5B9AC4F96B36E5ull, 0, 2}, /* unnamed_entity_0121 */
    {0x1E66EE1F6F7FD00Eull, 0, 2}, /* lieutenant_artillery (lieutenant_artille */
    {0x1F0A91729C0004E0ull, 0, 1}, /* Spore Burst Hunter (Spore Burst Hunter) */
    {0x20B9C7734DAEAD65ull, 0, 3}, /* Veracitor (Veracitor) */
    {0x215CE160A17BE4CDull, 0, 2}, /* conscript_commander_jump (conscript_comm */
    {0x257D805CAA7E10C0ull, 0, 2}, /* conscript_shotgun (conscript_shotgun) */
    {0x262351741C53FF0Cull, 1, 3}, /* il_obj_asset_orbital_cannon */
    {0x282EB766C1FFA6A1ull, 1, 2}, /* Gunship (Gunship) */
    {0x2A12104F2853AE16ull, 0, 2}, /* unnamed_entity_0185 */
    {0x2CF3488C4845F8BDull, 1, 2}, /* turret_heavycannon (turret_heavycannon) */
    {0x304C3124208291E9ull, 0, 0}, /* unnamed_entity_0216 */
    {0x30CF04B2EC8C9BD4ull, 0, 2}, /* conscript_scout (conscript_scout) */
    {0x30F2DEE2333F227Aull, 1, 2}, /* spawner_jammer (spawner_jammer) */
    {0x31BAE74D2F064D8Dull, 0, 2}, /* tank_base (tank_base) */
    {0x32541FC4EC7C9CDCull, 0, 1}, /* warrior_tier_2 (warrior_tier_2) */
    {0x32CDEADA234FB8DFull, 0, 2}, /* unnamed_entity_0235 */
    {0x33B3E0CE8D179EECull, 0, 2}, /* equipment.backpacks.soldier_jumppack.sol */
    {0x341AF8820251A624ull, 0, 0}, /* unnamed_entity_0242 */
    {0x34DFD23365472E9Eull, 0, 0}, /* unnamed_entity_0246 */
    {0x353C5D1070126899ull, 0, 0}, /* unnamed_entity_0248 */
    {0x36AA99CCE5E60146ull, 0, 1}, /* boomer (boomer) */
    {0x3AFF5FD7D5450B99ull, 0, 1}, /* charger_bull (charger_bull) */
    {0x3D0E03E2D574E1CAull, 0, 1}, /* hunter_tier_1 (hunter_tier_1) */
    {0x3E0537D606438FEAull, 0, 2}, /* lieutenant_assault (lieutenant_assault) */
    {0x4019623142351CB6ull, 0, 2}, /* conscript_tier_1 (conscript_tier_1) */
    {0x426B3DF007BE9F18ull, 0, 2}, /* conscript_backpack_lmg (conscript_backpa */
    {0x44458A2C52B002FBull, 0, 3}, /* corrupted_v3 (corrupted_v3) */
    {0x453FE22C634EB30Full, 0, 3}, /* Gatekeeper (Gatekeeper) */
    {0x49674794A165EDA8ull, 1, 2}, /* tank_turret_autocannons (tank_turret_aut */
    {0x4ABCF54464695EFAull, 0, 0}, /* cha_seaf_city_civ (cha_seaf_city_civ) */
    {0x4D19A06B81FA744Aull, 0, 0}, /* unnamed_entity_0367 */
    {0x4E342031A9D5C4F9ull, 1, 3}, /* illuminate_turret_wm_cannon (illuminate_ */
    {0x4E97FB073BDC7A4Bull, 0, 1}, /* warrior_tier_1_captive (warrior_tier_1_c */
    {0x51EEA86BF6997E4Eull, 0, 1}, /* scavenger_tier_1 (scavenger_tier_1) */
    {0x52018DEB9AB6827Eull, 0, 2}, /* unnamed_entity_0396 */
    {0x53D8919D7B8ABD67ull, 1, 2}, /* tank_heavycannon (tank_heavycannon) */
    {0x548136F66F5C9B5Cull, 0, 0}, /* cha_battlefront_seaf_4 (cha_battlefront_ */
    {0x54E107DACF6929CBull, 0, 2}, /* berserker_iron_fleet (berserker_iron_fle */
    {0x57EED0EAC346CD9Dull, 0, 2}, /* soldier_ivory_legion (soldier_ivory_legi */
    {0x58B2B86C11369241ull, 0, 2}, /* soldier_mg_ivory_legion (soldier_mg_ivor */
    {0x5CA832447445C0BAull, 0, 1}, /* hunter_tier_2 (hunter_tier_2) */
    {0x5D142C3A73EBC634ull, 1, 2}, /* tank_turret_rocketlauncher (tank_turret_ */
    {0x6021E22338333D88ull, 0, 1}, /* boomer_nurser_mission (boomer_nurser_mis */
    {0x604A794EC45BB820ull, 1, 3}, /* jet_champion (jet_champion) */
    {0x611BA777783B08A2ull, 0, 2}, /* unnamed_entity_0459 */
    {0x63DF3D07B7424588ull, 0, 2}, /* tank_rocketlauncher (tank_rocketlauncher */
    {0x64090088502435DDull, 1, 1}, /* shrieker (shrieker) */
    {0x64BA5F030B114EC1ull, 0, 2}, /* conscript_tier_2 (conscript_tier_2) */
    {0x672F7DA17F3BA34Aull, 0, 1}, /* impaler_tentacle (impaler_tentacle) */
    {0x67DC32DCA4F02D33ull, 0, 3}, /* Fleshmob (Fleshmob) */
    {0x684284354532CC0Eull, 0, 0}, /* unnamed_entity_0486 */
    {0x6B09879E8677752Dull, 0, 0}, /* unnamed_entity_0496 */
    {0x6B202392F4AB605Eull, 0, 1}, /* Spore Charger (Spore Charger) */
    {0x6B22AE8E5F669D4Full, 0, 0}, /* cha_battlefront_seaf_2 (cha_battlefront_ */
    {0x6DAB2EADF5D8B692ull, 0, 2}, /* lieutenant_ivory_legion (lieutenant_ivor */
    {0x6FB1E73E00A84329ull, 0, 0}, /* cha_battlefront_seaf_medic_2 (cha_battle */
    {0x728421351D440EBCull, 0, 1}, /* Spore Burst Warrior (Spore Burst Warrior */
    {0x72A83E49CED6DB3Dull, 0, 1}, /* scavenger_spitter (scavenger_spitter) */
    {0x746A7F3BEDA32699ull, 0, 2}, /* cyborg_elite_rusher (cyborg_elite_rusher */
    {0x74E2285C01DA4F71ull, 1, 3}, /* illuminate_dropship (illuminate_dropship */
    {0x75F7E96AF7DCD303ull, 0, 0}, /* cha_battlefront_seaf (cha_battlefront_se */
    {0x78DABC7344E50234ull, 0, 0}, /* cha_battlefront_seaf_leader_2 (cha_battl */
    {0x78E1497571012C47ull, 0, 3}, /* corrupted (corrupted) */
    {0x7ACB4BD753B71DE0ull, 1, 3}, /* illuminate_turret_wm_cannon_head_r (illu */
    {0x7B48CACDBACB3881ull, 0, 2}, /* conscript_elite (conscript_elite) */
    {0x7ECE5304F868F6B3ull, 0, 2}, /* conscript_base (conscript_base) */
    {0x82A87AD8D595B2BAull, 0, 2}, /* conscript_flamer (conscript_flamer) */
    {0x843D18D4B5512B63ull, 1, 2}, /* big_walker_turret_cannon (big_walker_tur */
    {0x856E9710E45E760Full, 0, 2}, /* conscript_jump_melee (conscript_jump_mel */
    {0x883401AF2A98A5F6ull, 0, 1}, /* Predator Hunter (Predator Hunter) */
    {0x8FB47DD28B398CF7ull, 1, 2}, /* tank_turret_heavycannon (tank_turret_hea */
    {0x8FC2784308E9BA99ull, 0, 2}, /* lieutenant_flag (lieutenant_flag) */
    {0x8FF0A839830A7692ull, 0, 1}, /* scavenger_base (scavenger_base) */
    {0x905809A4C28D8A45ull, 0, 3}, /* Crusher (Crusher) */
    {0x9076EEED17FCEE35ull, 0, 2}, /* unnamed_entity_0654 */
    {0x91EBD77931110AFCull, 0, 2}, /* unnamed_entity_0658 */
    {0x9402B0FC52136A70ull, 0, 0}, /* unnamed_entity_0665 */
    {0x960B48A421A3FAAAull, 0, 1}, /* dragon (dragon) */
    {0x96110F9D6B010E02ull, 0, 3}, /* unnamed_entity_0673 */
    {0x9647B00CC3A9D36Full, 0, 2}, /* soldier_rpg (soldier_rpg) */
    {0x965EAE5A51ACDD4Aull, 0, 3}, /* tripod (tripod) */
    {0x96BA14C9EBB49CE1ull, 0, 2}, /* lieutenant_base (lieutenant_base) */
    {0x9926876B2375A1BBull, 1, 2}, /* cyborg_turret_small_autocannon */
    {0x9A8A3AAE287B230Cull, 0, 1}, /* scavenger_tier_2 (scavenger_tier_2) */
    {0x9D8827FED763650Eull, 0, 2}, /* cyborg_elite (cyborg_elite) */
    {0x9E2E17F2CCCCAFDDull, 0, 1}, /* Bile Titan (Bile Titan) */
    {0x9F57782F00E6ED20ull, 0, 2}, /* conscript_ivory_legion (conscript_ivory_ */
    {0xA00331F24DEEF2EEull, 0, 0}, /* cha_battlefront_seaf_3 (cha_battlefront_ */
    {0xA05BD1EC67B3AC4Cull, 0, 1}, /* charger_tier2 (charger_tier2) */
    {0xA1F37BF2A40FBDE4ull, 0, 1}, /* Hive Guard (Hive Guard) */
    {0xA35207C6F2150806ull, 0, 1}, /* warrior_burrower (warrior_burrower) */
    {0xA381A11C07D3EB94ull, 0, 1}, /* Rupture Spewer (Rupture Spewer) */
    {0xA4552F97033392F4ull, 0, 2}, /* unnamed_entity_0747 */
    {0xA6A68D8AF177F3A1ull, 0, 2}, /* berserker (berserker) */
    {0xA6DCC225E1263606ull, 0, 0}, /* cha_battlefront_seaf_specialist_2 (cha_b */
    {0xA71AAFD82C6EBC92ull, 0, 2}, /* conscript_commander (conscript_commander */
    {0xAAB438596F5E8FD9ull, 0, 1}, /* scavenger_predator (scavenger_predator) */
    {0xABDB2E2A0479D8CAull, 1, 2}, /* turret_base (turret_base) */
    {0xAC60E78435098C9Dull, 1, 3}, /* Watcher (Watcher) */
    {0xAE57FCDB49F74E98ull, 0, 2}, /* unnamed_entity_0790 */
    {0xAE63E525853D7044ull, 0, 2}, /* soldier (soldier) */
    {0xAEAEF7A1851E6C9Dull, 1, 2}, /* turret_autocannons (turret_autocannons) */
    {0xAF0F9B3A163787A5ull, 0, 2}, /* conscript_jump (conscript_jump) */
    {0xAF8529D541954E88ull, 0, 3}, /* illuminate_warmachine_bombball (illumina */
    {0xB056F8FC74ABA02Dull, 0, 2}, /* unnamed_entity_0806 */
    {0xB2A6FA1E4284C7E6ull, 0, 1}, /* warrior_tier_2_guard (warrior_tier_2_gua */
    {0xB4ED319B39F5457Bull, 0, 2}, /* unnamed_entity_0831 */
    {0xB5DBC0C240C921ADull, 0, 2}, /* berserker_ivory_legion (berserker_ivory_ */
    {0xB8580CAC32214FC0ull, 1, 2}, /* tank_turret_base (tank_turret_base) */
    {0xB92435FBF60F0748ull, 0, 2}, /* soldier_mg (soldier_mg) */
    {0xB940C889D77F8219ull, 0, 2}, /* lieutenant_jetpack (lieutenant_jetpack) */
    {0xBC242702FB46B7E7ull, 0, 2}, /* siege_engine (siege_engine) */
    {0xBCFC57848F206106ull, 0, 0}, /* cha_battlefront_seaf_leader (cha_battlef */
    {0xBE39E313A1E46BB9ull, 0, 1}, /* warrior_tier_1 (warrior_tier_1) */
    {0xBE743B2FAA3A6E26ull, 0, 2}, /* cha_soldier.cha_soldier_jumppack (cha_so */
    {0xBFB5C88D557595D8ull, 0, 0}, /* cha_battlefront_seaf_specialist (cha_bat */
    {0xC0DF2A134BD15AD5ull, 0, 3}, /* shield_forcefield_outcast (shield_forcef */
    {0xC2B9EB21B06F8378ull, 0, 2}, /* lieutenant_flag_ivory_legion (lieutenant */
    {0xC47287D738BE91C3ull, 0, 0}, /* cha_battlefront_seaf_medic_3 (cha_battle */
    {0xC626D2BB495A202Dull, 0, 2}, /* soldier_iron_fleet (soldier_iron_fleet) */
    {0xC6449FFD9EA3779Cull, 1, 2}, /* tank_autocannons (tank_autocannons) */
    {0xC9BCCCB0A54A82A4ull, 0, 2}, /* soldier_rpg_ivory_legion (soldier_rpg_iv */
    {0xCBB1BA3366009C3Aull, 0, 2}, /* cyborg_elite_rusher_female (cyborg_elite */
    {0xCC16FF3A5EEB6D83ull, 0, 0}, /* unnamed_entity_0934 */
    {0xCC188F0C80505C6Cull, 0, 3}, /* bodyhorror_bladed (bodyhorror_bladed) */
    {0xCC7022FDD172089Bull, 0, 1}, /* boomer_nurser (boomer_nurser) */
    {0xCCAE5264ACD591B7ull, 0, 1}, /* boomer_tier_2 (boomer_tier_2) */
    {0xCD28A27A79BE53D5ull, 1, 2}, /* turret_command_bunker_hmg (turret_comman */
    {0xD1E990BAF22D5A52ull, 0, 1}, /* unnamed_entity_0957 */
    {0xD37E8D120D2836E3ull, 1, 2}, /* spawner (spawner) */
    {0xD465D9C7F77A07CBull, 0, 1}, /* hive_lord (hive_lord) */
    {0xD522FD4748D443A5ull, 0, 1}, /* warrior_big (warrior_big) */
    {0xD5792F6856B06BA4ull, 0, 2}, /* berserker_jumppack (berserker_jumppack) */
    {0xD63FCBFF0851B7AFull, 0, 3}, /* tripod_tier_2 (tripod_tier_2) */
    {0xD8CBC4A807A6D035ull, 0, 2}, /* conscript_melee (conscript_melee) */
    {0xD9511E9F6BD62E3Full, 0, 1}, /* hunter_base (hunter_base) */
    {0xDA40BB347C7447F2ull, 0, 3}, /* illuminate_guy_staff (illuminate_guy_sta */
    {0xDAC7D53FE0749F5Full, 0, 3}, /* hexagon_shield (hexagon_shield) */
    {0xDB90077E76FAA025ull, 1, 2}, /* Dropship (Dropship) */
    {0xDB964631BE1CF501ull, 0, 1}, /* scavenger_gloom (scavenger_gloom) */
    {0xDCF8E74212FBEE3Bull, 0, 1}, /* Impaler (Impaler) */
    {0xDFBACBD977A948DCull, 0, 1}, /* scavenger_tier_1_captive (scavenger_tier */
    {0xE0353177F1329573ull, 0, 2}, /* soldier_shotgun_ivory_legion (soldier_sh */
    {0xE2E62FDD39407FE3ull, 0, 2}, /* conscript_jumppack (conscript_jumppack) */
    {0xE44EC9F9B3FE1D2Aull, 0, 2}, /* unnamed_entity_1059 */
    {0xE515A723DE95DC3Dull, 0, 0}, /* unnamed_entity_1062 */
    {0xE683D2CA5618D74Aull, 0, 2}, /* conscript_ivory_legion_tier_2 (conscript */
    {0xE8F19A0AA958E46Dull, 0, 3}, /* beamer_champion (beamer_champion) */
    {0xEACEE39FA017B495ull, 0, 1}, /* warrior_base (warrior_base) */
    {0xEF04CB84D097A497ull, 0, 1}, /* Spore Burst Bile Titan (Spore Burst Bile */
    {0xEF570293245A17C2ull, 0, 2}, /* assault_walker (assault_walker) */
    {0xF0B26FA9258128D3ull, 1, 1}, /* shrieker_gloom (shrieker_gloom) */
    {0xF1610AC48CDC5240ull, 0, 3}, /* illuminate_guy_staff_fake (illuminate_gu */
    {0xF196069E7E14C497ull, 1, 3}, /* illuminate_turret_wm_cannon_head_l (illu */
    {0xF22D027B37BEF107ull, 0, 3}, /* illuminate_war_machine (illuminate_war_m */
    {0xF540CA9D9D4A422Eull, 0, 1}, /* Stalker (Stalker) */
    {0xF66D0BAD8693779Aull, 0, 2}, /* soldier_rpg_assassinate (soldier_rpg_ass */
    {0xF79CD8BB654397DFull, 0, 1}, /* warrior_big_tier2 (warrior_big_tier2) */
    {0xF8131632AA867107ull, 0, 2}, /* walker_scout (walker_scout) */
    {0xF8B5A81A86D5D4EBull, 0, 2}, /* soldier_mg_assassinate (soldier_mg_assas */
    {0xF96257FCAE258CAAull, 0, 2}, /* soldier_shield (soldier_shield) */
    {0xFB9937035D652C43ull, 0, 2}, /* conscript_scout_walker_rider (conscript_ */
    {0xFC8DEC78BE8AB47Dull, 0, 2}, /* unnamed_entity_1166 */
    {0xFD5247653C897803ull, 0, 1}, /* unnamed_entity_1169 */
    {0xFEB484EE972469F7ull, 0, 2}, /* soldier_shield_ivory_legion (soldier_shi */
    {0xFF5CC825B9571052ull, 1, 2}, /* turret_mortar (turret_mortar) */
};
