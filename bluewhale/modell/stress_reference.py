"""Berechnet die Vergleichswerte der Spannungskalibrierung (Konstanten in StressCalibration.cpp).
1) Spannungsstreifen: Waerme als Saeule in Hoehenrichtung, Spannung als Federn mit Daempfern in Reihe (Maxwell), Streifen als
   Balken. Die Beine halten ihn beim Drucken gerade, nach dem Abloesen biegt er sich frei.
2) Bruchprobe: Verschmelzung der Naht an den Kerben aus spannung.py.
Gerechnet, nicht gemessen; es zaehlen die Verhaeltnisse zwischen den Luefterwerten, nicht die Millimeter."""
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import spannung as S
E0=1650e6;AL=6.5e-5;RHO,CP,K=1270.,1300.,.2
MOD=10**np.linspace(-3.,1.,9);MW=np.full(9,1/9)   # Abbauzeiten ueber 4 Zehnerpotenzen, angenommen
def tau(T):
    d=T-80.;a=np.where(d>=0,-17.44*d/(51.6+np.maximum(d,0)),400e3/(2.303*8.314)*(1/(T+273.15)-1/353.15));return 100*10**np.clip(a,-9,14)
def bow(fan,H=6.,lay=.2,tl=12.,dick=6e-3,z0=15.,raum=24.,Td=235.,L=100.,kf=75.,hb=12.,free=False,aus=0.,quer=0.):
    """H Deckhoehe, dick Breite (Kuehlung beider Seiten 2h/dick). kf: Luefterwirkung W/m2K bei 100 %"""
    n=int(round(H/lay));d=lay*1e-3;Ta=raum+3+(80-raum-3)*np.exp(-(z0+np.arange(n)*lay)/22.)
    T=np.zeros(n);s=np.zeros((n,9));zz=(np.arange(n)+.5)*lay*1e-3
    dt=min(.05,.35*d*d*RHO*CP/K);st=int(tl/dt)+1;dt=tl/st;eps=kap=0.;km=K/(RHO*CP*d*d)*dt
    h=hb+kf*fan**.7;hq=hb+kf*quer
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
        T[m-1]=Td-8;s[m-1]=0;lauf(m,tl,free,1.);aus>0 and lauf(m,aus,free,0)
    Tend=T.copy()
    # Abkuehlen auf Raum, dann abtrennen
    for k in range(40): To=T.copy();T[:]=raum+(T-raum)*.8;spann(n,To,T.copy(),40.,free)
    k0=kap;s0=kap
    spann(n,T.copy(),T.copy(),1.,True)
    return kap*(L*1e-3)**2/8*1e3,Tend.mean()   # mm Durchbiegung bei Laenge L

def streifen(fan,raum=24.,kf=75.,zeit=17.):
    """17 s je Streifen und Lage bei 100 mm/s, danach drucken die vier anderen ohne Luefter an diesem"""
    return -bow(fan,H=4.,tl=zeit,aus=4*zeit,kf=kf,z0=12.,L=140.,dick=5e-3,raum=raum)[0]
def halt(duese,fan,sockel=0.,tempo=35.):
    """Mittel der ln(Verschmelzung) an den vier Kerben"""
    n=int((sockel+54)/.2);z=.2*np.arange(1,n+1);h=z-sockel;d=np.where(h>0,np.abs(h%12-6),6);ar=np.where(d<.4,17.5,np.where(d<2,17.5+(d-.4)/1.6*36.5,54))
    L=np.zeros((n,6));L[:,0]=z;L[:,1]=np.where(h>0,4*ar/.45/tempo+2,90);L[:,2]=fan;L[:,3]=duese;q=S.waerme(L,24,80,2.5e-3)[0]
    return np.mean([np.log(q[(d<.5)&(abs(h-6-12*k)<1)].mean()) for k in range(4)])
if __name__=='__main__':
    F=(0,.15,.3,.45,.6);x=np.array(F)**.7
    for raum,kf in((24,75),(18,75),(30,75),(24,40),(24,120)):
        b=[streifen(f,raum,kf) for f in F];p=np.polyfit(x,b,1)
        print('Streifen: Raum',raum,'Luefterwirkung',kf,'Spalt mm',np.round(b,2),'Steigung zu Wert bei 30 %%: %.2f'%(p[0]/np.polyval(p,.3**.7)))
    for so in(0,16):   # Last an der Nase, 9 mm ueber der Kerbe 5 x 3,5 mm
        print('Bruchprobe, Sockel',so,'mm: je Grad %.4f, Luefter %.3f, Last bei 240 Grad und 30 %% Luefter %.0f g'%((halt(250,.3,so)-halt(230,.3,so))/20,(halt(240,.6,so)-halt(240,0,so))/.6**.7,S.ZMAX*np.exp(halt(240,.3,so))*5*3.5**2/6/9/9.81e-3))
