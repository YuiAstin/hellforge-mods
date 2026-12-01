/* Exe Dump Probe (yui.exe-dump-probe): research, not for release. helldivers2.exe is packed on disk (WinLicense), so its
 * code can only be read from memory. Once game.dll is loaded (the exe is unpacked long before), this copies the exe's
 * image, page by page through hf->read (unreadable pages stay zero), to exe-image.bin in the session's logs folder. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

static const HfApi* g_hf;
static HfMod* g_mod;

static void Dump(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    size_t size = 0;
    uintptr_t base = g_hf->module_base("helldivers2.exe", &size);
    const char* folder = g_hf->logs_folder ? g_hf->logs_folder(mod) : NULL;
    if (!base || !size || !folder) { g_hf->log(mod, "no exe base, size or logs folder: nothing written"); return; }
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\exe-image.bin", folder);
    FILE* f = fopen(path, "wb");
    if (!f) { g_hf->log(mod, "could not write %s", path); return; }
    static uint8_t page[4096], zero[4096];
    size_t read = 0, missed = 0;
    for (size_t at = 0; at < size; at += sizeof page)
    {
        size_t n = size - at < sizeof page ? size - at : sizeof page;
        if (g_hf->read(base + at, page, n) == 0) { fwrite(page, 1, n, f); read++; }
        else { fwrite(zero, 1, n, f); missed++; }
    }
    fclose(f);
    g_hf->log(mod, "helldivers2.exe at %p, %zu bytes: %zu pages read, %zu unreadable (zeros), to %s", (void*)base, size, read, missed, path);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    if (hf->version < 13 || !hf->logs_folder) { hf->log(mod, "Exe Dump Probe needs mod SDK 13: off"); return 1; }
    if (hf->on(mod, HF_EVENT_GAME_LOADED, Dump, NULL)) { hf->log(mod, "game.dll never loads here: off"); return 1; }
    return 0;
}
