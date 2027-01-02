# Spannungskalibrierung, Schritt für Schritt

[English](README.md)

Hohe Teile reißen gern zwischen zwei Schichten, weil der Kunststoff schrumpft und zieht. Der Spannungsausgleich im
BlueWhaleSlicer wirkt dagegen. Diese Kalibrierung zeigt, ob er auf **deinem** Drucker mit **deinem** Filament wirkt.

Du druckst drei Streifen und misst sie zweimal mit einem Keil, der gleich mitgedruckt wird. Das geht mit jedem Material, siehe
[Andere Kunststoffe](#andere-kunststoffe).

| | |
| --- | --- |
| Zeit | rund 1 Stunde Druck, danach abkühlen lassen, messen und nach 1 Stunde noch einmal messen |
| Filament | rund 10 g, jedes Material |
| Druckbett | bei den meisten Druckern mindestens 170 x 200 mm, das Fenster prüft es |
| Werkzeug | der Messkeil, er wird mitgedruckt. Halte etwas Klebeband bereit, falls sich ein Griff löst. |

## 1. Streifen drucken

![Drei einzelne Streifen, jeder mit einem Griff, beim ersten liegt der Messkeil](bild_1.png)

Wähle dein Filament und deinen Prozess und öffne im Menü Kalibrierung die **Spannungskalibrierung**.

Klicke auf **Streifen anlegen**, slice und drucke. Die Platte muss leer und sauber sein. Der Messkeil liegt neben Streifen 1. Ist er
später mal weg, druckst du ihn mit **Nur den Messkeil anlegen** einzeln nach.

Die Streifen werden nacheinander gedruckt. Vor dem zweiten und dritten wartet der Kopf kurz neben den Teilen, zieht zwei Linien und
macht so die Düse sauber. Auf dem Drucker stehen die Streifen weiter auseinander als im Bild, damit der Kopf vorbeipasst.

Die Auswertung ist für das übliche Bett deines Materials gerechnet, bei PETG sind das 80 °C. Steht im Filament ein deutlich
anderer Wert, fragt das Fenster nach. Die Nummern stehen auf den Griffen:

- **Streifen 1** ist ohne die Formel gedruckt.
- **Streifen 2** ist mit halber Formel gedruckt.
- **Streifen 3** ist mit voller Formel gedruckt.

## 2. Erst ganz abkühlen lassen, dann biegen

![Die Platte ist gebogen, die Füße lösen sich, die Griffe bleiben](bild_2.png)

**Lass alles auf dem Druckbett ganz abkühlen.** Nimm vorher nichts ab und biege nichts. Löst sich ein Streifen dabei
schon von selbst, lass ihn einfach liegen und miss ihn noch nicht.

Nimm erst danach die Platte vom Drucker und biege sie, bis alle drei Streifen bis zum Griff frei sind. Der Messkeil
löst sich dabei auch. Nur wenn alle Füße frei sind, zeigt sich die ganze Spannung. **Die Griffe bleiben auf der Platte kleben.** Zieh nicht an den
Streifen.

## 3. Füße prüfen

![Links: alle Füße sind frei. Rechts: ein Fuß klebt noch](bild_3.png)

Unter allen drei Streifen müssen alle Füße ab sein. Ein Fuß, der noch klebt, hält den Streifen unten, und die Zahl stimmt nicht.
Biege die Platte dort noch ein wenig oder schieb einen dünnen Spachtel vorsichtig unter den Fuß.

Hat sich ein Griff auch gelöst? Dann kleb ihn mit Klebeband fest auf. Nur den Griff, nicht den Streifen. Leg die Platte danach flach hin.

## 4. Keil unter den letzten Fuß schieben

![Der Messkeil wird mit der flachen Seite voran unter den letzten Fuß geschoben](bild_4.png)

Miss gleich, sobald bei allen drei Streifen alle Füße frei sind. Fang mit Streifen 1 an. Schieb den Keil mit der flachen Seite
voran unter den letzten Fuß, bis er anstößt. Heb den Streifen dabei nicht an.

## 5. Zahl ablesen

![Die erste Zahl, die vor dem Fuß zu sehen ist, ist eingekreist](bild_5.png)

Lies die **erste Zahl ab, die du vor dem Fuß siehst**. Im Bild ist es die 11. Die Stufe, auf der der Fuß steht, ist verdeckt,
das rechnet der Slicer mit ein. Passt der ganze Keil darunter, trag 19 ein. Dasselbe machst du bei Streifen 2 und 3.

## 6. Nach einer Stunde noch einmal messen

![Die Platte liegt flach, eine Uhr zeigt eine Stunde, der Keil liegt bereit](bild_6.png)

Lass die Platte flach liegen und miss alle drei Streifen nach etwa einer Stunde noch einmal, gern auch erst am nächsten Morgen.

- Die **erste Messung** zeigt die Spannung aus dem Druck.
- Die **zweite Messung** zeigt, wie weit sich das fertige Teil beim weiteren Abkühlen noch verzieht. Das ist wichtig für
  technische Teile, die genau passen müssen.

## 7. Zahlen eintragen

Öffne die **Spannungskalibrierung** noch einmal, trag beide Reihen und die Raumtemperatur ein und klicke auf **Auswerten und
übernehmen**. Eine Reihe allein reicht auch, die andere bleibt dann leer. Vergleiche in jeder Reihe Streifen 1 mit Streifen 3:

| Streifen 1 minus Streifen 3 | Bedeutung |
| --- | --- |
| 3 oder mehr | Die Formel wirkt. |
| 2 | Unklar. Noch einmal messen. |
| 1, 0 oder weniger | Keine Wirkung zu sehen. |

Wirkt die Formel in den beiden Messungen verschieden stark, zählt die schwächere Wirkung. So hält das Teil beim Drucken und beim
Abkühlen. Das Fenster zeigt außerdem, um wie viel Millimeter sich jeder Streifen in der Zwischenzeit noch verzogen hat und was
sich bei einem Beispielteil ändert. Sagst du Ja, rechnet der Spannungsausgleich ab dann mit deinem Wert.
Der Wert gehört zu diesem Material. Speichere deshalb für jedes Material einen eigenen Prozess.

Du kannst die Zahlen auch direkt im Prozess eintragen: Reiter **Struktur**, Haken bei **Spannungsausgleich**. Darunter erscheinen
sechs Felder: drei für die erste und drei für die zweite Messung. Sobald eine Messung vollständig ist, wird die Wirkung der Formel angepasst.

## Vor dem Drucken gewarnt werden

Setz im Reiter **Struktur** den Haken bei **Vor Rissen und gelösten Teilen warnen**. Dann prüft der Slicer jedes Teil nach dem Slicen.
Ist eines gefährdet, nennt er vor dem Drucken oder Speichern die Stelle und empfiehlt, zu kalibrieren und den Spannungsausgleich
einzuschalten. Du entscheidest: Mit **Trotzdem fortfahren** druckst du wie bisher.

## Wenn etwas nicht passt

| Was du siehst | Was du tust |
| --- | --- |
| Streifen 2 liegt nicht zwischen Streifen 1 und 3 | Prüfen, ob noch ein Fuß klebt, dann alle drei neu messen. |
| Das Ergebnis ist zweimal unklar | Die Streifen noch einmal drucken. Einzelne Drucke streuen. |
| Ein Griff wackelt | Mit Klebeband festkleben und diesen Streifen neu messen. |
| Ein Fuß in der Mitte ist abgebrochen | Das ist egal. Es zählen nur der Griff und der letzte Fuß jedes Streifens. |

## Andere Kunststoffe

Die Stufen des Keils sind 0,28 mm hoch, ab der 13. doppelt so hoch. So reicht er auch für Kunststoffe, die sich viel stärker
biegen, zum Beispiel Polypropylen. PETG und PLA brauchen die hohen Stufen meist nicht. Das Fenster erkennt am Typ des Filaments, um welchen Kunststoff es geht, und rechnet
mit dessen Werten. Wähle deshalb vor dem Auswerten dasselbe Filament wie beim Druck.

Kunststoffe mit Fasern biegen sich wenig, manche Kunststoffe biegen sich über den Keil hinaus. Dann sagt das Fenster, dass die
Messung weniger zählt.

Die Vergleichswerte stammen aus einer Simulation, nicht aus einer Messreihe. Mit den drei einzelnen Streifen gibt es noch keine
Messwerte, und ob die Füße bei jedem Kunststoff das Biegen überstehen, muss sich erst zeigen. Wie das Ganze funktioniert, steht in
[stress-balance.md](../HLSD/stress-balance.md) (englisch).
