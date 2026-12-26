"""The game is the same with a setting on: one script, played without it and with it, and the
PC's whole memory and 640x480 picture compared as it goes (the drive command `hash`).

    py tests/same.py --exe build/Release/oregon.exe --out work/same --sharp-text 1

A new game to the Kansas River and a hunt; with SAVE=name (a saved game in the current folder)
that game instead, for as long.
"""
import os, shutil, sys
from drive import Game, options
import journey


def play(o, extra, name):
    out = os.path.join(o.out, name); os.makedirs(os.path.join(out, 'save'), exist_ok=True)
    save = os.environ.get('SAVE')
    if save: shutil.copy(save, os.path.join(out, 'save'))
    g = Game(o.exe, out, *extra, data=o.data, save=os.path.join(out, 'save'), wd=200); h = []
    def look(tag): h.append((tag, round(g.ms), g.hash())); g.shot(tag)
    try:
        if save:
            g.run(13000); g.click(515, 411); g.run(2000); g.click(197, 410); g.run(2500); g.key('ENTER', 3000)
        else:
            journey.outfit(g, 2)
        look('start')
        g.click(*journey.CONT); g.run(1500)
        if save: g.click(147, 123); g.run(1500); look('fork'); g.click(*journey.OK); g.click(*journey.CONT)
        for i in range(8): g.run(1500); look('trail')
        g.click(*journey.CONT); g.run(1500); g.click(*journey.HUNT); g.run(2500)
        for i in range(12): g.click(150 + i * 28, 150 + i % 4 * 30, after=500); look('hunt')
        g.click(427, 407); g.run(2500); look('hunted')
        g.click(*journey.OK); g.run(800); g.click(72, 228); g.run(1500); look('status')
    finally:
        g.quit()
    return h


if __name__ == '__main__':
    o, extra = options()
    a, b = play(o, [], 'plain'), play(o, extra, 'with')
    diff = [(x, y) for x, y in zip(a, b) if x != y]
    for x, y in diff[:5]: print('DIFFERENT', x, y)
    print(f'{len(a)} places, {len(diff)} different', extra)
    print('PASS' if a and len(a) == len(b) and not diff else 'FAIL')
    sys.exit(bool(diff) or len(a) != len(b))
