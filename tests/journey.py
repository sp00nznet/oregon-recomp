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


def sprites(g):
    """The river's five sprites (the raft, three rocks, the mark on the map), out of the game's
    memory: a table of far pointers on the stack, found by the raft's size, 72x61."""
    m = g.peek(0, 0xFFFF, 'S')
    for o in range(0, 0xFFE0, 2):
        off, seg = m[o] | m[o + 1] << 8, m[o + 2] | m[o + 3] << 8
        if seg < 0x2000 or seg > 0x9F00 or off > 15:
            continue
        w = g.peek(off + 0x24, 4, f'{seg:X}')
        if w == bytes((61, 0, 72, 0)):
            return [(int.from_bytes(m[i:i + 2], 'little'), f"{int.from_bytes(m[i + 2:i + 4], 'little'):X}") for i in range(o, o + 20, 4)]
    raise SystemExit('the raft is not in memory')


def raft(g):
    """Down the Columbia. The mouse steers; the rocks are read from the game's memory, never written."""
    g.click(358, 393, 1500)
    ptrs, rocks, best = sprites(g), 0, 275
    for i in range(1500):
        x, *rest = [int.from_bytes(g.peek(o + 0x20, 2, s), 'little') for o, s in ptrs]
        danger = []
        for o, s in ptrs[1:4]:
            b = g.peek(o + 0x20, 8, s); rx, ry, h, w = (int.from_bytes(b[k:k + 2], 'little') for k in (0, 2, 4, 6))
            if 60 < ry < 300:                              # it comes down from a point far above: where it will be beside the raft
                k = max(1, (275 + 112) / (ry + h / 2 + 112)); c = 293 + (rx + w / 2 - 293) * k
                danger.append((c - 34, c + 34, ry))
        def cost(t):
            return sum((min(t + 72, r) - max(t, l)) * y for l, r, y in danger if t < r and t + 72 > l) * 100 + abs(t - x)
        best = min(range(84, 388, 8), key=cost)
        g.move(best + 36, 300); g.run(150)
        if i % 40 == 0:
            g.shot('raft'); print(f'{g.ms:.0f} raft {x} -> {best}, rocks {[(round(l + 34), y) for l, _, y in danger]}, mark {rest[3]},{int.from_bytes(g.peek(ptrs[4][0] + 0x22, 2, ptrs[4][1]), "little")}')
        s = g.screen()
        if 'Everyone in your party' in s or 'have reached' in s or 'Willamette' in s:
            return over(g)
        if 'You Lost' in s:
            rocks += 1; print(f'{g.ms:.0f} rock:', s[s.rindex('You Lost'):][:160]); g.shot('rock')
            g.clear(); g.key('ENTER', 500)
    g.shot('raftend')


def trade(g, want=92, n=10, tries=6):
    """Bullets, say: the first offer is taken."""
    for t in range(tries):
        g.click(567, 65); g.run(1200); g.shot('trade')
        g.click(217, want + 7); g.type(str(n)); g.clear(); g.click(305, 214); g.run(2500); g.shot("offer")
        s = g.screen(); print(f'{g.ms:.0f} trade:', s[-300:])
        g.clear(); g.click(312, 135); g.run(1500); g.shot('traded'); print('   then:', g.screen()[-300:])
        g.key('ENTER', 800)
        if 'deal' in s:
            return


def options_page(g, speed=None, secs=None):
    """Options: how fast the trail goes by (0 slow, 1, 2 fast), and the length of a hunt in seconds."""
    g.click(452, 422); g.run(1500)
    if speed is not None: g.click((177, 222, 267)[speed], 307)
    if secs is not None: g.click(147 + 30 * (secs // 20 - 1), 367)
    g.shot('options'); g.click(253, 424); g.run(1500)


def travel(g, days=900, hungry=250):
    """Goes on until the journey is over; what every halt was."""
    still, halts, unknown, food, rested = 0, 0, 0, 9999, 0
    patience = 10 if os.environ.get('SPEED') == '0' else 4      # a slow day passes without a word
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
        if still < patience:
            continue
        still = 0; halts += 1
        g.shot('halt'); g.clear(); g.click(*CONT); g.run(1200)
        s = g.screen()
        if 'You must cross' in s:
            g.shot('river'); deep = float(s.split('and  ')[1].split()[0]) if 'and  ' in s else 9
            way = os.environ.get('CROSS', 'ford' if deep < 2.5 else 'float')
            if way == 'ferry' and 'ferry' not in s: way = 'float'
            g.clear(); g.click(146, {'ford': 133, 'float': 188, 'ferry': 243}[way]); g.run(9000); g.shot('crossed')
            print(f'{g.ms:.0f} river, {deep} ft, {way}:', g.screen()[-120:])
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
        elif 'Export Trail Log' in s:               # the hunt was over before its End button was clicked
            g.click(373, 424); g.run(500); g.click(*CONT)
        elif 'have to trade for one' in s:          # a broken part and no spare
            g.click(*OK); trade(g, {'wheel': 108, 'axle': 124, 'tongue': 140}[s.split('broken wagon ')[-1].split()[0]], 1, 20)
            g.clear(); g.click(*CONT)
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
        e = lambda k, d=None: int(os.environ.get(k, -1 if d is None else d))
        job = e('JOB', 0)                                     # 0 banker ... 7 teacher; the poorer buy less
        outfit(g, e('SEED', 0), job=227 + 20 * job, buy=(9, 20, 20, 3, 3, 3, 2000) if job in (0, 3, 5) else (4, 5, 10, 0, 0, 0, 600))
        if e('SPEED') >= 0 or e('SECS') >= 0:
            options_page(g, e('SPEED') if e('SPEED') >= 0 else None, e('SECS') if e('SECS') >= 0 else None)
        if e('TRADE') >= 0:
            trade(g)
        travel(g)
    finally:
        print(f'end at {g.ms:.0f} ms'); g.quit()
