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

By script ([testing.md](testing.md)), headless, with no missing function in any run:

- **To Oregon.** A party left Independence on April 1, 1848, was at The Dalles on September 25
  (1,839 miles), was saved there, loaded in a new process, and took the Barlow Toll Road to the
  Willamette Valley on October 6 with two people alive. 1,284 points, seventh
  on the List of Legends. The same save in 16 colors arrives too, with 1,289.
- **Down the Columbia instead.** From that save the raft hits rocks, loses supplies and people, and is
  destroyed; the script holds one course and has never brought it to the landing.
- **The other ending.** Most journeys end with "Everyone in your party has died", between 1,200 and
  1,800 miles, then the title and the List of Legends. One whole journey was played in 16 colors.

| Screen | State |
|---|---|
| Title, Introduction, List of Legends | Working; the title and the legends take turns; a score is entered and kept |
| Party and occupation, Matt's General Store, the month | Working, with the mouse and the keyboard |
| Travel, map, weather, the log | Working |
| Events: illness, death, theft, fire, lost trail, broken parts, found supplies | Seen in the journeys |
| Rivers | Floated and seen to tip over; fording and the ferry offered, not tried by the script |
| Hunting | Squirrels, deer, buffalo, bears; shots, dry clicks, the 200 lb limit |
| Trade, Talk, Guide, Status, Rations, Rest, Pace | Open and answer; no trade was made |
| Saving and loading | A saved game loaded in a new run shows the same Status page |
| Export Trail Log | Writes `LOG1.TXT` to `saves\` |
| Options: help, credits, sound setup (`--configure`) | Open and draw correctly |
| `--16` | A whole journey in 16 colors |

## Sound

Measured from `--wav`, 40 seconds from the start (RMS of 32,768): Sound Blaster and AdLib play the splash
tune at 1,400 to 3,200 and the title at 900 to 1,600; the PC speaker its own version of
both; `--sound none` is silent. With the Sound Blaster and the AdLib the music is the same chip, so it is the same music.
Effects are 8-bit samples at 9 kHz: the gunshot, the dry click, the hit, accidents and illness.
The music plays at the title, the landmarks and the funerals, not while the wagon rolls. That is the game's own choice.

The 8x16 letters on the forms are drawn by us, not copied from a PC's ROM, so a pixel
may differ from what a certain VGA card showed.

## Not done

- The raft's landing has not been seen: every scripted ride ended in the river.
- The script plays a banker who buys the same things each time.
- A pad was not tried by hand.
- Slower or faster simulation speeds, and whole journeys with the other occupations.
- Thin leftovers of the trail screen's lines show at the bottom edge of the last page; whether the original has them too is not known.
