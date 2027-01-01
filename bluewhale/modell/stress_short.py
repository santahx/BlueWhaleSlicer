"""Erzeugt stress_short.stl und stress_wedge.stl in resources/calib/stress_balance: die Spannungskalibrierung als kurzer Druck.
Je Luefterwert eine duenne Leiste auf Beinen und ein Spaltpaar, dazu ein Messkeil (Steigung 1:15).
Leiste: ihre Lagen ziehen sich beim Abkuehlen zusammen. Auf den Tisch gestellt und an einem Ende angedrueckt, hebt sich das
andere. Spaltpaar: zwei duenne Zungen auf einem dicken Fuss. Der Keil drueckt sie auseinander, bis die Naht am Fuss reisst;
dort sitzt der ganze Zug an einer Stelle. Die Masse stehen auch in src/libslic3r/Bluewhale/StressCalibration.hpp."""
import sys, numpy as np, manifold3d as m, trimesh
M, CS = m.Manifold, m.CrossSection
N, PITCH = 3, 12.                                         # mm
ARM = 6.3                                                 # so weit laufen die Beine oben unter 45 Grad aus (Rest Bruecke 15 mm)
BEINE, TEILUNG, BEIN, DECK, DICK = 5, 28.5, 7.12, 4., .9  # Leiste: Beine, Abstand, Beinhoehe, Deckhoehe, Dicke
FUSS, ZUNGE, BREIT, SPALT = 1.6, 7.4, 6., 1.2             # Spaltpaar: Fusshoehe, Zungenhoehe, Breite, Abstand
LANG, HOCH = 45., 6.                                      # Keil, 0,5 bis 3,5 mm dick
FASE, RILLE, MITTE, REST = 1.9, 2.8, 4., .5              # Keil unten: Fase, Rille und ihre Lage, Mindestdicke darueber
RAND = 4.5                                                # Mitte der ersten Leiste ab Vorderkante der Leisten
def quader(x0, x1, y0, y1, z0, z1): return M.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))
def huelle(*flaechen): return M.hull_points(np.array([(x, y, z) for x0, x1, yb, z in flaechen for x in (x0, x1) for y in (-yb/2, yb/2)], float))
def leiste(nr):
    d, t = DICK/2, []
    for k in range(BEINE):
        x = k*TEILUNG; e = k in (0, BEINE - 1); b = 4. if e else 3.5   # gross genug, damit nichts losreisst
        fuss = quader(x - 3, x + 3, -b, b, 0, .4)
        if e:                                             # Nummer als Kerben an beiden Endfuessen
            for i in range(nr): fuss -= quader(x - 2.3 + 1.7*i, x - 1.1 + 1.7*i, 2.8, 5, -1, 2)
        # unten breit, damit das Bein steht; oben ein Y, damit wenige Beine reichen
        t += [fuss, huelle((x - d, x + d, 2., .3), (x - d, x + d, DICK, BEIN - 1)),
              huelle((x - d, x + d, DICK, BEIN - ARM), (x - d - ARM, x + d + ARM, DICK, BEIN), (x - d - ARM, x + d + ARM, DICK, BEIN + .1))]
    return M.batch_boolean(t + [quader(-d - ARM, (BEINE - 1)*TEILUNG + d + ARM, -d, d, BEIN, BEIN + DECK)], m.OpType.Add)
def spaltpaare():
    b = quader(0, BREIT, -RAND, (N - 1)*PITCH + RAND, 0, FUSS)
    for i in range(N):
        y = i*PITCH
        for s in (-1, 1):
            a = y + s*SPALT/2; b += quader(0, BREIT, min(a, a + s*DICK), max(a, a + s*DICK), FUSS - .1, FUSS + ZUNGE)
        for k in range(i + 1): b -= quader(BREIT - .8, BREIT + 1, y - 3 + 2.4*k, y - 1.8 + 2.4*k, -1, FUSS + 1)
    return b
def keil():
    """Liegt flach, die Strichkante (y = HOCH) kommt beim Messen nach oben. Nur 40 % der Unterseite liegen auf: eine Laengsrille
    und eine Fase an der unteren Kante, beide mit 45 Grad. Laengs, damit beim Hineinschieben nichts hakt."""
    dicke = lambda x: .5 + min(x, LANG)/15
    k = M.extrude(CS([[(0, 0), (LANG + 5, 0), (LANG + 5, dicke(LANG)), (LANG, dicke(LANG)), (0, .5)]]), HOCH).rotate((90, 0, 0)).translate((0, HOCH, 0))
    masse = lambda x: (min(FASE, max(0, dicke(x) - REST)), min(RILLE, 2*max(0, dicke(x) - REST)))
    knick = sorted({15*(v + REST - .5) for v in (0, FASE, RILLE/2)} | {LANG, LANG + 5})
    for x0, x1 in zip(knick, knick[1:]):
        (c0, r0), (c1, r1) = masse(x0), masse(x1); e = 1e-3
        k -= M.hull_points(np.array([q for x, c in ((x0, c0), (x1 + e, c1)) for q in ((x, -e, -e), (x, c, -e), (x, -e, c))], float))
        k -= M.hull_points(np.array([q for x, r in ((x0, r0), (x1 + e, r1)) for q in ((x, MITTE - r/2, -e), (x, MITTE + r/2, -e), (x, MITTE, r/2))], float))
    for i in range(1, 6):                                 # Kerbe alle 0,5 mm Dicke, breit bei 1, 2, 3 mm; unten zu, damit der Rand am Bett durchgeht
        x = 7.5*i; w = .8 if i % 2 else .4; k -= quader(x - w, x + w, HOCH - .6, HOCH + 1, dicke(x)/2, 5)
    return k
def teile():
    return [leiste(i + 1).translate((0, i*PITCH, 0)) for i in range(N)] + [spaltpaare().translate(((BEINE - 1)*TEILUNG + DICK/2 + ARM + 2, 0, 0))]
def speichern(g, name, stueck):
    k = g.to_mesh(); t = trimesh.Trimesh(k.vert_properties[:, :3], k.tri_verts); assert t.is_watertight and len(g.decompose()) == stueck
    b = g.bounding_box(); t.apply_translation((-(b[0]+b[3])/2, -b[1], 0)); t.export(name)
    print(name, np.round(t.bounds, 2), 'Nullpunkt', round(-b[1], 2), 'mm ab Vorderkante', round(g.volume()/1000*1.27, 1), 'g')
if __name__ == '__main__':                                # Aufruf: stress_short.py stress_short.stl stress_wedge.stl
    speichern(M.batch_boolean(teile(), m.OpType.Add), sys.argv[1], N + 1)
    speichern(keil(), sys.argv[2], 1)
