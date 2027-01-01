# Changelog

## Unreleased

- The letters on the forms are Spleen 8x16 (BSD-2-Clause), in place of a table of unclear origin.

## [0.1.0] - 2026-12-26

- `OREGON.EXE` 3.0, its 44 overlays and seven sound driver files lifted to C from the
  player's own copy.
- 256 colors (VESA) and the game's own 16-color mode (`--16`).
- Whole journeys by script: outfitting, events, rivers, forks, hunting, resting.
- Saving, loading, exported trail logs and the List of Legends, all in `saves/`.
- Music and effects on the Sound Blaster, AdLib and PC speaker.
- `Setup.cmd` takes a folder or a .zip of the game.
- Sharp text (`--sharp-text 1`, or the menu): the game's letters at the window's own size. Off by default.
- Smooth trail (`--smooth 1`, or the menu): the ground moves between the game's steps. Off by default.
- `Setup.cmd` also takes a folder with the .zip in it, and stops if the pcrecomp beside it is too old.
- Fixed: a log sent to a file lost its last part in a crash.
- Fixed: the wagon stopped for good at the second sound (the sound card was on the wrong interrupt).
- Fixed: no music (MIDPAK runs it from the CMOS clock).
