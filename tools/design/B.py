# B - the last reel: the tape machine itself, its two reels behind smoked glass
EXPO=.35
ham=mat('ham',(.040,.058,.050),.36,0,.55,16,.08,coat=.3,dust=.5); dk=mat('dk',(.007,.007,.007),.55,0,.1,90)
al=mat('al',(.42,.42,.40),.40,1,0,40,.03); steel=mat('st',(.6,.6,.6),.12,1,.02); tape=mat('tp',(.10,.045,.022),.30,0,0,1,.05)
cream=mat('cr',(.52,.44,.31),.34,0,.05,50,.12,coat=.3); black=mat('bk',(.012,.012,.012),.3,0,.08,90,.1); ink=mat('ink',(.75,.70,.56),.6); red=mat('red',(.30,.025,.015),.35)
well=mat('well',(.012,.013,.012),.5,0,.2,70)
gx,gy,gw,gh=0,1.35,13.9,4.6
slab(rrect(0,0,W-.05,H-.05,.18),[rrect(gx,gy,gw,gh,.3)],-.75,.12,ham,.045); pane(0,gy,-.7,gw,gh,well)
def reel(x,y,fill,rot):
    lathe(x,y,-.68,[(fill,0),(fill,.24),(fill-.01,.25)],tape,192)
    for r in [fill-.1*i for i in range(1,int((fill-.7)/.1))]: 
        lathe(x,y,-.43,[(r,0),(r,.0012)],tape if int(r*10)%2 else mat('t2',(.15,.07,.035),.25),160)
    holes=[]
    for k in range(3):
        a0=rot+k*2*math.pi/3; p=[]
        for i in range(17): a=a0-.80+1.6*i/16; p.append((1.86*math.cos(a)+0,1.86*math.sin(a)))
        for i in range(17): a=a0+.62-1.24*i/16; p.append((.82*math.cos(a),.82*math.sin(a)))
        holes.append(p)
    o=slab(circ(0,0,2.06),holes,-.40,-.34,al,.012); o.location.x=x; o.location.y=y
    lathe(x,y,-.40,[(.52,0),(.52,.12),(.48,.15),(.2,.15)],black,96); lathe(x,y,-.25,[(.17,0),(.17,.16),(.12,.2)],steel,64)
    for k in range(3): a=rot+.5+k*2*math.pi/3; box(x+.32*math.cos(a),y+.32*math.sin(a),-.26,.22,.06,.03,steel,.01,a)
reel(-4.45,1.5,1.92,.35); reel(4.45,1.5,1.25,.95)
# the tape's path and the heads
def strip(x0,y0,x1,y1): L=math.hypot(x1-x0,y1-y0); box((x0+x1)/2,(y0+y1)/2,-.62,L,.018,.28,tape,.003,math.atan2(y1-y0,x1-x0))
path=[(-5.0,-.35),(-2.15,-.52),(-1.0,-.42),(1.0,-.42),(2.15,-.52),(4.95,.35)]
for p,q in zip(path,path[1:]): strip(*p,*q)
for x in (-2.15,2.15): lathe(x,-.36,-.68,[(.15,0),(.15,.36),(.2,.37),(.2,.42),(.05,.43)],steel,64)
box(0,-.12,-.68,2.3,.52,.42,al,.08); 
for x in (-.65,0,.65): box(x,-.33,-.66,.34,.18,.5,steel,.05)
# the preset on the leader's label
box(0,1.95,-.68,3.5,1.5,.1,black,.05); box(0,1.95,-.6,3.3,1.3,.03,cream,.02,.012); pen=mat('pen',(.02,.03,.09),.6)
text('Empty Chair',0,2.02,-.565,.62,'caveat',pen,rot=.02); box(0,1.66,-.568,2.8,.012,.002,red,.0005,.012); text('someone gone   ·   01',0,1.48,-.565,.19,'barlow',red,sp=1.1,rot=.012); text('HEULSUSE',0,2.42,-.565,.17,'barlow',red,sp=1.6,rot=.012)
pane(gx,gy,.02,gw,gh,glass('smoke',(.84,.78,.70),.30,.30))
names=[('darkness',-6.35,-1.72),('context',-4.95,-1.72),('waiting',-3.55,-1.72),('linger',-2.15,-1.72),('clouding',-6.35,-3.12),('stress',-4.95,-3.12),('weight',-3.55,-3.12),('focus',-2.15,-3.12)]
names=[(n,(x if i<8 else x),y) for i,(n,x,y) in enumerate(names)]
# two either side: the upper row's last pair and the lower row's go to the right
pos={'darkness':(-6.4,-1.72),'context':(-5.0,-1.72),'clouding':(-6.4,-3.1),'stress':(-5.0,-3.1),'waiting':(5.0,-1.72),'linger':(6.4,-1.72),'weight':(5.0,-3.1),'focus':(6.4,-3.1)}
for nm,(x,y) in pos.items():
    a=ang(VAL[nm])+random.uniform(-.02,.02); m=cream if nm!='focus' else mat('cr2',(.60,.55,.45),.38,0,.05,50,.1)
    lathe(x,y,.12,[(.50,0),(.49,.06),(.42,.10),(.40,.14),(.375,.48),(.35,.53),(.30,.545),(.05,.53)],m,192,fl=18,depth=.022,frange=(.13,.49),rot=a)
    box(x-math.sin(a)*.34,y+math.cos(a)*.34,.24,.035,.28,.02,black,.004,a); box(x-math.sin(a)*.17,y+math.cos(a)*.17,.655,.035,.26,.01,black,.003,a)
    text(nm.upper(),x,y-.70,.128,.215,'barlow',ink,sp=1.12)
box(0,-2.25,.02,.12,2.2,.105,dk,.02)
for k in range(11): 
    for s in (-1,1): box(s*.42,-1.25-k*.2,.12,.1 if k%5 else .2,.014,.004,ink,.001)
box(0,-2.65,.14,.72,.46,.36,cream,.08); box(0,-2.65,.495,.6,.035,.012,red,.004); text('LOOMING',0,-3.80,.128,.215,'barlow',ink,sp=1.12)
def key(x,y,w,m,l): box(x,y,.08,w,.62,.30,m,.07); text(l,x,y-.62,.128,.2,'barlow',ink,sp=1.12)
for x,d in ((-2.85,-1),(-2.05,1)):
    box(x,-2.35,.08,.70,.78,.30,cream,.07); slab([(x-d*.12,-2.35+.17),(x-d*.12,-2.35-.17),(x+d*.17,-2.35)],[],.378,.392,black,.003)
text('ALTITUDE',-2.45,-3.02,.128,.215,'barlow',ink,sp=1.12)
box(2.1,-2.35,.08,.78,.78,.30,mat('redk',(.33,.03,.02),.33,0,.05,50,coat=.3),.07); text('PARADIGM',2.1,-3.02,.128,.215,'barlow',ink,sp=1.12)
lamp=mat('lamp',(1,.35,.1),.3,emit=(1,.32,.06),es=5); lathe(2.95,-2.35,.12,[(.13,0),(.13,.05),(.1,.07)],steel,48); lathe(2.95,-2.35,.15,[(.085,0),(.07,.06),(.03,.09)],lamp,48); plight(2.95,-2.35,.45,1.2,(1,.35,.08)); text('OMEN',2.95,-3.02,.128,.215,'barlow',ink,sp=1.12)
for x in (-7.2,7.2):
    for y in (3.8,-3.8): screw(x,y,.12,steel,dk)
text('SWTDR34MZ',3.0,-3.84,.128,.15,'barlow',ink,'CENTER',1.2)
plight(0,3.25,-.1,16,(1,.62,.30),.1); plight(-6.7,3.3,-.1,8,(1,.62,.3),.1); plight(6.7,3.3,-.1,8,(1,.62,.3),.1); plight(0,-.75,-.2,5,(1,.62,.3),.1)
world((.16,.15,.13),.5); area(-7,6,8,4,2.5,650,(1,.93,.82)); area(7,-8,6,6,1,200,(.65,.8,1)); area(0,9,3,12,.4,90,(1,.9,.8)); area(-5,4,13,7,4,330,(1,.93,.84),(-1,.5,0)); area(5,3,15,5,3,110,(1,.95,.88),(4,1,0))
