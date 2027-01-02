# Stress calibration, step by step

[Deutsch](README.de.md)

Tall parts like to crack between two layers, because the plastic shrinks and pulls. Stress balancing in BlueWhaleSlicer
works against that. This calibration shows whether it works on **your** printer with **your** filament.

You print three strips and measure them twice with a stair that is printed along with them. This works with every material, see [Other plastics](#other-plastics).

| | |
| --- | --- |
| Time | about 1 hour of printing, then let it cool down, measure, and measure again after 1 hour |
| Filament | about 10 g, any material |
| Print bed | on most printers at least 170 x 200 mm; the window checks it |
| Tools | the measuring stair, which is printed along. Keep some tape at hand in case a grip comes loose. |

## 1. Print the strips

![Three separate strips, each with a grip, the measuring stair next to the first](bild_1.png)

Select your filament and your process, and open **Stress calibration** in the calibration menu.

Click **Create test strips**, slice and print. Start with a clean, empty plate. The measuring stair lies next to strip 1. If you lose
it later, print it alone with **Create only the measuring stair**.

The strips are printed one after the other. Before the second and the third, the print head waits next to the parts for a moment and
draws two lines to clean the nozzle. On the printer the strips stand further apart than in the picture, so that the head can pass.

The evaluation is calculated for the usual bed of your material, 80 °C for PETG. If your filament has a clearly different value, the
window asks. The numbers are on the grips:

- **Strip 1** is printed without the formula.
- **Strip 2** is printed with half of it.
- **Strip 3** is printed with all of it.

## 2. Let everything cool down first, then bend

![The plate is bent, the feet come loose, the grips stay](bild_2.png)

**Let everything cool down completely on the print bed.** Do not take anything off or bend anything before that. If a strip
comes loose by itself while it cools, leave it where it is and do not measure it yet.

Only then take the plate off the printer and bend it until all three strips are free up to the grip. The stair comes
loose as well. Only when all feet are free does the whole tension show. **The grips stay on the plate.** Do not pull at the strips.

## 3. Check the feet

![Left: all feet are free. Right: one foot still sticks](bild_3.png)

All feet under all three strips have to be free. A foot that still sticks holds the strip down, and the number is wrong.
Bend the plate a little more there, or push a thin scraper carefully under that foot.

Did a grip come loose too? Then tape it down firmly. Only the grip, not the strip. Then lay the plate down flat.

## 4. Push the stair under the last foot

![The stair is pushed under the last foot with its low end first](bild_4.png)

Measure as soon as all feet of all three strips are free. Start with strip 1. Push the stair, its low end first, under the last foot
until it stops. Do not lift the strip.

## 5. Read the number

![The first number in front of the foot is circled](bild_5.png)

Read the **first number that you can see in front of the foot**. In the picture it is 11. The step under the foot is hidden; the
slicer allows for that. If the whole stair fits under the foot, enter 19. Do the same with strips 2 and 3.

## 6. Measure again after an hour

![The plate lies flat, a clock shows one hour, the stair lies ready](bild_6.png)

Leave the plate lying flat and measure all three strips again after about an hour, or the next morning.

- The **first measurement** shows the tension from printing.
- The **second measurement** shows how much the finished part still warps while it goes on cooling. That matters for technical parts
  that have to fit exactly.

## 7. Enter the numbers

Open **Stress calibration** again, enter both rows and the room temperature, and click **Evaluate and apply**. One row is enough; leave
the other one empty then. Compare strip 1 with strip 3 in each row:

| Strip 1 minus strip 3 | Meaning |
| --- | --- |
| 3 or more | The formula works. |
| 2 | Unclear. Measure again. |
| 1, 0 or less | No effect can be seen. |

If the formula works differently in the two measurements, the weaker effect counts, so that the part holds while printing and while
cooling. The window also shows by how many millimetres each strip has warped in between and what changes for an example part. If you
say yes, stress balancing calculates with your value from then on.
The value belongs to this material, so save a process of its own for each material.

You can also enter the numbers directly in the process: tab **Strength**, tick **Stress balancing**. Six fields appear below it:
three for the first and three for the second measurement. As soon as one measurement is complete, the effect of the formula is adjusted.

## Be warned before printing

Tick **Warn of cracks and loose parts** in the tab **Strength**. The slicer then checks every part after slicing. If one is at risk, it
names the place before you print or save, and recommends calibrating and turning on stress balancing. The choice is yours: with
**Continue anyway** you print as before.

## If something looks wrong

| What you see | What to do |
| --- | --- |
| Strip 2 does not lie between strips 1 and 3 | Check whether a foot still sticks, then measure all three again. |
| The result is unclear twice | Print the strips again. Single prints scatter. |
| A grip wobbles | Tape it down and measure this strip again. |
| A foot in the middle broke off | It does not matter. Only the grip and the last foot of each strip count. |

## Other plastics

The steps of the stair are 0.28 mm high, from the 13th on twice as high. So it also fits plastics that bend much more, such as
polypropylene. PETG and PLA usually do not need the high ones. The window recognises the plastic by the type of the filament and uses its values, so select the same
filament for the evaluation as for the print.

Plastics with fibres bend little, and some plastics bend beyond the stair. The window then says that the measurement counts less.

The calculated values come from a simulation, not from a series of measurements. There are no readings from the three separate
strips yet, and whether the feet survive the bending with every plastic remains to be seen. How it works is described in
[stress-balance.md](../HLSD/stress-balance.md).
