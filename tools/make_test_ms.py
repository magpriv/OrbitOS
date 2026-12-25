"""Build a fake memory stick for PPSSPP shaped like Sam's card: Briarwatch (the real build), two PSN demos
(NPEG90003, NPEG90011), a PS1 game (SCES00344), a UMD game folder (UCES00304), ARK's loader and cIPL folders
(hidden by the launcher), the M0 test app, and this launcher with its ART folder.
The fake games are a PARAM.SFO plus test art (flat shapes, invented); they can't run, they only test the screens.
NPEG90011 has an ICON0 but no PIC1 (tests the fallback); the others have both.
Usage: /usr/bin/python3 -B tools/make_test_ms.py <out dir> <launcher folder> [Briarwatch folder] [settings file]
"""
import io, struct, sys, shutil
from pathlib import Path
from PIL import Image, ImageDraw

def sfo(pairs):
    keys = b''; data = b''; idx = b''
    for k, v in pairs:
        raw = v.encode() + b'\0'; fmt = 0x0204; mx = (len(raw) + 3) & ~3
        idx += struct.pack('<HHIII', len(keys), fmt, len(raw), mx, len(data))
        keys += k.encode() + b'\0'; data += raw.ljust(mx, b'\0')
    keys = keys.ljust((len(keys) + 3) & ~3, b'\0')
    kstart = 20 + len(idx)
    return struct.pack('<4sIIII', b'\0PSF', 0x101, kstart, kstart + len(keys), len(pairs)) + idx + keys + data

def pbp(param, icon0=b'', pic1=b'', pad=0):
    parts = [param, icon0, b'', b'', pic1, b'', b'\0' * pad, b'']  # PARAM ICON0 ICON1 PIC0 PIC1 SND0 DATA.PSP DATA.PSAR
    offs = []; o = 40
    for p in parts:
        offs.append(o); o += len(p)
    return struct.pack('<4sI', b'\0PBP', 0x10000) + struct.pack('<8I', *offs) + b''.join(parts)

def art(kind, w, h):
    """Flat test covers, after the v4 placeholders (92x52 design units scaled to w x h)."""
    im = Image.new('RGB', (w, h)); d = ImageDraw.Draw(im); sx, sy = w / 92, h / 52
    P = lambda pts: [(x * sx, y * sy) for x, y in pts]
    B = lambda x0, y0, x1, y1: (x0 * sx, y0 * sy, x1 * sx, y1 * sy)
    if kind == 'drive':
        d.rectangle(B(0, 0, 92, 52), fill='#1C2B52'); d.ellipse(B(31, 15, 61, 45), fill='#FF7A59')
        d.rectangle(B(0, 30, 92, 52), fill='#0F1730'); d.polygon(P([(40, 30), (52, 30), (66, 52), (26, 52)]), fill='#27365F')
        d.polygon(P([(45.4, 34), (46.6, 34), (47.2, 38), (44.8, 38)]), fill='#F2C14E'); d.polygon(P([(44.6, 41), (47.4, 41), (48.2, 47), (43.8, 47)]), fill='#F2C14E')
    elif kind == 'fleet':
        d.rectangle(B(0, 0, 92, 52), fill='#1E8C8A'); d.rectangle(B(0, 34, 92, 52), fill='#166F74')
        d.polygon(P([(22, 34), (32, 18), (32, 34)]), fill='#F4F1E8'); d.polygon(P([(34, 34), (34, 22), (42, 34)]), fill='#F4F1E8')
        d.polygon(P([(18, 36), (46, 36), (41, 42), (23, 42)]), fill='#F4F1E8')
    elif kind == 'field':
        d.rectangle(B(0, 0, 92, 52), fill='#221A45'); d.ellipse(B(17, 15, 43, 41), fill='#F2A3D9')
        d.ellipse(B(9, 23, 51, 33), outline='#8AB8FF', width=max(1, int(2.4 * sx))); d.ellipse(B(65, 11, 75, 21), fill='#8AB8FF')
        for x, y in ((58, 38), (80, 34), (12, 10), (50, 9), (84, 46)):
            d.ellipse(B(x - 1, y - 1, x + 1, y + 1), fill='#F4F1E8')
    elif kind == 'robots':
        d.rectangle(B(0, 0, 92, 52), fill='#E3B23C'); d.rounded_rectangle(B(33, 14, 59, 36), 4 * sx, fill='#23262D')
        d.rectangle(B(38, 20, 44, 26), fill='#E3B23C'); d.rectangle(B(48, 20, 54, 26), fill='#E3B23C'); d.rectangle(B(40, 30, 52, 32.4), fill='#E3B23C')
        d.rectangle(B(44.8, 7, 47.2, 14), fill='#23262D'); d.ellipse(B(43.4, 3.9, 48.6, 9.1), fill='#D2452F'); d.rectangle(B(38, 38, 54, 52), fill='#23262D')
    out = io.BytesIO(); im.save(out, 'PNG'); return out.getvalue()

out = Path(sys.argv[1]); game = out / 'PSP/GAME'
if out.exists(): shutil.rmtree(out)
def put(folder, title, cat, disc, kind=None, pic=True, size=0):
    d = game / folder; d.mkdir(parents=True, exist_ok=True)
    icon0 = art(kind, 144, 80) if kind else b''
    pic1 = art(kind, 480, 272) if kind and pic else b''
    (d / 'EBOOT.PBP').write_bytes(pbp(sfo([('CATEGORY', cat), ('DISC_ID', disc), ('TITLE', title)]), icon0, pic1, size))
shutil.copytree(sys.argv[2], game / 'Capsule')
if len(sys.argv) > 4 and Path(sys.argv[4]).exists():
    shutil.copy(sys.argv[4], game / 'Capsule/SETTINGS.TXT')
if len(sys.argv) > 3:
    shutil.copytree(sys.argv[3], game / 'Briarwatch')  # the real game folder (EBOOT + its .BIN files)
put('NPEG90003', 'Night Drive (demo)', 'EG', 'NPEG90003', 'drive', size=180_000)
put('NPEG90011', 'Paper Fleet (demo)', 'EG', 'NPEG90011', 'fleet', pic=False, size=90_000)
put('SCES00344', 'Crash Bandicoot', 'ME', 'SCES00344', 'field', size=400_000)
put('UCES00304', 'Tin Robots (UMD test)', 'EG', 'UCES00304', 'robots', size=300_000)
put('ARK_Loader', 'ARK Loader', 'MG', 'UCJS10041')
put('ARK_cIPL', 'ARK cIPL Flasher', 'MG', 'UCJS10041')
put('LauncherTest', 'Launcher Test', 'MG', 'UCJS10041')
(game / 'SAVEDATA_NOT_A_GAME').mkdir()
import os
if os.environ.get('MANY'):  # a bigger library, to test the grid scrolling and the no-art fallback
    kinds = ['drive', 'fleet', 'field', 'robots', None]
    for i in range(9):
        put('EXTRA%02d' % i, 'Extra Game %d' % (i + 1), 'MG', 'TEST%05d' % i, kinds[i % 5], pic=i % 3 != 0, size=2_000_000 * (i + 1))
if os.environ.get('MEDIA'):  # M3: songs, photos, videos, a text file, and the protected folders
    shutil.copytree(os.environ['MEDIA'], out, dirs_exist_ok=True)
    for d, f, t in (('SEPLUGINS', 'PLUGINS.TXT', ''),
                    ('PSP/SYSTEM', 'README.TXT', 'system'), ('PSP/SAVEDATA/ULES00001', 'DATA.BIN', 'save'),
                    ('Old stuff', 'delete me.txt', 'test file for the delete check\n'), ('Old stuff/inner', 'b.bin', 'x' * 5000)):
        (out / d).mkdir(parents=True, exist_ok=True); (out / d / f).write_text(t)
# ARK's own folder, as on the card (M4.1): its real SETTINGS.TXT (a copy of psp-setup/x-ark's, launcher off), this
# launcher as VBOOT.PBP and a stand-in for ARK's original menu as VBOOT.ARK.PBP. ASLAUNCHER=1 ./run.sh boots that VBOOT.PBP.
ark = out / 'PSP/SAVEDATA/ARK_01234'; ark.mkdir(parents=True, exist_ok=True)
real = Path(__file__).resolve().parents[3] / 'the ARK-4 release folder ARK_01234/SETTINGS.TXT'
(ark / 'SETTINGS.TXT').write_bytes(real.read_bytes() if real.exists() else b'always, launcher, off\n')
shutil.copy(Path(sys.argv[2]) / 'EBOOT.PBP', ark / 'VBOOT.PBP')
(ark / 'VBOOT.ARK.PBP').write_bytes(pbp(sfo([('CATEGORY', 'MG'), ('TITLE', 'ARK menu (stand-in)')])))
print('test memory stick at', out)
