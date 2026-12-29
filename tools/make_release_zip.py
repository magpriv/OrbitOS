"""Make the zip of a version for a GitHub release: make_release_zip.py <working folder> <out folder> <version> [version...]
Holds the installer, that version's folder (checked against its UPDATE.TXT), instructions and the licence."""
import sys, zipfile, hashlib, re
from pathlib import Path
README = r'''ORBITOS {ver}

COSA SERVE
- Una PSP con ARK-4 già installato.
- Circa 20 MB liberi sulla memory stick e batteria almeno al 15%.

INSTALLAZIONE
1. Collega la PSP al PC (Impostazioni > Connessione USB).
2. Copia la cartella "OrbitInstaller" in PSP\GAME sulla memory stick.
3. Scollega la PSP e apri Gioco > Memory Stick > OrbitOS Installer.
4. Se vuoi che la PSP si accenda in OrbitOS lascia acceso l'interruttore, poi premi X.
5. Alla fine premi X per aprire OrbitOS.
Finita l'installazione puoi cancellare la cartella OrbitInstaller dalla PSP.

SE QUALCOSA VA STORTO
- Se la PSP si spegne durante l'installazione: riapri l'installer e rifallo.
- Per tornare al menu Sony: OrbitOS > {home}.
- Se non parte più: spegni del tutto, tieni premuto R e accendi, poi
  Custom Firmware Settings > Autoboot Launcher > Disabled.

OrbitOS sta sulla memory stick e non modifica la memoria interna della PSP.
Il menu originale di ARK viene conservato (VBOOT.ARK.PBP).'''
r, outdir = Path(sys.argv[1]), Path(sys.argv[2])
for ver in sys.argv[3:]:
    num = tuple(map(int, ver.split('.')))
    # the menus have been translated since 1.4
    home = 'Impostazioni > Schermata iniziale > Sony' if num >= (1, 4) else 'Settings > Home screen > Sony'
    txt = README.replace('{ver}', ver).replace('{home}', home)
    if num >= (2, 0):   # ARK-5 as well
        for a, b in (('ARK-4 già', 'ARK-4 o ARK-5 già'), ('- Se non parte più: spegni', '- Se non parte più, con ARK-5: spegni del tutto e accendi tenendo premuto SELECT.\n  Con ARK-4: spegni')):
            assert a in txt; txt = txt.replace(a, b)
    txt = txt.replace('\n', '\r\n').encode('utf-8-sig')
    out = outdir / f'OrbitOS-{ver}.zip'; v = r / 'OrbitOS - Versioni' / f'OrbitOS {ver}'; base = f'OrbitInstaller/OrbitOS {ver}/'
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr('LEGGIMI.txt', txt, zipfile.ZIP_DEFLATED)
        z.write(r / 'capsule-psp/LICENSE', 'LICENSE.txt')
        if num >= (2, 0):   # the fonts baked into the program (the earlier versions have others)
            for f in sorted((r / 'capsule-psp/fonts').glob('OFL-*.txt')): z.write(f, 'Licenze font/' + f.name)
        z.write(r / 'OrbitOS - Installer/OrbitInstaller/EBOOT.PBP', 'OrbitInstaller/EBOOT.PBP')
        for n in ('EBOOT.PBP', 'orbithome.prx', 'UPDATE.TXT'): z.write(v / n, base + n)
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None
        m = z.read(base + 'UPDATE.TXT').decode(); assert f'version {ver}\r' in m, ver
        found = re.findall(r'file (\w+) (\d+) (\S+)', m); assert len(found) == 2
        for h, size, n in found:
            d = z.read(base + n); assert hashlib.sha1(d).hexdigest() == h and len(d) == int(size), n
        print('ok', out.name, out.stat().st_size // 1024, 'KB', home)