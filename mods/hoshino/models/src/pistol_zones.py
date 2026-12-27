"""Her pistol's colours as the game's weapon material takes them (Mostima's wand's way), for where Stingray's standard
material does not draw (played: the armory showed the arsenal pistol's attachments but not the pistol).

Usage: python3 pistol_zones.py <mod folder>

Reads textures/iron_horus_albedo.png (the A-Time atlas) and models/pistol.glb's UVs, and writes:
- textures/pistol_zones_0.png, pistol_zones_1.png: the id masks, a zone per texel (layer l, channel c: zone 4l + c), the
  atlas's colours sorted into 8 zones by the colours the pistol's texels use;
- textures/pistol_base_data.png: flat normal, no occlusion, one roughness;
- pistol_lut.json: each zone's base colour (linear), for the LUT copy's rows in hellforge-data.json.
"""
import json, sys
import numpy as np
import pygltflib
from PIL import Image, ImageDraw

OUT = sys.argv[1]
SIZE, ZONES = 512, 8
atlas = np.asarray(Image.open(f'{OUT}/textures/iron_horus_albedo.png').convert('RGB').resize((SIZE, SIZE), Image.BILINEAR)).astype(np.float64)

g = pygltflib.GLTF2().load(f'{OUT}/models/pistol.glb')
blob = g.binary_blob()
a = g.accessors[2]
bv = g.bufferViews[a.bufferView]
uv = np.frombuffer(blob, np.float32, a.count * 2, bv.byteOffset).reshape(-1, 3, 2)
used = Image.new('L', (SIZE, SIZE))
d = ImageDraw.Draw(used)
for t in uv:
    d.polygon([(float(u * SIZE), float(v * SIZE)) for u, v in t], fill=255)
mask = np.asarray(used) > 0
px = atlas[mask]
print('pistol texels', len(px))

# k-means on the pistol's own texels, started from spread-out picks
rng = np.random.default_rng(1)
cent = px[rng.choice(len(px), ZONES, replace=False)]
for _ in range(40):
    lab = np.argmin(((px[:, None, :] - cent[None]) ** 2).sum(-1), axis=1)
    for k in range(ZONES):
        if (lab == k).any():
            cent[k] = px[lab == k].mean(0)
zone = np.argmin(((atlas[:, :, None, :] - cent[None, None]) ** 2).sum(-1), axis=2)
for layer in range(2):
    img = np.zeros((SIZE, SIZE, 4), np.uint8)
    for c in range(4):
        img[:, :, c] = np.where(zone == 4 * layer + c, 255, 0)
    Image.fromarray(img, 'RGBA').save(f'{OUT}/textures/pistol_zones_{layer}.png')
base = np.zeros((SIZE // 8, SIZE // 8, 4), np.uint8)
base[:] = (128, 128, 255, 90)
Image.fromarray(base, 'RGBA').save(f'{OUT}/textures/pistol_base_data.png')
lin = lambda c: ((c / 255 + 0.055) / 1.055) ** 2.4 if c / 255 > 0.04045 else c / 255 / 12.92
rows = {str(k): {"0": [round(lin(v), 4) for v in cent[k]]} for k in range(ZONES)}
json.dump(rows, open(f'{OUT}/models/src/pistol_lut.json', 'w'), indent=1)
print(json.dumps(rows))
