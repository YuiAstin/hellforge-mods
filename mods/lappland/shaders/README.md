# Lappland's slash shader

`crescent.dxbc` paints her slash as brush strokes: a black arc over a wider glowing white one, with ragged edges,
bristle streaks and splatter. It runs on HellForge's `refract` shader host, on the card `models/slash_card.obj`.

Its source is kept with the private brush-stroke shaders it is built from. `tools/shader_build.py` compiles it
(vkd3d-compiler 2.2 or newer).
