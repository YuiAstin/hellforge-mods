# Finding a loaded resource's bytes by its id (the Helldiver's state machine)

How a HellForge C mod gets the in-memory address of a loaded Stingray resource from its type and name, instantly,
instead of scanning the process. Worked for the Helldiver's animation state machine, which the Swing Probe edits in
memory. Build **25480438**. Addresses are **helldivers2.exe RVAs** unless they say game.dll.

Tags: **[code]** read from code bytes (HellForge's function map and source, the game.dll dump); **[data]** seen in the
Swing Probe's logs or the decoded file; **[guess]** inferred, needs the in-game test below.

## Summary

- **Route A (recommended): ask the engine's resource manager.** On the game thread: `CanGetResource(type, name)`, then
  `ResourceManagerGet(manager, &type, &name, &resolved)` with `manager = [[exe+0x1A10208] + 0x3F8]`. Both functions are
  mapped by HellForge with code patterns; the call takes microseconds. [code] for the calls; [guess, strong] that the
  result is where the file's bytes start.
- **Route A's fallback: the quick pass.** In five Swing Probe sessions the state machine's bytes always started at
  **+0x80 from a 64 KB boundary**. Reading 8 bytes at `boundary + 0x80 + 0x236798` for every 64 KB boundary of every
  readable region of at least 11 MB is a few hundred thousand tiny reads instead of 12 GB. [data]
- **The full scan stays as the last resort.**
- **Route B (not built): from the unit.** The unit object's +0x30 leads to its resource name, and its vtable +0x1B0
  gives the state machine instance. Where the instance keeps its resource pointer is unknown. [code] for the first two,
  [guess] for the rest.
- Swing Probe 0.7.0 (branch `research-resource-lookup`) tries A, then the quick pass, then the scan, and logs all
  three addresses so one session confirms or refutes A.

## The resource

| | Value | Tag |
|---|---|---|
| type (state machine) | `0xA486D4045106165C` | [data] |
| name (the Helldiver's) | `0x4D1C334D294DFA97`, in archive `18235e0c9ec0e636` | [data] |
| file size | `0xACC9C0` (11,323,840 bytes, `helldiver_sm.bin`) | [data] |
| first 16 bytes | `16 00 00 00 1f 00 00 00 50 00 00 00 0f 05 00 00` (31 layers, layer table at +0x50, 1295 events) | [data] |
| state 323's clip list (layer 8) | file offset **`0x236798`**: state record at `0x2366F0`, clip offset `+0xA8` | [data], computed with `dec.py` |

Every Swing Probe target offset (`kTargets`, `kIkWeight`) is relative to that clip list. So
`file start = clip list - 0x236798`.

The scan's results so far ("state 323's clip list at ..."), minus `0x236798`:

| Session | Clip list | File start |
|---|---|---|
| 891901e9 | `1ff89676818` | `1ff89440080` |
| d1e53c24 | `1388ccc6818` | `1388ca90080` |
| e1bf0f73 | `22609236818` | `22609000080` |
| a0ab3b28 | `1d08d936818` | `1d08d700080` |
| 23a40365 | `1f788016818` | `1f787de0080` |

The file is always one contiguous copy, at +0x80 of a 64 KB boundary: an allocation of its own with a 0x80-byte
header in front. The engine reads the file into one buffer and patches it in place, as Bitsquid formats are
designed. The stale pointers that animation-system.md notes in the constraint records fit this. [data] for the
layout; [guess] for the header.

## Route A: the resource manager

### The functions

| Function | RVA (exe) | Signature | code_matches pattern | Tag |
|---|---|---|---|---|
| `CanGetResource` | `0x321930` | `uint8_t (uint64_t type, uint64_t name)` | `48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D C3 E8 6E 01 48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00` | [code] |
| `ResourceManagerGet` | `0x5F2290` | `void* (void* manager, const uint64_t* type, const uint64_t* name, uint64_t* resolved)` | `4C 89 44 24 18 48 89 54 24 10 53 55 56 57 41 55 41 56 41 57 48 83 EC 30 44 8B 99 C0 02 00 00 33 F6` | [code] |
| `ResourceManagerCanGet` | `0x5F2160` | `uint8_t (void* manager, const uint64_t* type, const uint64_t* name)` | `40 53 41 56 41 57 48 83 EC 30 48 8B 02 48 8B D9 8B 89 C0 02 00 00 45 33 C9 4D 8B F8 4C 8B F2 85 C9` | [code] |
| EngineCore cell | `0x1A10208` | a pointer to the engine core | proven by the `CanGetResource` pattern (its `48 8B 0D C3 E8 6E 01` is `mov rcx, [rip → 0x1A10208]`) | [code] |

The functions and patterns are HellForge's own (`mappings/functions.json`; SDK `hf_fn_CanGetResource`,
`hf_fn_ResourceManagerGet`). HellForge's live-data code calls `CanGetResource` through the Application table
(`[game.dll+0x3326308]+0x10`, exe `0x27C9E60`, slot `+0x388`) after checking its bytes. game.dll itself calls that slot
with a type hash in `rcx` and a name in `rdx`, so the by-value signature holds (game.dll `0x13026EB`). [code]
`ResourceManagerGet` is what `Application.get_animation` and 25 other Lua bindings call; it takes the manager's lock
(`+0x2D8`) and follows resource overrides (`+0x2E8`). [code]

### Which object is the manager: EngineCore +0x3F8, not +0x400

The SDK's `HfEngineCore` labels `+0x3F8` "overrides" and `+0x400` "resource_manager". The code says otherwise:

- `CanGetResource` and `ClearResourceOverride` load `[EngineCore]`, then `mov rcx, [rcx+0x3F8]`, and pass that to the
  `ResourceManager*` functions. Those functions read `+0x2C0` (count), `+0x2D8` (lock) and `+0x2E8` (overrides) of
  it. [code]
- `PackageHasLoaded` loads `[EngineCore]+0x400`, then `+0x208` (the package store). So `+0x400` is the package
  manager. [code]

Pass **`[EngineCore + 0x3F8]`** as `manager`. The SDK comment on `ResourceManagerGet` ("EngineCore +0x3F8") is
right; the struct's field names are misleading. Worth reporting upstream.

### The call sequence (C)

```c
#define SM_TYPE UINT64_C(0xA486D4045106165C)
#define SM_NAME UINT64_C(0x4D1C334D294DFA97)
typedef uint8_t (*CanGetFn)(uint64_t type, uint64_t name);
typedef void* (*GetFn)(void* manager, const uint64_t* type, const uint64_t* name, uint64_t* resolved);

/* once, after HF_EVENT_GAME_LOADED */
uintptr_t exe = hf->module_base("helldivers2.exe", NULL);
CanGetFn canGet = hf->code_matches(exe + 0x321930, "48 83 EC 28 48 89 4C 24 38 4C 8D 44 24 30 48 8B 0D C3 E8 6E 01 "
                                   "48 89 54 24 30 48 8D 54 24 38 48 8B 89 F8 03 00 00") ? (CanGetFn)(exe + 0x321930) : NULL;
GetFn get = hf->code_matches(exe + 0x5F2290, "4C 89 44 24 18 48 89 54 24 10 53 55 56 57 41 55 41 56 41 57 48 83 EC 30 "
                             "44 8B 99 C0 02 00 00 33 F6") ? (GetFn)(exe + 0x5F2290) : NULL;
/* (or hf_fn_CanGetResource(self) / hf_fn_ResourceManagerGet(self) on a HellForge that maps them) */

/* on the game thread (on_game_thread or an event), once the Helldiver exists */
uintptr_t core = 0, manager = 0;
hf->read(exe + 0x1A10208, &core, 8);
if (core) hf->read(core + 0x3F8, &manager, 8);
if (canGet && get && manager && canGet(SM_TYPE, SM_NAME))       /* never call get on a resource that is not loaded */
{
    uint64_t type = SM_TYPE, name = SM_NAME, resolved = 0;
    uintptr_t data = (uintptr_t)get((void*)manager, &type, &name, &resolved);
    uintptr_t lists = data + 0x236798;                            /* state 323's clip list, if data is the file start */
    /* check before writing: the 80-byte clip list, as the scan does (Verify in swing_probe.c) */
}
```

| Step | What can go wrong | Confidence |
|---|---|---|
| Patterns match | A different build: both refuse, fall back | [code] |
| `manager = [[exe+0x1A10208]+0x3F8]` | none known; proven by the wrapper's bytes | [code] |
| `canGet` first | Stingray's `get` raises a fatal "resource not loaded" error for a missing resource; the guard avoids it | [code] for the wrapper; [guess, strong] for the fatal error (Stingray behaviour) |
| `get` returns the file's bytes | It could return a wrapper object instead. The probe then looks for a pointer to the bytes in the object's first 0x100 bytes | [guess, strong] |
| Overrides are followed | If a mod overrides this name (HellForge live data, a patch-as-new-name kit), `get` returns the override's bytes: the copy new units use. `resolved` says which name it found | [code] |
| Thread | `get` takes the manager's lock; call it on the game thread anyway | [code] |

Generalising: any resource whose type and name you know (clips `0x931E336D7646CC26`, units `0xE0A48D0BE9A7453F`,
bones, materials) comes back the same way. For a unit, a unit's state machine name is at +0x20 of the unit resource
and its bones at +0x08, so `get(unit type, unit name)` then `+0x20` gives the state machine name without knowing it.
[format] for the offsets; [guess] that they read the same in memory.

## Fallback: the quick pass

For each committed, readable region of at least `0xACC9C0` bytes, for each 64 KB boundary `b` in it: read 8 bytes at
`b + 0x80 + 0x236798`; if it is `0x392084A6E95789F2` (the list's first clip), run the full check. About 190,000
8-byte `ReadProcessMemory` calls for 12 GB: well under a second. [guess] for the timing. It relies on the
allocation pattern above: true in all five logged sessions [data], but not guaranteed by any code read.

## Route B: from the Helldiver's unit (not built)

- `UnitResourceName` (exe `0x1FC120`, `48 83 EC 28 E8 97 17 EA FF 48 8B 40 30 48 8B 00 48 83 C4 28 C3`):
  `UnitFromHandle(unit)`, then `[[obj+0x30]]` is the unit resource's name. So `obj+0x30` points at a per-resource
  record whose +0 is its name. That record may also hold the resource's data pointer. [code] for the read; [guess] for
  the rest.
- `UnitHasAnimationStateMachine` (exe `0x2016B0`) calls the unit object's vtable `+0x1B0`, which returns the state
  machine instance (NULL for none). The instance must reach the resource's layers and states, so a pointer into
  `[file start, file start + 0xACC9C0)` should be in it. [code] for the call; [guess] for the pointer.

To find it, in a probe after route A has given `data`: read the first 0x400 bytes of the instance and of `[obj+0x30]`,
and log every 8-byte value inside `[data, data + 0xACC9C0)`. It is worth doing only if route A's answer differs from
the unit's own machine, for example a unit given another machine by `set_resource_override` after it was spawned.

## Verify in a probe (Swing Probe 0.7.0)

The probe logs, in order (`mod-yui.swing-probe.log`):

1. `fast lookup: ResourceManagerGet(<manager>, state_machine, 4d1c334d294dfa97) = <data> (resolved ...) in N us; first bytes ...`.
   The first four words should be `00000016 0000001f 00000050 0000050f`.
2. `FAST: the file starts there; state 323's clip list at <data+0x236798>`, plus the allocation and region of `data`.
   Or `FAST (one step): ...` if it was a wrapper, or a line saying the clip lists are not there.
3. With `verify_scan = 1` (the default in 0.7.0): `quick pass (64 KB boundaries + 0x80): found after N reads in T s`,
   then the full scan's usual `state 323's clip list at <addr>` and its region.
4. `COMPARE: fast data <data> + 0x236798 = <x>; scan <addr>: SAME`.

**Route A is confirmed by one `SAME`** and a header match. Then set `verify_scan = 0`, or take the scan out. If the
line says `DIFFERENT`, both copies passed the full check: the engine holds two. Keep the one `get` returns, because it
is what spawns use, and test which one the swap changes.

Mode 1 waits until the comparison scan ends: a swapped list would not match the scan's check.

Built with zig cc (`-Wall -Wextra -Werror`); not played yet.

## Still needs an in-game test

- That `get` returns the file start (step 2 above), and that it does so on the ship and in a mission.
- That `canGet` is already 1 when the Helldiver unit exists. The probe retries each second for 20 s, then scans.
- The quick pass's timing and hit.
- Route B, only if needed.

## Sources

- HellForge `mappings/functions.json` and `native/mod-loader/live_data.c` (dev-kit, this build): the functions,
  patterns, Application table slots.
- game.dll dump (`dumps/game.dll.25480438.dump`): calls through `[EngineApi]+0x10` slots, `+0x388` at `0x13026EB`.
- `helldiver_sm.bin` decoded with `dec.py`: state 323's record and clip list offset.
- Swing Probe 0.5.1-0.6.2 session logs: the scan's addresses.
- No helldivers2.exe image dump was on hand for this note. The exe facts are from HellForge's patterns and comments,
  not from a disassembly of `ResourceManagerGet`'s body.
