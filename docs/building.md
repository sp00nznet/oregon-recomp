# Building

`Setup.cmd` (`tools/setup.ps1`) runs exactly these commands. The toolkit is pcrecomp `main`.

Prerequisites: Windows 10/11, Python 3.10+ (`py --version`), CMake 3.20+, Git, and
Visual Studio 2022 (or its Build Tools) with *Desktop development with C++*.

1. **The toolkit**, beside this folder:
   ```
   git clone https://github.com/sp00nznet/pcrecomp ..\pcrecomp
   ```
2. **Your game's files**, from a folder or a .zip of it, into `game\`:
   ```
   > py -I tools\unpack.py C:\path\to\oregon-trail-deluxe.zip
   unpack: 13 files in game
   ```
3. **Lift** (under a minute):
   ```
   > py tools\lift.py
     overlays: 44 placed resident, 115918 bytes, 241 entries
     blobs: SBLASTER.COM (3 entries) at 10000, ADLIB.COM (3 entries) at 11000, ...
   OREGON.EXE: DGROUP 1AB5, 177 code segments, 1661 functions, 105072 instructions lifted, 500 stored code pointers, 129 extra entries, 56 switch tables
     257 self-modified code bytes
     -> ...\work\ot\gen (56 files, 56 changed)
   ```
4. **Build** (a few minutes) and check the hardware models:
   ```
   > cmake -B build -G "Visual Studio 17 2022" -A Win32 -DPCRECOMP_HOME=..\pcrecomp
   > cmake --build build --config Release -- -m
   > build\Release\selftest.exe
   selftest: ok
   ```
5. **Play**, from this folder:
   ```
   > build\Release\oregon.exe
   ```

The usual trip-ups: `python` opening the Microsoft Store (use `py`, or turn the alias
off under *Settings > Apps > Advanced app settings > App execution aliases*); a tool
you just installed not being on `PATH` until you open a new window; a `..\pcrecomp`
that isn't on `main`.

The C code is built with `/O1`: that is what it is tested with.
