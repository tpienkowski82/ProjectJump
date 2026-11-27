# Procedurally generated sound effects for Project Jump (original work, released CC0 / public domain).
import numpy as np, wave, os
from scipy import signal
SR=44100
rng=np.random.default_rng(7)
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'out')
def t(d): return np.arange(int(SR*d))/SR
def env(n,a=0.005,d=0.1,s=0.0,r=0.1,total=None):
    e=np.ones(n); na=max(1,int(a*SR)); e[:na]=np.linspace(0,1,na)
    # exponential decay
    x=np.arange(n)/SR; e=e*np.exp(-x/max(d,1e-3)); e[:na]*=np.linspace(0,1,na)/np.maximum(e[:na],1e-9)*e[:na] if False else 1
    nr=max(1,int(r*SR)); e[-nr:]*=np.linspace(1,0,nr)
    return e
def noise(n): return rng.standard_normal(n)
def bp(x,lo,hi,order=2):
    return signal.sosfilt(signal.butter(order,[lo,hi],btype='band',fs=SR,output='sos'),x)
def lp(x,f,order=2): return signal.sosfilt(signal.butter(order,f,btype='low',fs=SR,output='sos'),x)
def hp(x,f,order=2): return signal.sosfilt(signal.butter(order,f,btype='high',fs=SR,output='sos'),x)
def sine(f,d,ph=0): 
    tt=t(d); return np.sin(2*np.pi*f*tt+ph)
def sweep(f0,f1,d,exp=True):
    tt=t(d)
    if exp: f=f0*(f1/f0)**(tt/d)
    else: f=f0+(f1-f0)*tt/d
    return np.sin(2*np.pi*np.cumsum(f)/SR)
def tone(f,d,harm=(1,0.5,0.25),decay=0.3):
    tt=t(d); x=sum(a*np.sin(2*np.pi*f*(i+1)*tt) for i,a in enumerate(harm))
    return x*env(len(tt),0.005,decay,r=0.05)
def norm(x,peak=0.8):
    m=np.max(np.abs(x))+1e-9; return x/m*peak
def fade(x,a=0.004,r=0.02):
    x=x.copy(); na=int(a*SR); nr=int(r*SR); x[:na]*=np.linspace(0,1,na); x[-nr:]*=np.linspace(1,0,nr); return x
def save(name,x,peak=0.8):
    x=norm(x,peak); x=np.clip(x,-1,1)
    with wave.open(os.path.join(OUT,name+'.wav'),'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x*32767).astype('<i2').tobytes())
def mix(*parts,length=None):
    n=length or max(len(p[1])+int(p[0]*SR) for p in parts); y=np.zeros(n)
    for off,x in parts:
        o=int(off*SR); y[o:o+len(x)]+=x[:max(0,n-o)]
    return y
def decay_env(n,tau,a=0.003):
    x=np.arange(n)/SR; e=np.exp(-x/tau); na=max(1,int(a*SR)); e[:na]*=np.linspace(0,1,na); return e

# --- player
d=0.22; save('jump', mix((0,sweep(220,520,d)*decay_env(int(d*SR),0.09)*0.7),(0,bp(noise(int(d*SR)),600,3000)*decay_env(int(d*SR),0.05)*0.25)),0.7)
d=0.25; save('land', mix((0,sweep(110,45,d)*decay_env(int(d*SR),0.07)),(0,lp(noise(int(d*SR)),700)*decay_env(int(d*SR),0.05)*0.8)),0.8)
d=0.12; save('step', lp(noise(int(d*SR)),1800)*decay_env(int(d*SR),0.025)+hp(noise(int(d*SR)),3000)*decay_env(int(d*SR),0.012)*0.25,0.5)
d=0.45; n=int(d*SR); x=bp(noise(n),300,4000)*np.sin(np.pi*np.arange(n)/n)**1.5; save('sprint',x,0.45)
d=0.5; n=int(d*SR); x=lp(noise(n),1200)*decay_env(n,0.12)+sweep(300,60,d)*decay_env(n,0.12); save('hit', mix((0,sweep(180,70,0.3)*decay_env(int(0.3*SR),0.1)),(0,bp(noise(int(0.3*SR)),500,5000)*decay_env(int(0.3*SR),0.04)*0.9)),0.9)
# death: descending tones
save('death', mix((0,tone(330,0.35,(1,0.4),0.2)),(0.18,tone(247,0.35,(1,0.4),0.2)),(0.36,tone(165,0.7,(1,0.5,0.2),0.5)),(0,lp(noise(int(0.9*SR)),500)*decay_env(int(0.9*SR),0.2)*0.4)),0.75)
save('respawn', mix((0,sweep(200,900,0.4)*decay_env(int(0.4*SR),0.15)*0.6),(0.05,bp(noise(int(0.4*SR)),800,6000)*np.sin(np.pi*np.arange(int(0.4*SR))/int(0.4*SR))*0.3)),0.6)
save('splash', mix((0,lp(noise(int(0.7*SR)),2500)*decay_env(int(0.7*SR),0.18)),(0,sweep(300,80,0.25)*decay_env(int(0.25*SR),0.08)*0.5)),0.8)
# --- pickups / checkpoint / finish
def arp(freqs,gap,dur,harm=(1,0.35,0.15),decay=0.25):
    parts=[(i*gap,tone(f,dur,harm,decay)) for i,f in enumerate(freqs)]; return mix(*parts)
save('pickup_speed', arp([523,659,784,1047],0.06,0.35,(1,0.3,0.1),0.18),0.7)
save('pickup_jump', mix((0,sweep(300,1200,0.3)*decay_env(int(0.3*SR),0.2)),(0.15,arp([784,988,1319],0.07,0.35,(1,0.5,0.2),0.2))),0.7)
save('pickup_health', mix((0,tone(440,0.6,(1,0.3),0.4)),(0.12,tone(554,0.6,(1,0.3),0.4)),(0.24,tone(659,0.9,(1,0.3,0.1),0.6)),(0.24,tone(880,0.9,(0.5,),0.6)*0.5)),0.7)
save('checkpoint', mix((0,tone(659,1.0,(1,0.4,0.2,0.1),0.5)),(0.14,tone(880,1.2,(1,0.4,0.2,0.1),0.7)),(0.28,tone(1319,1.6,(1,0.3,0.1),0.9)*0.7)),0.7)
save('finish', mix((0,arp([392,494,587,784],0.13,0.8,(1,0.5,0.3,0.15),0.4)),(0.55,tone(523,2.2,(1,0.5,0.3,0.2),1.2)*0.8),(0.55,tone(659,2.2,(1,0.5,0.3,0.2),1.2)*0.7),(0.55,tone(784,2.2,(1,0.5,0.3,0.2),1.2)*0.7),(0.55,tone(1047,2.2,(1,0.4,0.2),1.2)*0.6)),0.8)
# --- enemies / traps
d=0.55; n=int(d*SR); save('turret_charge', sweep(300,1400,d,True)*np.linspace(0.2,1,n)*(0.6+0.4*np.sin(2*np.pi*14*t(d))),0.45)
d=0.4; n=int(d*SR); save('turret_fire', mix((0,sweep(1400,140,d)*decay_env(n,0.1)),(0,bp(noise(n),1000,6000)*decay_env(n,0.03)*0.6)),0.75)
d=0.45; n=int(d*SR); save('proj_impact', mix((0,sweep(500,90,d)*decay_env(n,0.12)),(0,bp(noise(n),400,7000)*decay_env(n,0.06)*0.8)),0.8)
d=0.9; n=int(d*SR); crack=np.zeros(n)
for k in range(9):
    o=int(rng.uniform(0,0.5)*SR); L=int(0.08*SR); crack[o:o+L]+=bp(noise(L),200,3000)*decay_env(L,0.02)*rng.uniform(0.4,1)
save('crumble', crack+lp(noise(n),400)*decay_env(n,0.3)*0.7,0.8)
d=0.35; n=int(d*SR); save('disappear', mix((0,sweep(900,250,d)*decay_env(n,0.12)*0.7),(0,bp(noise(n),2000,8000)*decay_env(n,0.1)*0.3)),0.5)
d=0.35; n=int(d*SR); save('appear', mix((0,sweep(250,900,d)*decay_env(n,0.2)*0.7),(0,bp(noise(n),2000,8000)*decay_env(n,0.1)*0.25)),0.5)
d=0.3; n=int(d*SR); save('spike', mix((0,bp(noise(n),1500,9000)*decay_env(n,0.04)),(0,sweep(900,300,0.15)*decay_env(int(0.15*SR),0.04)*0.5)),0.7)
d=1.4; n=int(d*SR); fl=lp(noise(n),2500)*(np.sin(np.pi*np.arange(n)/n)**0.7)*(0.75+0.25*lp(noise(n),30)/ (np.max(np.abs(lp(noise(n),30)))+1e-9)); save('flame', fl+lp(noise(n),180)*np.sin(np.pi*np.arange(n)/n)*0.8,0.7)
d=0.9; n=int(d*SR); save('pendulum', bp(noise(n),150,1400)*(np.sin(np.pi*np.arange(n)/n)**2),0.5)
d=0.6; n=int(d*SR); save('lift', lp(noise(n),300)*0.4+sine(70,d)*0.3,0.3)
# --- ambient loops (seamless: crossfade tail into head)
def make_loop(x,xf=1.0):
    n=int(xf*SR); body=x[:-n].copy(); tail=x[-n:]; head=x[:n]
    w=np.linspace(0,1,n); body[:n]=head*w+tail*(1-w); return body
d=14.0; n=int(d*SR); w=noise(n); wf=bp(w,300,3500)*0.6+lp(w,250)*1.2+hp(w,3500)*0.12
mod=1+0.12*lp(noise(n),2,2)/ (np.std(lp(noise(n),2,2))+1e-9)*0.5; save('amb_waterfall', make_loop(wf*np.clip(mod,0.7,1.3)),0.6)
d=16.0; n=int(d*SR); w=noise(n); g=lp(w,5000)
lfo=lp(noise(n),0.4,2); lfo=lfo/np.max(np.abs(lfo)); wind=bp(w,150,900,2)*(0.45+0.55*(0.5+0.5*lfo)); save('amb_wind', make_loop(wind),0.45)
d=24.0; n=int(d*SR); birds=np.zeros(n)
def chirp(f0,f1,dur,vib=0):
    tt=t(dur); f=f0+(f1-f0)*tt/dur+vib*np.sin(2*np.pi*30*tt); return np.sin(2*np.pi*np.cumsum(f)/SR)*np.sin(np.pi*tt/dur)**1.5
for k in range(14):
    o=rng.uniform(0.5,d-3.5); base=rng.uniform(2200,4200); kind=rng.integers(0,3); parts=[]
    cnt=rng.integers(2,6)
    for j in range(cnt):
        if kind==0: c=chirp(base,base*rng.uniform(1.2,1.6),0.09)
        elif kind==1: c=chirp(base*1.3,base*0.8,0.12,vib=250)
        else: c=chirp(base,base*1.1,0.05)+0.5*chirp(base*1.5,base*1.7,0.05)
        s=int((o+j*0.14)*SR); birds[s:s+len(c)]+=c*rng.uniform(0.3,0.7)
save('amb_birds', make_loop(birds),0.35)
print('done', os.listdir(OUT))
