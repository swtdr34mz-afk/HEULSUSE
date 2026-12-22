# A - night train window: a rain-wet pane set in dark piano lacquer
EXPO=.6
lac=mat('lac',(.016,.028,.048),.16,0,.015,3,.07,coat=1,dust=.35)
metal=mat('m',(.33,.35,.38),.3,1,.08,60,.1,stretch=(1,30,1)); dk=mat('dk',(.006,.007,.009),.5)
rub=mat('rub',(.012,.013,.016),.5,0,.25,120,.08); cap=mat('cap',(.035,.038,.046),.30,0,.1,90,.1)
ink=mat('ink',(.72,.78,.84),.6); amber=mat('am',(1,.5,.15),.4,emit=(1,.45,.12),es=6)
# turned aluminium: the grinding runs in circles, so the lamp draws out into the two bright fans of a lathe-cut face
def turned(name,col,rough,an,coords='Object'):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(*col,1); b.inputs['Metallic'].default_value=1; b.inputs['Roughness'].default_value=rough
    b.inputs['Anisotropic'].default_value=an
    if an:
        t=nt.nodes.new('ShaderNodeTangent'); t.direction_type='RADIAL'; t.axis='Z'; nt.links.new(t.outputs[0],b.inputs['Tangent'])
        tc=nt.nodes.new('ShaderNodeTexCoord'); l=nt.nodes.new('ShaderNodeVectorMath'); l.operation='LENGTH'; sx=nt.nodes.new('ShaderNodeVectorMath'); sx.operation='MULTIPLY'; sx.inputs[1].default_value=(1,1,0); nt.links.new(tc.outputs['Object'],sx.inputs[0]); nt.links.new(sx.outputs[0],l.inputs[0])
        n=nt.nodes.new('ShaderNodeTexNoise'); n.noise_dimensions='1D'; n.inputs['Scale'].default_value=95; n.inputs['Detail'].default_value=3; nt.links.new(l.outputs['Value'],n.inputs['W'])
        r=nt.nodes.new('ShaderNodeMapRange'); r.inputs['From Min'].default_value=.3; r.inputs['From Max'].default_value=.7; r.inputs['To Min'].default_value=rough*.82; r.inputs['To Max'].default_value=rough*1.2; nt.links.new(n.outputs['Fac'],r.inputs['Value']); nt.links.new(r.outputs[0],b.inputs['Roughness'])
        bp=nt.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=.10; bp.inputs['Distance'].default_value=.002; nt.links.new(n.outputs['Fac'],bp.inputs['Height']); nt.links.new(bp.outputs[0],b.inputs['Normal'])
    return m
face=turned('face',(.66,.67,.69),.27,.88); edge=turned('edge',(.80,.81,.83),.07,0); side=turned('side',(.62,.63,.65),.30,0); gap=mat('gap',(.003,.004,.005),.6)
metals=[]
def knob3(x,y,R,h,ridges):
    '''a turned knob: the shadow gap it stands in, the knurled side (crisp V ridges), a polished bevel, the turned face'''
    lathe(x,y,.12,[(R*1.10,0),(R*1.10,.012),(R*1.06,.02)],gap,128)
    n=ridges*6; bm=bmesh.new(); rings=[]
    for r,z,d in ((R,.03,.0),(R,.05,.013),(R*.905,h-.03,.013),(R*.895,h-.012,0)):
        rings.append([bm.verts.new(((r-d*abs(((i/6)%1)*2-1))*math.cos(2*math.pi*i/n),(r-d*abs(((i/6)%1)*2-1))*math.sin(2*math.pi*i/n),z)) for i in range(n)])
    for p,q in zip(rings,rings[1:]):
        for i in range(n): bm.faces.new((p[i],p[(i+1)%n],q[(i+1)%n],q[i]))
    me=bpy.data.meshes.new('k'); bm.to_mesh(me); bm.free(); s=add(me,'k',side,(x,y,.12),0,False)
    e=lathe(x,y,.12,[(R*.895,h-.012),(R*.845,h+.022),(R*.835,h+.024),(R*.825,h+.012)],edge,192); e.modifiers.clear(); m=e.data; b2=bmesh.new(); b2.from_mesh(m); bmesh.ops.delete(b2,geom=[q for q in b2.faces if len(q.verts)>4],context='FACES_ONLY'); b2.to_mesh(m); b2.free()
    f=lathe(x,y,.12,[(R*.825,h+.012),(R*.81,h+.014),(R*.5,h+.008),(R*.2,h+.003),(R*.02,h+.001)],face,192); f.modifiers.clear()
    metals.extend((s,e,f)); return s
wx,wy,ww,wh=-.8,1.42,11.6,3.9       # (it ends where the last knob ends; gain and vol stand beside it, over octave)
slab(rrect(0,0,W-.05,H-.05,.28),[rrect(wx,wy,ww,wh,.42)],-.3,.12,lac,.05)
slab(rrect(wx,wy,ww+.02,wh+.02,.42),[rrect(wx,wy,ww-.24,wh-.24,.32)],-.28,.05,rub,.05)     # the rubber seal
pic(D+'rain.png',0,wy,-.2,13.2,wh,.72); pane(wx,wy,-.1,ww,wh,glass('g',rough=.05))
caps=[]
names=['sink','wobble','arrive','stay','reverb','chorus','dst','drown']
for i,nm in enumerate(names):
    x=-4.90+i*1.33+(.08 if i>3 else 0); y=-2.05; a=ang(VAL[nm])+random.uniform(-.02,.02)
    caps.append(knob3(x,y,.475,.50,60))
    text(nm,x,y-.80,.125,.235,'jost',ink)
for nm,y in (('gain',2.52),('vol',.72)):
    caps.append(knob3(6.15,y,.475,.50,60)); text(nm,6.15,y-.80,.125,.235,'jost',ink)
# closer: the pull towards you
x=-6.05; box(x,-2.05,.05,.1,2.0,.075,dk,.02)
for k in range(9): box(x-.36,-1.17-k*.22,.12,.14 if k%4 else .22,.012,.004,ink,.001)
FY=-2.05; brushed=mat('brushed',(.62,.63,.65),.27,1,.05,70,.05,stretch=(1,40,1))
fcap=[box(x,FY,.14,.62,.40,.34,brushed,.028),box(x,FY,.478,.62,.035,.006,gap,.001)]; metals+=fcap
text('closer',x,-3.35,.125,.235,'jost',ink)
def tri(x,y,d,m):
    s=.27; slab([(x-d*s*.55,y+s*.8),(x-d*s*.55,y-s*.8),(x+d*s*.85,y)],[],.1,.3,m,.045)
tri(5.71,-1.70,-1,brushed); metals.append(bpy.context.scene.collection.objects[-1]); tri(6.59,-1.70,1,brushed); metals.append(bpy.context.scene.collection.objects[-1]); text('octave',6.15,-2.25,.125,.21,'jost',ink)
PX=5.80; OX=6.55
lathe(PX,-2.85,.12,[(.27,0),(.27,.05),(.24,.07)],metal,96); f=lathe(PX,-2.85,.14,[(.20,0),(.20,.1),(.185,.115),(.18,.115),(.02,.105)],face,128); f.modifiers.clear(); metals.append(f); text('mood',PX,-3.35,.125,.21,'jost',ink); text('deep',OX,-3.35,.125,.21,'jost',ink)
LX,LY=6.15,-1.70       # pulse: the lamp between octave's arrows
lathe(LX,LY,.12,[(.13,0),(.13,.03),(.10,.05)],metal,64)
lens=mat('lens',(.05,.02,.008),.12,0,coat=1); lampo=lathe(LX,LY,.13,[(.085,0),(.075,.05),(.04,.08),(.005,.085)],lens,48)
# deep: a chrome toggle - washer, nut, bushing, a lever with a round tip
chrome=mat('chrome',(.80,.81,.83),.10,1); washer=turned('washer',(.60,.61,.63),.30,.7)
w=lathe(OX,-2.85,.12,[(.235,0),(.235,.02),(.225,.028),(.10,.028)],washer,96); w.modifiers.clear(); metals.append(w)
slab([(OX+.195*math.cos(math.pi/3*k+.21),-2.85+.195*math.sin(math.pi/3*k+.21)) for k in range(6)],[],.14,.10,chrome,.016); metals.append(bpy.context.scene.collection.objects[-1])
metals.append(lathe(OX,-2.85,.22,[(.125,0),(.125,.09),(.115,.10),(.085,.10),(.07,.05),(.0,.04)],chrome,96))
lever=lathe(OX,-2.85,.26,[(.045,0),(.052,.15),(.066,.40),(.078,.52),(.080,.57),(.070,.615),(.045,.645),(.004,.655)],chrome,64); metals.append(lever)
lever.rotation_euler[0]=math.radians(27)        # (down: off)
text('heulsuse',-6.52,-3.78,.125,.30,'jost',ink,'LEFT',1.5)
world((.10,.14,.2),.5); area(-7,6,8,5,2.2,700,(.75,.86,1)); area(6,-9,5,7,1,260,(1,.72,.45)); area(0,9,3,12,.5,160,(.6,.75,1)); o=area(-3,-1,14,10,6,520,(.7,.82,1),(-1,-1.5,0)); o.visible_glossy=False

# what only the metal sees: a wide soft sky above and to the left, or it would mirror a black room
co=bpy.data.collections.new('metal'); 
for q in metals: co.objects.link(q)
for L in (area(-6,7,11,7,3,760,(.86,.92,1)), area(7,-5,10,4,5,170,(1,.86,.70)), area(1,2,15,9,5,260,(.80,.88,1)), area(-12,3,2.5,4,8,500,(.80,.88,1)), area(12,-6,2.5,4,8,170,(1,.85,.7)), area(0,-12,3,14,3,260,(.9,.93,1))): L.light_linking.receiver_collection=co
def region(x0,y0,x1,y1):          # units -> whole pixels of the 3000 x 1640 panel
    r=sc.render; r.use_border=True; r.use_crop_to_border=True; X=lambda v:(v+7.5)/15; Y=lambda v:(v+4.1)/8.2
    r.border_min_x,r.border_max_x,r.border_min_y,r.border_max_y=X(x0),X(x1),Y(y0),Y(y1)
def go(path): sc.render.filepath=path; bpy.ops.render.render(write_still=True)
def RENDER():
    r=sc.render; r.resolution_x=3000; r.resolution_y=1640; r.resolution_percentage=100; O=out
    # the knobs: 8 steps from one groove to the next, each with its own dirt
    for o in fcap: o.hide_render=True
    if __import__('os').environ.get('PREVIEW'): r.resolution_percentage=40; region(-7.5,-4.1,7.5,4.1); sc.cycles.samples=24; go(O+'look.png'); return
    region(-5.50,-2.65,5.05,-1.45); sc.cycles.samples=80
    import os
    for k in ([] if os.environ.get('ONLY_PANEL') or os.environ.get('NO_ROW') else range(8)):       # (new words on the panel: ONLY_PANEL=1)
        for o in caps: o.rotation_euler[2]=-math.radians(360/60*k/8)
        go(O+f'knobs{k}.png')
    region(5.55,.12,6.75,3.12)
    for k in ([] if os.environ.get('ONLY_PANEL') else range(8)):
        for o in caps: o.rotation_euler[2]=-math.radians(360/60*k/8)
        go(O+f'side{k}.png')
    for o in caps: o.rotation_euler[2]=0       # (their shadows belong to the panel's picture; the sprites cover the caps)
    # the panel, nothing on it that moves
    region(-7.5,-4.1,7.5,4.1); sc.cycles.samples=64; go(O+'panel.png')
    if os.environ.get('NO_ROW')=='panel': return
    lever.rotation_euler[0]=-math.radians(27); region(6.05,-3.25,7.05,-2.40); sc.cycles.samples=128; go(O+'deep.png'); lever.rotation_euler[0]=math.radians(27)
    # the fader's cap with its own shadow, on nothing
    for o in fcap: o.hide_render=False
    for o in sc.objects:
        if o.type in('MESH','CURVE','FONT') and o not in fcap: o.is_shadow_catcher=True
    r.film_transparent=True; r.image_settings.color_mode='RGBA'; region(x-0+0,0,0,0) if False else region(-6.55,-2.65,-5.55,-1.45); sc.cycles.samples=128; go(O+'fader.png')
