# Drawing in the game's own HUD (game build 25480438)

How a HellForge C mod adds pictures and text to the game's HUD as pieces the game itself draws, instead of drawing over
the game with a HellForge screen, and how a mod can have the game build its whole mission HUD where there is none.
From two mods: Utility Belt 0.8.1 (its sign in the lower left) and the V.O.I.D. Shooting Range (a mission's HUD aboard
the ship).

**Status (2026-12-28):** contributed by Electrodasher (pull request 10) and tested by him, as the tags below say. On
our side it is untested: its 23 code checks were compared with our copy of game build 25480438 and all match, but none
of our mods uses it yet and the example was not compiled or run by us.

Tags: [played] seen in game; [run] the game's own code run outside the game on a copy of game.dll, engine calls
stubbed; [code] read from the disassembly; [measured] worked out from screenshots; [guess] not proven. Addresses are
game.dll offsets.

## Answer first

- The HUD is a tree of pieces: groups, pictures, texts. A mod can make pieces in its own memory with the game's
  constructors and hang them in the group that holds the mission's panels. The game then lays them out, scales them,
  draws them, and hides them with that group. [played]
- Three rules keep it from crashing:
  1. Make and change pieces only on the game's HUD update (a hook on the mission HUD's draw).
  2. Take yours down before the game takes its HUD down (a hook on the remover).
  3. Check that the material and pictures are loaded, and that the layer has room for the material.
- Compared with a HellForge screen: no transform or HUD scale to work out, and it fades and hides with the HUD. The cost
  is about 20 offsets that belong to one game build. Check their code first, and keep a HellForge screen as the fallback.
- For an icon on the minimap, see [minimap.md](minimap.md). That way (a HellForge screen) stays the simpler one there.

## 1. Where things are

| What | Where | |
|---|---|---|
| HUD manager | `*(game.dll+0x346D538)` | [played] |
| Mission HUD | manager `+0x24E340` | [played] |
| Mission HUD is built (byte) | mission HUD `+0x21F5B0` | [played] |
| Ship HUD, and its built byte | manager `+0x46D900`, there `+0x89778` | [played] |
| Weapon panel (bottom left) | mission HUD `+0x60` | [played] |
| Crosshair | mission HUD `+0x19AAF8` | [played] |
| Compass, map | mission HUD `+0x17F540`, `+0x1A0E28` | [played] |
| Pickup notices ("+1 ...") | mission HUD `+0x1444E8` | [played] |

Groups hang on layers' roots. Both are pieces, so everything below works on them too:

| Group | On the root | Used by |
|---|---|---|
| manager `+0x820` | `+0x258` | ship and mission: weapon panel, crosshair, vehicle panels. **Hang yours here** |
| manager `+0x930` | `+0x380` | ship and mission |
| manager `+0xA40` | `+0x5D0` | ship |
| manager `+0xB50` | `+0x4A8` | mission |

**Units** in group 0x820: 1080 from bottom to top at any resolution, with **y upwards**; the width is the screen's shape
times 1080. The player's HUD scale and safe area are at Game `+0xAC4E0` and `+0xAC4E4` (two floats); the game applies
them, a mod need not. [code] Checked at 1920 x 1080, 3840 x 2160 and 3440 x 1440. [run]

## 2. A piece

| Offset | What |
|---|---|
| `+0x00` | flags: `0x10` visible; `0x2`, `0x4`, `0x8`, `0x20` redraw and update marks (section 6); bits 18 to 21 the type |
| `+0x04`, `+0x0C`, `+0x1C` | position (2 floats), size (2 floats), scale |
| `+0x24` | size as worked out by the game |
| `+0x2C`, `+0x3C` | anchor in the parent, pivot in itself: 0 to 1, y upwards |
| `+0x44`, `+0x48` | own opacity; colour (3 floats) |
| `+0x54` | opacity as worked out, with all parents |
| `+0x64` | matrix, 4 x 4 floats |
| `+0xB8` | what changed since the last update (bits) |
| `+0xBC` | depth (u16, a higher one is drawn in front) |
| `+0xE0`, `+0xE8`, `+0xF0` | first child, next sibling, parent |
| `+0xF8` | layer |
| `+0x110` | type 3: the drawn picture's id |
| `+0x11C`, `+0x444` | type 9: the words (0x325 bytes with the end), letter size |

Types met: 1 group, 3 picture, 7 text that scrolls in a given width, 9 plain text, 0xB picture in nine slices. A picture
or a plain text needs under 0x500 bytes; 0x600 each is safe. The memory must stay valid until the piece is destroyed.

## 3. The functions

`Pair` is `struct { float x, y; }` by value (one register). All [run]; all but `destroy` were also seen to work in game
by what is on the screen.

| Function | RVA | First bytes |
|---|---|---|
| `void base(w, uint32_t type)` | `0x1446840` | `48 89 5C 24 10 57 48 83 EC 20 0F 28 05` |
| `void image(w)` constructor, type 3 | `0x143EAB0` | `40 53 48 83 EC 20 BA 03 00 00 00 48 8B D9 E8` |
| `void text(w)` constructor, type 9 | `0x143D390` | `48 89 5C 24 08 57 48 83 EC 20 BA 09 00 00 00 48 8B D9 E8` |
| `void place(w, Pair)` | `0x14476A0` | `48 89 5C 24 18 48 89 6C 24 20 48 89 54 24 10 56 57 41 57 48 83 EC 20 F3 0F 10 41 04` |
| `void size(w, Pair)` | `0x1447160` | `48 89 5C 24 18 48 89 6C 24 20 48 89 54 24 10 56 57 41 57 48 83 EC 20 F3 0F 10 41 0C` |
| `void anchor(w, Pair)` | `0x144F160` | `48 83 EC 28 F3 0F 10 41 2C` |
| `void pivot(w, Pair)` | `0x144F0D0` | `48 83 EC 28 F3 0F 10 41 3C` |
| `void colour(w, const float rgb[3])` | `0x1448690` | `48 89 5C 24 10 48 89 6C 24 18 56 57 41 57 48 83 EC 20 F3 0F 10 41 48` |
| `void opacity(w, float)` | `0x1448AD0` | `40 57 48 83 EC 20 F3 0F 10 41 44 48 8B F9 0F 2E C1` |
| `void depth(w, uint16_t)` | `0x14491F0` | `48 83 EC 28 4C 8B C9 66 39 91 BC 00 00 00` |
| `void visible(w, uint8_t)` | `0x14508E0` | `48 83 EC 28 44 8B 01 4C 8B D1 41 8B C0 45 8B C8 83 E0 EF` |
| `void picture(w, uint64_t material, uint64_t texture, uint8_t own)` | `0x1450230` | `48 89 5C 24 10 57 48 83 EC 30 49 8B` |
| `void words(w, const char*)` type 9 | `0x143DD60` | `48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 85 D2 48 8D 3D 5E 0D E0` |
| `void letters(w, float size)` type 9 | `0x143DF60` | `48 83 EC 28 F3 0F 10 81 44 04 00 00` |
| `void font(w, u32 style, u32 weight, u32 edge, float strength, u8 own)` | `0x11F7340` | `48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 48 83 EC 30 8B F2` |
| `void add(parent, child)` | `0x144C5C0` | `40 53 48 83 EC 20 4C 8B CA 48 8B D9 48 8B 91 E0 00 00 00` |
| `void destroy(w)` | `0x144DD70` | `40 53 48 83 EC 20 48 8B D9 E8` |

- `picture`: `own` = 0 shares the layer's copy of the material.
- `font(key, 2, 1, 0, 1.0f, 0)` gives the belt sign's key letter. It also sets the style's letter size, so call `letters`
  after it. The other styles and weights were not tried.
- `destroy` takes the piece out of its parent's list and gives its picture or text back. The memory stays
  yours. We destroyed the children first, then the group; whether it does the children by itself was not checked.

The two functions to hook, both with `rcx` = the mission HUD:

| Function | RVA | First bytes |
|---|---|---|
| `void draw(hud, float dt, uint8_t show)` every frame, tells each panel whether it is seen | `0x12EB670` | `40 56 41 56 48 83 EC 58 80 B9 B0 F5 21 00 00` |
| `void remove(hud)` | `0x12EA5B0` | `4C 8B DC 41 56 48 83 EC 70` |

After `draw` the game updates (`0x144D7E0`) and draws (`0x144DF20`) the roots, so pieces changed there are on the screen
in the same frame. [code]

## 4. Pitfalls

- **The layer pointer.** A constructor takes the layer the game is building on at that moment. Outside the game's own
  building that is not yours. Copy `+0xF8` from the group into each piece right after constructing it.
- **The layer's materials** are in a table that does not grow: `+0x2020` entries (16 bytes, the key first), `+0x2028`
  capacity, `+0x2030` the empty key. The game does not check for a full one and would crash on a null pointer. Look for
  your material or an empty entry first. [code]
- **Missing resources.** Ask `CanGetResource` for the material and every texture before making anything. Building with a
  material that was not loaded crashed the engine. [played]
- **Colour belongs to the piece, not to the picture.** With the icon material `358512D85E35B47D` a texture is only a
  mask: how bright times how opaque it is. A yellow picture comes out white, and a dark translucent one as a pale haze.
  Use white or grey textures and call `colour`. A plain rectangle is a small white picture with a size. [played]
- **Colour values** are sRGB (yellow = 230/255, 217/255, 92/255). The HUD is blended in linear light and is itself about
  0.9 opaque. The dark box of the weapon panel is matched by black at opacity 0.35. [measured]
- **Fonts of your own.** The game looks a text's font up in its table of 48 (`0x3796B50`). One that is not there gets number 255
  (`+0x458`), and drawing the text then writes past an array on the stack. `font` with `own` = 0 and strength 1 takes one of the
  game's. [run]
- **A text's width** (`+0x0C` times `+0x1C`) is known only after the game has updated it once. Lay out what depends on it
  a frame later. The game's weapon panel has the same trait: it lays itself out only when marked (`+0x5684`, `+0x5685`
  from the panel), so a freshly built one came out squeezed until marked again. [played]
- **Rebuilds.** If the HUD was rebuilt and your remover hook did not run, do not touch the old pieces or reuse their
  memory. Check every frame that your group is still in the parent's list. [run]
- **The order of the hooks:** hook the remover first. Without it nothing may be hung there.

HellForge builds the textures from PNGs, in `hellforge-data.json`:

```json
{ "texture": "icons/white.png", "name": "you/your-mod/icons/white", "format": "rgba8" }
```

## 5. A complete example

A dark box with a word in it, above the weapon panel. Call `HudLabelInstall` once the game has loaded, set
`g_label.want` from anywhere. Compiled and run against the game's code outside the game; the same steps are played in
Utility Belt, this shortened version is not.

```c
/* Needs hellforge_mod.h and: const HfApi* g_api; HfMod* g_mod; */
typedef struct { float x, y; } Pair;
enum { LB_ALL, LB_BOX, LB_TEXT, LB_PARTS };
#define LB_ROOM 0x600u
#define LB_MATERIAL 0x358512D85E35B47Dull /* the game's icon material */
#define LB_WHITE "you/your-mod/icons/white"

static struct
{
    void (*base)(uint8_t*, uint32_t), (*image)(uint8_t*), (*text)(uint8_t*);
    void (*place)(uint8_t*, Pair), (*size)(uint8_t*, Pair), (*anchor)(uint8_t*, Pair), (*pivot)(uint8_t*, Pair);
    void (*colour)(uint8_t*, const float*), (*opacity)(uint8_t*, float), (*depth)(uint8_t*, uint16_t);
    void (*visible)(uint8_t*, uint8_t), (*picture)(uint8_t*, uint64_t, uint64_t, uint8_t);
    void (*words)(uint8_t*, const char*), (*letters)(uint8_t*, float);
    void (*font)(uint8_t*, uint32_t, uint32_t, uint32_t, float, uint8_t);
    void (*add)(uint8_t*, uint8_t*), (*destroy)(uint8_t*);
} g_hf;
static void (*g_label_draw)(uint8_t*, float, uint8_t), (*g_label_remove)(uint8_t*);
static struct { int want, made, failed; uint8_t *hud, *part[LB_PARTS]; } g_label;
static _Alignas(16) uint8_t g_label_room[LB_PARTS * LB_ROOM];

static uint8_t* LabelLink(const uint8_t* w, uint32_t at) { uint8_t* p; memcpy(&p, w + at, 8); return p; }

static int LabelHangs(const uint8_t* group)
{
    int most = 256;
    for (const uint8_t* k = LabelLink(group, 0xE0); k && most-- > 0; k = LabelLink(k, 0xE8))
        if (k == g_label.part[LB_ALL]) return 1;
    return 0;
}

static int LabelMaterialFits(const uint8_t* layer)
{
    const uint8_t* table = LabelLink(layer, 0x2020);
    uint64_t none, key;
    uint32_t count, empty = 0;
    memcpy(&count, layer + 0x2028, 4), memcpy(&none, layer + 0x2030, 8);
    if (!table || !count || count > 0x10000) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        memcpy(&key, table + i * 16u, 8);
        if (key == LB_MATERIAL) return 1;
        empty += key == none;
    }
    return empty > 2;
}

static void LabelMake(uint8_t* hud, uint8_t* group)
{
    static const float black[3] = {0, 0, 0}, yellow[3] = {230 / 255.0f, 217 / 255.0f, 92 / 255.0f};
    HfFn_CanGetResource can = hf_fn_CanGetResource(g_mod);
    uint64_t white = g_api->resource_hash(LB_WHITE);
    uint8_t *layer = LabelLink(group, 0xF8), **p = g_label.part;
    if (!layer || !can || !can(0xCD4238C6A0C69E32ull /* texture */, white) ||
        !can(0xEAC0B497876ADEDFull /* material */, LB_MATERIAL) || !LabelMaterialFits(layer)) { g_label.failed = 1; return; }
    memset(g_label_room, 0, sizeof g_label_room);
    for (int i = 0; i < LB_PARTS; i++)
    {
        p[i] = g_label_room + (uint32_t)i * LB_ROOM;
        if (i == LB_ALL) g_hf.base(p[i], 1);
        else if (i == LB_BOX) g_hf.image(p[i]);
        else g_hf.text(p[i]);
        memcpy(p[i] + 0xF8, &layer, 8);
    }
    /* the group: its lower left corner 40 from the left, 420 from the bottom */
    g_hf.anchor(p[LB_ALL], (Pair){0, 0}), g_hf.pivot(p[LB_ALL], (Pair){0, 0});
    g_hf.place(p[LB_ALL], (Pair){40, 420}), g_hf.size(p[LB_ALL], (Pair){120, 32});

    g_hf.anchor(p[LB_BOX], (Pair){0, 0}), g_hf.pivot(p[LB_BOX], (Pair){0, 0});
    g_hf.place(p[LB_BOX], (Pair){0, 0}), g_hf.size(p[LB_BOX], (Pair){120, 32});
    g_hf.picture(p[LB_BOX], LB_MATERIAL, white, 0);
    g_hf.colour(p[LB_BOX], black), g_hf.opacity(p[LB_BOX], 0.35f), g_hf.depth(p[LB_BOX], 0x226);

    g_hf.anchor(p[LB_TEXT], (Pair){0.5f, 0.5f}), g_hf.pivot(p[LB_TEXT], (Pair){0.5f, 0.5f});
    g_hf.words(p[LB_TEXT], "HELLO");
    g_hf.font(p[LB_TEXT], 2, 1, 0, 1.0f, 0), g_hf.letters(p[LB_TEXT], 16);
    g_hf.colour(p[LB_TEXT], yellow), g_hf.depth(p[LB_TEXT], 0x227);

    g_hf.add(p[LB_ALL], p[LB_BOX]), g_hf.add(p[LB_ALL], p[LB_TEXT]);
    g_hf.add(group, p[LB_ALL]);
    g_label.made = 1, g_label.hud = hud;
}

static void LabelOnDraw(uint8_t* hud, float dt, uint8_t show)
{
    g_label_draw(hud, dt, show);
    if (g_label.failed || !hud || !hud[0x21F5B0]) return;
    uint8_t* group = hud - 0x24E340 + 0x820;
    if (g_label.made && (g_label.hud != hud || !LabelHangs(group))) { g_label.made = 0, g_label.failed = 1; return; } /* rebuilt behind our back */
    if (!g_label.made && g_label.want) LabelMake(hud, group);
    if (g_label.made)
    {
        uint8_t on = g_label.want && (hud[0x60] & 0x10); /* seen when the weapon panel is */
        if (on != ((g_label.part[LB_ALL][0] & 0x10) != 0)) g_hf.visible(g_label.part[LB_ALL], on);
    }
}

static void LabelOnRemove(uint8_t* hud)
{
    if (g_label.made && g_label.hud == hud)
    {
        if (LabelHangs(hud - 0x24E340 + 0x820)) for (int i = LB_PARTS - 1; i >= 0; i--) g_hf.destroy(g_label.part[i]);
        else g_label.failed = 1;
        g_label.made = 0;
    }
    g_label_remove(hud);
}

static int HudLabelInstall(void)
{
    static const struct { uint32_t at; const char* code; void* to; } fn[] = {
        {0x1446840, "48 89 5C 24 10 57 48 83 EC 20 0F 28 05", &g_hf.base},
        {0x143EAB0, "40 53 48 83 EC 20 BA 03 00 00 00 48 8B D9 E8", &g_hf.image},
        {0x143D390, "48 89 5C 24 08 57 48 83 EC 20 BA 09 00 00 00 48 8B D9 E8", &g_hf.text},
        {0x14476A0, "48 89 5C 24 18 48 89 6C 24 20 48 89 54 24 10 56 57 41 57 48 83 EC 20 F3 0F 10 41 04", &g_hf.place},
        {0x1447160, "48 89 5C 24 18 48 89 6C 24 20 48 89 54 24 10 56 57 41 57 48 83 EC 20 F3 0F 10 41 0C", &g_hf.size},
        {0x144F160, "48 83 EC 28 F3 0F 10 41 2C", &g_hf.anchor},
        {0x144F0D0, "48 83 EC 28 F3 0F 10 41 3C", &g_hf.pivot},
        {0x1448690, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 57 48 83 EC 20 F3 0F 10 41 48", &g_hf.colour},
        {0x1448AD0, "40 57 48 83 EC 20 F3 0F 10 41 44 48 8B F9 0F 2E C1", &g_hf.opacity},
        {0x14491F0, "48 83 EC 28 4C 8B C9 66 39 91 BC 00 00 00", &g_hf.depth},
        {0x14508E0, "48 83 EC 28 44 8B 01 4C 8B D1 41 8B C0 45 8B C8 83 E0 EF", &g_hf.visible},
        {0x1450230, "48 89 5C 24 10 57 48 83 EC 30 49 8B", &g_hf.picture},
        {0x143DD60, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 85 D2 48 8D 3D 5E 0D E0", &g_hf.words},
        {0x143DF60, "48 83 EC 28 F3 0F 10 81 44 04 00 00", &g_hf.letters},
        {0x11F7340, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 48 83 EC 30 8B F2", &g_hf.font},
        {0x144C5C0, "40 53 48 83 EC 20 4C 8B CA 48 8B D9 48 8B 91 E0 00 00 00", &g_hf.add},
        {0x144DD70, "40 53 48 83 EC 20 48 8B D9 E8", &g_hf.destroy},
        {0x12EB670, "40 56 41 56 48 83 EC 58 80 B9 B0 F5 21 00 00", NULL},
        {0x12EA5B0, "4C 8B DC 41 56 48 83 EC 70", NULL},
        {0x12EE1EF, "44 8B 81 28 20 00 00", NULL},    /* the layer's material table */
        {0x12EB94D, "48 8D 4E 60 B2 01 E8", NULL},    /* the weapon panel at +0x60 */
        {0x12F0C17, "48 8D 8F 40 E3 24 00", NULL},    /* the mission HUD in the manager */
        {0x12F0A3E, "4C 8D BF 20 08 00 00", NULL}};   /* the group */
    uintptr_t game = g_api->module_base("game.dll", NULL);
    if (!game) return 0;
    for (size_t i = 0; i < sizeof fn / sizeof fn[0]; i++)
    {
        uintptr_t at = game + fn[i].at;
        if (!g_api->code_matches(at, fn[i].code)) return 0; /* another build: draw with a HellForge screen instead */
        if (fn[i].to) memcpy(fn[i].to, &at, sizeof at);
    }
    return g_api->hook_ex(g_mod, game + 0x12EA5B0, (void*)LabelOnRemove, (void**)&g_label_remove, 0) == 0 && g_label_remove &&
           g_api->hook_ex(g_mod, game + 0x12EB670, (void*)LabelOnDraw, (void**)&g_label_draw, 0) == 0 && g_label_draw;
}
```

The example gives up for the session where Utility Belt makes new pieces in new memory (a HUD rebuilt without its
remover).

## 6. The game's whole mission HUD, where there is none

The V.O.I.D. range is flat ground beside the ship, so the game stays in its ship state and shows the ship's HUD. The mod has the
game build the mission's as well, and runs it in place of the ship's. The game's state is not changed. [played]

1. **Load what it is drawn with.** Picture sheet `d88cc00669d53c0c` first, then package `07f10cad298067ec` (the HUD's
   materials). The game holds them only from a mission's launch to the return. Without the package the engine crashed;
   without the sheet the HUD was purple. Check with `CanGetResource` before building.
2. **Build:** `0x12E96D0(hud, manager+0x820, manager+0x930, manager+0xB50)`, with layer 5 pushed. The layer stack is at
   `*(game.dll+0x347CE90)`: the depth at `+0x2C5BC` (-1 at rest, room for 4), the entries (bytes) at `+0x2C5B8`. Put both
   back afterwards.
3. **Difficulty.** While building, parts ask `0x1373380` about the mission's difficulty, which is 0 aboard. The function
   reads its table at difficulty - 1 and crashes. Hook it and answer as for difficulty 1.
4. **Never build twice.** The event lists it registers in have room for two HUDs. Check the built byte.
5. **Run it:** draw `0x12EB670` and frame `0x12EBC50` where the ship's `0x137E1A0` and `0x137E870` run, and resize with
   `0x12EC800(hud, scale, edge)` when the two floats at Game `+0xAC4E0` change.
6. **Leave out what wants a mission:** mission HUD `+0x46050` (objectives) and `+0x144278` (markers). The compass runs as it is; the
   map wants a level record at map `+0x118`.
7. **Take it down** with `0x12EA5B0` on every way out, also when the ship is left: a mission must find it unbuilt.

**Marks that get lost.** A piece that changes marks itself and its parents (`0x4` update, `0x2` and `0x8` draw), but
only up to the first parent already marked. Once a mark is missing higher up, nothing below it changes on the screen
any more: hidden panels stayed visible and the crosshair never came. Hiding a parent has a similar gap: telling the
children stops at the first one already told something. What fixed it at the range was marking every piece of the part
directly, right before the game's update: flags `|= 0x26`, `+0xB8 |= 0x820`. With marks spoilt at random this left 0
leftovers in 20,000 tries; repairing only the parents' marks left some in 19,110. [run] A mod that only adds pieces of its
own to a real mission's HUD, as in sections 3 to 5, did not need this.

## 7. What is not known

- Whether every cutscene hides group 0x820. The extraction cinematic was not checked on its own.
- Other players: pieces are local and nothing is sent, but this was not tried in co-op.
- Another mod filling the layer's material table, or hanging pieces in the same group.
- Any game build other than 25480438.

## Credit

Worked out by Electrodasher for Utility Belt and the V.O.I.D. Shooting Range, with Claude's help. Free to use under this
repository's licence.
