"""Berechnet die Vergleichswerte der Spannungskalibrierung (Konstanten in StressCalibration.cpp).
1) Leisten: Waerme als Saeule in Hoehenrichtung, Spannung als Federn mit Daempfern in Reihe (Maxwell), Leiste als Balken. Die
   Beine halten sie beim Drucken gerade, nach dem Abloesen biegt sie sich frei.
2) Spaltpaare: Verschmelzung der Naht am Fuss der Zungen aus spannung.py, Zunge als einseitig eingespannter Balken.
Gerechnet, nicht gemessen; die Verhaeltnisse zwischen den Luefterwerten sind sicherer als die Millimeter."""
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import spannung as S
E0=1650e6;AL=6.5e-5;RHO,CP,K=1270.,1300.,.2
MOD=10**np.linspace(-3.,1.,9);MW=np.full(9,1/9)   # Abbauzeiten ueber 4 Zehnerpotenzen, angenommen
def tau(T):
    d=T-80.;a=np.where(d>=0,-17.44*d/(51.6+np.maximum(d,0)),400e3/(2.303*8.314)*(1/(T+273.15)-1/353.15));return 100*10**np.clip(a,-9,14)
def bow(fan,H=6.,lay=.2,tl=12.,dick=6e-3,z0=15.,raum=24.,Td=235.,kf=75.,hb=12.,free=False,aus=0.):
    """H Deckhoehe, dick Breite (Kuehlung beider Seiten 2h/dick). kf: Luefterwirkung W/m2K bei 100 %"""
    n=int(round(H/lay));d=lay*1e-3;Ta=raum+3+(80-raum-3)*np.exp(-(z0+np.arange(n)*lay)/22.)
    T=np.zeros(n);s=np.zeros((n,9));zz=(np.arange(n)+.5)*lay*1e-3
    dt=min(.05,.35*d*d*RHO*CP/K);st=int(tl/dt)+1;dt=tl/st;eps=kap=0.;km=K/(RHO*CP*d*d)*dt
    h=hb+kf*fan**.7
    def spann(m,To,Tn,DT,frei):
        nonlocal eps,kap
        x=DT/(tau((To+Tn)/2)[:,None]*MOD);g=np.exp(-np.minimum(x,700));ph=np.where(x>1e-9,-np.expm1(-np.minimum(x,700))/np.maximum(x,1e-12),1.)*MW
        C=E0*ph.sum(1);S0=(s[:m]*g).sum(1)-C*AL*(Tn-To);z=zz[:m]
        if frei and m>2:
            A=np.array([[C.sum(),(C*z).sum()],[(C*z).sum(),(C*z*z).sum()]]);de,dk=np.linalg.solve(A+np.eye(2)*1e-30,-np.array([S0.sum(),(S0*z).sum()]))
        else: de,dk=-S0.sum()/C.sum(),0.
        eps+=de;kap+=dk
        s[:m]=s[:m]*g+E0*ph*((de+dk*z)-AL*(Tn-To))[:,None]
    def lauf(m,secs,frei,fanon):
        N=int(secs/dt);every=max(1,N//25);to=0;To=T[:m].copy();U=T[:m]
        hz=hb+(h-hb)*np.exp(-(zz[m-1]-zz[:m])*1e3/5.)*fanon if fanon else hb+0*zz[:m]
        for j in range(1,N+1):
            q=np.zeros(m);f=U[1:]-U[:-1];q[:-1]+=f;q[1:]-=f;U+=km*q-2*hz/dick/(RHO*CP)*dt*(U-Ta[:m]);U[-1]-=hz[-1]/d/(RHO*CP)*dt*(U[-1]-Ta[m-1]);U[0]-=hb/d/(RHO*CP)*dt*(U[0]-Ta[0])
            if j%every==0 or j==N or j in(1,2,4,8,16): spann(m,To,U.copy(),(j-to)*dt,frei);To=U.copy();to=j
    for m in range(1,n+1):
        T[m-1]=Td-8;s[m-1]=0;lauf(m,tl,free,1.);lauf(m,aus,free,0)
    # Abkuehlen auf Raum, dann abtrennen
    for k in range(40): To=T.copy();T[:]=raum+(T-raum)*.8;spann(n,To,T.copy(),40.,free)
    spann(n,T.copy(),T.copy(),1.,True)
    return -kap   # Kruemmung 1/m

def leiste(fan,raum=24.,kf=75.,zeit=5.5,bein=7.12,deck=4.,td=235.):
    """Hoehe in mm, um die sich das freie Ende hebt, wenn die beiden ersten Beine auf dem Tisch stehen (28,5 und 114 mm)"""
    return bow(fan,H=deck,tl=zeit,aus=2*zeit+4,kf=kf,z0=bein,raum=raum,dick=.9e-3,Td=td)*.114*.0855/2*1e3
def spalt(fan,duese=235.,schicht=18.,h=6.):
    """Keildicke in mm beim Reissen: Spalt 1,2 mm und zwei Zungen von 0,9 mm, am Keil um h ueber dem Fuss gebogen"""
    z=np.r_[.2,.4,.4+.28*np.arange(1,25)];n=len(z);L=np.zeros((n,6));L[:,0]=z;L[:,1]=schicht;L[:,2]=np.where(z>.5,fan,0);L[:,3]=duese
    q=S.waerme(L,24,80,.9e-3)[0][(z>1.6)&(z<2.3)].mean()
    return 1.2+2*2*h*h*S.ZMAX*q/(3*E0/1e6*.9)
if __name__=='__main__':
    print('Leisten, Luefter 0 bis 100 % in Zehnteln:',np.round([leiste(.1*i) for i in range(11)],2))
    F=(0,.5,1.);x=np.array(F)**.7-.3**.7
    for raum,kf in((24,75),(18,75),(30,75),(24,40),(24,120)):
        b=[leiste(f,raum,kf) for f in F];p=np.polyfit(x,b,1)
        print('Leisten: Raum',raum,'Luefterwirkung',kf,'mm',np.round(b,2),'bei 30 %%: %.2f, Steigung dazu: %.2f'%(p[1],p[0]/p[1]))
    for z in(4.5,7.): print('Leisten: Zeit',z,'s je Lage',np.round([leiste(f,zeit=z) for f in F],2))
    for d in(225,235,245):
        b=[spalt(f,d) for f in F];p=np.polyfit(x,np.log(np.array(b)-1.2),1)
        print('Spaltpaare: Duese',d,'mm',np.round(b,2),'Aufweitung bei 30 %%: %.2f, ln je Luefterglied: %.2f'%(np.exp(p[1]),p[0]))
