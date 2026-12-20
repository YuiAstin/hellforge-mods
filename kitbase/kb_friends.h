/* kitbase friend list: who her blasts spare and what counts as an enemy.
 *
 * Code shared by the character kits. Source of truth: kitbase/ at the repo root. The copy in a kit's src/kitbase/ is
 * written by tools/kitbase_sync.py, so edit kitbase/, never the copy. See docs/kit-base.md.
 * Include after the C headers and the HellForge SDK headers. Everything is static and marked unused, so a kit only
 * pays for what it calls. */
#ifndef KB_FRIENDS_H
#define KB_FRIENDS_H

#include "kb_player.h"

/* Enemies seen spawning (entity and resource), for the kits' target searches */
#define FOES 1024
KB_VAR uint32_t g_foe[FOES];
KB_VAR uint64_t g_foeRes[FOES];
KB_VAR unsigned g_foeNext;
typedef struct Kind { uint64_t res; int foe; } Kind;
/* (Lemuen 0.1.13: 4096, not 256: every kind of thing that spawns takes a place, and a long session with many mods
 * filled 256; past a full table a new enemy kind read as no foe and a new friend as no friend. A full table now
 * answers without keeping) */
#define KB_KINDS 4096
KB_VAR Kind g_kinds[KB_KINDS];

/* Friends: what her blasts spare and what is never a target. Any exosuit and its parts (hers or not, piloted or empty,
 * still dropping), the arms she holds, the dog drones, sentries, SEAF and the Pelican. */
/* Helldiver- and Super Earth-faction units (HD2Runtime's entity catalogue, enemy_controls.lua: 0.2.20's log showed the
 * Hot Dog and Dog Breath drones taken for enemies), the exosuits and their parts (the Breakthrough's, Mech Probe) and
 * the Pelican; structures left out (her blasts still break those), but for the two with a turret that runs a
 * behaviour, which the enemy test would take for enemy turrets: the SAM site and the CCTV camera */
KB_VAR const uint64_t kFriends[] = {   /* + what friends mount (the catalogue's mount chains: the FRV's B/FLAM-80 Cremator flamer, the exosuits' arms) */
    0x019544309FAC4508ULL, 0x01FFBFA7671EDFADULL, 0x021EAECF4CA267DCULL, 0x03C74D93700C884DULL, 0x0736BEE2D6328726ULL,
    0x07ABC11F4596A788ULL, 0x0800B8C12FF96A8EULL, 0x0801B6B3C5D12EBCULL, 0x0807D288AD22601BULL, 0x085C1EDB038EC24EULL,
    0x08F6089289C83D22ULL, 0x09183066C4EBCE28ULL, 0x0A03761D50BA5121ULL, 0x0A60397B7409995EULL, 0x0AC9CDDBE8C64851ULL,
    0x0BCE5532D5D5E3EBULL, 0x0BD0F9D59048E9D1ULL, 0x0C8257D1C0255593ULL, 0x0DC7A18342B62BECULL, 0x0E8C2515261E0325ULL,
    0x0E977C49DB7604F9ULL, 0x0E9D35CD5C0217C2ULL, 0x0FD8B759412815DDULL, 0x11332832C10681BCULL, 0x12C8D71AC3897A5CULL,
    0x130574E0FFFE0058ULL, 0x14453B8FCB040099ULL, 0x16474112801385B6ULL, 0x17C5D12D8D5DEE2CULL, 0x1980D92B619FF5FEULL,
    0x1B3BCADABC7EF8D6ULL, 0x1B9AC59697006337ULL, 0x1D42A8677882F1CDULL, 0x1D5943301A29C940ULL, 0x1E592FE6DAED807FULL,
    0x1EAD9F7191BFC50AULL, 0x1FA1F596769225C2ULL, 0x20225DEE487C9F5FULL, 0x20AAFC3A504D2E5FULL, 0x23A60681DD4383ECULL,
    0x24510E7B16B5F7A5ULL, 0x25A2FD037B6ED25CULL, 0x263817187B7CE092ULL, 0x27BB558C893383CCULL, 0x27EE1ED8F6FB6356ULL,
    0x299C0D3DFD2F0994ULL, 0x29AE906EA485A7FAULL, 0x2AB2507588D54B8BULL, 0x2ADE442313B5B7B3ULL, 0x2B11C9E4980EC479ULL,
    0x2C66C201B2543D2CULL, 0x2D85BFE3D8717FE5ULL, 0x2EA01CB1676ACA29ULL, 0x2F67BF9C4F560C02ULL, 0x31400A6A3003E29CULL,
    0x31C4DD88C1450282ULL, 0x32C7063B4BCC4208ULL, 0x34DA42A01BDC971AULL, 0x35DBF54F016F3624ULL, 0x37079568DC86E9C6ULL,
    0x37BACD53809F3A77ULL, 0x37CDE43876BA26BBULL, 0x38ACA665AB1D872DULL, 0x397792815583DA29ULL, 0x3A061009AA31E9CBULL,
    0x3A50B58B0553056AULL, 0x3CAABAD4D5C09D33ULL, 0x3CB772E481DBE9F8ULL, 0x3D4970D1C4E640EEULL, 0x3E3A31261A124454ULL,
    0x3EC790806D0B0540ULL, 0x3F2C34C69CFC94B2ULL, 0x3F8734AEC15B82ADULL, 0x41436D438139F786ULL, 0x423FF97D57AB04F5ULL,
    0x439F9E65C18567DAULL, 0x444880F62CA7EAE8ULL, 0x44D72A2C4D5F0507ULL, 0x44FD108C1BA32019ULL, 0x4676BD9A16D3AC28ULL,
    0x46B9E3BE0AE9972EULL, 0x486522867199D7F3ULL, 0x491E961533AFFC15ULL, 0x4932CBF33CD47EF9ULL, 0x4ABCF54464695EFAULL,
    0x4B071633584E4594ULL, 0x4C63119F69165321ULL, 0x4C7E4680FF843A1BULL, 0x4CF9D9B3F6813F52ULL, 0x4D1C334D294DFA97ULL,
    0x4DF41F84668D07FBULL, 0x4E52F730432CDB1EULL, 0x4E69B56270226250ULL, 0x4F44BBCEA1AE0AFEULL, 0x5052EC6A928CCF1AULL,
    0x51A0812E3BCE2D74ULL, 0x526A3C003F2EA8DDULL, 0x52DCE8A110418742ULL, 0x5429EE4183CC2C2FULL, 0x548136F66F5C9B5CULL,
    0x54D86057F5DACFB9ULL, 0x56070F36CFFFA8A8ULL, 0x57F27CBD5B71B0CBULL, 0x5BEEC97F4C7F4AE9ULL, 0x5CA062D2FA1F76B9ULL,
    0x5CAF553BA7EA1429ULL, 0x5F41C4DCABE95421ULL, 0x5F9AEAC72B738298ULL, 0x60778A2CFFB6E47FULL, 0x61353DF120F27732ULL,
    0x61EFB2D6A167F285ULL, 0x6293CAF0559BACF6ULL, 0x6454186A40F772F0ULL, 0x65489809A8181B96ULL, 0x65CD4325BA23F3C6ULL,
    0x67AC082FF6D142F3ULL, 0x68A34D32A1025F04ULL, 0x694C059E2BAB805EULL, 0x6B22AE8E5F669D4FULL, 0x6B6E7FE1B931393CULL,
    0x6FB1E73E00A84329ULL, 0x72DB04413D4AB0F0ULL, 0x73B63D637973C7A4ULL, 0x73F8498BFFDCF415ULL, 0x74599E56F72F9D7EULL,
    0x74F33BD19068A439ULL, 0x75BE82ED8592A6B3ULL, 0x75F7E96AF7DCD303ULL, 0x776A8FD06099E43CULL, 0x77C52E494527AA8AULL,
    0x78DABC7344E50234ULL, 0x7956C174E9FAEFE0ULL, 0x79E4B3D2DA5E45E3ULL, 0x79EB2092EBE7CDDCULL, 0x7B0F8449CA9D2DA0ULL,
    0x7B2326F6FD9C8069ULL, 0x7FA006885812A756ULL, 0x7FF0FD4572F5996FULL, 0x820CC3BAFE962858ULL, 0x821D035AA47E3E75ULL,
    0x824B7E0C4C879EB5ULL, 0x8365609B35EF6672ULL, 0x840590F468D65A1BULL, 0x847A06CA8885C6ABULL, 0x84E683468C0BCA1AULL,
    0x85DCE14563448A5FULL, 0x8633FF89EF4F6788ULL, 0x87F46B6D12BB016AULL, 0x888EAAFD58C03C75ULL, 0x891ADA7D553B69DBULL,
    0x89CFD784797A7621ULL, 0x8A9E543022C18092ULL, 0x8AFF7F0793A5BCEDULL, 0x8CA4DFA795A473C8ULL, 0x8DB8B823889324F9ULL,
    0x92BCC263E751BD45ULL, 0x94C5114EBA59AA21ULL, 0x9579D47B23904246ULL, 0x96615499993B1E16ULL, 0x967ED15E0BAE363BULL,
    0x968211C0033DCE64ULL, 0x979E9BC6D48D1FC6ULL, 0x9872EEB31A5F88FDULL, 0x9B2140378640432EULL, 0x9B75217D8312DD67ULL,
    0x9CC8C7AE4CEDB109ULL, 0x9D4F7CB4EB34515DULL, 0x9D90F5CD1A00A353ULL, 0x9DE2C3A3C9A6353EULL, 0x9E83637BB077E782ULL,
    0xA00331F24DEEF2EEULL, 0xA0532C3616528CBFULL, 0xA0E691598F32932FULL, 0xA0FF2F9A0CA6992AULL, 0xA1BDB3A13E3633DDULL,
    0xA20683199DFC19E8ULL, 0xA32621E3BDE13379ULL, 0xA4E796F84801B40AULL, 0xA6A8273F408D0309ULL, 0xA6B6C68624AB47ECULL,
    0xA6DCC225E1263606ULL, 0xA8D4030E707A49B4ULL, 0xA970CBA66FBEAA11ULL, 0xA9982969137F3D77ULL, 0xAA4564F90CDBF5F1ULL,
    0xAE38F34B101315DDULL, 0xAF04113302F5621DULL, 0xB0C9FAF4AF8903F9ULL, 0xB2053A1838092F8BULL, 0xB3F6EC87073AAFECULL,
    0xB52BEAAE4F85C391ULL, 0xB56FA3F5510000ABULL, 0xB62620AE2CD89F49ULL, 0xB729A2BA153BCAEDULL, 0xB7791DA91F13488CULL,
    0xB9BAF571FC8F9959ULL, 0xBB3AFFFB572C3488ULL, 0xBBD57DF3E5B15ED8ULL, 0xBC650C081EAB0735ULL, 0xBCFC57848F206106ULL,
    0xBF32E12923A9A252ULL, 0xBF4167FD26917AB1ULL, 0xBFB5C88D557595D8ULL, 0xC18C1301580FA0C4ULL, 0xC2D449ECF7FACAB1ULL,
    0xC30B36E82086D814ULL, 0xC47287D738BE91C3ULL, 0xC57F85252B7D853BULL, 0xC6A87C428FD3C7A3ULL, 0xC734373E4B3E1DF7ULL,
    0xC87555EED1E9F092ULL, 0xC87AADA6F7B9DCDEULL, 0xCA4F3FC268F449D5ULL, 0xCA6E81E2B3E22B18ULL, 0xCC21C7FFD3EBEFB9ULL,
    0xCDCA29C351EA71D8ULL, 0xD00A26BA08786344ULL, 0xD23393AF036CC727ULL, 0xD25291CB6BBEAE8BULL, 0xD336BA1CAD16769FULL,
    0xD4D4EAE659BC671CULL, 0xD58AE6A04EDB10DEULL, 0xD7F32C2DF7934784ULL, 0xD87D04AACBC0269CULL, 0xD8E278355CF29EF4ULL,
    0xD9C51B722B223BC4ULL, 0xD9E5D03FF013187FULL, 0xDB6676E595797E8AULL, 0xDBB286AD7ED9DF96ULL, 0xDC0B7C25253A8255ULL,
    0xDDDB2910FF2B24E9ULL, 0xDDEE9646723E09D3ULL, 0xDE18775FA447A9BFULL, 0xDE6CD49631940A14ULL, 0xDE6F09BC8EAEBE27ULL,
    0xDF51FE8D62F294BEULL, 0xDFBB9A0D8FA27D85ULL, 0xE0E257B37526DBE3ULL, 0xE310DABABD5E36AFULL, 0xE44B691DC039A505ULL,
    0xE5F64DCC3BFE9DD1ULL, 0xE753849CDD977D10ULL, 0xE86BAA795FA4E457ULL, 0xE90F771A36FB441EULL, 0xE9CD1D0D118886AFULL,
    0xEA534432474985A0ULL, 0xEB91B90EEC279745ULL, 0xEB95609DCBAD53FEULL, 0xEBB32D4A2A4154B6ULL, 0xED13DDC480EC6910ULL,
    0xEE4C107B941AB7F4ULL, 0xEF6BDEED79DB2999ULL, 0xEF85D6CF58E31D70ULL, 0xF00C349422E8E320ULL, 0xF5C67AED5CB5ACA0ULL,
    0xF800D5F62789246CULL, 0xF88D61A8FE1E0766ULL, 0xF9D5219640D65EF9ULL, 0xFA75F8DCBFFBA877ULL, 0xFCE722B5EF57E4B6ULL,
    0xFDE262593307CA2FULL, 0xFF9878576A4C543BULL,
};
KB_FN int FriendTable(uint64_t res)
{
    size_t lo = 0, hi = sizeof kFriends / sizeof kFriends[0];
    while (lo < hi)
    {
        size_t mid = (lo + hi) / 2;
        if (kFriends[mid] == res) return 1;
        if (kFriends[mid] < res) lo = mid + 1; else hi = mid;
    }
    return 0;
}
/* a friend, or a copy a mod made of one (the incendiary FRV "Cremator" is a mod's copy of the FRV: 0.2.21's overwatch
 * took it for an enemy); the answers kept per resource */
KB_FN int FriendRes(uint64_t res)
{
    static uint64_t keys[KB_KINDS];
    static int8_t vals[KB_KINDS];
    if (!res) return 0;
    if (FriendTable(res)) return 1;
    unsigned h = (unsigned)(res ^ (res >> 33)) & (KB_KINDS - 1);
    for (unsigned i = 0; i <= KB_KINDS; i++)
    {
        unsigned k = (h + i) & (KB_KINDS - 1);
        int full = i == KB_KINDS;   /* no place left: answered, not kept */
        if (!full && keys[k] == res) return vals[k];
        if (!full && keys[k]) continue;
        uint64_t at = res;
        int friend_ = 0;
        for (int depth = 0; depth < 4 && !friend_; depth++)
        {
            uint64_t base = 0;
            HfContent c;
            for (uint32_t n = 0; n < 4096; n++)
            {
                memset(&c, 0, sizeof c);
                c.size = sizeof c;
                if (!hf->content(self, n, &c)) break;
                if (c.kind == HF_KIND_ENTITY && c.id == at) { base = c.base; break; }
            }
            if (!base || base == at) break;
            if (FriendTable(base)) { friend_ = 1; Log("a mod's copy %016llx of a friend (%016llx): spared and never a target", (unsigned long long)res, (unsigned long long)base); }
            at = base;
        }
        if (full) return friend_;
        vals[k] = (int8_t)friend_;   /* the answer before the key: a hit read on another thread never sees a key without it */
        keys[k] = res;
        return friend_;
    }
    return 0;
}
/* An enemy kind is no Helldiver and no friend, and one of three things. A unit that runs a behaviour, unless it only
 * has seats. A turret that runs a behaviour: a base's cannon, a tank's turret (sentries and emplacements are friends).
 * Or anything the AI keeps as an enemy and that has health: a War Strider's behaviour is not found by its resource. */
static int FoeKindOf(uint64_t res)
{
    uint32_t stride;
    if (hf->component_record("AvatarComponentData", res, &stride) || FriendRes(res)) return 0;
    int turret = hf->component_record("TurretComponentData", res, &stride) != 0;
    if (hf->component_record("BehaviorComponentData", res, &stride))
    {
        if (!turret && !hf->component_record("SeatCollectionComponentData", res, &stride)) return 1;
        if (turret) { static unsigned told; if (told++ < 16) Log("an enemy turret kind: %016llx", (unsigned long long)res); return 1; }
    }
    if (hf->component_record("AiEnemyComponentData", res, &stride) && hf->component_record("HealthComponentData", res, &stride))
    {
        static unsigned told; if (told++ < 16) Log("an enemy kind by the AI's record: %016llx", (unsigned long long)res);
        return 1;
    }
    return 0;
}
KB_FN int FoeKind(uint64_t res)
{
    if (!res || res == AVATAR) return 0;
    unsigned h = (unsigned)(res ^ (res >> 29)) & (KB_KINDS - 1);
    for (unsigned i = 0; i < KB_KINDS; i++)
    {
        Kind* k = &g_kinds[(h + i) & (KB_KINDS - 1)];
        if (k->res == res) return k->foe;
        if (!k->res)
        {
            k->foe = FoeKindOf(res);
            k->res = res;
            return k->foe;
        }
    }
    return FoeKindOf(res);   /* a full table: answered, not kept */
}
/* What enemies wear: entities of their own with health and no behaviour, so no enemy kind by the test above
 * (HellForge's entity mappings name them: the jump packs and the LMG backpack) */
KB_VAR const uint64_t kFoeGear[] = { 0x33B3E0CE8D179EECULL, 0x426B3DF007BE9F18ULL, 0xB940C889D77F8219ULL, 0xE2E62FDD39407FE3ULL };
/* An enemy, or what one wears or holds: a hit on a jump trooper's pack is a hit on an enemy. *of is the enemy itself
 * when its holder is known, the thing hit otherwise. */
KB_FN int FoeEntity(uint32_t e, uint64_t res, uint32_t* of)
{
    uint32_t by = 0;
    uint8_t d[24];
    if (of) *of = e;
    if (!e || !res || res == AVATAR) return 0;
    if (FoeKind(res)) return 1;
    if (FriendRes(res)) return 0;
    if (WielderOf(e, &by) && by && by != e && Descriptor(by, d) && FoeKind(Quad(d))) { if (of) *of = by; return 1; }
    for (size_t i = 0; i < sizeof kFoeGear / sizeof kFoeGear[0]; i++) if (kFoeGear[i] == res) return 1;
    return 0;
}
KB_FN void AddFoe(uint32_t entity, uint64_t res)
{
    uint32_t holder = 0; if (!entity || entity == atomic_load(&g_avatar) || res == AVATAR || (WielderOf(entity, &holder) && holder != entity && holder)) return;   /* nothing a Helldiver holds or wears */
    if (FriendRes(res)) return;   /* nor a friend (a SEAF trooper her shot hit: the kits' skills and the Sinveiler then fired at it) */
    int free_ = -1;
    for (int i = 0; i < FOES; i++)
    {
        if (g_foe[i] == entity) { g_foeRes[i] = res; return; }
        if (!g_foe[i] && free_ < 0) free_ = i;
    }
    unsigned slot = free_ >= 0 ? (unsigned)free_ : g_foeNext++ % FOES;
    g_foe[slot] = entity;
    g_foeRes[slot] = res;
}
KB_FN void DropFoe(uint32_t entity)
{
    for (int i = 0; i < FOES; i++) if (g_foe[i] == entity) g_foe[i] = 0;
}

#endif
