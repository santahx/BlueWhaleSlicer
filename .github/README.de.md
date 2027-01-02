<div align="center">

<img src="images/whale.png" alt="Logo von BlueWhaleSlicer: ein Blauwal" width="140">

# BlueWhaleSlicer

**Ein Slicer für den 3D-Druck, der gegen Risse zwischen den Schichten arbeitet.**

Auf Grundlage von [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) 2.5.5 · Lizenz: [AGPL-3.0](../LICENSE.txt)

[English](README.md)

</div>

Hohe Teile reißen gern zwischen zwei Schichten, weil jede neue Schicht schrumpft und an den unteren zieht.
BlueWhaleSlicer rechnet aus, wo das passiert, zeigt dir die Stellen und steuert dagegen. Alles andere ist OrcaSlicer, mit
seinen Kalibrierungen, Druckerprofilen und Einstellungen.

## Was neu ist

### Sehen, wo ein Teil reißen könnte

![Eine Box in der Vorschau, die Ecken sind rot als Spannungsrisiko markiert](images/stress-risk.png)

Nach dem Slicen zeigt die Vorschau gefährdete Stellen in Rot, als Linientyp **Spannungsrisiko**. Vor dem Drucken warnt
BlueWhaleSlicer dich außerdem: Es nennt die Stelle, an der ein Teil reißen oder sich vom Bett lösen kann, und empfiehlt, was hilft.
Die Warnung ist ab Werk an. Du kannst sie im Reiter **Struktur** ausschalten.

### Spannungsausgleich

<img src="images/stress-balancing.png" alt="Die Einstellungen für entlastende Füllung und Spannungsausgleich" width="420">

Zwei Haken in den Prozesseinstellungen, Reiter **Struktur**:

- **Spannungsausgleich** wählt Lüfter, Düsen- und Betttemperatur für jedes Teil, in Grenzen, die du festlegst.
- **Entlastende Füllung** hält die Füllung von zu stark gezogenen Wänden fern. Das geht mit jedem Füllmuster.

Beides ist ab Werk aus. Solange es aus ist, kommt derselbe G-Code heraus wie bei OrcaSlicer.

### Auf deinem Drucker kalibrieren

![Drei einzelne Streifen auf dem Druckbett, jeder mit einem Griff](../docs/stress-calibration/bild_1.png)

Drei Streifen, ohne, mit halber und mit voller Formel, zeigen, wie viel Spannung dein Kunststoff aufbaut und ob die Formel sie
senkt. Das dauert rund 1 Stunde und braucht 10 g. Du lässt sie auf dem Bett abkühlen, biegst die Platte, bis sie frei sind, und
misst mit einem Keil, der mitgedruckt wird: einmal gleich und einmal nach einer Stunde. Dann trägst du die Zahlen ein, und der Spannungsausgleich passt Lüfter, Düse und Bett an deinen
Drucker an. **Das geht mit jedem Material.**
**[Anleitung mit Bildern, Schritt für Schritt](../docs/stress-calibration/README.de.md)**

### Eigenes Aussehen

Dunkelblau statt Schwarz, mit eigenen Symbolen rund ums Meer.

## Gut zu wissen

- **Gerechnet, nicht bewiesen.** Die Formel stammt aus einer Simulation. Eine Messreihe, die zeigt, wie viel sie an echten
  Teilen bringt, gibt es noch nicht.
- **Für alle Materialien.** Ausgleich, rote Stellen und Kalibrierung richten sich nach dem Typ deines Filaments, von PLA über
  PETG, ABS und Nylon bis Polypropylen. Am genauesten gerechnet ist PETG, bei den anderen Kunststoffen hilft die Kalibrierung
  umso mehr.
- **Nur unter Linux gebaut und ausprobiert.** Windows und macOS sind ungetestet.
- **Zum Herunterladen.** Fertige Versionen liegen unter [Releases](https://github.com/santahx/BlueWhaleSlicer/releases/latest).

## Unter Linux bauen

Du brauchst Docker, etwas Geduld und viel freien Speicherplatz. Auf deinem Rechner wird außer dem Container nichts
installiert.

```shell
git clone https://github.com/santahx/BlueWhaleSlicer.git
cd BlueWhaleSlicer
bluewhale/docker/bws.sh image       # einmal: der Container
bluewhale/docker/bws.sh deps        # einmal: die Bibliotheken, dauert lange
bluewhale/docker/bws.sh tbb         # einmal: eine Bibliothek ohne LTO
bluewhale/docker/bws.sh configure
bluewhale/docker/bws.sh build OrcaSlicer
bluewhale/docker/bws.sh paket       # packt das AppImage
```

Danach wird nur noch übersetzt, was sich geändert hat.

## Mehr dazu

- [So funktioniert der Spannungsausgleich](../docs/HLSD/stress-balance.md) (englisch)
- [Hinweise zu Bau, Updates und Aussehen](../bluewhale/LIESMICH.md)
- [Die ursprüngliche README von OrcaSlicer](../README.md) und das [OrcaSlicer-Wiki](https://www.orcaslicer.com/wiki), das alle
  anderen Einstellungen erklärt (beides englisch)

## Dank und Lizenz

BlueWhaleSlicer ist ein unabhängiger Ableger. Er wird nicht vom OrcaSlicer-Team gemacht oder betreut, melde Fehler deshalb
bitte nicht dort.

Er baut auf der Arbeit von [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer),
[Bambu Studio](https://github.com/bambulab/BambuStudio), [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer),
[SuperSlicer](https://github.com/supermerill/SuperSlicer) und [Slic3r](https://github.com/Slic3r/Slic3r) auf und auf allen, die
daran mitgewirkt haben. Wie sie steht er unter der
[GNU Affero General Public License, Version 3](../LICENSE.txt). Die Lizenzhinweise in der
[README von OrcaSlicer](../README.md#license) gelten auch hier.
