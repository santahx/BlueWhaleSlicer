# Stress balancing (BlueWhale)

Tall parts crack along layer lines because every new layer shrinks onto the ones below it. Stress balancing
calculates where that tension exceeds the strength of the weld between two layers and counteracts it with the values the
slicer controls anyway. It is off by default; with both options off the print moves are identical to OrcaSlicer's.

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
   fan and sets the temperatures. Overhangs and bridges sag without cooling, so their own fan speed is lowered by only half the
   share that the formula takes away elsewhere. Running after the cooling buffer is what lets it see the
   fan values that would be printed.

## Materials

The type of the filament selects a row of `StressMaterial`: PLA, PETG, ABS, ASA, HIPS, PC, PA, PP, PE, POM, flexible plastics,
PEI, PEEK and PPS with their relatives. Names with CF or GF shrink less in the layer. Unknown types count as PETG. With several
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

## Warning before printing

With `stress_check` on, `StressRisk::findings` lists the parts that can crack (calculated risk above the target) or come loose
from the bed. `StressRisk::warning` turns them into one message with the place and a recommendation: calibrate first, then turn
on stress balancing. It appears as a slicing warning and, through `confirm_stress_warning`, before exporting or sending. It
changes nothing unless the user picks a button. It is on by default, because a user who does not know about the risk would not
look for the option, and it can be turned off, because it knows no more than the model does.

- **Pull at the bed.** The model gives the upward force at each node on the plate, the largest one over the whole print. It is
  divided by the area of the first layer, including a brim that touches the part, and averaged over a spot of 10 mm
  (`plate_stress`), because at an edge the value would otherwise depend on the size of the cells. `tension_factor` scales it for
  the printed settings. The worst node names the corner or edge in the message.
- **Hold of the bed.** `BED_HOLD` is an estimate for a clean, warm plate. The strips of the calibration cannot measure it: they come
  loose, if at all, when the plate is cold and holds much less than while printing. `stress_check_limit`, 70 % by default, is
  therefore up to the user: lower if parts come loose without a warning, higher if warned parts stay on.
- Parts on a raft are left out: they do not touch the bed.

## Calibration

`Calib_Stress` prints three separate strips (`streifen_1..3.stl`, about 50 minutes and 10 g), object by object. Strip 1 gets
nothing of the formula, strip 2 half and strip 3 all of it: the fan goes from 100 over 50 to 0 %, the nozzle up by 0, 4 and 8
deg C and the bed by 0, 2.5 and 5 deg C. Bed and nozzle can only differ between strips that are printed one after the other,
which is why they are separate objects. The bridges between the legs, about 2 % of the material, get the overhang fan of the
filament times 1, 0.75 and 0.5, which follows from the same rule as in any print. The strips stand far enough apart for the head
of the printer (`extruder_clearance_radius`). The measuring stair lies next to strip 1, within the outline of its brim, and
belongs to the same mesh: the plate needs no more room, and nothing of the formula acts on it. It ends where the strips begin,
so that the layers of strip 1 take as long as those of the others. `treppe.stl` is the same stair alone, with a button of its
own.

Before each further strip `StressBalance::start_strip` lifts the head above the finished ones, waits next to the new strip for the
bed and the nozzle and draws two cleaning lines there. For Klipper it uses `TEMPERATURE_WAIT`, because `M109` waits until the
temperature has settled. The lines are left out if there is no room, with absolute extrusion or with firmware retraction.

A strip stands on legs that hold it straight while printing; set free, it bends up by the tension inside. The legs are needed:
directly on the warm bed the tension relaxes. The feet are as narrow as the strip and have a flat brim, 2 mm wide and two layers
high, that is part of the model. Feet of 7 mm2 without a brim came loose while printing. Round feet of 38 mm2 that grow thicker
upwards held on so firmly that they kept the tension from showing; a thin brim can bend and peel off. The strips cool down completely on the bed
first. Some may come loose by themselves, but nothing is measured before bending the plate has freed all of them up to the grip.
The grips stay on the plate, so the plate itself holds them. The stair goes under the last foot with its flat end first. The
foot hides the step it stands on, so the user reads the first number in front of it and the dialog subtracts one. That needs no
calliper and leaves both hands free. The steps are one layer, 0.28 mm, high and PETG needs about eleven of them. Above step 12
they are twice as high, for plastics that shrink more: fine steps all the way would make the stair so flat that it touches the
foot before the last one first.

Every material has calculated lifts of its own. For plastics other than PETG the evaluation allows for an extra error of 30 %,
and for strips that bend too little or beyond the stair it counts less, down to not at all. `bluewhale/modell/gabel.py` builds the
parts, `bluewhale/modell/anleitung.py` draws the pictures of the dialog and of the
[step-by-step guide](../stress-calibration/README.md).

All strips are measured twice: as soon as they are free, which shows the tension from printing, and an hour later or the next
morning, because they go on rising for a while. The second round shows how much a finished part still warps, which matters for
parts that have to fit. The calculation lets the part cool down for about half an hour and does not contain this creep. Each round
is evaluated on its own (`evaluate_stress_rounds`), and the one with the weaker effect sets the formula, so that the part holds in
both states. One complete round is enough.

The difference between strips 1 and 3, divided by the calculated one, gives `stress_balance_tension_effect`, which scales all
that the formula expects fan, nozzle and bed to do about the tension; what moves all strips alike, such as the plate, drops out.
An uncertain value is drawn towards the calculation (`weighted_effect`). The numbers are stored in the process
(`stress_balance_number_1..3` and `stress_balance_later_1..3`) and can be entered in the dialog or directly below the stress
balancing option; `with_stress_numbers` turns them into the effect whenever one of them changes. Three steps or more count as an
effect, one or less as none. Strip 2 only shows a misreading.

The strips cool differently from a large part. The reading is therefore compared with calculated values of the strips themselves
(`bluewhale/modell/gabel_rechnung.py`), which hold for the height and speed set in `Plater::calib_stress` and the usual bed of
the material (80 deg C for PETG); the dialog offers that bed temperature for the print. In simulated measurements with misread
steps, three steps or more appear in nearly all of the prints if the formula works as calculated, in 96 % if it works half as
well, and in 1 % if it does not work. If the fan of the printer cools only half as well as assumed, a single print often stays
unclear.

Not calibrated: `stress_balance_risk_scale` and the influence of fan and nozzle on the bond, because small parts scatter too
much for that, and room and bed temperature, infill, slowdown and corner flow.

## Limits

- Only PETG was fitted to the full model; other materials are derived from it. Tall ABS, PC or PA parts in an open printer are
  often at risk whatever the formula does: the chamber temperature counts there.
- The constants come from simulations. Comparisons between places and settings are meaningful, absolute values are not.
- `SLIC3R_APP_NAME` stays `OrcaSlicer`: it is written to the G-code header, by which printer services recognise how to
  read time and filament use. `SLIC3R_APP_KEY` differs, so the program keeps its settings apart from an installed
  OrcaSlicer.
