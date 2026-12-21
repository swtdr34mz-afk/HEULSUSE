import bpy, bmesh, math, random, sys
from mathutils import Vector
which=sys.argv[1]; out=sys.argv[2]; pct=int(sys.argv[3]); spp=int(sys.argv[4])
random.seed(5)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene; W,H=15.0,8.2
D='/home/claude/design/'
# ---------- materials
def mat(name,col,rough=.5,metal=0,bump=0,scale=40,rvar=.12,coat=0,stretch=None,emit=None,es=1,dust=0,sheen=0):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=(*col,1); b.inputs['Metallic'].default_value=metal; b.inputs['Roughness'].default_value=rough
    b.inputs['Coat Weight'].default_value=coat; b.inputs['Coat Roughness'].default_value=.12
    if sheen: b.inputs['Sheen Weight'].default_value=sheen; b.inputs['Sheen Roughness'].default_value=.35
    if emit: b.inputs['Emission Color'].default_value=(*emit,1); b.inputs['Emission Strength'].default_value=es
    tc=nt.nodes.new('ShaderNodeTexCoord'); mp=nt.nodes.new('ShaderNodeMapping'); nt.links.new(tc.outputs['Object'],mp.inputs['Vector'])
    if stretch: mp.inputs['Scale'].default_value=stretch
    # uneven gloss: hands were here
    n=nt.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=2.2 if not stretch else 6; n.inputs['Detail'].default_value=8; nt.links.new(mp.outputs[0],n.inputs['Vector'])
    r=nt.nodes.new('ShaderNodeMapRange'); r.inputs['From Min'].default_value=.3; r.inputs['From Max'].default_value=.7; r.inputs['To Min'].default_value=max(.03,rough-rvar); r.inputs['To Max'].default_value=rough+rvar
    nt.links.new(n.outputs['Fac'],r.inputs['Value']); nt.links.new(r.outputs[0],b.inputs['Roughness'])
    if bump:
        n2=nt.nodes.new('ShaderNodeTexNoise'); n2.inputs['Scale'].default_value=scale; n2.inputs['Detail'].default_value=4; nt.links.new(mp.outputs[0],n2.inputs['Vector'])
        bp=nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=bump; bp.inputs['Distance'].default_value=.02; nt.links.new(n2.outputs['Fac'],bp.inputs['Height']); nt.links.new(bp.outputs[0],b.inputs['Normal'])
    if dust:
        v=nt.nodes.new('ShaderNodeTexVoronoi'); v.inputs['Scale'].default_value=9; nt.links.new(tc.outputs['Object'],v.inputs['Vector'])
        lt=nt.nodes.new('ShaderNodeMath'); lt.operation='LESS_THAN'; lt.inputs[1].default_value=.035; nt.links.new(v.outputs['Distance'],lt.inputs[0])
        mu=nt.nodes.new('ShaderNodeMath'); mu.operation='MULTIPLY'; mu.inputs[1].default_value=dust; nt.links.new(lt.outputs[0],mu.inputs[0])
        mx=nt.nodes.new('ShaderNodeMix'); mx.data_type='RGBA'; nt.links.new(mu.outputs[0],mx.inputs['Factor']); mx.inputs[6].default_value=(*col,1); mx.inputs[7].default_value=(.5,.48,.44,1); nt.links.new(mx.outputs[2],b.inputs['Base Color'])
    return m
def wood(name,a,b_,rough=.35,coat=.5,axis='X',sc_=1.0):
    m=mat(name,a,rough,0,.15,60,coat=coat); nt=m.node_tree; b=nt.nodes['Principled BSDF']; tc=[n for n in nt.nodes if n.type=='TEX_COORD'][0]
    mp=nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(.35*sc_,5*sc_,5) if axis=='X' else (5*sc_,.35*sc_,5); nt.links.new(tc.outputs['Object'],mp.inputs['Vector'])
    n=nt.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=2.2; n.inputs['Detail'].default_value=10; n.inputs['Distortion'].default_value=1.1; nt.links.new(mp.outputs[0],n.inputs['Vector'])
    cr=nt.nodes.new('ShaderNodeValToRGB'); cr.color_ramp.elements[0].position=.36; cr.color_ramp.elements[0].color=(*a,1); cr.color_ramp.elements[1].position=.66; cr.color_ramp.elements[1].color=(*b_,1)
    nt.links.new(n.outputs['Fac'],cr.inputs['Fac']); nt.links.new(cr.outputs[0],b.inputs['Base Color']); return m
def glass(name,tint=(1,1,1),rough=.02,k=1.0):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; nt.nodes.remove(nt.nodes['Principled BSDF']); o=nt.nodes['Material Output']
    t=nt.nodes.new('ShaderNodeBsdfTransparent'); t.inputs[0].default_value=(*tint,1); g=nt.nodes.new('ShaderNodeBsdfGlossy'); g.inputs['Roughness'].default_value=rough
    f=nt.nodes.new('ShaderNodeFresnel'); f.inputs[0].default_value=1.45; x=nt.nodes.new('ShaderNodeMixShader'); q=nt.nodes.new('ShaderNodeMath'); q.operation='MULTIPLY'; q.inputs[1].default_value=k; nt.links.new(f.outputs[0],q.inputs[0]); nt.links.new(q.outputs[0],x.inputs[0]); nt.links.new(t.outputs[0],x.inputs[1]); nt.links.new(g.outputs[0],x.inputs[2]); nt.links.new(x.outputs[0],o.inputs[0]); return m
# ---------- shapes
def add(me,name,m,loc=(0,0,0),rot=0,smooth=True):
    o=bpy.data.objects.new(name,me); sc.collection.objects.link(o); o.location=loc; o.rotation_euler[2]=rot
    if m: me.materials.append(m)
    if smooth: 
        for p in me.polygons: p.use_smooth=True
    return o
def bev(o,w,seg=4):
    b=o.modifiers.new('b','BEVEL'); b.width=w; b.segments=seg; b.limit_method='ANGLE'; b.harden_normals=True; return o
def box(x,y,z,w,h,d,m,r=.04,rot=0):
    bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1)
    for v in bm.verts: v.co=Vector((v.co.x*w,v.co.y*h,v.co.z*d))
    me=bpy.data.meshes.new('box'); bm.to_mesh(me); bm.free(); return bev(add(me,'box',m,(x,y,z+d/2),rot),r)
def slab(pts_outer,holes,z0,z1,m,r=.03):
    cu=bpy.data.curves.new('s','CURVE'); cu.dimensions='2D'; cu.fill_mode='BOTH'
    for ps in [pts_outer]+holes:
        sp=cu.splines.new('POLY'); sp.points.add(len(ps)-1); sp.use_cyclic_u=True
        for p,q in zip(sp.points,ps): p.co=(q[0],q[1],0,1)
    cu.extrude=(z1-z0)/2-r; cu.bevel_depth=r; cu.bevel_resolution=3; cu.offset=-r
    o=bpy.data.objects.new('slab',cu); sc.collection.objects.link(o); o.location.z=(z0+z1)/2; cu.materials.append(m); return o
def rrect(x,y,w,h,r,n=8):
    ps=[]
    for cx,cy,a in ((x+w/2-r,y+h/2-r,0),(x-w/2+r,y+h/2-r,90),(x-w/2+r,y-h/2+r,180),(x+w/2-r,y-h/2+r,270)):
        for i in range(n+1): t=math.radians(a+90*i/n); ps.append((cx+r*math.cos(t),cy+r*math.sin(t)))
    return ps
def circ(x,y,r,n=96): return [(x+r*math.cos(2*math.pi*i/n),y+r*math.sin(2*math.pi*i/n)) for i in range(n)]
def lathe(x,y,z,prof,m,n=144,fl=0,depth=0,frange=(0,1),rot=0):
    bm=bmesh.new(); rings=[]
    for r,h in prof:
        ring=[]
        for i in range(n):
            a=2*math.pi*i/n; rr=r
            if fl and frange[0]<=h<=frange[1]: rr=r-depth*max(0,math.cos(a*fl))**2.2
            ring.append(bm.verts.new((rr*math.cos(a),rr*math.sin(a),h)))
        rings.append(ring)
    for p,q in zip(rings,rings[1:]):
        for i in range(n): bm.faces.new((p[i],p[(i+1)%n],q[(i+1)%n],q[i]))
    bm.faces.new(rings[-1]); me=bpy.data.meshes.new('l'); bm.to_mesh(me); bm.free(); o=add(me,'l',m,(x,y,z),rot); e=o.modifiers.new('e','EDGE_SPLIT'); e.split_angle=math.radians(50); return o
fonts={}
def text(s,x,y,z,size,font,m,al='CENTER',sp=1,rot=0,ext=.0):
    f=fonts.setdefault(font,bpy.data.fonts.load(D+font+'.ttf')); c=bpy.data.curves.new('t','FONT'); c.body=s; c.font=f; c.size=size; c.align_x=al; c.align_y='CENTER'; c.space_character=sp; c.extrude=ext
    o=bpy.data.objects.new('t',c); sc.collection.objects.link(o); o.location=(x,y,z); o.rotation_euler[2]=rot; c.materials.append(m); return o
def ang(v): return math.radians(135-270*v)       # 0..1 -> from up, ccw
def pic(path,x,y,z,w,h,strength=1.0):
    im=bpy.data.images.load(path); m=bpy.data.materials.new('pic'); m.use_nodes=True; nt=m.node_tree; nt.nodes.remove(nt.nodes['Principled BSDF'])
    t=nt.nodes.new('ShaderNodeTexImage'); t.image=im; e=nt.nodes.new('ShaderNodeEmission'); e.inputs[1].default_value=strength; nt.links.new(t.outputs[0],e.inputs[0]); nt.links.new(e.outputs[0],nt.nodes['Material Output'].inputs[0])
    bpy.ops.mesh.primitive_plane_add(size=1,location=(x,y,z)); o=bpy.context.object; o.scale=(w,h,1); o.data.materials.append(m); return o
def pane(x,y,z,w,h,m):
    bpy.ops.mesh.primitive_plane_add(size=1,location=(x,y,z)); o=bpy.context.object; o.scale=(w,h,1); o.data.materials.append(m); return o
def screw(x,y,z,m,dark):
    lathe(x,y,z,[(.105,0),(.105,.03),(.085,.05)],m,48); a=random.uniform(0,3)
    box(x,y,z+.042,.15,.022,.01,dark,.002,a)
def area(x,y,z,sx,sy,p,col,aim=(0,0,0)):
    l=bpy.data.lights.new('a','AREA'); l.shape='RECTANGLE'; l.size=sx; l.size_y=sy; l.energy=p; l.color=col; o=bpy.data.objects.new('a',l); sc.collection.objects.link(o); o.location=(x,y,z); o.rotation_euler=(Vector(aim)-Vector((x,y,z))).to_track_quat('-Z','Y').to_euler(); return o
def plight(x,y,z,p,col,r=.05):
    l=bpy.data.lights.new('p','POINT'); l.energy=p; l.color=col; l.shadow_soft_size=r; o=bpy.data.objects.new('p',l); sc.collection.objects.link(o); o.location=(x,y,z)
def world(c,s):
    w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(*c,1); w.node_tree.nodes['Background'].inputs[1].default_value=s
VAL=dict(darkness=.35,context=.12,waiting=.4,linger=.7,clouding=.3,stress=.1,weight=.08,focus=.0)
exec(open(D+which+'.py').read())
cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=W; co=bpy.data.objects.new('c',cam); co.location=(0,0,20); sc.collection.objects.link(co); sc.camera=co
r=sc.render; r.engine='CYCLES'; sc.cycles.device='CPU'; sc.cycles.samples=spp; sc.cycles.use_denoising=True; sc.cycles.max_bounces=6; sc.cycles.caustics_reflective=False; sc.cycles.caustics_refractive=False
r.resolution_x=1800; r.resolution_y=int(1800*H/W); r.resolution_percentage=pct; r.filepath=out; sc.view_settings.view_transform='AgX'; sc.view_settings.look='AgX - Medium High Contrast'; sc.view_settings.exposure=globals().get('EXPO',0)
globals().get('RENDER',lambda:bpy.ops.render.render(write_still=True))()
