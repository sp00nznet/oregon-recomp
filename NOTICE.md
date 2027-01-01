# Notice

The MIT license in [LICENSE](LICENSE) covers what is ours in this repository:
the runtime, the lifter driver, the setup scripts, the tests and the
documentation. It does not cover the game.

*The Oregon Trail Deluxe* is © 1992 MECC, and is not ours to license. Its
programs and data are not in this repository and are
excluded by `.gitignore`. The screenshots show the running game.

- You need your own copy of the game to use any of this. Setup copies your
  files into `game/`; the pipeline reads them from there.
- Lifted code is a derivative work of the program it came from. Anything the
  pipeline writes into `work/` carries whatever license the original carries,
  not this one. The MIT grant stops at our own work.

## Third-party code

| Path | Upstream | License |
|---|---|---|
| `third_party/ymfm/` | [ymfm](https://github.com/aaronsgiles/ymfm), © 2021 Aaron Giles; OPL family sources only, unmodified | BSD-3-Clause, [third_party/ymfm/LICENSE](third_party/ymfm/LICENSE) |
| `third_party/spleen/`, `src/font8x16.h` | [Spleen](https://github.com/fcambus/spleen) 8x16 2.3.0, © 2018-2026 Frederic Cambus; 95 characters as a C table | BSD-2-Clause, [third_party/spleen/LICENSE](third_party/spleen/LICENSE) |

The runtime (`src/`) and `tools/lift.py` began as the
[Mario Is Missing! (DOS) recomp](https://github.com/sp00nznet/marioismissing-dos)'s,
our own MIT work. The build uses, but does not include, the
[pcrecomp](https://github.com/sp00nznet/pcrecomp) toolkit (MIT).
