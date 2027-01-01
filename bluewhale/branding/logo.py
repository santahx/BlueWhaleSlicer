#!/usr/bin/env python3
"""Zeichnet alle BlueWhaleSlicer-Logos neu und legt sie nach images/ (Namen wie in Orcas resources/images).
Braucht: pip install fonttools cairosvg pillow. Nur noetig, wenn sich das Logo aendert; das Ergebnis liegt im Repository."""
import io, pathlib
import cairosvg
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from PIL import Image

HIER = pathlib.Path(__file__).resolve().parent
ZIEL = HIER / "images"
FONTS = HIER.parents[1] / "resources/fonts"
TIEF, WAL, HELL, AKZENT, GRAU = "#0E2F4F", "#3D9BE9", "#DCEEFB", "#1F73B7", "#949494"

# Blauwal in einem Feld von 64 x 64. Die Kehlfurchen sind zugleich die Drucklagen, der Blas ist ein Filamentfaden.
KOERPER = ("M6 38C6 26 16 20.5 27 21C38 21.5 42.5 30 48.3 27.6C51 26.4 51.6 23.6 50.9 20.7C47.2 20.2 44.6 17.6 44.2 13.6"
           "C48 13.1 51.4 14.5 53 17.5C54.3 14.5 57.4 12.6 61 12.6C61 17 59 20.2 55.7 21.2C57.2 29 54 39 45 45"
           "C37 50.5 24 51.5 15.5 48C9.5 45.5 6 42.5 6 38Z")
BAUCH = "M6.4 40.2C16 43.8 31 42.6 45.9 44.4C37 50.5 24 51.5 15.5 48C10.4 45.9 7.2 43.4 6.4 40.2Z"
LAGEN = ["M9.6 44C19 46 30 45 42 46.3", "M14 47.1C21 48.3 28.5 47.5 36 48.4"]
FLOSSE = "M26 41.5C27.5 45.8 31 50.2 36.6 52.4C37.6 48 35.4 43.4 32 41.6Z"
BLAS = "M22.5 17.5C22.5 12.5 18.8 11.4 16.4 12.9M22.5 17.5C22.5 11 26.4 9.2 29.4 11"


def wal(koerper=WAL, hell=HELL, flosse="#2A7CC4", auge=TIEF, strich="#8FC1E8"):
    linien = "".join(f'<path d="{d}" fill="none" stroke="{strich}" stroke-width="1" stroke-linecap="round"/>' for d in LAGEN)
    return (f'<path d="{BLAS}" fill="none" stroke="{hell}" stroke-width="2.2" stroke-linecap="round"/>'
            f'<path d="{KOERPER}" fill="{koerper}"/><path d="{BAUCH}" fill="{hell}"/>{linien}'
            f'<path d="{FLOSSE}" fill="{flosse}"/><circle cx="14.5" cy="36.4" r="1.7" fill="{auge}"/>')


def feld(inhalt, grund=TIEF, rund=14):
    return f'<rect width="64" height="64" rx="{rund}" fill="{grund}"/>{inhalt}'


def svg(b, h, inhalt, feldmass=None):
    vb = feldmass or f"0 0 {b} {h}"
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{b}" height="{h}" viewBox="{vb}">{inhalt}</svg>'


def schrift(text, x, y, hoehe, farbe, datei="Sarabun-SemiBold.ttf", sperrung=0.0):
    """Text als Umriss, weil der SVG-Leser der Anwendung keine Schrift zeichnet. y ist die Grundlinie."""
    f = TTFont(FONTS / datei); gs, cm = f.getGlyphSet(), f.getBestCmap()
    bp = BoundsPen(gs); gs[cm[ord("B")]].draw(bp); s = hoehe / bp.bounds[3]
    teile = []
    for z in text:
        g = gs[cm[ord(z)]]; p = SVGPathPen(gs, ntos=lambda v: f"{v:.2f}".rstrip("0").rstrip("."))
        g.draw(TransformPen(p, (s, 0, 0, -s, x, y))); teile.append(p.getCommands()); x += g.width * s + sperrung
    return f'<path d="{"".join(teile)}" fill="{farbe}"/>', x - sperrung


def gruppe(inhalt, x, y, s):
    return f'<g transform="translate({x} {y}) scale({s})">{inhalt}</g>'


def schriftzug(x, y, hoehe, dunkel):
    a, x1 = schrift("Blue", x, y, hoehe, "#5FB0F0" if dunkel else AKZENT)
    b, x2 = schrift("Whale", x1 + hoehe * .05, y, hoehe, "#FFFFFF" if dunkel else TIEF)
    c, x3 = schrift("SLICER", x + hoehe * .04, y + hoehe * .86, hoehe * .44, GRAU, sperrung=hoehe * .24)
    return a + b + c, max(x2, x3)


def main():
    ZIEL.mkdir(exist_ok=True)
    def schreib(name, text): (ZIEL / name).write_text(text + "\n")
    icon = svg(64, 64, feld(wal()))
    schreib("OrcaSlicer.svg", icon)
    for n in ("OrcaSlicer_gradient.svg", "OrcaSlicer_gradient_narrow.svg", "studio_logo.svg"):
        schreib(n, svg(64, 64, wal(strich="#6FAEDF"), "3 5 60 50"))
    schreib("OrcaSlicer_gradient_circle.svg", svg(64, 64, feld(gruppe(wal(), 6.5, 6.2, .8), rund=32)))
    schreib("OrcaSlicer_gray.svg", svg(64, 64, wal("#8C8C8C", "#D9D9D9", "#6F6F6F", "#4A4A4A", "#B0B0B0"), "3 5 60 50"))
    for dunkel, endung, kopf in ((False, "light", ""), (True, "dark", "_dark")):
        zug, rechts = schriftzug(92, 40, 27, dunkel)
        schreib(f"OrcaSlicer_horizontal_{endung}.svg", svg(round(rechts) + 2, 80, gruppe(feld(wal()), 0, 0, 1.25) + zug))
        zug, rechts = schriftzug(0, 0, 40, dunkel)
        breite = 100 + 22 + rechts; links = (560 - breite) / 2
        schreib(f"OrcaSlicer_about{kopf}.svg", svg(560, 125, gruppe(feld(wal()), links, 12.5, 100 / 64) + gruppe(zug, links + 122, 62, 1)))
        zug, rechts = schriftzug(0, 0, 46, dunkel)
        schreib(f"splash_logo{kopf}.svg", svg(480, 480, gruppe(feld(wal()), 140, 80, 200 / 64) + gruppe(zug, (480 - rechts) / 2, 360, 1)))
    def png(px, quelle=icon): return Image.open(io.BytesIO(cairosvg.svg2png(quelle.encode(), output_width=px, output_height=px))).convert("RGBA")
    for name, px in (("OrcaSlicer.png", 154), ("OrcaSlicerTitle.png", 154), ("OrcaSlicer_154.png", 154), ("OrcaSlicer_154_title.png", 184),
                     ("OrcaSlicer_32px.png", 32), ("OrcaSlicer_64.png", 64), ("OrcaSlicer_128px.png", 128), ("OrcaSlicer_192px.png", 192), ("OrcaSlicer-mac_128px.png", 128)):
        png(px).save(ZIEL / name)
    frei = svg(64, 64, wal(strich="#6FAEDF")); png(192, frei).save(ZIEL / "OrcaSlicer_192px_transparent.png")
    png(192, (ZIEL / "OrcaSlicer_gray.svg").read_text()).save(ZIEL / "OrcaSlicer_192px_grayscale.png")
    gross = png(256)
    gross.save(ZIEL / "OrcaSlicer.ico", sizes=[(n, n) for n in (16, 32, 48, 64, 128, 256)])
    gross.save(ZIEL / "OrcaSlicerTitle.ico", sizes=[(154, 154)])
    gross.save(ZIEL / "OrcaSlicer-mac_256px.ico", sizes=[(256, 256)])
    png(1024).save(ZIEL / "OrcaSlicer.icns")

    # Gruene Bilder der Start- und Einrichtungsseiten: Gruenanteil je Bildpunkt durch Blau ersetzen.
    orca = HIER.parents[1] / "resources/web"
    for rel in ("homepage/img/i4.png", "homepage/img/i5.png", "guide/11/earth.png", "guide/11/tip.png", "model/img/null.png", "model/img/null2.png"):
        bild = Image.open(orca / rel).convert("RGBA"); punkte = bild.load()
        for x in range(bild.width):
            for y in range(bild.height):
                r, g, b, a = punkte[x, y]; anteil = (g - r) / 150
                if anteil > .05: punkte[x, y] = (round(r + 31 * anteil), round(g - 35 * anteil), min(255, round(b + 47 * anteil)), a)
        (HIER / "web" / rel).parent.mkdir(parents=True, exist_ok=True); bild.save(HIER / "web" / rel, optimize=True)
    (HIER / "web/image").mkdir(exist_ok=True)
    png(154).save(HIER / "web/image/logo.png"); png(406).save(HIER / "web/image/logo2.png")
    # Orcas Symbol fuer das konzentrische Muster zeigt einen Orca, hier sind es Ringe.
    ringe = "".join(f'<rect x="{1.5 + i}" y="{1.5 + i}" width="{21 - 2 * i}" height="{21 - 2 * i}" rx="{max(2, 6 - i / 2)}" fill="none" '
                    f'stroke="{GRAU if i == 0 else AKZENT}" stroke-linejoin="round"/>' for i in (0, 3, 6, 9))
    schreib("param_concentric.svg", svg(24, 24, ringe))


if __name__ == "__main__":
    main()
