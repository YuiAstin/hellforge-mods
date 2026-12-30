/* The guns (`use` 1: it fired in a SEAF's hands in the game, and SEAF get it): resource and package ids (the game's own), and the range band to fight at (min, max, preferred, m), as SEAF
 * REVITALIZED 0.1.12 catalogues them. */
typedef struct Gun { const char* name; uint64_t resource, package; float min, max, prefer; int use; } Gun;
static const Gun kGuns[] = {
    {"SEAF SERVICE RIFLE", 0x3357EEBB0184FDEEull, 0x047C26F2F11D253Eull, 8.0f, 50.0f, 18.0f, 1},   /* 0 */
    {"SG-8S SLUGGER", 0x4F749E2EE26F532Dull, 0x695BA4A2683B4CE3ull, 4.0f, 35.0f, 12.0f, 1},   /* 1 */
    {"R-2 AMENDMENT", 0x0F83639AB8C86165ull, 0xE829D44FB5653EC4ull, 14.0f, 75.0f, 35.0f, 1},   /* 2 */
    {"LAS-16 SICKLE", 0x8645F167B3C813A2ull, 0x6DB0C562C2BC10B3ull, 8.0f, 55.0f, 22.0f, 1},   /* 3 */
    {"RS-422 RAILGUN", 0x2E9D0BDC48B09E60ull, 0x7F37DB9B767844C2ull, 18.0f, 80.0f, 45.0f, 1},   /* 4 */
    {"FLAM-40 FLAMETHROWER", 0x39AB99895147A3BFull, 0x784671F2B3A4DA79ull, 1.5f, 18.0f, 9.0f, 1},   /* 5 */
    {"MG-206 HEAVY MACHINE GUN", 0x2152D5147B0AC418ull, 0x902C54AFB4ED396Full, 8.0f, 65.0f, 28.0f, 1},   /* 6 */
    {"LAS-99 QUASAR CANNON", 0x35A61296619CC47Eull, 0xCF1ACDE501CCFA1Bull, 20.0f, 80.0f, 45.0f, 0},   /* 7 */
    {"M-105 STALWART", 0xA6A735ACCB4A327Full, 0x8F295B4D04C3A06Cull, 6.0f, 55.0f, 22.0f, 1},   /* 8 */
    {"MG-43 MACHINE GUN", 0x11C27D3BABB38956ull, 0xC024A2E8AE639757ull, 8.0f, 60.0f, 26.0f, 1},   /* 9 */
    {"APW-1 ANTI-MATERIEL RIFLE", 0x89C5493E08CA4207ull, 0xEA6967F8565A2D76ull, 20.0f, 100.0f, 50.0f, 1},   /* 10 */
    {"LAS-98 LASER CANNON", 0xD54B9505C0F72873ull, 0xCF1ACDE501CCFA1Bull, 12.0f, 70.0f, 32.0f, 1},   /* 11 */
    {"AR-23 Liberator", 0x968211C0033DCE64ull, 0xDBD9381F9EA9788Full, 5.0f, 55.0f, 18.0f, 1},   /* 12 */
    {"GL-15 Evictor", 0x006E44327BB953FEull, 0xE566E3AAF90DB459ull, 5.0f, 55.0f, 18.0f, 1},   /* 13 */
    {"SG-8 Punisher", 0x41EAC4A03987FAA0ull, 0xE566E3AAF90DB459ull, 5.0f, 55.0f, 18.0f, 1},   /* 14 */
    {"SG-8F Punisher fire of liberty", 0xBCC2177439D231BEull, 0x0B831A7DD55E8736ull, 5.0f, 55.0f, 18.0f, 1},   /* 15 */
    {"SG-20 Halt", 0x4E310B1FE4C52B52ull, 0x522BE23400CC6086ull, 5.0f, 55.0f, 18.0f, 1},   /* 16 */
    {"SG-451 Cookout", 0xD323DE60855898ACull, 0x7AF5DF78217FD645ull, 5.0f, 55.0f, 18.0f, 1},   /* 17 */
    {"SG-8P Punisher Plasma", 0x05D8D8C073B9D502ull, 0xCA8D89F4FB0CE5EFull, 5.0f, 55.0f, 18.0f, 1},   /* 18 */
    {"SG-97 Sweeper", 0xDCD1C835407EF7BAull, 0x933148104D23A322ull, 5.0f, 55.0f, 18.0f, 1},   /* 19 */
    {"DBS-2 Double Freedom", 0x72170A55A1F37FF1ull, 0x793A472E127520D3ull, 5.0f, 55.0f, 18.0f, 1},   /* 20 */
    {"M90A Shotgun", 0x90DDC374F4E3D756ull, 0x44DD33AF0EF2B0D1ull, 5.0f, 55.0f, 18.0f, 1},   /* 21 */
    {"MP-98 Knight", 0x9571CA51F0DAF35Bull, 0x0601A2F91EC178A9ull, 5.0f, 55.0f, 18.0f, 1},   /* 22 */
    {"SMG/FLAM-34 Stoker", 0x8A307BD1811A5FE9ull, 0xA275324AE43DFD50ull, 1.0f, 12.0f, 6.0f, 1},   /* 23 */
    {"StA-11 SMG", 0x4BA41B6F9F405CC2ull, 0x9494C346E564D15Full, 5.0f, 55.0f, 18.0f, 1},   /* 24 */
    {"M7S SMG", 0xBE70EE0D8D44028Eull, 0xE0D35FE7CE80E3F0ull, 5.0f, 55.0f, 18.0f, 1},   /* 25 */
    {"SMG-32 Reprimand", 0x94BD931B5FB4EE95ull, 0x0EDAD8DDEC238BD9ull, 5.0f, 55.0f, 18.0f, 1},   /* 26 */
    {"SMG-203 Gallant", 0x186EA95DE7306B1Aull, 0x94EAEAFFD878DD6Dull, 5.0f, 55.0f, 18.0f, 1},   /* 27 */
    {"PLAS-39 Accelerator Rifle", 0x30061F91AF477F5Eull, 0x351506BB55187CF9ull, 5.0f, 55.0f, 18.0f, 1},   /* 28 */
    {"VG-70 Variable", 0xF992CE97577C8A7Full, 0x9CEED8AE1331D7BFull, 5.0f, 55.0f, 18.0f, 1},   /* 29 */
    {"ARC-12 Blitzer", 0x076DD5D4F4360204ull, 0x55938279F6EF8664ull, 5.0f, 55.0f, 18.0f, 0},   /* 30 */
    {"AR-23P Liberator Penetrator", 0x43CB1033961A2276ull, 0xDBD9381F9EA9788Full, 5.0f, 55.0f, 18.0f, 1},   /* 31 */
    {"AR-23C Liberator Concussive", 0xCF5F176E0E322BE1ull, 0xDBD9381F9EA9788Full, 5.0f, 55.0f, 18.0f, 1},   /* 32 */
    {"AR/GL-21 One-Two", 0xA955C4EA6F6D4203ull, 0x49F1972458F7CCECull, 5.0f, 55.0f, 18.0f, 1},   /* 33 */
    {"StA-52 Assault Rifle", 0xCDF28BE026BB7D84ull, 0x40F2A2CE5C20418Full, 5.0f, 55.0f, 18.0f, 1},   /* 34 */
    {"AR-32 Pacifier", 0xBC29613666DF696Bull, 0x82751A054BDFD075ull, 5.0f, 55.0f, 18.0f, 1},   /* 35 */
    {"AR-2 Coyote", 0x84354339522C932Dull, 0xEBC7888CF3886E91ull, 5.0f, 55.0f, 18.0f, 1},   /* 36 */
    {"MA5C Assault Rifle", 0x4DBD74F49C8FFC13ull, 0xFD3EEF9A0329B2C2ull, 5.0f, 55.0f, 18.0f, 1},   /* 37 */
    {"AR-23A Liberator Carbine", 0xA7EE1EBF58FCDF1Full, 0xC46CF24278594A7Dull, 5.0f, 55.0f, 18.0f, 1},   /* 38 */
    {"AR-61 Tenderizer", 0xCE063AA33D95A812ull, 0xD1968909EA085527ull, 5.0f, 55.0f, 18.0f, 1},   /* 39 */
    {"AR-11 Arbitrator", 0xA8A91EB54892B6B2ull, 0xF90A06C6E291692Dull, 5.0f, 55.0f, 18.0f, 1},   /* 40 */
    {"AR-59 Suppressor", 0x708EA298C82093D0ull, 0x4709331E1A3C3AC9ull, 5.0f, 55.0f, 18.0f, 1},   /* 41 */
    {"SG-225 Breaker", 0x46183B50961D1328ull, 0xC5A05D09369D0670ull, 5.0f, 55.0f, 18.0f, 1},   /* 42 */
    {"SG-225SP Breaker Spray&Pray", 0x5EBAEA70C0D060B9ull, 0xC5A05D09369D0670ull, 5.0f, 55.0f, 18.0f, 1},   /* 43 */
    {"SG-225IE Breaker Incendiary", 0xC12A34F375BD5A87ull, 0x2FE755E42B659F64ull, 5.0f, 55.0f, 18.0f, 1},   /* 44 */
    {"BR-14 Adjudicator", 0x5FECAB819F96A3E8ull, 0xA66D7CF238070CA7ull, 5.0f, 55.0f, 18.0f, 1},   /* 45 */
    {"R-2124 Constitution", 0x7B75E5132FFD4CA6ull, 0x68AA9A343AA4333Cull, 5.0f, 55.0f, 18.0f, 1},   /* 46 */
    {"CB-9 Exploding Crossbow", 0xF49227A0630A3F7Full, 0xBA40A2814D01BDA0ull, 5.0f, 55.0f, 18.0f, 1},   /* 47 */
    {"FLAM-66 Torcher", 0x4FB0F8C02F55C82Bull, 0x49FD919A67A5DB66ull, 1.0f, 12.0f, 6.0f, 1},   /* 48 */
    {"JAR-5 Dominator", 0x80F1A156D9FA1E36ull, 0x10A7605527187EF5ull, 5.0f, 55.0f, 18.0f, 1},   /* 49 */
    {"R-36 Eruptor", 0xB6AFF2195568767Full, 0xE0807831D6F456C8ull, 5.0f, 55.0f, 18.0f, 1},   /* 50 */
    {"LAS-5 Scythe", 0x27EE1ED8F6FB6356ull, 0x3A49B4448EAA94FEull, 5.0f, 55.0f, 18.0f, 1},   /* 51 */
    {"LAS-22 Shear", 0x7E3145A5BAA4B948ull, 0x487BCF38276EB725ull, 5.0f, 55.0f, 18.0f, 1},   /* 52 */
    {"LAS-17 Double-Edge Sickle", 0x295BEB26DC4F8FF1ull, 0x7F927F50FA6C50E8ull, 5.0f, 55.0f, 18.0f, 1},   /* 53 */
    {"LAS-13 Trident", 0x3C86E871923F3970ull, 0xF79B65E482594BEFull, 5.0f, 55.0f, 18.0f, 1},   /* 54 */
    {"LAS-12 Sai", 0xC85F576D5E086147ull, 0x28569B6C8C641298ull, 5.0f, 55.0f, 18.0f, 1},   /* 55 */
    {"R-6 Deadeye", 0xE6D932BE83729076ull, 0x03B4B7A46856CCB2ull, 5.0f, 55.0f, 18.0f, 1},   /* 56 */
    {"R-4 Hyena", 0xE5796355A8FD67E0ull, 0x2404FA21FE49C32Dull, 5.0f, 55.0f, 18.0f, 1},   /* 57 */
    {"R-72 Censor", 0xF0338468DCDB6A6Cull, 0x9974F498C67D5E20ull, 5.0f, 55.0f, 18.0f, 1},   /* 58 */
    {"R/40-K Hot-shot Marksman Rifle", 0x1ABBFF60D26BA391ull, 0x0CBB8FC14F7D3433ull, 5.0f, 55.0f, 18.0f, 1},   /* 59 */
    {"R-63 Diligence", 0x03E67A19B07C6523ull, 0x2404FA21FE49C32Dull, 5.0f, 55.0f, 18.0f, 1},   /* 60 */
    {"R-63CS Diligence Counter Sniper", 0x4C786785C79D44E7ull, 0x2404FA21FE49C32Dull, 18.0f, 90.0f, 42.0f, 1},   /* 61 */
    {"SMG-37 Defender", 0x4E4A613EB9BF5C24ull, 0xF230D2D2ADCC034Aull, 5.0f, 55.0f, 18.0f, 1},   /* 62 */
    {"SMG-72 Pummeler", 0x0807AEA5217E4767ull, 0x0827284B048BED82ull, 5.0f, 55.0f, 18.0f, 1},   /* 63 */
    {"PLAS-1 Scorcher", 0xEEA5E3CEF1E12C14ull, 0xC51F160470B34AE3ull, 5.0f, 55.0f, 18.0f, 1},   /* 64 */
    {"PLAS-101 Purifier", 0xFB3A19078694708Aull, 0xC51F160470B34AE3ull, 5.0f, 55.0f, 18.0f, 1},   /* 65 */
    {"CQC-20 Breaching Hammer", 0x5F3EC9BDA2BD8553ull, 0x39DDD2E6F131C873ull, 5.0f, 55.0f, 18.0f, 0},   /* 66 */
    {"CQC-72 Entrenchment Tool", 0xE85E623F93F96FB3ull, 0x49DE16E1343250E4ull, 5.0f, 55.0f, 18.0f, 0},   /* 67 */
    {"SG-88 Break-Action Shotgun", 0x52071F49263415E4ull, 0x31894C33C4ED1E2Aull, 5.0f, 55.0f, 18.0f, 1},   /* 68 */
    {"TACTICAL VIDEO CAMERA", 0x372481E910C05A76ull, 0xAAA4485C0B8A76EDull, 5.0f, 55.0f, 18.0f, 0},   /* 69 */
    {"CQC-9 Defoliation Tool", 0xBF4CFD2AEABFB5A4ull, 0xEEEBC5FD26FE0F40ull, 5.0f, 55.0f, 18.0f, 0},   /* 70 */
    {"CQC-1 One True Flag", 0xB0F1B354BA1D38D8ull, 0xC40E3B3FA79052ECull, 5.0f, 55.0f, 18.0f, 0},   /* 71 */
    {"RL-77 Airburst Rocket Launcher", 0x26E40437EA275296ull, 0xF7646E79610C124Dull, 5.0f, 55.0f, 18.0f, 1},   /* 72 */
    {"ARC-3 Arc Thrower", 0x96DE9CD50F7306E6ull, 0x2A9FB8F5D0576EAEull, 5.0f, 55.0f, 18.0f, 1},   /* 73 */
    {"AC-8 Autocannon", 0xA8CFFB316F0B5C5Full, 0x6AD7CC21015A5F85ull, 5.0f, 55.0f, 18.0f, 1},   /* 74 */
    {"GL-28 Belt-Fed Grenade Launcher", 0x88C2D09AD85A7C9Full, 0xF24CFA612428175Bull, 5.0f, 55.0f, 18.0f, 0},   /* 75 */
    {"TX-41 Sterilizer", 0x88F61AFFF48AC8A4ull, 0x750605CFC0173701ull, 1.0f, 12.0f, 6.0f, 1},   /* 76 */
    {"40-K Meltagun", 0x6CFCC7F8801A0266ull, 0xAE4F2E79B546847Cull, 5.0f, 55.0f, 18.0f, 1},   /* 77 */
    {"MGX-42 Bullet Storm", 0xB16C9D490AA59B77ull, 0xB75F652BED19144Aull, 5.0f, 55.0f, 18.0f, 1},   /* 78 */
    {"EAT-411 Leveller", 0x7617642765AC38C7ull, 0xFDE8230C79315087ull, 5.0f, 55.0f, 18.0f, 1},   /* 79 */
    {"EAT-700 Expendable Napalm", 0xB2B5E0D185605F9Eull, 0x5D68E55823ACD1BFull, 5.0f, 55.0f, 18.0f, 1},   /* 80 */
    {"FAF-14 Spear", 0x25AA2FD4643CF4EEull, 0x530BB611A14B6CE3ull, 5.0f, 55.0f, 18.0f, 1},   /* 81 */
    {"StA-X3 W.A.S.P. Launcher", 0xCC786F6491FE7E65ull, 0x5795E99A988D10B7ull, 5.0f, 55.0f, 18.0f, 1},   /* 82 */
    {"GL-21 Grenade Launcher", 0x02EECD0B1FA49630ull, 0x0089BBE3E284FCAAull, 5.0f, 55.0f, 18.0f, 1},   /* 83 */
    {"GL-52 De-Escalator", 0xFE3B29B2CFA63F9Bull, 0x4FEE9CC13C0B4CECull, 5.0f, 55.0f, 18.0f, 1},   /* 84 */
    {"S-11 Speargun", 0x3828E2051AA9E897ull, 0x70D708E5FD627493ull, 5.0f, 55.0f, 18.0f, 1},   /* 85 */
    {"B/FLAM-80 Cremator", 0x78A8185F63A70795ull, 0xDF16F5C644EDC2B1ull, 1.0f, 12.0f, 6.0f, 0},   /* 86 */
    {"MLS-4X Commando", 0x5990123D142B16CBull, 0xC0052E5B38E18C33ull, 5.0f, 55.0f, 18.0f, 1},   /* 87 */
    {"EAT-17 Expendable Anti-Tank", 0x80932FA0ED6901D3ull, 0xDE96CD7CC69628BCull, 5.0f, 55.0f, 18.0f, 1},   /* 88 */
    {"M-1000 Maxigun", 0x43A58CB89CFA197Cull, 0xB2C627B3BA7E0C0Aull, 5.0f, 55.0f, 18.0f, 0},   /* 89 */
    {"Solo Silo Targeting Remote", 0xFC13460592CA79AAull, 0x0000000000000000ull, 5.0f, 55.0f, 18.0f, 0},   /* 90 */
    {"PLAS-45 Epoch", 0xE8D5F49AD7780E54ull, 0xA7B23B55209766AEull, 5.0f, 55.0f, 18.0f, 1},   /* 91 */
    {"GR-8 Recoilless Rifle", 0x9F80D67A12A7E40Full, 0x6CA87637EAEB5923ull, 5.0f, 55.0f, 18.0f, 1},   /* 92 */
    {"CQC-19 Stun Lance", 0xE3B6AEDD07FCB464ull, 0x56AA04ADBBEEA69Full, 5.0f, 55.0f, 18.0f, 0},   /* 93 */
    {"P-92 Warrant", 0xCF8934FF6567A42Dull, 0x5D5C93EF05A46880ull, 5.0f, 55.0f, 18.0f, 1},   /* 94 */
    {"P-33 Missile Pistol", 0x14D5D4506056C7A4ull, 0x64C37A90C0D906DEull, 5.0f, 55.0f, 18.0f, 1},   /* 95 */
    {"P-2 Peacemaker", 0x05E4E5C2DB6E44A2ull, 0xBF2250DE0B17285Cull, 5.0f, 55.0f, 18.0f, 0},   /* 96 */
    {"P-11 Stim Pistol", 0xD6B1FB05B9109353ull, 0x2844DA91583DB0F4ull, 5.0f, 55.0f, 18.0f, 1},   /* 97 */
    {"CQC-2", 0xFCD8A6E67EAC635Aull, 0x3CFC68E6BF19F67Dull, 5.0f, 55.0f, 18.0f, 0},   /* 98 */
    {"CQC-30", 0x52CDBFBACA3CB397ull, 0xF3C65EAAB75F1FC2ull, 5.0f, 55.0f, 18.0f, 0},   /* 99 */
    {"CQC-5", 0x75816077C139C850ull, 0x1982853D15D996DAull, 5.0f, 55.0f, 18.0f, 0},   /* 100 */
    {"CQC-42", 0x792D5D2A340FD6E6ull, 0xF5014993C8402D87ull, 5.0f, 55.0f, 18.0f, 0},   /* 101 */
    {"SG-22 Bushwhacker", 0x2B28E17FFED05F7Cull, 0x2350348A9ACF49C4ull, 5.0f, 55.0f, 18.0f, 1},   /* 102 */
    {"P-19 Redeemer", 0x3575AABC5F1F9326ull, 0x99F20DF1C4CF885Aull, 5.0f, 55.0f, 18.0f, 0},   /* 103 */
    {"P-35 Re-educator", 0x0B882808C6F498E8ull, 0x1B006880AC88D1CDull, 5.0f, 55.0f, 18.0f, 1},   /* 104 */
    {"LAS-58", 0x416D053372C4E433ull, 0x82DCD83D81A385F3ull, 5.0f, 55.0f, 18.0f, 1},   /* 105 */
    {"P-72 Crisper", 0x3F92BA65EF65CCA9ull, 0x41CE78FE8F96BEBEull, 1.0f, 12.0f, 6.0f, 1},   /* 106 */
    {"GP-31 Grenade Pistol", 0x52E4334E6A128CAFull, 0xB29A2FA06FDD99D2ull, 5.0f, 55.0f, 18.0f, 0},   /* 107 */
    {"P-34 Breacher", 0xE91F569C2AD8AF01ull, 0xF3174EF31B118A55ull, 5.0f, 55.0f, 18.0f, 1},   /* 108 */
    {"LAS-7 Dagger", 0x7B06196E90154C88ull, 0x82DCD83D81A385F3ull, 5.0f, 55.0f, 18.0f, 1},   /* 109 */
    {"P-113 Verdict", 0x1A437158E1B8D2A1ull, 0xB47514AE19A494F0ull, 5.0f, 55.0f, 18.0f, 1},   /* 110 */
    {"P-69 Veto", 0xC780BCD79547DA0Full, 0x58038F21C4334481ull, 5.0f, 55.0f, 18.0f, 1},   /* 111 */
    {"GP-20 Ultimatum", 0x9EB160830321BFD6ull, 0xB779A2F9D0928E03ull, 5.0f, 55.0f, 18.0f, 1},   /* 112 */
    {"M6C/SOCOM Pistol", 0x4D58C77087B774C5ull, 0x2A5298E1C2F70C82ull, 5.0f, 55.0f, 18.0f, 1},   /* 113 */
    {"P/40-K Bolt Pistol", 0xDBB6C961C59FADC1ull, 0x9514615D563612F1ull, 5.0f, 55.0f, 18.0f, 1},   /* 114 */
    {"PLAS-15 Loyalist", 0xAA69A60D74A3EC54ull, 0x9EFFC1C882578BAFull, 5.0f, 55.0f, 18.0f, 1},   /* 115 */
    {"P-4 Senator", 0x8D3D52A3B2F19402ull, 0x94B554570B12C088ull, 5.0f, 55.0f, 18.0f, 1},   /* 116 */
    {"P-41 Ombudsman", 0xBDE1F2534280300Dull, 0x8C3B838D05731044ull, 5.0f, 55.0f, 18.0f, 1},   /* 117 */
    {"G-11 Caltrops", 0x2968DEBA6D6C2F09ull, 0x9B0E4447DF81F72Eull, 5.0f, 55.0f, 18.0f, 0},   /* 118 */
    {"G-142 Pyrotech", 0x03F31CAF3A7D8F4Eull, 0x1721EEE4581A9C54ull, 5.0f, 55.0f, 18.0f, 0},   /* 119 */
    {"SH-20 Ballistic Shield Backpack", 0x967ED15E0BAE363Bull, 0xFC1A5BF2F3FF15DFull, 5.0f, 55.0f, 18.0f, 0},   /* 120 */
};
#define GUNS ((int)(sizeof kGuns / sizeof kGuns[0]))
