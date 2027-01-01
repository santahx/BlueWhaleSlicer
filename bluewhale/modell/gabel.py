"""Erzeugt resources/calib/stress_balance/gabel.stl und treppe.stl: das Probeteil der Spannungskalibrierung.
Aufruf: gabel.py ../../resources/calib/stress_balance (braucht numpy, manifold3d, trimesh)
Gabel: drei Leisten (ohne, halbe, volle Formel) haengen an einem Griff. Den Griff auf den Tisch kleben, dann steht jede Leiste
am freien Ende so weit hoch, wie ihre Spannung sie biegt. Treppe: die Stufe, die unter den letzten Fuss passt, ist der Messwert.
Jeder Fuss haftet auf wenig Flaeche und sein Bein ist ueberall so lang wie der Fuss, deshalb haelt das Bein mehr als der Fuss."""
import sys, numpy as np, manifold3d as m, trimesh
M, CS = m.Manifold, m.CrossSection
N, PITCH = 3, 12.                                  # wie STRESS_STRIPS, STRESS_STRIP_PITCH
RAND = 8.5                                         # Vorderkante bis Mitte Leiste 1 (STRESS_STRIP_FIRST)
DICK, BEIN, DECK = .9, 7.12, 4.                    # Leiste: Dicke, Beinhoehe, Deckhoehe (Lagen wie bisher)
BEINE, TEILUNG, LAENGE, FUSSB, SCHRAEG = 9, 14., 3., 2.2, 1.   # Beine, Abstand, Fusslaenge, Fussbreite, 45-Grad-Fase
GRIFF, WAND = 12., .9                              # Griff: Laenge, Wanddicke der Querwaende
STUFEN, LAUF, TBREIT, ERSTE, STUFE = 14, 4.5, 6., .4, .56      # Treppe: Stufe n ist ERSTE + n*STUFE hoch. PETG braucht rund 5 Stufen, der
# Rest ist Platz fuer Kunststoffe, die staerker schrumpfen. Laeuft sie flacher, stoesst bei viel Biegung der vorletzte Fuss zuerst an.
ZIFFERN = {'0': 'abcdef', '1': 'bc', '2': 'abged', '3': 'abgcd', '4': 'fgbc', '5': 'afgcd', '6': 'afgedc', '7': 'abc', '8': 'abcdefg', '9': 'abcfgd'}
def quader(x0, x1, y0, y1, z0, z1): return M.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))
def ziffer(text, h, t):
    """Siebensegment-Ziffern, Mitte im Ursprung, lesbar entlang +x, Hoehe h, Strich t"""
    b = h*.55; g = b + 1.1*t; q = CS()
    seg = lambda x, y, w, k: CS.square((w, k)).translate((x, y))
    for i, c in enumerate(text):
        o = i*g; mitte = (h - t)/2
        teil = dict(a=seg(o, h - t, b, t), d=seg(o, 0, b, t), g=seg(o, mitte, b, t), f=seg(o, mitte, t, h - mitte), b=seg(o + b - t, mitte, t, h - mitte),
                    e=seg(o, 0, t, mitte + t), c=seg(o + b - t, 0, t, mitte + t))
        for s in ZIFFERN[c]: q += teil[s]
    x0, y0, x1, y1 = q.bounds(); return q.translate((-(x0 + x1)/2, -(y0 + y1)/2))
def leiste(y):
    ende = BEINE*TEILUNG + LAENGE/2; t = [quader(-.1, ende, -DICK/2, DICK/2, BEIN, BEIN + DECK)]
    for k in range(1, BEINE + 1):
        x = k*TEILUNG; a, b = x - LAENGE/2, x + LAENGE/2; r = b if k == BEINE else b + SCHRAEG
        t.append(M.extrude(CS([[(a, 0), (b, 0), (b, BEIN - SCHRAEG), (r, BEIN), (r, BEIN + .1), (a - SCHRAEG, BEIN + .1), (a - SCHRAEG, BEIN), (a, BEIN - SCHRAEG)]]), DICK)
                 .rotate((90, 0, 0)).translate((0, DICK/2, 0)))
        ecken = [(u, v*s, z) for u in (a, b) for s in (-1, 1) for v, z in ((FUSSB/2, 0), (FUSSB/2, .4), (DICK/2, 1.24))]
        t.append(M.hull_points(np.array(ecken, float)))
    return M.batch_boolean(t, m.OpType.Add).translate((0, y, 0))
def griff():
    y0, y1, oben = -RAND, (N - 1)*PITCH + DICK/2, BEIN + DECK
    t = [quader(x, x + WAND, y0, y1, 0, z) for x, z in ((-GRIFF, BEIN), (-WAND, oben))]   # steht auf zwei Querwaenden, hinten nur so hoch wie die Platte
    t += [quader(-GRIFF, 0, i*PITCH - DICK/2, i*PITCH + DICK/2, 0, oben) for i in range(N)]
    boden = quader(-GRIFF, 0, y0, y1, BEIN - .84, BEIN)                           # Platte mit den Nummern
    for i in range(N): boden -= M.extrude(ziffer(str(i + 1), 6.5, 1.1), 2).translate((-GRIFF/2, i*PITCH - (5. if i == 0 else 6.), BEIN - .56))
    return M.batch_boolean(t + [boden], m.OpType.Add)
def nummer(n):
    """Zahl auf Stufe n, lesbar fuer den, der die Treppe vom hohen Ende her schiebt"""
    return ziffer(str(n), 3.4, .7).rotate(90).translate(((n - .5)*LAUF, TBREIT/2))
def treppe():
    t = [quader(n*LAUF, (n + 1)*LAUF, 0, TBREIT, 0, ERSTE + (n + 1)*STUFE) for n in range(STUFEN)]
    k = M.batch_boolean(t, m.OpType.Add)
    for n in range(STUFEN):
        k -= M.extrude(nummer(n + 1), 1).translate((0, 0, ERSTE + (n + 1)*STUFE - .28))
    return k
def gabel(): return M.batch_boolean([griff()] + [leiste(i*PITCH) for i in range(N)], m.OpType.Add)
def netz(k): g = k.to_mesh(); return trimesh.Trimesh(g.vert_properties[:, :3], g.tri_verts)
if __name__ == '__main__':
    for name, k in (('gabel', gabel()), ('treppe', treppe())):
        t = netz(k); assert t.is_watertight and len(k.decompose()) == 1, name
        b = k.bounding_box(); t.apply_translation((-b[0], -b[1], 0)); t.export(f'{sys.argv[1]}/{name}.stl')
        print(name, np.round(t.extents, 2), 'mm', round(k.volume()/1000*1.27, 2), 'g')
