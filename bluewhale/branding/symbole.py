#!/usr/bin/env python3
"""Zeichnet den Symbolsatz von BlueWhaleSlicer (Thema Meer) und legt ihn nach images/, Namen wie in Orcas resources/images.
Jedes Zeichen ist hier von Grund auf gezeichnet (Feld 24 x 24), die Groesse kommt aus der gleichnamigen Orca-Datei.
Braucht: pip install shapely. Nur noetig, wenn sich ein Zeichen aendert; das Ergebnis liegt im Repository."""
import math, pathlib, re, sys
from shapely.geometry import LineString, MultiLineString, Point, Polygon

HIER = pathlib.Path(__file__).resolve().parent
ORIGINAL = HIER.parents[1] / "resources/images"
ZIEL = HIER / "images"

# Palette: Nacht und Tiefsee fuer Flaechen, Weiss und Gischt fuer Formen, Lagune als Akzent, Koralle/Sand/Alge fuer Bedeutung.
NACHT, TIEF, MEER, WELLE, WAL = "#071E3A", "#0B2A4E", "#124072", "#1C5C9C", "#3D9BE9"
GISCHT, LAGUNE, WEISS = "#BFE3FF", "#27D3E8", "#FFFFFF"
KORALLE, SAND, ALGE, ROT = "#FF8A5C", "#FFC94D", "#3DDC97", "#FF5A5F"
AUS = "#55779F"


# --- Bausteine -------------------------------------------------------------------------------------------------
def n(v): return f"{v:.2f}".rstrip("0").rstrip(".")
def f(d, farbe=WEISS, mehr=""): return f'<path d="{d}" fill="{farbe}"{mehr}/>'
def s(d, farbe=WEISS, w=2.0): return f'<path d="{d}" fill="none" stroke="{farbe}" stroke-width="{n(w)}" stroke-linecap="round" stroke-linejoin="round"/>'
def k(x, y, r, farbe=WEISS): return f'<circle cx="{n(x)}" cy="{n(y)}" r="{n(r)}" fill="{farbe}"/>'
def ring(x, y, r, farbe=WEISS, w=2.0): return f'<circle cx="{n(x)}" cy="{n(y)}" r="{n(r)}" fill="none" stroke="{farbe}" stroke-width="{n(w)}"/>'
def q(x, y, b, h, r=1.5, farbe=WEISS): return f'<rect x="{n(x)}" y="{n(y)}" width="{n(b)}" height="{n(h)}" rx="{n(r)}" fill="{farbe}"/>'
def qr(x, y, b, h, r=1.5, farbe=WEISS, w=2.0): return f'<rect x="{n(x)}" y="{n(y)}" width="{n(b)}" height="{n(h)}" rx="{n(r)}" fill="none" stroke="{farbe}" stroke-width="{n(w)}"/>'
def t(inhalt, x=0, y=0, g=1.0, dreh=0): return f'<g transform="translate({n(x)} {n(y)}) rotate({n(dreh)}) scale({n(g) if g > .1 else g})">{inhalt}</g>'
def mitte(inhalt, g): return t(inhalt, 12 - 12 * g, 12 - 12 * g, g)
def dreh(inhalt, grad): return f'<g transform="rotate({n(grad)} 12 12)">{inhalt}</g>'
def spiegel(inhalt): return f'<g transform="translate(24 0) scale(-1 1)">{inhalt}</g>'

def welle(y, farbe=WEISS, w=2.0, x0=3.0, x1=21.0, hub=1.6, zahl=3):
    """Wellenlinie aus halben Boegen."""
    b = (x1 - x0) / zahl; d = f"M{n(x0)} {n(y)}"
    for i in range(zahl):
        a = x0 + i * b
        d += f"C{n(a + b * .25)} {n(y - hub * 1.35)} {n(a + b * .3)} {n(y - hub * 1.35)} {n(a + b * .5)} {n(y)}S{n(a + b * .75)} {n(y + hub * 1.35)} {n(a + b)} {n(y)}"
    return s(d, farbe, w)

def wasser(y=15.5, farbe=WAL, unten=21.5, x0=2.5, x1=21.5):
    """Wasserflaeche mit Wellenkamm."""
    m = (x0 + x1) / 2; v = (x1 - x0) / 4
    return f(f"M{n(x0)} {n(y)}Q{n(x0 + v / 2)} {n(y - 2.6)} {n(x0 + v)} {n(y)}T{n(m)} {n(y)}T{n(m + v)} {n(y)}T{n(x1)} {n(y)}V{n(unten - 2)}Q{n(x1)} {n(unten)} {n(x1 - 2)} {n(unten)}H{n(x0 + 2)}Q{n(x0)} {n(unten)} {n(x0)} {n(unten - 2)}Z", farbe)

def pfeil(x0, y0, x1, y1, farbe=LAGUNE, w=2.2, kopf=3.0):
    a = math.atan2(y1 - y0, x1 - x0); e = []
    for v in (2.45, -2.45): e.append((x1 + kopf * math.cos(a + v), y1 + kopf * math.sin(a + v)))
    return s(f"M{n(x0)} {n(y0)}L{n(x1)} {n(y1)}M{n(e[0][0])} {n(e[0][1])}L{n(x1)} {n(y1)}L{n(e[1][0])} {n(e[1][1])}", farbe, w)

def doppel(x0, y0, x1, y1, farbe=LAGUNE, w=2.0, kopf=2.6):
    return pfeil((x0 + x1) / 2, (y0 + y1) / 2, x0, y0, farbe, w, kopf) + pfeil((x0 + x1) / 2, (y0 + y1) / 2, x1, y1, farbe, w, kopf)

def marke(art, farbe=None, x=18.0, y=18.0):
    """Kleine Boje unten rechts: plus, minus, stern, haken, kreuz, pinsel."""
    grund = farbe or {"plus": LAGUNE, "minus": KORALLE, "stern": SAND, "haken": ALGE, "kreuz": ROT, "pinsel": SAND}[art]
    z = {"plus": "M15.6 18H20.4M18 15.6V20.4", "minus": "M15.6 18H20.4", "haken": "M15.7 18.2L17.3 19.8L20.3 16.4", "kreuz": "M16.2 16.2L19.8 19.8M19.8 16.2L16.2 19.8",
         "stern": "M18 15.4V20.6M15.7 16.7L20.3 19.3M20.3 16.7L15.7 19.3"}.get(art)
    if art == "pinsel": return t(PINSEL_KLEIN, 0, 0)
    return t(k(18, 18, 6, NACHT) + k(18, 18, 4.9, grund) + s(z, NACHT, 1.9), x - 18, y - 18)

PINSEL_KLEIN = s("M21.4 11.2L16.8 16.4", NACHT, 5.2) + f("M17.2 14.6C14 14.6 13.6 17.4 11.4 20.6C15.6 21.8 19.6 20.6 19.8 17.2Z", NACHT, f' stroke="{NACHT}" stroke-width="2.4"') + \
               s("M21.4 11.2L17.6 15.6", WEISS, 2.4) + f("M16.9 15.3C14.4 15.2 14 17.6 12.2 20.2C15.6 20.9 18.8 20 18.9 17.1Z", KORALLE)

def fisch(x, y, g=1.0, farbe=LAGUNE, auge=NACHT):
    """Kleiner Fisch nach rechts, Mitte (x, y), Laenge 10 * g."""
    return t(f("M-5.4 -2.9C-4.6 -1.4 -4.2 -.9 -3 -1.3C-1 -3.4 3.2 -3.6 5.2 0C3.2 3.6 -1 3.4 -3 1.3C-4.2 .9 -4.6 1.4 -5.4 2.9C-5.8 1 -5.8 -1 -5.4 -2.9Z", farbe) + k(2.5, -.6, .75, auge), x, y, g)

def tropfen(x, y, g=1.0, farbe=LAGUNE): return t(f("M0 -4.5C2.2 -1.6 3.3 0 3.3 1.5A3.3 3.3 0 0 1 -3.3 1.5C-3.3 0 -2.2 -1.6 0 -4.5Z", farbe), x, y, g)
def blase(x, y, r, farbe=GISCHT, w=1.4): return ring(x, y, r, farbe, w)

def anker(x=12, y=12, g=1.0, farbe=WEISS, w=2.3):
    return t(ring(0, -7.2, 2.1, farbe, w * .85) + s("M0 -5V8.2M-3.8 -2H3.8M-8 2.4C-7.6 6.4 -4.4 8.6 0 8.8C4.4 8.6 7.6 6.4 8 2.4M-9.6 4.3L-8 2.2L-6 4M9.6 4.3L8 2.2L6 4", farbe, w), x, y, g)

def steuerrad(x=12, y=12, g=1.0, farbe=WEISS, nabe=LAGUNE):
    speichen = "".join(f"M{n(2.6 * math.cos(a))} {n(2.6 * math.sin(a))}L{n(9.4 * math.cos(a))} {n(9.4 * math.sin(a))}" for a in (i * math.pi / 4 + math.pi / 8 for i in range(8)))
    return t(s(speichen, farbe, 1.9) + ring(0, 0, 6.1, farbe, 2.3) + k(0, 0, 2.5, nabe), x, y, g)

def schraube(x=12, y=12, g=1.0, farbe=WEISS, nabe=LAGUNE, blatt=3):
    """Schiffsschraube als Luefter."""
    b = "".join(f'<g transform="rotate({i * 360 // blatt})">' + f("M0 -1C-5 -2.6 -5.6 -8.6 -.8 -9.9C4 -10.6 5.4 -5.2 0 -1Z", farbe) + "</g>" for i in range(blatt))
    return t(b + k(0, 0, 2.9, NACHT) + k(0, 0, 1.9, nabe), x, y, g)

def seestern(x=12, y=12, g=1.0, farbe=KORALLE, punkte=WEISS):
    p = []
    for i in range(10):
        r = 9.6 if i % 2 == 0 else 4.2; a = -math.pi / 2 + i * math.pi / 5; p.append((r * math.cos(a), r * math.sin(a)))
    d = "M" + "L".join(f"{n(a)} {n(b)}" for a, b in p) + "Z"
    kleine = "".join(k(5.2 * math.cos(a), 5.2 * math.sin(a), .8, punkte) for a in (-math.pi / 2 + i * 2 * math.pi / 5 for i in range(5)))
    return t(f'<path d="{d}" fill="{farbe}" stroke="{farbe}" stroke-width="2.4" stroke-linejoin="round"/>' + kleine + k(0, 0, 1.1, punkte), x, y, g)

def bullauge(muster, farbe=LAGUNE, w=1.7, rand=WEISS):
    """Rundes Schiffsfenster, durch das man das Fuellmuster sieht. Muster = Linienzuege, am Rand geometrisch abgeschnitten."""
    glas = Point(12, 12).buffer(7.9, 48); d = ""
    for zug in muster:
        teil = LineString(zug).intersection(glas)
        for l in (teil.geoms if hasattr(teil, "geoms") else [teil]):
            if l.geom_type == "LineString" and len(l.coords) > 1:
                d += "M" + "L".join(f"{n(a)} {n(b)}" for a, b in l.simplify(.02).coords)
    return k(12, 12, 10.6, rand) + k(12, 12, 8.9, TIEF) + s(d, farbe, w)

def duese(x=12, y=12, g=1.0, farbe=WEISS, spitze=LAGUNE):
    return t(f("M-4 -6.5H4Q5 -6.5 5 -5.5V-.6H-5V-5.5Q-5 -6.5 -4 -6.5Z", farbe) + f("M-4.2 1H4.2L1.5 5.4H-1.5Z", spitze), x, y, g)

def spule(farbe=LAGUNE, tau=WEISS):
    """Filament als aufgeschossenes Tau mit losem Ende."""
    return (f("M5 3.2H7.4V20.8H5Q3.4 20.8 3.4 19.2V4.8Q3.4 3.2 5 3.2Z", tau) + f("M14.6 3.2H17Q18.6 3.2 18.6 4.8V19.2Q18.6 20.8 17 20.8H14.6Z", tau)
            + q(8.3, 5.6, 5.4, 12.8, .6, farbe) + s("M8.4 9.4L13.6 7.6M8.4 13L13.6 11.2M8.4 16.6L13.6 14.8", TIEF, 1.2)
            + s("M19.4 15.6C21.8 15.6 21.6 18 21.4 20.8", farbe, 1.9))

def wuerfel(a=GISCHT, b=WAL, c=WELLE):
    return (f("M12 2.4L20.4 7L12 11.6L3.6 7Z", a, f' stroke="{a}" stroke-width="1" stroke-linejoin="round"')
            + f("M3.2 8.6L11.2 13V21.6L3.2 17.2Z", b, f' stroke="{b}" stroke-width="1" stroke-linejoin="round"')
            + f("M20.8 8.6L12.8 13V21.6L20.8 17.2Z", c, f' stroke="{c}" stroke-width="1" stroke-linejoin="round"'))

def koralle(farbe=KORALLE):
    return s("M12 21V12M12 15.5C7.5 15.5 6.4 13 6.4 8.6M6.6 11.6C4.4 11.4 3.4 10 3.4 7.6M12 13C16.4 13 17.6 10.6 17.6 6.4M17.4 9.8C19.8 9.6 20.6 8 20.6 5.8M12 12V4", farbe, 2.5)

def pier(farbe=WEISS, wasserfarbe=LAGUNE):
    """Steg auf Pfaehlen: Stuetzen."""
    return q(2.5, 4, 19, 3.8, 1.4, farbe) + s("M6 8.5V18M12 8.5V18M18 8.5V18", farbe, 2.4) + welle(19.6, wasserfarbe, 2.2, 2.6, 21.4, 1.1)

def leuchtturm():
    return f("M9 8.4H15L17 21H7Z", WEISS) + f("M8.5 11.6H15.5L16 14.9H8Z", KORALLE) + f("M7.5 17.9H16.5L17 21H7Z", KORALLE) + q(8.6, 4, 6.8, 3.6, .8, SAND) + f("M8 3.8L12 1.2L16 3.8Z", KORALLE) + s("M5.6 5H3M5.8 7.4L3.6 8.8M18.4 5H21M18.2 7.4L20.4 8.8", SAND, 1.6)

def rettungsring():
    z = ring(12, 12, 7.4, WEISS, 5)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        pts = [(12 + 7.4 * math.cos(a + v), 12 + 7.4 * math.sin(a + v)) for v in (-.33, 0, .33)]
        z += f'<path d="M{n(pts[0][0])} {n(pts[0][1])}A7.4 7.4 0 0 1 {n(pts[2][0])} {n(pts[2][1])}" fill="none" stroke="{KORALLE}" stroke-width="5"/>'
    return z

def kompass(): return ring(12, 12, 9.2, WEISS, 2.3) + f("M16.6 7.4L13.6 13.6L10.4 10.4Z", KORALLE) + f("M7.4 16.6L13.6 13.6L10.4 10.4Z", LAGUNE) + k(12, 12, 1.1, NACHT)
def lupe(z=""): return ring(10.2, 10.2, 6.6, WEISS, 2.5) + s("M15.4 15.4L20.6 20.6", LAGUNE, 3) + (s(z, LAGUNE, 2) if z else s("M7 10.4Q8.2 8.6 10.2 8.2", GISCHT, 1.3))
def thermo(farbe=KORALLE): return f("M8.4 5.2A3.2 3.2 0 0 1 14.8 5.2V12.6A5.3 5.3 0 1 1 8.4 12.6Z", WEISS) + k(11.6, 16.8, 3.2, farbe) + s("M11.6 15V7.4", farbe, 2) + s("M18 6H20.6M18 10H19.8M18 14H20.6", LAGUNE, 1.9)
def druckerz(innen=""): return f("M5 2.6H19Q21.4 2.6 21.4 5V19Q21.4 21.4 19 21.4H5Q2.6 21.4 2.6 19V5Q2.6 2.6 5 2.6Z", WEISS) + q(5, 5, 14, 13.6, 1.6, TIEF) + (innen or t(duese(0, 0, .5, WEISS, LAGUNE), 12, 8.6) + welle(15.4, LAGUNE, 2, 6.6, 17.4, 1, 2))
def uhr(): return k(12, 12, 9.8, WEISS) + k(12, 12, 7.5, TIEF) + s("M12 7.4V12L15.2 14", LAGUNE, 2.2)
def waage(): return fisch(12, 5.2, .95, KORALLE) + q(4, 8.6, 16, 2.4, 1.2, WEISS) + f("M6.5 12.2H17.5L19.6 20Q20 21.6 18.4 21.6H5.6Q4 21.6 4.4 20Z", WEISS) + k(12, 16.8, 2.9, TIEF) + s("M12 16.8L13.4 15.2", LAGUNE, 1.4)
def tacho(zeiger="M12 14.4L16.4 9.2"): return f("M12 4A9.8 9.8 0 0 1 21.8 13.8Q21.8 16.6 20.4 19H3.6Q2.2 16.6 2.2 13.8A9.8 9.8 0 0 1 12 4Z", WEISS) + f("M12 6.5A7.3 7.3 0 0 1 19.3 13.8Q19.3 15.4 18.8 16.6H5.2Q4.7 15.4 4.7 13.8A7.3 7.3 0 0 1 12 6.5Z", TIEF) + s(zeiger, KORALLE, 2.3) + k(12, 14.4, 1.9, LAGUNE)
def diskette(): return f("M4.8 3H16.4L21 7.6V19.2Q21 21 19.2 21H4.8Q3 21 3 19.2V4.8Q3 3 4.8 3Z", WEISS) + q(7, 3, 8, 5.4, .8, WAL) + q(12, 4, 1.8, 3.2, .5, WEISS) + q(6, 12, 12, 9, 1, TIEF) + welle(16.6, LAGUNE, 1.9, 7.4, 16.6, 1, 2)
def tonne(farbe=WEISS): return q(3.6, 4.6, 16.8, 2.8, 1.4, farbe) + q(9, 2, 6, 3.4, 1.2, farbe) + f("M5.4 8.8H18.6L17.5 20Q17.3 21.8 15.6 21.8H8.4Q6.7 21.8 6.5 20Z", farbe) + s("M9.6 12L10 18.4M14.4 12L14 18.4", TIEF, 1.8)
def stift(): return f("M15.8 3.2Q17 2 18.2 3.2L20.8 5.8Q22 7 20.8 8.2L19.4 9.6L14.4 4.6Z", LAGUNE) + f("M13 6L18 11L8.4 20.6L3.4 21.4Q2.4 21.6 2.6 20.6L3.4 15.6Z", WEISS)
def zettel(innen): return f("M6 2.4H14.6L20.2 8V19.6Q20.2 21.6 18.2 21.6H6Q4 21.6 4 19.6V4.4Q4 2.4 6 2.4Z", WEISS) + f("M14.6 2.4L20.2 8H16.2Q14.6 8 14.6 6.4Z", WAL) + innen
def ordner(innen="", a=WAL, b=WEISS): return f("M4.4 4H9.4L11.8 6.6H19Q20.8 6.6 20.8 8.4V12H2.6V5.8Q2.6 4 4.4 4Z", a) + f("M3.6 9.8H20.4Q22.4 9.8 22 11.6L20.6 18.6Q20.2 20.4 18.4 20.4H5.6Q3.8 20.4 3.4 18.6L2 11.6Q1.6 9.8 3.6 9.8Z", b) + innen
def regler(): return s("M3 7H21M3 17H21", WEISS, 2.3) + k(8.4, 7, 4, NACHT) + k(8.4, 7, 2.9, LAGUNE) + k(15.6, 17, 4, NACHT) + k(15.6, 17, 2.9, KORALLE)
def schloss(offen=False, farbe=WEISS): return s("M7.6 11V7.4A4.4 4.4 0 0 1 " + ("15.8 5.6" if offen else "16.4 7.4V11"), GISCHT, 2.4) + q(4.2, 10.2, 15.6, 11.4, 2.6, farbe) + k(12, 15, 1.9, TIEF) + s("M12 15.4V18", TIEF, 1.9)
def auge(zu=False):
    if zu: return s("M2.8 9.4Q7 15 12 15T21.2 9.4M6.4 13.4L4.8 16M12 15.2V18.4M17.6 13.4L19.2 16", GISCHT, 2.1)
    return f("M1.8 12Q6.4 4.8 12 4.8T22.2 12Q17.6 19.2 12 19.2T1.8 12Z", WEISS) + k(12, 12, 4.5, WAL) + k(12, 12, 2.1, NACHT) + k(13.6, 10.4, 1, WEISS)
def scheibe(zeichen, farbe=WAL, strich=WEISS, w=2.5): return k(12, 12, 10, farbe) + s(zeichen, strich, w)
def dreieck(farbe=KORALLE): return f'<path d="M12 4L21 19.4H3Z" fill="{farbe}" stroke="{farbe}" stroke-width="3.4" stroke-linejoin="round"/>' + s("M12 9.2V13.4", NACHT, 2.5) + k(12, 17, 1.45, NACHT)
def block(d): return f'<path d="{d}" fill="{WEISS}"/>'
def linien(breiten, seite=0, farbe=WEISS):
    z = ""
    for i, b in enumerate(breiten):
        x = {0: 3, 1: 12 - b / 2, 2: 21 - b}[seite]; z += s(f"M{n(x)} {n(5 + i * 4.7)}H{n(x + b)}", LAGUNE if i % 2 else farbe, 2.5)
    return z
def netzsignal(stufe, punkt=LAGUNE):
    z = k(12, 19, 2.2, punkt)
    for i, d in enumerate(("M8.2 14.6Q12 11.4 15.8 14.6", "M5.2 10.9Q12 5.2 18.8 10.9", "M2.2 7.2Q12 -1 21.8 7.2")): z += s(d, WEISS if i < stufe else AUS, 2.4)
    return z
def rahmen(inhalt, grund=MEER, rand=None): return q(1, 1, 22, 22, 5.5, grund) + (qr(1.7, 1.7, 20.6, 20.6, 4.9, rand, 1.3) if rand else "") + mitte(inhalt, .68)
def knopf(inhalt, grund=MEER, rand=WELLE): return k(12, 12, 11.6, grund) + ring(12, 12, 11, rand, 1.2) + mitte(inhalt, .6)
def kreuz(farbe=WEISS, w=2.6): return s("M5.6 5.6L18.4 18.4M18.4 5.6L5.6 18.4", farbe, w)
def haken(farbe=WEISS, w=3): return s("M4.6 12.6L9.8 17.8L19.4 6.8", farbe, w)
def winkel(richtung, farbe=WEISS, w=2.8):
    return s({"r": "M8.6 4.6L16 12L8.6 19.4", "l": "M15.4 4.6L8 12L15.4 19.4", "u": "M4.6 8.4L12 15.8L19.4 8.4", "o": "M4.6 15.6L12 8.2L19.4 15.6"}[richtung], farbe, w)
def doppelwinkel(richtung, farbe=WEISS):
    return s({"u": "M5 4.8L12 11L19 4.8M5 12.8L12 19L19 12.8", "o": "M5 11.2L12 5L19 11.2M5 19.2L12 13L19 19.2", "h": "M9 5.6L3 12L9 18.4M15 5.6L21 12L15 18.4"}[richtung], farbe, 2.5)
def strudel(links=True, farbe=WEISS, spitze=LAGUNE):
    """Brechende Welle als Pfeil: rueckgaengig und wiederholen."""
    z = s("M5.2 9.6C7.4 5.6 11.8 4.2 15.4 5.6C20 7.4 21.4 12.4 19.2 16C17 19.6 12.2 20.4 9 18.2", farbe, 2.8) + f("M2.8 3.8L3.6 12.2L11 9.6Z", spitze, f' stroke="{spitze}" stroke-width="1.2" stroke-linejoin="round"')
    return z if links else spiegel(z)
def kreislauf(farbe=WEISS, akzent=LAGUNE): return s("M4 11A8.2 8.2 0 0 1 18.4 7", farbe, 2.6) + f("M20.8 3.2V10.2H13.8Z", farbe) + s("M20 13A8.2 8.2 0 0 1 5.6 17", akzent, 2.6) + f("M3.2 20.8V13.8H10.2Z", akzent)
def wand(innen): return q(2.6, 2.6, 18.8, 18.8, 4, WEISS) + q(5.4, 5.4, 13.2, 13.2, 2.2, TIEF) + innen
def dusenlinie(unten): return t(duese(0, 0, .8), 12, 7.6) + unten
def kette(): return s("M9.6 14.4L14.4 9.6", LAGUNE, 2.4) + s("M11 7.4L13.4 5A4 4 0 0 1 19 10.6L16.6 13M13 16.6L10.6 19A4 4 0 0 1 5 13.4L7.4 11", WEISS, 2.5)
def buchstaben(d): return s(d, WEISS, 2.8)


# --- Fuellmuster im Bullauge -----------------------------------------------------------------------------------
def schar(grad, abstand, versatz=0.0):
    a = math.radians(grad); r = []; i = -6
    while i <= 6:
        o = i * abstand + versatz; x, y = 12 - o * math.sin(a), 12 + o * math.cos(a)
        r.append([(x - 14 * math.cos(a), y - 14 * math.sin(a)), (x + 14 * math.cos(a), y + 14 * math.sin(a))]); i += 1
    return r
def wellenschar(grad, abstand, hub, laenge, gegen=False):
    a = math.radians(grad); r = []
    for i in range(-5, 6):
        p = []
        for j in range(-56, 57):
            u = j / 4; v = i * abstand + hub * math.sin(u * 2 * math.pi / laenge) * (-1 if gegen and i % 2 else 1)
            p.append((12 + u * math.cos(a) - v * math.sin(a), 12 + u * math.sin(a) + v * math.cos(a)))
        r.append(p)
    return r
def waben(g=3.3):
    r = []
    for i in range(-4, 5):
        for j in range(-4, 5):
            x = 12 + i * g * 1.732 + (j % 2) * g * .866; y = 12 + j * g * 1.5
            e = [(x + g * math.cos(math.radians(60 * m + 30)), y + g * math.sin(math.radians(60 * m + 30))) for m in range(4)]
            r.append(e)
    return r
def kreise(radien): return [[(12 + r * math.cos(i * math.pi / 32), 12 + r * math.sin(i * math.pi / 32)) for i in range(65)] for r in radien]
def spirale(steig, ende=8.4, eckig=False):
    p = []; w = 0.0
    while steig * w / (2 * math.pi) < ende:
        r = steig * w / (2 * math.pi)
        if eckig: m = max(abs(math.cos(w)), abs(math.sin(w))); r /= m
        p.append((12 + r * math.cos(w), 12 + r * math.sin(w))); w += .05
    return [p]
def hilbert(o=2, g=15.5):
    def h(x, y, xi, xj, yi, yj, m):
        if m <= 0: return [(x + (xi + yi) / 2, y + (xj + yj) / 2)]
        return (h(x, y, yi / 2, yj / 2, xi / 2, xj / 2, m - 1) + h(x + xi / 2, y + xj / 2, xi / 2, xj / 2, yi / 2, yj / 2, m - 1)
                + h(x + xi / 2 + yi / 2, y + xj / 2 + yj / 2, xi / 2, xj / 2, yi / 2, yj / 2, m - 1) + h(x + xi / 2 + yi, y + xj / 2 + yj, -yi / 2, -yj / 2, -xi / 2, -xj / 2, m - 1))
    return [h(12 - g / 2, 12 - g / 2, g, 0, 0, g, o)]
def stern8():
    r = []
    for g in (3.4, 7.6): r.append([(12 + (g if i % 2 == 0 else g * .62) * math.cos(i * math.pi / 8), 12 + (g if i % 2 == 0 else g * .62) * math.sin(i * math.pi / 8)) for i in range(17)])
    return r
MUSTER = {
    "rectilinear": schar(45, 4.2) + schar(-45, 8.4), "rectilinear-grid": schar(45, 5) + schar(-45, 5), "alignedrectilinear": schar(45, 3.4), "monotonic": schar(-45, 3.4),
    "monotonicline": schar(-45, 2.9), "line": schar(70, 4.6) + schar(20, 9), "zigzag": [[(2 + i * 2.9, 4 if i % 2 else 20) for i in range(8)]], "crosszag": [[(3, 2 + i * 3.3) if i % 2 else (21, 2 + i * 3.3) for i in range(7)]] + schar(90, 30),
    "lockedzag": kreise([6.2]) + [[(8 + i * 2, 8.4 if i % 2 else 15.6) for i in range(5)]], "rectilinear_interlaced": schar(0, 4.2) + schar(90, 4.2),
    "grid": schar(0, 4.4) + schar(90, 4.4), "triangles": schar(0, 6.4) + schar(60, 6.4) + schar(-60, 6.4), "tri-hexagon": schar(0, 7, 3.5) + schar(60, 7) + schar(-60, 7),
    "cubic": schar(0, 7.4, 1.6) + schar(60, 7.4, 1.6) + schar(-60, 7.4, 1.6), "adaptivecubic": schar(0, 9, 2.4) + schar(60, 9) + schar(-60, 9), "supportcubic": schar(0, 11, 3.4) + schar(60, 11, 3.4) + schar(-60, 11, 3.4),
    "quartercubic": schar(45, 5.4, 1.2) + schar(-45, 5.4, 1.2) + schar(90, 8), "honeycomb": waben(3.9), "3dhoneycomb": waben(5.4) + kreise([2]), "lateral-honeycomb": [[(x*1.25-3, y*.8+2.4) for x, y in w] for w in waben(4)], "lateral-lattice": schar(40, 6.4) + schar(-40, 6.4),
    "gyroid": wellenschar(0, 3.8, 1.6, 9), "tpmsd": wellenschar(45, 4.2, 1.7, 8), "tpmsfk": wellenschar(0, 4.6, 2, 9, True), "crosshatch": wellenschar(90, 3.8, .9, 6) , "concentric": kreise([1.6, 4.6, 7.4]),
    "hilbertcurve": hilbert(), "archimedeanchords": spirale(3.2), "octagramspiral": stern8(), "spiralinset": spirale(3.4, 8.4, True), "hollow": [],
    "infill": wellenschar(45, 3.8, .9, 7),
}
KORALLENFUELLUNG = [[(12, 20), (12, 12), (7, 8), (6, 4)], [(12, 14), (16.5, 9.5), (17, 4.5)], [(8.4, 9.2), (4, 11)], [(15, 11), (20, 12.4)], [(12, 12), (12, 5)], [(12, 17), (16.5, 16)], [(12, 18), (7.4, 15.6)]]


# --- Zeichen ---------------------------------------------------------------------------------------------------
Z = {}
def z(namen, inhalt):
    for name in namen.split(): Z[name] = inhalt

for name, m in MUSTER.items(): z("param_" + name, bullauge(m))
z("param_lightning", bullauge(KORALLENFUELLUNG, KORALLE, 1.9))

# Kopfleiste, Reiter, Seitenleiste
HAUS = f("M12 2.2Q12.9 2.2 13.6 2.9L21.6 10.4Q22.6 11.6 21 11.8H19.8V19.4Q19.8 21.6 17.6 21.6H6.4Q4.2 21.6 4.2 19.4V11.8H3Q1.4 11.6 2.4 10.4L10.4 2.9Q11.1 2.2 12 2.2Z", WEISS) + k(12, 11.4, 2.5, WAL) + wasser(16.6, LAGUNE, 21.6, 4.2, 19.8)
z("tab_home tab_home_active", HAUS)
z("tab_3d", t(wuerfel(WEISS, GISCHT, WAL), 2.4, 0, .8) + wasser(17, LAGUNE, 22.4, 1.6, 22.4))
z("tab_design", t(wuerfel(WEISS, GISCHT, WAL), 0, 2.4, .88) + t(stift(), 11.4, 0, .54))
z("tab_preview process one_layer_off global_map_mode_tag", f("M12 2.2L21.4 7L12 11.8L2.6 7Z", WEISS, f' stroke="{WEISS}" stroke-width="1.4" stroke-linejoin="round"') + welle(14.4, LAGUNE, 2.6, 2.6, 21.4, 1.5, 2) + welle(19.6, WAL, 2.6, 2.6, 21.4, 1.5, 2))
z("process", steuerrad())
z("one_layer_on", f("M12 2.2L21.4 7L12 11.8L2.6 7Z", LAGUNE, f' stroke="{LAGUNE}" stroke-width="1.4" stroke-linejoin="round"') + welle(14.4, AUS, 2.6, 2.6, 21.4, 1.5, 2) + welle(19.6, AUS, 2.6, 2.6, 21.4, 1.5, 2))
z("tab_monitor printer monitor_printer monitor_tasklist_print monitor_item_print machine_obejct_type monitor_none_printer", druckerz())
z("tab_multi", t(druckerz(), 6, 0, .74) + t(k(0, 0, 0), 0, 0) + t(q(0, 0, 24, 24, 5, NACHT) + druckerz(), 0, 6, .74))
z("tab_auxiliary table param_information custom-gcode_object-info", q(3.4, 3.6, 17.2, 18, 2.8, WEISS) + q(8, 1.6, 8, 4.4, 1.6, LAGUNE) + t(anker(0, 0, .58, TIEF, 2.9), 12, 14))
z("param_information custom-gcode_object-info", zettel(k(8, 12, 1.3, KORALLE) + k(8, 16.8, 1.3, LAGUNE) + s("M11.4 12H16.4M11.4 16.8H16.4", TIEF, 2)))
z("tab_calibration calib_sf custom-gcode_measure param_precision", kompass())
z("tab_presets settings cog param_settings menu_edit_preset camera_setting set_separate_obj custom-gcode_setting_override advanced_option4", regler())
z("filament menu_filament spool custom-gcode_filament param_filament_for_features", spule())
z("add_filament", spule() + marke("plus")); z("delete_filament", spule() + marke("minus")); z("delete_all_filaments", spule() + marke("kreuz"))
z("param_multi_material custom-gcode_multi_material", t(spule(LAGUNE), 8, 0, .66) + t(spule(KORALLE), 0, 8, .66))
z("param_support_filament", t(spule(KORALLE), 0, 0, .74) + t(pier(), 11, 11.6, .54))
z("topbar_file", zettel(welle(13, WAL, 2, 7, 17, 1, 2) + welle(17, LAGUNE, 2, 7, 17, 1, 2)))
z("topbar_dropdown", s("M4 6H20M4 12H20M4 18H14", WEISS, 2.6) + k(19, 18, 1.9, LAGUNE))
z("topbar_save save menu_save design_export", diskette())
z("topbar_undo undo menu_undo undo_toolbar toolbar_reset revert_btn lock_normal_sys texture_displacement_uv_clear_edits", strudel())
z("undo undo_toolbar toolbar_reset revert_btn", strudel(True, KORALLE, WEISS)); z("reset_gray", strudel(True, GISCHT, GISCHT))
z("toolbar_reset_zero", strudel(True, KORALLE, WEISS) + k(13, 12.6, 2.4, WEISS))
z("topbar_redo menu_redo", strudel(False))
z("topbar_account machine_object_owner", k(12, 7.4, 4.9, WEISS) + f("M2.8 21.6Q3.4 13.8 12 13.8T21.2 21.6Z", LAGUNE))
z("topbar_open menu_open open_project folder-closed folder-closed-active folder-closed-hover", ordner(welle(15.2, WAL, 2, 6.4, 17.6, 1, 2)))
z("topbar_store", f("M4.4 3H19.6L22 9Q21.6 12 18.6 12T15.3 10.2Q14.6 12 12 12T8.7 10.2Q8.2 12 5.4 12T2 9Z", KORALLE) + f("M4 13.4Q7 13.8 8.7 12.6Q12 14.6 15.3 12.6Q17 13.8 20 13.4V20Q20 21.6 18.4 21.6H5.6Q4 21.6 4 20Z", WEISS) + q(9.6, 15.6, 4.8, 6, 1, TIEF))
z("topbar_close cross menu_cut_ block_notification_close plate_close im_text_search_close design_close cross_focus_large cross_focus", kreuz())
z("topbar_min", s("M5 12H19", WEISS, 2.4)); z("topbar_max", qr(5, 5, 14, 14, 3, WEISS, 2.2)); z("topbar_win", qr(3.6, 8, 12.4, 12.4, 2.6, WEISS, 2.1) + s("M8.6 4.4H17.6Q19.8 4.4 19.8 6.6V15.6", GISCHT, 2.1))
z("collapse", doppelwinkel("h")); z("collapse_btn im_unfold monitir_err_open link_more_error_open notification_collapse", doppelwinkel("u")); z("expand_btn im_fold monitir_err_close link_more_error_close notification_expand", doppelwinkel("o"))
z("compare", t(s("M4 20L8 8L12 20M5.4 16H10.6", WEISS, 2.8), 0, -5, .84) + t(s("M4 8V20H8.6A3 3 0 0 0 8.6 14H4H8A3 3 0 0 0 8 8Z", WEISS, 2.8), 13, 6, .8) + pfeil(13.4, 5, 20, 5, LAGUNE, 2, 2.6) + pfeil(10.6, 19.4, 4, 19.4, KORALLE, 2, 2.6))
z("advanced param_special param_advanced custom-gcode_advanced", seestern())
z("param_special", seestern(12, 12, 1, SAND, NACHT))
z("search browse im_text_search design_zoom printer_host_browser", lupe()); z("canvas_zoom", knopf(lupe())); z("canvas_zoom_in", lupe("M7.4 10.2H13M10.2 7.4V13")); z("canvas_zoom_out", lupe("M7.4 10.2H13"))
z("edit edit_button edit_12px rename_edit design_edit design_sketch plate_name_edit", stift())
z("drop_down drop_down2 filament_load_expand advanced_option2 node_dot", winkel("u")); z("sidebutton_dropdown", winkel("u", WEISS)); z("filament_load_fold monitor_arrow hms_arrow next_item_ advanced_option1 advanced_option3 notification_arrow_right", winkel("r"))
z("notification_arrow_left assemble_return mall_control_back", winkel("l")); z("mall_control_forward monitor_none_arrow", winkel("r"))

# Werkzeugleiste
WUERFEL_KLEIN = t(wuerfel(WEISS, GISCHT, WAL), 0, 0, .88)
z("toolbar_open", WUERFEL_KLEIN + marke("plus"))
PLATTE = f("M6.2 4H17.8L21.6 18.6Q21.8 20.4 20 20.4H4Q2.2 20.4 2.4 18.6Z", WEISS) + s("M5 9.4H19M3.8 14.8H20.2M12 4.6V19.8M8.9 4.6L7 19.8M15.1 4.6L17 19.8", WAL, 1.5)
z("toolbar_add_plate", PLATTE + marke("plus")); z("toolbar_add_plate_bodies", PLATTE + t(wuerfel(KORALLE, SAND, KORALLE), 1, 1, .5) + marke("plus"))
z("toolbar_orient plate_orient", f("M12 1.8L19.6 9.4L12 17L4.4 9.4Z", WEISS, f' stroke="{WEISS}" stroke-width="1.4" stroke-linejoin="round"') + s("M9.6 12L12 6.4L14.4 12M10.4 10.2H13.6", WAL, 1.8) + welle(20.8, LAGUNE, 2.2, 3, 21, 1, 3))
z("toolbar_arrange plate_arrange", q(2.6, 2.6, 8.6, 11.4, 2.4, WEISS) + q(13, 2.6, 8.4, 6, 2.4, LAGUNE) + q(13, 10.4, 8.4, 11, 2.4, WAL) + q(2.6, 15.8, 8.6, 5.6, 2.4, KORALLE))
z("toolbar_move texture_displacement_adjust design_move", q(8.8, 8.8, 6.4, 6.4, 1.8, WEISS) + pfeil(12, 6.6, 12, 1.8, LAGUNE, 2.1, 2.8) + pfeil(12, 17.4, 12, 22.2, LAGUNE, 2.1, 2.8) + pfeil(6.6, 12, 1.8, 12, LAGUNE, 2.1, 2.8) + pfeil(17.4, 12, 22.2, 12, LAGUNE, 2.1, 2.8))
z("toolbar_rotate design_rotate", s("M19.6 8A8.8 8.8 0 1 0 20.8 13", LAGUNE, 2.4) + f("M22 2.8L21.6 10.4L14.8 7.4Z", LAGUNE) + q(8.4, 8.6, 7, 7, 1.8, WEISS))
z("toolbar_scale design_scale", q(3, 11, 10, 10, 2.2, WEISS) + s("M3.4 7.4V5.4Q3.4 3 5.8 3H7.8M11 3H13.4M21 10.4V13M21 16.2V18.2Q21 20.6 18.6 20.6H16.6", GISCHT, 1.9) + pfeil(13.6, 10.4, 20.4, 3.6, LAGUNE, 2.4, 3.6))
z("toolbar_flatten toolbar_face design_plane", t(f("M0 -7L8.6 0L0 7L-8.6 0Z", WEISS), 13, 8.4, .96, -14) + pfeil(5, 9.6, 5, 17, LAGUNE, 2.1, 2.8) + q(2.4, 19, 19.2, 2.8, 1.4, WAL))
z("toolbar_cut cut_ menu_cut design_cut design_trim", q(4.4, 2.6, 15.2, 7, 2, WEISS) + q(4.4, 14.4, 15.2, 7, 2, WAL) + s("M1.8 12H4.4M7.4 12H10.2M13.8 12H16.6M19.6 12H22.2", KORALLE, 2.2))
z("menu_cut design_trim", s("M7.8 15.6L17.6 3.4M16.2 15.6L6.4 3.4", WEISS, 2.5) + ring(6.4, 18, 2.7, LAGUNE, 2.2) + ring(17.6, 18, 2.7, LAGUNE, 2.2))
z("cut_connectors", q(3, 3.4, 18, 7.4, 2, WEISS) + q(3, 15, 18, 6, 2, WAL) + q(8.6, 9, 6.8, 7.6, 1.6, KORALLE))
z("toolbar_meshboolean design_boolean", k(8.8, 9.4, 6.8, WEISS) + k(15.2, 14.6, 6.8, WAL) + f("M14.9 7.8A6.8 6.8 0 0 1 9.1 16.2A6.8 6.8 0 0 1 14.9 7.8Z", KORALLE))
z("toolbar_support objlist_support_painting", pier() + marke("pinsel")); z("support param_support menu_support_enforcer custom-gcode_support", pier())
z("menu_support_blocker", pier() + marke("kreuz")); z("param_support_tree", koralle() + welle(21.4, LAGUNE, 1.9, 3, 21, .8))
GRAETE = s("M12 7.4V17.4M8 9.6L12 8.6L16 9.6M7 13L12 12L17 13M8.4 16.2L12 15.4L15.6 16.2", WEISS, 2) + f("M12 1.6Q16 3 15.6 7Q12 8.8 8.4 7Q8 3 12 1.6Z", WEISS) + k(10.8, 4.8, .9, NACHT) + f("M12 17L16 22.2Q12 20.4 8 22.2Z", LAGUNE)
z("param_seam menu_precise_seam_center menu_precise_seam_neutral menu_precise_seam_type texture_displacement_uv_seam", GRAETE)
z("toolbar_seam objlist_seam_painting", GRAETE + marke("pinsel")); z("menu_precise_seam_add menu_precise_seam_enforced", GRAETE + marke("plus")); z("menu_precise_seam_blocked", GRAETE + marke("kreuz"))
z("menu_precise_seam_left", t(GRAETE, 4) + winkel("l", LAGUNE, 2.4).replace("M15.4 4.6L8 12L15.4 19.4", "M7 7L2.6 12L7 17")); z("menu_precise_seam_right", t(GRAETE, -4) + s("M17 7L21.4 12L17 17", LAGUNE, 2.4))
IGEL = "".join(s(f"M{n(12 + 5 * math.cos(a))} {n(12 + 5 * math.sin(a))}L{n(12 + (9.8 if i % 2 else 7.9) * math.cos(a))} {n(12 + (9.8 if i % 2 else 7.9) * math.sin(a))}", WEISS, 1.9) for i, a in enumerate(j * math.pi / 8 for j in range(16))) + k(12, 12, 5.6, KORALLE) + k(10.2, 10.4, 1.1, WEISS)
z("toolbar_fuzzy_skin_paint objlist_fuzzy_skin_paint", IGEL + marke("pinsel", WEISS)); z("fuzzy_skin menu_fuzzy_skin", IGEL)
z("toolbar_measure design_dimension", f("M3 2.6H21V6H8.6V10.4L7 12.2H3Z", WEISS) + f("M3 21.4V13.6H7L8.6 15.4V18H13V21.4Z", WEISS) + s("M11.4 6V8.4M14.6 6V9.2M17.8 6V8.4", GISCHT, 1.7) + fisch(16, 14, .95, KORALLE))
z("toolbar_text menu_obj_text design_text", s("M4.4 7V4.2H19.6V7M12 4.2V14.6", WEISS, 3.2) + welle(19.6, LAGUNE, 2.4, 3.4, 20.6, 1.4, 2))
for a, b in (("modifier", "stern"), ("negative", "minus"), ("part", "plus")):
    z("add_text_" + a, s("M4.4 7V4.2H19.6V7M12 4.2V18.6", WEISS, 3.2) + marke(b)); z("svg_" + a, s("M5 19C5 10 10 5 19 5", WEISS, 2.6) + k(5, 19, 2.6, LAGUNE) + k(19, 5, 2.6, LAGUNE) + marke(b))
    z("menu_add_" + a, WUERFEL_KLEIN + marke(b))
z("menu_obj_svg design_svg", s("M5 19C5 10 10 5 19 5", WEISS, 2.6) + k(5, 19, 2.8, LAGUNE) + k(19, 5, 2.8, LAGUNE) + s("M5 19H12M19 5V12", WAL, 1.8))
z("toolbar_brimears", k(5.6, 5.6, 4.4, LAGUNE) + k(18.4, 5.6, 4.4, LAGUNE) + k(5.6, 18.4, 4.4, LAGUNE) + k(18.4, 18.4, 4.4, LAGUNE) + q(4.8, 4.8, 14.4, 14.4, 2.4, NACHT) + q(6, 6, 12, 12, 2, WEISS) + t(anker(0, 0, .44, TIEF, 3.2), 12, 12))
z("toolbar_variable_layer_height height_range obj_variable_layer_height", welle(4.2, WEISS, 1.5, 3, 21, .8) + welle(8, WEISS, 2.1, 3, 21, .9) + welle(12.8, LAGUNE, 3, 3, 21, 1) + welle(18.8, WAL, 4.4, 3.6, 20.4, 1))
z("toolbar_settings toolbar_assemble toolbar_assembly", f("M3 9.4V5Q3 3 5 3H9.2Q8 7.6 12 7.6T14.8 3H19Q21 3 21 5V9.2Q16.4 8 16.4 12T21 14.8V19Q21 21 19 21H5Q3 21 3 19V14.8Q7.6 16 7.6 12T3 9.4Z", WEISS) + k(12, 13.8, 2.4, LAGUNE))
z("toolbar_texture_displacement texture_displacement_real_preview", f("M12 2C17.6 3.4 21.6 9 21.6 16.6H2.4C2.4 9 6.4 3.4 12 2Z", WEISS) + s("M12 4.6V16M7.8 6.8L6.6 16M16.2 6.8L17.4 16", KORALLE, 1.7) + q(8.6, 17.6, 6.8, 4, 1.6, KORALLE))
z("toolbar_big_brush texture_displacement_brush", s("M20 3.4L12.6 11.4", WEISS, 3.4) + f("M10.6 10.2Q5 10.6 5 15.4T2 20.6Q12.8 23 14 13.8Z", LAGUNE))
z("mmu_segmentation objlist_color_painting", f("M12 2.4A9.6 9.6 0 1 0 12 21.6Q14.4 21.6 14 19T16.4 16H19Q21.6 15.6 21.6 12Q21 3 12 2.4Z", WEISS) + k(7.4, 9, 1.8, KORALLE) + k(12.4, 6.4, 1.8, SAND) + k(17, 9.2, 1.8, LAGUNE) + k(6.8, 14.2, 1.8, WAL))
Z["color_palette"] = Z["mmu_segmentation"]; z("circle_paint", ring(12, 12, 8.6, WEISS, 2.5) + k(12, 12, 3, LAGUNE)); z("triangle_paint", f("M3.6 3.6V20.4H20.4Z", LAGUNE) + s("M3.6 3.6H20.4V20.4H3.6ZL20.4 20.4", WEISS, 2.2))
z("fill_paint", t(f("M-8 -3L2 -9L8.6 2L-1.4 8Z", WEISS) + s("M-3 -8.6Q-7 -12 -7 -5", GISCHT, 1.8), 12, 12.4, .9) + tropfen(4.8, 18.2, .85, LAGUNE)); z("gap_fill", bullauge([], LAGUNE) + f("M5 9L12 6L13 13Z", LAGUNE) + f("M14 8L19 12L14 18Z", KORALLE))
z("height_range_layer height_range_modifier", s("M3.6 3.4V20.6M2 5.6L3.6 3.4L5.2 5.6M2 18.4L3.6 20.6L5.2 18.4", LAGUNE, 1.8) + welle(6, WEISS, 2.4, 8.4, 21.4, 1, 2) + welle(12, WAL, 2.4, 8.4, 21.4, 1, 2) + welle(18, WEISS, 2.4, 8.4, 21.4, 1, 2))
z("split_objects menu_split_objects toolbar_split_objects", k(7, 7, 4.4, WEISS) + k(17, 7, 4.4, LAGUNE) + k(7, 17, 4.4, WAL) + k(17, 17, 4.4, KORALLE)); z("split_parts menu_split_parts", f("M11 2.6V11H2.6A8.6 8.6 0 0 1 11 2.6Z", WEISS) + f("M13 2.6A8.6 8.6 0 0 1 21.4 11H13Z", LAGUNE) + f("M2.6 13H11V21.4A8.6 8.6 0 0 1 2.6 13Z", WAL) + f("M13 13H21.4A8.6 8.6 0 0 1 13 21.4Z", KORALLE))
z("instance_add", k(12, 12, 9.6, WAL) + s("M12 7.4V16.6M7.4 12H16.6", WEISS, 2.7)); z("instance_remove", k(12, 12, 9.6, WAL) + s("M7.4 12H16.6", WEISS, 2.7))
z("toolbar_modifier", t(q(2.6, 2.6, 12.4, 12.4, 2.6, WEISS) + q(9, 9, 12.4, 12.4, 2.6, WAL) + q(9, 9, 6, 6, 1, KORALLE), 0, 0))
KUGEL = k(12, 12, 9.4, WAL) + f("M4 14.8A9.4 9.4 0 0 1 18 4.8Q12 5 8.6 8.6T4 14.8Z", GISCHT) + k(15.8, 8, 1.4, WEISS)
z("toolbar_modifier_sphere menu_obj_sphere", KUGEL); z("toolbar_modifier_cube menu_obj_cube", wuerfel(WEISS, GISCHT, WAL))
z("toolbar_modifier_cylinder menu_obj_cylinder", f("M4 5.6V18.6A8 3.2 0 0 0 20 18.6V5.6Z", WAL) + '<ellipse cx="12" cy="5.4" rx="8" ry="3.4" fill="#FFFFFF"/>' + s("M7.4 11V18", GISCHT, 2)); z("menu_obj_disc", f("M2.4 10.6V14.4A9.6 4.6 0 0 0 21.6 14.4V10.6Z", WAL) + '<ellipse cx="12" cy="10" rx="9.6" ry="4.6" fill="#FFFFFF"/>')
z("toolbar_modifier_cone menu_obj_cone", f("M12 2L20.6 17.6A8.6 3.8 0 0 1 3.4 17.6Z", WAL) + f("M12 2L9.4 21Q4 20.4 3.4 17.6Z", GISCHT)); z("menu_obj_torus", '<ellipse cx="12" cy="12" rx="10" ry="7.4" fill="#3D9BE9"/><ellipse cx="12" cy="10.8" rx="8.8" ry="5.4" fill="#BFE3FF"/><ellipse cx="12" cy="11.4" rx="3.6" ry="2" fill="#071E3A"/>')
z("toolbar_wiki notification_documentation link_wiki_img", f("M12 5.6Q8 3 2.4 4.2V18.6Q8 17.4 12 20.2Z", WEISS) + f("M12 5.6Q16 3 21.6 4.2V18.6Q16 17.4 12 20.2Z", LAGUNE)); z("toolbar_video_guide", q(2, 4, 20, 16, 4, WEISS) + f("M9.6 8V16L16.4 12Z", KORALLE)); z("toolbar_tooltip", q(2, 5, 20, 14, 3, WEISS) + s("M6 9H6.1M10 9H10.1M14 9H14.1M18 9H18.1M6 12.4H6.1M18 12.4H18.1M8.8 15.4H15.2", WAL, 2))
z("toolbar_arrow tips_arrow", pfeil(12, 20.4, 12, 3.6, KORALLE, 3, 6)); z("tips_arrow", pfeil(20.4, 12, 3.6, 12, KORALLE, 3, 6)); z("toolbar_double_directional_arrow", pfeil(7.6, 20, 7.6, 4, WEISS, 2.4, 4.4) + pfeil(16.4, 4, 16.4, 20, LAGUNE, 2.4, 4.4))

# Einstellungen (Seitenleiste)
z("param_layer_height", s("M4 3.4V20.6M2 6L4 3.4L6 6M2 18L4 20.6L6 18", LAGUNE, 2) + welle(4.6, WEISS, 2.6, 9, 21.6, 1, 2) + welle(9.6, GISCHT, 2.6, 9, 21.6, 1, 2) + welle(14.6, WAL, 2.6, 9, 21.6, 1, 2) + welle(19.6, WEISS, 2.6, 9, 21.6, 1, 2))
TAU = f("M3 8.6Q3 6.6 5 6.6H19Q21 6.6 21 8.6V15.4Q21 17.4 19 17.4H5Q3 17.4 3 15.4Z", WEISS)
z("param_line_width", q(7, 2.4, 10, 19.2, 3, WEISS) + s("M7.6 7.4L16.4 4.4M7.6 12.6L16.4 9.6M7.6 17.8L16.4 14.8", WAL, 2) + s("M4.4 9L1.8 12L4.4 15M19.6 9L22.2 12L19.6 15", LAGUNE, 2.2))
z("param_wall param_shell", q(2.4, 2.4, 19.2, 19.2, 5, WEISS) + q(5, 5, 14, 14, 3.4, TIEF) + q(6.8, 6.8, 10.4, 10.4, 2.6, LAGUNE) + q(9.2, 9.2, 5.6, 5.6, 1.4, TIEF)); z("param_shell", f("M12 20.6C5 20.6 2 15.4 2.4 11.4C3 6.2 7.2 3 12 3S21 6.2 21.6 11.4C22 15.4 19 20.6 12 20.6Z", WEISS) + s("M12 20V6.4M12 20C8.6 16 7.2 12 7.4 7.6M12 20C15.4 16 16.6 12 16.6 7.6M12 20C7.6 18.6 5 16 4.2 12M12 20C16.4 18.6 19 16 19.8 12", KORALLE, 1.7))
z("param_wall_generator", s("M5 21V9.6A7 7 0 0 1 19 9.6V21", WEISS, 3) + s("M9.6 21V11A2.4 2.4 0 0 1 14.4 11V21", LAGUNE, 2.6)); z("param_wall_surface param_ironing", f("M2.4 16.6Q3.4 9.4 11 9.4H15.6L14.6 6H8.4V3.4H16.6L20.4 16.6Z", WEISS) + welle(20.4, LAGUNE, 2.4, 2.4, 21.6, 1))
z("param_wall_surface", wand(welle(9.4, LAGUNE, 2, 7, 17, 1, 2) + welle(14.6, LAGUNE, 2, 7, 17, 1, 2)))
z("param_bridge", s("M2.4 13.4Q12 1.6 21.6 13.4M7 9.4V14M12 7.6V14M17 9.4V14", GISCHT, 1.9) + q(1.8, 12.6, 20.4, 3, 1.3, WEISS) + welle(19.8, LAGUNE, 2.3, 2.4, 21.6, 1.1))
z("param_overhang", f("M2.6 3.4H21.4Q20 9.4 13.4 10.6Q9.4 11.6 9 21H2.6Z", WEISS) + welle(19.6, LAGUNE, 2.2, 11.6, 21.4, 1.1, 2)); z("param_overhang_speed", f("M2.6 3.4H21.4Q20 8 13 9.2Q8.8 10.4 8.6 21H2.6Z", WEISS) + t(tacho(), 10, 9.6, .54))
z("param_speed custom-gcode_speed monitor_speed", tacho()); z("param_speed_first", tacho("M12 14.4L7.4 9.6"))
z("param_travel_speed", f("M11.4 2.4V14H4.2Q7.6 9 11.4 2.4Z", WEISS) + f("M13.2 5.4V14H19Q17.4 9 13.2 5.4Z", LAGUNE) + f("M3 15.6H21L19 19.2Q18.4 20.2 17.2 20.2H6.8Q5.6 20.2 5 19.2Z", KORALLE) + welle(22, WAL, 1.5, 2.4, 21.6, .6))
z("param_acceleration", fisch(15, 12, 1.25, LAGUNE) + s("M2.2 7.4H8M1.8 12H6.2M2.2 16.6H8", WEISS, 2.2)); z("param_jerk", fisch(12, 7, 1.15, KORALLE) + s("M2.6 17.6L6.4 13.6L10 20L13.8 13.6L17.4 20L21.4 15", WEISS, 2.3)); z("param_junction_deviation", s("M4 3.6V13Q4 20 11 20H20.4", WEISS, 2.8) + s("M4 20H8", AUS, 2) + fisch(15, 9.4, 1, LAGUNE))
z("param_resonance_avoidance", s("M8 5Q4.4 12 8 19M4 3Q-.6 12 4 21M16 5Q19.6 12 16 19M20 3Q24.6 12 20 21", LAGUNE, 2) + k(12, 12, 3.2, WEISS))
z("param_retraction menu_hook", s("M14.6 7.6V15A4.9 4.9 0 0 1 4.8 15V12.2L8.4 15.4", WEISS, 2.6) + ring(14.6, 5, 2, WEISS, 2) + pfeil(20.2, 18, 20.2, 7, LAGUNE, 2.2, 3.2)); z("param_retraction_material_change", s("M12.6 7.6V15A4.3 4.3 0 0 1 4 15V12.2L7.2 15.2", WEISS, 2.5) + ring(12.6, 5, 2, WEISS, 2) + t(kreislauf(), 13.4, 12, .44)); z("retraction", s("M4 4L9.4 9.4M9.4 4.8V9.4H4.8M20 4L14.6 9.4M14.6 4.8V9.4H19.2M4 20L9.4 14.6M9.4 19.2V14.6H4.8M20 20L14.6 14.6M14.6 19.2V14.6H19.2", WEISS, 2.2))
z("param_cooling param_cooling_fan monitor_fan monitor_fan_on fan_icon fan_dash_bk custom-gcode_cooling_fan", schraube()); z("monitor_fan_off", schraube(farbe=AUS, nabe=GISCHT)); z("fan_dash_bk", ring(12, 12, 9.4, WELLE, 2))
z("param_cooling_part_fan", schraube(12, 8, .72) + s("M5 17V21M9.6 16V19.4M14.4 16V19.4M19 17V21", LAGUNE, 2)); z("param_cooling_aux_fan", schraube(8.4, 12, .78) + s("M17 6.4H21.6M17.6 12H22M17 17.6H21.6", LAGUNE, 2.1)); z("param_cooling_exhaust", schraube(8, 15, .72) + pfeil(15, 9.4, 21, 3.4, LAGUNE, 2.3, 3.6)); z("param_cooling_specific_layer", schraube(8.2, 8.2, .74) + welle(17, LAGUNE, 2.2, 6, 21.4, 1) + welle(21, WAL, 2.2, 6, 21.4, 1))
z("param_temperature custom-gcode_temperature monitor_frame_temp degree", thermo()); DAMPF = "M6 3.4Q3.6 6.2 6 9T6 14.4M12 3.4Q9.6 6.2 12 9T12 14.4M18 3.4Q15.6 6.2 18 9T18 14.4"
z("param_bed_temp monitor_bed_temp", s(DAMPF, KORALLE, 2.3) + q(2.4, 17.4, 19.2, 3.8, 1.6, WEISS)); z("param_chamber_temp monitor_frame_temp", wand(t(s(DAMPF, KORALLE, 2.9), 4.4, 5.6, .63))); z("param_extruder_temp monitor_nozzle_temp", duese(12, 8.6, 1.02) + s("M7 16.6Q5.6 18.6 7 21M12 16.6Q10.6 18.6 12 21M17 16.6Q15.6 18.6 17 21", KORALLE, 2)); z("degree", ring(6.4, 6.6, 3, WEISS, 2.2) + s("M20.6 8.4A6 6 0 1 0 20.6 17.6", LAGUNE, 2.7))
z("param_extruder_size custom-gcode_extruder multi_extruder monitor_ams_extruder", duese(12, 9) + s("M4.4 18.6L2.4 20.6L4.4 22.6M19.6 18.6L21.6 20.6L19.6 22.6M2.8 20.6H21.2", LAGUNE, 1.8)); z("param_extruder_clearance", duese(12, 7.4, .84) + doppel(4, 3, 4, 20.6) + q(7.6, 18.4, 13.4, 3, 1.2, WAL)); z("param_extruder_lift_enforcement", duese(12, 7.4, .84) + pfeil(6, 21, 6, 15) + pfeil(12, 21, 12, 15) + pfeil(18, 21, 18, 15)); z("extruder_sync automatic_material_renewal printer_sync_ loop", kreislauf())
z("param_flow_ratio_and_pressure_advance", tropfen(7.4, 7, 1.15, LAGUNE) + tropfen(16.6, 7, 1.15, WAL) + welle(16, WEISS, 2.4, 2.6, 21.4, 1.3) + welle(20.8, WEISS, 2.4, 2.6, 21.4, 1.3)); z("param_volumetric_speed", tropfen(12, 7.8, 1.5, LAGUNE) + s("M4.4 17.6H19.6M4.4 17.6Q2.4 21.4 6 21.4H18Q21.6 21.4 19.6 17.6", WEISS, 2.4))
z("param_ooze_prevention", duese(12, 7.2, .86) + tropfen(7, 18, .84, LAGUNE) + tropfen(17, 18, .84, LAGUNE) + s("M4 22L20 14", ROT, 2)); z("param_tower", leuchtturm()); z("param_flush flush_volumes", s("M19.6 3L14.2 10.4", WEISS, 2.8) + f("M10.2 8.8L16 13Q15.4 19.6 9.6 21.6L3.4 17Q8 15 10.2 8.8Z", LAGUNE) + blase(5.4, 6, 2.2) + blase(19.4, 18, 1.8))
z("param_toolchange param_toolchange_multi_extruder", t(duese(), -3.4, -3.4, .82) + t(duese(12, 12, 1, GISCHT, KORALLE), 9, 9.4, .82) + s("M15 3.6H18.4Q20.4 3.6 20.4 5.6V8M9 20.4H5.6Q3.6 20.4 3.6 18.4V16", LAGUNE, 2))
z("param_raft", s("M4 14.6H20M4 19.4H20", SAND, 4) + s("M6 12.4V21.4M18 12.4V21.4", KORALLE, 1.5) + q(7.6, 3.4, 8.8, 7, 1.8, WEISS)); z("param_skirt", rettungsring()); z("param_adhension", anker(12, 11.6, 1.0) + welle(22, LAGUNE, 1.5, 3, 21, .5))
z("param_gcode custom-gcode_gcode im_code", s("M7.4 5.6L2.4 12L7.4 18.4M16.6 5.6L21.6 12L16.6 18.4", WEISS, 2.6) + s("M13.8 5.6L10.2 18.4", LAGUNE, 2.4)); z("note custom-gcode_note", f("M8.4 6.6H15.6V9Q20 10.8 20 14.6V18.4Q20 21.6 16.8 21.6H7.2Q4 21.6 4 18.4V14.6Q4 10.8 8.4 9Z", GISCHT) + q(9, 1.8, 6, 3.8, 1.2, SAND) + q(7.6, 12.6, 8.8, 6.4, 1.2, WEISS) + s("M9.4 14.8H14.6M9.4 17H12.8", WAL, 1.3))
z("param_accessory", schraube(8.4, 8.4, .7) + t(thermo(), 11.4, 9.6, .58)); z("param_dependencies_presets param_dependencies_printers", kette()); z("param_position", s("M12 13V3.6M12 13L20.4 18.4M12 13L3.6 18.4", WEISS, 2.4) + k(12, 3.6, 2.5, LAGUNE) + k(20.4, 18.4, 2.5, KORALLE) + k(3.6, 18.4, 2.5, ALGE)); z("param_printable_space", s("M4 6.6V18.4L12 22L20 18.4V6.6L12 3Z", GISCHT, 2) + t(wuerfel(LAGUNE, WAL, WELLE), 6.4, 8, .47))
z("param_adaptive_mesh", "".join(k(5 + 4.7 * i, 5 + 4.7 * j, 1.9 if (i, j) in ((1, 1), (2, 1), (1, 2), (2, 2)) else 1.3, LAGUNE if (i, j) in ((1, 1), (2, 1), (1, 2), (2, 2)) else WEISS) for i in range(4) for j in range(4))); z("param_z_contouring", s("M3 20.6C4.4 11 10 4.4 20.6 3.4", WEISS, 2.6) + s("M9 20.6H20.6M10.6 16H20.6M13.6 11.4H20.6", LAGUNE, 2.3)); z("param_add monitor_add_machine monitor_none_add add fan_control_add auxiliary_add_file design_new", s("M12 4V20M4 12H20", WEISS, 2.9))
z("add design_new", q(2.6, 2.6, 18.8, 18.8, 5, WAL) + s("M12 7V17M7 12H17", WEISS, 2.7)); z("delete", q(2.6, 2.6, 18.8, 18.8, 5, WAL) + s("M7 12H17", WEISS, 2.7)); z("fan_control_decrease auxiliary_delete_file", s("M4 12H20", WEISS, 2.9))
z("custom-gcode_motion", dusenlinie(doppel(3, 19.6, 21, 19.6))); z("custom-gcode_other", k(6.6, 6.8, 4, WEISS) + q(13.4, 2.8, 8, 8, 2, LAGUNE) + q(2.6, 13.4, 8, 8, 4, WAL) + f("M17.4 13.4L21.6 21H13.2Z", KORALLE)); z("custom-gcode_quality", f("M12 2L20 6.6L21 14L12 22L3 14L4 6.6Z", GISCHT) + f("M12 2L8 9L12 22L16 9Z", WAL) + s("M4 6.6L8 9H16L20 6.6", WEISS, 1.4)); z("custom-gcode_single", k(12, 12, 4, LAGUNE)); z("custom-gcode_slicing-state custom-gcode_slicing-state_global debugtool", wand(s("M7.4 13H9.4L11.2 9L13.4 15.4L14.8 12H16.6", LAGUNE, 1.9))); z("custom-gcode_stats im_all_plates_stats", q(3, 12, 4.8, 9, 1.8, LAGUNE) + q(9.6, 3, 4.8, 18, 1.8, WEISS) + q(16.2, 8, 4.8, 13, 1.8, WAL)); z("custom-gcode_strength shield", f("M12 1.8Q16 4.8 20.6 4.8V12Q20.6 18.6 12 22.2Q3.4 18.6 3.4 12V4.8Q8 4.8 12 1.8Z", WEISS) + t(anker(0, 0, .6, WAL, 3), 12, 12))
z("custom-gcode_time model_time print-time print_info_time monitor_item_prediction monitor_tasklist_time", uhr()); z("model_weight print-weight print_info_weight monitor_tasklist_weight", waage()); z("monitor_item_cost", k(9, 9, 6.6, SAND) + k(15, 15, 6.6, KORALLE) + k(15, 15, 3, SAND)); z("custom-gcode_vector", k(12, 5.4, 2.3, LAGUNE) + s("M9 10.6H12V18.4M9 18.6H15", WEISS, 2.6)); z("custom-gcode_vector-index", s("M6.4 3.4H3.4V20.6H6.4M17.6 3.4H20.6V20.6H17.6", GISCHT, 2.1) + k(12, 7.4, 1.9, LAGUNE) + s("M12 12V17.4", WEISS, 2.6))

# Hinweise, Zustaende
z("info icon_qusetion_ notification_info", scheibe("M12 11.4V17", WAL) + k(12, 7.2, 1.7, WEISS)); z("help question icon_qusetion undefined cali_page_caption_help ams_humidity_tips_ thermal_question", scheibe("M8.8 9.2Q9 6.4 12 6.4T15.2 9.2Q15.2 11 13.4 11.9T12 14.2", WAL, w=2.3) + k(12, 17.6, 1.5, WEISS))
z("exclamation obj_warning hms_notify_lv2 warning", dreieck()); z("error hms_notify_lv1 block_notification_error filament_not_mactch", scheibe("M12 6.4V13", ROT) + k(12, 17, 1.6, WEISS)); z("hms_notify_lv3", f("M3 9H7.4L13 4.4V19.6L7.4 15H3Z", WEISS) + s("M16.4 8.6Q18.6 12 16.4 15.4M19.2 5.6Q23 12 19.2 18.4", LAGUNE, 2.1))
z("completed create_success completed_2 step_ok notification_slicing_complete step_is_ok", scheibe("M7 12.4L10.6 16L17 8.6", ALGE, NACHT, 2.8)); z("checked confirm_ design_check mapping_item_checked_", haken()); z("confirm open_arrow monitor_open plate_settings_arrow notification_right", pfeil(3.4, 12, 20.6, 12, WEISS, 2.5, 6)); z("open open_in_browser notification_arrow_open bar_publish_", s("M11 4.6H5.4Q3.4 4.6 3.4 6.6V18.6Q3.4 20.6 5.4 20.6H17.4Q19.4 20.6 19.4 18.6V13", WEISS, 2.4) + pfeil(10.4, 13.6, 20.6, 3.4, LAGUNE, 2.5, 5.4))
z("bar_publish menu_publish match_mode_panel_icon", f("M21.8 2.2L15 21.4L10.8 13.2L2.6 9Z", WEISS) + s("M10.8 13.2L21.8 2.2", WAL, 1.7)); z("lock lock_closed lock_closed_f lock_normal printer_status_lock plate_locked design_constrain", schloss()); z("lock_open lock_open_f unlock unlock_normal plate_unlocked", schloss(True)); z("lock_normal_sys", schloss(False, LAGUNE))
z("im_visible monitor design_eye obj_visible", auge()); z("im_hidden design_eye_off obj_hidden", auge(True)); z("im_slider_delete auxiliary_delete", k(12, 12, 10.4, ROT) + mitte(kreuz(), .58)); z("menu_delete menu_remove design_delete erase_", tonne()); z("erase texture_displacement_erase_all", t(q(-9, -5, 18, 10, 2.4, WEISS) + q(-9, -5, 7, 10, 2.4, KORALLE), 12, 10.6, .98, -40) + s("M9 21.4H21", GISCHT, 2)); z("cog_ menu_exit unbind unbind_selected", s("M13 3.4H6Q3.6 3.4 3.6 5.8V18.2Q3.6 20.6 6 20.6H13", WEISS, 2.4) + pfeil(9, 12, 21, 12, KORALLE, 2.5, 4.4))
z("refresh fan_poppingup_refresh refresh_printer mall_control_refresh printer_sync printer_sync_ok printer_sync_not partskip_retry print_control_partskip", kreislauf()); z("printer_sync_ok", kreislauf() + s("M8.6 12.2L11 14.6L15.4 9.8", ALGE, 2.2)); z("printer_sync_not", kreislauf(AUS, AUS) + mitte(kreuz(ROT, 3.4), .4))
z("menu_copy copy_menu add_copies", q(2.6, 2.6, 13, 13, 3, WAL) + q(7.2, 7.2, 15.4, 15.4, 3.6, NACHT) + q(8.4, 8.4, 13, 13, 3, WEISS)); z("add_copies", q(2.6, 2.6, 13, 13, 3, WAL) + q(7.2, 7.2, 15.4, 15.4, 3.6, NACHT) + q(8.4, 8.4, 13, 13, 3, WEISS) + s("M14.9 11.8V18M11.8 14.9H18", WAL, 2.1)); z("menu_paste", q(3.6, 3.8, 16.8, 18, 3, WEISS) + q(8, 1.8, 8, 4.4, 1.6, LAGUNE) + s("M7.4 11H16.6M7.4 15H16.6", WAL, 2))
z("menu_load menu_import", s("M3.4 13.6V18.4Q3.4 20.8 5.8 20.8H18.2Q20.6 20.8 20.6 18.4V13.6", WEISS, 2.4) + pfeil(12, 2.8, 12, 15, LAGUNE, 2.6, 5)); z("menu_export_config menu_export_gcode menu_export_sliced_file menu_export_stl menu_export_toolpaths", s("M3.4 13.6V18.4Q3.4 20.8 5.8 20.8H18.2Q20.6 20.8 20.6 18.4V13.6", WEISS, 2.4) + pfeil(12, 15, 12, 2.8, LAGUNE, 2.6, 5))
z("menu_mirror_x reflection_x design_mirror texture_displacement_tile_repeat", f("M9 4V20L1.8 20Z", WEISS) + f("M15 4V20L22.2 20Z", LAGUNE) + s("M12 2.6V21.4", KORALLE, 1.8)); Z["menu_mirror_y"] = Z["reflection_y"] = dreh(Z["menu_mirror_x"], 90); z("menu_mirror_z", f("M12 2L20.6 6.4L12 10.4L3.4 6.4Z", WEISS) + f("M12 22L20.6 17.6L12 13.6L3.4 17.6Z", LAGUNE) + s("M2.4 12H21.6", KORALLE, 1.8))
z("obj_printable", druckerz()); z("obj_unprintable", druckerz() + s("M3 21L21 3", ROT, 2.8)); z("objlist_sinking", wasser(13, WAL, 21.6) + f("M7 3H17V11.4Q14.6 9.4 12 11.4Q9.4 13.4 7 11.4Z", KORALLE)); z("objlist_cut", Z["toolbar_cut"]); z("burn", f("M12.6 1.8Q13 6 16.6 8.8T20 15Q19.6 22 12 22T4 15Q4 11 7 8.4Q8 11 9.8 11.4Q9.2 5.4 12.6 1.8Z", KORALLE) + tropfen(12, 16.6, .95, SAND)); z("leaf", f("M21 3Q22 18 11 19.6Q3.4 19.6 3.4 13Q4 4 21 3Z", ALGE) + s("M3 21.4Q8 12 15.4 8.6", NACHT, 1.8)); z("filter", f("M3 3.6H21Q22 3.8 21.4 5L14.6 13V19.4L9.4 21.6V13L2.6 5Q2 3.8 3 3.6Z", WEISS) + s("M6.4 7H17.6", WAL, 1.8))
z("im_gcode_custom", rahmen(s("M16 4L8 20", WEISS, 4), WAL)); z("im_gcode_pause", rahmen(s("M8 5V19M16 5V19", WEISS, 4.4), KORALLE)); z("flag_green ip_address_step", k(12, 12, 9, ALGE)); z("flag_red", k(12, 12, 9, ROT)); z("round", k(12, 12, 9.6, WAL))
z("plate_settings", regler()); z("plate_settings_changed", regler()); z("plate_move_front page_up_", pfeil(12, 20, 12, 5, WEISS, 2.6, 5.4) + s("M5 2.6H19", LAGUNE, 2.2)); z("plate_set_filament_map", spule())
z("go_last_plate previous_item", f("M15.4 4.6V19.4L6 12Z", WEISS)); z("go_next_plate next_item", f("M8.6 4.6V19.4L18 12Z", WEISS)); z("page_up", winkel("o")); z("page_down", winkel("u"))
z("media_play monitor_play", scheibe("", WAL) + f("M9.4 7V17L17.4 12Z", WEISS)); z("media_stop", scheibe("", WAL) + q(8, 8, 8, 8, 1.6, WEISS)); z("print_control_pause", s("M8 5V19M16 5V19", WEISS, 4.4)); z("print_control_resume", f("M6.4 3.8V20.2L20 12Z", WEISS)); z("print_control_stop", q(4.6, 4.6, 14.8, 14.8, 3, WEISS))
z("design_bed orca_bed", PLATTE); z("design_hole", k(12, 12, 9.8, WEISS) + k(12, 12, 4.4, TIEF) + ring(12, 12, 4.4, LAGUNE, 1.8)); z("score_star score_star_light", seestern(12, 12, 1, SAND, WEISS)); z("score_star_outline", seestern(12, 12, 1, AUS, NACHT))
z("make_bold make_unbold", s("M7 4V20H13.4A4.2 4.2 0 0 0 13.4 11.6H7H12.4A3.8 3.8 0 0 0 12.4 4Z", WEISS, 3.4)); z("make_italic make_unitalic", s("M10 4H18M6 20H14M14 4L10 20", WEISS, 3)); z("inputbox_x", buchstaben("M6 5L18 19M18 5L6 19")); z("inputbox_y", buchstaben("M6 5L12 12.4L18 5M12 12.4V19.4")); z("equal", s("M4 8.4H20M4 15.6H20", LAGUNE, 2.8)); z("not_equal", s("M4 8.4H20M4 15.6H20M16.6 3.4L7.4 20.6", KORALLE, 2.6)); z("L", k(12, 12, 10, WAL) + buchstaben("M9.6 7V17H15")); z("R", k(12, 12, 10, WAL) + buchstaben("M9 17V7H13A2.9 2.9 0 0 1 13 12.6H9L15 17"))
z("action_default", wand(s("M8 9L11 12L8 15M13 15.4H16", LAGUNE, 2))); z("model_mall", Z["topbar_store"]); z("monitor_signal_strong", netzsignal(3)); z("monitor_signal_middle", netzsignal(2)); z("monitor_signal_weak", netzsignal(1, KORALLE)); z("monitor_signal_no", netzsignal(0, ROT)); z("printer_host_test", q(2.6, 2.6, 18.8, 18.8, 4, WEISS) + s("M6 8.6L7.6 10.2L10.4 7M6 15.8L7.6 17.4L10.4 14.2M13.4 8.8H18M13.4 16H18", WAL, 1.9)); z("monitor_network_wired printer_in_lan", q(8, 2.6, 8, 6, 1.8, WEISS) + q(2, 15.4, 8, 6, 1.8, LAGUNE) + q(14, 15.4, 8, 6, 1.8, LAGUNE) + s("M12 8.6V12H6V15.4M12 12H18V15.4", GISCHT, 1.9))
z("monitor_axis_home monitor_axis_home_icon", HAUS); z("monitor_bed_down", pfeil(12, 3, 12, 16) + q(3, 19, 18, 2.8, 1.4, WEISS)); z("monitor_bed_up", pfeil(12, 17, 12, 4) + q(3, 19, 18, 2.8, 1.4, WEISS)); z("monitor_extrduer_down", doppelwinkel("u")); z("monitor_extruder_up", doppelwinkel("o")); LAMPE = f("M9 2.4H15V6H18.6L21.4 14H2.6L5.4 6H9Z", WEISS)
z("monitor_lamp_on", LAMPE + s("M6 17.4L4.6 21M12 17.4V21.4M18 17.4L19.4 21", SAND, 2.2)); z("monitor_lamp_off", LAMPE); z("printer_status_busy", scheibe("M7 12H17", KORALLE)); z("printer_status_idle", ring(12, 12, 8.6, ALGE, 3)); z("printer_status_offline", scheibe("M7 12H17", AUS)); z("monitor_state_on", k(12, 10.6, 8, WEISS) + k(12, 10.6, 4.4, WAL) + q(6, 19, 12, 3, 1.5, GISCHT))
z("align_horizontal_left", linien((18, 11, 18, 8), 0)); z("align_horizontal_center", linien((18, 11, 18, 8), 1)); z("align_horizontal_right", linien((18, 11, 18, 8), 2)); BALKEN = s("M6 9H18M6 15H18", WEISS, 2.6); z("align_vertical_top", s("M3 3.8H21", LAGUNE, 2.4) + BALKEN); z("align_vertical_center", s("M3 12H21", LAGUNE, 2.4) + s("M6 6H18M6 18H18", WEISS, 2.6)); z("align_vertical_bottom", s("M3 20.2H21", LAGUNE, 2.4) + BALKEN)
AX = lambda u, a, b: s(f"M{u} 2.6V21.4", LAGUNE, 2.2) + q(a[0], 4.6, a[1], 6, 1.6, WEISS) + q(b[0], 13.4, b[1], 6, 1.6, WAL)
z("align_x_min", AX(3.4, (6.4, 8), (6.4, 14))); z("align_x_max", AX(20.6, (9.6, 8), (3.6, 14))); z("align_x_center", AX(12, (8, 8), (4.6, 14.8)).replace("", "", 1)); Z["align_y_min"] = dreh(Z["align_x_min"], -90); Z["align_y_max"] = dreh(Z["align_x_min"], 90); Z["align_y_center"] = dreh(Z["align_x_center"], 90)
RAUTE = lambda y, c: f(f"M12 {n(y - 4)}L20.4 {n(y)}L12 {n(y + 4)}L3.6 {n(y)}Z", c); z("align_z_min", pfeil(12, 2, 12, 11) + RAUTE(17.4, WEISS)); z("align_z_max", pfeil(12, 22, 12, 13) + RAUTE(6.6, WEISS)); z("align_z_center", RAUTE(12, WEISS) + s("M8.8 2.4L12 5.6L15.2 2.4M8.8 21.6L12 18.4L15.2 21.6", LAGUNE, 2.2)); z("distribute_x", q(2.6, 4, 4.6, 16, 1.6, WEISS) + q(9.7, 7, 4.6, 10, 1.6, LAGUNE) + q(16.8, 4, 4.6, 16, 1.6, WEISS)); Z["distribute_y"] = dreh(Z["distribute_x"], 90); z("distribute_z", RAUTE(5.6, WEISS) + RAUTE(12, LAGUNE) + RAUTE(18.4, WAL))
def huelle(mitte_): return q(2, 2, 20, 20, 5, MEER) + mitte(mitte_, .66)
z("notification_close notification_cancel", huelle(kreuz())); z("notification_cancel", q(2, 2, 20, 20, 5, KORALLE) + mitte(kreuz(NACHT), .6)); z("notification_minimalize", huelle(s("M4 12H20", WEISS, 3))); z("notification_right", huelle(pfeil(3.4, 12, 20.6, 12, WEISS, 3, 6))); z("notification_documentation", huelle(Z["toolbar_wiki"])); z("notification_preferences", huelle(regler())); z("notification_open", huelle(ordner())); z("notification_pause", huelle(s("M8 5V19M16 5V19", WEISS, 4.4))); z("notification_play", huelle(f("M6.4 3.8V20.2L20 12Z", WEISS))); z("notification_eject_sd", huelle(f("M12 4L20 14H4Z", WEISS) + q(4, 17, 16, 3, 1.4, LAGUNE)))
z("canvas_menu", knopf(s("M4 6H20M4 12H20M4 18H20", WEISS, 2.8))); z("canvas_section", knopf(wuerfel(WEISS, GISCHT, WAL))); z("canvas_section_active", knopf(wuerfel(WEISS, GISCHT, MEER), LAGUNE, WEISS)); HAND = f("M6.6 11V6.6A1.5 1.5 0 0 1 9.6 6.6V4.2A1.5 1.5 0 0 1 12.6 4V3.8A1.5 1.5 0 0 1 15.6 4.4V6A1.5 1.5 0 0 1 18.6 6.6V14.6Q18.6 21.6 12 21.6Q7.6 21.6 5.4 16.4L3.4 12.4Q3 10.4 4.6 10.2Q5.6 10.2 6.6 11Z", WEISS) + s("M9.6 7V11M12.6 6V11M15.6 7V11", WAL, 1.2)
z("canvas_drag", HAND); z("canvas_drag_active", HAND.replace(WEISS, LAGUNE)); z("im_all_plates_idle im_all_plates_slicing im_all_plates_failed", PLATTE); z("toolbar_undo", strudel()); z("face recognition", s("M3 8V5Q3 3 5 3H8M16 3H19Q21 3 21 5V8M21 16V19Q21 21 19 21H16M8 21H5Q3 21 3 19V16", LAGUNE, 2.2) + k(12, 12, 5.4, WEISS) + k(10, 11.2, 1, TIEF) + k(14, 11.2, 1, TIEF) + s("M10 14.2Q12 15.4 14 14.2", TIEF, 1.2))
z("media_ dot", k(12, 12, 4, WEISS)); z("spin_inc", "@12x6" + s("M2 4.6L6 1.4L10 4.6", WEISS, 1.7)); z("spin_dec", "@12x6" + s("M2 1.4L6 4.6L10 1.4", WEISS, 1.7)); z("replace_arrow_down", "@6x5" + f("M0 0H6L3 5Z", WEISS)); z("replace_arrow_left", "@5x6" + f("M5 0V6L0 3Z", WEISS)); z("replace_arrow_right", "@5x6" + f("M0 0V6L5 3Z", WEISS)); z("toolbar_modifier_ step_2_", "")
z("toggle_on", "@24x14" + q(0, 0, 24, 14, 7, LAGUNE) + k(17, 7, 5.2, WEISS)); z("toggle_off", "@24x14" + q(0, 0, 24, 14, 7, WELLE) + k(7, 7, 5.2, GISCHT)); z("switch_filament_maps", k(12, 12, 11, MEER) + pfeil(6, 9, 18, 9, WEISS, 2, 3) + pfeil(18, 15, 6, 15, LAGUNE, 2, 3))
KASTEN = lambda grund, rand: q(3.2, 3.2, 17.6, 17.6, 5, grund) + qr(3.2, 3.2, 17.6, 17.6, 5, rand, 2)
z("check_off", KASTEN(TIEF, WAL)); z("check_off_focused", KASTEN(MEER, LAGUNE)); z("check_off_disabled", KASTEN(TIEF, WELLE)); z("check_on", KASTEN(LAGUNE, LAGUNE) + mitte(haken(NACHT, 3.8), .66)); z("check_on_focused", KASTEN(LAGUNE, WEISS) + mitte(haken(NACHT, 3.8), .66)); z("check_on_disabled", KASTEN(WELLE, WELLE) + mitte(haken(AUS, 3.8), .66)); z("check_half", KASTEN(LAGUNE, LAGUNE) + s("M8 12H16", NACHT, 2.7)); z("check_half_focused", KASTEN(LAGUNE, WEISS) + s("M8 12H16", NACHT, 2.7)); z("check_half_disabled", KASTEN(WELLE, WELLE) + s("M8 12H16", AUS, 2.7))
z("radio_on", ring(12, 12, 8.8, LAGUNE, 2.4) + k(12, 12, 4.8, LAGUNE)); z("radio_off", ring(12, 12, 8.8, WAL, 2.2)); z("radio", ring(12, 12, 8.8, WAL, 2.2)); z("radio_ban", ring(12, 12, 8.8, AUS, 2.2) + s("M7 17L17 7", AUS, 2.2)); z("capsule_tag_on switch_send_mode_tag_on", k(12, 12, 10, LAGUNE) + mitte(haken(NACHT, 3.8), .6)); z("capsule_tag_off switch_send_mode_tag_off", ring(12, 12, 9, WAL, 2))

# Konstruktion (Design-Bereich): Punkte Lagune, Kurven weiss
P = lambda *p: "".join(k(a, b, 2.3, LAGUNE) for a, b in p)
B = lambda d: s(d, WEISS, 2.4)
z("design_line texture_displacement_uv_cut", B("M5 19L19 5") + P((5, 19), (19, 5))); z("design_polyline texture_displacement_uv_path", B("M4 18L9.4 8L14.6 15L20 5") + P((4, 18), (9.4, 8), (14.6, 15), (20, 5))); z("design_rect", B("M4 6H20V18H4Z") + P((4, 6), (20, 18))); z("design_crect", B("M4 6H20V18H4Z") + P((12, 12), (20, 18))); z("design_rect_rounded", qr(3.4, 5.4, 17.2, 13.2, 5, WEISS, 2.4) + P((12, 12),)); z("design_rect_oblique", B("M8 5H21L16 19H3Z") + P((8, 5), (21, 5), (16, 19)))
z("design_circle", ring(12, 12, 8.6, WEISS, 2.4) + P((12, 12),)); z("design_circle2pt", ring(12, 12, 8.2, WEISS, 2.4) + P((3.8, 12), (20.2, 12))); z("design_circle3pt", ring(12, 12, 8.2, WEISS, 2.4) + P((12, 3.8), (4.9, 16.1), (19.1, 16.1))); z("design_ellipse", '<ellipse cx="12" cy="12" rx="9.4" ry="5.8" fill="none" stroke="#FFFFFF" stroke-width="2.4"/>' + P((12, 12),)); z("design_ellipse_arc", B("M3 15Q4 6.4 12 6.4T21 15") + P((3, 15), (21, 15), (12, 15))); z("design_arc3pt", B("M4 17.4Q5 6.4 12 6.4T20 17.4") + P((4, 17.4), (12, 6.4), (20, 17.4))); z("design_arc_center", B("M5 5Q19 5 19 19") + P((5, 5), (19, 19), (5, 19))); z("design_tangentarc", B("M3 18H10Q19 18 19 6") + P((10, 18), (19, 6)))
z("design_bspline", B("M4 19C5 2 11 6 12 12S19 22 20 5") + P((4, 19), (12, 12), (20, 5))); z("design_polygon", B("M12 3L20 7.6V16.4L12 21L4 16.4V7.6Z") + P((12, 12),)); z("design_point", P((12, 12),) + B("M12 3V6.4M12 17.6V21M3 12H6.4M17.6 12H21")); z("design_slot", qr(2.6, 7, 18.8, 10, 5, WEISS, 2.4) + P((8, 12), (16, 12))); z("design_slot_arc", B("M3.4 17.6Q3.8 5 15 4.4A3.6 3.6 0 0 1 15 11.6Q10.8 12 10.6 17.6A3.6 3.6 0 0 1 3.4 17.6Z") + P((7, 17.6), (15, 8))); z("design_construction", s("M4 20L7 17M10 14L14 10M17 7L20 4", LAGUNE, 2.6)); z("design_select", f("M5 2.6L19.6 13.4L12.8 14.4L9.6 20.8Z", WEISS, f' stroke="{WEISS}" stroke-width="1.6" stroke-linejoin="round"'))
z("design_offset", B("M4 20V12Q4 4 12 4H20") + s("M10 20V14Q10 10 14 10H20", LAGUNE, 2.4)); z("design_extend", B("M3 12H13") + pfeil(13, 12, 21, 12, LAGUNE, 2.4, 4)); z("design_array design_pattern", q(3, 3, 7.6, 7.6, 2, WEISS) + q(13.4, 3, 7.6, 7.6, 2, LAGUNE) + q(3, 13.4, 7.6, 7.6, 2, WAL) + q(13.4, 13.4, 7.6, 7.6, 2, GISCHT)); z("design_polararray", "".join(k(12 + 7.8 * math.cos(i * math.pi / 3), 12 + 7.8 * math.sin(i * math.pi / 3), 2.5, WEISS if i else LAGUNE) for i in range(6)) + k(12, 12, 1.6, KORALLE)); z("design_moveup texture_displacement_move_up", pfeil(12, 20, 12, 4, LAGUNE, 2.8, 6)); z("design_movedown texture_displacement_move_down", pfeil(12, 4, 12, 20, LAGUNE, 2.8, 6))
z("design_new_sketch", qr(3, 3, 14, 14, 3, GISCHT, 2) + t(stift(), 3.4, 3, .6) + marke("plus")); z("design_extrude design_thicken", q(3, 15, 18, 6.4, 2, WAL) + pfeil(12, 13.4, 12, 3, LAGUNE, 2.6, 5) + s("M5 11V8M19 11V8", GISCHT, 2)); z("design_revolve", s("M12 2.4V21.6", KORALLE, 2) + f("M3.4 8Q3.4 5 9.6 4.6V19.4Q3.4 19 3.4 16Z", WEISS) + s("M14.6 5Q21 6 21 12T14.6 19", LAGUNE, 2.3)); z("design_sweep", B("M5 19Q5 12 12 12T19 5") + q(2.2, 16.4, 5.6, 5.6, 1.4, LAGUNE) + k(19, 5, 2.4, KORALLE)); z("design_loft", q(2.4, 16.6, 19.2, 4.8, 1.6, WEISS) + f("M4 15H20L16 8.6H8Z", WAL) + q(7.4, 3, 9.2, 4.4, 1.4, LAGUNE)); z("design_shell", q(2.6, 2.6, 18.8, 18.8, 4, WEISS) + q(6.4, 1, 11.2, 16.4, 2, TIEF)); z("design_rib", f("M4 4H8V16H20V20H4Z", WEISS) + f("M9.6 6L18.4 14.4H9.6Z", LAGUNE)); z("design_draft", f("M4 3H20L16.6 21H7.4Z", WEISS) + s("M20 3V21", LAGUNE, 2)); z("design_filletedge", f("M4 4H10Q20 4.4 20 14V20H4Z", WEISS) + s("M10 4Q20 4.4 20 14", KORALLE, 2.6)); z("design_chamfer design_dressup", f("M4 4H12L20 12V20H4Z", WEISS) + s("M12 4L20 12", KORALLE, 2.8)); z("design_thread", "".join(s(f"M7 {5.4 + i * 4}L17 {3.4 + i * 4}", WEISS if i % 2 == 0 else LAGUNE, 2.5) for i in range(5)))
z("design_surface", f("M2.4 14Q7 4 12 10T21.6 6.6V14Q17 22 12 16T2.4 19Z", LAGUNE) + s("M2.4 14Q7 4 12 10T21.6 6.6", WEISS, 2)); z("design_step design_import_mesh", wuerfel(WEISS, GISCHT, WAL) + k(6, 6, 6, NACHT) + pfeil(1.6, 6, 10, 6, KORALLE, 2.4, 3.6))
z("design_c_horizontal", B("M3 12H21") + P((3, 12), (21, 12))); z("design_c_vertical", B("M12 3V21") + P((12, 3), (12, 21))); z("design_c_parallel", B("M4 20L11 4M13 20L20 4")); z("design_c_perpendicular", B("M5 4V19H20") + s("M5 13.6H10.4V19", LAGUNE, 1.9)); z("design_c_coincident", ring(12, 12, 7, WEISS, 2.2) + P((12, 12),)); z("design_c_collinear", s("M2.6 12H9M15 12H21.4", WEISS, 2.4) + P((12, 12),)); z("design_c_concentric", ring(12, 12, 9, WEISS, 2.2) + ring(12, 12, 4.6, LAGUNE, 2.2)); z("design_c_tangent", ring(12, 14.4, 6.6, WEISS, 2.3) + s("M2.6 6.4H21.4", LAGUNE, 2.4)); z("design_c_equal design_c_equal_radius", s("M5 8.6H19M5 15.4H19", WEISS, 3)); z("design_c_equal_radius", ring(6.6, 12, 4.4, WEISS, 2.1) + ring(17.4, 12, 4.4, LAGUNE, 2.1)); z("design_c_fix", anker()); z("design_c_midpoint", B("M3 12H21M3 8.6V15.4M21 8.6V15.4") + P((12, 12),)); z("design_c_symmetric design_c_sym_v", s("M12 2.6V21.4", KORALLE, 2) + B("M7.6 7L3 12L7.6 17") + B("M16.4 7L21 12L16.4 17")); Z["design_c_sym_h"] = dreh(Z["design_c_sym_v"], 90)
z("design_c_angle", B("M19 4.4L4 19.4H20.6") + s("M11.4 12.4Q15 15 14.6 19.4", LAGUNE, 2.2)); z("design_c_radius", ring(12, 12, 8.8, WEISS, 2.3) + pfeil(12, 12, 18.4, 6.6, LAGUNE, 2, 3)); z("design_c_diameter", ring(12, 12, 8.2, WEISS, 2.3) + s("M4 20L20 4", LAGUNE, 2.3)); z("design_c_dist_x", B("M3.4 5V19M20.6 5V19") + doppel(6, 12, 18, 12)); Z["design_c_dist_y"] = dreh(Z["design_c_dist_x"], 90)

# Textur-Bereich
TEX = "texture_displacement_"
z(TEX + "add", k(12, 12, 9.8, WAL) + s("M12 7V17M7 12H17", WEISS, 2.7)); z(TEX + "add_negative", k(12, 12, 9.8, KORALLE) + s("M7 12H17", WEISS, 2.7)); z(TEX + "cross", kreuz()); z(TEX + "checker", q(2.6, 2.6, 18.8, 18.8, 4, WEISS) + q(12, 4.6, 7.4, 7.4, 1.6, WAL) + q(4.6, 12, 7.4, 7.4, 1.6, WAL)); z(TEX + "connected_area", f("M7 3.4H17L22 12L17 20.6H7L2 12Z", WEISS) + f("M12 12L7 3.4H17ZM12 12L22 12L17 20.6Z", LAGUNE)); z(TEX + "distortion", wand(wuerfel("none", "none", "none")) + s("M9 6V18M12.4 6V18M14.8 6V18M6 12H18", LAGUNE, 1.7)); z(TEX + "drag", "".join(k(8.4 + 7.2 * i, 5 + 7 * j, 2.1, WEISS) for i in range(2) for j in range(3)))
z(TEX + "face", f("M12 2.6L22 20.6H2Z", WEISS) + f("M12 9.6L17 18.4H7Z", KORALLE)); z(TEX + "fast_preview", f("M13.4 1.8L5 13H11L9.4 22.2L19 10H12.6Z", SAND)); z(TEX + "map_model_uv", q(2.6, 2.6, 18.8, 18.8, 4, WEISS) + f("M12 6L18 17.4H6Z", KORALLE)); z(TEX + "map_unwrap", q(8.6, 2, 6.8, 6, 1.4, WEISS) + q(8.6, 9, 6.8, 6, 1.4, KORALLE) + q(8.6, 16, 6.8, 6, 1.4, WEISS) + q(1.4, 9, 6.2, 6, 1.4, WEISS) + q(16.4, 9, 6.2, 6, 1.4, WEISS)); z(TEX + "map_view", f("M2.4 12L15 4V20Z", LAGUNE) + s("M19.4 3V21", WEISS, 2.8)); z(TEX + "select_all", wuerfel(LAGUNE, LAGUNE, WAL)); z(TEX + "wireframe", qr(3.4, 3.4, 17.2, 17.2, 3, WEISS, 2.1) + s("M4 4L20 20M20 4L4 20M12 3.4V20.6M3.4 12H20.6", LAGUNE, 1.7)); z(TEX + "uv_bg_height", wand(wasser(13, LAGUNE, 18.4, 6, 18)))
ECKEN = s("M3 8V3H8M16 3H21V8M21 16V21H16M8 21H3V16", GISCHT, 1.9)
z(TEX + "frame " + TEX + "uv_frame", ECKEN + q(8, 8, 8, 8, 2, LAGUNE)); z(TEX + "join " + TEX + "uv_join", ECKEN + q(6, 8, 5.4, 8, 1.4, WEISS) + q(12.6, 8, 5.4, 8, 1.4, LAGUNE)); z(TEX + "unjoin " + TEX + "uv_unjoin", ECKEN + q(4.6, 8, 5, 8, 1.4, WEISS) + q(14.4, 8, 5, 8, 1.4, LAGUNE)); z(TEX + "cut", ECKEN + s("M12 4V20", KORALLE, 2.6)); z(TEX + "snap " + TEX + "uv_snap", f("M4 3H9.4V12A2.6 2.6 0 0 0 14.6 12V3H20V12A8 8 0 0 1 4 12Z", WEISS) + q(4, 3, 5.4, 4, .6, KORALLE) + q(14.6, 3, 5.4, 4, .6, KORALLE)); z(TEX + "avg_scale " + TEX + "uv_avg_scale", q(2.4, 8.6, 6.8, 6.8, 1.6, WEISS) + q(10.4, 5, 4, 14, 1.4, LAGUNE) + q(15.6, 8.6, 6, 6.8, 1.6, WEISS))
for a, b in (("edge", s("M5 6L19 4", KORALLE, 3)), ("island", f("M5 6L19 4L17 19L7 18Z", KORALLE)), ("vertex", k(19, 4, 3.2, KORALLE))): z(TEX + "uv_select_" + a, s("M5 6L19 4L17 19L7 18Z", WEISS, 2.2) + b)
z("gcode_ monitor_upgrade_", ""); z("pellets", q(3, 4, 8, 5, 2.5, WEISS) + q(13, 4, 8, 5, 2.5, LAGUNE) + q(8, 10, 8, 5, 2.5, KORALLE) + q(3, 16, 8, 5, 2.5, WAL) + q(13, 16, 8, 5, 2.5, WEISS))
for a, b in (("copy", ((8, 12), (16, 12))), ("mirror", ((8, 12), (16, 12))), ("normal", ((12, 12),)), ("custom", ((8, 8), (16, 8), (8, 16), (16, 16)))): z(f"plate_imex_{a}_mode", "".join(fisch(x, y, .8 if len(b) > 1 else 1.5, LAGUNE) for x, y in b) + (s("M12 3V21", KORALLE, 1.8) if a == "mirror" else ""))


# --- Varianten und Ausgabe --------------------------------------------------------------------------------------
NACHSATZ = re.compile(r"_(dark|hover|active|inactive|disabled?|focus(ed)?|press|norm|light|on|off)$")
GERAHMT = {"plate_arrange", "plate_close", "plate_imex_copy_mode", "plate_imex_custom_mode", "plate_imex_mirror_mode", "plate_imex_normal_mode", "plate_locked", "plate_move_front", "plate_name_edit", "plate_orient",
           "plate_set_filament_map", "plate_settings", "plate_settings_changed", "plate_unlocked", "go_last_plate", "go_next_plate"}
AUF_HELL = re.compile(r"^(monitor_bed_temp|monitor_nozzle_temp|monitor_frame_temp)$")

def blass(t_, ziel=AUS):
    """Ausgeschaltet: alles in zwei gedeckte Blautoene, die Form bleibt lesbar."""
    hell = {WEISS, GISCHT, LAGUNE, KORALLE, SAND, ALGE, ROT}
    return re.sub(r"#[0-9A-F]{6}", lambda m: ziel if m[0] in hell else ("#37577F" if m[0] in (WAL, WELLE) else m[0]), t_)

def masse(pfad):
    kopf = re.search(r"<svg[^>]*>", pfad.read_text(errors="ignore"), re.S)[0]
    vb = re.search(r'viewBox="([^"]+)"', kopf); b = re.search(r'\swidth="([\d.]+)(px)?"', kopf); h = re.search(r'\sheight="([\d.]+)(px)?"', kopf)
    if vb:
        v = [float(x) for x in re.split(r"[\s,]+", vb[1].strip())]; grund = (v[2], v[3])
    else: grund = (float(b[1]), float(h[1]))
    return (float(b[1]), float(h[1])) if b and h else grund

def finde(name):
    zusatz = set(); rest = name
    while True:
        if rest in Z: return rest, zusatz
        m = NACHSATZ.search(rest)
        if not m: return None, zusatz
        zusatz.add(m[1]); rest = rest[:m.start()]

def zeichne(name):
    basis, zusatz = finde(name)
    if not basis or not Z[basis]: return None
    b, h = masse(ORIGINAL / f"{name}.svg"); inhalt = Z[basis]; feld = (24.0, 24.0)
    m = re.match(r"@(\d+)x(\d+)", inhalt)
    if m: feld = (float(m[1]), float(m[2])); inhalt = inhalt[m.end():]
    if basis in GERAHMT:
        grund = ROT if basis == "plate_close" and "hover" in zusatz else LAGUNE if basis == "plate_locked" else KORALLE if basis == "plate_settings_changed" else WELLE if "hover" in zusatz else MEER
        inhalt = rahmen(inhalt if grund not in (LAGUNE, KORALLE) else inhalt.replace(LAGUNE, WAL).replace(KORALLE, WAL), grund, WAL if grund in (MEER, WELLE) else WEISS)
    elif "hover" in zusatz: inhalt = inhalt.replace(f'fill="{MEER}"', f'fill="{WELLE}"')
    if zusatz & {"disable", "disabled", "inactive"}: inhalt = blass(inhalt)
    if name.startswith("toolbar_") and b >= 30: inhalt = mitte(inhalt, .8)
    g = min(b / feld[0], h / feld[1]); x, y = (b - feld[0] * g) / 2, (h - feld[1] * g) / 2
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{n(b)}" height="{n(h)}" viewBox="0 0 {n(b)} {n(h)}"><g transform="translate({n(x)} {n(y)}) scale({g:.5f})">{inhalt}</g></svg>\n'

# --- Geraeteansicht --------------------------------------------------------------------------------------------
# Eigene, neutrale Zeichen statt der Bambu-Bilder: kein Logo und kein nachgezeichnetes Geraet, nur die Bauart.
# "@BxH" steht fuer Zeichen mit festen Massen: dort malt das Programm Filamentfarben dahinter oder setzt Bilder aneinander.
Z["face recognition"] = Z["face"]
def netz(o, u, l=4.6, r=19.4): return s(f"M{n(l)} {n(o)}V{n(u)}M{n(r)} {n(o)}V{n(u)}", WEISS, 2.4)
def platte(y): return q(5.4, y, 13.2, 2.2, 1, LAGUNE)
def kopf(x, y=8.4, g=.44): return duese(x, y, g, WEISS, KORALLE)
def geschlossen(innen): return q(2.4, 1.8, 19.2, 19, 2.6, WEISS) + q(4.8, 5.2, 14.4, 13.2, 1.4, TIEF) + q(15.6, 2.8, 3.6, 1.3, .6, WAL) + s("M6 22.4H8M16 22.4H18", GISCHT, 2) + innen
def offen(): return q(2.6, 18.6, 18.8, 3.4, 1.4, WEISS) + s("M5 18V3.4H19V18", WEISS, 2.2) + s("M5 8.6H19", GISCHT, 1.8) + kopf(12, 10.4, .46) + platte(15.6)
def gestell(): return qr(3.2, 2.6, 17.6, 18, 1.6, WEISS, 2.3) + s("M4 7H20", GISCHT, 1.6) + kopf(12, 9, .44) + platte(15.4)
KAMMER, ZWEIKOPF = geschlossen(kopf(12, 8.6) + platte(15.2)), geschlossen(kopf(9, 8.6, .4) + kopf(15, 8.6, .4) + platte(15.2))
z("printer_thumbnail printer_thumbnail_N6 printer_thumbnail_o1e printer_thumbnail_o1s printer_thumbnail_p1s printer_thumbnail_x1c printer_thumbnail_x1e monitor_status_empty", mitte(KAMMER, .94))
z("printer_thumbnail_h2d", mitte(ZWEIKOPF, .94)); z("printer_thumbnail_n1 printer_thumbnail_n2s", mitte(offen(), .94)); z("printer_thumbnail_p1p", mitte(gestell(), .94))
z("monitor_status_empty", t(KAMMER, 1, 5, .78) + s("M17.6 5.4H20.6L17.6 9.2H20.6M21 1.4H23L21 4H23", GISCHT, 1.3))
z("monitor_placeholder printer_file", q(0, 0, 24, 24, 0, TIEF) + mitte(KAMMER, .46)); Z["printer_file"] = "@31x20" + q(0, 0, 31, 20, 0, TIEF) + t(KAMMER, 9.5, 4, .5)
def rolle(x, y, g=1.0, farbe=LAGUNE, rand=WEISS): return t(k(0, 0, 5.2, rand) + ring(0, 0, 3.2, farbe, 2) + k(0, 0, 1.1, TIEF), x, y, g)
def neben(bild, x=18, y=13): return t(bild, 0, 2.4, .8) + k(x, y, 6, NACHT) + rolle(x, y)
z("ext_image_default ext_image_n7 ext_image_o1s ext_image_xp disable_ams_demo_icon", neben(KAMMER)); z("ext_image_n1 ext_image_n2s", neben(offen()))
ZWEI = lambda oben, unten: t(ZWEIKOPF, 0, 2.4, .8) + k(18.6, 6.6, 5.4, NACHT) + rolle(18.6, 6.6, .88, *oben) + k(18.6, 17.6, 5.4, NACHT) + rolle(18.6, 17.6, .88, *unten)
z("ext_image_o_right", ZWEI((LAGUNE, WEISS), (WELLE, AUS))); z("ext_image_o_left", ZWEI((WELLE, AUS), (LAGUNE, WEISS)))
def kasten(zahl, farbe=LAGUNE):
    b = {1: 9, 4: 20}[zahl]; x = 12 - b / 2
    return f(f"M{n(x)} 11V8Q{n(x)} 5 {n(x + 3)} 5H{n(x + b - 3)}Q{n(x + b)} 5 {n(x + b)} 8V11Z", GISCHT) + "".join(q(x + 1.6 + i * 4.4, 6.6, 3.4 if zahl > 1 else 5.8, 7.6, 1, farbe) for i in range(zahl)) + q(x - .6, 12.4, b + 1.2, 6.8, 1.8, WEISS) + "".join(k(x + 3.3 + i * 4.4 + (1.2 if zahl == 1 else 0), 15.8, 1.2, TIEF) for i in range(zahl))
z("ams_1_tray", kasten(1)); z("ams_4_tray ams_icon monitor_upgrade_ams", kasten(4)); z("extra_icon", s("M12 21V3.4M6.4 21H17.6M5 7.4H19M5 16H19", WEISS, 2.2) + "".join(rolle(x, y, .78) for x in (5.2, 18.8) for y in (7.4, 16)))
z("monitor_upgrade_ext", q(2, 5, 20, 14, 2.4, WEISS) + q(4.2, 7.2, 9.6, 9.6, 1.2, TIEF) + welle(12, LAGUNE, 1.9, 5.6, 12.4, 1.2, 2) + k(18, 9.4, 1.5, KORALLE) + k(18, 14.6, 1.5, WAL))
z("air_pump", q(3, 7, 18, 13.6, 3, WEISS) + t(schraube(), 5.8, 7.6, .52) + k(12, 13.8, .1, WEISS) + q(8, 2.4, 8, 5.4, 1.6, GISCHT) + k(12, 13.8, 5.6, TIEF) + t(schraube(0, 0, .46), 12, 13.8))

# Ladeweg: Schlauch und Kopf stossen aneinander, der Kopf hat ein Fenster fuer die Filamentfarbe.
def schlauch(farbe, pfeile=""):
    z_ = q(.9, .3, 6.8, 51.4, 1.2, MEER) + s("M1.2 1V51M7.4 1V51", farbe, .9)
    for y in (21, 34, 47) if pfeile else (): z_ += s(f"M2.7 {y - (1 if pfeile == 'ab' else -1)}L4.3 {y + (.8 if pfeile == 'ab' else -.8)}L5.9 {y - (1 if pfeile == 'ab' else -1)}", farbe, 1.1)
    return "@9x52" + z_
z("pipe_of_empty", schlauch(AUS)); z("pipe_of_filled", schlauch(LAGUNE))
for a, r in (("loading", "ab"), ("unloading", "auf")): z(f"pipe_of_{a}_selected", schlauch(LAGUNE, r)); z(f"pipe_of_{a}_unselected", schlauch(GISCHT, r))
def druckkopf(b, h, o, m, u, loch, farbe=WEISS, rand=LAGUNE, fuellung=None):
    """Kopf b x h: Zulauf bei x = o, Gehaeuse, Fenster loch = (x, y, r), Duese bei x = u. Ohne fuellung ist das Fenster offen."""
    x, y, r = loch; unten = h * m
    koerper = f"M3 {n(h * .11)}H{n(b - 3)}Q{n(b - .8)} {n(h * .11)} {n(b - .8)} {n(h * .11 + 2.2)}V{n(unten)}H.8V{n(h * .11 + 2.2)}Q.8 {n(h * .11)} 3 {n(h * .11)}Z"
    auge_ = f"M{n(x - r)} {n(y)}A{n(r)} {n(r)} 0 1 0 {n(x + r)} {n(y)}A{n(r)} {n(r)} 0 1 0 {n(x - r)} {n(y)}Z"
    return (f"@{b}x{h}" + q(o - b * .16, 0, b * .32, h * .14, .8, GISCHT) + f(koerper + auge_, farbe, ' fill-rule="evenodd"') + (k(x, y, r, fuellung) if fuellung else "") + ring(x, y, r, rand, 1.3)
            + q(2, unten + .6, b - 4, h * .07, .6, WAL) + f(f"M{n(u - b * .24)} {n(unten + h * .08 + .8)}H{n(u + b * .24)}L{n(u + b * .07)} {n(h - .4)}H{n(u - b * .07)}Z", KORALLE))
z("left_nozzle", druckkopf(14, 37, 7.8, .76, 8, (7.9, 18, 3.5))); z("right_nozzle", druckkopf(15, 38, 6.2, .76, 6.4, (6.2, 18.3, 3.5))); z("single_nozzle_n", druckkopf(19, 37, 9.4, .76, 9.4, (11, 15.2, 4.6))); z("single_nozzle_xp", druckkopf(35, 51, 17.8, .8, 17.5, (17.5, 27, 7.4)))
for seite, x in (("left", 13.8), ("right", 10)):
    for art, farbe, rand in (("active", WEISS, WAL), ("unactive", AUS, WELLE)):
        for voll, innen in (("filled", LAGUNE if art == "active" else WAL), ("empty", TIEF)): z(f"{seite}_extruder_{art}_{voll}", druckkopf(24, 62, x, .76, x, (x, 30, 6.6), farbe, rand, innen))

# Spulen: zwischen den Scheiben bleibt es frei, dort liegt die Filamentfarbe.
def ell(x, y, a, b, fuell, strich=None, w=2.0): return f'<ellipse cx="{n(x)}" cy="{n(y)}" rx="{n(a)}" ry="{n(b)}" fill="{fuell}"' + (f' stroke="{strich}" stroke-width="{n(w)}"' if strich else "") + "/>"
def rad(b, h, links, rechts, a, rand, w=2.0, innen="", hinten=None, steg=.8):
    y, r, c = h / 2, h / 2 - w - .6, hinten or a
    return (f"@{b}x{h}" + innen + s(f"M{n(links)} {n(y - r * steg)}H{n(rechts)}M{n(links)} {n(y + r * steg)}H{n(rechts)}", rand, w * .8) + ell(rechts, y, c, r, WEISS, rand, w) + ell(rechts, y, c * .45, r * .62, GISCHT)
            + ell(links, y, a, r, WEISS, rand, w) + ell(links, y, a * .5, r * .5, WAL) + ell(links, y, a * .22, r * .2, TIEF))
for zustand, farbe in (("", AUS), ("_hover", WAL), ("_selected", LAGUNE)):
    z("extra_ams_tray_mid" + zustand, rad(53, 76, 9.7, 45.9, 7.9, farbe, hinten=5.4, steg=.84)); z("extra_ams_tray_left" + zustand, rad(58, 80, 11.4, 47.4, 7.9, farbe, hinten=5.4).replace("@58x80", "@58x80" + q(49, 34.6, 8.6, 10.8, 1.4, GISCHT))); z("extra_ams_tray_right" + zustand, rad(58, 80, 11.4, 47.4, 7.9, farbe, hinten=5.4) + q(.4, 35, 11, 10, 1.4, GISCHT))
def karo(x, y, b, h, feld): return q(x, y, b, h, 0, WEISS) + "".join(q(x + i * feld, y + j * feld, min(feld, b - i * feld), min(feld, h - j * feld), 0, "#C4D3E2") for i in range(math.ceil(b / feld)) for j in range(math.ceil(h / feld)) if (i + j) % 2)
z("ams_wheel_narrow", rad(22, 24, 5.5, 16.8, 3, AUS, 1.1)); z("filament_transparent", rad(22, 23, 5.5, 16.8, 3, AUS, 1.1, karo(5.5, 3.6, 11.3, 15.8, 2.9))); z("filament_dark_transparent", rad(30, 40, 7.2, 23.2, 4.2, AUS, 1.6, karo(7.2, 5.4, 16, 29.2, 4))); z("filament_green", rad(30, 40, 7.2, 23.2, 4.2, AUS, 1.6, q(7.2, 5.4, 16, 29.2, 0, LAGUNE)))

# Duesenwechsler und Zwei-Duesen-Abfrage
def wechselduese(farbe=WEISS, kern=LAGUNE, spitze=KORALLE): return q(2, 1, 16, 12, 2, farbe) + s("M4.6 5H15.4M4.6 9H15.4", kern, 1.5) + q(6, 14.4, 8, 17, 1.2, farbe) + s("M10 17V29", kern, 1.9) + f("M5 32.6H15L11.6 44H8.4Z", spitze)
z("dev_rack_nozzle_normal", "@20x46" + wechselduese()); z("dev_rack_nozzle_empty", "@20x46" + wechselduese(WELLE, TIEF, WELLE)); z("dev_rack_nozzle_error", "@20x46" + wechselduese(WEISS, ROT, ROT)); z("dev_rack_nozzle_unknown", "@20x46" + wechselduese(GISCHT, AUS, AUS))
z("dev_rack_nozzle_print_job", "@14x22" + t(wechselduese(), 2.6, .6, .45)); z("hotend_thumbnail", "@45x67" + t(wechselduese(), 8.4, .6, 1.42)); z("dev_rack_nozzle_error_icon dev_ams_dry_ctr_disable", Z["error"]); z("dev_ams_dry_ctr_enable", Z["completed"])
z("dev_rack_home", HAUS); z("dev_rack_row_up", ring(12, 12, 9.6, WEISS, 2) + pfeil(12, 17, 12, 7, LAGUNE, 2.3, 4))
def zweikopf(links, rechts, einzeln=False, haken_=()):
    """links/rechts: gewaehlt oder nicht; einzeln: die rechte Duese fehlt."""
    z_ = q(8, 8, 92, 78, 12, WELLE) + q(14, 14, 80, 66, 8, TIEF) + welle(32, WAL, 4, 24, 84, 4, 2) + q(100, 54, 12, 22, 3, GISCHT)
    for x, an, fort in ((34, links, False), (74, rechts, einzeln)):
        z_ += t(q(-13, 0, 26, 24, 4, MEER if fort else WEISS) + q(-7, 26, 14, 18, 2, MEER if fort else GISCHT) + f("M-9 46H9L3 62H-3Z", MEER if fort else LAGUNE if an else AUS), x, 62)
        if an: z_ += k(x, 74, 11.5, NACHT) + k(x, 74, 9.6, ALGE) + s(f"M{x - 4.6} 74.4L{x - 1.2} 77.8L{x + 4.8} 70.8", NACHT, 3)
    return "@117x133" + z_
for name, a in (("both_selected", (1, 1)), ("left_selected", (1, 0)), ("right_selected", (0, 1)), ("none_selected", (0, 0)), ("left_selected_single", (1, 0, True)), ("none_selected_single", (0, 0, True))): z("extruder_badge_" + name, zweikopf(*a))
TRAEGER = q(1, 4, 84, 80, 14, WELLE) + q(6, 9, 74, 70, 10, TIEF) + q(85, 62, 12.6, 16, 3, GISCHT); FEST = q(20, 56, 22, 16, 3, AUS) + f("M23 74H39L33 88H29Z", AUS)
z("dev_rack_toolhead_empty", "@98x92" + TRAEGER + FEST); z("dev_rack_toolhead_normal", "@98x102" + TRAEGER + FEST + s("M53 48V34H58.4A4.4 4.4 0 0 1 58.4 42.8H53M58 42.8L62.6 48", WEISS, 2.6) + t(wechselduese(), 47.6, 55, 1))

# Filamentkasten: Schalter, Feuchte, Abgleich
SONNE = lambda c: ring(12, 12, 4.2, c, 2.3) + s("".join(f"M{n(12 + 7.4 * math.cos(a))} {n(12 + 7.4 * math.sin(a))}L{n(12 + 9.8 * math.cos(a))} {n(12 + 9.8 * math.sin(a))}" for a in (i * math.pi / 4 for i in range(8))), c, 2.2)
z("ams_drying", SONNE(AUS)); z("ams_is_drying dev_ams_dry_ctr_heating_icon", SONNE(SAND)); z("ams_arrow", "@20x8" + pfeil(1.4, 4, 18.4, 4, WEISS, 1.3, 3.4)); z("ams_fila_sync", t(spule(), 0, 0, .78) + k(17, 17, 6.8, NACHT) + t(kreislauf(WEISS, LAGUNE), 10.6, 10.6, .53)); z("ams_nozzle_sync", kreislauf() + k(12, 12, 5, NACHT) + duese(12, 12.3, .66, WEISS, KORALLE))
# Stift und Auge liegen auf der Filamentfarbe: mit dunklem Saum sind sie auf hellen und dunklen Farben zu sehen.
SAUM = lambda inhalt: f'<g stroke="{NACHT}" stroke-width="3.4" stroke-linejoin="round">' + re.sub(r'fill="#[0-9A-F]{6}"', f'fill="{NACHT}"', inhalt) + "</g>" + inhalt
z("ams_editable", mitte(SAUM(stift()), .88)); z("ams_readonly", mitte(SAUM(auge()), .9))
for i in range(8): z(f"ams_rfid_{i}", dreh(mitte(s("M20.4 12A8.4 8.4 0 1 1 12 3.6", GISCHT, 2.8) + f("M11.4 -1.2L18 3.6L11.4 8.4Z", LAGUNE), .72), i * 45))
z("ams_refresh_normal", Z["ams_rfid_0"]); z("ams_refresh_selected", Z["ams_rfid_0"].replace(GISCHT, WEISS).replace(LAGUNE, KORALLE)); z("dev_ams_rearrange", mitte(s("M20.4 12A8.4 8.4 0 1 1 12 3.6", KORALLE, 2.8) + f("M11.4 -1.2L18 3.6L11.4 8.4Z", KORALLE), .92))
for i in range(4): z(f"refresh_nozzle_{i + 1}", "@6x10" + t(s("M0 -2.2A2.2 2.2 0 1 1 -2.2 0", LAGUNE, 1.1), 3, 5, 1, i * 90))
Z["refresh_nozzle"] = Z["refresh_nozzle_1"]
for art, c, e in (("normal", WEISS, GISCHT), ("hover", WEISS, LAGUNE), ("press", LAGUNE, LAGUNE)): z("ams_setting_" + art, regler().replace(WEISS, c).replace(LAGUNE, e).replace(KORALLE, e))
TROPFENFORM = Polygon([(12 + 10.6 * math.sin(w) * (math.sin(w / 2) ** 1.25), 13.1 - 9.9 * math.cos(w)) for w in (i * math.pi / 60 for i in range(120))]).buffer(0)
GLYPHE = {"A": "M-2.6 4L0 -4L2.6 4M-1.7 1.4H1.7", "B": "M-2.2 -4V4H.6A2.1 2.1 0 0 0 .6 -.2H-2.2H.3A1.9 1.9 0 0 0 .3 -4Z", "C": "M2.6 -2.6A3.6 4 0 1 0 2.6 2.6", "D": "M-2.4 -4V4H-.4A4 4 0 0 0 -.4 -4Z", "E": "M2.2 -4H-2.2V4H2.2M-2.2 0H1.6",
          "F": "M2.2 -4H-2.2V4M-2.2 0H1.6", "L": "M-2 -4V4H2.2", "P": "M-2.2 4V-4H.4A2.3 2.3 0 0 1 .4 .6H-2.2", "S": "M2.3 -2.8Q1.4 -4 0 -4A2 2 0 0 0 0 0A2 2 0 0 1 0 4Q-1.6 4 -2.4 2.8", "T": "M-2.6 -4H2.6M0 -4V4", "X": "M-2.4 -4L2.4 4M2.4 -4L-2.4 4"}
def wort(text, x, y, g, farbe=WEISS, w=2.0): return "".join(t(s(GLYPHE[c], farbe, w), x + (i - (len(text) - 1) / 2) * 7.4 * g, y, g) for i, c in enumerate(text))
def umriss(form): return "".join("M" + "L".join(f"{n(a)} {n(b)}" for a, b in p.exterior.simplify(.03).coords[:-1]) + "Z" for p in getattr(form, "geoms", [form]))
for i, (buchstabe, hoehe) in enumerate(zip("EDCBA", (2, 7.6, 11.8, 15.8, 19.2)), 1):
    see = Polygon([(x / 4, hoehe + (.8 * math.sin(x / 4 * math.pi / 5) if i > 1 else 0)) for x in range(97)] + [(24, 25), (0, 25)])
    bild = f(umriss(TROPFENFORM), TIEF) + f(umriss(TROPFENFORM.intersection(see)), WAL) + s(umriss(TROPFENFORM), WEISS, 1.5)
    z(f"hum_level{i}_no_num", bild); z(f"hum_level{i}", bild + wort(buchstabe, 12, 14.2, .92, NACHT, 4) + wort(buchstabe, 12, 14.2, .92, WEISS, 2.1))
z("hum_popup_close", kreuz(GISCHT)); z("flush_mode_panel_icon", spule() + marke("minus", ALGE)); z("backup_tips_img", kreislauf()); z("backup_current_use1", haken(WEISS, 3.4)); z("backup_current_use2", haken(NACHT, 3.4))
WEICHE = lambda c: s("M-5 -2.6H-2.4L2.4 2.6H5M-5 2.6H-2.4L2.4 -2.6H5M3.6 -4L5 -2.6L3.6 -1.2M3.6 1.2L5 2.6L3.6 4", c, 1.3)
z("fila_switch", "@17x9" + q(0, 0, 17, 9, 2, WELLE) + t(WEICHE(WEISS), 8.5, 4.5, .84)); z("fila_switch_error", "@33x18" + q(0, 0, 33, 18, 3, ROT) + t(WEICHE(WEISS), 16.5, 9, 1.7))

# Kamera, Aufnahme, Karte: Schalter in der Kopfzeile (38 x 22). Aus = gedeckt, an = Lagune.
def schalter(name, form):
    for zustand, c, e in (("on", WEISS, LAGUNE), ("off", AUS, AUS)): z(f"{name}_{zustand}", "@38x22" + t(form(c, e), 8, 0, .92))
KAMERA = lambda c, e: q(2, 6, 14.4, 12.6, 3, c) + f("M17.6 10.6L22.4 7.4V17.2L17.6 14Z", c) + k(9.2, 12.3, 3.9, TIEF) + k(9.2, 12.3, 2.3, e)
schalter("monitor_vcamera", KAMERA); schalter("monitor_recording", lambda c, e: ring(12, 10.4, 7.4, c, 2.4) + k(12, 10.4, 3.9, e) + s("M6.4 21.4H17.6", c, 2.4))
schalter("monitor_timelapse", lambda c, e: s("M4 12.4A8.4 8.4 0 1 0 7 6", c, 2.4) + f("M9.6 2.4L9.2 9.8L3 6.2Z", e) + s("M12.4 8V12.8L15.6 15", e, 2.2))
z("video_state_on", "@20x14" + t(KAMERA(WEISS, LAGUNE), .6, -2.4, .77)); z("video_state_off", "@20x14" + t(KAMERA(AUS, AUS), .6, -2.4, .77)); z("monitor_camera", "@32x18" + t(KAMERA(WEISS, LAGUNE), 6, -1.8, .88))
z("camera_switch", "@38x22" + t(KAMERA(WEISS, LAGUNE), 1, 3, .74) + pfeil(23, 8, 34, 8, GISCHT, 1.7, 3) + pfeil(34, 14, 23, 14, LAGUNE, 1.7, 3))
KARTE = f("M7.6 2.4H18Q20 2.4 20 4.4V19.6Q20 21.6 18 21.6H6Q4 21.6 4 19.6V6Z", WEISS) + s("M9 5.6V8.6M12.4 5.6V8.6M15.8 5.6V8.6", WAL, 1.9)
for zustand, m in (("normal", "haken"), ("abnormal", "minus"), ("no", "kreuz")): z("sdcard_state_" + zustand, "@38x22" + t((blass(KARTE) if zustand == "no" else KARTE) + marke(m), 8, -.4, .92))
z("media_empty", "@240x160" + t(KAMERA(AUS, AUS), 84, 42, 3) + s("M160 52H176L160 70H176M182 32H192L182 44H192", AUS, 4)); z("media_failed", "@240x160" + t(kreislauf(AUS, AUS), 90, 50, 2.5) + t(s("M12 6V13M12 17.4V17.6", ROT, 3), 103.2, 63.2, 1.4))
BILD = q(2.6, 4, 18.8, 16, 3, WEISS) + k(8, 9, 1.9, SAND) + f("M4.6 17.8L9.6 12.4L12.6 15.4L16 11L19.6 17.8Z", WAL)
z("single_little_photo", BILD); z("dev_hms_diag_loading", "@117x88" + k(58, 44, 34, MEER) + t(BILD, 34, 20, 2) + blase(17, 64, 5) + blase(100, 18, 4) + blase(104, 36, 2.6))

# Uebrige Dialoge
for i in "12":
    ziffer = {"1": "M9.4 8.8L12.4 6.4V17.6M9.4 17.6H15.4", "2": "M8.6 9.4A3.5 3.5 0 0 1 15.4 9.4Q15.4 11.4 8.6 17.4H15.6"}[i]; z("step_" + i, scheibe(ziffer, LAGUNE, NACHT, 2.4)); z(f"step_{i}_ready", scheibe(ziffer, WELLE, GISCHT, 2.4))
ECKE = lambda c, h: "@20x20" + f("M0 0H15Q20 0 20 5V20Z", c) + s("M9.4 6L12 8.6L16.4 3.8", h, 2)
z("badge mapping_item_checked dev_rack_nozzle_selected", ECKE(LAGUNE, NACHT)); z("cali_page_caption_prev", mitte(pfeil(20, 12, 4, 12, WEISS, 2.4, 6), .72)); Z["cali_page_caption_prev_hover"] = Z["cali_page_caption_prev"].replace(WEISS, LAGUNE)
z("bind_device_ping_code", s("M12 4V20M4 12H20", WEISS, 3.6)); z("extrusion_calibrati_open_button", s("M4 9.4V4H9.4M4.6 4.6L10 10M20 14.6V20H14.6M19.4 19.4L14 14", LAGUNE, 2.4) + s("M14.6 4H20V9.4M9.4 20H4V14.6", WEISS, 2.4))
GLIED = s("M-3 -5H-7.6A5 5 0 0 0 -7.6 5H-3M3 -5H7.6A5 5 0 0 1 7.6 5H3", WEISS, 2.2)
z("bind_machine", "@34x14" + t(GLIED + s("M-5 0H5", LAGUNE, 2.2), 17, 7)); z("unbind_machine", "@36x28" + t(GLIED + s("M3 -8.6L-3 8.6", KORALLE, 2.4), 18, 14, 1.1))
for art, text, farbe in (("excel", "XLS", ALGE), ("pdf", "PDF", ROT), ("txt", "TXT", WAL)): z("placeholder_" + art, mitte(zettel(q(2, 11.4, 20, 8, 1.8, farbe) + wort(text, 12, 15.4, .62, NACHT, 2.1)), .5))
z("reduce_triangles", s("M11 3L1.8 20.4H11ZM8 8.8H11M4.9 14.6H11M8 8.8L11 14.6L8 20.4L4.9 14.6L8 8.8M8 20.4L11 14.6", WEISS, 1.3) + f("M13 3L22.2 20.4H13Z", LAGUNE, f' stroke="{LAGUNE}" stroke-width="1.3" stroke-linejoin="round"')); z("step_thumb", "@47x47" + k(23.3, 23.3, 17, WAL) + ring(23.3, 23.3, 16.4, WEISS, 1.6) + s("M17 17.6H29.6M17 23.3H29.6M17 29H29.6", WEISS, 2.4))


def main():
    eigen = set((HIER / "symbole.txt").read_text().splitlines()) if (HIER / "symbole.txt").exists() else set()
    fertig, fehlt = [], []
    for p in sorted(ORIGINAL.glob("*.svg")):
        if (ZIEL / p.name).exists() and p.stem not in eigen and p.stem not in ("param_concentric",): continue  # Logos aus logo.py
        svg = zeichne(p.stem)
        if svg: (ZIEL / p.name).write_text(svg); fertig.append(p.stem)
        else: fehlt.append(p.stem)
    for alt in eigen - set(fertig): (ZIEL / f"{alt}.svg").unlink(missing_ok=True)
    (HIER / "symbole.txt").write_text("\n".join(fertig) + "\n")
    print(len(fertig), "Zeichen geschrieben,", len(fehlt), "ohne eigenes Zeichen")
    if "-v" in sys.argv: print(" ".join(fehlt))

if __name__ == "__main__": main()
