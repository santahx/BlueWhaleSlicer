# BlueWhaleSlicer

BlueWhaleSlicer ist OrcaSlicer mit einem Zusatz: Er verteilt die Spannung im Druckteil so, dass es an den Schichtlinien
nicht reißt. Alles Eigene liegt in eigenen Ordnern, damit sich neue Orca-Versionen weiter übernehmen lassen.
OrcaSlicer, Bambu Studio, PrusaSlicer und Slic3r bleiben als Urheber genannt; die Lizenz ist wie dort AGPL-3.0.

## Was dazugekommen ist

- **Prozess, Reiter Struktur (Strength), Spannungsausgleich:** wählt Lüfter, Düse und Bett je Teil, mit Werten für jedes Material.
- **Ebenda, Entlastende Füllung:** hält jedes Füllmuster von stark gezogenen Wänden fern.
- **Kalibrierung, Spannungskalibrierung:** drei einzelne Streifen, rund 1 Stunde und 11 g, gemessen mit einem
  Messkeil, den man nur einmal druckt. Kurze Bilder stehen im Fenster,
  die ganze Anleitung in `docs/stress-calibration/README.de.md`.
- **Warnung vor Rissen und gelösten Teilen:** nennt vor dem Drucken die gefährdete Stelle. Sie ändert nichts am G-Code.

Ab Werk ist nur die Warnung an, sie lässt sich abschalten. Die Wirkung ist gerechnet, nicht gemessen. Genaueres steht in
`docs/HLSD/stress-balance.md`.

## Bauen

    bluewhale/docker/bws.sh image       # einmal: Container
    bluewhale/docker/bws.sh deps        # einmal: Bibliotheken, dauert lange
    bluewhale/docker/bws.sh tbb         # einmal: eine Bibliothek ohne LTO, sonst kann clang nicht linken
    bluewhale/docker/bws.sh configure
    bluewhale/docker/bws.sh build OrcaSlicer fff_print_tests
    bluewhale/docker/bws.sh test -R StressBalance
    bluewhale/docker/bws.sh paket       # fertiges Programm als AppImage

Der Bauordner bleibt erhalten (`BWS_CACHE`, sonst `~/.cache/bluewhale-build`). Danach wird nur Geändertes übersetzt.

## Neue Orca-Version übernehmen

    bluewhale/update.sh                 # zeigt die neuesten Versionen
    bluewhale/update.sh v2.5.6          # übernimmt eine davon

Das Skript stellt für die Zusammenführung kurz Orcas Farben her, damit es dort keine Konflikte gibt. Eigene Stellen in
Orcas Dateien sind mit `BlueWhale` markiert.

## Aussehen

`branding/logo.py` zeichnet die Logos, `branding/marke.py` legt beim Bauen eine Kopie von
`resources/` an: eigene Logos, Blau statt Grün, Wal statt Orca in den Hinweissymbolen, Programmname in den Webseiten.

`branding/symbole.py` zeichnet den Symbolsatz zum Thema Meer (braucht `shapely`), `branding/web-zusatz/` hängt eigene Regeln
an die Webseiten an, `src/slic3r/GUI/Bluewhale/Theme.cpp` färbt Menüs und Dateifenster. Das Thema ist Orcas dunkle
Ansicht mit eigenen Farben und immer eingeschaltet. Farben ändern: `marke.py quelltext orca`, Tabellen in `marke.py`
anpassen, `marke.py quelltext blau`.

## Auf einem Rechner aktualisieren

    bash bluewhale/einrichten.sh --nur-programm BlueWhaleSlicer.AppImage

Ohne `--nur-programm` werden die Einstellungen neu aus Orca kopiert.
