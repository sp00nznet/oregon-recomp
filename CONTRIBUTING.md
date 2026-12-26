# Contributing

Issues and pull requests are welcome.

## The one rule

**Nothing from the game goes in the repository.** No game files (`game/`), no
lifted C (`work/ot/gen/`), no disassembly listings, nothing generated from the
game's programs. The tool ships; its output is made on each person's machine
from their own copy. `.gitignore` covers the usual paths; check `git status`
before you commit anyway. Screenshots of the game running are fine.

## Where your code comes from

Write it from the game's behavior, hardware documentation and our own tools.
Don't port code from GPL projects (DOSBox, MAME, Wine and the like) or from
anything without a license; see [NOTICE.md](NOTICE.md).

## Before a pull request

1. Lift and build from clean ([docs/building.md](docs/building.md)).
2. Run the self-test and the journey ([docs/testing.md](docs/testing.md)):
   ```
   build\Release\selftest.exe
   py tests\journey.py --exe build\Release\oregon.exe --out work\journey
   ```

## Where a fix belongs

- A bug in the 16-bit lifter, the overlay handling or the CPU model belongs in
  [pcrecomp](https://github.com/sp00nznet/pcrecomp), not here.
- The PC model (DOS, VGA, mouse, sound) lives here in `src/`, and what the lift
  has to be told about this game goes in `tools/lift.py`.
- A wall you got past goes in [docs/bringup.md](docs/bringup.md): what it looked
  like, what it was, what moved it.
