"""Mocap clips on the Mixamo skeleton (Rokoko's packs) onto Hina's joints, for looking at in Blender (bpy). Not a clip writer yet.

load(clip) opens her model (BLEND, hinaboss_cc.blend) and the clip; Retarget(rig, src).frame(f) gives every joint of hers in the world at a frame;
apply(rig, pose) poses her. A joint takes the turn of the source joint from its rest, after its rest has been turned to point the same way; the hips' way is
scaled by the length of the legs (0.495). A joint's place in its parent is what mods/hina-boss/animations/hina.json calls position and rotation.
The clips themselves stay on Yui's PC (blender/Rokoko Studio (Mocap)): read the packs' licence before anything made from them is released.
"""
import bpy, json, math, sys
from mathutils import Matrix, Vector, Quaternion
BLEND = '/mnt/user-data/uploads/HD2HF/blender/hinaboss_cc.blend'
RIG = '8500519467319350019_rig'
M = 'mixamorig:'
# target joint: (source joint, target child for its direction, source child)
MAP = {'boss': ('Hips', None, None), 'spine2': ('Spine1', 'chest', 'Spine2'), 'chest': ('Spine2', 'neck', 'Neck'), 'neck': ('Neck', 'head', 'Head'), 'head': ('Head', None, None)}
for s, S in (('l', 'Left'), ('r', 'Right')):
    MAP.update({s + '_clavicle': (S + 'Shoulder', s + '_shoulder', S + 'Arm'), s + '_shoulder': (S + 'Arm', s + '_elbow', S + 'ForeArm'), s + '_elbow': (S + 'ForeArm', s + '_hand', S + 'Hand'),
                s + '_hand': (S + 'Hand', s + '_middle_finger1', S + 'HandMiddle1'),
                s + '_thigh': (S + 'UpLeg', s + '_knee', S + 'Leg'), s + '_knee': (S + 'Leg', s + '_foot', S + 'Foot'), s + '_foot': (S + 'Foot', s + '_ball', S + 'ToeBase'), s + '_ball': (S + 'ToeBase', None, None)})
    for f, F in (('thumb', 'Thumb'), ('index', 'Index'), ('middle', 'Middle'), ('ring', 'Ring'), ('pinky', 'Pinky')):
        for k in (1, 2): MAP['%s_%s_finger%d' % (s, f, k)] = ('%sHand%s%d' % (S, F, k), '%s_%s_finger%d' % (s, f, k + 1), '%sHand%s%d' % (S, F, k + 1))
def load(clip):
    bpy.ops.wm.open_mainfile(filepath=BLEND)
    old = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=clip)
    new = [o for o in bpy.data.objects if o not in old]
    src = next(o for o in new if o.type == 'ARMATURE')
    for o in new: o.hide_render = True; o.hide_viewport = o is not src
    return bpy.data.objects[RIG], src
class Retarget:
    def __init__(self, rig, src):
        self.rig, self.src = rig, src
        face = Matrix.Rotation(math.pi, 4, 'Z')         # Mixamo looks along -Y, the game's troopers along +Y
        self.W = face @ src.matrix_world
        tb, sb = rig.data.bones, src.data.bones
        self.order = [b.name for b in tb]
        rot = lambda m: m.to_quaternion()
        self.srest = {b.name[len(M):]: self.W @ b.matrix_local for b in sb}
        self.trest = {b.name: b.matrix_local.copy() for b in tb}
        self.fix = {}
        for t, (s, tc, sc) in MAP.items():
            a = Quaternion()
            if tc and sc and M + sc in sb:
                d = (self.trest[tc].translation - self.trest[t].translation).normalized(); e = (self.srest[sc].translation - self.srest[s].translation).normalized()
                a = d.rotation_difference(e)
            self.fix[t] = rot(self.srest[s]).inverted() @ a @ rot(self.trest[t])
        leg = lambda r, a, b: (r[a].translation - r[b].translation).length
        self.k = (leg(self.trest, 'l_thigh', 'l_knee') + leg(self.trest, 'l_knee', 'l_foot')) / (leg(self.srest, 'LeftUpLeg', 'LeftLeg') + leg(self.srest, 'LeftLeg', 'LeftFoot'))
    def frame(self, f, origin=None, turn=0.0):
        """world pose of every joint of hers at source frame f"""
        bpy.context.scene.frame_set(int(f), subframe=f - int(f))
        T = Matrix.Rotation(turn, 4, 'Z')
        sp = {pb.name[len(M):]: T @ self.W @ pb.matrix for pb in self.src.pose.bones}
        h = sp['Hips'].translation
        o = origin if origin is not None else Vector((0, 0, 0))
        out = {}
        for n in self.order:
            b = self.rig.data.bones[n]
            rest_local = (b.parent.matrix_local.inverted() @ b.matrix_local) if b.parent else b.matrix_local
            m = (out[b.parent.name] @ rest_local) if b.parent else rest_local.copy()
            if n in MAP:
                q = sp[MAP[n][0]].to_quaternion() @ self.fix[n]
                p = m.translation
                if n == 'boss': p = Vector(((h.x - o.x) * self.k, (h.y - o.y) * self.k + self.trest['boss'].translation.y, self.trest['boss'].translation.z + (h.z - self.srest['Hips'].translation.z) * self.k))
                m = Matrix.Translation(p) @ q.to_matrix().to_4x4()
            out[n] = m
        return out
    def hips(self, f):
        bpy.context.scene.frame_set(int(f)); m = self.W @ self.src.pose.bones[M + 'Hips'].matrix
        return m
def apply(rig, pose):
    for pb in rig.pose.bones:
        b = pb.bone
        rl = (b.parent.matrix_local.inverted() @ b.matrix_local) if b.parent else b.matrix_local
        pl = (pose[b.parent.name].inverted() @ pose[b.name]) if b.parent else pose[b.name]
        pb.matrix_basis = rl.inverted() @ pl
def heading(R, f):
    """how far left (rad) the hips are turned from +Y at frame f, by the line between the thighs"""
    bpy.context.scene.frame_set(int(f)); p = R.src.pose.bones
    l = (R.W @ p[M + 'LeftUpLeg'].matrix).translation; r = (R.W @ p[M + 'RightUpLeg'].matrix).translation
    d = r - l; return math.atan2(d.y, d.x)
