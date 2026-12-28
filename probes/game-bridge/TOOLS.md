# Game Bridge: Lua, soak runs and the guard (0.9.0)

Three things taken as ideas from the Bingus Development Harness (CowboyBingus, 0BSD); the code is our own.

## Lua in the game (the mod)

- `lua <code>`: one line of Lua in the game's own Lua state. An expression answers its values:
  `lua stingray.Application.build()` answers `release`. Errors and code that does not compile are answered, not thrown.
- `luafile <name>`: the code in `bridge\lua\<name>.lua`, for more than a line.
- The answer is cut at 900 characters; the whole of it is in `bridge\lua-out.txt`.
- How: lua51.dll names its functions. The state is taken from a `lua_pcall` the game itself makes on its thread, and the
  code runs right after the game's outermost call has returned.

## tools/bridgectl.py (the shell side)

Runs where the HellForge folder is mounted, standard library only, and prints one JSON object a command.

| Command | What |
|---|---|
| `play [--mission]` | Saves the guard, starts a session through the watcher, to the ship (or into Gehenna's first mission) |
| `cmd "<command>" ...` | Bridge commands with numbers of their own, and their answers |
| `lua "<code>"` | The bridge's `lua` |
| `stop [--keep]` | Stops, says how the session ended, puts the guarded files back |
| `guard save\|restore\|status [--profile]` | The guard by hand |
| `soak begin <label> [--cycles n] [--dwell s] [--mission]`, `soak tick`, `soak report [label]` | A soak run |
| `classify [n]` | How the last n sessions ended |

**The guard** copies every file in `HellForgeMods` (the mods' settings) and the test checklist, with a hash of each
(`--profile` adds the player's profile). `restore` puts back each file whose hash changed, checks the hash again and
lists what it restored, what failed and what is new. A new file is left where it is.

**A soak** is a number of sessions of one kind: start, to the ship (or a mission), stay `dwell` seconds, stop. Each
session is a row in `state/soak-runs.tsv`: how far it got, how long it was observed, how it ended. `report` counts
crashes for each observed hour and by signature. A step runs at most 150 s (the device shell allows about 170), so
`soak tick` is called again until it answers `"phase": "done"`; the guard is restored then.

**A crash's signature** is the place and the code from HellForge's session log (`game.dll+0x827c17 c0000005`), with
what it read or wrote and the first modules on the stack outside the game. A game that ended without being asked is
`early`.

Checked 2026-12-28: Lua (values, a compile error, a thrown error), a changed kits.ini restored by `stop`'s guard, a
two-session soak at the ship, and the signatures of five past crashes.
