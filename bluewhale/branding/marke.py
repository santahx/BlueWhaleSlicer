#!/usr/bin/env python3
"""Farben und Logos von BlueWhaleSlicer, ohne Orcas Dateien dauerhaft umzubauen.

  marke.py resources QUELLE ZIEL    legt eine Kopie von resources/ an: eigene Logos, Akzentfarbe blau (macht CMake)
  marke.py quelltext blau|orca      tauscht die Akzentfarbe im Quelltext um bzw. zurueck (macht update.sh vor und nach
                                    dem Zusammenfuehren, damit Orca-Aenderungen ohne Konflikt hineinpassen)
"""
import os, pathlib, re, shutil, sys

HIER = pathlib.Path(__file__).resolve().parent
REPO = HIER.parents[1]
# Orca-Ton -> Blauwal-Ton. Jeder Zielton ist einmalig, deshalb laesst sich der Tausch verlustfrei umkehren.
HEX = {"009688": "1F73B7", "009789": "1F74B7", "009687": "1F73B6", "26A69A": "4A97D4", "008172": "1C659F", "00675B": "175A90",
       "E5F0EE": "E5EEF6", "BFE1DE": "BFD9EF", "223C3C": "22344A", "283232": "283039", "33ABA1": "3F8FCB", "52C7B8": "57A8E6",
       "4DB6AC": "5BA3DA", "00C1AE": "2B9BEF", "00FFD4": "9BD4FF", "22BFB0": "4FB0F0", "889600": "B7731F"}
TEXT = {"(0, 150, 136": "(31, 115, 183", "(0,150, 136": "(31,115, 183", "(0, 137, 123": "(28, 104, 165",
        "0.00f, 0.59f, 0.53f": "0.12f, 0.45f, 0.72f",
        "0.f / 255.f, 150.f / 255.f, 136.f / 255.f": "31.f / 255.f, 115.f / 255.f, 183.f / 255.f",
        "0.f, 150.f / 255.f, 136.f / 255.f": "31.f/255.f, 115.f / 255.f, 183.f / 255.f",
        "ImVec4(0, 0.588, 0.533": "ImVec4(0.122, 0.451, 0.718", "ImVec4(0.f, .59f, .53f": "ImVec4(.12f, .45f, .72f",
        "(0.0f, 150.f / 255.0f, 136.0f / 255": "(31.0f / 255.0f, 115.f / 255.0f, 183.0f / 255", "{0, 150, 136}": "{31, 115, 183}",
        "{0.0f, 150.f / 255.0f, 136.0f / 255": "{31.0f / 255.0f, 115.f / 255.0f, 183.0f / 255"}


def tausche(text, zurueck=False):
    paare = {v: k for k, v in TEXT.items()} if zurueck else TEXT
    for a, b in paare.items():
        text = text.replace(a, b)
    farben = {v: k for k, v in HEX.items()} if zurueck else HEX
    muster = re.compile(r"(#|0x(?:FF|ff)?)(" + "|".join(farben) + r")(?![0-9A-Fa-f])", re.I)
    def neu(m):
        ton = farben[m[2].upper()]
        return m[1] + (ton.lower() if m[2] != m[2].upper() else ton)
    return muster.sub(neu, text)


# Der kleine Orca in den Hinweissymbolen (Info, Warnung, Frage, fertig) ist ueberall dieselbe Gruppe aus drei Pfaden.
ORCA_FIGUR = re.compile(r'<path d="M23\.527,29\.084a.*?<path d="M26\.361,28\.441c.*?/>', re.S)
PROGRAMMNAME = re.compile(r"(?<![\w/.-])Orca ?Slicer(?![\w/:])")  # nur sichtbarer Text, keine Pfade und Adressen
WAL_FIGUR = re.compile(r"<svg[^>]*>(.*)</svg>", re.S)


def walfigur(text):
    if not ORCA_FIGUR.search(text): return text
    wal = WAL_FIGUR.search((HIER / "images/OrcaSlicer_gradient.svg").read_text())[1]
    return ORCA_FIGUR.sub(f'<g transform="translate(17.2 16.6) scale(.245)">{wal}</g>', text)


def schreibe(ziel, daten):
    if ziel.is_symlink() or not ziel.exists() or ziel.read_bytes() != daten:
        ziel.parent.mkdir(parents=True, exist_ok=True); ziel.unlink(missing_ok=True); ziel.write_bytes(daten)


def resources(quelle, ziel):
    quelle, ziel = pathlib.Path(quelle).resolve(), pathlib.Path(ziel).resolve()
    eigene = {p.relative_to(HIER).as_posix(): p for o in ("images", "web") for p in (HIER / o).rglob("*") if p.is_file()}
    for sprache in (REPO / "localization/i18n").iterdir():  # Ziel fuer die .mo-Dateien
        if sprache.is_dir(): (ziel / "i18n" / sprache.name).mkdir(parents=True, exist_ok=True)
    bleibt = set()
    for ordner, _, namen in os.walk(quelle):
        for name in namen:
            p = pathlib.Path(ordner, name); rel = p.relative_to(quelle).as_posix(); z = ziel / rel; bleibt.add(rel)
            if rel in eigene:
                continue
            umfaerben = rel.startswith(("images/", "web/")) and p.suffix in (".svg", ".css", ".html", ".js") and not name.endswith(".min.js")
            if umfaerben:
                roh = p.read_bytes()
                try:
                    text = walfigur(tausche(roh.decode("utf-8")))
                    if rel.startswith("web/"): text = PROGRAMMNAME.sub("BlueWhaleSlicer", text)
                    daten = text.encode("utf-8")
                except UnicodeDecodeError: daten = roh
                schreibe(z, daten)
            else:
                a = p.stat()
                if z.exists() and (b := z.stat()).st_size == a.st_size and int(b.st_mtime) == int(a.st_mtime):
                    continue
                z.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(p, z)
    for rel, p in eigene.items():
        bleibt.add(rel); schreibe(ziel / rel, p.read_bytes())
        # Das AppImage-Skript sucht das Logo unter dem Programmnamen.
        zweit = rel.replace("OrcaSlicer", "BlueWhaleSlicer")
        if zweit != rel: bleibt.add(zweit); schreibe(ziel / zweit, p.read_bytes())
    for ordner, _, namen in os.walk(ziel):  # entfallene Dateien entfernen, erzeugte Sprachdateien (.mo) behalten
        for name in namen:
            p = pathlib.Path(ordner, name)
            if p.suffix != ".mo" and not p.relative_to(ziel).as_posix().startswith("tools/") and p.relative_to(ziel).as_posix() not in bleibt:
                p.unlink()


def quelltext(richtung):
    n = 0
    for basis in ("src/slic3r", "src/libslic3r/Color.hpp"):
        b = REPO / basis
        for p in ([b] if b.is_file() else sorted(b.rglob("*"))):
            if p.suffix not in (".cpp", ".hpp", ".mm", ".h"): continue
            roh = p.read_bytes()
            try: alt = roh.decode("utf-8")
            except UnicodeDecodeError: continue
            neu = tausche(alt, richtung == "orca")
            if richtung == "blau" and tausche(neu, True) != tausche(alt, True):
                sys.exit(f"{p}: Tausch waere nicht umkehrbar")
            if neu != alt: p.write_bytes(neu.encode("utf-8")); n += 1
    print(f"{n} Dateien umgefaerbt ({richtung})")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "resources": resources(*sys.argv[2:])
    elif len(sys.argv) == 3 and sys.argv[1] == "quelltext" and sys.argv[2] in ("blau", "orca"): quelltext(sys.argv[2])
    else: sys.exit(__doc__)
