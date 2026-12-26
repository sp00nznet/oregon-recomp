"""A game saved in one run and loaded in the next, and that game/ is only read.

    py tests/saves.py --exe build/Release/oregon.exe --out work/saves
"""
import hashlib, os, sys
from drive import Game, options
from journey import CONT, outfit


def digest(d):
    return {n: hashlib.sha256(open(os.path.join(d, n), 'rb').read()).hexdigest() for n in os.listdir(d)}


def status(g):
    """The Status page: supplies, money, everyone's health."""
    g.clear(); g.click(72, 228); g.run(1500); g.shot('status')
    return g.screen()[g.screen().index('Status'):]


o, extra = options()
os.makedirs(o.out, exist_ok=True)
before = digest(o.data)
g = Game(o.exe, o.out, *extra, data=o.data, wd=100)
outfit(g); g.click(*CONT); g.run(9000); g.click(*CONT); g.run(1000)
was = status(g)
g.click(452, 422); g.run(1500); g.click(390, 62); g.run(2000)      # Options, Save Game
g.type('TRIP1'); g.key('ENTER', 1500); g.shot('saved')
g.quit()
g = Game(o.exe, o.out, *extra, data=o.data, wd=100, save=g.save); g.n = 50
g.run(13000); g.click(515, 411); g.run(2000); g.click(197, 410); g.run(2500)   # Travel the Trail, Load Game
g.shot('load'); g.key('ENTER', 3000)
now = status(g)
g.quit()
ok = {'saved': os.path.exists(os.path.join(g.save, 'TRIP1.GAM')), 'the same after loading': was == now and 'Banker' in was,
      'game/ untouched': before == digest(o.data)}
print(now)
for k, v in ok.items():
    print('ok  ' if v else 'FAIL', k)
sys.exit(not all(ok.values()))
