# Stress balancing (BlueWhale)

Tall PETG parts crack along layer lines because every new layer shrinks onto the ones below it. Stress balancing
calculates where that tension exceeds the strength of the weld between two layers and counteracts it with the values the
slicer controls anyway. It is off by default; with both options off the output is identical to OrcaSlicer's.

## Where it lives

Everything is in folders of its own so that a new OrcaSlicer version can be merged:

| Folder | Content |
| --- | --- |
| `src/libslic3r/Bluewhale/` | model, infill relief, G-code stage, options |
| `src/slic3r/GUI/Bluewhale/` | calibration dialog, program name |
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

## Calibration

`Calib_Stress` has three test parts, chosen by `Calib_Params::test_model` (`StressTest`):

- **Whole formula** (`stress_formula.stl`), the default: the two parts below in one print. Besides the three slopes it gives
  the absolute level: bend and breaking load at 30 % fan, each compared with the calculation, give
  `stress_balance_risk_scale`, which multiplies every calculated risk. The columns stand on blocks as high as the strips,
  because the nozzle temperature can only change for a whole layer. Uncertain values are drawn towards the calculation
  (`weighted_effect`).
- **Strips** (`stress_strips.stl`). In the formula about 80 % of what the fan does is a change of tension,
  which a break test cannot show. Five strips stand on thin legs that hold them straight while printing; taken off, each
  bends by the tension inside. All strips are printed at the same height and each layer switches the fan from strip to
  strip, so that bed temperature and height are equal for all. The gap below the middle is read with the printed wedge.
  Result: `stress_balance_tension_effect`.
- **Break test** (`stress_test.stl`). Four equal columns with four notches; fan and nozzle take a high and a low value
  independently of each other, and the regression removes the height. Result: `stress_balance_fan_effect` and
  `stress_balance_nozzle_effect`.

Both parts cool differently from a large part. The measured slopes are therefore compared with the calculated slopes of the
test parts themselves (`bluewhale/modell/stress_reference.py`), which hold for the speeds set in `Plater::calib_stress`.
Each result carries the standard error that follows from the scatter of the values. Calculated from simulated readings: an
error of 0.1 mm at the strips gives 14 points; 10 % scatter of the breaking loads gives 11 points for the fan, but 56
points for the nozzle.

The level rests on a beam and a notch calculation with assumed material values; it is the least certain of the results.
Not calibrated: room and bed temperature, infill, slowdown and corner flow.

## Limits

- PETG only. Other filaments are skipped with a warning.
- The constants come from simulations. Comparisons between places and settings are meaningful, absolute values are not.
- `SLIC3R_APP_NAME` stays `OrcaSlicer`: it is written to the G-code header, by which printer services recognise how to
  read time and filament use. `SLIC3R_APP_KEY` differs, so the program keeps its settings apart from an installed
  OrcaSlicer.
