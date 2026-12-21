import glob,re,sys,json,numpy as np,warnings; warnings.filterwarnings('ignore')
sys.path.insert(0,'/tmp'); from spec import load
from scipy.ndimage import gaussian_filter1d, maximum_filter1d
from scipy.signal import resample_poly
SR=24000; N=8192; HOP=480
GF=np.geomspace(50,8000,45)      # the grid of the body curve
def stft(x):
    w=np.hanning(N); x=np.pad(x,(N//2,N//2)); k=range(0,len(x)-N,HOP); return np.abs(np.fft.rfft(np.array([x[i:i+N]*w for i in k]),axis=1)).T/(N/4)
F=np.fft.rfftfreq(N,1/SR)
def comb(n,curve,hn=None,wid=1.6):
    f0=440*2**((n-69)/12); t=np.zeros(len(F)); b=SR/N
    for h in range(1,60):
        f=h*f0
        if f>7500: break
        a=curve(f)*(1 if hn is None else hn[min(h,len(hn))-1]); i=np.arange(max(0,int(f/b)-4),int(f/b)+6); t[i]+=a*np.exp(-.5*((i*b-f)/(b*wid*.6))**2)
    return t
def analyse(p):
    sr,x=load(p); x=resample_poly(x,1,2); S=stft(x); S[F<58]*=.0
    # hum lines: what stands in the quietest moments
    e=S.sum(0); q=np.median(S[:,e<=np.percentile(e,4)],axis=1); S=np.maximum(S-1.2*q[:,None],0)
    notes=np.arange(34,90)
    pk=np.percentile(S,97,axis=1); lev=np.array([pk[(F>=g/1.09)&(F<=g*1.09)].max(initial=1e-7) for g in GF]); lev=np.maximum(lev,1e-6)
    curve=lambda f:np.exp(np.interp(np.log(f),np.log(GF),np.log(lev)))
    hn=np.ones(12)
    for it in range(3):
        W=np.array([comb(n,curve,hn) for n in notes]).T; nm=np.sqrt((W**2).sum(0))+1e-12; W/=nm
        V=S**.6; W6=W**.6; H=np.full((len(notes),S.shape[1]),.1)
        for _ in range(120): H*=(W6.T@V)/(W6.T@(W6@H)+.02*V.max()+1e-9)
        A=(H**(1/.6))/nm[:,None]; act=gaussian_filter1d(H,2,axis=1); th=.16*act.max()
        # partial levels of clearly sounding notes, where no other note's partial is near
        rows=[]
        for t in range(0,S.shape[1],4):
            on=[i for i in range(len(notes)) if act[i,t]>max(th,.25*act[:,t].max())]
            fs=[(440*2**((notes[i]-69)/12)) for i in on]
            for a,f0 in enumerate(fs):
                for h in range(1,41):
                    f=f0*h
                    if f>7000: break
                    if any(abs(f-g*max(1,round(f/g)))<11 for b,g in enumerate(fs) if b!=a): continue
                    k=int(round(f/(SR/N))); m=S[max(0,k-2):k+3,t].max(); rows.append((on[a],h,f,np.log(m+1e-6),t,A[on[a],t]))
        if len(rows)<40: break
        R=np.array(rows); y=R[:,3]-np.log(R[:,5]+1e-5)
        # y = E(f) + H(h): two smooth curves
        Hc=np.zeros(12); hi=np.minimum(R[:,1].astype(int),12)-1; gi=np.clip(np.round(np.interp(np.log(R[:,2]),np.log(GF),np.arange(45))).astype(int),0,44); Ec=np.log(lev)
        for _ in range(12):
            r=y-Hc[hi]; w=np.zeros(45); s=np.zeros(45); np.add.at(w,gi,1); np.add.at(s,gi,r); pr=6; Ec2=(gaussian_filter1d(s,1)+pr*(np.log(lev)+np.median(r)-np.median(np.log(lev)[gi])))/(gaussian_filter1d(w,1)+pr); Ec=gaussian_filter1d(Ec2,.8)
            r=y-Ec[gi]; Hc=np.array([ (r[hi==k].sum())/((hi==k).sum()+25) for k in range(12)]); Hc-=Hc[1:6].mean()
        lev=np.exp(Ec-Ec.max()); hn=np.exp(np.clip(Hc,-3,2)); curve=lambda f:np.exp(np.interp(np.log(f),np.log(GF),np.log(lev)))
    return x,S,notes,act,th,lev,hn
def score(notes,act,th):     # note list (n, on, off) in seconds
    out=[]
    for i,n in enumerate(notes):
        on=False; a=act[i]; m=a.max()
        for t in range(len(a)):
            up=a[t]>th and (t<4 or not on)
            if up and not on: on=True;t0=t;pk=a[t]
            elif on:
                pk=max(pk,a[t]); 
                if a[t]>1.35*a[max(t0,t-10):t].min()+.12*act.max() and t-t0>12: out.append((int(n),t0*HOP/SR,t*HOP/SR,float(pk)));t0=t;pk=a[t]
                elif a[t]<.45*th or a[t]<.18*pk: on=False; out.append((int(n),t0*HOP/SR,t*HOP/SR,float(pk)))
        if on: out.append((int(n),t0*HOP/SR,len(a)*HOP/SR,float(pk)))
    return sorted([o for o in out if o[2]-o[1]>.09],key=lambda o:o[1])
if __name__=='__main__':
    res={}
    for p in sorted(glob.glob('/mnt/user-data/uploads/*.wav'),key=lambda p:int(re.search(r'-(\d+)\.wav',p).group(1))):
        k=int(re.search(r'-(\d+)\.wav',p).group(1)); x,S,notes,act,th,lev,hn=analyse(p); sc=score(notes,act,th)
        # waver of the pitch: phase-free peak track of the strongest steady partial (cents, its rate)
        best=None
        for n,a,b,q in sorted(sc,key=lambda o:o[1]-o[2])[:4]:
            i=np.arange(int(a*50)+6,int(b*50)-6); f0=440*2**((n-69)/12)
            for h in (2,3,4,5):
                f=f0*h; kk=int(round(f*N/SR)); 
                if kk<20 or len(i)<40: continue
                tr=[]
                for t in i: seg=S[kk-3:kk+4,min(t,S.shape[1]-1)]; m=int(np.argmax(seg)); m=min(max(m,1),5); l=np.log(seg[m-1:m+2]+1e-9); d=.5*(l[0]-l[2])/(l[0]-2*l[1]+l[2]-1e-9); tr.append((kk-3+m+np.clip(d,-1,1))*SR/N)
                c=1200*np.log2(np.array(tr)/np.median(tr)); c=gaussian_filter1d(c,2); s=np.percentile(abs(c),75); sp=abs(np.fft.rfft((c-c.mean())*np.hanning(len(c)),2048)); r=np.fft.rfftfreq(2048,1/50)[4:][np.argmax(sp[4:])]
                amp=np.array([S[kk-2:kk+3,min(t,S.shape[1]-1)].max() for t in i]); la=20*np.log10(gaussian_filter1d(amp,1)+1e-6); la-=gaussian_filter1d(la,25); 
                if best is None or len(i)>best[3]: best=(round(float(s),1),round(float(r),2),round(float(la.std()),1),len(i))
        db=20*np.log10(lev/lev.max()); res[k]=dict(score=sc,E=[round(float(v),1) for v in db],H=[round(float(20*np.log10(v)),1) for v in hn],wow=best)
        u=sorted(set(o[0] for o in sc)); print(k,'notes',len(sc),'range',u[0] if u else 0,u[-1] if u else 0,'| wow c/Hz/AMdB',best,'| H',res[k]['H'][:8]); print('   E@',' '.join(f"{int(g)}:{d:.0f}" for g,d in list(zip(GF,db))[::3]))
    json.dump(res,open('ref.json','w'))
