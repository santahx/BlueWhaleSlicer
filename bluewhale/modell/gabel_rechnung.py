"""Vergleichswerte der Spannungskalibrierung (Konstanten in StressCalibration.cpp) und wie sicher die Probe die Wirkung der
Formel zeigt. Gerechnet, nicht gemessen.
1) Eigenspannung je Lage aus stress_reference.py, solange die Leiste festgehalten ist.
2) Freie Biegung der Leiste samt Beinen und Eigengewicht, am Griff fest: ebenes FEM.
3) Zufallsversuche mit Ablesefehlern auf der Treppe."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, scipy.sparse as sp, scipy.sparse.linalg as sl
import gabel as G
import stress_reference as S
from stress_reference import spannung as sigma
E,nu=1650.,.38;h=.5
def netz(deck,bein):
    L=G.BEINE*G.TEILUNG+G.LAENGE/2;nx=int(round(L/h));nzb=int(round(bein/h));nzd=int(round(deck/h));hz=(bein/nzb,deck/nzd)
    el=[]
    for i in range(nx):
        x=(i+.5)*h
        for j in range(nzb+nzd):
            if j>=nzb: el.append((i,j,1));continue
            z=(j+.5)*hz[0];d=min(abs(x-k*G.TEILUNG) for k in range(1,G.BEINE+1))
            if d<G.LAENGE/2+max(0,z-(bein-G.SCHRAEG)): el.append((i,j,0))
    return np.array(el),nx,nzb,nzd,hz
def ke(a,b):
    D=E/(1-nu**2)*np.array([[1,nu,0],[nu,1,0],[0,0,(1-nu)/2]]);K=np.zeros((8,8));Bm=0
    for p in(-3**-.5,3**-.5):
        for q in(-3**-.5,3**-.5):
            s=[(-1,-1),(1,-1),(1,1),(-1,1)];B=np.zeros((3,8))
            for i,(u,v) in enumerate(s):
                dx=u*(1+v*q)/4*2/a;dz=v*(1+u*p)/4*2/b;B[0,2*i]=dx;B[1,2*i+1]=dz;B[2,2*i]=dz;B[2,2*i+1]=dx
            # Biegekorrektur: Schub nur in der Mitte (gegen Shear-Locking)
            B2=B.copy()
            for i,(u,v) in enumerate(s): B2[2,2*i]=v/4*2/b;B2[2,2*i+1]=u/4*2/a
            K+=B2.T@D@B2*a*b/4*G.DICK;Bm=Bm+B*a*b/4*G.DICK
    return K,Bm
def bau(deck,bein):
    el,nx,nb,nd,hz=netz(deck,bein);nid=lambda i,j:i*(nb+nd+1)+j
    en=np.array([(nid(i,j),nid(i+1,j),nid(i+1,j+1),nid(i,j+1)) for i,j,_ in el]);dof=np.stack([2*en,2*en+1],2).reshape(len(el),8)
    Ks=[ke(h,hz[0]),ke(h,hz[1])];nn=(nx+1)*(nb+nd+1)*2
    V=np.array([Ks[t][0].ravel() for t in el[:,2]]);I=np.repeat(dof,8,1).ravel();J=np.tile(dof,(1,8)).ravel()
    K=sp.csc_matrix((V.ravel(),(I,J)),(nn,nn));used=np.zeros(nn,bool);used[dof]=True;fix=np.zeros(nn,bool)
    for j in range(nb+nd+1): fix[2*nid(0,j)]=fix[2*nid(0,j)+1]=True
    fr=used&~fix;lu=sl.splu(K[fr][:,fr].tocsc());fuss=2*nid(int(round(G.BEINE*G.TEILUNG/h)),0)+1
    def lift(sig,beine=0.,g=1.):
        f=np.zeros(nn);z=(np.arange(nd)+.5)*hz[1];s=np.interp(z,(np.arange(len(sig))+.5)*.2,sig)/1e6
        for (i,j,t),d in zip(el,dof):
            f[d]-=Ks[t][1][0]*(s[j-nb] if t else beine*s[0]);f[d[1::2]]-=g*1.27e-6*9.81*h*hz[t]*G.DICK/4
        u=np.zeros(nn);u[fr]=lu.solve(f[fr]);return u[fuss]
    return lift
TL,AUS=13.,2.5   # s je Lage am Streifen und daneben (Griff, Wege); zusammen die 15,5 s je Lage aus dem G-Code
DUESE,BETT=8.,5.   # Grad mehr bei voller Formel, wie STRESS_NOZZLE_LAST und STRESS_BED_LAST
FORMEL=((1.,0.),(.5,.5),(0.,1.))   # Luefter und Anteil von DUESE und BETT: ohne, halb, voll
if __name__=='__main__':
    l=bau(4.,7.12); rs={}
    def hoch(f,bein=.5,**k):
        luefter,anteil=f if isinstance(f,tuple) else (f,0.); S.BETT=80.+BETT*anteil
        return l(sigma(luefter,**{**dict(H=4.,tl=TL,aus=AUS,z0=7.12,dick=G.DICK*1e-3,Td=235.+DUESE*anteil),**k}),bein)
    F=FORMEL; stufe=G.stufe
    print('Anheben am letzten Fuss in mm: ohne / halbe / volle Formel, dann Unterschied ohne-volle')
    def zeig(n,v): v=np.array(v);rs[n]=v;print(f'  {n:42s}',np.round(v,2),' %.2f mm = %.1f Stufen'%(v[0]-v[2],(v[0]-v[2])/G.STUFE))
    zeig('Normalfall',[hoch(f) for f in F])
    zeig('Beine ohne eigene Spannung',[hoch(f,0.) for f in F]); zeig('Beine mit voller Spannung',[hoch(f,1.) for f in F])
    for r in(18,30): zeig(f'Raum {r} Grad',[hoch(f,raum=float(r)) for f in F])
    for k in(40,120): zeig(f'Luefterwirkung {k} statt 75',[hoch(f,kf=float(k)) for f in F])
    zeig('Luefter folgt erst nach 1 s (im Mittel 90/40/10 %)',[hoch((f,a)) for f,a in((.9,0.),(.4,.5),(.1,1.))])
    n=rs['Normalfall'];print('  nur Eigengewicht',round(l(np.zeros(20)),2),'mm, steckt in allen drei Werten')
    zeig('nur der Luefter, Duese und Bett gleich',[hoch(f) for f in(1.,.5,0.)])
    rng=np.random.default_rng(1);N=200000
    def versuch(v,eff=1.):
        """v: gerechnete Hoehen. eff: wie stark die Formel wirklich wirkt (0 = gar nicht, alle wie ohne Formel)"""
        w=v[0]+eff*(v-v[0]);h=w+rng.normal(0,.45,(N,1))+rng.normal(0,.15,(N,3))     # Griff kippelt (gemeinsam), jede Leiste streut
        m=stufe(np.maximum(h,0))+rng.choice([-1,0,1],(N,3),p=[.1,.8,.1]);return np.clip(m,0,G.STUFEN)   # jeder fuenfte Wert um eine Stufe verlesen
    print('Zufallsversuche: gemeinsamer Fehler 0,45 mm, je Leiste 0,15 mm, jeder fuenfte Wert um eine Stufe verlesen')
    for name,v in(('Normalfall',n),('schwacher Luefter',rs['Luefterwirkung 40 statt 75']),('traeger Luefter',rs['Luefter folgt erst nach 1 s (im Mittel 90/40/10 %)'])):
        for e in(0.,.5,1.):
            m=versuch(v,e);k=np.where(m<G.STUFEN,(np.where(m>0,G.hoehe(m),0)+G.hoehe(m+1))/2,G.hoehe(m));d=(k[:,0]-k[:,2])/G.STUFE;g=d*G.STUFE/(n[0]-n[2])
            print(f'  {name:18s} Formel wirkt {e*100:3.0f} %: Unterschied {d.mean():4.1f} +- {d.std():.1f} Stufen | >=3: {100*(d>=3).mean():5.1f} %  <=1: {100*(d<=1).mean():5.1f} % | gemessene Wirkung {100*g.mean():4.0f} +- {100*g.std():.0f} %')
