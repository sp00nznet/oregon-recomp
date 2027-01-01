# Status

Everything here was seen in the recompiled game's own frames, or measured as said.

## The copy

`OREGON.EXE`, 273,648 bytes, version 3.0 (its Credits page says so), Borland C++ of
1991, not packed. It passes the game's own registration check by itself
([bringup.md](bringup.md)); nothing in it is changed.

## The lift

1,661 functions, 105,072 instructions, no instruction left out: the program, its 44
overlays and the seven sound driver files. 56 switch tables. It needs no change to
pcrecomp's `main`.

## What was played

**By script only ([testing.md](testing.md)); nobody has sat down and played it by hand.** Headless, with no missing function in any run:

- **To Oregon.** A party left Independence on April 1, 1848, was at The Dalles on September 25
  (1,839 miles), was saved there, loaded in a new process, and took the Barlow Toll Road to the
  Willamette Valley on October 6 with two people alive. 1,284 points, seventh
  on the List of Legends. The same save in 16 colors arrives too, with 1,289.
- **Down the Columbia instead.** From that save the script steers the raft between the rocks, which it reads from the
  game's memory. Of four rides one reached the landing ("Pulling up on shore...") and the Willamette Valley, after hitting two
  rocks; the others hit more and lost the raft.
- **Every occupation.** Whole journeys as each of the eight. The banker, the doctor and the merchant have reached Oregon
  (778, 1,007 and 2,073 points); the blacksmith, carpenter, farmer, saddlemaker and teacher, who start poorer, died on the way.
- **The other ending.** Most journeys end with "Everyone in your party has died", between 1,200 and
  1,800 miles, then the title and the List of Legends. One whole journey was played in 16 colors.

| Screen | State |
|---|---|
| Title, Introduction, List of Legends | Working; the title and the legends take turns; a score is entered and kept |
| Party and occupation, Matt's General Store, the month | Working, with the mouse and the keyboard |
| Travel, map, weather, the log | Working |
| Events: illness, death, theft, fire, lost trail, broken parts, found supplies | Seen in the journeys |
| Rivers | Forded, floated and by ferry; fording 5.5 feet of water sank the wagon and drowned somebody |
| Hunting | Squirrels, deer, buffalo, bears; shots, dry clicks, the 200 lb limit |
| Trade | Offers taken and in the log: 10 bullets for a wagon wheel, a wheel for 98 bullets when one broke; "nobody here's got 10 bullets to spare" too |
| Talk, Guide, Status, Rations, Rest, Pace | Open and answer |
| Saving and loading | A saved game loaded in a new run shows the same Status page |
| Export Trail Log | Writes `LOG1.TXT` to `saves\` |
| Options: simulation speed, hunting time | Whole journeys at Slow and at Fast; 40-second hunts |
| Options: help, credits, sound setup (`--configure`) | Open and draw correctly |
| `--16` | A whole journey in 16 colors |

## Sound

Measured from `--wav`, 40 seconds from the start (RMS of 32,768): Sound Blaster and AdLib play the splash
tune at 1,400 to 3,200 and the title at 900 to 1,600; the PC speaker its own version of
both; `--sound none` is silent. With the Sound Blaster and the AdLib the music is the same chip, so it is the same music.
Effects are 8-bit samples at 9 kHz: the gunshot, the dry click, the hit, accidents and illness.
The music plays at the title, the landmarks and the funerals, not while the wagon rolls. That is the game's own choice.

The 8x16 letters on the forms are Spleen's (`src/font8x16.h`), a free font, not a VGA card's:
the same size, drawn a little differently.

## The window

On a Windows test machine, with real keys and a pad made of software (`tests/testpad.c`): F11 fills the screen and goes back, F12
goes round the five scalings, F10 opens the menu, the stick moves the pointer and A clicks, to the title's Travel
the Trail and on to New Game.

**Sharp text** and **Smooth trail** ([architecture.md](architecture.md)) are off by default. The same script, a new game with a hunt
and the saved game from The Dalles, gives the same memory (all 1 MB) and the same 640x480 picture at each of its
23 and 24 checks without them, with each alone and with both. A whole journey to Oregon with sharp text writes the same 6,758 lines as without.
With `--classic` both are off and the kept settings are not touched.

## Not done

- Nobody has played it by hand, with a mouse or with a real pad.
- Sharp text is off with the CRT scaling, and in windows no wider than 640.
- Labels that are part of a drawing (under the trail's icons, on the map) stay as drawn.
