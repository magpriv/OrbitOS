"""One-off: render the Phosphor icons the launcher uses to small alpha masks (assets/icons/<Name>-<px>.png).
Rendered by Chromium at the exact pixel size, so they match the v4 mock-ups. The PNGs are kept in the repo,
so the normal build (font_bake.py) needs only Pillow.
Run from src/:  uv run -q --with pillow --with playwright python3 tools/bake_icons.py
"""
import sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / 'v2' / '_source'))
import lib2
from PIL import Image
from playwright.sync_api import sync_playwright

# (Phosphor name, weight, px)
ICONS = [('WifiHigh', 'fill', 13), ('WifiSlash', 'fill', 13), ('SimCard', 'fill', 12),
         ('GameController', 'fill', 34), ('MusicNotes', 'fill', 34), ('FilmSlate', 'fill', 34),
         ('Image', 'fill', 34), ('Folder', 'fill', 34), ('GearSix', 'fill', 34), ('GameController', 'fill', 22),
         # M3: file rows (12), music transport, settings rows (13), dialogs and USB (34), mini player (10)
         ('Folder', 'fill', 12), ('File', 'fill', 12), ('FileText', 'fill', 12), ('GameController', 'fill', 12),
         ('MusicNote', 'fill', 12), ('Image', 'fill', 12), ('FilmSlate', 'fill', 12), ('Disc', 'fill', 12),
         ('CaretRight', 'bold', 9), ('CaretLeft', 'fill', 8), ('CaretRight', 'fill', 8),
         ('Shuffle', 'bold', 14), ('Repeat', 'bold', 14), ('RepeatOnce', 'bold', 14), ('SkipBack', 'fill', 15), ('SkipForward', 'fill', 15),
         ('Pause', 'fill', 15), ('Play', 'fill', 15), ('Pause', 'fill', 11), ('Play', 'fill', 11), ('Plus', 'bold', 15),
         ('Clock', 'fill', 13), ('SpeakerHigh', 'fill', 13), ('Drop', 'fill', 13), ('Cpu', 'fill', 13), ('Usb', 'bold', 13),
         ('WifiHigh', 'fill', 14), ('Gauge', 'fill', 13), ('Info', 'fill', 13), ('House', 'fill', 13), ('Moon', 'fill', 13),
         ('Power', 'bold', 13), ('MusicNotes', 'fill', 13), ('Usb', 'bold', 34), ('Trash', 'fill', 22), ('FilmSlate', 'fill', 22),
         ('MusicNotes', 'fill', 22), ('Image', 'fill', 22), ('Lock', 'fill', 12), ('MusicNotes', 'fill', 56),
         ('SignOut', 'bold', 13)]  # M4: "Sony's menu" in the quick menu
OUT = HERE.parent / 'assets' / 'icons'
OUT.mkdir(parents=True, exist_ok=True)
html = '<!doctype html><style>body{margin:0;background:#000}div{display:inline-block;margin:4px;line-height:0}svg.ic{display:block;fill:currentColor}</style>'
html += ''.join(f'<div id="i{k}">{lib2.ico(n, px, "#fff", w)}</div>' for k, (n, w, px) in enumerate(ICONS))
f = OUT / '_icons.html'; f.write_text(html)
exe = next(lib2.CHROME.glob('*.app/Contents/MacOS/*'))
with sync_playwright() as p:
    br = p.chromium.launch(executable_path=str(exe))
    pg = br.new_page(device_scale_factor=1); pg.goto(f.as_uri())
    for k, (n, w, px) in enumerate(ICONS):
        path = OUT / f'{n}-{px}.png'
        if path.exists(): continue  # only missing icons are drawn; delete a PNG to redo it
        pg.query_selector(f'#i{k} svg').screenshot(path=str(path))
        Image.open(path).convert('L').save(path)  # white on black: luminance is the alpha
    br.close()
f.unlink()
print('icons ->', OUT)
