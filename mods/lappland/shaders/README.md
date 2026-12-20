# Lappland's shaders

`crescent.dxbc` paints her slash as brush strokes: a black arc over a wider glowing white one, with ragged edges,
bristle streaks and splatter. It runs on HellForge's `refract` shader host, on the card `models/slash_card.obj`.

`spark.dxbc` is the white burst where the slash lands, and `silence.dxbc` the mark over a silenced enemy (a black
lightning bolt with an X, outlined in white), on eight-sided cards.

Their sources are kept with the private brush-stroke shaders the first is built from. `tools/shader_build.py` compiles them
(vkd3d-compiler 2.2 or newer).
