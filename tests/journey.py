"""A whole journey, played by script: outfitting, the trail with its events and rivers, a
hunt, a save on the way, to Oregon or to the last death. Shots and the texts the game
draws go to --out. Extra arguments go to the game (-16, --wav FILE, --sound ...).

    py tests/journey.py --exe build/Release/oregon.exe --out work/journey
"""
import os
from drive import Game, options

CONT, OK, HUNT, REST = (452, 373), (243, 213), (567, 390), (567, 228)


def outfit(g, seed=0, who='Anna Bly', job=227, buy=(9, 20, 20, 3, 3, 3, 2000), month=(360, 336)):
    """From the title to Independence, on the first of April as a banker."""
    g.run(13000)
    g.shot('title')
    g.run(seed * 137)                            # the game's dice run on while it waits
    g.click(515, 411); g.run(2000)               # Travel the Trail
    g.click(433, 410); g.run(3000)               # New Game
    g.type(who); g.click(450, 246); g.click(87, job)
    g.shot('register'); g.click(468, 374); g.run(3000)
    for n in buy:
        g.type(str(n)); g.key('ENTER')
    g.shot('store'); g.click(350, 410); g.run(1500)
    g.click(*month); g.run(2500)
    g.shot('independence')


def hunt(g, aims=((200, 150), (300, 170), (420, 160), (500, 200), (120, 200), (360, 230))):
    g.clear(); g.click(*HUNT); g.run(2500); g.shot('hunt')
    print('hunt:', g.screen()[-200:])
    for i in range(30):
        if 'Hunting Outcome' in g.screen():          # the time ran out
            break
        g.click(*aims[i % len(aims)], after=700)
        if i in (4, 14):
            g.shot('hunt')
    if 'Hunting Outcome' not in g.screen():
        g.click(427, 407); g.run(2500)               # End Hunting
    g.shot('hunted')
    print('hunted:', g.screen()[-300:])
    g.click(*OK); g.run(1000); g.shot('after')


def rest(g, days=3):
    g.click(*REST); g.run(500); g.type(str(days)); g.key('ENTER', 1500 + 1500 * days)


def pounds(s, old):
    w = s.split()
    n = [int(w[i - 1]) for i, x in enumerate(w) if x == 'lbs.' and w[i - 1].isdigit()]
    return n[-1] if n else old


def over(g):
    """The last death, or the Willamette Valley: the pages after it, back to the title."""
    print(f'{g.ms:.0f} the end:', g.screen()[-200:])
    g.run(1500); g.shot('theend')
    for i in range(6):
        g.clear(); g.click(324, 423); g.click(512, 392); g.run(3000); g.shot('over')      # OK is in one of two places
        print('   over:', g.screen()[-200:])
        if 'enter your name' in g.screen():                   # a place on the List of Legends
            g.key('ENTER', 1500); g.shot('legend')


def raft(g, x=280):
    """Down the Columbia: the mouse steers. ponytail: one course held, what it hits it hits."""
    g.click(358, 393, 1500)
    for i in range(300):
        g.move(x, 300); g.run(1500)
        if i % 8 == 0:
            g.shot('raft')
        s = g.screen()
        if 'Everyone in your party' in s or 'have reached' in s:
            return over(g)
        if 'You Lost' in s:
            print(f'{g.ms:.0f} rock:', s[s.rindex('You Lost'):][:160]); g.shot('rock')
            g.clear(); g.key('ENTER', 500)


def travel(g, days=900, hungry=250):
    """Goes on until the journey is over; what every halt was."""
    still, halts, unknown, food, rested = 0, 0, 0, 9999, 0
    g.clear(); g.click(*CONT)
    for _ in range(days * 2):
        g.clear(); g.run(1000)
        s = g.screen()
        if 'Everyone in your party' in s or 'Willamette' in s:
            return over(g)
        food = pounds(s, food)
        if any(w in s for w in ('Moving', 'Delayed', 'Resting')) and 'Stopped' not in s:
            still = 0
            if 'Very Poor' in s and food > 100 and g.ms > rested + 15000:
                g.click(*CONT); g.run(500); rest(g); rested = g.ms; g.clear(); g.click(*CONT)
            continue
        still += 1
        if still < 4:
            continue
        still = 0; halts += 1
        g.shot('halt'); g.clear(); g.click(*CONT); g.run(1200)
        s = g.screen()
        if 'You must cross' in s:
            g.shot('river'); deep = float(s.split('and  ')[1].split()[0]) if 'and  ' in s else 9
            g.clear(); g.click(145, 132 if deep < 2.5 else 187); g.run(9000); g.shot('crossed')
            print(f'{g.ms:.0f} river, {deep} ft:', g.screen()[-120:])
            g.click(*OK); g.run(500); g.click(*CONT)
        elif 'Which way' in s or 'trail divides' in s:
            print(f'{g.ms:.0f} fork:', s[-160:])
            g.shot('fork'); g.click(147, 123 if 'Raft' in s and not os.environ.get('RAFT') else 178)     # the short ways; the toll road, or RAFT=1
            g.run(1500)
            if 'Raft' in s and os.environ.get('RAFT'):
                g.clear()
                return raft(g)
            g.click(*OK); g.click(*CONT)
        elif 'Moving' in s:
            print(f'{g.ms:.0f} on again:', s[:100])
            unknown = 0
            if food < hungry:
                hunt(g); food = pounds(g.screen(), food); g.clear(); g.click(*CONT)
        else:
            g.shot('modal'); print(f'{g.ms:.0f} MODAL:', s[-300:])
            g.clear(); g.click(*OK); g.run(700); g.click(*CONT); g.run(1500)
            print('   then:', g.screen()[-200:])
            unknown += 1
            if unknown == 4:          # the last page, its text drawn while a hunt was being closed
                return over(g)
    g.shot('end')


if __name__ == '__main__':
    o, extra = options()
    os.makedirs(o.out, exist_ok=True)
    g = Game(o.exe, o.out, *extra, data=o.data, wd=int(os.environ.get('WD', 600)))
    try:
        outfit(g, int(os.environ.get('SEED', 0)))
        travel(g)
    finally:
        print(f'end at {g.ms:.0f} ms'); g.quit()
