"""Wirkung von Infill-Luecken an gefaehrdeten Waenden (Schicht-FEM aus spannung.py, Zelle 2 mm)."""
import sys,numpy as np,spannung as S
from multiprocessing import Pool
H=2.;raum,bett=24,80
def fem_rho(rho):
    act=rho>.01;el=np.argwhere(act);r=rho[act];sh=rho.shape
    c=np.array([(a,b,d) for d in(0,1) for b in(0,1) for a in(0,1)]);nd=el[:,None,:]+c[None]
    u,inv=np.unique(nd.reshape(-1,3),axis=0,return_inverse=True);en=inv.reshape(-1,8);dof=(en[:,:,None]*3+np.arange(3)).reshape(len(el),24)
    Ke,fe,SB,Se=S.hexK();z=el[:,2];sig=np.zeros((len(el),6));smax=np.zeros(len(el));Tz=S.umgebung((np.arange(sh[2])+.5)*H,raum,bett);x0=np.zeros(3*len(u))
    for lay in range(sh[2]):
        un=max(0,lay-14);a=np.where((z<=lay)&(z>=un))[0];new=z[a]==lay;used=np.zeros(len(u),bool);used[en[a].ravel()]=1
        fr=np.repeat(used&(u[:,2]>un),3);m=-np.ones(len(fr),int);m[fr]=np.arange(fr.sum());eps=np.where(new,S.ALPHA*(S.TG-Tz[lay])*.45,0.)
        I=m[np.repeat(dof[a],24,axis=1).ravel()];J=m[np.tile(dof[a],(1,24)).ravel()];W=((S.E0*r[a]*H)[:,None]*Ke.ravel()[None]).ravel();ok=(I>=0)&(J>=0)
        K=S.sp.csr_matrix((W[ok],(I[ok],J[ok])),(fr.sum(),)*2);f=np.zeros(len(fr));np.add.at(f,dof[a].ravel(),(-(S.E0*r[a]*H*H*eps)[:,None]*fe[None]).ravel())
        x,_=S.sl.cg(K,f[fr],rtol=1e-4,maxiter=3000,M=S.sp.diags(1/K.diagonal()));U=np.zeros(len(fr));U[fr]=x
        sig[a]+=S.E0*((U[dof[a]]@SB.T)/H+eps[:,None]*Se[None]);smax[a]=np.maximum(smax[a],sig[a][:,2])
    return el,r,smax
def teil(nx,ny,nz,d,gap,wo,zahn=0,ende=99):
    rho=np.full((nx,ny,nz),d);X,Y=np.meshgrid(np.arange(nx),np.arange(ny),indexing='ij');e=np.minimum(np.minimum(X,nx-1-X),np.minimum(Y,ny-1-Y));wand=e==0
    ecke=np.maximum(np.minimum(X,nx-1-X),np.minimum(Y,ny-1-Y))<=7
    z=(e>=1)&(e<=gap/H)&(ecke if wo=='ecke' else True)
    if zahn: z&=((X+Y)%zahn!=0)
    for k in range(nz):
        g=z&(k<nz-1-e+0) if 1 else z
        rho[...,k][g&(nz-1-k>e)]=0.
        rho[...,k][wand]=.65
    rho[...,0]=1.;rho[...,-1]=.5 if ende else d
    return rho,wand
def f(a):
    n,geo,d,gap,wo,zahn=a;rho,w=teil(*geo,d,gap,wo,zahn);el,r,s=fem_rho(rho);ma=w[el[:,0],el[:,1]]&(el[:,2]>0);z=el[:,2]
    ec=(np.maximum(np.minimum(el[:,0],geo[0]-1-el[:,0]),np.minimum(el[:,1],geo[1]-1-el[:,1]))<=7)
    return n,a[2:],np.percentile(s[ma],99.5),np.percentile(s[ma&ec],98),s[ma].mean(),rho.sum()
if __name__=='__main__':
    G={'Kasten 60x60x60':(30,30,30),'Platte 120x30x60':(60,15,30)};J=[]
    for n,g in G.items():
        for c in [(.15,0,'alle',0),(.15,4,'ecke',0),(.15,8,'ecke',0),(.15,4,'alle',0),(.15,8,'alle',0),(.15,4,'alle',3),(.0101,0,'alle',0),(.3,0,'alle',0),(.3,4,'alle',0)]: J.append((n,g,*c))
    with Pool(3) as P:R=P.map(f,J,chunksize=1)
    b={}
    for n,c,a,e,m,v in R:
        b.setdefault((n,c[0]),(a,e,m,v));q=b.get((n,.15));print(f'{n:18} Dichte {c[0]:.2f} Luecke {c[1]} {c[2]:4} Zahn {c[3]} | Spitze {a:5.2f} MPa {100*(a/q[0]-1):+5.1f} % | Ecke {100*(e/q[1]-1):+5.1f} % | Mittel {100*(m/q[2]-1):+5.1f} % | Material {100*(v/q[3]-1):+5.1f} %',flush=True)
