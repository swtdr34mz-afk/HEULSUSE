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
names=['darkness','context','waiting','linger','clouding','stress','weight','focus']
for i,nm in enumerate(names):
    x=-4.35+i*1.24+(.16 if i>3 else 0); y=-2.05; a=ang(VAL[nm])+random.uniform(-.02,.02)
    lathe(x,y,.12,[(.52,0),(.52,.03),(.50,.05)],metal,96)
    lathe(x,y,.15,[(.45,0),(.445,.1),(.40,.5),(.37,.56),(.33,.575),(.05,.56)],cap,192,fl=28,depth=.014,frange=(.09,.51),rot=random.random())
    box(x-math.sin(a)*.23,y+math.cos(a)*.23,.72,.035,.24,.012,ink,.004,a)
    text(nm,x,y-.80,.125,.235,'jost',ink)
# looming: the pull towards you
x=-6.05; box(x,-2.05,.05,.1,2.0,.075,dk,.02)
for k in range(9): box(x-.36,-1.17-k*.22,.12,.14 if k%4 else .22,.012,.004,ink,.001)
box(x,-2.35,.14,.62,.40,.34,cap,.07); box(x,-2.35,.475,.5,.03,.012,ink,.004)
text('looming',x,-3.35,.125,.235,'jost',ink)
def tri(x,y,d,m):
    s=.27; slab([(x-d*s*.55,y+s*.8),(x-d*s*.55,y-s*.8),(x+d*s*.85,y)],[],.1,.3,m,.045)
tri(5.80,-1.70,-1,metal); tri(6.50,-1.70,1,metal); text('altitude',6.15,-2.25,.125,.21,'jost',ink)
lathe(6.15,-2.85,.12,[(.27,0),(.27,.05),(.24,.07)],metal,96); lathe(6.15,-2.85,.15,[(.20,0),(.20,.1),(.17,.13),(.02,.12)],cap,96); text('paradigm',6.15,-3.35,.125,.21,'jost',ink)
lathe(6.72,-2.85,.12,[(.06,0),(.05,.03),(.02,.05)],amber,32); plight(6.72,-2.85,.3,.6,(1,.45,.12))
text('heulsuse',-6.52,-3.78,.125,.30,'jost',ink,'LEFT',1.5); text('SWTDR34MZ',6.55,-3.78,.125,.15,'barlow',ink,'RIGHT',1.2)
world((.10,.14,.2),.5); area(-7,6,8,5,2.2,700,(.75,.86,1)); area(6,-9,5,7,1,260,(1,.72,.45)); area(0,9,3,12,.5,160,(.6,.75,1)); o=area(-3,-1,14,10,6,520,(.7,.82,1),(-1,-1.5,0)); o.visible_glossy=False
