# C - five lights: a velvet-lined case, tarnished brass, one small flame a voice - the oldest goes out
EXPO=.7
vel=mat('vel',(.095,.012,.034),.95,0,.5,130,.03,sheen=1); vm=vel.node_tree.nodes['Principled BSDF']; vm.inputs['Sheen Tint'].default_value=(.55,.12,.22,1)
brass=mat('br',(.60,.40,.17),.34,1,.03,60,.07); brd=mat('brd',(.30,.19,.085),.42,1,.05,40,.08); dk=mat('dk',(.01,.006,.006),.6)
wal=wood('wal',(.035,.014,.007),(.13,.052,.022),.3,.7); ink=mat('ink',(.02,.010,.006),.7); gold=mat('go',(.85,.63,.32),.5,.2)
slab(rrect(0,0,W-.05,H-.05,.35),[rrect(0,0,W-1.1,H-1.1,.3)],-.5,.35,wal,.10)
slab(rrect(0,0,W-1.06,H-1.06,.3),[rrect(0,0,W-1.22,H-1.22,.24)],-.4,.24,brass,.03)
# the velvet, softly padded
n=220; bm=bmesh.new(); vs=[]
hx,hy=(W-1.15)/2,(H-1.15)/2; kn=[(-5.1+i*1.457,-1.0-.30*(1-((i-3.5)/3.5)**2)) for i in range(8)]; lampx=[(-4.6+i*2.3,1.75+.35*(1-((i-2)/2)**2)) for i in range(5)]
for j in range(n+1):
    row=[]
    for i in range(n*2+1):
        x=-hx+2*hx*i/(2*n); y=-hy+2*hy*j/n; e=min(hx-abs(x),hy-abs(y)); z=-.02-.22*math.exp(-(e/.22)**1.3)+.05*math.sin(x*.9+.5)*math.sin(y*1.1)
        for (cx,cy) in kn+lampx: 
            d=math.hypot(x-cx,y-cy); z-=.10*math.exp(-(d/.62)**4)
        row.append(bm.verts.new((x,y,z)))
    vs.append(row)
for j in range(n):
    for i in range(2*n): bm.faces.new((vs[j][i],vs[j][i+1],vs[j+1][i+1],vs[j+1][i]))
me=bpy.data.meshes.new('v'); bm.to_mesh(me); bm.free(); add(me,'v',vel)
# five lights
lit=[1,1,1,.35,0]
for (x,y),a in zip(lampx,lit):
    lathe(x,y,-.08,[(.60,0),(.60,.07),(.55,.12),(.50,.13),(.47,.07)],brass,128,fl=40,depth=.02,frange=(.0,.08))
    m=bpy.data.materials.new('fl'); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(.05,.03,.02,1); b.inputs['Roughness'].default_value=.25
    lw=nt.nodes.new('ShaderNodeTexCoord'); gr=nt.nodes.new('ShaderNodeTexGradient'); gr.gradient_type='SPHERICAL'; mp=nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(2.3,1.75,.01); mp.inputs['Location'].default_value=(0,.12,0); nt.links.new(lw.outputs['Object'],mp.inputs[0]); nt.links.new(mp.outputs[0],gr.inputs[0])
    cr=nt.nodes.new('ShaderNodeValToRGB'); e=cr.color_ramp.elements; e[0].position=0; e[0].color=(.10,.012,.002,1); e[1].position=.95; e[1].color=(1,.80,.42,1); q=e.new(.45); q.color=(.75,.16,.02,1); nt.links.new(gr.outputs[0],cr.inputs[0]); nt.links.new(cr.outputs[0],b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value=1.5*a
    lathe(x,y,-.04,[(.47,0),(.45,.10),(.36,.18),(.2,.23),(.03,.245)],m,96)
    if a: plight(x,y,.75,17*a,(1,.42,.12),.25)
# the brass plate with the name
box(0,.42,-.03,4.3,.86,.12,brass,.05); text('Empty Chair',0,.45,.0935,.50,'bodonii',ink)
for x in (-1.98,1.98): screw(x,.42,.09,brd,dk)
names=['darkness','context','waiting','linger','clouding','stress','weight','focus']
for (x,y),nm in zip(kn,names):
    a=ang(VAL[nm])+random.uniform(-.02,.02)
    lathe(x,y,-.06,[(.52,0),(.52,.07),(.49,.10),(.40,.12),(.385,.40),(.36,.46),(.30,.48),(.22,.455),(.03,.45)],brass if random.random()<.7 else brd,192,fl=36,depth=.018,frange=(.12,.41),rot=a)
    box(x-math.sin(a)*.27,y+math.cos(a)*.27,.415,.045,.2,.02,ink,.004,a)
    text(nm,x,y-.78,.03,.27,'bodoni',gold,ext=.004)
box(-6.25,.35,-.05,.62,3.3,.08,brd,.05); box(-6.25,.35,.0,.09,2.7,.04,dk,.01); box(-6.25,-.35,.05,.66,.44,.36,brass,.09); box(-6.25,-.35,.40,.5,.03,.014,ink,.004); text('looming',-6.25,-1.62,.04,.27,'bodoni',gold,ext=.004)
for x,d in ((5.86,-1),(6.50,1)): slab([(x-d*.2,.95+.27),(x-d*.2,.95-.27),(x+d*.28,.95)],[],-.02,.2,brass,.05)
text('altitude',6.18,.45,.04,.25,'bodoni',gold,ext=.004)
lathe(6.18,-.25,-.05,[(.34,0),(.34,.08),(.30,.12)],brd,96); lathe(6.18,-.25,.05,[(.24,0),(.24,.12),(.2,.16),(.03,.15)],brass,96); text('paradigm',6.18,-.85,.04,.25,'bodoni',gold,ext=.004)
text('heulsuse',0,-2.92,.03,.66,'bodonii',gold,ext=.01); text('SWTDR34MZ',6.6,-3.12,.02,.14,'barlow',gold,'RIGHT',1.2)
world((.14,.09,.09),.45); area(-7,6,7,4,2,520,(1,.80,.62)); area(7,-7,5,5,1,220,(.55,.6,1)); area(0,9,3,12,.4,90,(1,.8,.7)); area(-3,1,14,9,5,330,(1,.86,.70),(-1,0,0)); area(6,0,13,4,6,110,(1,.88,.74),(5,0,0))
