"""livetest.py - the game in its normal window: does real mouse and key input reach it, at the right pace?

The window opens on a private, invisible desktop with a unique name and gets posted
WM_MOUSEMOVE, WM_LBUTTONDOWN and WM_KEYDOWN messages, the path a person's input takes.
Frames come from the game's own framebuffer. Muted; a watchdog ends it whatever happens.

    py -3 tests/livetest.py [--exe build/Release/oregon.exe] [--out work/live] [extra game options]

Passes if clicks lead from the title to the registration form, the typed name arrives
in it, and the game's time keeps to the wall clock.
"""
import ctypes, ctypes.wintypes as W, msvcrt, os, re, subprocess, sys, tempfile, time
from drive import options

u32, k32 = ctypes.windll.user32, ctypes.windll.kernel32
u32.CreateDesktopW.restype = W.HANDLE
NAME = 'ANNA'


class SI(ctypes.Structure):
    _fields_ = [('cb', W.DWORD), ('r', W.LPWSTR), ('desk', W.LPWSTR), ('t', W.LPWSTR)] + \
               [(f'd{i}', W.DWORD) for i in range(8)] + [('show', W.WORD), ('cb2', W.WORD),
               ('r2', ctypes.c_void_p), ('i', W.HANDLE), ('o', W.HANDLE), ('e', W.HANDLE)]


class PI(ctypes.Structure):
    _fields_ = [('hp', W.HANDLE), ('ht', W.HANDLE), ('pid', W.DWORD), ('tid', W.DWORD)]


def window_of(pid, desk):
    found = []
    cb = ctypes.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def f(h, _):
        p = W.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h):
            found.append(h)
        return True
    u32.EnumDesktopWindows(W.HANDLE(desk), cb(f), 0)
    return found[0] if found else None


def post(h, msg, wp, lp):
    if not u32.PostMessageW(W.HWND(h), msg, wp, W.LPARAM(ctypes.c_int32(lp & 0xFFFFFFFF).value)):
        print(f'message {msg:X} not posted to window {h}: error {k32.GetLastError()}')


def key(h, vk, sc):
    post(h, 0x0100, vk, 1 | sc << 16); time.sleep(.08); post(h, 0x0101, vk, 1 | sc << 16 | 0xC0000000); time.sleep(.08)


def click(h, x, y):
    """At a place of the game's 640x480, wherever the window shows it."""
    r = W.RECT(); u32.GetClientRect(W.HWND(h), ctypes.byref(r))
    s = min(r.right / 640, r.bottom / 480)
    at = int((r.right - 640 * s) / 2 + x * s) | int((r.bottom - 480 * s) / 2 + y * s) << 16
    post(h, 0x0200, 0, at); time.sleep(.15)
    post(h, 0x0201, 1, at); time.sleep(.12); post(h, 0x0202, 0, at)


def main():
    a, extra = options()
    os.makedirs(a.out, exist_ok=True)
    name = f'oregon_live_{os.getpid()}'                       # unique per run
    desk = u32.CreateDesktopW(name, None, None, 0, 0x10000000, None)
    shots = {t: f'{a.out}/live{t}.bmp' for t in (14000, 27000)}
    cmd = [os.path.abspath(a.exe), '--mute', '--texts', '--data', a.data, '--seconds', '28', '--watchdog', '60', '--save', tempfile.mkdtemp(dir=a.out),
           '--shot-at', ','.join(f'{t}:{s}' for t, s in shots.items())] + extra
    log = open(f'{a.out}/live.log', 'w')
    hl = msvcrt.get_osfhandle(log.fileno()); os.set_handle_inheritable(hl, True)
    si = SI(); si.cb = ctypes.sizeof(si); si.desk = name; si.d7 = 0x100; si.o = si.e = hl
    pi = PI()
    if not k32.CreateProcessW(None, ctypes.create_unicode_buffer(subprocess.list2cmdline(cmd)), None, None,
                              True, 0, None, None, ctypes.byref(si), ctypes.byref(pi)):
        raise OSError(ctypes.GetLastError())
    t0 = time.time(); h = None
    while h is None and time.time() - t0 < 20:
        time.sleep(0.2); h = window_of(pi.pid, desk)
    if h is None:
        k32.TerminateProcess(pi.hp, 1)
        sys.exit('no window on the private desktop (run this from a logged-in session, not over ssh)')
    def at(t):
        while time.time() - t0 < t: time.sleep(0.05)
        return window_of(pi.pid, desk) or h                    # the presenter makes a new one if Direct3D fails
    click(at(14.5), 515, 411)                                  # Travel the Trail
    click(at(17.5), 433, 410)                                  # New Game
    h = at(21.5)
    for ch in NAME: key(h, ord(ch), {'A': 0x1E, 'N': 0x31}[ch])
    while time.time() - t0 < 70 and k32.WaitForSingleObject(pi.hp, 200): pass
    took = time.time() - t0
    subprocess.run(['taskkill', '/F', '/T', '/PID', str(pi.pid)], capture_output=True)   # by PID only
    u32.CloseDesktop(W.HANDLE(desk)); log.close()
    text = open(f'{a.out}/live.log', encoding='latin-1').read()
    print(text[-1500:])
    m = re.search(r'\[time\] ([\d.]+) s emulated, ([\d.]+) s real', text)
    pace = float(m[1]) / float(m[2]) if m else 0
    form, typed = 'Banker' in text, NAME.lower() in text.lower()
    print(f'{took:.0f} s; form {form}, name {typed}, pace {pace:.3f} of real time; frames in {a.out}')
    ok = form and typed and 0.97 < pace < 1.03
    print('PASS' if ok else 'FAIL')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
