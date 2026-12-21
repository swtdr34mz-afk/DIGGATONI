import numpy as np, wave, sys, glob, os
def load(f):
    w=wave.open(f); n=w.getnframes(); ch=w.getnchannels(); sw=w.getsampwidth(); sr=w.getframerate(); raw=w.readframes(n)
    b=np.frombuffer(raw,np.uint8).reshape(-1,3); x=(b[:,0].astype(np.int32)|(b[:,1].astype(np.int32)<<8)|(b[:,2].astype(np.int32)<<16)); x=np.where(x>=1<<23,x-(1<<24),x)/2**23
    return x.reshape(-1,ch).mean(1), sr
def peaks(f, f0, t0=0.25, t1=0.9, k=6):
    x,sr=load(f); seg=x[int(t0*sr):int(t1*sr)]
    sp=np.abs(np.fft.rfft(seg*np.hanning(len(seg)))); fr=np.fft.rfftfreq(len(seg),1/sr)
    out=[]; spc=sp.copy()
    for _ in range(k):
        i=np.argmax(spc); out.append((round(fr[i]/f0,3), round(20*np.log10(spc[i]/sp.max()),1))); spc[max(0,i-8):i+9]=0
    return out
if __name__=="__main__":
    D="/mnt/user-data/uploads/MY ELEKTRON DIGITONE II 2026-12-21 08-45/wav/"
    f0=130.81
    for f in sorted(glob.glob(D+"0[1-4]*.wav")):
        print(os.path.basename(f)[:40].ljust(40), peaks(f,f0))
