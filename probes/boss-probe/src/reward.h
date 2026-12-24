/* What a win pays: requisition, samples and medals, saved by the session's backend with the mission's own loot.
 *
 * At a mission's end the host's game builds a report (0x11E9680, POST /Operation/Mission/end), and the backend adds every
 * "lootedItems" list in it to the profile, each currency up to its cap (50,000 requisition; 500, 250 and 100 samples; 250 medals).
 * One more list, under a name of our own, holds the reward. EXP is not loot: the backend works it out itself.
 * Forge Credits are not loot either: they are earned by picking piles up, which she can drop (PileFrame in fight.h, off). */
#define REPORT_BUILD 0x11E9680
#define ENGINE_API 0x3326308   /* +0x128: its JSON writer */
static int c_payReq = 50000, c_payCommon = 50, c_payRare = 25, c_paySuper = 15, c_payMedals = 25, c_payPiles = 0, c_payMod = 1;
/* Lock & Load, as a mod for the Helldiver: Shared Mods takes this line within a second, or when it is next installed */
static void GiveMod(void)
{
    const char* local = getenv("LOCALAPPDATA");
    char path[MAX_PATH * 2];
    wchar_t w[MAX_PATH * 2];
    DWORD n = 0;
    if (!c_payMod || !local) return;
    snprintf(path, sizeof path, "%s\\HellForgeMods\\shared-mods-grants.txt", local);
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, MAX_PATH * 2)) return;
    HANDLE f = CreateFileW(w, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    int ok = f != INVALID_HANDLE_VALUE && WriteFile(f, "lock_and_load\r\n", 15, &n, NULL) && n == 15;
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    Log("reward: Lock & Load %s", ok ? "given to Shared Mods" : "could not be given (its file could not be written)");
}
static volatile LONG g_owed;   /* wins not yet in a report */
typedef void (*ReportFn)(void* json, const char* mission, void* record);
static ReportFn s_report;
static void ReportDetour(void* json, const char* mission, void* record)
{
    s_report(json, mission, record);
    uintptr_t api = Pointer(game + ENGINE_API), w = api ? Pointer(api + 0x128) : 0;
    LONG wins = InterlockedExchange(&g_owed, 0);
    if (!wins || !w || !json) return;
    void* (*list)(void*, const char*) = (void* (*)(void*, const char*))Pointer(w + 0x150);
    void* (*entry)(void*, int) = (void* (*)(void*, int))Pointer(w + 0x158);
    void (*number)(void*, const char*, uint32_t) = (void (*)(void*, const char*, uint32_t))Pointer(w + 0xF8);
    if (!list || !entry || !number) return;
    const struct { uint32_t mix; int amount; } pay[] = {{0xD7150EECu, c_payReq}, {0xEDF6EAF5u, c_payCommon}, {0xB1ED1C41u, c_payRare}, {0xDAC0E9DBu, c_paySuper}, {0x4C19589Fu, c_payMedals}};
    void* loot = list(entry(list(json, "hinaBossReward"), 0), "lootedItems");
    int at = 0;
    for (int i = 0; i < 5; i++)
        for (int left = pay[i].amount * wins; left > 0 && at < 40; left -= 10000)   /* an entry counts up to 10,000 */
        {
            void* e = entry(loot, at++);
            number(e, "mixId", pay[i].mix);
            number(e, "amount", (uint32_t)(left > 10000 ? 10000 : left));
        }
    Log("reward: %ld win(s) in the mission's report: %d requisition, %d common, %d rare, %d super samples, %d medals each (%d entries)", wins, c_payReq, c_payCommon, c_payRare, c_paySuper, c_payMedals, at);
}
static void RewardInit(const HfApi* api, HfMod* mod)
{
    int ok = api->code_matches(game + REPORT_BUILD, "48 89 5c 24 20 55 56 57 41 54 41 55 41 56 41 57 48 81 ec 80 00 00 00 48 8b 05") &&
             !api->hook(mod, game + REPORT_BUILD, (void*)ReportDetour, (void**)&s_report);
    Log("reward: %s", ok ? "ready: a win is paid at the end of the mission" : "OFF: the mission report could not be hooked");
}
