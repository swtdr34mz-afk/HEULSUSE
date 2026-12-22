from PIL import Image
P='/home/claude/design/parts/'; Q='/home/claude/design/parts3/'; R='/home/claude/heulsuse/res/'
o=Image.new('RGB',(2480,1920))        # the row of eight, then gain and vol
for i in range(8):
    o.paste(Image.open(P+f'knobs{i}.png').convert('RGB').crop((0,0,2000,240)),(0,240*i)); s=Image.open(Q+f'side{i}.png').convert('RGB')
    for k,y in enumerate((2.52,.72)): c=int(round((3.12-y)*200)); o.paste(s.crop((0,c-120,240,c+120)),(2000+240*k,240*i))
o.save(R+'knobs.jpg',quality=93,subsampling=0)
for n in('fog','night'): Image.open(P+n+'.png').convert('RGB').crop((0,0,1704,549)).save(R+n+'.jpg',quality=93,subsampling=0)
Image.open(P+'drops.png').crop((0,0,1704,549)).save(R+'drops.png',optimize=True)
import numpy as np, cv2
P=Q
full=Image.open(P+'panel.png').convert('RGB'); print('panel',full.size)
x=np.asarray(full).astype(np.float32); H,W=x.shape[:2]     # beyond the rounded case: dark
yy,xx=np.mgrid[0:H,0:W]; hx,hy,rr=W/2-7,H/2-7,54; dx=np.abs(xx+.5-W/2)-hx+rr; dy=np.abs(yy+.5-H/2)-hy+rr
d=np.hypot(np.maximum(dx,0),np.maximum(dy,0))+np.minimum(np.maximum(dx,dy),0)-rr; m=np.clip(-d/2,0,1)[...,None]
Image.fromarray((x*m+np.array([8,12,19])*(1-m)).astype(np.uint8)).save(R+'panel.jpg',quality=93,subsampling=0)
x=Image.open(P+'deep.png').convert('RGB'); a=np.dstack([np.asarray(x),np.full(x.size[::-1],255,np.uint8)]); h,w=a.shape[:2]; print('deep',x.size)      # the switch, up; its edges melt into the panel
e=np.minimum(np.minimum(np.arange(w),w-1-np.arange(w))[None,:],np.minimum(np.arange(h),7*(h-1-np.arange(h)))[:,None]); a[...,3]=np.clip(e/14,0,1)*255; Image.fromarray(a,'RGBA').save(R+'deep.png')
x=Image.open(P+'fader.png'); a=np.asarray(x).copy(); h,w=a.shape[:2]                           # its shadow runs out before the picture ends
e=np.minimum.reduce([np.minimum(np.arange(w),w-1-np.arange(w))[None,:].repeat(h,0),np.minimum(np.arange(h),h-1-np.arange(h))[:,None].repeat(w,1)])
a[...,3]=a[...,3]*np.clip(e/36,0,1)**1.3; x=Image.fromarray(a,'RGBA'); print('fader',x.size,x.mode); x.save(R+'fader.png')
