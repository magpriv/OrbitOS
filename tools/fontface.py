"""The fonts everything is baked from. All free (SIL Open Font License), from https://github.com/google/fonts, in fonts/:
Manrope.ttf, and for Chinese and Japanese NotoSansSC.ttf and NotoSansJP.ttf. One file each holds every weight."""
import sys
from pathlib import Path
from PIL import ImageFont
DIR = Path(__file__).resolve().parent.parent / 'fonts'
WEIGHT = {'Regular': 400, 'SemiBold': 600, 'Bold': 700, 'ExtraBold': 800}
SPACE = .3   # em: Manrope's own space is too narrow at these small sizes, words run together
def face(name, px):
    """face('Manrope-Bold', 13)"""
    family, weight = name.split('-'); p = DIR / (family + '.ttf')
    if not p.exists(): sys.exit('font not found: %s (see tools/fontface.py)' % p)
    f = ImageFont.truetype(str(p), px)
    if f.getname()[0].replace(' ', '') != family: sys.exit('%s is not %s but %s' % (p, family, f.getname()[0]))
    f.set_variation_by_axes([WEIGHT[weight]]); return f