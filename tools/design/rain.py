# the rain window: night street far away and out of focus, fog on the glass, a name written with a finger, drops as little lenses
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
rng=np.random.default_rng(7); W,H=2640,780; S=1
yy,xx=np.mgrid[0:H,0:W].astype(np.float32)
bg=np.zeros((H,W,3),np.float32)
t=(yy/H)[...,None]; bg+= (1-t)*np.array([.018,.035,.065])+t*np.array([.03,.05,.07])
def disc(x,y,r,c,a):
    d=np.sqrt((xx-x)**2+(yy-y)**2); m=np.clip((r-d)/3,0,1)*(.75+.25*np.clip(d/r,0,1)**3); bg[:]+=m[...,None]*np.array(c)*a
for i in range(46):
    x=rng.uniform(0,W); y=H*.60+rng.normal(0,70); c=[(1,.62,.28),(1,.5,.2),(.45,.65,1),(1,.8,.55),(.9,.2,.15)][rng.integers(5)]
    disc(x,y,rng.uniform(16,46),c,rng.uniform(.05,.28))
# one lit window, alone
cv2.rectangle(bg,(1985,150),(2065,270),(1.0,.62,.26),-1); cv2.rectangle(bg,(2021,150),(2028,270),(.1,.07,.05),-1); cv2.rectangle(bg,(1985,206),(2065,212),(.1,.07,.05),-1)
sharp=cv2.GaussianBlur(bg,(0,0),7); fogbg=cv2.GaussianBlur(bg,(0,0),48)
fog=fogbg*.75+np.array([.030,.042,.055])*(0.8+.35*cv2.GaussianBlur(rng.random((H,W)).astype(np.float32),(0,0),60)[...,None]*2)
# finger writing: clears the fog
m=Image.new('L',(W,H),0); d=ImageDraw.Draw(m); f=ImageFont.truetype('reenie.ttf',400); s='empty chair'; w=d.textlength(s,font=f); d.text(((W-w)/2-60,120),s,font=f,fill=255)
wr=np.array(m,np.float32)/255; wr=cv2.GaussianBlur(cv2.dilate(wr,cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(11,11))),(0,0),2.2)
clear=wr.copy(); h=np.zeros((H,W),np.float32)
def drop(x,y,r,e=1.0):
    x0,x1,y0,y1=int(max(0,x-r*1.3)),int(min(W,x+r*1.3+1)),int(max(0,y-r*2)),int(min(H,y+r*2+1))
    if x1<=x0 or y1<=y0:return
    X=xx[y0:y1,x0:x1]-x; Y=yy[y0:y1,x0:x1]-y; k=np.where(Y<0,1/(e*1.35),1/e); wob=1+.12*np.sin(np.arctan2(Y,X)*3+x)
    q=1-(X*X+(Y*k)**2)/(r*wob)**2; v=np.sqrt(np.clip(q,0,1))*r*.62; h[y0:y1,x0:x1]=np.maximum(h[y0:y1,x0:x1],v)
for i in range(2600): drop(rng.uniform(0,W),rng.uniform(0,H),rng.uniform(1.6,5))
for i in range(260): drop(rng.uniform(0,W),rng.uniform(0,H),rng.uniform(5,12),rng.uniform(1,1.3))
xs=list(rng.uniform(30,430,6))+list(rng.uniform(2080,W-30,7))+[560,740,1190,1610,1880]          # runs: some start under the letters
for x in xs:
    y=rng.uniform(-50,H*.3) if x not in (560,740,1190,1610,1880) else rng.uniform(440,490); L=rng.uniform(200,620); y1=min(y+L,H+20); px=x; p=y
    while p<y1:
        px+=rng.normal(0,.9); a=(p-y)/L; ww=3.5+4*a; xa=int(px); cv2.circle(clear,(xa,int(p)),int(ww+1),1.0,-1); h[max(0,int(p)-12):int(p)+12,max(0,xa-10):xa+10]*=.0
        if rng.random()<.035: drop(px+rng.normal(0,2),p,rng.uniform(2,5))
        p+=2
    drop(px,y1,rng.uniform(11,17),1.35)
clear=np.clip(cv2.GaussianBlur(clear,(0,0),1.2),0,1)
img=fog*(1-clear[...,None])+sharp*clear[...,None]*.8
# beads gathering along the lower edge of the writing
gx=cv2.Sobel(h,cv2.CV_32F,1,0,ksize=3)/4; gy=cv2.Sobel(h,cv2.CV_32F,0,1,ksize=3)/4
rx=np.clip(xx-gx*90,0,W-1).astype(np.float32); ry=np.clip(yy-gy*150,0,H-1).astype(np.float32)
lens=cv2.remap(sharp,rx,ry,cv2.INTER_LINEAR)*1.5+.006
a=np.clip(h*2,0,1)[...,None]; img=img*(1-a)+lens*a
n=np.dstack([-gx,-gy,np.ones_like(h)]); n/=np.linalg.norm(n,axis=2,keepdims=True); l=np.array([-.5,-.62,.6]); l/=np.linalg.norm(l)
sp=np.clip((n@l),0,1)**60*a[...,0]; img+=sp[...,None]*np.array([.75,.85,1])*.75
rim=np.clip(gy,0,1)*a[...,0]; img*=1-.35*rim[...,None]
out=np.clip(img,0,1)**(1/2.2); out=np.clip(out,0,1); Image.fromarray((out*255).astype(np.uint8)).save('rain.png')
Image.fromarray((np.clip(h/12,0,1)*255).astype(np.uint8)).save('rain_h.png')
