# Stress balancing (BlueWhale)

Tall parts crack along layer lines because every new layer shrinks onto the ones below it. Stress balancing
calculates where that tension exceeds the strength of the weld between two layers and counteracts it with the values the
slicer controls anyway. It is off by default; with both options off the output is identical to OrcaSlicer's.

## Where it lives

Everything is in folders of its own so that a new OrcaSlicer version can be merged:

| Folder | Content |
| --- | --- |
| `src/libslic3r/Bluewhale/` | model, materials, infill relief, G-code stage, places at risk, options |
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

## Materials

The type of the filament selects a row of `StressMaterial`: PLA, PETG, ABS, ASA, HIPS, PC, PA, PP, PE, POM, flexible plastics, PEI,
PEEK and PPS with their relatives. Names with CF or GF shrink less in the layer. Unknown types count as PETG. With several
filaments in a print, the one that cracks most easily stands for all.

- The model takes its values from the row: the temperature below which the plastic keeps tension, modulus, expansion, weld
  strength, density, heat capacity and conduction.
- The formula was fitted to PETG. For other plastics `bluewhale/modell/materialien.py` calculates how strongly fan and nozzle act
  compared with PETG, and how far the calibration strips bend. Room and bed count relative to the temperature at which the plastic
  turns solid. For PETG the formula is unchanged.
- Cooling has a floor for plastics that need it: 50 % for PLA, 30 % for flexible plastics, 20 % for PP. The bed is never heated
  above 105 deg C, nor more than 5 deg C above the softening temperature of PLA and its relatives.

Values come from data sheets of filament makers and tables of plastics (named in the script). They describe a class of plastic,
not a brand. For partly crystalline plastics (PA, PP, PE, POM, PEEK, PPS) the temperature and the part of the shrinkage that
remains as tension are estimates, so their absolute risk is less certain.

## Stress risk in the preview

The preview shows the places of the outer wall at risk as the line type "Stress risk", directly below the outer wall. They
are no extrusion role: the G-code and the slicer's statistics know only the outer wall.

- `StressRisk` belongs to the `GCodeProcessorResult`, so it survives when a post-processing script changes the file and the
  moves are read again. A G-code file that was opened on its own has none, and the line type is missing.
- A place is at risk from the target risk on (`stress_balance_target`), with the balance on or off. The risk holds for
  the printed values: nozzle temperature at the place, mean fan over all outer walls (the pull comes from the layers
  above), and the bed.
- Without places at risk the line type shows 0.
- `libvgcode::convert()` divides moves at the border and hands their time out by length. Time and filament of the
  pieces are taken off the outer wall, so the totals stay the same. The legend shows only their percentage of the time.

## Calibration

`Calib_Stress` prints one small part (about 26 minutes and 4.8 g): three strips that hang on one grip (`gabel.stl`) and a
measuring stair (`treppe.stl`). Strip 1 is printed without the formula, strip 2 with half and strip 3 with its full strength.
Within one layer only the fan can follow the formula; nozzle and bed stay at the values of the presets. The fan always goes
from 100 over 50 to 0 %, because with the fan speeds of usual PETG presets the strips would differ by less than three steps.

In the formula about 80 % of what the fan does is a change of tension. A strip stands on thin legs that hold it straight
while printing; taken off, it bends up by the tension inside. The legs are needed: directly on the warm bed the tension
relaxes. The part cools down completely on the bed first. Strips with enough tension then come loose by themselves; bending the plate frees the
others up to the grip, which stays on it, so the plate itself holds
the part. The highest step of the stair that fits under the last foot is the reading, without
a calliper and with both hands free. PETG needs about five of the 14 steps; the others leave room for the creep after printing and
for plastics that shrink more. Every material has calculated lifts of its own. For plastics other than PETG the evaluation allows
for an extra error of 30 %, and for strips that bend too little or beyond the stair it counts less, down to not at all. `bluewhale/modell/anleitung.py` draws the pictures of the dialog
and of the [step-by-step guide](../stress-calibration/README.md).

The strips go on rising for a while after they are freed, so the guide asks for an hour of waiting. The calculation lets the
part cool down for about half an hour and does not contain this creep.

The difference between strips 1 and 3, divided by the calculated one, gives `stress_balance_tension_effect`; what moves all
strips alike, such as the grip or the plate, drops out. An uncertain value is drawn towards the calculation
(`weighted_effect`). Three steps or more count as an effect, one or less as none. Strip 2 only shows a misreading.

The part cools differently from a large one. The reading is therefore compared with calculated values of the part itself
(`bluewhale/modell/gabel_rechnung.py`), which hold for the height and speed of the strips set in `Plater::calib_stress` and the
usual bed of the material (80 deg C for PETG); the dialog offers that bed temperature for the print. In simulated measurements with misread steps, three
steps or more appear in 99.5 % of the prints if the formula works as calculated and in 0.2 % if it does not work. If the fan of
the printer cools only half as well as assumed, a single print often stays unclear.

Not calibrated: `stress_balance_risk_scale` and the influence of fan and nozzle on the bond, because small parts scatter too
much for that, and room and bed temperature, infill, slowdown and corner flow.

## Limits

- Only PETG was fitted to the full model; other materials are derived from it. Tall ABS, PC or PA parts in an open printer are
  often at risk whatever the formula does: the chamber temperature counts there.
- The constants come from simulations. Comparisons between places and settings are meaningful, absolute values are not.
- `SLIC3R_APP_NAME` stays `OrcaSlicer`: it is written to the G-code header, by which printer services recognise how to
  read time and filament use. `SLIC3R_APP_KEY` differs, so the program keeps its settings apart from an installed
  OrcaSlicer.
