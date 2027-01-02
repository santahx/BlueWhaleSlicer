"""Erzeugt resources/calib/stress_balance/streifen_1.stl bis streifen_3.stl und treppe.stl: die Probeteile der Spannungskalibrierung.
Aufruf: gabel.py ../../resources/calib/stress_balance (braucht numpy, manifold3d, trimesh)
Streifen: drei einzelne Teile (ohne, halbe, volle Formel), die nacheinander gedruckt werden. Der Griff bleibt auf der Druckplatte, dann
steht jeder Streifen am freien Ende so weit hoch, wie seine Spannung ihn biegt. Treppe: die Stufe, die unter den letzten Fuss passt, ist
der Messwert. Die Fuesse sind nur so breit wie der Streifen: groessere haften so stark, dass sie die Spannung beim Abkuehlen festhalten. Die
Beine sind bis oben kraeftig, damit beim Biegen der Platte der Fuss loslaesst und nicht das Bein bricht. Die Treppe liegt bei Streifen 1 mit auf der Platte. Sie ist nur so hoch wie die Beine,
damit der Streifen selbst nicht langsamer gedruckt wird als die anderen; treppe.stl ist dieselbe einzeln."""
import sys, numpy as np, manifold3d as m, trimesh
M, CS = m.Manifold, m.CrossSection
N = 3                                              # wie STRESS_STRIPS
DICK, BEIN, DECK = 1.8, 7.12, 4.                   # Leiste: Dicke, Beinhoehe, Deckhoehe (Lagen wie bisher)
BEINE, TEILUNG, LAENGE, SCHRAEG = 9, 14., 5., 1.   # Beine, Abstand, Beinlaenge, 45-Grad-Fase
GRIFF, WAND, GRIFFB = 12., .9, 6.                  # Griff: Laenge, Wanddicke der Querwaende, halbe Breite
RANDH, WELLE, RANDB = .4, .9, 9.1                  # Rand um den Griff: Hoehe, Welle, Abstand nach hinten. Nicht nach vorn, dort faehrt der Kopf dicht am fertigen Streifen
FUSSL, FUSSH, HALS = 7., .4, 5.8                  # Fuss mit runden Enden, 12 mm2: Laenge, gerades Stueck, Hoehe, ab der er so lang wie das Bein ist.
                                                   # 7 mm runde Teller (38 mm2) hafteten zu stark, 6,6 mm2 loesten sich beim Drucken
STUFEN, FEIN, LAUF, TBREIT, ERSTE, STUFE = 18, 12, 4., 6., .4, .28  # Treppe: bis Stufe FEIN je STUFE (eine Lage) hoch, darueber doppelt, fuer Kunststoffe,
# die staerker schrumpfen. Durchgehend fein waere sie so flach, dass bei viel Biegung der vorletzte Fuss zuerst anstoesst.
def hoehe(n): return ERSTE + STUFE*(n + np.maximum(0, n - FEIN))
def stufe(h): return np.searchsorted(hoehe(np.arange(1, STUFEN + 1)) - 1e-9, h, side='right')   # hoechste Stufe, die unter h passt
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
def leiste():
    """Streifen auf Beinen, zeigt nach +x; x = 0 ist die rechte Seite des Griffs, y = 0 die Mitte"""
    ende = BEINE*TEILUNG + LAENGE/2; t = [quader(-.1, ende, -DICK/2, DICK/2, BEIN, BEIN + DECK)]
    for k in range(1, BEINE + 1):
        x = k*TEILUNG; a, b = x - LAENGE/2, x + LAENGE/2; r = b if k == BEINE else b + SCHRAEG
        t.append(M.extrude(CS([[(a, 0), (b, 0), (b, BEIN - SCHRAEG), (r, BEIN), (r, BEIN + .1), (a - SCHRAEG, BEIN + .1), (a - SCHRAEG, BEIN), (a, BEIN - SCHRAEG)]]), DICK)
                 .rotate((90, 0, 0)).translate((0, DICK/2, 0)))
        w = np.linspace(0, 2*np.pi, 20, endpoint=False); g = (FUSSL - DICK)/2
        p = [(x + np.sign(round(np.cos(v), 6))*g + DICK/2*np.cos(v), DICK/2*np.sin(v), z) for v in w for z in (0, FUSSH)] + [(x + u*LAENGE/2, v*DICK/2, HALS) for u in (-1, 1) for v in (-1, 1)]
        t.append(M.hull_points(np.array(p, float)))
    return M.batch_boolean(t, m.OpType.Add)
def rand():
    """Flacher Rand mit Wellen, haelt den Griff auf der Platte"""
    x0, x1, s = -GRIFF - 26., TEILUNG - 5., np.linspace(0, 1, 81); welle = lambda u, k: WELLE*np.cos(2*np.pi*k*u)
    hinten = [(x1 + (x0 - x1)*u, RANDB + welle(u, 5)) for u in s]; links = [(x0 - welle(u, 2) + WELLE, RANDB + WELLE - (RANDB + WELLE + GRIFFB - .25)*u) for u in s[1:]]
    return M.extrude(CS([np.array([(x1, -GRIFFB + .25)] + hinten + links)]), RANDH)
def griff(nr, mit_rand=True):
    oben = BEIN + DECK
    t = [quader(x, x + WAND, -GRIFFB, GRIFFB, 0, z) for x, z in ((-GRIFF, BEIN), (-WAND, oben))] + [quader(-GRIFF, 0, -DICK/2, DICK/2, 0, oben)]
    boden = quader(-GRIFF, 0, -GRIFFB, GRIFFB, BEIN - .84, BEIN)                   # Platte mit der Nummer
    boden -= M.extrude(ziffer(str(nr), 4., .8), 2).translate((-GRIFF/2, -3.2, BEIN - .56))
    return M.batch_boolean(t + [boden] + ([rand()] if mit_rand else []), m.OpType.Add)
def streifen(nr): return griff(nr) + leiste()
def nummer(n):
    """Zahl auf Stufe n, lesbar fuer den, der die Treppe vom hohen Ende her schiebt"""
    return ziffer(str(n), 3.4, .7).rotate(90).translate(((n - .5)*LAUF, TBREIT/2))
def treppe():
    t = [quader(n*LAUF, (n + 1)*LAUF, 0, TBREIT, 0, hoehe(n + 1)) for n in range(STUFEN)]
    k = M.batch_boolean(t, m.OpType.Add)
    for n in range(STUFEN):
        k -= M.extrude(nummer(n + 1), 1).translate((0, 0, hoehe(n + 1) - .2))
    return k
def treppe_dabei(): return treppe().rotate((0, 0, 180)).translate((TEILUNG + STUFEN*LAUF, 10., 0))   # hinter Streifen 1, im Umriss seines Rands
def netz(k): g = k.to_mesh(); return trimesh.Trimesh(g.vert_properties[:, :3], g.tri_verts)
if __name__ == '__main__':
    for name, k in [(f'streifen_{i + 1}', streifen(i + 1)) for i in range(N)] + [('treppe', treppe())]:
        t = netz(k); assert t.is_watertight and len(k.decompose()) == 1, name
        if name == 'streifen_1': k += treppe_dabei(); t = netz(k); assert t.is_watertight and len(k.decompose()) == 2, name
        b = k.bounding_box(); t.apply_translation((-b[0], -b[1], 0)); t.export(f'{sys.argv[1]}/{name}.stl')
        print(name, np.round(t.extents, 2), 'mm', round(k.volume()/1000*1.27, 2), 'g')
