# Helldivers 2 particle effect format (version 0x73)

Resource type hash `0xA8193123526FAD64`. All values little-endian. Offsets are hex.

Tags:

- **[code]**: confirmed from the game's own code (game.dll call sites into the engine).
- **[file]**: structurally consistent across all systems in the example files (counts, offsets and sizes add up). It
  does not tell what a field does.
- **[docs]**: mapped from the Autodesk Stingray particle editor and Lua documentation.
- **[guess]**: a hypothesis to test in game.

The engine code that loads and simulates particles lives in `helldivers2.exe`, which is encrypted on disk. It could not
be read. No field below is confirmed by the loader. "[code]" covers only the runtime API that game code calls.

## Runtime API (engine world table, called from game code)

| Function | Arguments | Notes | Tag |
|---|---|---|---|
| create_particles | world, u64 effect id, pointer to a 4x4 pose matrix | Returns a u32 instance id. Takes a full matrix, not position plus rotation, so a scale can be passed in the pose. | [code] |
| find_particles_variable | world, u64 effect id, u32 variable name hash | Returns an index, or -1 if there is none. | [code] |
| set_particles_variable | world, u32 instance, u32 index, pointer to Vector3 | Variables are always Vector3. | [code] |
| a second setter with the same arguments | world, instance, index, Vector3 | Game code fills x, y and z with the same scalar. | [code] |
| link_particles-like | world, instance, unit, node, pose pointer, int, bool | Matches Stingray `link_particles(id, unit, object, pose, orphaned_policy)`. | [code] shape, [docs] name |
| destroy, stop spawning, are playing | world, instance | Three slots take only (world, instance). One returns a value that is tested. Which slot is which is not confirmed. | [guess] |

- Variable name hash = the upper 32 bits of MurmurHash64A(name, seed 0). Projectile tracers use `start` and `end`.
  [code]
- Scale: Stingray Lua `World.create_particles(name, position, rotation?, scale?)` builds this pose [docs]. HD2's entry
  point takes the pose, so a scale argument can reach the engine [code]. Whether the simulation applies the pose's
  scale to sizes and velocities is not known [guess].

## Header (0x50 bytes, then variables)

| Offset | Type | Meaning | Tag |
|---|---|---|---|
| 00 | u32 | version, 0x73 | [file] |
| 04 | f32 | effect lifetime. 500 on looping tracers, so probably "infinite life time" | [docs]/[guess] |
| 08 | f32 | second lifetime value: equal to +04 on short effects, 5 on one tracer | [guess] |
| 0C | u32 | hash (the same value in every file and in each system's +C4/+C8), name unknown | [file] |
| 10 | u32 | always 0x20 | [file] |
| 14 | u32 | variable count | [file] |
| 18 | u32 | particle system count | [file] |
| 1C..4F | | zero | [file] |
| 50 | u32[n] | variable name hashes (thin murmur, see above) | [code] |
| 50+4n | f32[3][n] | variable default values (Vector3) | [code]/[file] |

Systems follow back to back. Each one's size is at its +100.

## Particle system header (0x108 bytes)

| Offset | Type | Meaning | Tag |
|---|---|---|---|
| 00 | u32 | max particles ("Total") | [docs]/[file] |
| 04 | u32 | **channel count** (not a component count) | [file] |
| 08 | u32 | **per-particle record stride in bytes** | [file] |
| 0C | u32[16] | byte size of each channel (16 = vector, 4 = scalar). They sum to the stride. | [file] |
| 4C | i32 | position channel offset (0), or -1 when the system has no particles | [file] |
| 50 | i32 | velocity channel offset (0x10), or -1 | [file] |
| 54..68 | i32 x6 | more semantic channel slots, -1 or 0 in every example | [file] |
| 6C, 70 | u32 | thin hash of `default`. Probably the collision filter or a similar named setting. | [file]/[guess] |
| 74 | u32 | 0 | [file] |
| 78..B7 | f32[4][4] | emitter pose: rows 0 to 2 are rotation ("Tilt"), row 3 is translation ("Offset") with w = 1 | [file]/[docs] |
| B8 | f32 | grows with effect size: bounding radius | [guess, strong] |
| BC | u32 | 0 | |
| C0 | u32 | 0 or 2 (2 in systems that have a random integer channel) | [guess: flags or sort mode] |
| C4, C8 | u32 | the same hash as header +0C | [file] |
| D4, D8 | f32 | 3600 and 3564 everywhere: squared distances (60 m and 59.7 m), probably cull and fade start | [guess] |
| E4 | u32 | initializer count | [file] |
| E8 | u32 | initializer list offset (0x108) | [file] |
| EC | u32 | simulator count | [file] |
| F0 | u32 | simulator list offset (was called "emitter offset") | [file] |
| F4 | u32 | 8, 0x4C or 0, meaning unknown | |
| F8 | u32 | visualizer count (0 or 1) | [file] |
| FC | u32 | visualizer offset | [file] |
| 100 | u32 | system size | [file] |
| 104 | u32 | 0 | |

### Per-particle record (channels)

Every "channel" value in a component is a byte offset into this record. The layout is declared at +04/+08/+0C. Common
layout in the examples:

| Offset | Size | Meaning | Tag |
|---|---|---|---|
| 00 | 16 | position | [file] |
| 10 | 16 | velocity | [file] |
| 20.. | 16 each | extra vector channels, when declared (these shift the scalar channels below) | [file] |
| next | 4 | age (set to zero at spawn) | [file]/[guess] |
| next+4 | 4 | lifetime in seconds ("Particle Life") | [guess, strong] |
| next+8 | 4 | size | [guess, strong] |
| next+C | 4 | rotation (0..2pi) on billboards. On lights this holds 800..2500: intensity | [guess] |
| next+10 | 4 | speed or a similar scalar | [guess] |
| next+14 | 4 | angular velocity, or a random integer seed | [guess] |

With two vector channels, the scalars sit at 0x20 age, 0x24 life, 0x28 size, 0x2C rotation or intensity, 0x30, 0x34
and 0x38. The billboard shader takes channels by name: `color`, `rotation`, `size`, `position`, `age_life`, plus one
unknown name.

## Graph (used by several components)

| Offset | Type | Meaning | Tag |
|---|---|---|---|
| 00 | f32[10] | key times on normalized particle life (0..1). Unused keys are 10000.0. | [file] |
| 28 | f32[10] | values | [file] |

Graphs come in pairs (two layers, 160 bytes). Both layers are the same in most examples, so they are probably the
min and max curves of a random band. [guess]

A colour graph is f32[10] key times followed by 10 RGB triplets on a 0..255 scale. [file]

## Initializers (list at system +E8, count at +E4)

The sizes of all known types are confirmed: they give the only solution in which every example list ends exactly at
the simulator offset with the declared count. [file]

| Type | Size | Layout | Stingray editor equivalent | Tag |
|---|---|---|---|---|
| 0 | 12 | {type, channel, byte size}: zero a channel | age reset | [file]/[guess] |
| 1 | 16 | {type, channel, f32 min, f32 max}: random float | initial size, particle life, rotation "Random", spin speed | [file]/[docs] |
| 2 | 212 | {type, velocity channel, f32 speed min, f32 speed max, f32, f32 cone angle (rad), f32, f32, f32} + 2-layer graph + {0, -1, 0, 0} | Velocity: Cone (-1 = no variable bound?) | [guess] |
| 3 | 16 | {type, channel 0, 0, 0} | Position Init: Local Space, or spawn at origin | [guess] |
| 4 | 32 | {type, channel 0, f32 x6} (example: 0, 0, 0.1, 0, 0, 0.1) | Position Init: Box (min and max, or center and half extent) | [guess] |
| 6 | 16 | {type, channel, u32 min, u32 max} (0..65535) | random integer seed (random UV frame or rotation direction) | [guess] |
| 7 | 8 | {type, velocity channel} | applies the emitter pose to velocity (local to world)? | [guess] |
| 8 | 16 | {type, src channel?, dst channel, byte size} | copy a channel (for example the spawn position) | [guess] |
| 0xA | 40 | {type, channel, channel, ..., f32 direction (-1,0,0), ...} | unknown (Rotation: Align or Velocity: Box) | [guess] |
| 0xB | 36 | {type, vector channel, f32 vec3 a, f32 vec3 b, u32} | "Facing Direction Box" or a similar vec3 box | [guess] |

## Simulators (list at system +F0, count at +EC)

| Type | Size | Layout | Stingray equivalent | Tag |
|---|---|---|---|---|
| 0 | 24 | {type, age channel, channel or -1, life channel, channel or -1, 0}: ages and kills | always first | [file]/[guess] |
| 0x0C | 136 | {type, 10 x {f32 time, u32 min count, u32 max count}, 0, system index, 1}. Unused keys have time 100.0. | Emitter: Burst | [file]/[docs] |
| 0x0B | | {type, f32 rate min, f32 rate max, graph} (from the community parser; not in these examples) | Emitter: Rate | [docs] |
| 5 | 180 | {type, dst channel, src channel, age channel, life channel} + 2-layer graph | Rotation: Spin (rotation += angular velocity x curve) | [guess] |
| 0x1C | | {type, velocity channel, age, life, u32} + 2-layer graph + {-1, 0} | Velocity: Scale over life | [guess] |
| 0x11 | 20 | {type, 0, channel or -1, channel or -1, velocity channel} | Acceleration: Gravity or drag | [guess] |
| 0x12 | 24 | {type, 0, velocity channel, rotation channel, 1, 0} | Rotation: By Velocity or Align to Velocity | [guess] |
| 8 | | carries the index of another system and a spawn interval | Spawn: Trail (the child system has no emitter) | [guess, strong] |
| 1 | 16 | {type, position channel, velocity channel, -1}, usually last | integrates position from velocity (the -1 may be an acceleration channel) | [guess] |

## Visualizers (at system +FC)

### Billboard (type 0)

| Offset | Type | Meaning | Tag |
|---|---|---|---|
| 00 | u32 | 0 = billboard | [file] |
| 04, 08 | u32 | 0, 1 | |
| 0C | u64 | material resource id | [file] |
| 14 | u32 | binding count N | [file] |
| 18 | {u32 semantic, u32 format, u32 index, u32, u32} x N | vertex inputs. Semantics: 0 position, 4 texcoord, 5 colour | [guess] |
| E0 | u32 | unknown (0x28) | |
| E4 | u32 | visualizer component count | [file] |
| E8 | u32 | component list offset from the visualizer (0x100) | [file] |
| EC | u32 | end of the component list | [file] |
| F4, F8 | u32 | offsets of a trailing block | [file] |
| end | u32[N] | channel names for the bindings (`color`, `rotation`, `size`, `position`, `age_life`, ...) | [file] |

### Light (type 1)

| Offset | Type | Meaning | Tag |
|---|---|---|---|
| 00 | u32 | 1 = light | [file] |
| 04 | u32 | binding count, then bindings as for the billboard | [file] |
| D4 | u32 | 0x60: flags (light type, cast shadows?) | [guess] |
| D8 | f32 | 0.025: falloff start | [guess] |
| DC | f32 | 4.5: falloff end (radius) | [guess] |
| E0, E4 | f32 | 0, 10: unknown (shadow or box parameters?) | [guess] |
| E8, EC | f32 | 0, 0.5236 (30 degrees): spot angle start and end | [guess] |
| F0 | u32 | unknown (0x30) | |
| F4 | u32 | component count | [file] |
| F8 | u32 | component list offset (0x100) | [file] |
| FC | u32 | end of the component list | [file] |

Light colour comes from a type 0x0F component: an opacity graph plus a colour gradient. Its intensity comes from the
scalar channel at size+4 (800..2500). Its radius scale comes from the size channel and its size curve. [guess]

### Mesh (type 2)

{type, u64 unit, u64 mesh, u64 material, ...}, from the community parser. [file]

### Visualizer components

These follow the 0x100-byte visualizer header. Each entry seems to start with a u32 operator (0, 1 or 3) before the
type and to end with a u32. [guess]

| Type | Layout | Meaning | Tag |
|---|---|---|---|
| 4 | {type, dst channel, age, life, u32} + 2-layer graph | size over life ("Scale over time") | [file]/[docs] |
| 5 | {type, age, life} + 2-layer graph A + 2-layer graph B + colour graph + trailer | "Color": graph A falls from 1 to 0 (opacity or luminance), graph B, colour gradient | [file]/[docs] |
| 0x0F | as 5 without one graph | light colour and fade | [file] |
| 0x11 | {type, age, life, channel} | exports age/life to the shader (`age_life`) | [guess] |

## Stingray editor properties and their compiled fields

| Editor property | Compiled location | Tag |
|---|---|---|
| System: Particle Life min/max | initializer type 1 on the life channel | [guess, strong] |
| System: Total | system +00 | [docs]/[file] |
| System: Offset / Tilt | system pose +78..B7 | [docs]/[file] |
| System: Spin | initializer type 1 on rotation/angular velocity | [guess] |
| Effect: Life Time / Infinite | header +04 (500 on looping tracers) | [guess] |
| Use Random Seed | burst trailer (system index) or the type 6 seed channel | [guess] |
| Emitter: Burst / Rate | simulator 0x0C / 0x0B | [file]/[docs] |
| Size: Initial Size | initializer type 1 on the size channel | [guess, strong] |
| Size: Scale over time | visualizer component type 4 on the size channel | [file] |
| Size: Control height separately | not seen | |
| Color: Luminance, Gradient, Opacity | visualizer component 5 (graphs plus RGB gradient) | [file]/[guess] |
| Velocity: Cone | initializer type 2 | [guess] |
| Velocity: Box / Cylinder | maybe initializer 0xB / 0xA | [guess] |
| Velocity: Scale | simulator 0x1C | [guess] |
| Acceleration: Gravity | simulator 0x11 | [guess] |
| Position Init: Box / Sphere / Local Space | initializer 4 / 3 | [guess] |
| Rotation: Random / Spin | initializer 1 on rotation / simulator 5 | [guess] |
| Spawn: Trail | simulator 8 | [guess, strong] |
| Visualizer: Billboard / Light / Mesh | visualizer type 0 / 1 / 2 | [file]/[docs] |
| Collision, Culling, Sort, Fast Forward, Vector Field, Distance Fade, Shadow Caster | not identified (candidates: system +6C/+70, +C0, +D4/+D8) | |

## Quick reference: where to edit

| Want | Bytes |
|---|---|
| Initial size | initializer type 1 whose channel is the size channel: f32 min at +08, max at +0C |
| Size over time | visualizer component type 4: graph y values |
| Speed / cone | initializer type 2: +08 speed min, +0C max, +14 angle (rad) |
| Gravity / drag | simulator 0x11 (parameters not found yet) |
| Lifetime | initializer type 1 on the life channel |
| Rotation | initializer type 1 on the rotation channel; simulator 5 for spin |
| Colour | visualizer component 5 or 0x0F: RGB triplets (0..255) after the key times |
| Light radius / intensity | light visualizer +DC (falloff end); type 1 on the intensity channel |
| Spawn shape | initializer type 4 on channel 0 |
| Particle count | simulator 0x0C counts; system +00 caps the total |
