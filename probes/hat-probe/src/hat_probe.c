/* Hat Probe (yui.hat-probe): research for putting a model on the Helldiver's head. Yui's DUM cone hat.
 *
 * The hat is a unit of the mod's own package (hellforge-data.json, "yui/hat/dum": Yui's dum_hat.glb with a copy of
 * Stingray's standard material), spawned with the engine's WorldSpawnUnit once the local Helldiver is out, and placed
 * every frame on his head node (IdString32 "head", 0x8C5570C9; photomode.md lists it as node 90) with UnitSetLocalPose,
 * the way Koleda's car follows the FRV (models-world-notes.md). The head bone's axes are not known, so which of its axes
 * the hat stands along, its height above the node and a turn about that axis are set with keys and logged.
 *
 * Keys (in a mission, game window focused):
 *   Insert     the hat's up axis: the head's +Z, -Z, +X, -X, +Y, -Y
 *   PageUp/Dn  the hat 1 cm higher / lower along that axis
 *   Home       the hat on / off
 *   End        log the head's axes and the hat's place now
 * Settings and the head node's axes are logged when the hat goes on. Credit: the engine functions are HellForge's
 * mapping, called by address where the release does not name them, as Koleda does. */
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"

#define BUILD "25480438"
#define VERSION "0.2.2"
static const HfApi* hf;
static HfMod* self;
static uintptr_t game, exe;
static int g_ready;
static double g_now;
static unsigned g_lines;
#define Log(...) do { if (g_lines++ < 1500) hf->log(self, __VA_ARGS__); } while (0)

static uint32_t Word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t Quad(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static int AddressOk(uintptr_t a, size_t n) { return n && a >= 0x10000 && a < UINT64_C(0x7FFFFFFF0000) && n <= UINT64_C(0x7FFFFFFF0000) - a; }
static int ReadAt(uintptr_t a, void* out, size_t n) { return AddressOk(a, n) && hf->read(a, out, n) == 0; }
static uintptr_t Pointer(uintptr_t a) { uintptr_t v = 0; return ReadAt(a, &v, 8) && AddressOk(v, 1) ? v : 0; }
static int Lookup(uintptr_t at, uint32_t key, uint32_t limit, uint32_t* index)
{
    uint8_t h[20], row[8];
    if (!ReadAt(at, h, sizeof h)) return 0;
    uintptr_t entries = (uintptr_t)Quad(h);
    uint32_t n = Word(h + 8), empty = Word(h + 12), mult = Word(h + 16);
    if (!AddressOk(entries, 8) || !n || n > limit || (n & (n - 1)) || key == empty) return 0;
    for (unsigned i = 0; i < n && i < 128; i++)
    {
        if (!ReadAt(entries + 8u * ((key * mult + i) & (n - 1)), row, 8)) return 0;
        if (Word(row) == key) { *index = Word(row + 4); return *index != UINT32_MAX; }
        if (Word(row) == empty) return 0;
    }
    return 0;
}
static uint8_t* (*g_recordFn)(uint32_t entity);
static int g_recordSeen, g_recordAsks;
static uint32_t UnitOf(uint32_t entity)
{
    uint8_t out[24];
    if (!entity || entity == UINT32_MAX || entity == 0x7FFF) return 0;
    if (!g_recordFn)
    {
        uintptr_t root = Pointer(game + 0x346BF98);
        uint32_t index;
        if (root && Lookup(root + 0xF1AEB0, entity, 1048576, &index) && index < 262144 &&
            ReadAt(root + 0xF32F18 + 24u * index, out, 24) && Word(out + 8) == entity) { g_recordSeen = 1; return Word(out + 12); }
        if (g_recordSeen) return 0;
        if (g_recordAsks < 6 && hf->size >= offsetof(HfApi, function) + sizeof hf->function)
        {
            g_recordAsks++;
            g_recordFn = (uint8_t* (*)(uint32_t))hf->function(self, "EntityDescriptor");
        }
        if (!g_recordFn) return 0;
    }
    uint8_t* d = g_recordFn(entity);
    return d && ReadAt((uintptr_t)d, out, 24) && Word(out + 8) == entity ? Word(out + 12) : 0;
}
static int Focused(void)
{
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

/* ---- the engine ----------------------------------------------------------------------------------------------------- */
#define UNIT_TYPE 0xE0A48D0BE9A7453FULL      /* "unit" */
#define HAT_RES 0xEF07C02F68B366B4ULL        /* "yui/hat/dum" */
#define HEAD 0x8C5570C9u                      /* IdString32 "head" */
static HfFn_WorldSpawnUnit e_spawn;
static HfFn_MainWorld e_world;
static HfFn_UnitHasNode e_has;
static HfFn_UnitNode e_node;
static HfFn_UnitWorldPose e_wpose;
static HfFn_UnitSetLocalPose e_setPose;
static HfFn_UnitSetUnitVisibility e_vis;
static HfFn_WorldLinkUnitHandles e_link;
static HfFn_CanGetResource e_can;
static void* Fn(const char* name, uintptr_t rva, const char* code)
{
    void* f = (void*)hf->function(self, name);
    if (!f && exe && hf->code_matches(exe + rva, code)) f = (void*)(exe + rva);
    if (!f) Log("%s is not there (not mapped, and its code is not the reviewed one)", name);
    return f;
}
static int Resolve(void)
{
    e_spawn = (HfFn_WorldSpawnUnit)Fn("WorldSpawnUnit", 0x1A7E50, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 60 65 48 8B 04 25 58 00 00 00 49 8B E9");
    e_world = (HfFn_MainWorld)Fn("MainWorld", 0x317DE0, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 ?? ?? ?? ?? 33 C9 0F 57 C0 8B D1 8B D9 44 8B 98 90 05 00 00");
    e_vis = (HfFn_UnitSetUnitVisibility)Fn("UnitSetUnitVisibility", 0x205680, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F0 8B FA 8B D9 E8");
    e_has = (HfFn_UnitHasNode)Fn("UnitHasNode", 0x1FE590, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 33 C9 44 8B 40 10");
    e_node = (HfFn_UnitNode)Fn("UnitNode", 0x1FE5E0, "40 53 48 83 EC 20 8B DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B D0 33 C0 44");
    e_wpose = (HfFn_UnitWorldPose)Fn("UnitWorldPose", 0x1FD220, "40 53 48 83 EC 20 48 63 DA E8 ?? ?? ?? ?? 48 8B C8 4C 8B 00 41 FF 90 E8 00 00 00 48 8B CB 48 C1");
    e_setPose = (HfFn_UnitSetLocalPose)Fn("UnitSetLocalPose", 0x1FCAD0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8");
    e_link = (HfFn_WorldLinkUnitHandles)Fn("WorldLinkUnitHandles", 0x3361C0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B E9 41 8B D9 8B CA 41 8B F0 E8");
    e_can = (HfFn_CanGetResource)Fn("CanGetResource", 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D ?? ?? ?? ?? 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00");
    return e_spawn && e_world && e_vis && e_has && e_node && e_wpose && e_setPose && e_can;
}
static void Destroy(uint32_t handle)   /* the world table's destroy entry, as Portals and Koleda */
{
    typedef void (*DestroyFn)(void* world, uint32_t unit);
    uintptr_t api, table;
    DestroyFn destroy;
    void* world;
    if (!handle || !game || !(api = Pointer(game + 0x3326308)) || !(table = Pointer(api + 8)) ||
        !(destroy = (DestroyFn)Pointer(table + 0x60)) || !(world = (void*)Pointer(game + 0x346BFA0))) return;
    if (!hf->code_matches(game + 0x9DDA5F, "48 8b 05 a2 88 94 02 8b 16 48 8b 0d 31 e5 a8 02 4c 8b 40 08 41 ff 50 60")) return;
    destroy(world, handle);
}

/* ---- the DUM helmets: helmets of their own in the armory (0.2.0, 0.2.1) -----------------------------------------------
 * The way Super Earth Optical Arms adds its helmets (odinr's armor.c and seoa_game.c, read and followed): the B-01
 * Tactical helmet kit is copied whole (its row, bodies and pieces) under a new id into memory of ours, a longer copy of the
 * customization manager's kit pointer array (every game pointer in its place, ours after them) is handed to the game, and
 * the item catalogue gets a copy of B-01's helmet item under the new id, given to the local player once. Names and text
 * come from text entities of ours (keycard copies HellForge answers the texts of).
 * 0.2.1 (Yui: 0.2.0's helmet was in the armory but its cone was not, the cone being spawned by this mod in missions only):
 * the cone becomes one of the kit's own pieces, a unit the game puts on itself wherever the helmet is worn (the armory
 * too). The unit is "yui/hat/dum_head": the cone under a joint named "head", in the head bone's frame (its up is +x,
 * 0.14 m up), on the guess that the game drives an armor piece's joints by the character's joints of the same names.
 * Two kits test it at once:
 *   DUM-1 Fire Control (824AEB61): B-01's helmet piece AND the cone piece (a second piece in the same slot)
 *   DUM-0 Cone Only (5EEA5AEC): the cone piece in place of B-01's (the bare head under it)
 * Fire Solution gives exact coordinates with DUM-1 on. Nothing of the game's code is written; B-01's kit is never touched. */
#define SRC_KIT 0x261C4A52u            /* B-01 Tactical, its helmet kit (SEOA's spec) */
#define SRC_MIX 0x06DA9A4Bu            /* its catalogue item */
#define CONE_UNIT 0x7A4D6AEED966B58EULL /* "yui/hat/dum_head" */
#define B01_HELMET_UNIT 0xBC20D0B4EFFF128CULL
#define KIT_ROW 64u
#define KIT_ID 0u
#define KIT_NAME_UPPER 12u
#define KIT_NAME 16u
#define KIT_DESCRIPTION 20u
#define KIT_TYPE 40u
#define KIT_BODIES 48u
#define KIT_BODY_COUNT 56u
#define BODY_SIZE 24u
#define BODY_TYPE 0u
#define BODY_PIECES 8u
#define BODY_COUNT 16u
#define PIECE_SIZE 96u
#define PIECE_UNIT 0u
#define PIECE_SLOT 8u
#define PIECE_TYPE 12u
#define MAX_BODIES 8u
#define MAX_PIECES 64u
#define MAX_KITS 4096u
#define KIT_BLOCK (KIT_ROW + MAX_BODIES * BODY_SIZE + (MAX_PIECES + MAX_BODIES) * PIECE_SIZE)
/* CustomizationManager (hellforge_globals.h; SEOA seoa_game.c) */
#define CM_KITS 0x00u
#define CM_KIT_COUNT 0x08u
#define CM_ALLOCATOR 0x10u
#define CM_RECORD_COUNT 0x8E8u
#define CM_ENTITY_MAP 0x930u
#define CM_DESCRIPTORS 0x948u
#define CM_APPLIED 0x96Cu
#define CM_APPLIED_STRIDE 0x44u
#define CM_APPLIED_HELMET 4u
#define PM_COUNT 0x84u
#define PM_DESCRIPTORS 0xE8u
#define PM_PEERS 0x2C8u
#define PM_STRIDE 0x38u
#define LU_PEER 0xB398u

#define DUM_KIT 0x824AEB61u            /* thin hash of "yui/hat/dum_helmet" */
#define DUM0_KIT 0x5EEA5AECu           /* thin hash of "yui/hat/dum0_helmet" */
static const HfEntityDef kDumTexts = {
    .size = sizeof(HfEntityDef), .name = "yui/hat/dum_helmet_texts", .base = HF_ENTITY_KEYCARD,
    .title = "DUM-1 Fire Control",
    .designation = "A paper cone with DUM written down the front, worn over a B-01 helmet. Fire control reads it as a range-finder and "
                   "works out every stratagem's drift for you: your fire solution comes exact to the metre.",
    .description = "DUM-1 Fire Control"};
static atomic_int g_entitiesReady;

typedef struct
{
    uint32_t id;
    int replace;           /* 1: the cone in place of B-01's piece; 0: added as a second piece */
    const HfEntityDef* def;
    HfRef entity;
    uint8_t* row;          /* our kit row (with its bodies and pieces) */
    int in, off, texts, owned, issued;
} Kit;
/* 0.2.2 (Yui: 0.2.1's DUM-1 drew no cone and DUM-0 broke the Helldiver; HellForge refuses a B-01 copy with a mesh of
 * its own: "the model's main bone is bound rotated or scaled"): DUM-1 is B-01's helmet as it is (replace -1: no cone
 * piece), and this mod puts the cone on in missions while it is worn (0.1.6's linked cone, 0.14 m). DUM-0 is gone. */
static Kit g_kits[1] = {{DUM_KIT, -1, &kDumTexts}};
#define NKITS 1
static struct
{
    uint64_t* array;       /* the kit pointer array we handed the game */
    uint32_t count;        /* its length */
    int in, off;
    double next;
    uint32_t inserts;
} g_tab;

static uintptr_t Manager(void) { return (uintptr_t)hf_global_CustomizationManager(self); }

static void* Block(uintptr_t m, uint32_t size)   /* the manager's own allocator (the engine frees it as its own), else VirtualAlloc */
{
    typedef void* (*AllocFn)(void* allocator, uint64_t* out, uint64_t size, uint64_t align);
    uintptr_t allocator = Pointer(m + CM_ALLOCATOR), vtable = allocator ? Pointer(allocator) : 0, slot = vtable ? Pointer(vtable + 0x30) : 0;
    uintptr_t named = hf->function(self, "RegistryAllocate");
    if (named && slot == named)
    {
        uint64_t out[2] = {0, 0};
        ((AllocFn)named)((void*)allocator, out, size, 16);
        if (out[0]) { memset((void*)(uintptr_t)out[0], 0, size); return (void*)(uintptr_t)out[0]; }
    }
    return VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

static uintptr_t FindKit(uintptr_t kits, uint32_t count, uint32_t id, uint32_t* found)
{
    uintptr_t first = 0;
    *found = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t row = 0;
        uint32_t have = 0;
        if (!ReadAt(kits + 8u * i, &row, 8) || !row || !ReadAt((uintptr_t)row, &have, 4) || have != id) continue;
        if (!first) first = (uintptr_t)row;
        (*found)++;
    }
    return first;
}

/* B-01's helmet copied whole into `row` under the kit's id, then the cone piece: in place of B-01's helmet piece, or
 * after it in its body (a copy of it with the cone's unit) */
static int CloneKit(uintptr_t source, Kit* k)
{
    uint8_t* row = k->row;
    uint8_t* bodies = row + KIT_ROW;
    uint32_t nb = 0, total = 0, done = 0, coned = 0;
    uint64_t at = 0;
    if (!ReadAt(source, row, KIT_ROW)) return 0;
    memcpy(&nb, row + KIT_BODY_COUNT, 4);
    memcpy(&at, row + KIT_BODIES, 8);
    if (nb > MAX_BODIES || (nb && (!at || !ReadAt((uintptr_t)at, bodies, nb * BODY_SIZE)))) return 0;
    for (uint32_t b = 0; b < nb; b++) { uint32_t c; memcpy(&c, bodies + b * BODY_SIZE + BODY_COUNT, 4); if (c > MAX_PIECES) return 0; total += c; }
    if (total > MAX_PIECES) return 0;
    uint8_t* pieces = bodies + nb * BODY_SIZE;
    uint64_t p = nb ? (uint64_t)(uintptr_t)bodies : 0;
    memcpy(row + KIT_BODIES, &p, 8);
    for (uint32_t b = 0; b < nb; b++)
    {
        uint8_t* body = bodies + b * BODY_SIZE;
        uint32_t c, type;
        uint64_t from, to;
        memcpy(&c, body + BODY_COUNT, 4);
        memcpy(&type, body + BODY_TYPE, 4);
        memcpy(&from, body + BODY_PIECES, 8);
        if (c && (!from || !ReadAt((uintptr_t)from, pieces + done * PIECE_SIZE, c * PIECE_SIZE))) return 0;
        to = c ? (uint64_t)(uintptr_t)(pieces + done * PIECE_SIZE) : 0;
        memcpy(body + BODY_PIECES, &to, 8);
        for (uint32_t i = 0; i < c; i++)
        {
            uint8_t* pc = pieces + (done + i) * PIECE_SIZE;
            uint64_t unit;
            uint32_t slot, ptype;
            memcpy(&unit, pc + PIECE_UNIT, 8); memcpy(&slot, pc + PIECE_SLOT, 4); memcpy(&ptype, pc + PIECE_TYPE, 4);
            Log("DUM helmet %08x: B-01 body %u (type %u) piece %u: unit %016llx slot %u type %u", k->id, b, type, i, (unsigned long long)unit, slot, ptype);
        }
        if (c && k->replace >= 0)
        {
            uint64_t cone = CONE_UNIT;
            if (k->replace) memcpy(pieces + done * PIECE_SIZE + PIECE_UNIT, &cone, 8);
            else
            {
                /* the cone as one more piece of this body: the body's pieces are moved up so its own follow them */
                memmove(pieces + (done + c + 1) * PIECE_SIZE, pieces + (done + c) * PIECE_SIZE, (size_t)(total - done - c) * PIECE_SIZE);
                memcpy(pieces + (done + c) * PIECE_SIZE, pieces + done * PIECE_SIZE, PIECE_SIZE);
                memcpy(pieces + (done + c) * PIECE_SIZE + PIECE_UNIT, &cone, 8);
                c++; total++;
                memcpy(body + BODY_COUNT, &c, 4);
            }
            coned++;
        }
        done += c;
    }
    memcpy(row + KIT_ID, &k->id, 4);
    Log("DUM helmet %08x: B-01's helmet kit copied (%u bodies, %u pieces)%s", k->id, nb, total,
        k->replace < 0 ? "; the cone is put on by this mod in missions" : k->replace ? ", the cone in place of B-01's piece" : ", the cone added");
    return k->replace < 0 || coned > 0;
}

static void TextsIn(Kit* k)
{
    if (k->texts || !k->row || !atomic_load(&g_entitiesReady) || !k->entity) return;
    typedef uint8_t* (*EncFn)(uint64_t entity);
    EncFn fn = (EncFn)hf->function(self, "EncyclopediaRecord");
    uint8_t* mine = fn ? fn(k->entity) : NULL;
    uint8_t* base = fn ? fn(HF_ENTITY_KEYCARD) : NULL;
    uint32_t t = 0, u = 0, d = 0;
    k->texts = 1;
    if (!mine || mine == base || !ReadAt((uintptr_t)mine, &t, 4) || !ReadAt((uintptr_t)mine + 8, &u, 4) || !ReadAt((uintptr_t)mine + 0x24, &d, 4) || !t)
    { Log("DUM helmet %08x: our texts are not readable: it keeps B-01's name", k->id); return; }
    memcpy(k->row + KIT_NAME, &t, 4);
    memcpy(k->row + KIT_NAME_UPPER, &u, 4);
    if (d) memcpy(k->row + KIT_DESCRIPTION, &d, 4);
    Log("DUM helmet %08x: its name and text are ours", k->id);
}

static int InsertKits(uintptr_t m)
{
    uint64_t kits = 0;
    uint32_t count = 0, found = 0, type = 0, add = 0;
    if (!ReadAt(m + CM_KITS, &kits, 8) || !ReadAt(m + CM_KIT_COUNT, &count, 4) || !kits || count < 300 || count > MAX_KITS) return 0;   /* not whole yet */
    uintptr_t src = FindKit((uintptr_t)kits, count, SRC_KIT, &found);
    if (!src || found != 1 || !ReadAt(src + KIT_TYPE, &type, 4) || type != 1) return 0;   /* B-01's helmet not there (once) yet */
    Kit* go[NKITS];
    for (int i = 0; i < NKITS; i++)
    {
        Kit* k = &g_kits[i];
        if (k->off) continue;
        if (FindKit((uintptr_t)kits, count, k->id, &found) && found)
        {
            if (!k->row || FindKit((uintptr_t)kits, count, k->id, &found) != (uintptr_t)k->row)
            { Log("DUM helmet %08x: that id is in the kit table already: another mod's? not added", k->id); k->off = 1; }
            continue;
        }
        if (!k->row)
        {
            k->row = (uint8_t*)Block(m, KIT_BLOCK);
            if (!k->row || !CloneKit(src, k)) { Log("DUM helmet %08x: B-01's helmet kit could not be copied", k->id); k->off = 1; continue; }
            TextsIn(k);
        }
        go[add++] = k;
    }
    if (!add) return 0;
    uint64_t* array = (uint64_t*)Block(m, 8u * (count + add));
    if (!array || !ReadAt((uintptr_t)kits, array, 8u * count)) { Log("DUM helmet: no room for the kit array"); g_tab.off = 1; return 0; }
    for (uint32_t i = 0; i < add; i++) array[count + i] = (uint64_t)(uintptr_t)go[i]->row;
    uint64_t now = 0;
    uint32_t nowCount = 0;
    if (!ReadAt(m + CM_KITS, &now, 8) || !ReadAt(m + CM_KIT_COUNT, &nowCount, 4) || now != kits || nowCount != count) return 0;
    uint64_t ptr = (uint64_t)(uintptr_t)array;
    uint32_t n = count + add;
    if (hf->write(m + CM_KITS, &ptr, 8) || hf->write(m + CM_KIT_COUNT, &n, 4)) { Log("DUM helmet: the kit table is not writable"); g_tab.off = 1; return 0; }
    g_tab.array = array;
    g_tab.count = n;
    g_tab.in = 1;
    g_tab.inserts++;
    for (uint32_t i = 0; i < add; i++) go[i]->in = 1;
    Log("DUM helmet: %u kit(s) in the kit table (now %u rows, insert %u)", add, n, g_tab.inserts);
    return 1;
}

/* ---- the item catalogue (SEOA seoa_game.c; HellForge's ownership.c): the moved place or the game's own ------------- */
typedef struct { uint32_t count, records, index, starts, catalogue, inventory, items; } CatPlace;
#define CAT(at, n) {(at), (at) + 4u, (at) + 4u + 0xB8u * (n), (at) + 4u + 0xB8u * (n) + 0x18u * (n), \
    (at) + 4u + 0xB8u * (n) + 0x18u * (n) + 0x60u + 4u + 4u * (n), (at) + 4u + 0xB8u * (n) + 0x18u * (n) + 0x60u + 4u + 4u * (n) + 4u, (n)}
static const CatPlace kCatMoved = CAT(0x4DA2DF0u, 40960u), kCatGame = CAT(0x1CE0u, 4096u);
static int CatLoaded(uintptr_t p, const CatPlace* L)
{
    uint32_t c = 0, s1 = 0, s2 = 0;
    return ReadAt(p + L->count, &c, 4) && ReadAt(p + L->catalogue, &s1, 4) && ReadAt(p + L->inventory, &s2, 4) && c && c <= L->items && s1 == 2 && s2 == 2;
}
static const CatPlace* CatWhere(uintptr_t p)
{
    int a = p && CatLoaded(p, &kCatMoved), b = p && CatLoaded(p, &kCatGame);
    return a && !b ? &kCatMoved : b && !a ? &kCatGame : NULL;
}
static uintptr_t CatRecord(uintptr_t p, const CatPlace* L, uint32_t mix, uint32_t item)
{
    uint32_t count = 0, e[3], ids[2];
    if (!ReadAt(p + L->count, &count, 4) || count > L->items) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        if (!ReadAt(p + L->index + 24u * i, e, sizeof e)) return 0;
        if ((!mix || e[1] == mix) && (!item || e[2] == item))
        {
            uintptr_t r = e[0] < count ? p + L->records + 0xB8u * e[0] : 0;
            return r && ReadAt(r + 4, ids, 8) && ids[0] == e[1] && ids[1] == e[2] ? r : 0;
        }
    }
    return 0;
}
static int CatOwned(uintptr_t p, const CatPlace* L, uint32_t id)
{
    uintptr_t r = CatRecord(p, L, id, 0);
    uint32_t state = 0;
    return r && ReadAt(r + 0x14, &state, 4) && (state == 2 || state == 4);
}
static void Catalogue(Kit* k)
{
    if (k->owned || k->issued >= 2) return;
    uintptr_t p = (uintptr_t)hf_global_Progression(self);
    const CatPlace* L = CatWhere(p);
    if (!L) return;   /* not loaded yet (the login) */
    if (CatOwned(p, L, k->id)) { k->owned = 1; Log("DUM helmet %08x: in the armory (owned)", k->id); return; }
    typedef uint64_t (*AddFn)(uint64_t, uint32_t, uint32_t, uint32_t, int32_t, uint8_t, const void*, uint32_t, const void*, uint32_t, const uint32_t*, uint32_t,
        const uint32_t*, uint32_t, uint32_t, uint32_t);
    typedef void (*SortFn)(void);
    typedef void (*OwnFn)(void*, uint32_t, uint32_t, uint32_t, const uint8_t*, int32_t);
    AddFn add = (AddFn)hf->function(self, "CatalogueAddItem");
    SortFn sort = (SortFn)hf->function(self, "CatalogueSort");
    OwnFn own = (OwnFn)hf->function(self, "AddItemAmount");
    k->issued++;
    if (!add || !sort || !own) { Log("DUM helmet: the catalogue functions are not handed out: not in the armory"); k->issued = 2; return; }
    if (!CatRecord(p, L, k->id, 0))
    {
        uint8_t s[0xB8], buy[0x30], sell[0x30];
        uint32_t dw[4], req[8], cnt, cat, cap;
        int32_t field;
        uintptr_t from = CatRecord(p, L, SRC_MIX, SRC_KIT);
        if (!from || !ReadAt(from, s, sizeof s)) { Log("DUM helmet: B-01's helmet item is not in the catalogue: not in the armory"); k->issued = 2; return; }
        memcpy(&field, s + 0x10, 4); memcpy(buy, s + 0x1C, sizeof buy); memcpy(sell, s + 0x4C, sizeof sell); memcpy(dw, s + 0x7C, sizeof dw);
        memcpy(&cnt, s + 0x8C, 4); memcpy(req, s + 0x90, sizeof req); memcpy(&cat, s + 0x0C, 4); memcpy(&cap, s + 0x18, 4);
        add(0, k->id, k->id, 0, field, s[0xB4], buy, 4, sell, 4, dw, 4, req, cnt <= 8 ? cnt : 8, cat, cap);
        static const uint8_t zero[96];
        if (hf->write(p + L->starts, zero, sizeof zero)) { Log("DUM helmet: the catalogue's category starts are not writable"); k->issued = 2; return; }
        sort();
        if (!CatRecord(p, L, k->id, k->id)) { Log("DUM helmet %08x: the item did not appear in the catalogue", k->id); k->issued = 2; return; }
        Log("DUM helmet %08x: catalogue item added (a copy of B-01's helmet item)", k->id);
    }
    own((void*)p, k->id, 1, 0, NULL, 0);
    k->owned = CatOwned(p, L, k->id);
    Log("DUM helmet %08x: given to you: %s", k->id, k->owned ? "in the armory" : "does NOT read as owned");
}

/* the helmet kit this machine's player wears (the manager's record for its entity; SEOA's LocalApplied), 0 none */
static uint32_t WornHelmet(void)
{
    uintptr_t m = Manager(), players = (uintptr_t)hf_global_PlayerManager(self), user = (uintptr_t)hf_global_LocalUser(self);
    uint64_t peer = 0, slots = 0, desc = 0;
    uint32_t count = 0, entity = 0, cap = 0, empty = 0, mult = 0, records = 0, at = UINT32_MAX, carried = 0, helmet = 0;
    if (!m || !players || !user || !ReadAt(user + LU_PEER, &peer, 8) || !ReadAt(players + PM_COUNT, &count, 4) || count > 4) return 0;
    for (uint32_t s = 0; s < count && !entity; s++)
    {
        uint64_t p = 0, d = 0;
        if (ReadAt(players + PM_PEERS + s * PM_STRIDE, &p, 8) && p == peer && ReadAt(players + PM_DESCRIPTORS + s * 8u, &d, 8) && d) ReadAt((uintptr_t)d + 8, &entity, 4);
    }
    if (!entity || !ReadAt(m + CM_ENTITY_MAP, &slots, 8) || !ReadAt(m + CM_ENTITY_MAP + 8, &cap, 4) || !ReadAt(m + CM_ENTITY_MAP + 12, &empty, 4) ||
        !ReadAt(m + CM_ENTITY_MAP + 16, &mult, 4) || !slots || !cap || cap > 64 || cap % 2 || !ReadAt(m + CM_RECORD_COUNT, &records, 4)) return 0;
    for (uint32_t probe = 0, start = entity * mult; probe < cap; probe++)
    {
        uint32_t e[2];
        if (!ReadAt((uintptr_t)slots + ((start + probe) % cap) * 8u, e, 8)) return 0;
        if (e[0] == entity) { at = e[1]; break; }
        if (e[0] == empty) break;
    }
    if (at >= records || at >= 4 || !ReadAt(m + CM_DESCRIPTORS + at * 8u, &desc, 8) || !desc || !ReadAt((uintptr_t)desc + 8, &carried, 4) || carried != entity) return 0;
    return ReadAt(m + CM_APPLIED + at * CM_APPLIED_STRIDE + CM_APPLIED_HELMET, &helmet, 4) ? helmet : 0;
}

static uint32_t g_wornKit;
static void Helmet(void)
{
    if (g_tab.off) return;
    if (g_now < g_tab.next) return;
    g_tab.next = g_now + (g_tab.in ? 0.5 : 0.1);
    uintptr_t m = Manager();
    if (!m) return;
    if (g_tab.in)
    {
        uint64_t kits = 0;
        uint32_t count = 0, found = 0;
        int lost = 0;
        if (ReadAt(m + CM_KITS, &kits, 8) && ReadAt(m + CM_KIT_COUNT, &count, 4) && count <= MAX_KITS &&
            !(kits == (uint64_t)(uintptr_t)g_tab.array && count == g_tab.count))
            for (int i = 0; i < NKITS; i++)
                if (g_kits[i].in && FindKit((uintptr_t)kits, count, g_kits[i].id, &found) != (uintptr_t)g_kits[i].row) { g_kits[i].in = 0; lost = 1; }
        if (lost)
        {
            Log("DUM helmet: the kit table changed (%u rows) without ours: in again", count);
            g_tab.in = 0;
            if (g_tab.inserts >= 20) { Log("DUM helmet: put in 20 times: not again this session"); g_tab.off = 1; return; }
        }
    }
    if (!g_tab.in) InsertKits(m);
    for (int i = 0; i < NKITS; i++) { TextsIn(&g_kits[i]); if (g_kits[i].in) Catalogue(&g_kits[i]); }
    uint32_t worn = g_tab.in ? WornHelmet() : 0;
    if (worn != g_wornKit)
    {
        g_wornKit = worn;
        Log("helmet worn: %08x%s", worn, worn == DUM_KIT ? " (DUM-1 Fire Control)" : worn == DUM0_KIT ? " (DUM-0 Cone Only)" : "");
    }
}
static void EntitiesReady(HfMod* mod, HfEvent event, void* user) { atomic_store(&g_entitiesReady, 1); }


/* ---- the hat -------------------------------------------------------------------------------------------------------- */
static atomic_uint g_avatar;
static void OnLand(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)info;
    if (p->local && p->entity) atomic_store(&g_avatar, p->entity);
}
static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)info;
    if (w->avatar) atomic_store(&g_avatar, w->avatar);
}
static int s_on = 1, s_axis = 0;   /* 0.2.2: the spawned cone again, while DUM-1 is worn (Home: off/on) */
/* 0.1.3: always +Z (0.1.0: the head's +Z is its up); Insert now picks linked or followed */
static int s_follow;
static float s_lift = 0.14f;       /* 0.1.6: metres above the head node along its up (x); fits: Null Cipher helm on brawny 0.15, default helm on lean 0.13 */
static int g_linked;
static const char* const kAxis[6] = {"+Z", "-Z", "+X", "-X", "+Y", "-Y"};
static uint32_t g_hat, g_wearer, g_headNode;
static int g_tries;
static double g_onAt = -1;   /* 0.1.3: when the hat went on, for a log a second later */

/* the hat's pose from the head's world matrix (rows: x, y, z axes, position): the hat's own z (its up, after HellForge's
 * import of the glb's y-up) along the chosen head axis, its x and y the head's other two */
static void HatPose(const float* h, float out[16])
{
    /* 0.1.4 (0.1.3's log and Yui's screenshot): the head node's UP is its x row (world z 0.97-1.00 standing), its z is
     * sideways; so the hat's rows are the head's y, z, x, and the lift is along the head's x */
    float m[16] = {h[4], h[5], h[6], 0, h[8], h[9], h[10], 0, h[0], h[1], h[2], 0,
                   h[12] + h[0] * s_lift, h[13] + h[1] * s_lift, h[14] + h[2] * s_lift, 1};
    memcpy(out, m, sizeof m);
}
static void SetPose(uint32_t unit, const float m[16])   /* the engine's local pose: 3x3, position at +9, scale at +12 */
{
    float l[16] = {m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10], m[12], m[13], m[14], 1, 1, 1, 0};
    e_setPose(unit, 0, l);
}
static void LinkPose(void)
{
    float l[16] = {0, 1, 0, 0, 0, 1, 1, 0, 0, s_lift, 0, 0, 1, 1, 1, 0};   /* 0.1.4: rows y, z, x of the head; lifted along its x (its up) */
    if (g_hat) e_setPose(g_hat, 0, l);
}
static void HatOff(const char* why)
{
    if (g_hat) { Destroy(g_hat); Log("the hat off (%s)", why); }
    g_hat = 0; g_wearer = 0;
}
static void LogAxes(const char* why)
{
    const float* h = g_wearer ? e_wpose(g_wearer, (int32_t)g_headNode) : NULL;
    if (!h) return;
    Log("%s: head node %u at %.2f %.2f %.2f; its x %.2f %.2f %.2f, y %.2f %.2f %.2f, z %.2f %.2f %.2f; the hat along %s, %.2f m up", why, g_headNode,
        (double)h[12], (double)h[13], (double)h[14], (double)h[0], (double)h[1], (double)h[2], (double)h[4], (double)h[5], (double)h[6],
        (double)h[8], (double)h[9], (double)h[10], kAxis[s_axis], (double)s_lift);
    /* 0.1.2 (Yui: HD2 has two body types): the head node's height above the unit's root, along the root's up (z);
     * the two bodies should give two different numbers when standing still, so the fits can be told apart */
    const float* hp = g_hat ? e_wpose(g_hat, 0) : NULL;
    if (hp)
    {
        float o[3] = {hp[12] - h[12], hp[13] - h[13], hp[14] - h[14]};
        Log("%s: HAT from the head node along the head's x %.3f, y %.3f, z %.3f m (should be %.2f, 0, 0); the hat's up %.2f %.2f %.2f, the head's up (x) %.2f %.2f %.2f",
            why, (double)(o[0] * h[0] + o[1] * h[1] + o[2] * h[2]), (double)(o[0] * h[4] + o[1] * h[5] + o[2] * h[6]),
            (double)(o[0] * h[8] + o[1] * h[9] + o[2] * h[10]), (double)s_lift, (double)hp[8], (double)hp[9], (double)hp[10],
            (double)h[0], (double)h[1], (double)h[2]);
    }
    const float* r = e_wpose(g_wearer, 0);
    if (!r) return;
    float d[3] = {h[12] - r[12], h[13] - r[13], h[14] - r[14]};
    float px = d[0] * r[0] + d[1] * r[1] + d[2] * r[2], py = d[0] * r[4] + d[1] * r[5] + d[2] * r[6], pz = d[0] * r[8] + d[1] * r[9] + d[2] * r[10];
    Log("%s: BODY head node from the root along the root's x %.3f, y %.3f, z %.3f m (straight-line %.3f m; root at %.2f %.2f %.2f, its z %.2f %.2f %.2f); stand still for a clean number; hat %.2f m up",
        why, (double)px, (double)py, (double)pz, (double)sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]),
        (double)r[12], (double)r[13], (double)r[14], (double)r[8], (double)r[9], (double)r[10], (double)s_lift);
}
static void HatOn(uint32_t unit)
{
    if (g_tries >= 30) return;
    g_tries++;
    if (!(e_can(UNIT_TYPE, HAT_RES) & 1)) { if (g_tries == 1 || g_tries == 30) Log("yui/hat/dum is not loaded (try %d)", g_tries); return; }
    if (!e_has(unit, HEAD)) { Log("the Helldiver's unit %08x has no head node", unit); g_tries = 30; return; }
    void* world = e_world();
    const float* h = world ? e_wpose(unit, (int32_t)e_node(unit, HEAD)) : NULL;
    if (!h) return;
    float m[16];
    g_headNode = e_node(unit, HEAD);
    HatPose(h, m);
    uint64_t res = HAT_RES, name = 0;
    void* u = e_spawn(world, &res, &name, m, 0, 0, 1, 0);
    uint32_t hh = 0;
    if (!u || !ReadAt((uintptr_t)u + 8, &hh, 4) || !hh) { Log("the hat did not spawn"); g_tries = 30; return; }
    g_hat = hh; g_wearer = unit;
    e_vis(g_hat, 1, 1);
    /* 0.1.1 (Yui: it lags behind the head while running): linked to the head node, so the engine carries it with the
     * bone; its own pose is then local to the head: no turn (0.1.0's +Z stood it upright, as Yui saw), lifted along
     * the head's z (which PageUp/PageDown moved up and down in 0.1.0) */
    g_linked = 0;
    if (e_link && !s_follow)
    {
        e_link(world, g_hat, 0, unit, g_headNode);
        g_linked = 1;
        LinkPose();
    }
    Log("the hat on: unit %08x on the Helldiver %08x's head (node %u), %s", g_hat, unit, g_headNode, g_linked ? "linked to it" : "following it each frame");
    LogAxes("the hat on");
    g_onAt = g_now;
}
static int g_inMission;
static int g_refitReset;
static void Tick(HfMod* mod, float dt, void* user)
{
    static int prev[5];
    g_now += dt > 0 && dt < 1 ? dt : 0;
    if (g_ready != 1) return;
    Helmet();
    int m = hf->game_state(self) == HF_STATE_MISSION;
    if (m != g_inMission) { g_inMission = m; g_refitReset = 1; g_hat = 0; g_wearer = 0; g_tries = 0; Log(m ? "mission start" : "mission end"); }
    if (!m) return;
    int f = Focused();
    int k[5] = {f && (GetAsyncKeyState(VK_INSERT) & 0x8000), f && (GetAsyncKeyState(VK_PRIOR) & 0x8000), f && (GetAsyncKeyState(VK_NEXT) & 0x8000),
                f && (GetAsyncKeyState(VK_HOME) & 0x8000), f && (GetAsyncKeyState(VK_END) & 0x8000)};
    if (k[0] && !prev[0]) { s_follow = !s_follow; Log("Insert: the hat %s", s_follow ? "followed each frame (not linked)" : "linked to the head"); HatOff("Insert"); g_tries = 0; }
    if (k[1] && !prev[1]) { s_lift += 0.01f; Log("PageUp: %.2f m up", (double)s_lift); if (g_linked) LinkPose(); }
    if (k[2] && !prev[2]) { s_lift -= 0.01f; Log("PageDown: %.2f m up", (double)s_lift); if (g_linked) LinkPose(); }
    if (k[3] && !prev[3]) { s_on = !s_on; if (!s_on) HatOff("Home"); else { g_tries = 0; Log("Home: the hat on"); } }
    if (k[4] && !prev[4]) LogAxes("End");
    if (g_onAt >= 0 && g_now - g_onAt > 1.0) { g_onAt = -1; LogAxes("a second after the hat went on"); }
    memcpy(prev, k, sizeof prev);
    uint32_t unit = UnitOf(atomic_load(&g_avatar));
    if (g_hat && unit != g_wearer) HatOff(unit ? "a new Helldiver" : "the Helldiver is gone");
    /* 0.2.0: the cone only while the DUM helmet is worn */
    if (g_hat && g_wornKit != DUM_KIT) HatOff("DUM-1 is not worn");
    if (!s_on || !unit || g_wornKit != DUM_KIT) return;
    if (!g_hat) { HatOn(unit); return; }
    /* 0.1.3 (Yui: 0.1.2's linked hat sat in the head and PageUp did nothing): the engine seems to reset the linked
     * unit's local pose, so the lift is put back every frame */
    if (g_linked)
    {
        LinkPose();
        /* 0.1.6 (Yui: on the 2nd mission the hat was gone until Home; the log had it 354 m from the head a second after
         * it went on): if the linked hat is ever over 1 m from the head, it is put on again (5 times a mission at most) */
        static double nextCheck;
        static int refits;
        if (g_refitReset) { g_refitReset = 0; refits = 0; }
        if (g_now >= nextCheck)
        {
            nextCheck = g_now + 0.5;
            const float* hp = e_wpose(g_hat, 0);
            const float* hd = e_wpose(unit, (int32_t)g_headNode);
            if (hp && hd)
            {
                float d[3] = {hp[12] - hd[12], hp[13] - hd[13], hp[14] - hd[14]};
                float dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (dist > 1.0f && refits < 5)
                {
                    refits++;
                    Log("the hat came off the head (%.1f m away): putting it on again (%d)", (double)dist, refits);
                    HatOff("came off");
                    g_tries = 0;
                }
            }
        }
        return;
    }
    const float* h = e_wpose(unit, (int32_t)g_headNode);
    if (!h) return;
    float pose[16];
    HatPose(h, pose);
    SetPose(g_hat, pose);
}
static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    size_t gs = 0, xs = 0;
    game = hf->module_base("game.dll", &gs);
    exe = hf->module_base("helldivers2.exe", &xs);
    if (!game || !exe || gs != 74727424u || xs != 60719104u) { g_ready = -1; Log("REFUSED: not build " BUILD "'s modules"); return; }
    if (!Resolve()) { g_ready = -1; Log("REFUSED: an engine function is missing"); return; }
    g_ready = 1;
    Log("ready: the DUM hat goes on the local Helldiver's head (Insert: linked or followed, PageUp/PageDown: height, Home: on/off, End: log)");
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api;
    self = mod;
    if (!api || api->version < 16) return 1;
    if (!api->build_id() || strcmp(api->build_id(), BUILD)) { api->log(mod, "REFUSED: game build must be " BUILD); return 1; }
    Log("Hat Probe " VERSION);
    if (api->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL)) return 1;
    if (api->version >= 7 && api->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL) == 0)
        for (int i = 0; i < NKITS; i++) g_kits[i].entity = api->register_entity(mod, g_kits[i].def);
    for (int i = 0; i < NKITS; i++) if (!g_kits[i].entity) Log("DUM helmet %08x: its text entity could not be registered: B-01's name", g_kits[i].id);
    if (!api->on_game_thread(mod, Tick, NULL)) return 1;
    if (!api->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0) || !api->subscribe(mod, HF_ON_PLAYER_SPAWN, OnLand, NULL, 0)) Log("some events are unavailable");
    return 0;
}
