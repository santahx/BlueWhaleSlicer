"""Eigenspannung in den Leisten der Spannungskalibrierung, solange die Beine sie beim Drucken festhalten.
Waerme als Saeule in Hoehenrichtung, Spannung als Federn mit Daempfern in Reihe (Maxwell). gabel_rechnung.py rechnet daraus, wie
hoch sich die Leisten nach dem Abloesen heben. Gerechnet, nicht gemessen; die Verhaeltnisse zwischen den Luefterwerten sind
sicherer als die Millimeter."""
import numpy as np
E0=1650e6;AL=6.5e-5;RHO,CP,K=1270.,1300.,.2;TG,BETT=80.,80.   # PETG; materialien.py setzt andere ein
MOD=10**np.linspace(-3.,1.,9);MW=np.full(9,1/9)   # Abbauzeiten ueber 4 Zehnerpotenzen, angenommen
def tau(T):
    d=T-TG;a=np.where(d>=0,-17.44*d/(51.6+np.maximum(d,0)),400e3/(2.303*8.314)*(1/(T+273.15)-1/(TG+273.15)));return 100*10**np.clip(a,-9,14)
def spannung(fan,H=6.,lay=.2,tl=12.,dick=6e-3,z0=15.,raum=24.,Td=235.,kf=75.,hb=12.,free=False,aus=0.):
    """H Leistenhoehe, tl und aus Sekunden je Lage an und neben der Leiste, dick Breite (Kuehlung beider Seiten 2h/dick). kf: Luefterwirkung W/m2K bei 100 %"""
    n=int(round(H/lay));d=lay*1e-3;Ta=raum+3+(BETT-raum-3)*np.exp(-(z0+np.arange(n)*lay)/22.)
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
    # Abkuehlen auf Raum
    for k in range(40): To=T.copy();T[:]=raum+(T-raum)*.8;spann(n,To,T.copy(),40.,free)
    return s.sum(1)   # Pa je Lage
