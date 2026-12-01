> Static analysis of a memory copy of game.dll (build 25480438, dumped by `probes/image-dump`), started from the P-12L Stim Missile mod's guard patterns. Route (b) below was **tested in game** with `mods/lock-stim-test` 0.1.3 (2026-11-07); route (a) is still static analysis only.

## Confirmed in game: stimming a Helldiver from mod code

`game.dll+0x11C9D70(giver descriptor, target entity)` (`void(void*, uint32_t)`, game thread) gives the full dart stim: a press called it on the local Helldiver and HF_ON_HEAL reported the heal 0.3 s later. No stim was used up.

- **The giver descriptor:** avatar manager `[game+0x3326D20]`, its u32 map at `+0xF8` (`{slots, count, empty, multiplier}`, probed `(key * mult + i) & (count - 1)`, as game.dll+0x172F670 does; 16 slots in solo) keyed by the giver's **Helldiver (avatar) entity**, then the descriptor at `+0x110 + index*8`. Check `[descriptor+8] == avatar`.
- **Use the avatar, not the player.** `HfPlayerEvent.entity` is the player entity, which is not in that map (this was the first two failures). `HfWeaponEvent.avatar` (HF_ON_WEAPON) carries the avatar, and it arrives on its own at mission start.
- **Keys:** HellForge uses F5 and F8 (the editor), so test keys should avoid them.
- **What does not work:** `apply_status(…, 25 or 29, …)` is refused: HellForge's apply_status only takes its own short list of statuses.
- **Code pins checked first** (matched build 25480438): 0x11C9D70 (entry), 0x13AD9A5 (the dart's own call, which shows the `+0x110` layout). Their bytes are in `mods/lock-stim-test/src/lock_stim_test.c`.

Not tested yet: stimming a teammate (the target is a parameter; host only), stimming an enemy, the stim flag on a projectile row (route (a): row `+0xFC` bit 0), and the inventory-stim variant (status 27, uses a stim up).

---

# P-11 stim dart: how it stims (game.dll build 25480438, static analysis)

Image: memory dump (file offset == RVA). The dump was taken with HellForge loaded, which matters in two places:
- HellForge moved the ProjectileType -> row pointer table from vanilla `game+0x37C7670` to a block it allocated at
  `game+0xD7B6000` and rewrote every reader's displacement (hf/native/mod-loader/projectile_sites.h lists them).
  That is why the code below shows `[rcx+rax*8+0xD7B6000]`. Pins wildcard that displacement.
- The rows are on the heap, so the dump does not contain the P-11 row; the +0xFC=3 value comes from the P-12L log.

Confidence tags: **[proven]** = read directly from code; **[inferred]** = my reading of the code, not checked live.

## 1. What makes a projectile a stim

- **Flag: `ProjectileSettings` row `+0xFC`, bit 0 (value 1)** [proven]. In `HfProjectileSettings` this byte falls
  inside `_unknown_A0[112]` (+0xA0..+0x10F), at offset 0x5C into that array. Suggested name: `flags` (u8/u32), bit0 = `stim`.
- Bit 1 (value 2) is a separate flag, read at 0x13A8B41 in the projectile update (0x13A8855 function). When it is set, each
  live shot creates or updates an object through 0x12AAE80 using row +0x80 (a resource) and +0x100..+0x108 [proven read;
  purpose inferred: an attached effect or sound]. The P-11 has 3 = both bits.
- **P-11 projectile type = 318** (HellForge reference_data.h `{318u, 26,...} /* P-11 Stim Pistol */`; agrees with the
  P-12L log "impact override=318"). Its DamageInfo is 0 (P-12L log), so it deals no damage.
- I found no code that compares against type 318. The `0x13E` literals in 0x1762D30 and 0x1766B10 are generic
  enum/name -> type switch tables. 0x112AC11 `cmp esi,0x13e` is an avatar state-machine event switch, not a projectile type.
  The behaviour is **row data only** [proven for the impact path].

### Impact chain (projectile pool system = `[game+0x347CF38]`; r15 = system, rdi = slot, r14 = hit record `system+0x4D040+slot*0xC8`)
Function containing it: the projectile hit-processing function (pdata chunk 0x13AC2DB..0x13AFCD1; real entry is earlier, chained unwind).

1. 0x13AD161: hit actor r12d -> hit entity, stored in `[rsp+0x64]` (via 0xFD9980). A repeat hit on the same actor
   (`hit+0x3C`) is skipped. Helldivers are not filtered out as targets here [proven].
2. 0x13AD7C8: `call 0x129DC30` builds the damage/hit result (0x24 bytes at rbp+0x3E0). **0x129DC30 is hooked in this
   image** (jmp out of the image), so its original entry bytes are unknown. The result's +0x1C byte is copied to
   `[rbp+0x3FC]` and forced to 1 when `hit+0x7C != 0`. The +0x1C byte is set when the projectile's remaining
   penetration/energy runs out, so it reads as "this hit stops the projectile" [inferred from 0x129CB40..0x129CB52].
3. **0x13AD858** `test byte [row+0xFC],1`. If set: `mov byte [r14+0xB8],1` (hit record: shot consumed or ended
   [inferred]) and result+4 = 1.0f, then `call 0x129DD30` (apply the hit/damage).
4. 0x13AD8A1: `call 0x606E80(players=[game+0x3326468], &out, creditor=[r14])` maps the creditor to that player's avatar
   entity. That entity is then looked up in the avatar manager `[game+0x3326D20]` (+0xF8 hash) to get an index (ebx).
5. 0x13AD8D9: the stim branch runs only if `[rbp+0x3FC]` (step 2) **and** `row+0xFC` bit 0 (0x13AD90A) are set.
6. **Shooter is a Helldiver** (its avatar descriptor `[mgr+0x110+idx*8]` has `+0x14 & 1`):
   **0x13AD9B7 `call 0x11C9D70(giverDescriptor, targetEntity=[rsp+0x64])`** <- the real STIM_DISPATCH.
   (The P-12L pattern `8B 54 24 64 E8 ?? ?? ?? ??` is NOT unique. Its first match, 0x695E12, calls 0x6990D0 and has nothing
   to do with stims. The second match, 0x13AD9B3, is the stim one.)
7. **Shooter not resolvable to an avatar**: the source entity `hit+8` is looked up in the manager `[game+0x3326D18]`
   (+0x30 hash, +0x48 descriptors). If found and active: **0x13ADA3A `call 0x11C9E70(descriptor, target)`**.

**Requirements**: the shooter must resolve to a live Helldiver (creditor -> player -> avatar), or `hit+8` must be in
manager 0x3326D18. **The target is not required to be a Helldiver** in the dispatch [proven]. What the heal and status
calls do to an enemy is unknown: heal goes through the health manager, statuses through the script event below.

## 2. The "apply stim" functions

### 0x11C9D70  StimFromOther(void* giverAvatarDescriptor, uint32 targetEntity)  [proven]
- rcx = avatar descriptor: `[[game+0x3326D20] + 0x110 + i*8]`, where i comes from the hash at mgr+0xF8 keyed by the
  giver's entity. This is the same lookup as HellForge actions.c:292. Needs `[rcx+8]` = the giver entity (valid).
- It sets the giver's avatar record `mgr + 0x53DCA0 + i*0x1238` = 1 ("remote stim") and `+0x53DCA4` = target. It then
  calls **0x11C9440(rcx)** and afterwards resets +0x53DCA0 to 0 and +0x53DCA4 to the invalid id `[0x348457C]`.
- No host or side check inside. Runs on the game thread (it is called from the projectile update).

### 0x11C9440  UseStim(void* avatarDescriptor)  [proven unless noted]
Shared by the inventory self-stim and the dart. Reads the remote flag r14b = `+0x53DCA0` and the target ebx = `+0x53DCA4`.
- Stat `stims_used` (hash 0xC8256789) +1 for the descriptor's player (`[desc+0x10]`) via 0x62C930 (`[game+0x3326AE0]`).
- **Remote flag 0 (inventory stim)**: decrements the stim count in the inventory manager `[game+0x3326738]`: hash +0x28,
  records `[mgr+0x58] + idx*8 + 4` (u32 count). The decrement is skipped when the count is 0, and the rest still runs.
  **Remote flag 1 (dart)**: no stim is consumed.
- Target == invalid -> return. If target != giver: a loop over `[game+0x3326E68]+0x3228` entries of kind 0xF1 calls
  0x13F26F0(..,0x1B) (objective/counter [inferred]).
- Heal: if the target is in `[game+0x3326588]`'s +0x4B8 map -> 0x91E500(healthMgr=[game+0x3326688], target, 1.0f) +
  0xBE8650 (+ 0x5BDB50 extra). Otherwise -> 0x91EFF0(healthMgr, target, 0.01f, target==giver) + 0xBE4780.
- Statuses, each through **0xBEBDE0(scriptCtx, target, status, 0, 1.0f, giver, giver)**. This is a script event
  dispatch (0xBDE430, hash 0xAAC61EDF), **not** the 0x129F170 status queue that HellForge apply_status uses. The order:
  - **27 stim_heal** (inventory) or **28 stim_pistol_heal** (remote flag set) — 0x11C99DC
  - **26 stim_stamina**
  - **0x11C9A11: `IsBoosterActive(0x856D40, edx=11 /*CombatDrugs = Experimental Infusion*/)`** -> **29
    stim_combat_drugs** (plus an extra script event 0xFCB9FBBF carrying 29), otherwise **25 stim_fx**.
    (Status names are from hd2rt/domains/status_catalog.lua.)
- If the target is a Helldiver: 0x607040 -> local-player UI feedback (0x1348370, or script event 0x85E22DD3).
- If the target has a `[game+0x3326610]` component and status 64 is not active (0x69B1F0 on `[game+0x3326620]`):
  0x975960 + 0xBE1A70 (unidentified; likely clears an injury or bleed [inferred]).
- Status 30 (stim_cooldown) is not applied here.

### Self-stim path [proven]
0xA8D5E0 (per-avatar stim behaviour at avatar mgr +0x53DC98 + i*0x1238) writes the chosen target to `+0xC`
(= +0x53DCA4) at 0xA8D7CB. Target == self picks animation 0xA49, otherwise 0xA4A. So an inventory stim can target
yourself or a teammate. The avatar animation-event handlers then call 0x11C9440 at 0x11254F1, 0x11257FB and 0x1125929,
with the remote flag 0 (consumes a stim, status 27).

### 0x11C9E70  StimFromNonAvatar(void* descriptorOf0x3326D18, uint32 target)  [proven]
Same heal path. Statuses 28, 26, 25 (**no Infusion check**), source = `[desc+8]`. No stat, no inventory.
A third variant, 0x11CA0F0 (one caller, 0x111C4F3), takes its target from `[game+0x3326588]` +0x4E0 record +0xC and
applies 28, 26, 25.

## 3. Practical answers

- **add_projectile with base 318**: HellForge's ProjectileRowsBuild memcpy's the full 272-byte base row and then rewrites
  only the type, visuals and damage. +0xFC is kept, so **the copy stims** [proven from code + loader source].
- **Setting bit 0 on another row** (your own row via projectile_row): the same branch fires for any type. Caveats:
  - The stim runs only on the hit where result+0x1C is set (the shot stops), or when hit+0x7C != 0. A shot that
    penetrates a soft target may not stim it [inferred].
  - Bit 0 also forces hit+0xB8 = 1 and result+4 = 1.0f before damage is applied (it may end the shot at the first
    hit, or change damage scaling) [inferred].
  - Pellets: each pellet that hits a target runs this path separately, so one shotgun shot can give several stims and
    several `stims_used` counts. No stims are consumed.
  - The shooter must be a Helldiver via the creditor. HellForge spawn_projectile fires "as the local Helldiver's", so it
    qualifies [inferred].
  - Prefer editing your own added rows. Changing a vanilla row changes every weapon that fires it.
- **Explosions**: explosions do not go through this projectile hit path, and I found no stim flag in explosion code
  (I did not search exhaustively). Use route (b) from an explosion hook instead.

## 4. Pins (all verified unique with find() in this image)

| what | RVA | pattern |
|---|---|---|
| STIM_FLAG_1 (sets hit+0xB8, result+4) | 0x13AD849 | `48 8D 0D B0 27 C5 FE 48 8B 84 C1 ?? ?? ?? ?? F6 80 FC 00 00 00 01 74 12 41 C6 86 B8 00 00 00 01 C7 85 E4 03 00 00 00 00` |
| STIM_FLAG_2 (branch gate) | 0x13AD8FB | `48 8D 0D ?? ?? ?? ?? 48 8B 84 C1 ?? ?? ?? ?? F6 80 FC 00 00 00 01 0F 84 2E 01 00 00` |
| STIM_DISPATCH (avatar shooter) | 0x13AD9A5 (call at +0x12 = 0x13AD9B7) | `48 8B 8C D0 10 01 00 00 F6 41 14 01 74 0E 8B 54 24 64 E8 ?? ?? ?? ?? E9` |
| STIM_DISPATCH (non-avatar) | 0x13ADA2D (call at 0x13ADA3A) | `B8 FF FF FF FF 8B C8 8B D7 49 8B 0C CC E8 ?? ?? ?? ??` |
| StimFromOther entry | 0x11C9D70 | `40 56 48 83 EC 30 8B 41 08 48 8B F1 3B 05 ?? ?? ?? ?? 0F 84 DC 00 00 00 48 89 5C 24 40 45 33 C9` |
| UseStim entry | 0x11C9440 | `48 85 C9 0F 84 DB 07 00 00 48 8B C4 48 89 48 08 41 55 48 81 EC A0 00 00 00 F6 41 14 01 4C 8B E9 0F 84 B5 07 ?? ?? ?? ??` |
| StimFromNonAvatar entry | 0x11C9E70 | `48 85 C9 0F 84 71 02 00 00 48 89 5C 24 18 55 48 83 EC 50 F6 41 14 01 8B DA 48 8B E9 0F 84 4E 02 00 00` |
| Infusion (booster 11) choice | 0x11C9A11 | `BA 0B 00 00 00 E8 ?? ?? ?? ?? 84 C0 74 64 8B CB C7 84 24 B0 00 00 00 1D` |
| BeginStim target write | 0xA8D7C2 | `4D 85 E4 74 0F 41 8B 04 24 41 89 45 0C 44 8B 05 4A 64 9F 02` |
| Projectile type select (P-12L IMPACT_SELECT) | 0x6414D2 | `8B 87 B0 00 00 00 85 C0 75 0A 48 8B 41 48 8B 80 24 04 00 00` |

Notes on the P-12L leads:
- IMPACT_SELECT 0x6414D2 is in the weapon fire path. It picks the shot's projectile type: weapon instance +0xB0
  (override) if non-zero, otherwise weapon settings `[[rcx+0x48]+0x424]`, stored to `[r13+0x34]`. It is not part of the
  stim impact path.
- MODE_PAYLOAD at 0x615B15 is **hooked in this image**: 0x615B23 is `jmp 0xD7B0200` + 8 NOPs, which replaced
  `41 8B 85 40 02 00 00 85 C0 44 0F 45 E0` (inferred original). The `+0x248` half survives at 0x615B30
  (`49 8B 85 48 02 00 00 48 85 C0 48 0F 45 D8`, unique).

## Verdicts
- **Route (a)**: works. Set bit 0 of row+0xFC on your own projectile row, or base it on 318. Pure row data. Limits:
  the shooter must be a Helldiver, and the stim fires only on the stopping hit.
- **Route (b)**: works. Call `0x11C9D70(giverAvatarDescriptor, targetEntity)` on the game thread (on_game_thread tick)
  as host, with the local Helldiver's descriptor as the giver. You get the full vanilla dart effect: heal, statuses 28,
  26, and 25 or 29 by booster, plus the stat. No stim is consumed. To consume one (status 27 instead of 28), write the
  target to the record's +0x53DCA4, keep +0x53DCA0 = 0, and call 0x11C9440 yourself.
