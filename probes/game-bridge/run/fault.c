/* The bridge's own test of what a snippet's mistake does: it writes part of an answer, then reads a bad pointer. */
#include <stdint.h>
#include <stdio.h>
#include "hellforge_mod.h"

__declspec(dllexport) int bridge_run(const HfApi* hf, HfMod* mod, uintptr_t game, char* out, int room)
{
    volatile int* bad = (volatile int*)(uintptr_t)0x10;
    snprintf(out, room, "before the bad read");
    return *bad;
}
