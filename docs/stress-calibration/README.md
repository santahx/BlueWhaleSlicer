# Stress calibration, step by step

[Deutsch](README.de.md)

Tall parts like to crack between two layers, because the plastic shrinks and pulls. Stress balancing in BlueWhaleSlicer
works against that. This calibration shows whether it works on **your** printer with **your** filament.

You print one small part and read three numbers. This works with every material, see [Other plastics](#other-plastics).

| | |
| --- | --- |
| Time | about 26 minutes of printing, then about 1 hour of waiting |
| Filament | about 4.8 g, any material |
| Tools | none. Keep some tape at hand in case the grip comes loose. |

## 1. Print the part

![Three strips on one grip, the measuring stair behind them](bild_1.png)

Select your filament and your process. Open **Stress calibration** in the calibration menu, click **Create test part**, slice and
print. Start with a clean, empty plate. The evaluation is calculated for the usual bed of your material, 80 °C for
PETG. If your filament has a clearly different value, the window asks.

The part has three strips on one grip, and a stair that is your measuring tool. The numbers are on the grip:

- **Strip 1** is printed without the formula.
- **Strip 2** is printed with half of it.
- **Strip 3** is printed with all of it.

## 2. Let everything cool down first, then bend

![The plate is bent, the feet come loose, the grip stays](bild_2.png)

**Let everything cool down completely on the print bed.** Do not take anything off or bend anything before that. If the tension is
high enough, strips come loose by themselves while they cool. Those need no bending.

Only then take the plate off the printer and bend it until the other strips are free up to the grip as well. Only this shows the
whole tension, so that the differences can be measured. **The grip stays on the plate.** Do not pull at the strips.

## 3. Check the feet

![Left: all feet are free. Right: one foot still sticks](bild_3.png)

All feet under all three strips have to be free. A foot that still sticks holds the strip down, and the number is wrong.
Bend the plate a little more there, or push a thin scraper carefully under that foot.

Did the grip come loose too? Then tape it down firmly. Only the grip, not the strips.

## 4. Wait an hour

![The plate lies flat, a clock shows one hour](bild_4.png)

Lay the plate down flat and leave it alone for about an hour. The strips go on rising at first. If you measure too early, the
numbers are too small.

## 5. Push the stair under the last foot

![The stair is pushed under the last foot with its low end first](bild_5.png)

Start with strip 1. Push the stair, its low end first, under the last foot until it stops. Do not lift the strip.

## 6. Read the number

![The highest step that fits under the foot is circled](bild_6.png)

Read the **highest step that still fits under the foot**. In the picture it is 5. If not even step 1 fits, the number is 0.
Do the same with strips 2 and 3.

## 7. Enter the three numbers

Open **Stress calibration** again, enter the three numbers and the room temperature, and click **Evaluate and apply**.
Compare strip 1 with strip 3:

| Strip 1 minus strip 3 | Meaning |
| --- | --- |
| 3 or more | The formula works. |
| 2 | Unclear. Measure again. |
| 1, 0 or less | No effect can be seen. |

The window also shows how strong the effect is, and asks before it changes anything in your process.
The value belongs to this material, so save a process of its own for each material.

## If something looks wrong

| What you see | What to do |
| --- | --- |
| Strip 2 does not lie between strips 1 and 3 | Check whether a foot still sticks, then measure all three again. |
| The result is unclear twice | Print the part again. Single parts scatter. |
| The grip wobbles | Tape it down and measure all three again. |
| A foot in the middle broke off | It does not matter. Only the grip and the last foot of each strip count. |

## Other plastics

The stair has 14 steps, so it also fits plastics that bend much more, such as polypropylene. PETG and PLA usually need
half of them at most. The window recognises the plastic by the type of the filament and uses its values, so select the same
filament for the evaluation as for the print.

Plastics with fibres bend little, and some plastics bend beyond the stair. The window then says that the measurement counts less.

The calculated values come from a simulation, not from a series of measurements. How it works is described in
[stress-balance.md](../HLSD/stress-balance.md).
