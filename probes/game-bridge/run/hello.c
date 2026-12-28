/* A snippet for the bridge's run command: a small DLL whose bridge_run is called once in the game, on its thread.
 * Build (see TOOLS.md): python3 -m ziglang cc -target x86_64-windows-gnu -O2 -shared -I<HellForge>/native/mod-sdk -o hello.dll hello.c
 * Put it in bridge\run\ and send: run hello
 * It may call anything a mod may (hf is the bridge's own HfApi) and read the game. It sets no hooks: it is unloaded
 * as soon as it returns. */
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include "hellforge_mod.h"

__declspec(dllexport) int bridge_run(const HfApi* hf, HfMod* mod, uintptr_t game, char* out, int room)
{
    uint16_t mz = 0;
    int read = hf->read(game, &mz, 2) == 0;
    snprintf(out, room, "game.dll at 0x%llx, its first bytes %s 0x%04x, game state %u", (unsigned long long)game, read ? "read" : "not read", mz, (unsigned)hf->game_state(mod));
    return 7;
}
