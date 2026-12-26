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
