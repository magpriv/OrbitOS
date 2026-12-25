"""Make an OrbitOS update package: make_update.py <version> <out folder> <EBOOT.PBP> [orbithome.prx]
The out folder's content goes in ORBIT_UPDATE on the memory stick; OrbitOS > Settings > Updates installs it."""
import hashlib, shutil, sys
from pathlib import Path
ver, out, files = sys.argv[1], Path(sys.argv[2]), [Path(p) for p in sys.argv[3:]]
out.mkdir(parents=True, exist_ok=True)
lines = ['orbitos-update 1', 'version ' + ver]
for f in files:
    assert f.name in ('EBOOT.PBP', 'orbithome.prx'), f.name
    d = f.read_bytes(); (out / f.name).write_bytes(d); lines.append('file %s %d %s' % (hashlib.sha1(d).hexdigest(), len(d), f.name))
(out / 'UPDATE.TXT').write_bytes(('\r\n'.join(lines) + '\r\n').encode()); print('\n'.join(lines))
