/* Blaze 0.1.31: her legs free during her swings (Yui: the standing swing should not lock the legs). From the game's
 * Helldiver machine (build 25480438), offsets from state 323's clip list:
 *   kLegMask: the mask word (+0x6C) of layer 1's 12 swing states (S14-19, S52-57), full body (-1) in the game: set to
 *             mask 51, every bone but the root and the legs (the brace states' 16 less the hips: Claude's reading)
 *   kLegEvent: layer 0's 40 event entries that take it into its swing states S51/S52 (0x46A591EB, 0xA8A77297): their
 *             hash made one more, an event never sent, so layer 0 stays in its walk and idle */
static const int32_t kLegMask[12] = {-2151508, -2150276, -2149044, -2147300, -2145556, -2143812, -2102940, -2101660, -2100380, -2098588, -2096796, -2095004};
static const int32_t kLegEvent[40] = {
-2272708, -2272700, -2271484, -2271476, -2270232, -2270224, -2268840, -2268832, -2267456, -2267448,
-2266104, -2266096, -2264772, -2264764, -2263676, -2263668, -2262580, -2262572, -2261348, -2261340,
-2260264, -2260256, -2259064, -2259056, -2257664, -2257656, -2256464, -2256248, -2255104, -2254888,
-2253536, -2253528, -2252176, -2252168, -2250824, -2250816, -2249432, -2249424, -2247888, -2247880};
static const uint32_t kLegEventHash[40] = {
0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u,
0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u,
0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u,
0x46A591EBu, 0xA8A77297u, 0xA8A77297u, 0x46A591EBu, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u,
0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u, 0x46A591EBu, 0xA8A77297u};
