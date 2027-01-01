"""Zeichnet die Bildanleitung des Messfensters: resources/calib/stress_balance/schritt_1.png bis schritt_4.png.
Aufruf: anleitung.py ../../resources/calib/stress_balance (braucht dazu pillow). Ohne Text, damit die Bilder in jeder Sprache
passen; die Erklaerung steht im Fenster darunter."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, trimesh, gabel as G
from PIL import Image, ImageDraw
BLAU,GRUEN,ORANGE,GRAU,GELB=(38,112,190),(30,145,115),(212,112,32),(150,152,160),(235,190,60); LF=[BLAU,GRUEN,ORANGE]; TEXT=(26,40,60)
def bild(teile,blick,kasten,groesse,rand=20):
    """teile: (Dreiecke n x 3 x 3, Farbe). blick: (Drehung, Hoehe) in Grad. Gibt Bild und Funktion Punkt -> Pixel zurueck"""
    a,e=np.radians(blick); r=np.array([np.cos(a),np.sin(a),0]); v=np.array([-np.sin(a)*np.cos(e),np.cos(a)*np.cos(e),-np.sin(e)]); o=np.cross(r,v)
    B=np.stack([r,o,v]); w,h=groesse; k=np.array(kasten,float); q=np.array([[x,y,z] for x in k[:,0] for y in k[:,1] for z in k[:,2]])@B.T
    s=min((w-2*rand)/np.ptp(q[:,0]),(h-2*rand)/np.ptp(q[:,1])); m=(q.max(0)+q.min(0))/2; A=2
    def px(p): p=(np.asarray(p,float)@B.T-m)*s; return np.stack([w/2+p[...,0],h/2-p[...,1]],-1)
    im=np.full((h*A,w*A,3),255.); tief=np.full((h*A,w*A),1e9)
    for tri,f in teile:
        n=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]); ln=np.linalg.norm(n,axis=1); ok=(ln>1e-9)&(n@v<0); tri=tri[ok]; n=n[ok]/ln[ok,None]
        hell=.62+.38*np.clip(n@(np.array([-.35,-.55,.9])/1.11),0,1); P=px(tri)*A; Z=tri@v
        for p,z,g in zip(P,Z,hell):
            x0,y0=np.maximum(np.floor(p.min(0)).astype(int),0); x1,y1=np.minimum(np.ceil(p.max(0)).astype(int)+1,[w*A,h*A])
            if x1<=x0 or y1<=y0: continue
            X,Y=np.meshgrid(np.arange(x0,x1)+.5,np.arange(y0,y1)+.5); d=(p[1,0]-p[0,0])*(p[2,1]-p[0,1])-(p[2,0]-p[0,0])*(p[1,1]-p[0,1])
            if abs(d)<1e-9: continue
            b=((X-p[0,0])*(p[2,1]-p[0,1])-(p[2,0]-p[0,0])*(Y-p[0,1]))/d; c=((p[1,0]-p[0,0])*(Y-p[0,1])-(X-p[0,0])*(p[1,1]-p[0,1]))/d
            t=z[0]+b*(z[1]-z[0])+c*(z[2]-z[0]); i=(b>=-1e-6)&(c>=-1e-6)&(b+c<=1+1e-6)&(t<tief[y0:y1,x0:x1])
            tief[y0:y1,x0:x1][i]=t[i]; im[y0:y1,x0:x1][i]=np.array(f)*g
    return Image.fromarray(im.astype(np.uint8)).resize((w,h),Image.LANCZOS),px
def dreiecke(k,fein=None):
    t=G.netz(k)
    if fein: t=trimesh.Trimesh(*trimesh.remesh.subdivide_to_size(t.vertices,t.faces,fein))
    return t.vertices[t.faces]
def gabel(hoch=None,z=0.):
    """hoch: Anheben der drei Leisten am letzten Fuss in mm, als Kreisbogen gezeichnet"""
    t=[(dreiecke(G.griff())+[0,0,z],GRAU)]
    t+=[(dreiecke(G.M.extrude(G.ziffer(str(i+1),6.5,1.1),.02).translate((-G.GRIFF/2,i*G.PITCH-(5. if i==0 else 6.),G.BEIN-.56)))+[0,0,z],TEXT) for i in range(3)]
    for i in range(3):
        d=dreiecke(G.leiste(i*G.PITCH),4. if hoch else None)
        if hoch: d=d.copy(); x=np.maximum(d[...,0],0); L=G.BEINE*G.TEILUNG; d[...,2]+=hoch[i]*(x/L)**2; d[...,0]-=2*hoch[i]*x/L**2*d[...,2]
        t.append((d+[0,0,z],LF[i]))
    return t
def treppe(x,y,dreh=False):
    t=[(dreiecke(G.treppe())+[x,y,0],GELB)]
    return t+[(dreiecke(G.M.extrude(G.ziffer(str(n+1),5.6,.9),.02).translate(((n+.5)*G.LAUF,G.TBREIT/2,G.ERSTE+(n+1)*G.STUFE-.28)))+[x,y,0],TEXT) for n in range(G.STUFEN)]
def tafel(x0,x1,y0,y1,z,f): return [(dreiecke(G.quader(x0,x1,y0,y1,z-.8,z)),f)]
W,H=560,420; ROT=(200,40,40); PLATTE=(90,94,104); TISCH=(226,214,196); BAND=(205,180,120)
LB=G.BEINE*G.TEILUNG; HOCH=(3.64,2.65,.72); STUFE=[int((h-G.ERSTE)//G.STUFE) for h in HOCH]
TX,TY=21.,G.PITCH*2+10   # Treppe auf der Druckplatte
def pfeil(d,a,b,f=ROT,w=11):
    a,b=np.array(a,float),np.array(b,float); r=(b-a)/np.linalg.norm(b-a); n=np.array([-r[1],r[0]]); k=b-r*2.4*w
    d.line((*a,*k),fill=f,width=w); d.polygon([tuple(k+n*1.7*w),tuple(k-n*1.7*w),tuple(b)],fill=f)
def s1():
    """Kalte Platte biegen, Teil springt ab"""
    def biegen(t):
        n=t.copy(); R=330.; w=(n[...,0]-57)/R; n[...,2]=(R+n[...,2])*np.cos(w)-R; return n
    pl=np.concatenate([dreiecke(G.quader(-24+8*i,-16+8*i,-14,50,-1,0)) for i in range(20)])
    im,px=bild([(biegen(pl),PLATTE)]+[(t,f) for t,f in gabel(z=5)+[(a+[0,0,5],f) for a,f in treppe(TX,TY)]],(-28,24),[(-24,-14,-14),(136,50,20)],(W,H),30); d=ImageDraw.Draw(im)
    for x in(-22,134): q=px((x,18,-10)); pfeil(d,(q[0],q[1]+10),(q[0],q[1]+95))
    return im
def s2():
    """Griff mit Klebeband auf den Tisch kleben"""
    x0,x1=-11.,-2.; y0,y1=-G.RAND,2*G.PITCH+.5; o=G.BEIN+.3
    band=[(dreiecke(G.quader(*q)),BAND) for q in((x0,x1,y0-.5,y1+.5,o,o+.3),(x0,x1,y0-.8,y0-.5,0,o+.3),(x0,x1,y1+.5,y1+.8,0,o+.3),(x0,x1,y0-13,y0-.5,0,.3),(x0,x1,y1+.5,y1+13,0,.3))]
    im,px=bild(tafel(-20,62,-25,42,0,TISCH)+gabel(HOCH)+band,(-32,34),[(-20,-25,0),(48,42,12)],(W,H),12); d=ImageDraw.Draw(im)
    q=px((-6.5,8,o)); pfeil(d,(q[0],q[1]-135),(q[0],q[1]-8),w=14); return im
def s3():
    """Treppe unter den letzten Fuss schieben, bis sie anstoesst"""
    n=STUFE[0]; x=LB-G.LAENGE/2+.1+G.LAENGE-G.LAUF*n-.1; im,px=bild(tafel(96,186,-9,12,0,TISCH)+gabel(HOCH)[4:5]+treppe(x,-5.3),(-14,16),[(104,-6,0),(168,6,14)],(W,H),10); d=ImageDraw.Draw(im)
    q=px((x+45,0,2.5)); pfeil(d,(q[0]+92,q[1]),(q[0]+10,q[1])); return im
def s4():
    """Zahl der hoechsten Stufe ablesen, die unter den Fuss passt"""
    n=STUFE[0]; x=LB-G.LAENGE/2+.1+G.LAENGE-G.LAUF*n-.1
    im,px=bild(tafel(100,180,-9,12,0,TISCH)+gabel(HOCH)[4:5]+treppe(x,-5.3),(-8,52),[(x,-4,0),(x+46,8,10)],(W,H),14); d=ImageDraw.Draw(im)
    q=px((x+(n-.5)*G.LAUF,0,G.ERSTE+n*G.STUFE)); d.ellipse((q[0]-44,q[1]-44,q[0]+44,q[1]+44),outline=ROT,width=8); return im
if __name__=='__main__':
    for i,s in enumerate((s1,s2,s3,s4)): s().quantize(128).save(f'{sys.argv[1]}/schritt_{i+1}.png',optimize=True)
