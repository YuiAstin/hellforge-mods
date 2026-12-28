# Game Bridge: Lua, C snippets, checks, soak runs and the guard (0.10.0)

Three things taken as ideas from the Bingus Development Harness (CowboyBingus, 0BSD); the code is our own.

## Lua in the game (the mod)

- `lua <code>`: one line of Lua in the game's own Lua state. An expression answers its values:
  `lua stingray.Application.build()` answers `release`. Errors and code that does not compile are answered, not thrown.
- `luafile <name>`: the code in `bridge\lua\<name>.lua`, for more than a line.
- The answer is cut at 900 characters; the whole of it is in `bridge\lua-out.txt`.
- How: lua51.dll names its functions. The state is taken from a `lua_pcall` the game itself makes on its thread, and the
  code runs right after the game's outermost call has returned.

## C in the game (the mod, 0.10.0)

- `run <name>`: `bridge\run\<name>.dll` is loaded, its `bridge_run` called once on the game's thread, and unloaded.
  `int bridge_run(const HfApi* hf, HfMod* mod, uintptr_t game, char* out, int room)`: the bridge's own `hf` and `mod`
  (so every SDK call a mod may make), game.dll's base, and room for its answer. `run/hello.c` is the pattern; build it
  with the bridge's own compile line (`-shared`, `-I<HellForge>/native/mod-sdk`).
- For trying a call or reading a record at today's offsets without a restart. Lua is for what the engine's own Lua
  can see.
- A fault in the snippet (a bad pointer, a bad instruction, a division by zero) is answered as an error with the place
  (`fault C0000005 at fault.dll+0x101D, touching 0x10`) and the game goes on: the thread's registers are put back to
  just before the call. What the code did before the fault stands, and a faulted DLL is not unloaded. A snippet sets
  no hooks.

## The Helldiver and the session (the mod, 0.10.0)

- `me`: its entity, health, life state, place, the entity and resource in hand, and whether `safe` is on.
  Not yet: rounds left and statuses.
- `where` and `me` find the Helldiver by themselves (the events that told do not come on the ship while the window is
  in the background).
- `safe on|off`: every hit on the Helldiver is cancelled before it lands (HellForge's damage event), so a test is not
  ended by a patrol. It says how many hits it kept off.
- `frames <seconds>`: frames counted for that long (1 to 120): average fps, 1% low, the worst frame, frames over 33 ms
  and over 100 ms. Before and after a change, or with a mod on and off.
- `burst <name> [count] [ms between] [width]`: up to 40 screenshots one after another
  (`shots\<n>-<name>-01.jpg` ...), for an effect or an animation. Defaults 8, 150 ms, 640 wide.
- `wheel <notches>`: checked, it scrolls the armoury's list.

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
| `wait ship\|mission`, `wait "<command>" "<regex>" [--timeout s]` | Until the game is there, or the command's answer matches |
| `log <mod> [-n lines] [--grep regex]`, `log <mod> --mark`, `log <mod> --new` | A mod's log in the newest session: its end, or what came since the mark |
| `install <mod folder> <folder or tar> [--ship\|--mission]` | A build put into `HellForge\mods` (only with the game closed), then started |
| `check begin <file>`, `check tick`, `check report` | A file of steps and what is expected |

**The guard** copies every file in `HellForgeMods` (the mods' settings) and the test checklist, with a hash of each
(`--profile` adds the player's profile). `restore` puts back each file whose hash changed, checks the hash again and
lists what it restored, what failed and what is new. A new file is left where it is.

**A soak** is a number of sessions of one kind: start, to the ship (or a mission), stay `dwell` seconds, stop. Each
session is a row in `state/soak-runs.tsv`: how far it got, how long it was observed, how it ended. `report` counts
crashes for each observed hour and by signature. A step runs at most 150 s (the device shell allows about 170), so
`soak tick` is called again until it answers `"phase": "done"`; the guard is restored then.

**A check** is a text file, a step a line (`checks/bridge-self.check` lists them all, `checks/kit-macchiato.check`
is a kit's): before the start `kit <id>` (picked in kits.ini; the guard puts the player's own back), `start
ship|mission`, `profile`; then `cmd <command>` or `lua <code>` followed by `expect <regex>` (the answer was ok and
matches) or `fails <regex>` (an error that matches), `until <seconds> <command> => <regex>`, `log <mod> <regex>` (in
that mod's log this session), `sleep <seconds>`, `shot <name>`. `begin` saves the guard and starts the game; `tick`
runs steps for at most 150 s and is called again until `"done": true`; the last one stops the game, restores the guard
and answers what passed, what failed with what was seen, and how the session ended. A crash fails the check.

**A crash's signature** is the place and the code from HellForge's session log (`game.dll+0x827c17 c0000005`), with
what it read or wrote and the first modules on the stack outside the game. A game that ended without being asked is
`early`.

Checked 2026-12-28: Lua (values, a compile error, a thrown error), a changed kits.ini restored by `stop`'s guard, a
two-session soak at the ship, and the signatures of five past crashes.

Checked 2026-12-28 (0.10.0): `bridge-self.check` 13 of 13 in a mission (run hello, a faulting snippet three times in
one session with the game going on, frames, burst, wheel, safe, log); `safe`: an explosion at the Helldiver's feet
took 100 health with it off and none in three more with it on; `me` and `where` on the ship in the background; the
wheel in the armoury's list; `install` of the bridge's own build then to the ship; `kit-macchiato.check` (the kit
picked, kits.ini put back by the guard).
