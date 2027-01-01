# The Oregon Trail Deluxe (DOS) — Static Recompilation

Static recompilation of **The Oregon Trail Deluxe** (MECC, 1992, version 3.0 for DOS)
from its shipping `OREGON.EXE` to C, built as a native Windows program. Its functions,
including the 44 Borland overlays and the sound drivers it loads, are lifted to C and run
against a small model of a 1992 PC (DOS, VGA with VESA, mouse, Sound Blaster). The
game's own code does everything else. No DOSBox, no emulator.

**Which Oregon Trail is this?** The 1992 one with the mouse, 256 colors, the map and
the wagon in the corner. The 1985 Apple II game ("You have died of dysentery") is a
different program with a project of its own:
[oregontrail-apple2-recomp](https://github.com/sp00nznet/oregontrail-apple2-recomp).

Built on the [pcrecomp](https://github.com/sp00nznet/pcrecomp) toolchain; the runtime and
lifter driver came from the [Mario Is Missing! (DOS)](https://github.com/sp00nznet/marioismissing-dos)
recomp.

![Fort Laramie: the trail screen, running as recompiled native code](docs/screenshots/trail.png)

## Status

**Early alpha: it plays, from Matt's store to Oregon.** It was tested by script and
has **not been played by hand**: a program clicked through whole journeys, and the frames were looked at.

| Area | State |
|---|---|
| Version | 3.0 for DOS, `OREGON.EXE` of 273,648 bytes |
| Lift (`tools/lift.py`) | 1,661 functions, 105,072 instructions, none left out; 44 overlays, seven sound driver files |
| Outfitting, travel, events, rivers, the raft, forks, hunting, trading, resting | Working; whole journeys by script with every occupation, some to Oregon |
| Saving, loading, trail log, List of Legends | Working, kept in `saves\` |
| 256 colors, 16 colors | Both working |
| Sound Blaster, AdLib, PC speaker | Music and effects working, each measured |
| Sharp text, smooth trail | Working, off by default |
| Pad | The stick is the mouse; tested with a software pad, not a real one |
| Linux, macOS | Not yet |

What was tried and how: [docs/STATUS.md](docs/STATUS.md).

## Getting Started

You need **your own copy of The Oregon Trail Deluxe for DOS**, version 3.0: the folder
with `OREGON.EXE` and `OREGON.GXL`, a .zip of it, or a folder with that .zip in it.
Nothing from the game is in this repository or downloaded for you; everything is
built on your machine from your copy.

### The setup script

1. Download this repository (the green **Code** button, then **Download ZIP**) and
   unzip it somewhere with 1 GB free.
2. Double-click **`Setup.cmd`**.
3. Play with the **`The Oregon Trail Deluxe`** shortcut in that folder.

The script checks for Python 3, CMake, Git and the Visual Studio 2022 C++ compiler and
asks before installing any of them (`-Yes` answers yes to every install), fetches the
pcrecomp toolkit beside this folder, asks where your game is (`Setup.cmd -GameDir
C:\OREGON` or `-GameDir oregon.zip` skips the question), copies its files into `game\`, lifts,
builds and runs the self-test. A rerun skips finished steps; if it stops, it says why, and
the details are in `setup.log`.

### By hand

The same steps as commands, with what they print: [docs/building.md](docs/building.md).

## Usage

It is played with the mouse. Alt+S and Alt+M turn the sound and the music off and on,
Alt+E ends a journey, Alt+Q ends the game; the **Options** button in the game has the rest.
Saved games, the List of Legends and settings go to `saves\`; `game\` is only read.

The window is the shared pcrecomp presenter's: F11 or Alt+Enter toggles fullscreen, F12
changes the scaling, F10 or a right-click on the black bars opens its menu. **Sharp text**
and **Smooth trail** are there too, both off until you tick them; they change the picture, never the game.

```
build\Release\oregon.exe                      play
build\Release\oregon.exe --16                 in 16 colors, the game's own -16
build\Release\oregon.exe --sound adlib        or sb, speaker, none; kept
build\Release\oregon.exe --configure          the game's own sound setup
build\Release\oregon.exe --sharp-text 1       the letters at the window's own size
build\Release\oregon.exe --smooth 1           the trail's ground moves between the game's steps
build\Release\oregon.exe --classic            the plain picture, whatever the settings say; keeps them
```

All options are at the top of [`src/main.c`](src/main.c).

**A Nintendo 3DS port?** Likely, but not tried. The program is small, holds still most of the time
and is played by pointing, which suits the touch screen. The picture is the hard part: every screen
is 640x480 with 8-pixel-wide letters, four times the touch screen's pixels, so it would have to pan
or have its text drawn again.

## Building from source

[docs/building.md](docs/building.md). How the pieces fit is in
[docs/architecture.md](docs/architecture.md), what stood in the way in
[docs/bringup.md](docs/bringup.md), and how it is tested in [docs/testing.md](docs/testing.md).

## Screenshots

All from the recompiled game's own frames.

| | |
|---|---|
| ![Title](docs/screenshots/title.png) | ![Matt's General Store](docs/screenshots/store.png) |
| ![Crossing the Kansas River](docs/screenshots/river.png) | ![Hunting](docs/screenshots/hunt.png) |
| ![A funeral on the trail](docs/screenshots/funeral.png) | ![The Willamette Valley](docs/screenshots/oregon.png) |
| ![The same in 16 colors](docs/screenshots/16.png) | ![Sharp text, in a window 1080 pixels high](docs/screenshots/sharp.png) |

## Contributors

See [CONTRIBUTORS.md](CONTRIBUTORS.md) for who did what, and [CONTRIBUTING.md](CONTRIBUTING.md)
before a pull request.

## License

MIT for the code in this repository ([LICENSE](LICENSE)); ymfm, the OPL2, is
BSD-3-Clause, and the Spleen font BSD-2-Clause. See [NOTICE.md](NOTICE.md). The Oregon Trail Deluxe itself is not
included and remains its owners'.
