# Planet biomes: the game's planet types and the biomes players see

Companion to [moon-planets.md](moon-planets.md). Same target (game build 25480438) and the same rules: static only,
from the private game.dll dump, the game's text tables (read from `game/data`, English), HellForge.Core.dll's planet
table, and the community data it credits ([helldivers-2/json](https://github.com/helldivers-2/json) `planets/biomes.json`
and `planets.json`, MIT). Date: 2026-12-01.

Labels as before: **VERIFIED (code / data)**, **GUESSED**.

Short answer: **the game has no biome names, only biome descriptions.** Each planet type has one description, keyed
`<type name>_desc` (text id = `murmur64(key) >> 32`). The short names players use ("Moon", "Desert Dunes", "Boneyard",
...) are the community's names: they are not in any game text table. Since the description belongs to the planet
type, the type key the probe reads at `P+0x2D0` is the same thing players see as the biome, so a mod can offer biome
choices and match them at runtime with the type key.

---

## 1. What the game shows, and how it is keyed

- **Biome descriptions (VERIFIED, data).** 24,736 English texts were read from the game's text tables (the loose
  archives and the `bundles.*.nxa` ones, through HD2Runtime's DSAR/LZ4 reader layout). For 20 of the 35 planet types
  the text id of `"<type name>_desc"` exists, e.g. `planet_desert_sandy_moon_desc` -> `0xE65057ED` "A rocky, lonely moon
  with extremely valuable mineral deposits underneath the surface." The key was confirmed by hashing, not guessed.
- **No biome names in the game (VERIFIED, data).** None of the community's biome names ("Moon", "Desert Dunes",
  "Icy Glaciers", "Boneyard", "Deadlands", "Ionic Crimson", ...) is a game text, in any case. `<type>_name`,
  `_title`, `_biome_name` and similar keys do not exist (except `planet_tutorial_name` = "MARS", a planet name).
- **Coarser game labels (VERIFIED, data; use GUESSED).**
  - `planet_type_<x>_planet` texts: SANDY / ROCKY / ARCTIC / MOOR / SWAMP / PRIMORDIAL / FOREST / GRASSLAND / SAVANNA
    PLANET. No game.dll code holds their ids, so the planet types settings must (it is encrypted, see moon-planets.md).
    Which type maps to which label is unknown; "ROCKY PLANET" may be the moon's, but that is a guess.
  - A static settings table at `game+0x32F6A78` (in .data) lists a "Planet Biome" option (text `0x8D48BF0D`) with the
    values All / Arctic / Desert / Forest / Paradise, next to Faction, Difficulty 1-3 ... 10+ and "Find Players on
    Ship / Mission", all with "Placeholder. Description required here." It reads as an unfinished matchmaking filter,
    not anything a player sees today (GUESSED). Its groups match the second word of the type names (`planet_desert_*`,
    `planet_arctic_*`, `planet_forest_*`).
  - The environmental hazards the planet panel lists (METEOR STORMS, EXTREME COLD, ...) are a separate static table at
    `game+0x32F5828` (name and description text ids, stride 0x18). They are per planet, not per type.
- **Mismatches (VERIFIED, data).**
  - The community names are fan names; its descriptions are mostly the game's own. The exceptions: Deciduous /
    Autumn / Crimson Forest, Desert Oasis, Bleak Oasis and Void Forest are marked "(Unofficial)" by the community.
    Those types have no `_desc` text in the game.
  - The community writes "perennially" in Tundra; the game's text is "perenially". Rocky Canyons starts "This arid"
    there, "The arid" in the game.
  - Hive World, Cyberstan and Supercolony descriptions exist in the game (`0x921DDC0D`, `0xE1C7112F`, `0x4CC9A6A9`), but
    under keys not of the `<type>_desc` form (not found).
  - The community repo's `planets.json` today counts a few planets differently from HellForge's embedded copy (e.g.
    sandy_mineral 17 vs 16). The table below uses HellForge's copy.
  - Lore texts also call some non-moon-biome planets moons: Gemstone Bluffs (Plains), Bekvam IV, "Kryx's Ice Moon". So
    a player's idea of a moon and the moon biome are not the same set.

## 2. The 35 planet types

Type key = `murmur64(name) >> 32` (VERIFIED: computed, and equal to the game's own hash table at `0x3289740`).
"Desc" is VERIFIED when the `<type>_desc` text exists. The type -> community biome link is by name (VERIFIED for the
names; GUESSED that the community key always means this type: see Klen Dahth II, whose own type
`planet_desert_sandy_klen_dahth_2` exists but whom the community lists under sandy_base). Planets are from
HellForge.Core.dll's table.

| Type | Key | Community biome (name) | Game description (text id) | Planets |
|---|---|---|---|---|
| planet_desert_sandy_base | 0x2B4BB55E | sandy_base (Desert Dunes) | 0x287E0C6D "A blazing-hot desert planet, its rocky mesas are the sole interruptions to the endless sea of dunes." | 16: 1 Klen Dahth II, 38 Viridia Prime, 45 Mastia, 53 Caramoor, 85 Moradesh, 96 Outpost 32, 146 Osupsam, 152 Durgen, 159 Choohe, 182 Heze Bay, 186 Keid, 192 Lastofe, 217 Phact Bay, 222 Propus, 253 Zzaniah Prime, 256 Diaspora X |
| planet_desert_sandy_spiky | 0x0C3D19BB | sandy_spiky (Desert Cliffs) | 0x392D100D "A desert planet prone to unpredictable and dangerous sand twisters." | 12: 5 Pilen V, 7 Zea Rugosia, 11 Cerberus IIIc, 40 Myradesh, 50 Azur Secundus, 119 Mortax Prime, 122 Erson Sands, 149 Canopus, 168 Erata Prime, 184 Hydrobius, 219 Polaris Prime, 242 Ustotu |
| **planet_desert_sandy_moon** | **0xE3D157D7** | sandy_moon (Moon) | 0xE65057ED "A rocky, lonely moon with extremely valuable mineral deposits underneath the surface." | 12: 3 Widow's Harbor, 66 Curia, 76 Terrek, 86 Rasp, 109 Dolph, 125 Fenrir III, 161 Claorell, 195 Maia, 224 RD-4, 232 Sirius, 252 Zosma, 255 Euphoria III |
| planet_desert_sandy_acid | 0xF2529F73 | sandy_acid (Acidic Badlands) | 0xA12CF0F7 "Dense, toxic fumes from deep within the planet's crust seep out of cracks in the earth and coat the ground in a sickly haze." | 14: 8 Darrowsport, 18 Wraith, 52 Slif, 75 Esker, 84 Skaash, 120 Wilford Station, 128 Darius II, 145 Botein, 156 Charbal-VII, 160 Chort Bay, 193 Leng Secundus, 226 Rirga Bay, 230 Shete, 245 Wasat |
| planet_desert_sandy_mineral | 0x62C9D9B0 | sandy_mineral (Rocky Canyons) | 0x1412C706 "The arid, rocky biome covering this world has driven the evolution of exceptionally efficient water usage in its various organisms." | 16: 6 Hydrofall Prime, 35 Effluvia, 42 Emeria, 49 Azterra, 56 Myrium, 97 Calypso, 112 Vernen Wells, 121 Pioneer II, 131 Achird III, 151 Castor, 170 Fori Prime, 190 Kraz, 191 Kuma, 202 Mekbuda, 221 Prasa, 228 Senge 23 |
| planet_desert_sandy_klen_dahth_2 | 0x3CC5671D | none | none | 0 in the table (probably Klen Dahth II, GUESSED) |
| planet_desert_oasis_base | 0x61C3016F | oasis_base (Desert Oasis) | none (community: unofficial) | 3: 267 Big Rock, 270 Fronteria, 271 Zygos |
| planet_desert_oasis_bleak | 0x1177B988 | oasis_bleak (Bleak Oasis) | none | 0 |
| planet_desert_magma_base | 0xF5E9A88F | magma_base (Magma) | 0xDB5F1C79 "Constant eruptions keep this planet covered in lava flows and utterly inhospitable to Democratic life. ..." | 5: 261 Fury, 262 K, 264 NEW INSIGHT, 265 WAYWARD, 266 Mox |
| planet_arctic_glacier_base | 0x6D91CD8F | arctic_glacier_base (Icy Glaciers) | 0xBAAD5DD6 "Submerged in eternal winter, this world's frosty peaks glimmer in the light of its too-distant star." | 17: 13 Okul VI, 17 Kelvinor, 20 New Kiruna, 65 Borea, 72 Julheim, 74 Arkturus, 79 Heeth, 89 Mog, 93 New Stockholm, 117 Vog-Sojoth, 141 Alathfar XI, 167 Epsilon Phoencis VI, 176 Hadar, 181 Hesoe Prime, 198 Marfark, 243 Vandalon IV, 246 Vega Bay |
| planet_arctic_glacier_coldrocky | 0x2608CA1A | arctic_glacier_coldrocky (Boneyard) | 0x3BDC1052 "Ice and moss-covered rock can be found across most of the surface of this planet." | 15: 14 Martyr's Bay, 19 Igla, 27 Krakatwo, 55 Eukoria, 83 Inari, 92 Grafmere, 106 Oslo Station, 133 Acrux IX, 158 Choepessa IV, 164 Deneb Secundus, 169 Estanu, 179 Halies Port, 194 Lesath, 235 Stor Tha Prime, 239 Tien Kwan |
| planet_forest_coniferous_base | 0x7D2E9A7C | none | none | 0 |
| planet_forest_deciduous_base | 0x3209A632 | deciduous_base (Deciduous Forest) | none (unofficial) | 2: 268 Luxuriant, 269 Brilliance |
| planet_forest_deciduous_autumn | 0xECCF880A | deciduous_autumn (Autumn Forest) | none (unofficial) | 2: 99 Alderidge Cove, 272 Basquine VIII |
| planet_forest_deciduous_crimson | 0x9BBA391A | deciduous_crimson (Crimson Forest) | none (unofficial) | 0 |
| planet_forest_moor_base | 0x52D4EE10 | moor_baseplanet (Plains) | 0x531803A1 "Rocky outcroppings punctuate fields of tall grass in a planet dominated by misty highland terrain." | 19: 2 Pathfinder V, 16 Fort Union, 28 Volterra, 39 Obari, 44 Fenmire, 59 Reaf, 104 The Weir, 129 Acamar IV, 130 Achernar Secundus, 136 Afoyay Bay, 144 Bellatrix, 153 Draupnir, 165 Electra Bay, 183 Hort, 200 Matar Bay, 207 Mintoria, 237 Termadon, 244 Varylia 5, 257 Gemstone Bluffs |
| planet_forest_moor_tundra | 0x22D34C30 | moor_tundra (Tundra) | 0x5A14857C "A perenially chilly climate has allowed short, colorful shrubs to flourish across this planet's surface." | 15: 10 Midasburg, 29 Crucible, 37 Diluvia, 57 Kerth Secundus, 62 Ilduna Prime, 68 Shelt, 100 Trandor, 111 Duma Tyr, 114 Aurora Bay, 127 Angel's Venture, 142 Andar, 148 Bunda Secundus, 163 Demiurg, 199 Martale, 223 Ras Algethi |
| planet_forest_moor_arid | 0xCDA3D8A6 | moor_arid (Scorched Moor) | 0xFE9BADAF "Scorching temperatures, high winds, and low precipitation cause a near-constant cycle of fires ..." | 13: 31 Marre IV, 34 Hellmire, 63 Maw, 69 Imber, 70 Blistica, 135 Adhara, 175 Grand Errant, 180 Herthon Secundus, 185 Karlia, 189 Kneth Port, 203 Menkent, 215 Partion, 247 Wezen |
| planet_forest_moor_red | 0x35C8EB54 | moor_red (Ionic Crimson) | 0xFCC7F1B9 "A crimson algae has propagated wildly across this entire planet ..." | 19: 15 Freedom Peak, 23 Providence, 32 Fort Sanctuary, 54 Kharst, 73 Valgaard, 78 Crimsica, 90 Valmox, 98 Elysian Meadows, 102 Liberty Ridge, 108 Gunvald, 132 Acrab XI, 155 Ingmar, 157 Charon Prime, 166 Enuliale, 173 Gatria, 213 Overgoe Prime, 236 Stout, 241 Ubanea, 250 Yed Prior |
| planet_forest_primordial_base | 0x3E5D58E1 | primordial_base (Volcanic Jungle) | 0xD04F4619 "Abundant with life, this wet planet is covered in deep oceans, thick forests, and tall grasses." | 15: 22 Zegema Paradise, 24 Primordia, 60 Irulta, 81 Alta V, 88 Regnus, 94 Oasis, 103 Baldrick Prime, 116 Gaellivare, 118 Kirrik, 197 Mantes, 201 Meissa, 210 Navi VII, 220 Pollux 31, 225 Rogue 5, 234 Spherion |
| planet_forest_primordial_dead | 0x4FF12E81 | primordial_dead (Deadlands) | 0x872DF77F "The lifeless grey of this planet is interrupted only by the violet flowers that grow from strange, parasitic outcroppings." | 13: 30 Veil, 77 Cirrus, 113 Aesir Pass, 115 Penta, 137 Ain-5, 140 Alaraph, 154 Mort, 177 Haka, 211 Nivel 43, 214 Pandion-XXIV, 233 Skat Bay, 240 Troost, 273 Sangis |
| planet_forest_primordial_blue | 0x527A89C5 | primordial_blue (Ionic Jungle) | 0xB210F01C "The strange subversion of photosynthesis that sustains the oddly-hued flora ..." | 13: 4 New Haven, 12 Prosperity Falls, 80 Veld, 95 Genesis Prime, 105 Kuper, 138 Alairt III, 147 Brink-2, 174 Gemma, 196 Malevelon Creek, 204 Merak, 206 Minchir, 216 Peacock, 231 Siemnot |
| planet_forest_primordial_purple | 0x2CD2DB84 | primordial_purple (Ethereal Jungle) | 0xEDE94036 "This world teems with ethereal, boundless, and peculiar plant life ..." | 15: 21 Fort Justice, 25 Sulfura, 33 Seyshel Beach, 46 Shallus, 48 Iridica, 61 Emorath, 82 Ursica XI, 110 Bekvam III, 126 Turing, 134 Acubens Prime, 139 Alamak VII, 208 Mordia 9, 238 Tibit, 248 Vindemitarix Prime, 251 Zefia |
| planet_forest_swamp_base | 0x02C6558D | swamp_base (Basic Swamp) | 0x48BEB883 "Tall, gnarled trees flourish across the surface of this forested world. ..." | 15: 9 Fornskogur II, 43 Barabos, 47 Krakabos, 51 Ivis, 58 Parsh, 101 East Iridium Trading Bay, 124 Bore Rock, 143 Asperoth Prime, 150 Caph, 162 Clasa, 171 Gacrux, 178 Haldus, 209 Nabatea Secundus, 218 Pherkad Secundus, 249 X-45 |
| planet_forest_swamp_haunted | 0x97636B12 | swamp_haunted (Haunted Swamp) | 0x1A9CB79C "Squelching mud, twisting roots; the odor of rot and anarchy. A teeming, endless morass." | 14: 26 Nublaria I, 36 Solghast, 41 Atrama, 67 Tarsh, 71 Ratch, 87 Bashyr, 91 Iro, 123 Socorro III, 172 Gar Haren, 187 Khandark, 188 Klaka 5, 205 Merga IV, 229 Setia, 254 Skitter |
| planet_forest_rift_base | 0xEBE88EE9 | none | none | 0 |
| planet_forest_rift_active | 0xCE956A65 | rift_active (Void Forest) | none (unofficial) | 1: 227 Seasse |
| planet_bug_hiveworld | 0x919298AA | bug_hiveworld (Hive World) | 0x921DDC0D (by text, key not found) | 3: 212 Oshaune, 258 Zagon Prime, 259 Omicron |
| planet_arctic_cyberstan | 0x9C99E8F7 | cyberstan (Cyberstan Megafactory) | 0xE1C7112F (by text, key not found) | 1: 260 Cyberstan |
| planet_homeworld_superearth | 0x69E83FF3 | super_earth (Super Earth) | not found | 1: 0 Super Earth |
| planet_tutorial | 0x70E28FDB | none | 0x2D315D82 "Placeholder long description for Mars." | 0 |
| planet_tutorial_02 | 0x3A96685A | none | none | 0 |
| planet_forest_primordial_base_bug | 0xB80E4940 | primordial_bug (Supercolony) | 0x4CC9A6A9 (by text, key not found) | 1: 64 Meridia |
| planet_tien_kwan | 0xA836FEA0 | arctic_glacier_tien_kwan (Tien Kwan Special), unused in the table | none | 0 (Tien Kwan is listed as coldrocky; GUESSED it uses this type) |
| planet_generation_testing | 0x543F64EB | none | none | 0 |

Community hazards per biome (planets.json): Moon = meteor storms + extreme cold on all 12; Icy Glaciers = blizzards +
extreme cold; Boneyard = extreme cold; Deadlands = thick fog; Rocky Canyons = tremors.

## 3. Does the UI's biome come from the same type key?

- The description is a property of the planet **type** (its key is built from the type name), and game.dll holds
  neither the `_desc` strings nor their ids. So the id must sit in the type's record in the planet types settings, the
  same records the game finds through `P+0x2D0` (`S+0x30` list) to set the biome audio state (moon-planets.md §2).
  The planet-panel code itself was not traced (GUESSED).
- Nothing else carries a biome: the war data's `planetBiomeId32` is 0 for every planet.
- So a mod matching `P+0x2D0` against the keys above matches the biome the player sees. To prove it in game, add to
  the moon probe: dump the matched type record's first 0x100 bytes and look for the description id (on a moon,
  `0xE65057ED`), and, if found, show `hd2.text.game(id)` or the game's own text lookup to print the description.

## 4. Biomes that feel lunar or airless

From the descriptions players read (game wording, community name):

- **Moon** (sandy_moon): "A rocky, lonely moon ..." The only biome the game calls a moon. Meteor storms, extreme cold.
- **Deadlands** (primordial_dead): "The lifeless grey of this planet ..." Grey and lifeless, the closest look to a
  moon. Thick fog, though, so not airless.
- **Icy Glaciers** (arctic_glacier_base): "Submerged in eternal winter ... too-distant star". An icy, far-out world
  (the "ice moon" image; the game's lore mentions "Kryx's Ice Moon").
- **Boneyard** (arctic_glacier_coldrocky): "Ice and moss-covered rock ...". A cold rock world.
- **Rocky Canyons** (sandy_mineral): "The arid, rocky biome ...". Barren and rocky, but it has life and air in its text.

Not lunar: every jungle, swamp, moor, forest, oasis, magma, acid and hive biome.

## 5. Recommendation for a "low gravity worlds" option

- Offer biomes by their **community name** (players know them by these names; the game has no names). Show the game's
  description as the tooltip.
- Store the choice as type keys, and match `*(u32*)(P + 0x2D0)` (moon-planets.md §5).
- Default: **Moon** only. Optional extras, off by default: **Deadlands**, **Icy Glaciers**, **Boneyard**. Possibly
  Rocky Canyons, behind a note. Or one toggle per biome for anyone who wants any world light.
