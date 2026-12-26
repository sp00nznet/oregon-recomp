"""wintest.py - the presenter's keys and the pad, in the real window, in front, on a test
machine's own desktop (never one somebody is using: it takes the keyboard and the pointer).

    py -3 wintest.py --exe oregon.exe --out work/win [extra game options]

Start it without an oregon.ini beside the exe: CRT scaling is too slow to steer in on a machine with no GPU.
Put tests/testpad.c, built as xinput1_4.dll, beside the exe: it is a pad fed from pad.txt.
The pad's stick steers the pointer to Travel the Trail and to New Game and its A button clicks
them; Start confirms. F10's menu must have our two items, F12 must go round the scalings, F11 fill the screen and go back.
"""
import ctypes, ctypes.wintypes as W, os, re, subprocess, sys, time
from drive import options

u = ctypes.windll.user32
u.SetProcessDPIAware()


def window(pid):
    found = []
    @ctypes.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def f(h, _):
        p = W.DWORD(); u.GetWindowThreadProcessId(W.HWND(h), ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(W.HWND(h)): found.append(h)
        return True
    u.EnumWindows(f, 0)
    return found[0] if found else None


def main():
    a, extra = options(); os.makedirs(a.out, exist_ok=True); here = os.path.dirname(os.path.abspath(a.exe))
    log = os.path.join(a.out, 'win.log'); box = os.path.join(here, 'pad.txt'); checks = []
    env = dict(os.environ, PCRECOMP_MUTE='1', PRESENT_SHOT=os.path.join(os.path.abspath(a.out), 'win.bmp'), PRESENT_SHOT_AT=os.environ.get('SHOT_AT', '75'))
    p = subprocess.Popen([os.path.abspath(a.exe), '--mute', '--texts', '--data', a.data, '--save', os.path.join(a.out, 'save'),
                          '--seconds', '95', '--watchdog', '120', *extra], stderr=open(log, 'w'), stdout=subprocess.DEVNULL, env=env)
    t0 = time.time()
    text = lambda: open(log, encoding='latin-1').read()
    def check(name, ok): checks.append(bool(ok)); print('ok  ' if ok else 'FAIL', name, flush=True)
    def until(f, s):
        end = time.time() + s
        while time.time() < end:
            if f(): return True
            time.sleep(.1)
        return False
    def front():
        h = window(p.pid)
        if h and u.GetForegroundWindow() != h:
            fg, me = u.GetWindowThreadProcessId(W.HWND(u.GetForegroundWindow()), None), ctypes.windll.kernel32.GetCurrentThreadId()
            u.AttachThreadInput(me, fg, 1); u.BringWindowToTop(W.HWND(h)); u.SetForegroundWindow(W.HWND(h)); u.AttachThreadInput(me, fg, 0)
            time.sleep(.3)
        if p.poll() is not None: raise SystemExit(f'the game has ended ({p.returncode})')
        if not h or u.GetForegroundWindow() != h: raise SystemExit('the game window is not in front: no input sent')
        return h
    def key(vk):
        front(); sc = u.MapVirtualKeyW(vk, 0)
        u.keybd_event(vk, sc, 0, 0); time.sleep(.08); u.keybd_event(vk, sc, 2, 0); time.sleep(.6)
    def pad(mask, ms, lx=0, ly=0):
        with open(box, 'w') as f: f.write(f'{mask:X} {ms} {lx} {ly}\n')
        until(lambda: os.path.getsize(box) == 0, 2); time.sleep(ms / 1000 + .06)
    def at():
        m = re.findall(r'\[point\] (-?\d+),(-?\d+)', text())
        return tuple(map(int, m[-1])) if m else None
    def push(ms, lx, ly):                          # and wait until the game has had all of it: a slow machine lags
        n = text().count('[point]'); pad(0, ms, lx, ly); until(lambda: text().count('[point]') > n, 3)
        while True:
            n = text().count('[point]'); time.sleep(.3)
            if text().count('[point]') == n: return
    def steer(x, y):
        for _ in range(80):
            front(); q = at()
            if not q: push(60, 60, 60); continue
            dx, dy = x - q[0], y - q[1]
            if abs(dx) < 12 and abs(dy) < 12: return True
            lim = lambda d: 0 if abs(d) < 8 else (1 if d > 0 else -1) * (100 if abs(d) > 90 else 50)
            push(100 if max(abs(dx), abs(dy)) > 90 else 40, lim(dx), -lim(dy))                # a stick's up is positive
        print('     pointer at', at(), 'not', (x, y)); return False
    def rect():
        r = W.RECT(); u.GetWindowRect(W.HWND(window(p.pid)), ctypes.byref(r)); return r.left, r.top, r.right, r.bottom
    try:
        check('window', until(lambda: window(p.pid), 20))
        until(lambda: time.time() - t0 > 14.5, 20); front()
        full = (0, 0, u.GetSystemMetrics(0), u.GetSystemMetrics(1)); was = rect()
        key(0x7A); now = rect(); check(f'F11 fills the screen: {was} -> {now}', now == full != was)
        check('stick to Travel the Trail', steer(515, 411)); pad(0x1000, 150); time.sleep(2.5)
        key(0x7A); check(f'F11 goes back: {rect()}', rect() == was)
        check('stick to New Game', steer(433, 410)); pad(0x1000, 150)
        check('A clicked: the registration form', until(lambda: 'Banker' in text(), 8))
        for _ in range(4): key(0x7B)
        s = []
        def modes(): s[:] = re.findall(r'scaling: (.+)', text()); return len(s) == 4
        until(modes, 10); check(f'F12 goes round the scalings: {s}', len(s) == len(set(s)) == 4)
        key(0x79); m = u.FindWindowW('#32768', None); names = []; buf = ctypes.create_unicode_buffer(80)
        if m:
            u.SendMessageW.restype = ctypes.c_void_p; hm = W.HMENU(u.SendMessageW(W.HWND(m), 0x01E1, 0, 0))       # MN_GETHMENU
            for i in range(u.GetMenuItemCount(hm)): u.GetMenuStringW(hm, i, buf, 80, 0x400); names.append(buf.value)
            u.keybd_event(0x1B, 1, 0, 0); u.keybd_event(0x1B, 1, 2, 0); time.sleep(.5)
        check(f'F10 opens the menu: {names}', 'Sharp text' in names and 'Smooth trail' in names)
        until(lambda: os.path.exists(env['PRESENT_SHOT']) or p.poll() is not None, 60)
        check('frame of the window', os.path.exists(env['PRESENT_SHOT']))
    finally:
        subprocess.run(['taskkill', '/F', '/T', '/PID', str(p.pid)], capture_output=True)
    print('PASS' if all(checks) else 'FAIL')
    return not all(checks)


if __name__ == '__main__':
    sys.exit(main())
