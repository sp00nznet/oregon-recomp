# Architecture

```
game/OREGON.EXE, the sound drivers --> tools/lift.py --> work/ot/gen/*.c --+
   (your copy)                          + pcrecomp      (never committed)  +--> MSVC --> oregon.exe
                                                       src/*.c ------------+
                                                       (a 1992 PC)
```

| Part | What it does | Code |
|---|---|---|
| Lift driver | Places the overlays, finds every function, writes the C | [`tools/lift.py`](../tools/lift.py) |
| pcrecomp | The 16-bit decoder and lifter, the overlay reader, the CPU model, the window | [sp00nznet/pcrecomp](https://github.com/sp00nznet/pcrecomp) |
| DOS, BIOS, VESA, mouse | INT 21h, 10h, 16h, 1Ah, 33h; files | [`src/dos.c`](../src/dos.c) |
| Machine | Timer, CMOS clock, keyboard, interrupts, the calls the lifter can't resolve | [`src/machine.c`](../src/machine.c) |
| VGA | Text, 640x480 in 16 colors, 640x480 in 256 (VESA 101h, 1 MB) | [`src/vga.c`](../src/vga.c) |
| Sharp text, smooth trail | The two picture settings, off by default | [`src/sharp.c`](../src/sharp.c), [`src/smooth.c`](../src/smooth.c) |
| Audio | OPL2 (ymfm), Sound Blaster DSP and DMA, PC speaker | [`src/audio.c`](../src/audio.c), [`src/opl.cpp`](../src/opl.cpp) |
| Host | The presenter's hooks, saves, the scripted runs | [`src/host.c`](../src/host.c), [`src/main.c`](../src/main.c) |

## Memory

One flat array of 1 MB, addressed as a real-mode PC does. The program is loaded at
segment 0110. DOS hands out memory up to 9F000.

The 44 overlays of the Borland overlay manager (VROOMM, 115,918 bytes) are not
swapped. Each has its own place for good, in address space a PC would have given to
ROMs and adapters (B000, C000 to DFFF, F100), so every overlaid function has one
address and can be lifted once. The game's own overlay manager still starts and
reads its tables; it never has to load anything.

The sound drivers are separate files the game loads into allocated memory
(`SBLASTER.COM` or `ADLIB.COM` or `IBMSND.COM`, `MIDPAK.COM`, one `.ADV`). They are
lifted from the player's files too. When the game reads one, the host recognizes
the bytes and ties the segment it landed in to the lifted code.

## Time

Lifted code can't be interrupted, so every loop's jump back counts down and calls
`recomp_tick()`. It moves emulated time on, renders the audio up to each interrupt that
fell due, runs the interrupt's handler, and gives the window a frame.

In a window emulated time is the wall clock. Headless it only depends on what the
game did, so the same script gives the same frames, and a run goes 10 to 13 times
faster than real time. Two of the game's routines, the one reading its clock and
the one asking for the next event, take 20 us of emulated time (`guest_clock`): the
game waits by calling them, and without the charge it called them millions of times.

## The picture settings

Both only look at what the game draws; its memory, its picture and its time are the same with
them on or off ([testing.md](testing.md)).

**Sharp text.** Every letter goes through one routine of the GX library. `tools/lift.py` puts a call before and
after it: the letter's bits are read from the game's font and what lies under it from the
screen. The window's picture is then made at the window's own size: the game's picture without its letters,
scaled as set, and the letters on top, from their own bitmaps with the stairs taken out of the curves
(EPX three times over). Before each picture a letter's ink is looked for on the screen, so
text that was wiped or covered needs no bookkeeping. Labels that are part of a drawing, such as those
under the trail's icons, stay as drawn. The CRT scaling is a look of the 640x480 picture, so sharp text is off with it.

**Smooth trail.** The ground at the foot of the trail view is one copy, 5 pixels further every 75 to 175 ms.
The strip from before and after it gives the whole pixels in between.

What was left out, and why:

- *A wider trail, hunt or river.* Every screen is one 640x480 page. The trail view is a 262-pixel pane
  with the icons, the map and the log around it; the hunting field and the river are single paintings
  of just their size, and the animals enter at the field's edge. More width would mean painting scenery that
  does not exist, and in the hunt more field to shoot at.
- *A smooth hunt.* An animal steps about 16 to 24 pixels, ten times a second. A shot is tested against the animal's own
  pixels where the game has it, so an animal drawn between two steps would not be where the bullet hits.
- *A smooth wagon.* It is four drawings in one place; there is nothing between them. The mountains already move 1 pixel at a time.

## Sound

Two timers drive it. The game has the PC's timer (18.2 a second). The music is
played by MIDPAK 2.0 from the CMOS clock's periodic interrupt (IRQ 8, 1024 a
second), which is why the music doesn't disturb the game's timer. MIDPAK writes the
notes to the OPL2. Effects are 8-bit samples through the Sound Blaster on port 220h,
DMA 1 and IRQ 7, which is what the game's `SBLASTER.COM` has built in.

## Files

`game/` is only read. A file the game opens for writing is copied to `saves/` first,
and from then on read from there: `LEGENDS.LST`, `OT.CNF`, the saved games
(`*.GAM`) and exported trail logs.
