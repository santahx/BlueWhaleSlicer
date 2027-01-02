# Spannungskalibrierung, Schritt für Schritt

[English](README.md)

Hohe Teile reißen gern zwischen zwei Schichten, weil der Kunststoff schrumpft und zieht. Der Spannungsausgleich im
BlueWhaleSlicer wirkt dagegen. Diese Kalibrierung zeigt, ob er auf **deinem** Drucker mit **deinem** Filament wirkt.

Du druckst drei Streifen und liest drei Zahlen ab. Das geht mit jedem Material, siehe
[Andere Kunststoffe](#andere-kunststoffe).

| | |
| --- | --- |
| Zeit | rund 1 Stunde Druck, danach abkühlen lassen und etwa 1 Stunde warten |
| Filament | rund 11 g, jedes Material |
| Druckbett | bei den meisten Druckern mindestens 170 x 200 mm, das Fenster prüft es |
| Werkzeug | der Messkeil. Du druckst ihn nur einmal, rund 2 g. Halte etwas Klebeband bereit, falls sich ein Griff löst. |

## 1. Streifen drucken

![Drei einzelne Streifen, jeder mit einem Griff](bild_1.png)

Wähle dein Filament und deinen Prozess und öffne im Menü Kalibrierung die **Spannungskalibrierung**.

1. Hast du noch keinen Messkeil? Klicke auf **Messkeil anlegen**, slice und drucke ihn.
2. Klicke auf **Streifen anlegen**, slice und drucke. Die Platte muss leer und sauber sein.

Die Streifen werden nacheinander gedruckt. Vor dem zweiten und dritten wartet der Kopf kurz neben den Teilen, zieht zwei Linien und
macht so die Düse sauber. Auf dem Drucker stehen die Streifen weiter auseinander als im Bild, damit der Kopf vorbeipasst.

Die Auswertung ist für das übliche Bett deines Materials gerechnet, bei PETG sind das 80 °C. Steht im Filament ein deutlich
anderer Wert, fragt das Fenster nach. Die Nummern stehen auf den Griffen:

- **Streifen 1** ist ohne die Formel gedruckt.
- **Streifen 2** ist mit halber Formel gedruckt.
- **Streifen 3** ist mit voller Formel gedruckt.

## 2. Erst ganz abkühlen lassen, dann biegen

![Die Platte ist gebogen, die Füße lösen sich, die Griffe bleiben](bild_2.png)

**Lass alles auf dem Druckbett ganz abkühlen.** Nimm vorher nichts ab und biege nichts. Ist die Spannung hoch genug, lösen sich
Streifen dabei schon von selbst. Bei ihnen musst du nichts mehr biegen.

Nimm erst danach die Platte vom Drucker und biege sie, bis auch die übrigen Streifen bis zum Griff frei sind. Nur so zeigt sich
die ganze Spannung, und die Unterschiede lassen sich messen. **Die Griffe bleiben auf der Platte kleben.** Zieh nicht an den
Streifen.

## 3. Füße prüfen

![Links: alle Füße sind frei. Rechts: ein Fuß klebt noch](bild_3.png)

Unter allen drei Streifen müssen alle Füße ab sein. Ein Fuß, der noch klebt, hält den Streifen unten, und die Zahl stimmt nicht.
Biege die Platte dort noch ein wenig oder schieb einen dünnen Spachtel vorsichtig unter den Fuß.

Hat sich ein Griff auch gelöst? Dann kleb ihn mit Klebeband fest auf. Nur den Griff, nicht den Streifen.

## 4. Eine Stunde warten

![Die Platte liegt flach, eine Uhr zeigt eine Stunde](bild_4.png)

Leg die Platte flach hin und lass sie etwa eine Stunde in Ruhe. Die Streifen steigen anfangs noch weiter. Misst du zu früh,
sind die Zahlen zu klein.

## 5. Keil unter den letzten Fuß schieben

![Der Messkeil wird mit der flachen Seite voran unter den letzten Fuß geschoben](bild_5.png)

Fang mit Streifen 1 an. Schieb den Keil mit der flachen Seite voran unter den letzten Fuß, bis er anstößt. Heb den Streifen
dabei nicht an.

## 6. Zahl ablesen

![Die erste Zahl, die vor dem Fuß zu sehen ist, ist eingekreist](bild_6.png)

Lies die **erste Zahl ab, die du vor dem Fuß siehst**. Im Bild ist es die 6. Die Stufe, auf der der Fuß steht, ist verdeckt,
das rechnet der Slicer mit ein. Passt der ganze Keil darunter, trag 15 ein. Dasselbe machst du bei Streifen 2 und 3.

## 7. Drei Zahlen eintragen

Öffne die **Spannungskalibrierung** noch einmal, trag die drei Zahlen und die Raumtemperatur ein und klicke auf **Auswerten
und übernehmen**. Vergleiche Streifen 1 mit Streifen 3:

| Streifen 1 minus Streifen 3 | Bedeutung |
| --- | --- |
| 3 oder mehr | Die Formel wirkt. |
| 2 | Unklar. Noch einmal messen. |
| 1, 0 oder weniger | Keine Wirkung zu sehen. |

Das Fenster zeigt auch, wie stark die Wirkung ist und was sich bei einem Beispielteil ändert. Sagst du Ja, rechnet der
Spannungsausgleich ab dann mit deinem Wert und wählt Lüfter, Düse und Bett passend dazu.
Der Wert gehört zu diesem Material. Speichere deshalb für jedes Material einen eigenen Prozess.

## Wenn etwas nicht passt

| Was du siehst | Was du tust |
| --- | --- |
| Streifen 2 liegt nicht zwischen Streifen 1 und 3 | Prüfen, ob noch ein Fuß klebt, dann alle drei neu messen. |
| Das Ergebnis ist zweimal unklar | Die Streifen noch einmal drucken. Einzelne Drucke streuen. |
| Ein Griff wackelt | Mit Klebeband festkleben und diesen Streifen neu messen. |
| Ein Fuß in der Mitte ist abgebrochen | Das ist egal. Es zählen nur der Griff und der letzte Fuß jedes Streifens. |

## Andere Kunststoffe

Der Keil hat 14 Stufen und reicht damit auch für Kunststoffe, die sich viel stärker biegen, zum Beispiel Polypropylen. PETG und
PLA brauchen meist höchstens die Hälfte. Das Fenster erkennt am Typ des Filaments, um welchen Kunststoff es geht, und rechnet
mit dessen Werten. Wähle deshalb vor dem Auswerten dasselbe Filament wie beim Druck.

Kunststoffe mit Fasern biegen sich wenig, manche Kunststoffe biegen sich über den Keil hinaus. Dann sagt das Fenster, dass die
Messung weniger zählt.

Die Vergleichswerte stammen aus einer Simulation, nicht aus einer Messreihe. Mit den drei einzelnen Streifen gibt es noch keine
Messwerte, und ob die Füße bei jedem Kunststoff das Biegen überstehen, muss sich erst zeigen. Wie das Ganze funktioniert, steht in
[stress-balance.md](../HLSD/stress-balance.md) (englisch).
