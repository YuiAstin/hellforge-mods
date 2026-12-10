# Stratagem voice lines (game build 25480438)

## Outcome (played, Portals 0.1.12 to 0.1.21)

A mod stratagem copies its base's 400-byte row, voice fields included. Four row fields carry them; 0 is none for each,
and clearing them in the mod's own row (api->stratagem_row) silences only that stratagem:

| Field | Who says it, when | Read at |
|---|---|---|
| +0xDC | the Helldiver, when the code is completed (a dialogue concept) | input matcher 0x66D8C0 |
| +0xE0 | the Helldiver, when it is thrown (a dialogue concept; the smoke strike's 26A8BCEB) | 0x66EE10, from the beacon code |
| +0xE4 | the announcer, when it lands (the smoke strike's 7273CE54) | 0x66E924, on to 0x5BDAA0 |
| +0xE8 | a line key for the throw and call-in readers (the smoke strike's 34F94DD8) | 0x6C65F0, 0xA90AE0, 0x6A6FE0 |

Played: clearing +0xE8 alone left the lines; clearing +0xDC, +0xE0 and +0xE8 left the announcer; with +0xE4 too the
Portal Anchor is silent and the smoke strike keeps its lines. HellForge's moved stratagem table points at the mod's own
row, so the write reaches the game. A live content reload rebuilds the row from the base: write it again (Portals
checks once a second). The dialogue lines reach QueueVoiceLine (0x13A0090) through 0x5BCA90; the announcer's through a
path that calls neither QueueVoiceLine nor PlayVoiceLine (0x139F930).

The notes below are the research as it went; the table above supersedes them where they differ.


## Answer

- The line comes from the StratagemInfo row: **+0xE8, a u32 voice-line key**. 0 means no line: every reader does
  `test edx, edx; je <skip>`.
- A mod stratagem copies its base row, so the Portal Anchor gets the smoke strike's key.
- Fix for the Portal Anchor only: once `api->stratagem_row(g_type)` is not 0, write `*(uint32_t*)(row + 0xE8) = 0`.
  This changes only the mod's own row. The smoke strike and other stratagems keep their lines.
- The key is not a Wwise event id. 0xE88DB96F is not in HD2Runtime's catalogue of 10,030 events. The VO system turns
  the key into a line for the speaker's voice.

## Where it is read

All three readers load `row = [0x37CB600 + type*8]` (type 0: the default row 0x37CB470). Then each runs
`edx = [row + 0xE8]`, and if it is not 0, calls PlayVoiceLine 0x139F930.

| function | site | when (inferred) |
| --- | --- | --- |
| 0x6C65F0 (called from ThrowThrowable 0x6C5BC0, 0x6C610F) | 0x6C743A..0x6C7481 | a thrown entity is released. It finds the entity in the beacon manager [0x3326D98] (records 0x4C, +0 type) and plays row+0xE8. Edx 0: jumps to the exit at 0x6C7486. An entity that is not a beacon takes a random roll (RNG 0x3483C38): the throwable record's +0x30 line or the fixed key 0xE88DB96F. |
| 0xA90AE0 (called from 0xA7DFC1, per avatar, +0x2C = type) | 0xA90BEA (row), 0xA9157F..0xA915AC | the avatar's stratagem throw: after ThrowThrowable (0xA91566) |
| 0x6A6FE0 (called from 0xA8F402 in system update 0xA8EC20, state 3) | 0x6A7940..0x6A7994 | an activation path without a throw. Types 7 and 0x80 take special branches first. |

- These are the only dword reads of +0xE8 in the 190 functions that reference the table, found with the lea/rip scan.
  find.py missed them: it matched only `[base + idx*8 + 0x37CB600]`, and these use `lea reg, table`.
- The dump's table is empty (0 of 150 pointers), because the rows load at run time from
  generated_stratagem_settings.dl_bin. So the smoke strike's key value needs a runtime read.

## Voice system

- Singleton [0x346D520]. PlayVoiceLine 0x139F930(sys, line key, speaker unit, ..., xmm3 delay).
- It skips a key already in its 128-entry recent list at sys+0x20E370: {key, key2, unit, expiry}.
- It resolves the speaker's voice (0x13A1000, 0x139F430, 0x139FAA0), then calls QueueVoiceLine 0x13A0090.
- QueueVoiceLine looks the line up through 0x11FA230 (voice hash, key, ...): a NULL record plays nothing. Then it
  queues the line in a 64-slot ring of 0x8158 bytes.
- In mode 1 it sends rpc_voiceover_queue_entry (0xEEBD4E06, 8 args) to target -2, the other peers (0x13A03F0..0x13A042E).
- Send-only wrapper: 0xBF2900. Receivers reach 0x13A0090 from 0x5BC540 and 0x5BCA90.

## Risks

- **Other stratagems:** none. Write the mod's row only. Never write a vanilla row or the default row at 0x37CB470:
  they are shared.
- **Co-op:** the thrower's game picks the line and broadcasts it, and the others play what they receive. So the
  thrower's row decides. The 0x6A6FE0 path may run on the host for a client's beacon; Portals needs the mod on every
  machine anyway.
- **Timing and reloads:** `stratagem_row` returns 0 until HellForge installs the rows. A live content reload
  rebuilds the row from the base (live_content.c `LiveStratagem` then `StratagemRow`), which brings the key back.
  Write it again on HF_EVENT_MODS_CHANGED and at each mission start, or write it every time you check.
- **Neutral line instead of silence:** copy +0xE8 from a vanilla row you prefer, through
  `[game + 0x37CB600 + type*8]`, read only. 0xE88DB96F is the generic key that 0x6C65F0 plays for non-beacon throws.
  What it says is unverified.
- **0x6C65F0 fallback:** only an entity the beacon lookup does not find gets the random grenade line. A found beacon
  with key 0 exits with no line.

## Runtime probe (to confirm)

1. Log `*(u32*)(row + 0xE8)` for type 74 (the smoke strike) and for the Portal Anchor at mission start. They should be
   equal and not 0.
2. Hook PlayVoiceLine 0x139F930 (entry: `48 89 5C 24 18 48 89 6C 24 20 57 48 83 EC 70`). Log edx (key), r8d (unit) and
   the return address (0x6C7486, 0xA915B1 or 0x6A7999). Throw the smoke strike, then the patched Portal Anchor. The
   Anchor should produce no call from these sites.
3. Optional: hook 0x13A0090 and log the 0x11FA230 result, to see the resolved line for each voice.

## Follow-up: the smoke line still plays (rows +0xDC and +0xE0)

**Answer:** a second path picks the smoke line: the dialogue system, fed a concept hash from the row. Fix: in the
Portal Anchor's own row, set **+0xE0 = 0** (the throw/use concept). Set **+0xDC = 0** too if the line when the code
is completed should also go. Both readers skip a 0 key (`test edx,edx; je`).

| step | function | what it does |
| --- | --- | --- |
| row +0xDC | 0x66D8C0 (input matcher), read 0x66DFDB, call 0x66DFF7 | the code is completed |
| row +0xE0 | 0x66EE10 (from beacon code 0x6A05D0, 0x6A2A30, 0x6A80C0, 0x6AA960, 0xB8A2A0), read 0x66EF2B, call 0x66EF47 | the stratagem is thrown or used. This matches the fixed -1.0 s before activation. |
| TriggerConceptAny | 0x5BE350 | the first eligible speaker of the dialogue manager [0x3326500] gets the concept |
| TriggerConcept | 0x5BEB80 | matches rules (0x5BE560), picks a line (0x5BEA70) and rolls its chance, then calls 0x5BCA90 (0x5BEE13) |
| SayDialogueLine | 0x5BCA90 | line table 0x31BEBC0: 0x8C records, +4 line key, +0x18 concept, +0x2C chance; then QueueVoiceLine |

- The logged keys 0x13538021 and 0x1D3A5089 are records 5467 and 5468. Both have concept 0x7273CE54, which no code
  holds as an immediate, so it comes from the row.
- The logged d14ac877 via 0x7A69C2 is a fixed key in 0x7A6660, not from the row.
- The line table is shared by every stratagem, so change only the Anchor's row.
- **Probe:** log the u32 at row +0xDC and +0xE0 for types 74 and 155; one should be 0x7273CE54. Hook 0x5BE350 and
  log edx and the return address (0x66DFFC or 0x66EF4C).

## Follow-up 2: the announcer line at beacon landing

**Answer:** the code alone does not show the announcer path. The event id must come from data, so the next step is a
runtime probe on the Wwise post (below).

**What was ruled out:**
- None of the orbital smoke bank's event ids appears in game.dll code: 0x6ADD7D2D (range 1000, 3.7 s, the likeliest
  announcement), 0x0F432487, 0x6ED69B5F, 0x77350E32, 0x8392526A.
- ActivateStratagemBeacon 0x6ABDB0 reads these row fields, none of them a sound: +0x3C, +0x70, +0x98/+0xA0,
  +0x128 bit 1, +0x130/+0x138 (per-payload offsets), +0x140/+0x148 (per-payload delays).

**Other row reads from 0xC0 to 0x10F** (all 190 functions that use the table):

| offset | where | use |
| --- | --- | --- |
| +0xC4 | 0x66D8C0, 0x66E220 | not identified |
| +0xCC | 0x6AE1F0 | spawn cap |
| +0xD0 | 0x6A2447 | stored to the avatar |
| +0xDC, +0xE0, +0xE4 | see the earlier sections | dialogue concepts (+0xE4: 0x66E924, then 0x5BDAA0) |
| +0xFC | 0x18DD171 | UI |
| +0x10C | | loadout |

- Not read anywhere: +0xD8, +0xEC, +0xF0, +0xF4, +0x100, +0x108.
- Correction: 0x7273CE54 is a response or group id that the rules reach, not the concept. The row's +0xE0 was
  0x26A8BCEB.
- The game's Lua wwise_trigger_event binding is 0xFC4C50.

**Probe:** hook AK::SoundEngine::PostEvent (by id) in wwise_pluginw64_release.dll, found by its mangled-name prefix.
Log the event id, the game object and the game.dll return addresses from 4 s before to 2 s after Anchor activation.
Then look for that id in the Anchor row words +0xC0..+0x10F and in the payload copy's 4 component records.

**Fix once the id is known:** clear that word in the Anchor's own row or in its own_all payload copy. Either change
affects the Anchor only.

## Also on the Orbital Smoke Strike's copy (Orbital Thunderstorm 0.2.0, played 2026-12-07)

- Clearing the same four words (+0xDC, +0xE0, +0xE4, +0xE8) in the copy's row, checked once a second, silenced its
  code, throw and landing lines too. The real smoke strike kept its lines.
- Its spotting round, with its row's `spawn_effect` and `flight_effect` at 0 and a lifetime of 0.01 s, left no
  shell or trail on the beacon (as Portals' call-in round).
