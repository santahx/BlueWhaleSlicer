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
# Akzent und Grautoene von Orcas dunklem Modus (er ist hier das Blauwal-Design, siehe GUI/Bluewhale/Branding.cpp).
HEX = {"009688": "2A8CE6", "009789": "2A8CE7", "009687": "2A8CE5", "26A69A": "4FA9F2", "008172": "3B9CF0", "00675B": "1F7FD9",
       "E5F0EE": "E5EEF6", "BFE1DE": "BFD9EF", "223C3C": "1A5796", "283232": "16497F", "33ABA1": "3F8FCB", "52C7B8": "57A8E6",
       "4DB6AC": "5BA3DA", "00C1AE": "2B9BEF", "00FFD4": "9BD4FF", "22BFB0": "4FB0F0", "889600": "E68C2A",
       "2D2D31": "0B2A4E", "36363C": "1A548F", "36363B": "124072", "36363D": "134173", "2D2D30": "0F3B69", "2D2D29": "153862",
       "3E3E45": "17497E", "4D4D54": "2470B8", "4C4C55": "153861", "54545B": "163F6D", "4A4A51": "153860", "53545A": "4F79A8",
       "242428": "071E3A", "333337": "0E3159", "27272A": "061A33", "3B3B40": "164A7E", "65656A": "6F95BF",
       "818183": "8FB2D6", "818182": "8FB2D7", "B3B3B5": "D5EAFC", "B3B3B4": "D5EAFB", "B2B3B5": "F4FAFF",
       "EFEFF0": "FDFEFF", "E5E5E4": "FAFDFF", "E5E5E5": "F9FDFF", "E5E5E6": "F8FDFF"}
TEXT = {"(0, 150, 136": "(42, 140, 230", "(0,150, 136": "(42,140, 230", "(0, 137, 123": "(31, 116, 200",
        "0.00f, 0.59f, 0.53f": "0.16f, 0.55f, 0.90f",
        "0.f / 255.f, 150.f / 255.f, 136.f / 255.f": "42.f / 255.f, 140.f / 255.f, 230.f / 255.f",
        "0.f, 150.f / 255.f, 136.f / 255.f": "42.f/255.f, 140.f / 255.f, 230.f / 255.f",
        "ImVec4(0, 0.588, 0.533": "ImVec4(0.165, 0.549, 0.902", "ImVec4(0.f, .59f, .53f": "ImVec4(.16f, .55f, .9f",
        "(0.0f, 150.f / 255.0f, 136.0f / 255": "(42.0f / 255.0f, 140.f / 255.0f, 230.0f / 255", "{0, 150, 136}": "{42, 140, 230}",
        "{0.0f, 150.f / 255.0f, 136.0f / 255": "{42.0f / 255.0f, 140.f / 255.0f, 230.0f / 255",
        "54 / 255.0f, 54 / 255.0f, 60 / 255.0f": "18 / 255.0f, 64 / 255.0f, 114 / 255.0f",
        "54 / 255.f, 54 / 255.f, 60 / 255.f": "18 / 255.f, 64 / 255.f, 114 / 255.f",
        "45 / 255.f, 45 / 255.f, 49 / 255.f": "11 / 255.f, 42 / 255.f, 78 / 255.f",
        "43 / 255.0f, 64 / 255.0f, 54 / 255.0f": "28 / 255.0f, 92 / 255.0f, 156 / 255.0f",
        "43 / 255.f, 64 / 255.f, 54 / 255.f": "28 / 255.f, 92 / 255.f, 156 / 255.f",
        "38 / 255.0f, 166 / 255.0f, 154 / 255.0f": "79 / 255.0f, 169 / 255.0f, 242 / 255.0f",
        "38 / 255.f, 166 / 255.f, 154 / 255.f": "79 / 255.f, 169 / 255.f, 242 / 255.f",
        "make_pair(0x6B6B6C": "make_pair(0xA8C4E0", 'wxColour("#6B6B6C")': 'wxColour("#A8C4E0")',
        "(38, 166, 154": "(59, 156, 240", "(48, 221, 112": "(58, 155, 240"}
# Tausch nur in einer Datei, weil der Ton anderswo etwas anderes bedeutet (src/slic3r/GUI/...).
LEISTE = {"wxColour(38, 46, 48)": "wxColour(7, 30, 58)"}
DATEI = {
    "BBLTopbar.cpp": LEISTE, "MainFrame.cpp": LEISTE, "AuiMgr.cpp": LEISTE,
    "Notebook.cpp": {"wxColour(107, 107, 107)": "wxColour(36, 112, 184)", "wxColour(59, 68, 70)": "wxColour(15, 59, 105)"},
    "GUI_App.cpp": {"wxColour(43, 43, 43)": "wxColour(11, 42, 78)", "wxColour(84, 84, 91)": "wxColour(36, 112, 184)", "wxColour(115, 220, 103)": "wxColour(61, 220, 151)"},
    "GLCanvas3D.cpp": {"{ 0.329f, 0.329f, 0.353f, 1.0f }": "{ 0.071f, 0.129f, 0.196f, 1.0f }", "ImVec4(.13f, .13f, .15f, .5f)": "ImVec4(.04f, .16f, .31f, .8f)",
                       "ImVec4(0.23f, 0.23f, 0.23f, 1.f)": "ImVec4(0.11f, 0.36f, 0.61f, 1.f)", "IM_COL32(30, 30, 30, 100)": "IM_COL32(7, 30, 58, 110)", "ImVec4(.9f, .9f, .9f, 1": "ImVec4(1.f, 1.f, 1.f, 1"},
    "SideButton.cpp": {"append(0xFEFEFE": "append(0xFFFFFC", "append(0x6B6B6B": "append(0x17497E", "append(0xACACAC": "append(0x8FB2D5"},
    "ImGuiWrapper.cpp": {"{ 0.333f, 0.333f, 0.333f, 1.0f }": "{ 0.09f, 0.286f, 0.494f, 1.0f }", "{ 0.4f, 0.4f, 0.4f, 1.0f }": "{ 0.141f, 0.439f, 0.722f, 1.0f }",
                         "{ 0.1f, 0.1f, 0.1f, 0.8f }": "{ 0.027f, 0.118f, 0.227f, 0.8f }",
                         "84 / 255.0f, 84 / 255.0f, 90 / 255.0f": "28 / 255.f, 92 / 255.0f, 156 / 255.0f", "62 / 255.0f, 62 / 255.0f, 69 / 255.0f": "18 / 255.f, 64 / 255.0f, 114 / 255.0f",
                         "{ 0.24f, 0.24f, 0.27f, 1.0f }": "{ 0.11f, 0.36f, 0.61f, 1.0f }", "{ 57  / 255.f, 60  / 255.f, 66  / 255.f, 1.f }": "{ 11  / 255.f, 42  / 255.f, 78  / 255.f, 1.f }",
                         "{ 0.f       , 103 / 255.f, 91  / 255.f, 1.f }": "{ 31 / 255.f, 127 / 255.f, 217 / 255.f, 1.f }", "{ 0.f       , 129 / 255.f, 114  / 255.f, 1.f }": "{ 59 / 255.f, 156 / 255.f, 240 / 255.f, 1.f }",
                         "{ 0.f, 156 / 255.f, 136 / 255.f, 0.25f }": "{ 39 / 255.f, 211 / 255.f, 232 / 255.f, 0.25f }"},
    "IMSlider.cpp": {"IM_COL32(65, 65, 71, 255)": "IM_COL32(18, 64, 114, 255)", "IM_COL32(45, 45, 49, 255)": "IM_COL32(7, 30, 58, 255)"},
    "3DScene.cpp": {"{ 0.8f, 0.8f, 0.8f, 1.0f }": "{ 0.851f, 0.902f, 0.949f, 1.0f }"},
    "Color.hpp": {"{ 255 / 255.f, 60  / 255.f, 91  / 255.f}": "{ 255 / 255.f, 59  / 255.f, 92  / 255.f}", "{ 100 / 255.f, 200 / 255.f, 24  / 255.f}": "{ 61 / 255.f, 220 / 255.f, 151  / 255.f}",
                  "{ 47  / 255.f, 136 / 255.f, 233 / 255.f}": "{ 61  / 255.f, 155 / 255.f, 233 / 255.f}"},
    # Linienarten der Vorschau nach Nicolas' Tabelle, die uebrigen passend dazu.
    "ViewerImpl.cpp": {a + " }, // " + n: b + " }, // " + n for n, a, b in (
        ("None", "{ 230, 179, 179", "{ 191, 227, 255"), ("Perimeter", "{ 255, 230,  77", "{ 255, 201,  77"), ("ExternalPerimeter", "{ 255, 125,  56", "{ 255, 138,  92"),
        ("OverhangPerimeter", "{  31,  31, 255", "{ 255,  59,  92"), ("InternalInfill", "{ 176,  48,  41", "{ 157, 123, 255"), ("SolidInfill", "{ 150,  84, 204", "{ 122,  86, 224"),
        ("TopSolidInfill", "{ 240,  64,  64", "{ 196, 160, 255"), ("Ironing", "{ 255, 140, 105", "{ 255, 179, 217"), ("BridgeInfill", "{  77, 128, 186", "{ 232,  74, 170"),
        ("GapFill", "{ 255, 255, 255", "{ 255, 255, 254"), ("Skirt", "{   0, 135, 110", "{  61, 155, 233"), ("SupportMaterial", "{   0, 255,   0", "{  61, 220, 151"),
        ("SupportMaterialInterface", "{   0, 128,   0", "{  31, 158, 106"), ("WipeTower", "{ 179, 227, 171", "{ 183, 226, 205"), ("BottomSurface", "{ 102,  92, 199", "{  98,  68, 190"),
        ("InternalBridgeInfill", "{  77, 128, 186", "{ 190,  62, 150"), ("Brim", "{   0,  59, 110", "{  47, 110, 190"), ("SupportTransition", "{   0,  64,   0", "{  20, 110,  74"),
        ("Travels", "{  56,  72, 155", "{  39, 211, 232"))},
    "3DBed.cpp": {"{ 0.255f, 0.255f, 0.283f, 1.0f }": "{ 0.016f, 0.063f, 0.122f, 1.0f }"},
    "2DBed.cpp": {"wxColour(45, 45, 49)": "wxColour(11, 42, 78)"},
    "PartPlate.cpp": {"{ 0.2666f, 0.2784f, 0.2784f, 1.0f }": "{ 0.016f, 0.063f, 0.122f, 1.0f }", "{ 0.384f, 0.384f, 0.412f, 1.0f }": "{ 0.031f, 0.094f, 0.169f, 1.0f }",
                      "{ 0.431f, 0.431f, 0.463f, 1.0f }": "{ 0.071f, 0.188f, 0.325f, 1.0f }", "{ 0.298f, 0.298f, 0.3333f, 1.0f}": "{ 0.086f, 0.227f, 0.388f, 1.0f}"},
}
# Nur in den Webseiten (Startseite, Einrichtung, Dialoge).
WEB = {"1B1C1E": "06182F", "161817": "06192F", "939594": "2470B9", "2A313A": "124071", "464646": "1C5C9B", "626262": "2A6BB1"}


def tausche(text, zurueck=False, datei="", web=False):
    paare = {**DATEI.get(datei, {}), **TEXT}
    if zurueck: paare = {v: k for k, v in paare.items()}
    for a, b in paare.items():
        text = text.replace(a, b)
    farben = {v: k for k, v in HEX.items()} if zurueck else {**HEX, **WEB} if web else HEX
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


def webseite(text, rel):
    """Webseiten zeigen immer das Blauwal-Design, egal was das System meldet; web-zusatz/ haengt eigene Regeln an."""
    if "elegoolink" not in rel:
        text = text.replace("(prefers-color-scheme: dark)", "all").replace("(prefers-color-scheme: light)", "(max-width: 0px)")
    zusatz = HIER / "web-zusatz" / rel
    return text + zusatz.read_text() if zusatz.exists() else text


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
                    text = walfigur(tausche(roh.decode("utf-8"), web=rel.startswith("web/")))
                    if rel.startswith("web/"): text = webseite(PROGRAMMNAME.sub("BlueWhaleSlicer", text), rel)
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
    for basis in ("src/slic3r", "src/libslic3r/Color.hpp", "src/libvgcode/src/ViewerImpl.cpp"):
        b = REPO / basis
        for p in ([b] if b.is_file() else sorted(b.rglob("*"))):
            if p.suffix not in (".cpp", ".hpp", ".mm", ".h") or "Bluewhale" in p.parts: continue
            roh = p.read_bytes()
            try: alt = roh.decode("utf-8")
            except UnicodeDecodeError: continue
            neu = tausche(alt, richtung == "orca", p.name)
            if richtung == "blau" and tausche(neu, True, p.name) != tausche(alt, True, p.name):
                sys.exit(f"{p}: Tausch waere nicht umkehrbar")
            if neu != alt: p.write_bytes(neu.encode("utf-8")); n += 1
    print(f"{n} Dateien umgefaerbt ({richtung})")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "resources": resources(*sys.argv[2:])
    elif len(sys.argv) == 3 and sys.argv[1] == "quelltext" and sys.argv[2] in ("blau", "orca"): quelltext(sys.argv[2])
    else: sys.exit(__doc__)
