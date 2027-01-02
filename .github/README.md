<div align="center">

<img src="images/whale.png" alt="BlueWhaleSlicer logo: a blue whale" width="140">

# BlueWhaleSlicer

**A 3D printing slicer that works against cracks between the layers.**

Based on [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) 2.5.5 · License: [AGPL-3.0](../LICENSE.txt)

[Deutsch](README.de.md)

</div>

Tall parts like to crack between two layers, because every new layer shrinks and pulls on the ones below.
BlueWhaleSlicer calculates where that happens, shows you the places and counteracts it. Everything else is OrcaSlicer, with
its calibrations, printer profiles and settings.

## What is new

### See where a part could crack

![A box in the preview, its corners marked red as stress risk](images/stress-risk.png)

After slicing, the preview marks the places at risk in red, as the line type **Stress risk**. BlueWhaleSlicer
also warns before printing: it names the place where a part can crack or come loose from the bed, and recommends what helps.
The warning is on by default. You can turn it off in the tab **Strength**.

### Stress balancing

<img src="images/stress-balancing.png" alt="The settings of stress relieved infill and stress balancing" width="420">

Two check boxes in the process settings, tab **Strength**:

- **Stress balancing** chooses fan speed, nozzle and bed temperature for each part, within limits that you set.
- **Stress relieved infill** keeps the infill away from walls that are pulled too hard. It works with every infill pattern.

Both are off by default. As long as they are off, the G-code is the same as OrcaSlicer's.

### Calibrate it on your printer

![Three separate strips on the print bed, each with a grip](../docs/stress-calibration/bild_1.png)

Three strips, without the formula, with half and with all of it, show how much tension your plastic builds up and whether the
formula lowers it. That takes about 1 hour and 10 g. You let them cool down on the bed, bend the plate until they are free and
measure with a stair that is printed along. You measure once right away and once an hour later. Then you enter the numbers, and stress balancing adjusts fan, nozzle and bed to your
printer. **This works with every material.**
**[Step-by-step guide with pictures](../docs/stress-calibration/README.md)**

### A theme of its own

Dark blue instead of black, with its own set of symbols from the sea.

## Good to know

- **Calculated, not proven.** The formula comes from a simulation. There is no series of measurements yet that shows how much
  it helps on real parts.
- **For all materials.** Balancing, red places and calibration follow the type of your filament, from PLA, PETG, ABS and nylon to
  polypropylene. PETG is calculated most precisely; for the other plastics the calibration helps all the more.
- **Built and tried on Linux only.** Windows and macOS are untested.
- **Ready to download.** Finished versions are under [Releases](https://github.com/santahx/BlueWhaleSlicer/releases/latest).

## Build it on Linux

You need Docker, some patience and a lot of free disk space. Nothing is installed on your computer besides the container.

```shell
git clone https://github.com/santahx/BlueWhaleSlicer.git
cd BlueWhaleSlicer
bluewhale/docker/bws.sh image       # once: the container
bluewhale/docker/bws.sh deps        # once: the libraries, takes long
bluewhale/docker/bws.sh tbb         # once: one library without LTO
bluewhale/docker/bws.sh configure
bluewhale/docker/bws.sh build OrcaSlicer
bluewhale/docker/bws.sh paket       # packs the AppImage
```

After that only changed files are compiled again.

## More

- [How stress balancing works](../docs/HLSD/stress-balance.md)
- [Notes on building, updating and the theme](../bluewhale/LIESMICH.md) (German)
- [OrcaSlicer's original README](../README.md) and the [OrcaSlicer wiki](https://www.orcaslicer.com/wiki), which explains all
  other settings

## Credits and license

BlueWhaleSlicer is an independent fork. It is not made or supported by the OrcaSlicer team, so please do not report its bugs
there.

It stands on the work of [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer),
[Bambu Studio](https://github.com/bambulab/BambuStudio), [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer),
[SuperSlicer](https://github.com/supermerill/SuperSlicer) and [Slic3r](https://github.com/Slic3r/Slic3r), and everyone who
contributed to them. Like them it is licensed under the
[GNU Affero General Public License, version 3](../LICENSE.txt). The license notes in
[OrcaSlicer's README](../README.md#license) apply here as well.
