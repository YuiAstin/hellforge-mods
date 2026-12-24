/* What a win pays: requisition, samples and medals, saved by the session's backend with the mission's own loot.
 *
 * The saving is kb_wallet.h's: each currency up to the player's limit for it. EXP is not loot: the backend works it out itself.
 * In co-op each machine pays its own player. */
#include "kitbase/kb_wallet.h"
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
/* a win: owed now, paid with the mission's report */
static void RewardWin(void)
{
    int ok = KbReward(KB_REQUISITION, c_payReq) + KbReward(KB_COMMON, c_payCommon) + KbReward(KB_RARE, c_payRare) + KbReward(KB_SUPER, c_paySuper) + KbReward(KB_MEDALS, c_payMedals);
    Log("reward: %s", ok ? "a win: paid when the mission ends" : "nothing owed (off, or every amount is 0)");
}
