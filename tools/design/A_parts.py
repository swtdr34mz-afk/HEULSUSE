# A - night train window: a rain-wet pane set in dark piano lacquer
EXPO=.6
lac=mat('lac',(.016,.028,.048),.16,0,.015,3,.07,coat=1,dust=.35)
metal=mat('m',(.33,.35,.38),.3,1,.08,60,.1,stretch=(1,30,1)); dk=mat('dk',(.006,.007,.009),.5)
rub=mat('rub',(.012,.013,.016),.5,0,.25,120,.08); cap=mat('cap',(.035,.038,.046),.30,0,.1,90,.1)
ink=mat('ink',(.72,.78,.84),.6); amber=mat('am',(1,.5,.15),.4,emit=(1,.45,.12),es=6)
wx,wy,ww,wh=0,1.42,13.2,3.9
slab(rrect(0,0,W-.05,H-.05,.28),[rrect(wx,wy,ww,wh,.42)],-.3,.12,lac,.05)
slab(rrect(wx,wy,ww+.02,wh+.02,.42),[rrect(wx,wy,ww-.24,wh-.24,.32)],-.28,.05,rub,.05)     # the rubber seal
pic(D+'rain.png',wx,wy,-.2,ww,wh,.72); pane(wx,wy,-.1,ww,wh,glass('g',rough=.05))
caps=[]
names=['darkness','context','waiting','linger','clouding','stress','weight','focus']
for i,nm in enumerate(names):
    x=-4.35+i*1.24+(.16 if i>3 else 0); y=-2.05; a=ang(VAL[nm])+random.uniform(-.02,.02)
    lathe(x,y,.12,[(.52,0),(.52,.03),(.50,.05)],metal,96)
    o=lathe(x,y,.15,[(.45,0),(.445,.1),(.40,.5),(.37,.56),(.33,.575),(.05,.56)],cap,196,fl=28,depth=.014,frange=(.09,.51),rot=0); caps.append(o)
    text(nm,x,y-.80,.125,.235,'jost',ink)
# looming: the pull towards you
x=-6.05; box(x,-2.05,.05,.1,2.0,.075,dk,.02)
for k in range(9): box(x-.36,-1.17-k*.22,.12,.14 if k%4 else .22,.012,.004,ink,.001)
FY=-2.05; fcap=[box(x,FY,.14,.62,.40,.34,cap,.07),box(x,FY,.475,.5,.03,.012,ink,.004)]
text('looming',x,-3.35,.125,.235,'jost',ink)
def tri(x,y,d,m):
    s=.27; slab([(x-d*s*.55,y+s*.8),(x-d*s*.55,y-s*.8),(x+d*s*.85,y)],[],.1,.3,m,.045)
tri(5.80,-1.70,-1,metal); tri(6.50,-1.70,1,metal); text('altitude',6.15,-2.25,.125,.21,'jost',ink)
PX=5.80; OX=6.55
lathe(PX,-2.85,.12,[(.27,0),(.27,.05),(.24,.07)],metal,96); lathe(PX,-2.85,.15,[(.20,0),(.20,.1),(.17,.13),(.02,.12)],cap,96); text('paradigm',PX,-3.35,.125,.21,'jost',ink); text('omen',OX,-3.35,.125,.21,'jost',ink)
lathe(OX,-2.85,.12,[(.13,0),(.13,.03),(.10,.05)],metal,64)
lens=mat('lens',(.05,.02,.008),.12,0,coat=1); lampo=lathe(OX,-2.85,.13,[(.085,0),(.075,.05),(.04,.08),(.005,.085)],lens,48)
text('heulsuse',-6.52,-3.78,.125,.30,'jost',ink,'LEFT',1.5)
world((.10,.14,.2),.5); area(-7,6,8,5,2.2,700,(.75,.86,1)); area(6,-9,5,7,1,260,(1,.72,.45)); area(0,9,3,12,.5,160,(.6,.75,1)); o=area(-3,-1,14,10,6,520,(.7,.82,1),(-1,-1.5,0)); o.visible_glossy=False

def region(x0,y0,x1,y1):          # units -> whole pixels of the 3000 x 1640 panel
    r=sc.render; r.use_border=True; r.use_crop_to_border=True; X=lambda v:(v+7.5)/15; Y=lambda v:(v+4.1)/8.2
    r.border_min_x,r.border_max_x,r.border_min_y,r.border_max_y=X(x0),X(x1),Y(y0),Y(y1)
def go(path): sc.render.filepath=path; bpy.ops.render.render(write_still=True)
def RENDER():
    r=sc.render; r.resolution_x=3000; r.resolution_y=1640; r.resolution_percentage=100; O=out
    # the knobs: 8 steps from one groove to the next, each with its own dirt
    for o in fcap: o.hide_render=True
    region(-4.95,-2.65,5.05,-1.45); sc.cycles.samples=80
    for k in range(8):
        for o in caps: o.rotation_euler[2]=-math.radians(360/28*k/8)
        go(O+f'knobs{k}.png')
    for o in caps: o.rotation_euler[2]=0       # (their shadows belong to the panel's picture; the sprites cover the caps)
    # the lamp, lit
    b=lens.node_tree.nodes['Principled BSDF']; b.inputs['Emission Color'].default_value=(1,.42,.10,1); b.inputs['Emission Strength'].default_value=5
    l=bpy.data.lights.new('p','POINT'); l.energy=1.0; l.color=(1,.45,.12); l.shadow_soft_size=.04; lo=bpy.data.objects.new('p',l); sc.collection.objects.link(lo); lo.location=(OX,-2.85,.33)
    region(OX-.5,-3.25,OX+.5,-2.45); go(O+'lamp.png'); lo.hide_render=True; b.inputs['Emission Strength'].default_value=0
    # the panel, nothing on it that moves
    r.use_border=False; r.use_crop_to_border=False; sc.cycles.samples=56; go(O+'panel.png')
    # the fader's cap with its own shadow, on nothing
    for o in fcap: o.hide_render=False
    for o in sc.objects:
        if o.type in('MESH','CURVE','FONT') and o not in fcap: o.is_shadow_catcher=True
    r.film_transparent=True; r.image_settings.color_mode='RGBA'; region(x-0+0,0,0,0) if False else region(-6.55,-2.65,-5.55,-1.45); sc.cycles.samples=128; go(O+'fader.png')
