"""Stick bug block-out: Andoris's companion (docs/andoris-design.md), for Blender 4.x / 5.x.

Run it from the Scripting tab (Run Script), or: blender --background --python andoris_stickbug.py
It clears nothing but its own objects (named sb_*), so you can run it again after changing the numbers below.

Layout (2026-11-29, from Yui's reference): a four-legged turret. The gun IS the spine: one long angular body, lying
level, its barrel shroud forward and a stock behind, on a hub under its middle. Four stick legs come out of the hub's
corners, each a short upper segment rising out to a high knee and a long thin lower segment down to a pointed foot
(stick-insect legs). Blue lights on the gun's flanks and the hub.

One mesh, rigidly weighted (every piece follows one bone 100%), a 16-bone armature: root, hub, gun (turns on the hub
to aim), muzzle (where the shots start; no mesh), two bones a leg, and a two-bone IK on each leg with its target on the
ground, so the feet stay planted while the body moves.

Axes: X forward, Y left, Z up. Sizes in metres. The root bone sits on the ground under the hub.
"""
import math
import bpy
from mathutils import Vector

# ---- proportions ---------------------------------------------------------------------------------------------------
HUB_HEIGHT = 1.00       # the hub's centre over the ground
HUB = (0.16, 0.16, 0.10)          # the hub under the gun (length, width, height)

GUN_BODY = (0.70, 0.13, 0.12)     # the gun's main body over the hub (length, width, height): the spine
GUN_BODY_BACK = 0.30              # how much of it lies behind the hub's centre
SHROUD = (0.30, 0.10, 0.08)       # the barrel shroud forward of the body, narrowing (length, width, height at its back)
SHROUD_TAPER = 0.6                # its front is this share of its back's size
BARREL_LENGTH = 0.12              # the bare barrel past the shroud
BARREL_RADIUS = 0.018
STOCK = (0.22, 0.09, 0.16)        # the stock behind the body, sloping down (length, width, height)
GUN_LIFT = 0.015                  # the gun's underside this far over the hub's top

LEG_RADIUS = 0.022      # upper segment; the lower one tapers to FOOT_RADIUS
FOOT_RADIUS = 0.008
HIP_ANGLE = 50          # degrees off the forward axis the legs point out at (front legs; the hind ones mirror it)
KNEE_OUT = 0.50         # the knee: this far out from the hub, along the leg's direction
KNEE_UP = 0.12          # and this far over the hub's centre (high knees)
FOOT_OUT = 0.95         # the foot: this far out from the hub, along the leg's direction, on the ground

METAL = (0.30, 0.31, 0.33)      # the gun and hub: dark gunmetal
LEGS = (0.08, 0.08, 0.09)       # the legs: near black
LIGHT = (0.25, 0.65, 1.00)      # the blue lights
LIGHT_STRENGTH = 8.0
ROUGHNESS = 0.35

PREFIX = "sb_"


# ---- helpers -------------------------------------------------------------------------------------------------------
def clear():
    for ob in [o for o in bpy.data.objects if o.name.startswith(PREFIX)]:
        bpy.data.objects.remove(ob, do_unlink=True)
    for coll in (bpy.data.meshes, bpy.data.armatures, bpy.data.materials):
        for block in [b for b in coll if b.name.startswith(PREFIX) and b.users == 0]:
            coll.remove(block)


def material(name, colour, metallic=1.0, roughness=ROUGHNESS, glow=0.0):
    m = bpy.data.materials.get(PREFIX + name) or bpy.data.materials.new(PREFIX + name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*colour, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if glow:
        emission = bsdf.inputs.get("Emission Color") or bsdf.inputs.get("Emission")
        emission.default_value = (*colour, 1.0)
        bsdf.inputs["Emission Strength"].default_value = glow
    m.diffuse_color = (*colour, 1.0)
    return m


def finish(ob, bone, mat):
    """Name it, give it its material and one vertex group (its bone) at weight 1."""
    ob.name = PREFIX + bone + "_" + ob.name
    ob.data.materials.append(mat)
    g = ob.vertex_groups.new(name=bone)
    g.add([v.index for v in ob.data.vertices], 1.0, "REPLACE")
    return ob


def bevel(ob, width):
    mod = ob.modifiers.new("bevel", "BEVEL")
    mod.width = width
    mod.segments = 2
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=mod.name)


def box(size, at, bone, mat, round_off=0.008):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at)
    ob = bpy.context.active_object
    ob.scale = size
    bpy.ops.object.transform_apply(scale=True)
    if round_off:
        bevel(ob, round_off)
    return finish(ob, bone, mat)


def wedge(back, front, back_size, front_size, bone, mat, drop=0.0):
    """A box from x=back to x=front whose cross-section goes from back_size (w, h) to front_size; its front end drops
    by `drop` (a sloped stock or a narrowing shroud). Centred on y=0; z is the centre of the back face."""
    (bx, bz), fx = back, front
    bw, bh = back_size
    fw, fh = front_size
    verts = []
    for x, w, h, z in ((bx, bw, bh, bz), (fx, fw, fh, bz - drop)):
        for sy, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            verts.append((x, sy * w / 2, z + sz * h / 2))
    faces = [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)]
    me = bpy.data.meshes.new("wedge")
    me.from_pydata(verts, [], faces)
    me.update()
    ob = bpy.data.objects.new("wedge", me)
    bpy.context.collection.objects.link(ob)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bevel(ob, 0.006)
    return finish(ob, bone, mat)


def ball(radius, at, bone, mat):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=radius, location=at, segments=16, ring_count=8)
    ob = bpy.context.active_object
    bpy.ops.object.shade_smooth()
    return finish(ob, bone, mat)


def smooth_sides():
    """Smooth the round sides, keep the end caps flat (Blender 4.1+; plain smooth before)."""
    try:
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(40))
    except (AttributeError, RuntimeError):
        bpy.ops.object.shade_smooth()


def rod(a, b, r1, r2, bone, mat, sides=10):
    """A (tapered) cylinder from point a to point b."""
    a, b = Vector(a), Vector(b)
    d = b - a
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=r1, radius2=r2, depth=d.length, location=(a + b) / 2)
    ob = bpy.context.active_object
    ob.rotation_mode = "QUATERNION"
    ob.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    bpy.ops.object.transform_apply(rotation=True)
    smooth_sides()
    return finish(ob, bone, mat)


# ---- build ---------------------------------------------------------------------------------------------------------
def build():
    if bpy.context.object and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    clear()
    metal = material("metal", METAL)
    legs_mat = material("legs", LEGS, roughness=0.5)
    light = material("light", LIGHT, metallic=0.0, roughness=0.2, glow=LIGHT_STRENGTH)

    hub = Vector((0, 0, HUB_HEIGHT))
    gun_z = hub.z + HUB[2] / 2 + GUN_LIFT + GUN_BODY[2] / 2       # the gun body's centre line
    body_back = -GUN_BODY_BACK
    body_front = body_back + GUN_BODY[0]
    shroud_front = body_front + SHROUD[0]
    muzzle = Vector((shroud_front + BARREL_LENGTH, 0, gun_z))

    parts = []
    # the hub, and the post the gun turns on
    parts.append(box(HUB, hub, "hub", metal))
    parts.append(rod(hub + Vector((0, 0, HUB[2] / 2)), Vector((0, 0, gun_z - GUN_BODY[2] / 2)), 0.04, 0.04, "hub", legs_mat))
    # the gun: body, shroud, barrel, stock, a top rail
    parts.append(box(GUN_BODY, ((body_back + body_front) / 2, 0, gun_z), "gun", metal))
    parts.append(wedge((body_front, gun_z), shroud_front, SHROUD[1:], (SHROUD[1] * SHROUD_TAPER, SHROUD[2] * SHROUD_TAPER), "gun", metal))
    parts.append(rod((shroud_front - 0.02, 0, gun_z), muzzle, BARREL_RADIUS, BARREL_RADIUS, "gun", legs_mat))
    parts.append(wedge((body_back, gun_z), body_back - STOCK[0], (STOCK[1], STOCK[2]), (STOCK[1] * 0.8, STOCK[2] * 0.6), "gun", metal, drop=0.04))
    parts.append(box((GUN_BODY[0] * 0.6, 0.04, 0.025), (body_back + GUN_BODY[0] * 0.45, 0, gun_z + GUN_BODY[2] / 2 + 0.012), "gun", legs_mat, 0.004))
    # the lights: a pair on the gun's flanks near its front, one on each side of the hub
    for y in (1, -1):
        parts.append(ball(0.014, (body_front - 0.06, y * (GUN_BODY[1] / 2 + 0.004), gun_z + 0.02), "gun", light))
        parts.append(ball(0.012, (0, y * (HUB[1] / 2 + 0.003), hub.z), "hub", light))

    # the legs, out of the hub's corners
    legs = {}   # name -> (hip, knee, foot)
    for end, fwd in (("F", 1), ("R", -1)):
        for side, y in (("L", 1), ("R", -1)):
            a = math.radians(HIP_ANGLE if fwd > 0 else 180 - HIP_ANGLE) * y
            out = Vector((math.cos(a), math.sin(a), 0))
            hip = hub + Vector((HUB[0] / 2 * fwd, HUB[1] / 2 * y, 0)) * 0.9
            knee = hub + out * KNEE_OUT + Vector((0, 0, KNEE_UP))
            foot = Vector((out.x * FOOT_OUT, out.y * FOOT_OUT, 0))
            legs[end + side] = (hip, knee, foot)
    for name, (hip, knee, foot) in legs.items():
        parts.append(rod(hip, knee, LEG_RADIUS, LEG_RADIUS * 0.9, "leg_%s_upper" % name, legs_mat))
        parts.append(box((0.06, 0.05, 0.05), knee, "leg_%s_upper" % name, metal, 0.006))   # the knee block
        parts.append(rod(knee, foot + Vector((0, 0, 0.01)), LEG_RADIUS * 0.85, FOOT_RADIUS, "leg_%s_lower" % name, legs_mat))

    # one mesh
    bpy.ops.object.select_all(action="DESELECT")
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    body = bpy.context.active_object
    body.name = PREFIX + "stickbug"
    body.data.name = PREFIX + "stickbug"

    # ---- the armature ----
    arm_data = bpy.data.armatures.new(PREFIX + "rig")
    rig = bpy.data.objects.new(PREFIX + "rig", arm_data)
    bpy.context.collection.objects.link(rig)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm_data.edit_bones

    def bone(name, head, tail, parent=None, connect=False, deform=True):
        b = eb.new(name)
        b.head, b.tail = Vector(head), Vector(tail)
        if parent:
            b.parent = eb[parent]
            b.use_connect = connect
        b.use_deform = deform
        return b

    bone("root", (0, 0, 0), (0, 0, 0.25))
    bone("hub", hub, hub + Vector((0, 0, HUB[2])), "root")
    pivot = Vector((0, 0, gun_z))
    bone("gun", pivot, pivot + Vector((body_front, 0, 0)), "hub")             # turns on the post to aim
    bone("muzzle", muzzle, muzzle + Vector((0.05, 0, 0)), "gun", deform=False)   # where the kit fires from
    for name, (hip, knee, foot) in legs.items():
        bone("leg_%s_upper" % name, hip, knee, "hub")
        bone("leg_%s_lower" % name, knee, foot, "leg_%s_upper" % name, connect=True)
        # the IK target, on the ground, child of the root (it stays put when the body moves)
        bone("ik_%s" % name, foot, foot + Vector((0, 0, 0.12)), "root", deform=False)
    bpy.ops.object.mode_set(mode="POSE")
    for name, (hip, knee, foot) in legs.items():
        c = rig.pose.bones["leg_%s_lower" % name].constraints.new("IK")
        c.target, c.subtarget, c.chain_count = rig, "ik_%s" % name, 2
    bpy.ops.object.mode_set(mode="OBJECT")

    # bind: the mesh follows the rig through its vertex groups
    body.parent = rig
    mod = body.modifiers.new("rig", "ARMATURE")
    mod.object = rig
    rig.show_in_front = True
    return body, rig


body, rig = build()
print("stick bug: %d vertices, %d bones" % (len(body.data.vertices), len(rig.data.bones)))
