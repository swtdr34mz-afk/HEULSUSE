# fits body curves (dsp/Curves.inc) to reference recordings; those are not in the repo, adapt the paths
import json,os,subprocess,sys,numpy as np; sys.path.insert(0,'/home/claude/ana2')
from meas import *; from scipy.signal import resample_poly
ids=[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,18,19,20]; ref=json.load(open('/home/claude/ana2/ref.json')); D='/home/claude/heulsuse/'; T='/home/claude/ana2/'
E3=np.geomspace(50*2**(-1/6),8000*2**(1/6),46)
def bands(x):
    P=(stft(x)**2).sum(1); P[F<58]=0; b=np.array([P[(F>=a*.97)&(F<c*1.03)].sum() for a,c in zip(E3[:-1],E3[1:])]); return 10*np.log10(b/b.sum()+1e-11)
R={}
for i,k in enumerate(ids):
    x,S,*_=None,None; p=glob.glob(f'/mnt/user-data/uploads/*-{k}.wav')[0]; sr,x=load(p); x=resample_poly(x,1,2); R[i]=(x,bands(x))
TO={0:0,1:1,2:2,18:4,6:5,15:6,7:8,12:9,13:10,17:11}   # recording -> preset
def start():
    return np.array([[float(v.replace('f','')) for v in l.strip(' {},\n').split(',')] for l in open(D+'dsp/Curves.inc') if '{' in l])
if __name__=='__main__':
    C=start()
    with open(T+'scores.txt','w') as f:
        for i,k in enumerate(ids):
            if i not in TO: continue
            s=ref[str(k)]['score']; m=max(o[3] for o in s); s=[o for o in s if o[3]>.28*m]; f.write(f"{TO[i]} {len(s)} {len(R[i][0])/SR:.3f}\n"+''.join(f"{o[0]} {o[1]:.3f} {o[2]:.3f}\n" for o in s))
    subprocess.check_call(f'g++ -O2 -std=c++17 -pthread {D}tools/fit/play.cpp -o {T}play',shell=True); os.makedirs(T+'o',exist_ok=True)
    for it in range(5):
        np.savetxt(T+'curves.txt',C,fmt='%.2f'); subprocess.check_call([T+'play',T+'curves.txt',T+'scores.txt',T+'o']); err=[]
        for i,q in TO.items():
            y=np.fromfile(T+f'o/{q}.f32',np.float32).reshape(-1,2).mean(1); b=bands(resample_poly(y,1,2)); r=R[i][1]; d=gaussian_filter1d(r-b,.8); ok=r>-62; err.append(np.sqrt((((r-b)[ok])**2).mean()))
            C[q]+=np.clip(.4*d,-9,9)*np.where(ok,1,.4); C[q]=np.maximum(C[q]-C[q].max(),-70)
        print(it,' '.join(f"{e:.1f}" for e in err),'mean %.2f'%np.mean(err),flush=True)
    C=np.array([gaussian_filter1d(c,1.3) for c in C]); C-=C.max(1,keepdims=True); np.savetxt(T+'curves.txt',C,fmt='%.2f'); subprocess.check_call([T+'play',T+'curves.txt',T+'scores.txt',T+'o'])
    open(D+'dsp/Curves.inc','w').write(''.join('    { '+', '.join(f"{v:.1f}f" for v in c)+' },\n' for c in C))
