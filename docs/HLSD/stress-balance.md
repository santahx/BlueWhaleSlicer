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
2. **Infill** (`StressInfill`, end of `PrintObject::prepare_infill`). Walls above the threshold get a gap to the sparse
   infill. Cutting the region instead of the lines makes this independent of the pattern. Going down from a solid layer,
   the gap opens at 45 degrees at most, so solid layers stay supported.
3. **Settings** (`StressBalance`). A formula fitted to the model chooses the smallest change of fan, nozzle and bed
   temperature that reaches the target risk.
4. **G-code** (`GCode::process_layers`, after the cooling buffer). The stage rewrites finished layers: it caps the part
   fan outside overhangs and bridges and sets the temperatures. Running after the cooling buffer is what lets it see the
   fan values that would be printed.

## Calibration

`Calib_Stress` prints a part with two columns of notched segments, each segment with another nozzle temperature or fan
speed. The user breaks the segments on a kitchen scale; the dialog fits the slope of the breaking loads and stores the
ratio to the assumed effect in the process (`stress_balance_nozzle_effect`, `stress_balance_fan_effect`).

## Limits

- PETG only. Other filaments are skipped with a warning.
- The constants come from simulations. Comparisons between places and settings are meaningful, absolute values are not.
- `SLIC3R_APP_NAME` stays `OrcaSlicer`: it is written to the G-code header, by which printer services recognise how to
  read time and filament use. `SLIC3R_APP_KEY` differs, so the program keeps its settings apart from an installed
  OrcaSlicer.
