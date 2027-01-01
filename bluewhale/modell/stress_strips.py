"""Erzeugt resources/calib/stress_balance/stress_strips.stl: fuenf Spannungsstreifen auf duennen Beinen und ein Messkeil.
Jeder Streifen bekommt einen eigenen Luefterwert. Seine Lagen ziehen sich beim Abkuehlen zusammen; nach dem Abloesen
biegt er sich nach oben. Umgedreht auf den Tisch gelegt, misst der Keil den Spalt unter der Mitte (Steigung 1:20).
Die Masse stehen auch in src/libslic3r/Bluewhale/StressCalibration.hpp."""
import sys, numpy as np, manifold3d as m, trimesh
M, CS = m.Manifold, m.CrossSection
N, PITCH, L, B, BEIN, DECK = 5, 24., 140., 5., 12., 4.   # mm; Streifen, Abstand, Laenge, Breite, Beinhoehe, Deckhoehe
DICK, TEILUNG, FASE = 1.6, 15., 1.5                      # Bein, Abstand der Beine, Schraege unter dem Deck (Rest Bruecke 10,4 mm)
def quader(x0, x1, y0, y1, z0, z1): return M.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))
def streifen(nr):
    t = []
    for k in range(-5, 5):
        x = (k + .5)*TEILUNG
        t += [quader(x - 4, x + 4, -4.5, 4.5, 0, .8), quader(x - DICK/2, x + DICK/2, -B/2, B/2, .7, BEIN + .1)]
        t.append(M.hull_points(np.array([(x + s*DICK/2, y, BEIN - FASE) for s in (-1, 1) for y in (-B/2, B/2)] +
                                        [(x + s*(DICK/2 + FASE), y, z) for s in (-1, 1) for y in (-B/2, B/2) for z in (BEIN, BEIN + .1)], float)))
    deck = M.extrude(CS([[(-L/2 + 2.5, -.01), (L/2 - 2.5, -.01), (L/2 - 2.5, .01), (-L/2 + 2.5, .01)]]).offset(B/2, m.JoinType.Round, 2, 48), DECK)
    s = M.batch_boolean(t + [deck.translate((0, 0, BEIN))], m.OpType.Add)
    for i in range(nr):   # Nummer als Kerben am Ende, dort biegt sich nichts mehr
        x = L/2 - 4 - 2.5*i
        s -= M.extrude(CS([[(x - .8, -B/2 - .1), (x + .8, -B/2 - .1), (x, -B/2 + .9)]]), DECK + 1).translate((0, 0, BEIN - .5))
    return s
def keil():
    lang, fuss = 80., 8.
    k = M.extrude(CS([[(0, 0), (lang + 12, 0), (lang + 12, .5 + lang/20), (lang, .5 + lang/20), (0, .5)]]), fuss)
    for i in range(0, 9):  # Strich alle 0,5 mm Dicke; bei 1, 2, 3 und 4 mm breit
        d = .5 + .5*i; x = (d - .5)*20; w = .8 if i % 2 else .4
        if 0 < x < lang: k -= quader(x - w, x + w, -1, 6, fuss - .6, fuss + 1)
    return k.translate((-46, -12.5, 0))
def teile(): return [streifen(i + 1).translate((0, i*PITCH, 0)) for i in range(N)] + [keil()]
if __name__ == '__main__':
    g = M.batch_boolean(teile(), m.OpType.Add); k = g.to_mesh()
    t = trimesh.Trimesh(k.vert_properties[:, :3], k.tri_verts); assert t.is_watertight and len(g.decompose()) == N + 1
    t.export(sys.argv[1]); b = g.bounding_box(); print(b, 'erster Streifen', round(-b[1], 2), 'mm ueber dem Rand,', round(g.volume()/1000*1.27, 1), 'g')
