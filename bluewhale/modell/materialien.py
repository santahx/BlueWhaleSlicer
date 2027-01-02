"""Materialwerte des Spannungsausgleichs. Rechnet daraus die Tabelle in src/libslic3r/Bluewhale/StressMaterial.cpp:
wie hoch sich die Leisten der Kalibrierung heben und wie stark Luefter und Duese wirken. Aufruf: materialien.py
Modul und Haftung (beides in Z), Dichte und Glasuebergang stammen aus Datenblaettern von Filamentherstellern (Bambu Lab, Polymaker,
UltiMaker, PPprint), die Waermedehnung aus Tabellen fuer Kunststoffe. PETG ist der Stand, auf den die Formel angepasst ist.
fest: ab dieser Temperatur behaelt der Kunststoff Spannung. Bei amorphen der Glasuebergang. Teilkristalline (PA, PP, PE, POM,
PEEK, PPS) werden schon beim Kristallisieren fest, bauen darunter aber weiter Spannung ab; fest und rest sind dort geschaetzt.
rest: Anteil der Schrumpfung, der als Spannung bleibt."""
import numpy as np
import stress_reference as S, gabel_rechnung as F, spannung as W
#            fest  E MPa  Dehnung  Haftung Dichte Waerme Leitung rest  Bett  Duese
M={'PETG': ( 80., 1650., 6.5e-5, 31.3, 1270., 1300., .20, .45,  80., 235.),
   'PLA':  ( 60., 2160., 8.5e-5, 35.0, 1240., 1600., .18, .45,  55., 215.),
   'ABS':  (101., 2080., 9.0e-5, 29.7, 1040., 1400., .18, .45, 100., 250.),
   'ASA':  (100., 2120., 9.5e-5, 31.0, 1050., 1400., .18, .45, 100., 255.),
   'HIPS': ( 95., 1800., 8.0e-5, 20.0, 1040., 1400., .18, .45, 100., 240.),
   'PC':   (112., 2255., 7.0e-5, 25.2, 1190., 1250., .20, .45, 105., 270.),
   'PA':   ( 95., 2300., 10.e-5, 23.0, 1140., 1700., .25, .35,  80., 265.),
   'PP':   ( 95.,  650., 14.e-5, 18.0,  900., 1900., .20, .35,  80., 230.),
   'PE':   (105.,  800., 17.e-5, 15.0,  950., 2100., .35, .30,  80., 220.),
   'POM':  (120., 2500., 12.e-5, 30.0, 1410., 1470., .25, .35, 110., 225.),
   'TPU':  ( 80.,   60., 15.e-5,  6.4, 1220., 1700., .20, .30,  45., 225.),
   'PEI':  (200., 2900., 5.5e-5, 45.0, 1270., 1200., .22, .45, 160., 380.),
   'PEEK': (200., 3500., 5.5e-5, 45.0, 1300., 1340., .25, .35, 140., 410.),
   'PPS':  (130., 3000., 5.0e-5, 35.0, 1350., 1100., .25, .35, 110., 320.)}
def setze(n,fuell=False):
    fest,E,al,zug,rho,cp,k,rest,bett,td=M[n]
    if fuell: al*=.45          # Fasern: weniger Dehnung in der Schicht; quer dazu aendern sie Modul und Haftung kaum
    S.E0,S.AL,S.RHO,S.CP,S.K,S.TG,S.BETT=E*1e6,al*rest/.45,rho,cp,k,fest,bett
    F.E=E; W.TG,W.RHO,W.CP,W.K=fest,rho,cp,k
    return dict(fest=fest,E=E,al=al,zug=zug,rho=rho,rest=rest,bett=bett,td=td)
def leisten(n,fuell=False,raum=24.,**k):
    """Anheben der drei Streifen; Duese und Bett steigen mit der Formel, das Bett nur bis 105 Grad und bei PLA bis 5 Grad ueber fest"""
    m=setze(n,fuell);l=F.bau(4.,7.12);mehr=np.clip((m['fest']+5. if m['fest']<80. else 105.)-m['bett'],0.,F.BETT);out=[]
    for f,anteil in F.FORMEL:
        S.BETT=m['bett']+mehr*anteil
        out.append(l(S.spannung(f,H=4.,tl=F.TL,aus=F.AUS,z0=7.12,dick=F.G.DICK*1e-3,Td=m['td']+F.DUESE*anteil,raum=raum,**k),.5,m['rho']/1270.))
    return out
def zug(n,f):
    """Eigenspannung einer Wand eines grossen Teils: 12 s je Lage, mittlere Hoehe"""
    m=setze(n);return S.spannung(f,H=5.,tl=12.,dick=1.3e-3,z0=30.,Td=m['td'])[:15].mean()
def naht(n,f,d=0.):
    m=setze(n);L=np.array([((i+1)*.2,20.,f if i>2 else 0.,m['td']+d) for i in range(110)])
    W.ALT=None;a=W.EA/W.R;r=np.exp(-a/(m['td']+273.15))/np.exp(-a/508.15)   # Bezug: die uebliche Duese des Materials
    h=W.waerme(L,24.,m['bett'])[0];return np.median(h[60:]),r
NAMEN={'PLA':'"PLA", "PVA", "PVB", "BVOH", "PHA", "PCL"','ABS':'"ABS", "SBS"','HIPS':'"HIPS", "PS"','PC':'"PC"','PA':'"PA", "PPA"',
       'PETG':'"PETG", "PET", "PCTG", "COPE"','TPU':'"TPU", "TPE", "TPS", "FLEX", "EVA"','PEI':'"PEI", "PES", "PSU", "PPSU", "PI"','PEEK':'"PEEK", "PEKK"'}
# Unter diesen Anteil senkt der Ausgleich den Luefter nicht, weil sonst Ueberhaenge und Kanten leiden (Schaetzung)
LUEFTER={'PLA':.5,'TPU':.3,'PP':.2}
def rechne(n):
    x=.3**.7; hi,_=naht(n,1.);ho,_=naht(n,.3);hd,_=naht(n,.3,-8.)
    z=np.log(zug(n,1.)/zug(n,.3))/(1-x);b=np.log(ho/hi)/(1-x);d=np.log(ho/hd)/8
    a,c,w,v=leisten(n),leisten(n,True),leisten(n,raum=30.),leisten(n,raum=18.)
    return z,b,d,np.maximum(a,0),np.maximum(c,0),np.log(w[0]/v[0])/12
if __name__=='__main__':
    bez=rechne('PETG')
    for n in M:
        z,b,d,a,c,r=rechne(n);fest,E,al,zu,rho,cp,k,rest,bett,td=M[n]
        l=lambda v:'{'+', '.join('%.2f'%q for q in v)+'}'
        print('        {{%s}, %g., %g., %.1fe-5, %.1f, %g., %g., %.2f, %.2f, %g, %g, %.1f, %.2f, %.2f, %.2f, %s, %s, %.3f},'%(
            NAMEN.get(n,'"%s"'%n),fest,E,al*1e5,zu,rho,cp,k,rest,bett,td,LUEFTER.get(n,0),z/bez[0],b/bez[1],d/bez[2],l(a),l(c),r))
