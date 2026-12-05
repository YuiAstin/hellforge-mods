"""Mostima's wand, rigged for HellForge (Blender 4.x/5.x; runs in the Scripting tab or headless: blender -b -P this).

Builds the wand as a HellForge weapon model with its own moving joints:
  IK_right           the trigger hand, at the scene root: it stays with the hand
  swing              the pivot at the hand; the fire animation turns it, so everything under it waves
    body             the wand's mesh (LOD 0)
    ring             a joint at the blue band; the fire animation spins it
      ring_mesh      the band's mesh
    IK_left, sight, attach_muzzle   (they wave with the wand: shots leave the tip wherever it points)
One material, "Wand", for both meshes: the wand's UVs sit in the left half of the texture (zone 0, black) and the
band's in the right half (zone 1, blue), so one material copy with its own textures colours both.

Same sizes as mostima_wand.py (the build Yui approved in the armory 2026-11-30). Change the numbers and run it again:
it replaces what it made before.
"""
import math
import sys
import bpy
import bmesh
from mathutils import Vector

LENGTH = 0.36
GRIP_BACK = 0.12
BUTT_R = 0.011
TIP_R = 0.0045
RING_FROM_TIP = 0.40
RING_WIDTH = 0.012
RING_LIFT = 0.0018
SIDES = 24
HAND = (0.0, -0.05, 0.0)          # IK_right, and the swing pivot

BUTT_Y = -GRIP_BACK
TIP_Y = LENGTH - GRIP_BACK
RING_Y = TIP_Y - LENGTH * RING_FROM_TIP

ZONE_UV = {"wand": (0.25, 0.5), "ring": (0.75, 0.5)}   # left half zone 0, right half zone 1

OURS = ["swing", "body", "ring", "ring_mesh", "IK_right", "IK_left", "sight", "attach_muzzle", "wand", "mostima_wand",
        "mostima_wand_ring"]
if bpy.context.object and bpy.context.object.mode != "OBJECT":
    bpy.ops.object.mode_set(mode="OBJECT")
for name in OURS:
    old = bpy.data.objects.get(name)
    if old:
        bpy.data.objects.remove(old, do_unlink=True)

mat = bpy.data.materials.get("Wand") or bpy.data.materials.new("Wand")
mat.use_nodes = True
mat.diffuse_color = (0.02, 0.02, 0.025, 1)


def link(o, parent=None):
    bpy.context.scene.collection.objects.link(o)
    if parent:
        o.parent = parent
    return o


def empty(name, at, parent=None):
    e = bpy.data.objects.new(name, None)
    e.empty_display_type = "ARROWS"
    e.empty_display_size = 0.03
    e.location = Vector(at)
    return link(e, parent)


def tapered(name, y0, y1, r0, r1, uv, origin):
    """A tapered tube from y0 to y1 along +Y, its vertices relative to `origin` (its joint), all UVs at `uv`."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=SIDES, radius1=r0, radius2=r1, depth=y1 - y0)
    for v in bm.verts:   # the cone stands along Z, centred: lay it along +Y, then put it in place
        x, y, z = v.co
        v.co = Vector((x, z + (y0 + y1) / 2, -y)) - Vector(origin)
    uvl = bm.loops.layers.uv.new("UVMap")
    for f in bm.faces:
        f.smooth = True
        for lp in f.loops:
            lp[uvl].uv = uv
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    return bpy.data.objects.new(name, me)


def radius_at(y):
    return BUTT_R + (TIP_R - BUTT_R) * ((y - BUTT_Y) / LENGTH)


swing = empty("swing", HAND)
empty("IK_right", HAND)
body = link(tapered("body", BUTT_Y, TIP_Y, BUTT_R, TIP_R, ZONE_UV["wand"], HAND), swing)
ring = empty("ring", (0.0, RING_Y - HAND[1], 0.0), swing)
r0, r1 = radius_at(RING_Y - RING_WIDTH / 2), radius_at(RING_Y + RING_WIDTH / 2)
link(tapered("ring_mesh", RING_Y - RING_WIDTH / 2, RING_Y + RING_WIDTH / 2, r0 + RING_LIFT, r1 + RING_LIFT,
             ZONE_UV["ring"], (0.0, RING_Y, 0.0)), ring)
for name, at in {"IK_left": (-0.03, -0.09, -0.03), "sight": (0.0, -0.10, 0.03), "attach_muzzle": (0.0, TIP_Y, 0.0)}.items():
    empty(name, (at[0] - HAND[0], at[1] - HAND[1], at[2] - HAND[2]), swing)

print("Wand rig: pivot at %s, band joint at y %.3f, tip at y %.3f" % (HAND, RING_Y, TIP_Y))

# headless: blender -b -P mostima_wand_rig.py -- <out.glb> [<out.blend>]
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if argv:
    bpy.ops.export_scene.gltf(filepath=argv[0], export_format="GLB", export_yup=True, export_apply=True,
                              export_animations=False, export_materials="EXPORT")
    if len(argv) > 1:
        bpy.ops.wm.save_as_mainfile(filepath=argv[1])
