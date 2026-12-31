"""The plugin's sound against the engine alone, and every preset against test/reference.txt. python test/check.py [new]      new: writes the reference again, after a change that is meant"""
import sys,re,os,glob,numpy as np
H=os.path.dirname(os.path.abspath(__file__))+'/'; B=H+'../build/'; X=np.fromfile(B+'r.f32','<f4').reshape(-1,44100); names=[f'{t}/{n}'.replace(' ','_') for t,n in re.findall(r'\{(\d+),"([^"]+)",\{',open(H+'../src/presets.h').read())]
def mark(x):      # loudness in 8 bands, in the first and the second half, in dB
    out=[]
    for h in (x[:22050],x[22050:]): p=np.abs(np.fft.rfft(h))**2; out+=[10*np.log10(p[a:b].sum()+1e-6) for a,b in zip((20,60,120,250,500,1000,2500,5000),(60,120,250,500,1000,2500,5000,11025))]
    return np.array(out)
M=[mark(x) for x in X]
if 'new' in sys.argv: open(H+'reference.txt','w',newline='\n').write(''.join(f'{n} '+' '.join(f'{v:.1f}' for v in m)+'\n' for n,m in zip(names,M))); print('reference written')
R={l.split()[0]:np.array(l.split()[1:],float) for l in open(H+'reference.txt')}; bad=[n for n,m in zip(names,M) if n not in R or np.abs(np.maximum(m,-20)-np.maximum(R[n],-20)).max()>1.5]
print(len(names),'presets,',len(bad),'sound different from the reference',bad or '')
if os.path.exists(B+'host.f32'): y=np.fromfile(B+'host.f32','<f4').reshape(-1,44100); print('largest difference between plugin and engine:',float(np.abs(X-y).max()) if X.shape==y.shape else 'BAD, not the same length')
f=sorted(glob.glob(B+'shots/shot*.raw'))
if f:
    from PIL import Image
    for i,p in enumerate(f): Image.frombuffer('RGBA',(960,540),open(p,'rb').read(),'raw','BGRA',0,1).convert('RGB').save(B+f'shots/{i:02d}.png')
    print(len(f),'pictures in build/shots')
