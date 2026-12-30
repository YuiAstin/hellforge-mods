"""Hina as the mod holds her: hina.json's rest, arms.h's hold, gun.h's gun."""
import bpy,re,json,math,sys
from mathutils import Matrix,Vector,Quaternion
import numpy as np
M='/home/claude/wt-hina/mods/hina-boss/'
def q4(q): return Quaternion((q[3],q[0],q[1],q[2]))
def T(p,q): return Matrix.Translation(Vector(p))@q4(q).to_matrix().to_4x4()
def hold():
    s=open(M+'src/arms.h').read(); num=lambda t:[float(x.strip().rstrip('f')) for x in t.split(',')]
    J={m[1]:(num(m[2]),num(m[3])) for m in re.finditer(r'\{"(\w+)", -?\w+, \{([^}]*)\}, \{([^}]*)\}\}',s)}
    g=num(re.search(r'kGunHold\[12\] = \{([^}]*)\}',open(M+'src/gun.h').read())[1])
    return J,g
def rest():
    s=re.sub(r'^\s*//.*$','',open(M+'animations/hina.json').read(),flags=re.M); return json.loads(s)
class Scene:
    def __init__(s,gun=True):
        bpy.ops.wm.open_mainfile(filepath='/mnt/user-data/uploads/HD2HF/blender/hinaboss_cc.blend')
        s.rig=bpy.data.objects['8500519467319350019_rig']; s.J,s.G=hold(); s.R=rest()['rest']
        for o in bpy.data.objects:
            if o.type=='MESH': o.hide_render=o.name!='Hina_CC_Body'
        b=bpy.data.objects['Hina_CC_Body']; b.hide_set(False); b.hide_viewport=False
        nt=b.material_slots[0].material.node_tree; nt.nodes.active=next(n for n in nt.nodes if 'Albedo' in str(getattr(n,'image',None)))
        old=set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=M+'models/gun.glb'); s.gun=[o for o in bpy.data.objects if o not in old and o.type=='MESH'][0]
        s.gun0=s.gun.matrix_world.copy(); s.gun.parent=None
        sc=bpy.context.scene; sc.render.engine='BLENDER_WORKBENCH'; sc.display.shading.light='STUDIO'; sc.display.shading.color_type='TEXTURE'; sc.display.shading.show_cavity=True
        s.cam=bpy.data.objects['Camera']; sc.camera=s.cam; s.cam.data.type='ORTHO'; s.sc=sc
        s.names=[b.name for b in s.rig.data.bones]
    def local(s,extra=None):
        L={}
        for b in s.rig.data.bones:
            L[b.name]=(b.parent.matrix_local.inverted()@b.matrix_local) if b.parent else b.matrix_local.copy()
            if b.name in s.R: L[b.name]=T(s.R[b.name]['position'],s.R[b.name]['rotation'])
            if b.name in s.J: L[b.name]=T(*s.J[b.name])
            if extra and b.name in extra: L[b.name]=extra[b.name]
        return L
    def world(s,L):
        W={}
        for b in s.rig.data.bones: W[b.name]=(W[b.parent.name]@L[b.name]) if b.parent else L[b.name]
        return W
    def gunhold(s): g=s.G; return Matrix(((g[0],g[3],g[6],g[9]),(g[1],g[4],g[7],g[10]),(g[2],g[5],g[8],g[11]),(0,0,0,1)))
    def put(s,W,gunw=None):
        for pb in s.rig.pose.bones:
            b=pb.bone; rl=(b.parent.matrix_local.inverted()@b.matrix_local) if b.parent else b.matrix_local
            pl=(W[b.parent.name].inverted()@W[b.name]) if b.parent else W[b.name]; pb.matrix_basis=rl.inverted()@pl
        s.gw=gunw or W['attach_hand_r']@s.gunhold(); s.gun.matrix_world=s.gw@s.gun0; bpy.context.view_layer.update()
    def shot(s,path,az,el,at,size,res=(560,560)):
        a,e=math.radians(az),math.radians(el); d=Vector((math.sin(a)*math.cos(e),math.cos(a)*math.cos(e),math.sin(e)))*5
        s.cam.location=Vector(at)+d; s.cam.rotation_euler=(-d).to_track_quat('-Z','Y').to_euler(); s.cam.data.ortho_scale=size; s.sc.render.resolution_x,s.sc.render.resolution_y=res
        s.sc.render.filepath=path; bpy.ops.render.render(write_still=True)
if __name__=='__main__':
    s=Scene(); W=s.world(s.local()); s.put(W); print('gun',s.gun0,[W[n].translation[:] for n in('attach_hand_r','l_hand','l_shoulder','boss')]); g=s.gw
    print('barrel dir',(g.to_3x3()@Vector((0,1,0)))[:],'up',(g.to_3x3()@Vector((0,0,1)))[:],'handle',(g@Vector((0,-.057,.325)))[:],'boss rot',W['boss'].to_quaternion())
    b=W['chest'].translation
    for i,(az,el) in enumerate(((0,5),(45,20),(-50,20),(90,5),(-90,5),(20,65))): s.shot('/tmp/h%d.png'%i,az,el,b,1.1)
