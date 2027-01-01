# Stress balancing (BlueWhale)

Tall PETG parts crack along layer lines because every new layer shrinks onto the ones below it. Stress balancing
calculates where that tension exceeds the strength of the weld between two layers and counteracts it with the values the
slicer controls anyway. It is off by default; with both options off the output is identical to OrcaSlicer's.

## Where it lives

Everything is in folders of its own so that a new OrcaSlicer version can be merged:

| Folder | Content |
| --- | --- |
| `src/libslic3r/Bluewhale/` | model, infill relief, G-code stage, places at risk, options |
| `src/slic3r/GUI/Bluewhale/` | calibration dialog, line type in the preview, program name |
| `bluewhale/` | build container, Python reference model, test part, logos, update script |

OrcaSlicer's own files only contain short calls, marked `BlueWhale`.

## Flow

1. **Model** (`StressModel`). The sliced walls and infill are filled into a 6 mm voxel grid. A heat column in Z gives
   the weld quality of each layer; a finite element model that activates layer after layer gives the tension. Their
   quotient is the crack risk. It is a port of `bluewhale/modell/spannung.py`, which remains the reference.
2. **Infill** (`StressInfill`, end of `PrintObject::prepare_infill`). Around places above the threshold the walls get a
   gap to the sparse infill, over the whole height: gaps at single spots do nothing, because the infill around them takes
   over the pull. Cutting the region instead of the lines makes this independent of the pattern. Going down from a solid
   layer, the gap opens at 45 degrees at most, so solid layers stay supported. The model then runs with and without the
   gap in 2 mm cells, which can tell a wall from the infill behind it, and the gap is dropped if the walls do not gain.
   Step 3 does not count on the gap.
3. **Settings** (`StressBalance`). A formula fitted to the model chooses the smallest change of fan, nozzle and bed
   temperature that reaches the target risk.
4. **G-code** (`GCode::process_layers`, after the cooling buffer). The stage rewrites finished layers: it caps the part
   fan outside overhangs and bridges and sets the temperatures. Running after the cooling buffer is what lets it see the
   fan values that would be printed.

## Stress risk in the preview

The preview shows the places of the outer wall at risk as the line type "Stress risk", directly below the outer wall. They
are no extrusion role: the G-code and the slicer's statistics know only the outer wall.

- `StressRisk` belongs to the `GCodeProcessorResult`, so it survives when a post-processing script changes the file and the
  moves are read again. A G-code file that was opened on its own has none, and the line type is missing.
- A place is at risk from the target risk on (`stress_balance_target`), with the balance on or off. The risk holds for
  the printed values: nozzle temperature at the place, mean fan over all outer walls (the pull comes from the layers
  above), and the bed.
- PETG only, like the balance. Without places at risk the line type shows 0.
- `libvgcode::convert()` divides moves at the border and hands their time out by length. Time and filament of the
  pieces are taken off the outer wall, so the totals stay the same. The legend shows only their percentage of the time.

## Calibration

`Calib_Stress` prints one small part (`stress_short.stl`, about 20 minutes and 4 g). What varies is the strength of the
formula: strip 1 is printed without it, strip 2 with half and strip 3 with its full strength for a part that would certainly
crack. The limits of the process apply. Each strip has a pair of tongues, and there is a measuring wedge. Within one layer only
the fan can follow the formula; nozzle and bed stay at the values of the presets.

- **Strips: tension.** In the formula about 80 % of what the fan does is a change of tension. A strip stands on thin legs that
  hold it straight while printing; taken off, it bends by the tension inside. Pressing down one end lifts the other about
  three times as far as the middle would bow. The legs are needed: directly on the warm bed the tension relaxes.
- **Tongues: bond.** The wedge bends two thin tongues apart until one cracks at the base, where all the pull meets in one
  layer line.

Lift and spread, each divided by its calculated value, give `stress_balance_risk_scale`, which multiplies every calculated
risk. The slope of the lift over the fan gives `stress_balance_tension_effect`. Uncertain values are drawn towards the
calculation (`weighted_effect`).

The part cools differently from a large one. The readings are therefore compared with calculated values of the part itself
(`bluewhale/modell/stress_reference.py`), which hold for the height and speed of the strips set in `Plater::calib_stress`.
Simulated readings with errors of 0.1 mm at the strips, 0.05 mm at the tongues and 10 % scatter of the cracking give 8 points
of uncertainty for the risk and 9 for the effect of the formula, in addition to the unknown error of the model.

The level rests on a beam calculation with assumed material values; it is the least certain of the results. Not calibrated:
the influence of fan and nozzle on the bond (three tongue pairs scatter too much for that), room and bed temperature, infill,
slowdown and corner flow.

## Limits

- PETG only. Other filaments are skipped with a warning.
- The constants come from simulations. Comparisons between places and settings are meaningful, absolute values are not.
- `SLIC3R_APP_NAME` stays `OrcaSlicer`: it is written to the G-code header, by which printer services recognise how to
  read time and filament use. `SLIC3R_APP_KEY` differs, so the program keeps its settings apart from an installed
  OrcaSlicer.
