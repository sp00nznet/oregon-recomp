# Testing

There is no reference to compare against automatically: the original is never run here.
What there is, all from this folder, all needing your own game in `game\` except the first:

```
build\Release\selftest.exe                                                    # the hardware models, no game data
py tests\journey.py  --exe build\Release\oregon.exe --out work\journey        # a whole journey, by script
py tests\saves.py    --exe build\Release\oregon.exe --out work\saves          # saved in one run, loaded in the next
py tests\livetest.py --exe build\Release\oregon.exe --out work\live           # the real window, clicks and keys
py tests\wintest.py  --exe build\Release\oregon.exe --out work\win            # F10, F11, F12 and the pad; takes over the desktop
py tests\same.py     --exe build\Release\oregon.exe --out work\same --sharp-text 1 --smooth 1    # the game is the same with them
```

- **journey.py** plays the game through its `--drive` option: outfits a banker's party,
  travels, floats the rivers, hunts when food runs low, rests when health is poor, and goes on until the
  Willamette Valley or the last death. It writes a screenshot at every halt and the
  text the game drew (`play.log`). `set SEED=3` first gives another journey: the
  game's random numbers depend on when you click. `set RAFT=1` takes the river at The Dalles
  and not the toll road, and steers it. `JOB=0` to `7` is the occupation, `CROSS=ford`, `float` or `ferry` the way over
  rivers, `TRADE=1` a trade at the start, `SPEED=0` to `2` and `SECS=20` to `120` the game's own options. `--16` and other game options can be
  added at the end.
- **saves.py** ends with an error if the Status page differs after loading in a new
  process, or if anything in `game\` changed.
- **livetest.py** opens the normal window on an invisible desktop, posts mouse and key
  messages to it, and checks that they arrive and that the game keeps to the wall clock.
  Run it in a logged-in session, not over ssh.

- **wintest.py** opens the window in front, on a test machine nobody is using, with `tests/testpad.c` built as
  `xinput1_4.dll` beside the game for a pad.
- **same.py** plays one script twice, without and with the options at the end, and compares the PC's whole
  memory and picture as it goes. `set SAVE=DALLES.GAM` plays that saved game instead of a new one.

Headless runs (`--headless`) have no window and no sound device and are deterministic: the
same options and saves give the same frames. By hand:

```
build\Release\oregon.exe --headless --seconds 40 --shot-at "14000:title.bmp" --wav title.wav
build\Release\oregon.exe --headless --seconds 20 --texts --keys "14000:CLICK@515;411"
```

`--drive` is described at the top of [`src/host.c`](../src/host.c), the other options in
[`src/main.c`](../src/main.c).
