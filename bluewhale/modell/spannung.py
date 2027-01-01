#!/usr/bin/env python3
"""Schicht-Spannung aus dem G-Code (PETG, FlashForge AD5M).
Aufruf: spannung.py DATEI.gcode [--raum 25] [--bett 80] [--duese +5] [--luefter 30] [--zelle 6] [--json ziel.json]
1) G-Code lesen: Bahnen, Volumen, Tempo, Luefter, Duesentemperatur, Schichtzeit.
2) Waerme: 1D-Wandsaeule in Hoehenrichtung, neue Schicht heiss, Kuehlung durch Luefter und Raum
   -> Temperatur an der Naht und Verschmelzung (Heilungsintegral oberhalb 80 Grad).
3) Spannung: Voxel-FEM, Zellen mit Fuellgrad aus dem G-Code, schichtweise Aktivierung,
   jede neue Lage schrumpft von der Erstarrungs- auf die Umgebungstemperatur ihrer Hoehe.
4) Risiko = Zug senkrecht zur Schicht / Festigkeit der Naht.
Vergleichsmodell: absolute Werte sind unsicher, Orte und Vergleiche zwischen Varianten zaehlen."""
import re,sys,math,json,argparse
import numpy as np, scipy.sparse as sp, scipy.sparse.linalg as sl
A=math.pi*1.75**2/4
TG=80.; RHO=1270.; CP=1300.; K=0.2; ALPHA=6.5e-5; E0=1650.; NU=.38; ZMAX=31.3; EA=60e3; R=8.314
def lese(f):
    x=y=z=0.;F=1500.;fan=0.;T=240.;typ='';L=[];cur=None;seg=[]
    for l in open(f,errors='ignore'):
        if l[0]==';':
            if l.startswith(';TYPE:'): typ=l[6:].strip()
            elif l.startswith(';LAYER_CHANGE'):
                cur=dict(t=0.,fan=[],T=[],e=0.,wand=0.,z=0.); L.append(cur)
            elif l.startswith(';Z:') and cur is not None: cur['z']=float(l[3:])
            continue
        if l.startswith('M106') and 'P2' not in l:
            m=re.search(r'S([\d.]+)',l); fan=float(m[1])/255 if m else fan
        elif l.startswith(('M104','M109')):
            m=re.search(r'S([\d.]+)',l)
            if m and float(m[1])>150: T=float(m[1])
        elif l.startswith(('G1 ','G0 ','G2 ','G3 ')):
            a=dict((k,float(v)) for k,v in re.findall(r'([XYZEFIJ])(-?\d*\.?\d+)',l.split(';')[0]))
            F=a.get('F',F); nx,ny,nz=a.get('X',x),a.get('Y',y),a.get('Z',z); e=a.get('E',0.)
            pts=[(x,y),(nx,ny)]
            if l[1] in '23' and 'I' in a:
                cx,cy=x+a['I'],y+a.get('J',0.);r=math.hypot(x-cx,y-cy);a0=math.atan2(y-cy,x-cx);a1=math.atan2(ny-cy,nx-cx)
                d=a1-a0
                if l[1]=='3' and d<=0:d+=2*math.pi
                if l[1]=='2' and d>=0:d-=2*math.pi
                n=max(2,int(abs(d)*r/1.)+1);pts=[(cx+r*math.cos(a0+d*i/n),cy+r*math.sin(a0+d*i/n)) for i in range(n+1)]
            D=sum(math.dist(pts[i],pts[i+1]) for i in range(len(pts)-1)); d=D or abs(nz-z) or abs(e)
            if cur is not None:
                cur['t']+=d/(F/60)*1.08
                if e>0 and D>0 and typ not in('Custom','Brim','Skirt'):
                    cur['fan'].append((fan,D));cur['T'].append((T,D));cur['e']+=e*A
                    if 'wall' in typ: cur['wand']+=e*A
                    for i in range(len(pts)-1):
                        q=math.dist(pts[i],pts[i+1])
                        if q>0: seg.append((len(L)-1,*pts[i],*pts[i+1],e*A*q/D,'wall' in typ))
            x,y,z=nx,ny,nz
    L2=[]
    for c in L:
        w=lambda v:sum(a*b for a,b in v)/sum(b for a,b in v) if v else 0
        L2.append((c['z'],c['t'],w(c['fan']),w(c['T']),c['wand'],c['e']))
    return np.array(L2),seg
def umgebung(z,raum,bett): return raum+3+(bett-raum-3)*np.exp(-z/22.)
def hkoeff(fan): return 12+75*np.clip(fan,0,1)**.7
def waerme(L,raum,bett,dicke=.9e-3):
    """Saeule: letzte 60 Schichten; gibt Verschmelzung 0..1 und Nahttemperatur je Schicht."""
    dz=np.diff(np.r_[0,L[:,0]])*1e-3; n=len(L); T=np.zeros(n); heil=np.zeros(n); Ti=np.zeros(n)
    ref=math.exp(-EA/R/(235+273.15))*.35
    for i in range(n):
        T[i]=L[i,3]-8; tl=max(2.,L[i,1]); lo=max(0,i-60); h=hkoeff(L[i,2])
        zz=L[lo:i+1,0]; Ta=umgebung(zz,raum,bett); d=dz[lo:i+1]; U=T[lo:i+1].copy()
        Ti[i]=(U[-1]+(U[-2] if i else bett))/2
        dt=min(.08,.35*(d.min()**2)*RHO*CP/K); s=int(tl/dt)+1; dt=tl/s
        # Luefter trifft vor allem die obersten 5 mm
        hz=12+(h-12)*np.exp(-(zz[-1]-zz)/5.); km=2*hz/dicke/(RHO*CP)*dt; kc=K/(RHO*CP)*dt/(d*d)
        g=0.
        for j in range(s):
            q=np.zeros_like(U); f=U[1:]-U[:-1]; q[:-1]+=f*kc[:-1]; q[1:]-=f*kc[1:]
            if lo==0: q[0]+=(bett-U[0])*2*kc[0]
            top=hz[-1]/d[-1]/(RHO*CP)*dt*(U[-1]-Ta[-1])
            U+=q-km*(U-Ta); U[-1]-=top
            if len(U)>1:
                t=(U[-1]+U[-2])/2
                if t>TG: g+=math.exp(-EA/R/(t+273.15))*dt
                elif j*dt>3 : pass
        heil[i]=min(1.,(g/ref)**.25); T[lo:i+1]=U
    heil[0]=1; return heil,Ti,T
def hexK():
    g=1/math.sqrt(3);pts=[(a,b,c) for a in(-g,g) for b in(-g,g) for c in(-g,g)]
    s=np.array([(a,b,c) for c in(-1,1) for b in(-1,1) for a in(-1,1)],float)
    lam=NU/((1+NU)*(1-2*NU));mu=1/(2*(1+NU));D=np.zeros((6,6));D[:3,:3]=lam;D[range(3),range(3)]+=2*mu;D[range(3,6),range(3,6)]=mu
    def B(p):
        dN=np.array([[s[i,0]*(1+s[i,1]*p[1])*(1+s[i,2]*p[2]),s[i,1]*(1+s[i,0]*p[0])*(1+s[i,2]*p[2]),s[i,2]*(1+s[i,0]*p[0])*(1+s[i,1]*p[1])] for i in range(8)])/8*2
        b=np.zeros((6,24))
        for i,(a,c,d) in enumerate(dN):
            b[0,3*i]=a;b[1,3*i+1]=c;b[2,3*i+2]=d;b[3,3*i]=c;b[3,3*i+1]=a;b[4,3*i+1]=d;b[4,3*i+2]=c;b[5,3*i]=d;b[5,3*i+2]=a
        return b
    Ke=sum(B(p).T@D@B(p) for p in pts)/8; e0=np.array([1,1,1,0,0,0.]); fe=sum(B(p).T@D@e0 for p in pts)/8
    return Ke,fe,D@B((0,0,0)),D@e0
def fem(L,seg,h,raum,bett):
    S=np.array([s[:6] for s in seg]);ln=np.hypot(S[:,3]-S[:,1],S[:,4]-S[:,2]);k=np.maximum(1,np.ceil(ln/(h/3)).astype(int))
    idx=np.repeat(np.arange(len(S)),k);off=np.concatenate([np.arange(n)+.5 for n in k])/np.repeat(k,k)
    X=S[idx,1]+(S[idx,3]-S[idx,1])*off;Y=S[idx,2]+(S[idx,4]-S[idx,2])*off;V=(S[:,5]/k)[idx];Z=L[S[idx,0].astype(int),0]-.05
    x0,y0=X.min()-.5,Y.min()-.5; ix,iy,iz=((X-x0)/h).astype(int),((Y-y0)/h).astype(int),(Z/h).astype(int)
    sh=(ix.max()+1,iy.max()+1,iz.max()+1);rho=np.zeros(sh);np.add.at(rho,(ix,iy,iz),V);rho=np.minimum(1,rho/h**3)
    act=rho>.03; el=np.argwhere(act); r=rho[act]
    nid=-np.ones((sh[0]+1,sh[1]+1,sh[2]+1),int); c=np.array([(a,b,d) for d in(0,1) for b in(0,1) for a in(0,1)])
    nd=(el[:,None,:]+c[None]); u=np.unique(nd.reshape(-1,3),axis=0); u=u[np.lexsort((u[:,0],u[:,1],u[:,2]))]
    nid[u[:,0],u[:,1],u[:,2]]=np.arange(len(u)); en=nid[nd[...,0],nd[...,1],nd[...,2]]
    dof=(en[:,:,None]*3+np.arange(3)).reshape(len(el),24)
    Ke,fe,SB,Se=hexK(); nz=sh[2]; 
    sig=np.zeros((len(el),6)); smax=np.zeros(len(el)); zlay=el[:,2]
    Tz=umgebung((np.arange(nz)+.5)*h,raum,bett)
    for lay in range(nz):
        unten=max(0,lay-14); a=np.where((zlay<=lay)&(zlay>=unten))[0]; new=zlay[a]==lay; nn=u[:,2]<=lay+1
        used=np.zeros(len(u),bool);used[en[a].ravel()]=True; fr=np.repeat(used&nn&(u[:,2]>unten),3); m=-np.ones(len(fr),int);m[fr]=np.arange(fr.sum())
        # neue Lage schrumpft von TG auf ihre Umgebung; Relaxation: nur 45 % bleibt als elastische Dehnung
        # Lagen darunter kuehlen weiter mit, weil das Bett wegfaehrt: Umgebung nimmt je Lage leicht ab
        eps=np.where(new,ALPHA*(TG-Tz[lay])*.45,0.)
        I=np.repeat(dof[a],24,axis=1).ravel();J=np.tile(dof[a],(1,24)).ravel();W=(E0*r[a]*h)[:,None]*Ke.ravel()[None]
        I,J=m[I],m[J];ok=(I>=0)&(J>=0);Kk=sp.csc_matrix((W.ravel()[ok],(I[ok],J[ok])),(fr.sum(),)*2)
        f=np.zeros(len(fr));np.add.at(f,dof[a].ravel(),(-(E0*r[a]*h*h*eps)[:,None]*fe[None]).ravel())
        U=np.zeros(len(fr)); U[fr]=loese(Kk,f[fr])
        # B hat Einheit 1/h: Spannung = E*(SB u/h + eps*D e0)
        sig[a]+=E0*((U[dof[a]]@SB.T)/h+eps[:,None]*Se[None])
        smax[a]=np.maximum(smax[a],sig[a][:,2])
    return el,r,sig,smax,u,(x0,y0)
def loese(Kk,b):
    d=1/Kk.diagonal(); 
    if Kk.shape[0]<9000: return sl.spsolve(Kk,b)
    x,i=sl.cg(Kk,b,rtol=1e-3,maxiter=3000,M=sp.diags(d)); return x
def lauf(f,raum=25.,bett=80.,h=6.,duese=0.,luefter=None):
    L,seg=lese(f); L[1:,3]+=duese
    if luefter is not None: L[3:,2]=luefter/100
    heil,Ti,_=waerme(L,raum,bett); el,r,sig,smax,u,o=fem(L,seg,h,raum,bett)
    nz=el[:,2].max()+1; zb=[]
    for k in range(nz):
        a=(L[:,0]>k*h+1e-6)&(L[:,0]<=(k+1)*h+1e-6)&(L[:,0]>.3)
        q=float(np.median(heil[a])) if a.any() else 1.; fest=ZMAX*q; s=smax[el[:,2]==k]
        zug=float(np.percentile(s,98)); 
        zb.append(dict(z=(k+.5)*h,zug=zug,verschmelzung=q,festigkeit=fest,risiko=zug/fest,schichtzeit=float(np.median(L[a,1])) if a.any() else 0,luefter=float(np.median(L[a,2])) if a.any() else 0,naht=float(np.median(Ti[a])) if a.any() else 0))
    return L,zb,el,smax,sig,o
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('datei');p.add_argument('--raum',type=float,default=25);p.add_argument('--duese',type=float,default=0);p.add_argument('--luefter',type=float);p.add_argument('--bett',type=float,default=80);p.add_argument('--zelle',type=float,default=6);p.add_argument('--json');a=p.parse_args()
    L,zb,el,smax,sig,o=lauf(a.datei,a.raum,a.bett,a.zelle,a.duese,a.luefter)
    print('   z  Zug MPa  Verschm.  Fest.  Risiko  Schicht s  Luefter  Naht C')
    for b in zb: print(f"{b['z']:5.0f} {b['zug']:7.2f} {b['verschmelzung']:8.2f} {b['festigkeit']:7.1f} {b['risiko']:7.2f} {b['schichtzeit']:8.0f} {b['luefter']*100:8.0f} {b['naht']:8.0f}")
    if a.json: json.dump(zb,open(a.json,'w'))
