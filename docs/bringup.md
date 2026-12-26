# Bring-up notes

What stood in the way, what it was, and what moved it.

## The registration check

`OREGON.EXE` can say that it "has not been properly duplicated and registered". At the
start it reads `PRODUCT.PF` (350 bytes: a product number, whether this is a single
copy or a site license, the licensee's name) and compares it with its own numbers. The
copy this was made with passes by itself: a retail, single-computer copy with no
licensee. Nothing about the check was changed, and it runs every time.

## Overlays

The program is 274 KB, 116 KB of it in 44 overlays of Borland's overlay manager
(VROOMM). They are laid out at fixed addresses once (see
[architecture.md](architecture.md)); pcrecomp's `vroomm.py` does the reading.

## Code nothing points at

What `tools/lift.py` had to learn for this program, beyond the siblings' lifters:

- Borland `switch` tables whose arms are kept in local variables (`jmp word [bp-X]`),
  in the Genus GX graphics library.
- GX's tables of drawing routines, filled in by code at the start.
- Interrupt handlers handed to DOS or to the mouse driver in `dx`, and the sound
  drivers' handlers, written into the vector table by their own code.
- Two entry points found by playing: `tools/ot_seeds.txt`.

A call to an address nobody lifted ends a headless run at once. It used to go on, and
the garbage after it looked like ten other bugs.

## Waiting takes no time

The game waits by reading its clock or asking GX for an event in a tight loop. Emulated time
moved on once every 2,000 loops, so a wait of a second took minutes, and a
river crossing looked like a hang. Each of the two calls now takes 20 us of emulated
time, about what a 486 needed.

## No letters on the forms

The forms use the VGA's own 8x16 characters, which the game asks the BIOS for (INT 10h, 1130h).
There is no ROM here, and none may be shipped, so the shapes in `src/font8x16.h`
were written by hand.

## The wagon stopped for good

After the first river the game stood still with the wagon "Moving", the second time
it played a sound. `SBLASTER.COM`, the game's own driver, has port 220h and **IRQ 7**
built in; the card here raised IRQ 5, as the siblings' cards do. The first
sound's end was never reported, and before the next one the driver waits for it.
Two smaller things were wrong on the same path: the driver opens interrupts for
one instruction at a time while it waits (`sti` ... `cli`), so an interrupt that is due must be
delivered right at the `sti`; and it wants to see the card busy now and then
while a sound plays.

## Effects, but no music

MIDPAK took the tunes and never played a note: no key-on ever reached the OPL2. It
isn't driven by the PC's timer. It programs the **CMOS clock** (ports 70h and 71h) for
its periodic interrupt, IRQ 8, 1024 times a second. The model had no such clock and
read it as FFh. With one, the splash tune, the title, the landmarks and the funerals have their music.
