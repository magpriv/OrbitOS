"""Bake Manrope (at the v4 sizes and weights), the Phosphor icons in assets/icons and the PSP button symbols
into one 8-bit alpha atlas: build/font.h. Also writes build/ICON0.PNG for the XMB.

Run with /usr/bin/python3 (it has Pillow).  Fonts: Manrope from ~/Library/Fonts (OFL).
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
SRC = HERE.parent
WORDMARK = sys.argv[2] if len(sys.argv) > 2 else 'OrbitOS'  # from the Makefile's NAME
FONTS = [SRC / 'fonts', Path.home() / 'Library/Fonts', Path('/Library/Fonts/Manrope/static')]
def find(name):
    for d in FONTS:
        if (d / name).exists():
            return str(d / name)
    sys.exit('font not found: ' + name)

# (name, file, px). From v4/_source/shelf.py: 23 title, 13.5 featured name, 12 tile names, 11 status,
# 11.5 button, 10.5 hints and pills, 10 grey detail, 11 date.
SETS = [('F_TITLE', 'Manrope-ExtraBold.ttf', 23, -.7), ('F_NAME', 'Manrope-ExtraBold.ttf', 13.5, -.15),
        ('F_TILE', 'Manrope-ExtraBold.ttf', 12, -.15), ('F_STATUS', 'Manrope-ExtraBold.ttf', 11, -.1),
        ('F_BTN', 'Manrope-ExtraBold.ttf', 11.5, -.1), ('F_HINT', 'Manrope-Bold.ttf', 10.5, -.1),
        ('F_PILL', 'Manrope-ExtraBold.ttf', 10.5, -.1), ('F_META', 'Manrope-SemiBold.ttf', 10, -.1),
        ('F_DATE', 'Manrope-SemiBold.ttf', 11, -.1), ('F_KEY', 'Manrope-ExtraBold.ttf', 9, .2),
        ('F_TOAST', 'Manrope-Bold.ttf', 12, -.1),
        # M3: list rows and settings labels, the Music artist line, the mini-player artist, file-row names
        ('F_ROW', 'Manrope-Bold.ttf', 13, -.1), ('F_ARTIST', 'Manrope-SemiBold.ttf', 13.5, -.1),
        ('F_SMALL', 'Manrope-SemiBold.ttf', 9, -.05), ('F_FILE', 'Manrope-ExtraBold.ttf', 12.5, -.1)]
# The fourth value is CSS letter-spacing in px (from shelf.py), added to every advance.

def sym(kind, px):
    """PSP face-button symbol, geometry from v3's glyph() SVG (16-unit box, 1.6 stroke), drawn 8x and shrunk."""
    s = 8; m = px * s; u = m / 16; w = max(1, round(1.6 * u))
    im = Image.new('L', (m, m), 0); d = ImageDraw.Draw(im)
    if kind == 'x':
        d.line((5.4 * u, 5.4 * u, 10.6 * u, 10.6 * u), fill=255, width=w); d.line((10.6 * u, 5.4 * u, 5.4 * u, 10.6 * u), fill=255, width=w)
        for x, y in ((5.4, 5.4), (10.6, 10.6), (10.6, 5.4), (5.4, 10.6)):
            d.ellipse((x * u - w / 2, y * u - w / 2, x * u + w / 2, y * u + w / 2), fill=255)
    elif kind == 'o':
        r = 3.1 * u; d.ellipse((8 * u - r - w / 2, 8 * u - r - w / 2, 8 * u + r + w / 2, 8 * u + r + w / 2), outline=255, width=w)
    elif kind == 't':
        d.polygon([(8 * u, 4.7 * u), (11.3 * u, 10.4 * u), (4.7 * u, 10.4 * u)], outline=255, width=w)
    elif kind == 's':
        d.rectangle((5.1 * u, 5.1 * u, 10.9 * u, 10.9 * u), outline=255, width=w)
    elif kind == 'bolt':
        d.polygon([(m * .6, 0), (m * .15, m * .58), (m * .45, m * .58), (m * .35, m), (m * .85, m * .4), (m * .55, m * .4)], fill=255)
    return im.resize((px, px), Image.LANCZOS)

# Named images: (C name, image)
ICONS = []
for f in sorted((SRC / 'assets/icons').glob('*.png')):
    ICONS.append(('IC_' + f.stem.replace('-', '_').upper(), Image.open(f).convert('L')))
for k in 'xots':
    for px in (13, 15):
        ICONS.append(('IC_BTN_%s_%d' % (k.upper(), px), sym(k, px)))
def ps(kind, px=22):
    """Icons for the HOME panel, drawn 8x and shrunk (same light line weight as the Phosphor ones)."""
    s = 8; m = px * s; u = m / 22; w = round(1.7 * u)
    im = Image.new('L', (m, m), 0); d = ImageDraw.Draw(im)
    def line(*p):
        q = [(x * u, y * u) for x, y in p]; d.line(q, fill=255, width=w, joint='curve')
        for x, y in q: d.ellipse((x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill=255)
    if kind == 'HOME':
        line((3, 10.5), (11, 3.5), (19, 10.5)); line((5, 9), (5, 18.5), (17, 18.5), (17, 9)); line((9, 18.5), (9, 13), (13, 13), (13, 18.5))
    elif kind == 'POWER':
        d.arc((3.5 * u, 4 * u, 18.5 * u, 19 * u), -55, 235, fill=255, width=w); line((11, 2.5), (11, 11))
    elif kind == 'MOON':
        a = Image.new('L', (m, m), 0); e = ImageDraw.Draw(a)
        def moon(g, v): e.ellipse(((3 + g) * u, (3 + g) * u, (19 - g) * u, (19 - g) * u), fill=v)
        moon(0, 255); e.ellipse((9 * u, 0, 23 * u, 14 * u), fill=0)
        im = a
    elif kind == 'EXIT':
        line((12, 3.5), (4, 3.5), (4, 18.5), (12, 18.5)); line((9, 11), (19, 11)); line((15, 7), (19, 11), (15, 15))
    elif kind == 'USB':
        return Image.open(SRC / 'assets/icons/Usb-34.png').convert('L').resize((px, px), Image.LANCZOS)
    return im.resize((px, px), Image.LANCZOS)
for k in ('HOME', 'POWER', 'MOON', 'EXIT', 'USB'):
    ICONS.append(('IC_PS_%s_22' % k, ps(k)))
def globe(px=13):
    s = 8; m = px * s; im = Image.new('L', (m, m), 0); d = ImageDraw.Draw(im); w = 9
    d.ellipse((4, 4, m - 5, m - 5), outline=255, width=w); d.ellipse((m * .31, 4, m * .69, m - 5), outline=255, width=w - 1)
    d.line((6, m / 2, m - 6, m / 2), fill=255, width=w - 1)
    return im.resize((px, px), Image.LANCZOS)
def batt(px=13):
    s = 8; m = px * s; u = m / 13; im = Image.new('L', (m, m), 0); d = ImageDraw.Draw(im); w = round(1.2 * u)
    d.rounded_rectangle((.6 * u, 3 * u, 10.9 * u, 10 * u), 1.9 * u, outline=255, width=w)
    d.rounded_rectangle((11.5 * u, 5.1 * u, 12.7 * u, 7.9 * u), .5 * u, fill=255); d.rectangle((2.8 * u, 5.1 * u, 5.2 * u, 7.9 * u), fill=255)
    return im.resize((px, px), Image.LANCZOS)
ICONS.append(('IC_BATT_13', batt()))
ICONS.append(('IC_GLOBE_13', globe()))
ICONS.append(('IC_BOLT_9', sym('bolt', 9)))
ICONS.append(('IC_DOT_1', Image.new('L', (2, 2), 255)))  # solid texel for flat fills if ever needed

W = 512
out = Path(sys.argv[1] if len(sys.argv) > 1 else 'build')
out.mkdir(parents=True, exist_ok=True)

glyphs = []  # (set, code, image, xoff, yoff, adv)
metrics = []
for si, (_, fname, px, track) in enumerate(SETS):
    f = ImageFont.truetype(find(fname), px)
    f10 = ImageFont.truetype(find(fname), px * 10)  # advances measured at 10x: Pillow rounds them to whole pixels
    a, d = f.getmetrics(); metrics.append((a, d))
    for c in list(range(32, 127)) + [7]:
        ch = '·' if c == 7 else chr(c)
        adv = f10.getlength(ch) / 10 + track; box = f.getbbox(ch)
        if c == 32 or box[2] <= box[0]:
            glyphs.append((si, c, None, 0, 0, adv)); continue
        w, h = box[2] - box[0] + 2, box[3] - box[1] + 2
        im = Image.new('L', (w, h), 0)
        ImageDraw.Draw(im).text((1 - box[0], 1 - box[1]), ch, font=f, fill=255)
        glyphs.append((si, c, im, box[0] - 1, box[1] - 1, adv))

# Shelf-pack glyphs then icons, tallest first for a tight atlas.
items = [(g[2], ('g', i)) for i, g in enumerate(glyphs) if g[2] is not None] + [(im, ('i', i)) for i, (_, im) in enumerate(ICONS)]
items.sort(key=lambda t: -t[0].height)
x = y = rowh = 0; place = {}
for im, k in items:
    if x + im.width > W:
        x, y, rowh = 0, y + rowh + 1, 0
    place[k] = (x, y, im.width, im.height); x += im.width + 1; rowh = max(rowh, im.height)
print('used', y + rowh); assert y + rowh <= 512  # the GU can't take a taller texture
H = 1
while H < y + rowh:
    H *= 2
atlas = Image.new('L', (W, H), 0)
for im, k in items:
    atlas.paste(im, place[k][:2])

# ---- other alphabets: accented letters and Cyrillic at every size, Chinese and Japanese (only the characters the
# translations use) at three sizes. They live on extra 512x512 pages after the first atlas.
import re
sys.path.insert(0, str(HERE)); import lang_table
ROWS = lang_table.load(WORDMARK); WF = Path('C:/Windows/Fonts')
EXT = sorted(set(range(0xA1, 0x100)) - {0xA9, 0xAD, 0xAE, 0xB7} | {0x152, 0x153, 0x178, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x201E, 0x2026, 0x20AC, 0x2116}
             | set(range(0x410, 0x450)) | {0x401, 0x451, 0x404, 0x406, 0x407, 0x454, 0x456, 0x457, 0x490, 0x491})
def cls(px): return 0 if px < 12 else 1 if px < 20 else 2
CJK = {'zh': [('msyh.ttc', 12), ('msyhbd.ttc', 13), ('msyhbd.ttc', 22)], 'ja': [('YuGothB.ttc', 12), ('YuGothB.ttc', 13), ('YuGothB.ttc', 22)]}
big = []    # (key, image)
extG = {}   # key -> (image, ox, oy, adv)
def bake(key, f, f10, ch, track, oyfix=0):
    adv = f10.getlength(ch) / 10 + track; b = f.getbbox(ch)
    if b[2] <= b[0]: extG[key] = (None, 0, 0, adv); return
    im = Image.new('L', (b[2] - b[0] + 2, b[3] - b[1] + 2), 0)
    ImageDraw.Draw(im).text((1 - b[0], 1 - b[1]), ch, font=f, fill=255)
    extG[key] = (im, b[0] - 1, b[1] - 1 - oyfix, adv); big.append((key, im))
for si, (_, fname, px, track) in enumerate(SETS):
    f = ImageFont.truetype(find(fname), px); f10 = ImageFont.truetype(find(fname), px * 10)
    for c in EXT: bake(('x', si, c), f, f10, chr(c), track)
cjkCps = {}
for li, lg in ((7, 'zh'), (8, 'ja')):
    for ci, (fn, px) in enumerate(CJK[lg]):
        txt = ''.join(r[li] for fl, r in ROWS if fl != 'PLUG' and (ci < 2 or fl.startswith('F_TITLE'))) + lang_table.NAMES[li]
        cps = sorted({ord(ch) for ch in txt if ord(ch) >= 0x2E80}); cjkCps[lg, ci] = cps
        f = ImageFont.truetype(str(WF / fn), px); f10 = ImageFont.truetype(str(WF / fn), px * 10)
        b = f.getbbox('国'); mid = (b[1] + b[3]) // 2   # stored relative to the middle of a character
        for c in cps: bake((lg, ci, c), f, f10, chr(c), 0, mid)
big.sort(key=lambda t: -t[1].height)
pages = []; extP = {}; x = y = rowh = 0
for k, im in big:
    if not pages or x + im.width > 512: x, y, rowh = 0, y + rowh + 1 if pages else 0, 0
    if not pages or y + im.height > 512: pages.append(Image.new('L', (512, 512), 0)); x = y = rowh = 0
    pages[-1].paste(im, (x, y)); extP[k] = (len(pages), x, y); x += im.width + 1; rowh = max(rowh, im.height)
lastH = 1
while lastH < y + rowh: lastH *= 2
(out / 'fontpages.bin').write_bytes(b''.join(p.tobytes() for p in pages)[:(len(pages) - 1) * 512 * 512 + lastH * 512])
print('extra pages', len(pages), 'last', lastH, 'cjk', {k: len(v) for k, v in cjkCps.items()})
def cg(k):
    im, ox, oy, adv = extG[k]; p = extP.get(k, (0, 0, 0))
    return '{%d,%d,%d,%d,%d,%d,%d,%d}' % (p[1], p[2], im.width if im else 0, im.height if im else 0, ox, oy, round(adv * 4), p[0])

# ---- does every translation fit where it goes? (same advances as the drawing code)
SI = {n: i for i, (n, _, _, _) in enumerate(SETS)}
base = {(g[0], g[1]): g[5] for g in glyphs}
def width(si, s, lg):
    w = 0
    for ch in s:
        c = ord(ch)
        if c == 0xB7: w += base[si, 7]
        elif c < 127: w += base[si, c]
        elif c >= 0x2E80: w += extG[lg, cls(SETS[si][2]), c][3]
        else: w += extG['x', si, c][3]
    return w
def sample(s):
    s = s.replace('0x%08X', '0x80020001').replace('0x%X', '0x210').replace(WORDMARK + ' %s', WORDMARK + ' 1.4')
    return re.sub(r'%[0-9]*([a-zA-Z%])', lambda m: '%' if m[1] == '%' else '7.9 GB' if m[1] == 's' else '88', s)
def wrap(si, s, lg, w):
    n = 0
    for para in s.split('\n'):
        words = list(para) if lg in ('zh', 'ja') else re.findall(r'\S+\s*', para); cur = ''
        for q in words:
            if cur and width(si, (cur + q).rstrip(), lg) > w: n += 1; cur = q
            else: cur += q
        n += 1
    return n
bad = 0
for fl, r in ROWS:
    for li, t in enumerate(r):
        lg = lang_table.LANGS[li]; s = sample(t)
        if fl == 'PLUG': continue
        if fl == 'DLG':
            n = wrap(SI['F_META'], s, lg, 260)
            if n > 4: bad += 1; print('LONG %s %d lines: %s' % (lg, n, t))
            continue
        if fl == 'TWO': parts = [p for p in re.split(r'(?<=\. )|(?<=。)', s) if p]; name, mx = 'F_ROW', 452; assert len(parts) == 2, t
        else: name, mx = fl.split(':'); parts = [s]
        for p in parts:
            w = width(SI[name], p, lg)
            if w > int(mx): bad += 1; print('WIDE %s %s %.0f > %s: %s' % (lg, name, w, mx, p))
print('texts that do not fit:', bad)
with open(out / 'font.h', 'w') as o:
    o.write('// Generated by tools/font_bake.py. Manrope (OFL), Phosphor icons (MIT), drawn button symbols.\n')
    o.write('#define FONT_W %d\n#define FONT_H %d\n#define FONT_SETS %d\n' % (W, H, len(SETS)))
    for si, (name, _, _, _) in enumerate(SETS):
        o.write('#define %s %d\n' % (name, si))
    o.write('typedef struct{unsigned short x,y;unsigned char w,h;signed char ox,oy;unsigned short adv4,page;}Glyph;  // adv4: advance in quarter pixels; page 0: the first atlas\n')
    o.write('typedef struct{unsigned short x,y;unsigned char w,h;}Icon;\n')
    o.write('static const signed char fontAscent[FONT_SETS]={%s};\n' % ','.join(str(a) for a, _ in metrics))
    o.write('static const signed char fontDescent[FONT_SETS]={%s};\n' % ','.join(str(d) for _, d in metrics))
    # Cap height per set (top of 'H' below the line top), used to centre text on things.
    caps = []
    for _, fname, px, _ in SETS:
        b = ImageFont.truetype(find(fname), px).getbbox('H'); caps.append((b[1], b[3]))
    o.write('static const signed char fontCapTop[FONT_SETS]={%s};\n' % ','.join(str(t) for t, _ in caps))
    o.write('static const signed char fontCapBot[FONT_SETS]={%s};\n' % ','.join(str(b) for _, b in caps))
    o.write('static const Glyph fontGlyph[FONT_SETS][128]={\n')
    table = {}
    for i, g in enumerate(glyphs):
        p = place.get(('g', i), (0, 0, 0, 0))
        table[(g[0], g[1])] = (p[0], p[1], p[2], p[3], g[3], g[4], int(round(g[5] * 4)))
    for si in range(len(SETS)):
        o.write(' {' + ','.join('{%d,%d,%d,%d,%d,%d,%d,0}' % table.get((si, c), (0,) * 7) for c in range(128)) + '},\n')
    o.write('};\n')
    o.write('#define FONT_PAGES %d\n#define FONT_LAST_H %d\n#define EXT_N %d\n' % (len(pages), lastH, len(EXT)))
    o.write('static const unsigned short extCp[EXT_N]={%s};\n' % ','.join(map(str, EXT)))
    o.write('static const Glyph extGlyph[FONT_SETS][EXT_N]={\n%s};\n' % ',\n'.join('{%s}' % ','.join(cg(('x', si, c)) for c in EXT) for si in range(len(SETS))))
    o.write('static const unsigned char fontCls[FONT_SETS]={%s};\n' % ','.join(str(cls(p)) for _, _, p, _ in SETS))
    for (lg, ci), cps in cjkCps.items():
        o.write('static const unsigned short cp_%s%d[]={%s};\nstatic const Glyph gl_%s%d[]={%s};\n' % (lg, ci, ','.join(map(str, cps)), lg, ci, ','.join(cg((lg, ci, c)) for c in cps)))
    o.write('typedef struct{const unsigned short*cp;const Glyph*g;int n;}CjkSet;\nstatic const CjkSet cjk[2][3]={%s};\n' % ','.join('{%s}' % ','.join('{cp_%s%d,gl_%s%d,%d}' % (lg, ci, lg, ci, len(cjkCps[lg, ci])) for ci in range(3)) for lg in ('zh', 'ja')))
    o.write('enum{%s,IC_COUNT};\n' % ','.join(n for n, _ in ICONS))
    o.write('static const Icon icons[IC_COUNT]={%s};\n' % ','.join('{%d,%d,%d,%d}' % place[('i', i)] for i in range(len(ICONS))))
    o.write('static const unsigned char fontAtlas[FONT_W*FONT_H] __attribute__((aligned(16)))={\n')
    data = atlas.tobytes()
    for i in range(0, len(data), 64):
        o.write(','.join(str(b) for b in data[i:i + 64]) + ',\n')
    o.write('};\n')

# XMB icon and background for the launcher itself: flat, the wordmark, one amber bar (as the v4 boot screen).
icon = Image.new('RGB', (144, 80), (13, 14, 17))
dr = ImageDraw.Draw(icon)
fb = ImageFont.truetype(find('Manrope-ExtraBold.ttf'), 26)
tw = dr.textlength(WORDMARK, font=fb)
dr.text(((144 - tw) / 2, 38), WORDMARK, font=fb, fill=(245, 245, 247))
logo = Image.new('RGBA', (52 * 8, 34 * 8), (0, 0, 0, 0)); ld = ImageDraw.Draw(logo)
ld.ellipse((2 * 8, 9 * 8, 50 * 8, 25 * 8), outline=(166, 170, 179, 255), width=13)
ld.ellipse((17 * 8, 8 * 8, 35 * 8, 26 * 8), fill=(255, 180, 84, 255)); ld.arc((2 * 8, 9 * 8, 50 * 8, 25 * 8), 20, 160, fill=(245, 245, 247, 255), width=13)
ld.ellipse((42 * 8, 10 * 8, 48 * 8, 16 * 8), fill=(245, 245, 247, 255))
logo = logo.rotate(12, Image.BICUBIC).resize((52, 34), Image.LANCZOS); icon.paste(logo, (46, 4), logo)
icon.save(out / 'ICON0.PNG')
print('atlas %dx%d, %d glyphs, %d icons' % (W, H, sum(1 for g in glyphs if g[2] is not None), len(ICONS)))
