# VFX framework: custom effects drawn by shaders

Plan for a framework that lets any HellForge mod show its own visual effect from one shader file. The effect is
painted by maths on a flat card in the world, so it needs no textures and stays sharp at any size.

Status: planned. The technique was first built and played for a private mod's sword slash. The framework comes after
that mod is delivered and the open questions below are answered.

## Why

- **HellForge's mod shaders cannot read textures or constants of their own** (`docs/modding/shaders.md` in HellForge).
  A picture baked into shader code is capped by the shader's room: a 3-frame slash fit only at 416×184, and looked
  blurry up close.
- **Game effects can only be recoloured, not redrawn.** Copying a particle effect changes its colours, not its shape.
- **The screen overlay (HD2Runtime) draws colour masks only,** and drops images partly off the screen.
- **Maths has none of these limits.** The private slash, two brush strokes with splatter and a glow, is about 22 KB of
  code. Every part of its look is a number.

## What a modder writes

- **One `.hlsl` file** with a `main` that paints a pixel, using the framework's include.
- **A short spec:** the shader host, the card's shape, the effect's length, and how it grows, stretches and fades.
- **One call from C:** `VfxPlay(effect, position, facing, seconds)`.

## The parts

### Runtime (C, in `kitbase/`)

- **Spawning:** the card unit in the main world (`WorldSpawnUnit`), once its package is loaded.
- **Posing every frame:** `UnitSetLocalPose`, with rotation, position and scale. Facing: the camera, a fixed direction,
  or an entity (it follows a moving target).
- **The clock:** the framework animates the card's scale from the spec. The shader reads its progress back from the
  card's height over its width (the UV's screen derivatives), since a mod shader gets no inputs.
- **Cleanup:** destroyed at its end and at mission end. Several effects at once, from a fixed pool.

### Shader helpers (HLSL include)

- **Progress and shimmer:** `vfx_progress()` from the card's shape; `vfx_seed()` changing a few times a second.
- **Noise:** hash, value noise, `fbm`.
- **Shapes:** brush stroke (a path, a width swelling and tapering along it, a ragged edge, bristle streaks, dry
  gaps), splatter, ring, disc, glow falloff, lightning arc.
- **Painting:** over the scene (black, solid colour, light past 1) for the `refract` host; marks on the ground for the
  `decal` host.

### Build tool (Python, in `tools/`)

- **Compiles** with vkd3d-compiler (2.2 or newer), then fixes the output up: the code chunk named `SHEX`, any static
  array moved into an immediate constant buffer, the container's checksum.
- **Checks the room** against the host's limit (refract 61,276 bytes, decal 11,688, the game's own chunks included).
- **Previews** the effect over time as a PNG strip or GIF, with the same maths in Python, without the game.

### Starter effects

A slash, a shockwave ring, a ground sigil, an impact flash and a lightning arc, each as a template to copy. They are
new looks, not the private mod's slash.

## Open questions

- **Co-op:** the card is spawned on the host. Whether clients see it is not tested. If they do not, the framework needs
  a client-side spawn, or effects stay host-only.
- **The refract host's first use:** the private mod is the only place it has been played. Test each host in game
  before building on it.
- **Compiler setup:** vkd3d has to be built from WineHQ's source (Wine does not run in the cloud), or modders install
  it themselves. A prebuilt binary or fxc on Windows would be simpler.
- **Room:** an effect with several layers could outgrow the decal host's 11,688 bytes. Keep the helpers small and
  loops as loops.

## Steps

1. Test the private mod's slash in co-op.
2. Pull the runtime, the include and the build tool out into `kitbase/` and `tools/`.
3. Write two starter effects and a how-to page.
4. Move one of Yui's kits onto it as the first user.
