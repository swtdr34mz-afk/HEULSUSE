# the window's still pictures, in the colours the finished render showed (a curve per channel, read off the render)
import numpy as np, cv2, re
from PIL import Image
src=open('rain.py').read()
src=src[:src.index("# finger writing")]+"\nh=np.zeros((H,W),np.float32); clear=np.zeros((H,W),np.float32)\n"+src[src.index("def drop("):src.index("xs=list(")]+src[src.index("gx=cv2.Sobel"):src.index("out=np.clip(img")]
src=src.replace("img=img*(1-a)+lens*a","img=np.zeros_like(sharp)*(1-a)+lens*a")
exec(src)
enc=lambda v:np.clip(np.clip(v,0,1)**(1/2.2)*255,0,255)
F=np.asarray(Image.open('/tmp/shots/FA.png').convert('RGB')).astype(np.float32); R=np.asarray(Image.open('rain.png').convert('RGB')).astype(np.float32)
s=1800/15; x0,x1=int((7.5-6.3)*s),int((7.5+6.3)*s); y0,y1=int((4.1-1.42-1.7)*s),int((4.1-1.42+1.7)*s)
u=(np.arange(x0,x1)+.5)/s-7.5+6.6; v=(np.arange(y0,y1)+.5)/s-(4.1-1.42-1.95)
R2=cv2.remap(cv2.GaussianBlur(R,(0,0),1.0),*(a.astype(np.float32) for a in np.meshgrid(u/13.2*2640,v/3.9*780)),cv2.INTER_LINEAR); F2=F[y0:y1,x0:x1]
lut=[]
for c in range(3):
    b=R2[...,c].astype(int).ravel(); f=F2[...,c].ravel(); xs=[0];ys=[4+6*c]
    for q in range(4,256,6):
        m=abs(b-q)<4
        if m.sum()>60: xs.append(q);ys.append(np.median(f[m]))
    xs.append(256);ys.append(max(ys[-1],235)); ys=np.maximum.accumulate(ys); lut.append(cv2.GaussianBlur(np.interp(np.arange(256),xs,ys).reshape(1,-1),(0,0),4).ravel())
tone=lambda im:np.dstack([np.interp(enc(im)[...,c],np.arange(256),lut[c]) for c in range(3)])
def cut(im):   # inner pane 12.96 x 3.66 units -> 1944 x 549
    m=.12*200; return cv2.resize(im[int(m):H-int(m),int(m):W-int(m)],(1944,549),interpolation=cv2.INTER_AREA)
cr=np.random.default_rng(3).normal(0,1.1,(549,1944,1))
Image.fromarray(np.clip(cut(tone(fog))+cr,0,255).astype(np.uint8)).save('parts/fog.png'); Image.fromarray(np.clip(cut(tone(sharp*.8))+cr*.6,0,255).astype(np.uint8)).save('parts/night.png')
al=a[...,0]; rgb=tone(np.clip(img/np.maximum(al,.05)[...,None],0,1)); q=cut(np.dstack([rgb*al[...,None],al*255])); A=q[...,3:]/255
Image.fromarray(np.clip(np.dstack([q[...,:3]/np.maximum(A,.02),q[...,3]]),0,255).astype(np.uint8),'RGBA').save('parts/drops.png')
f=np.asarray(Image.open('parts/fog.png')).astype(float);d=np.asarray(Image.open('parts/drops.png')).astype(float); Image.fromarray((f*(1-d[...,3:]/255)+d[...,:3]*d[...,3:]/255).astype(np.uint8)).save('/tmp/shots/win.png'); print([l[[0,40,80,120,200,255]].round() for l in lut])
