"""Side by side at 2x (nearest): our PPSSPP capture left, the v4 mock-up right. Usage: compare.py ours.png mock.png out.png"""
import sys
from PIL import Image
a = Image.open(sys.argv[1]).convert('RGB').resize((960, 544), Image.NEAREST)
b = Image.open(sys.argv[2]).convert('RGB').resize((960, 544), Image.NEAREST)
o = Image.new('RGB', (960 * 2 + 16, 544), (85, 85, 85)); o.paste(a, (0, 0)); o.paste(b, (976, 0)); o.save(sys.argv[3])
