"""Make the zip of a version for a GitHub release: make_release_zip.py <working folder> <out folder> <version> [version...]
Holds the installer, that version's folder (checked against its UPDATE.TXT), instructions and the licence."""
import sys, zipfile, hashlib, re
from pathlib import Path
README = r'''ORBITOS {ver}

WHAT YOU NEED
- A PSP with ARK-4 already installed.
- About 20 MB free on the memory stick, and the battery at 15% or more.

INSTALLATION
1. Connect the PSP to the computer (Settings > USB Connection).
2. Copy the "OrbitInstaller" folder to PSP\GAME on the memory stick.
3. Disconnect the PSP and open Game > Memory Stick > OrbitOS Installer.
4. If you want the PSP to start in OrbitOS, leave the switch on, then press X.
5. At the end, press X to open OrbitOS.
Once it's installed you can delete the OrbitInstaller folder from the PSP.

IF SOMETHING GOES WRONG
- If the PSP turns off during installation: open the installer again and repeat.
- To go back to Sony's menu: OrbitOS > {home}.
- If it no longer starts: turn it off completely, hold R and turn it on, then
  Custom Firmware Settings > Autoboot Launcher > Disabled.

OrbitOS lives on the memory stick and doesn't change the PSP's internal memory.
ARK's original menu is kept (VBOOT.ARK.PBP).'''
r, outdir = Path(sys.argv[1]), Path(sys.argv[2])
for ver in sys.argv[3:]:
    num = tuple(map(int, ver.split('.')))
    home = 'Settings > Home screen > Sony'
    txt = README.replace('{ver}', ver).replace('{home}', home)
    if num >= (2, 0):   # ARK-5 as well
        for a, b in (('ARK-4 already', 'ARK-4 or ARK-5 already'), ('- If it no longer starts: turn', '- If it no longer starts, with ARK-5: turn it off completely, then turn it on while holding SELECT.\n  With ARK-4: turn')):
            assert a in txt; txt = txt.replace(a, b)
    txt = txt.replace('\n', '\r\n').encode('utf-8-sig')
    out = outdir / f'OrbitOS-{ver}.zip'; v = r / 'OrbitOS - Versioni' / f'OrbitOS {ver}'; base = f'OrbitInstaller/OrbitOS {ver}/'
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr('README.txt', txt, zipfile.ZIP_DEFLATED)
        z.write(r / 'capsule-psp/LICENSE', 'LICENSE.txt')
        if num >= (2, 0):   # the fonts baked into the program (the earlier versions have others)
            for f in sorted((r / 'capsule-psp/fonts').glob('OFL-*.txt')): z.write(f, 'Font licences/' + f.name)
        z.write(r / 'OrbitOS - Installer/OrbitInstaller/EBOOT.PBP', 'OrbitInstaller/EBOOT.PBP')
        for n in ('EBOOT.PBP', 'orbithome.prx', 'UPDATE.TXT'): z.write(v / n, base + n)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None
        m = z.read(base + 'UPDATE.TXT').decode(); assert f'version {ver}\r' in m, ver
        found = re.findall(r'file (\w+) (\d+) (\S+)', m); assert len(found) == 2
        for h, size, n in found:
            d = z.read(base + n); assert hashlib.sha1(d).hexdigest() == h and len(d) == int(size), n
        print('ok', out.name, out.stat().st_size // 1024, 'KB', home)