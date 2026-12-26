"""Plays the game through its --drive option: the game stands still while this thinks,
so a run is the same every time. See src/host.c for the commands."""
import argparse, os, subprocess


class Game:
    def __init__(self, exe, out, *args, data='game', save=None, wd=300):
        self.out, self.save = out, save or os.path.join(out, 'save')
        os.makedirs(self.save, exist_ok=True)
        self.text, self.ms, self.n, self.x, self.y = [], 0.0, 0, 320, 240
        self.err = open(os.path.join(out, 'stderr.txt'), 'a')
        self.p = subprocess.Popen([exe, '--headless', '--mute', '--drive', '--data', data, '--save', self.save,
                                   '--watchdog', str(wd), *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=self.err, text=True, encoding='latin-1')
        self.log = open(os.path.join(out, 'play.log'), 'a')
        self._ready()

    def _ready(self):
        """Everything the game wrote until it stands still again."""
        self.last = None
        while True:
            line = self.p.stdout.readline()
            if not line:
                raise EOFError(f'the game ended at {self.ms:.0f} ms, code {self.p.wait()}')
            line = line.rstrip('\n')
            if line.startswith('ready '):
                self.ms = float(line[6:])
                return self.last
            if line.startswith('text '):
                _, x, y, t = line.split(' ', 3)
                self.text.append((int(x), int(y), t))
                self.log.write(f'{self.ms:8.0f} {x},{y} {t}\n')
            else:
                self.last = line

    def do(self, *cmds):
        """Commands that take no game time, then the answer of the last."""
        for c in cmds:
            self.p.stdin.write(c + '\n')
        self.p.stdin.write('run 1\n')
        self.p.stdin.flush()
        return self._ready()

    def run(self, ms):
        self.p.stdin.write(f'run {int(ms)}\n')
        self.p.stdin.flush()
        self._ready()

    def clear(self):
        self.text = []

    def screen(self):
        return ' '.join(t for _, _, t in self.text)

    def wait(self, what, ms=20000, step=100):
        """Runs until the game has written one of the strings since clear(); which one."""
        what = [what] if isinstance(what, str) else what
        end = self.ms + ms
        while True:
            s = self.screen()
            for w in what:
                if w in s:
                    return w
            if self.ms >= end:
                return None
            self.run(step)

    def move(self, x, y, b=0):
        self.x, self.y = x, y
        self.do(f'mouse {x} {y} {b}')

    def click(self, x, y, after=300):
        self.move(x, y)
        self.run(60)
        self.move(x, y, 1)
        self.run(90)
        self.move(x, y)
        self.run(after)

    def key(self, name, after=80):
        self.do(f'down {name}')
        self.run(50)
        self.do(f'up {name}')
        self.run(after)

    def type(self, s):
        for ch in s:
            if ch.isupper():
                self.do('down SHIFT')
            self.key({' ': 'SPACE', '.': 'PERIOD'}.get(ch, ch.upper()))
            if ch.isupper():
                self.do('up SHIFT')

    def shot(self, name=''):
        self.n += 1
        f = os.path.join(self.out, f'{self.n:03d}{"_" + name if name else ""}.bmp')
        self.do(f'shot {f}')
        self.log.write(f'{self.ms:8.0f} -- {os.path.basename(f)}\n')
        self.log.flush()

    def peek(self, off, n, seg='D'):
        return bytes.fromhex(self.do(f'peek {seg} {off:X} {n}').split()[1])

    def word(self, off):
        return int.from_bytes(self.peek(off, 2), 'little', signed=True)

    def hash(self):
        return self.do('hash').split()[1]

    def quit(self):
        try:
            self.p.stdin.write('quit\n')
            self.p.stdin.close()
        except OSError:
            pass
        return self.p.wait(20)


OURS = '--exe', '--out', '--data'


def options():
    a = argparse.ArgumentParser()
    a.add_argument('--exe', default='build/oregon.exe')
    a.add_argument('--out', required=True)
    a.add_argument('--data', default='game')
    import sys                               # what follows -- or isn't ours is the game's
    mine, rest = a.parse_known_args([x for i, x in enumerate(sys.argv[1:], 1) if sys.argv[i - 1] in OURS or x in OURS])
    return mine, [x for i, x in enumerate(sys.argv[1:], 1) if sys.argv[i - 1] not in OURS and x not in OURS]
