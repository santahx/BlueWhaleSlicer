# Spannungskalibrierung, Schritt für Schritt

[English](README.md)

Hohe Teile reißen gern zwischen zwei Schichten, weil der Kunststoff schrumpft und zieht. Der Spannungsausgleich im
BlueWhaleSlicer wirkt dagegen. Diese Kalibrierung zeigt, ob er auf **deinem** Drucker mit **deinem** Filament wirkt.

Du druckst ein kleines Teil und liest drei Zahlen ab. Das geht mit jedem Material, siehe
[Andere Kunststoffe](#andere-kunststoffe).

| | |
| --- | --- |
| Zeit | rund 26 Minuten Druck, danach etwa 1 Stunde warten |
| Filament | rund 4,8 g, jedes Material |
| Werkzeug | keins. Halte etwas Klebeband bereit, falls sich der Griff löst. |

## 1. Teil drucken

![Drei Leisten an einem Griff, dahinter die Messtreppe](bild_1.png)

Wähle dein Filament und deinen Prozess. Öffne im Menü Kalibrierung die **Spannungskalibrierung**, klicke auf **Probeteil
anlegen**, slice und drucke. Die Platte muss leer und sauber sein. Die Auswertung ist für das übliche Bett
deines Materials gerechnet, bei PETG sind das 80 °C. Steht im Filament ein deutlich anderer Wert, fragt das Fenster nach.

Das Teil hat drei Leisten an einem Griff und eine Treppe, sie ist dein Messwerkzeug. Die Nummern stehen auf dem Griff:

- **Leiste 1** ist ohne die Formel gedruckt.
- **Leiste 2** ist mit halber Formel gedruckt.
- **Leiste 3** ist mit voller Formel gedruckt.

## 2. Erst ganz abkühlen lassen, dann biegen

![Die Platte ist gebogen, die Füße lösen sich, der Griff bleibt](bild_2.png)

**Lass alles auf dem Druckbett ganz abkühlen.** Nimm vorher nichts ab und biege nichts. Ist die Spannung hoch genug, lösen sich
Leisten dabei schon von selbst. Bei ihnen musst du nichts mehr biegen.

Nimm erst danach die Platte vom Drucker und biege sie, bis auch die übrigen Leisten bis zum Griff frei sind. Nur so zeigt sich
die ganze Spannung, und die Unterschiede lassen sich messen. **Der Griff bleibt auf der Platte kleben.** Zieh nicht an den
Leisten.

## 3. Füße prüfen

![Links: alle Füße sind frei. Rechts: ein Fuß klebt noch](bild_3.png)

Unter allen drei Leisten müssen alle Füße ab sein. Ein Fuß, der noch klebt, hält die Leiste unten, und die Zahl stimmt nicht.
Biege die Platte dort noch ein wenig oder schieb einen dünnen Spachtel vorsichtig unter den Fuß.

Hat sich der Griff auch gelöst? Dann kleb ihn mit Klebeband fest auf. Nur den Griff, nicht die Leisten.

## 4. Eine Stunde warten

![Die Platte liegt flach, eine Uhr zeigt eine Stunde](bild_4.png)

Leg die Platte flach hin und lass sie etwa eine Stunde in Ruhe. Die Leisten steigen anfangs noch weiter. Misst du zu früh,
sind die Zahlen zu klein.

## 5. Treppe unter den letzten Fuß schieben

![Die Treppe wird mit der flachen Seite voran unter den letzten Fuß geschoben](bild_5.png)

Fang mit Leiste 1 an. Schieb die Treppe mit der flachen Seite voran unter den letzten Fuß, bis sie anstößt. Heb die Leiste
dabei nicht an.

## 6. Zahl ablesen

![Die höchste Stufe, die unter den Fuß passt, ist eingekreist](bild_6.png)

Lies die **höchste Stufe ab, die noch unter den Fuß passt**. Im Bild ist es die 5. Passt nicht einmal Stufe 1, ist die Zahl
0. Dasselbe machst du bei Leiste 2 und 3.

## 7. Drei Zahlen eintragen

Öffne die **Spannungskalibrierung** noch einmal, trag die drei Zahlen und die Raumtemperatur ein und klicke auf **Auswerten
und übernehmen**. Vergleiche Leiste 1 mit Leiste 3:

| Leiste 1 minus Leiste 3 | Bedeutung |
| --- | --- |
| 3 oder mehr | Die Formel wirkt. |
| 2 | Unklar. Noch einmal messen. |
| 1, 0 oder weniger | Keine Wirkung zu sehen. |

Das Fenster zeigt auch, wie stark die Wirkung ist, und fragt, bevor es etwas in deinem Prozess ändert.
Der Wert gehört zu diesem Material. Speichere deshalb für jedes Material einen eigenen Prozess.

## Wenn etwas nicht passt

| Was du siehst | Was du tust |
| --- | --- |
| Leiste 2 liegt nicht zwischen Leiste 1 und 3 | Prüfen, ob noch ein Fuß klebt, dann alle drei neu messen. |
| Das Ergebnis ist zweimal unklar | Teil noch einmal drucken. Einzelne Teile streuen. |
| Der Griff wackelt | Mit Klebeband festkleben und alle drei neu messen. |
| Ein Fuß in der Mitte ist abgebrochen | Das ist egal. Es zählen nur der Griff und der letzte Fuß jeder Leiste. |

## Andere Kunststoffe

Die Treppe hat 14 Stufen und reicht damit auch für Kunststoffe, die sich viel stärker biegen, zum Beispiel Polypropylen. PETG und
PLA brauchen meist höchstens die Hälfte. Das Fenster erkennt am Typ des Filaments, um welchen Kunststoff es geht, und rechnet
mit dessen Werten. Wähle deshalb vor dem Auswerten dasselbe Filament wie beim Druck.

Kunststoffe mit Fasern biegen sich wenig, manche Kunststoffe biegen sich über die Treppe hinaus. Dann sagt das Fenster, dass die
Messung weniger zählt.

Die Vergleichswerte stammen aus einer Simulation, nicht aus einer Messreihe. Wie das Ganze funktioniert, steht in
[stress-balance.md](../HLSD/stress-balance.md) (englisch).
