"""Zeichnet die Bildanleitung der Spannungskalibrierung, aus dem Ordner bluewhale/modell:
anleitung.py ../../resources/calib/stress_balance   schritt_1.png bis schritt_4.png fuer das Messfenster
anleitung.py ../../docs/stress-calibration alle     bild_1.png bis bild_6.png fuer die Anleitung zum Nachlesen
Braucht dazu pillow. Ohne Text, damit die Bilder in jeder Sprache passen."""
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
ABST=30.   # Abstand der Streifen im Bild; auf dem Drucker sind es rund 90 mm, damit der Kopf vorbeipasst
def probe(hoch=None,nur=range(3)):
    """Die drei Streifen. hoch: Anheben am letzten Fuss in mm, als Kreisbogen gezeichnet"""
    t=[]
    for i in nur:
        o=np.array([0,i*ABST,0]); t.append((dreiecke(G.griff(i+1))+o,GRAU))
        t.append((dreiecke(G.M.extrude(G.ziffer(str(i+1),4.,.8),.02).translate((-G.GRIFF/2,-3.2,G.BEIN-.56)))+o,TEXT))
        d=dreiecke(G.leiste(),4. if hoch else None)
        if hoch: d=d.copy(); x=np.maximum(d[...,0],0); L=G.BEINE*G.TEILUNG; d[...,2]+=hoch[i]*(x/L)**2; d[...,0]-=2*hoch[i]*x/L**2*d[...,2]
        t.append((d+o,LF[i]))
    return t
def treppe(x,y,dreh=False):
    t=[(dreiecke(G.treppe())+[x,y,0],GELB)]
    return t+[(dreiecke(G.M.extrude(G.nummer(n+1),.02).translate((0,0,G.hoehe(n+1)-.2)))+[x,y,0],TEXT) for n in range(G.STUFEN)]
def tafel(x0,x1,y0,y1,z,f): return [(dreiecke(G.quader(x0,x1,y0,y1,z-.8,z)),f)]
W,H=560,420; ROT=(200,40,40); PLATTE=(90,94,104); TISCH=PLATTE
LB=G.BEINE*G.TEILUNG; HOCH=(3.26,1.67,.37); STUFE=[int(G.stufe(h)) for h in HOCH]; Y0,Y1=-14,2*ABST+14; X0=-44
def pfeil(d,a,b,f=ROT,w=11):
    a,b=np.array(a,float),np.array(b,float); r=(b-a)/np.linalg.norm(b-a); n=np.array([-r[1],r[0]]); k=b-r*2.4*w
    d.line((*a,*k),fill=f,width=w); d.polygon([tuple(k+n*1.7*w),tuple(k-n*1.7*w),tuple(b)],fill=f)
def s1():
    """Kalte Platte biegen: Die Fuesse loesen sich, der Griff bleibt kleben"""
    R=330.; knick=-G.GRIFF/2
    def biegen(t):
        n=t.copy(); w=(n[...,0]-knick)/R; n[...,2]=(R+n[...,2])*np.cos(w)-R; return n
    pl=np.concatenate([dreiecke(G.quader(X0+8*i,X0+8+8*i,Y0,Y1,-1,0)) for i in range(23)])
    im,px=bild([(biegen(pl),PLATTE)]+[(biegen(d),f) if f==GRAU else (d,f) for d,f in probe()],(-28,20),[(X0,Y0,-26),(140,Y1,12)],(W,H),30); d=ImageDraw.Draw(im)
    q=px((128,18,-20)); pfeil(d,(q[0],q[1]+5),(q[0],q[1]+90)); return im
def uhr(d,x,y,r=46):
    """Eine Stunde warten: ganzer Umlauf"""
    d.ellipse((x-r,y-r,x+r,y+r),fill='white',outline=TEXT,width=7); d.line((x,y,x,y-r*.66),fill=TEXT,width=6); d.line((x,y,x+r*.42,y+r*.2),fill=TEXT,width=7)
    R=r+17; d.arc((x-R,y-R,x+R,y+R),-75,265,fill=ROT,width=8); a=np.radians(265); q=np.array([x+(R-4)*np.cos(a),y+(R-4)*np.sin(a)]); t=np.array([-np.sin(a),np.cos(a)]); n=np.array([np.cos(a),np.sin(a)])
    d.polygon([tuple(q+n*15),tuple(q-n*15),tuple(q+t*24)],fill=ROT)
def s4():
    """Nach einer Stunde alle drei noch einmal messen, der Griff haelt das Teil fest"""
    im,px=bild(tafel(X0,190,Y0,Y1,0,PLATTE)+probe(HOCH)+treppe(LB+(G.LAENGE/2+G.BRIM)-G.LAUF*STUFE[0],-G.TBREIT/2),(-28,24),[(X0,Y0,-2),(190,Y1,14)],(W,H),14); uhr(ImageDraw.Draw(im),100,95); return im
def s2():
    """Treppe unter den letzten Fuss schieben, bis sie anstoesst"""
    n=STUFE[0]; x=LB+(G.LAENGE/2+G.BRIM)-G.LAUF*n; im,px=bild(tafel(96,186,-9,12,0,TISCH)+probe(HOCH,[0])[2:]+treppe(x,-G.TBREIT/2),(-14,16),[(104,-6,0),(192,6,14)],(W,H),10); d=ImageDraw.Draw(im)
    q=px((x+G.STUFEN*G.LAUF,-2,4)); pfeil(d,(q[0]+84,q[1]),(q[0]+10,q[1])); return im
def s3():
    """Die erste Zahl ablesen, die vor dem Fuss zu sehen ist. Der Fuss verdeckt die Stufe, auf der er steht"""
    n=STUFE[0]; x=LB+(G.LAENGE/2+G.BRIM)-G.LAUF*n; y=-G.TBREIT/2
    im,px=bild(tafel(90,200,-22,22,0,TISCH)+probe(HOCH,[0])[2:]+treppe(x,y),(74,64),[(x+G.LAUF*(n-2.5),-7,2),(x+G.LAUF*(n+4.4),3,9)],(W,H),8); d=ImageDraw.Draw(im)
    q=px((x+(n+.5)*G.LAUF,y+G.TBREIT/2,G.hoehe(n+1))); d.ellipse((q[0]-46,q[1]-32,q[0]+46,q[1]+32),outline=ROT,width=8); return im
def teil():
    """Die drei gedruckten Streifen, bei Streifen 1 liegt der Keil"""
    keil=[(dreiecke(G.treppe_dabei()),GELB)]
    return bild(tafel(X0,140,Y0,Y1,0,PLATTE)+probe()+keil,(-28,34),[(X0,Y0,0),(140,Y1,12)],(W,H),14)[0]
def fuesse():
    """Links richtig: alle Fuesse frei. Rechts falsch: ein Fuss klebt noch"""
    im=Image.new('RGB',(W,H),'white'); d=ImageDraw.Draw(im); x0=LB-G.TEILUNG*1.6
    for i,frei in enumerate((True,False)):
        t=dreiecke(G.leiste()^G.quader(x0,LB+9,-5,5,-1,20))
        if frei: t=t+[0,0,3.]
        k,px=bild(tafel(x0-6,LB+8,-8,8,0,PLATTE)+[(t,BLAU)],(-18,12),[(x0-4,-7,-1),(LB+7,7,15)],(W//2-10,H-110),6); im.paste(k,(i*W//2+5,100)); x,y=W*(1+2*i)//4,62
        if frei: d.line((x-30,y,x-8,y+24,x+34,y-28),fill=GRUEN,width=13,joint='curve')
        else:
            d.line((x-26,y-26,x+26,y+26),fill=ROT,width=13); d.line((x-26,y+26,x+26,y-26),fill=ROT,width=13)
            q=px((LB,0,.5))+[i*W//2+5,100]; d.ellipse((q[0]-34,q[1]-34,q[0]+34,q[1]+34),outline=ROT,width=7)
    return im
if __name__=='__main__':
    alle=len(sys.argv)>2
    for i,s in enumerate((teil,s1,fuesse,s2,s3,s4) if alle else (s1,s2,s3,s4)): s().quantize(128).save(f'{sys.argv[1]}/{"bild" if alle else "schritt"}_{i+1}.png',optimize=True)
