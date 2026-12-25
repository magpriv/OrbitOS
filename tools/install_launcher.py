#!/usr/bin/python3
"""Make Capsule the PSP's home screen (ARK-4 custom launcher), in separate steps, from the Mac with the card
mounted (PSP in USB mode). The steps and the reasons are in launcher/INSTALL-AS-LAUNCHER.md.

  install_launcher.py status   <card>             what is on the card now (changes nothing)
  install_launcher.py backup   <card> [--dry-run]  copy the whole ARK_01234 folder off the card and check the copy
  install_launcher.py stage1   <card> [--dry-run]  Capsule becomes ARK_01234/VBOOT.PBP; ARK's own is kept as VBOOT.ARK.PBP
  install_launcher.py stage2   <card> [--dry-run]  turn it on: "always, launcher, on" in ARK_01234/SETTINGS.TXT
  install_launcher.py off      <card> [--dry-run]  turn it off again (Sony's menu is the home screen), files left in place
  install_launcher.py rollback <card> [--dry-run]  put ARK_01234 back exactly as it was in the backup

<card> is the mounted Memory Stick, e.g. /Volumes/PSP (the folder that holds PSP/ and MUSIC/). It is never guessed.
--dry-run prints what would be done and touches nothing. Options: --backup <folder> to name the backup to use
(default: the newest capsule/build/card-backup-ark-*), --backup-root <folder> for
where `backup` makes it, --eboot <file> for the Capsule build (default: capsule/build/card/PSP/GAME/Capsule/EBOOT.PBP).

Rules it keeps: nothing outside PSP/SAVEDATA/ARK_01234 on the card is written; stage1, stage2 and rollback refuse to
run without a backup that has been checked; SETTINGS.TXT has one line's value changed and every other byte kept; every
file is written under a temporary name, checked, then renamed over the old one, so a file is never missing or half
written; only file contents are copied (no macOS ._ files).
"""
import argparse, datetime, hashlib, os, re, shutil, sys
from pathlib import Path

HERE = Path(__file__).resolve()
CAPSULE = HERE.parents[1]                     # capsule/
DEF_EBOOT = CAPSULE / 'build/card/PSP/GAME/Capsule/EBOOT.PBP'
DEF_ROOT = CAPSULE / 'build'
ADDED = ('VBOOT.ARK.PBP', 'SETTINGS.BAK', 'SETTINGS.NEW')  # the only names we (or Capsule) ever add to ARK_01234
LINE = re.compile(rb'^([ \t]*always[ \t]*,[ \t]*launcher[ \t]*,[ \t]*)([^ \t,\r\n]+)', re.I | re.M)

def sha(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): h.update(b)
    return h.hexdigest()
def die(msg): sys.exit('STOP: ' + msg)
def listing(d): return sorted(str(p.relative_to(d)) for p in d.rglob('*') if p.is_file() and not p.name.startswith('._') and p.name not in ('.DS_Store', 'BACKUP-MANIFEST.txt'))
def launcher_value(data):
    m = None
    for m in LINE.finditer(data): pass       # the last such line wins, as in ARK
    return m
def is_on(v): return v.lower() in (b'on', b'1', b'true', b'enabled')

class Job:
    def __init__(s, a):
        s.dry = a.dry_run; s.card = Path(a.card)
        s.ark = s.card / 'PSP/SAVEDATA/ARK_01234'
        if not s.ark.is_dir(): die(f'{s.ark} not found. Is that the Memory Stick, and is the PSP in USB mode?')
        for f in ('SETTINGS.TXT', 'VBOOT.PBP'):
            if not (s.ark / f).is_file(): die(f'{s.ark / f} is missing: this is not the ARK folder as expected. Nothing done.')
        s.eboot = Path(a.eboot) if a.eboot else DEF_EBOOT
        s.root = Path(a.backup_root) if a.backup_root else DEF_ROOT
        s.backup = Path(a.backup) if a.backup else None
    def say(s, what): print(('would: ' if s.dry else 'doing: ') + what)
    def put(s, data_or_path, dest, what):
        """Write dest whole under a temporary name, check it, then rename it over the old file."""
        s.say(what)
        if s.dry: return
        tmp = dest.with_name(dest.name + '.TMP')
        if isinstance(data_or_path, bytes): tmp.write_bytes(data_or_path); want = hashlib.sha256(data_or_path).hexdigest()
        else: shutil.copyfile(data_or_path, tmp); want = sha(data_or_path)
        with open(tmp, 'rb') as f: os.fsync(f.fileno())
        if sha(tmp) != want: tmp.unlink(); die(f'{dest.name}: the copy on the card does not match. The old file is untouched.')
        os.replace(tmp, dest)
    def find_backup(s):
        b = s.backup
        if not b:
            c = sorted(p for p in s.root.glob('card-backup-ark-*') if p.is_dir())
            if not c: die(f'no backup found in {s.root}. Run the backup step first.')
            b = c[-1]
        man = b / 'BACKUP-MANIFEST.txt'
        if not man.is_file(): die(f'{b} has no BACKUP-MANIFEST.txt: it was not made (or not finished) by this script.')
        want = dict(l.split('  ', 1)[::-1] for l in man.read_text().splitlines() if '  ' in l and not l.startswith('#'))
        for rel, h in want.items():
            if not (b / rel).is_file() or sha(b / rel) != h: die(f'backup file {rel} in {b} is missing or changed. Not using this backup.')
        print(f'backup: {b} ({len(want)} files, checked)')
        return b, want
    def capsule_is_vboot(s): return s.eboot.is_file() and sha(s.ark / 'VBOOT.PBP') == sha(s.eboot)

def status(j):
    data = (j.ark / 'SETTINGS.TXT').read_bytes(); m = launcher_value(data)
    print(f'card: {j.card}\nARK folder: {len(listing(j.ark))} files')
    print('launcher line:', m.group(0).decode().strip() if m else '(none: counts as off)')
    v = j.ark / 'VBOOT.PBP'
    print(f'VBOOT.PBP: {v.stat().st_size:,} bytes,', 'this Capsule build' if j.capsule_is_vboot() else 'not this Capsule build (ARK\'s own menu, or another build)')
    print('VBOOT.ARK.PBP:', f'{(j.ark / "VBOOT.ARK.PBP").stat().st_size:,} bytes' if (j.ark / 'VBOOT.ARK.PBP').is_file() else 'not there')
    g = j.card / 'PSP/GAME/Capsule/EBOOT.PBP'
    print('PSP/GAME/Capsule/EBOOT.PBP:', ('same as this build' if j.eboot.is_file() and sha(g) == sha(j.eboot) else 'a different build (copy the new EBOOT there too)') if g.is_file() else 'MISSING: Capsule keeps its settings and art in that folder, install it first')
    c = sorted(p.name for p in j.root.glob('card-backup-ark-*') if p.is_dir())
    print('backups:', ', '.join(c) if c else 'none yet')

def backup(j):
    if (j.ark / 'VBOOT.ARK.PBP').exists() or j.capsule_is_vboot():
        die('this card already has Capsule installed as the launcher, so a backup now would not be the original. Use the backup made before stage 1.')
    dest = j.backup or j.root / ('card-backup-ark-' + datetime.date.today().isoformat())
    if dest.exists(): die(f'{dest} already exists. It is not overwritten; name another with --backup.')
    files = listing(j.ark)
    j.say(f'copy {len(files)} files ({sum((j.ark / f).stat().st_size for f in files):,} bytes) from {j.ark} to {dest}')
    j.say('read every copied file back and compare it with the card (SHA-256), then write BACKUP-MANIFEST.txt')
    if j.dry: return
    dest.mkdir(parents=True)
    lines = [f'# ARK_01234 as it was on the card, {datetime.datetime.now():%Y-%m-%d %H:%M}. Made by install_launcher.py backup.']
    for f in files:
        (dest / f).parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(j.ark / f, dest / f)
        a, b = sha(j.ark / f), sha(dest / f)
        if a != b: die(f'{f}: the copy does not match the card. Backup NOT complete; delete {dest} and try again.')
        lines.append(f'{a}  {f}')
    (dest / 'BACKUP-MANIFEST.txt').write_text('\n'.join(lines) + '\n')   # written last: its presence means "complete and checked"
    print(f'backup complete and checked: {dest} ({len(files)} files)')

def stage1(j):
    if not j.eboot.is_file(): die(f'Capsule build not found: {j.eboot}')
    b, want = j.find_backup()
    keep = j.ark / 'VBOOT.ARK.PBP'; v = j.ark / 'VBOOT.PBP'
    if j.capsule_is_vboot() and keep.is_file(): print('already done: VBOOT.PBP is this Capsule build and VBOOT.ARK.PBP is there.'); return
    if not (j.card / 'PSP/GAME/Capsule').is_dir(): die('PSP/GAME/Capsule is not on the card. Capsule keeps its settings, art and thumbnails there; install it as a normal homebrew first.')
    if not keep.exists():
        # ARK's original goes to VBOOT.ARK.PBP: taken from the checked backup, so it is the original by construction.
        if sha(v) != want.get('VBOOT.PBP'): die("the card's VBOOT.PBP is neither the one in the backup nor this Capsule build. Not guessing; nothing done.")
        j.put(b / 'VBOOT.PBP', keep, f'write ARK\'s original menu ({(b / "VBOOT.PBP").stat().st_size:,} bytes, from the backup) as {keep.name}')
    elif sha(keep) != want.get('VBOOT.PBP'): die('VBOOT.ARK.PBP is on the card but is not the original from the backup. Not touching it; nothing done.')
    j.put(j.eboot, v, f'write Capsule ({j.eboot.stat().st_size:,} bytes, {j.eboot}) as {v.name}, replacing it in one rename')
    j.say('leave SETTINGS.TXT alone (the launcher line stays as it is)')
    if not j.dry: print('stage 1 done. Eject, then on the PSP: Game > Custom Launcher should open Capsule. Games still quit to Sony\'s menu until stage 2.')

def set_line(j, on):
    j.find_backup()
    if on and not j.capsule_is_vboot(): die('VBOOT.PBP on the card is not this Capsule build. Run stage1 first (turning the launcher on now would boot something else).')
    f = j.ark / 'SETTINGS.TXT'; data = f.read_bytes(); m = launcher_value(data); val = b'on' if on else b'off'
    if m and is_on(m.group(2)) == on: print(f'already {val.decode()}: "{m.group(0).decode().strip()}". Nothing to do.'); return
    if m: new = data[:m.start(2)] + val + data[m.end(2):]; what = f'change "{m.group(0).decode().strip()}" to "{(m.group(1) + val).decode().strip()}"'
    else:
        eol = b'\r\n' if b'\r\n' in data else b'\n'
        new = data + (b'' if not data or data.endswith(b'\n') else eol) + b'always, launcher, ' + val + eol; what = f'add the line "always, launcher, {val.decode()}" at the end'
    j.put(new, f, f'{what} in SETTINGS.TXT ({len(data)} -> {len(new)} bytes; every other byte kept)')
    if not j.dry:
        print('done. ' + ('From the next restart or game quit the PSP lands in Capsule. Ways back: INSTALL-AS-LAUNCHER.md, "Getting back".' if on else 'From the next restart or quit the PSP lands in Sony\'s menu.'))

def rollback(j):
    b, want = j.find_backup()
    for rel, h in sorted(want.items()):
        d = j.ark / rel
        if d.is_file() and sha(d) == h: continue
        if not j.dry: d.parent.mkdir(parents=True, exist_ok=True)
        j.put(b / rel, d, f'restore {rel} from the backup')
    for n in ADDED:
        if (j.ark / n).exists():
            j.say(f'remove {n} (added by the install; not in the backup)')
            if not j.dry: (j.ark / n).unlink()
    extra = [f for f in listing(j.ark) if f not in want and f not in ADDED]
    if extra: print('left alone (not in the backup, not ours):', ', '.join(extra))
    if j.dry: return
    bad = [rel for rel, h in want.items() if sha(j.ark / rel) != h]
    if bad: die('after restoring, these still differ from the backup: ' + ', '.join(bad))
    print(f'rollback done and checked: all {len(want)} files in ARK_01234 match the backup.')

if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('step', choices=['status', 'backup', 'stage1', 'stage2', 'off', 'rollback']); ap.add_argument('card')
    ap.add_argument('--dry-run', action='store_true'); ap.add_argument('--backup'); ap.add_argument('--backup-root'); ap.add_argument('--eboot')
    a = ap.parse_args(); j = Job(a)
    if a.dry_run: print('DRY RUN: nothing is written.')
    {'status': status, 'backup': backup, 'stage1': stage1, 'stage2': lambda j: set_line(j, True), 'off': lambda j: set_line(j, False), 'rollback': rollback}[a.step](j)
