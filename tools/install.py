#!/usr/bin/env python3
"""Make the game folder from your own copy of the game and the Unofficial Patch 12.0.

    tools/install.py GAME --patch PATCH [--edition original|basic|plus] [--to DIR] [--innoextract PATH] [--link]

GAME is the folder where Vampire: The Masquerade - Bloodlines is installed: an unpatched Steam copy. Its own
vampire.exe and vampire.dll must be the store's (builds/store.py, builds/vtmb.py), checked before anything else;
old CD copies and folders the patch was installed into are refused. PATCH is the Unofficial Patch 12.0: its installer (VTMBup120.15.exe, unpacked
with innoextract without running it) or the folder it was unpacked to. Both are only read. The port can play the original game and both of the
patch's editions (Basic and Plus, its installer's choice), each from a folder of its own; a patch that is
unpacked or installed already has only one of them. --edition is the one to start with (default basic); the
game's main menu switches. DIR (default ~/.local/share/vtmb-native/game) gets
the game with the patch on top; --link uses hard links instead of copies where it can.

Every file that becomes part of the program is checked against builds/vtmb.py (SHA-256). Exit codes:
0 ready, 2 a version we don't know, 3 GAME is not an unpatched store copy, 1 anything else. --check only does
GAME's check. --touched says whether anybody has added or changed something in GAME, a folder this program made:
0 no, 4 yes (or it isn't one)."""
import argparse
import hashlib
import json
import os
import re
import runpy
import shutil
import stat
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import startexe                                                             # noqa: E402

DEFAULT_TO = os.path.expanduser('~/.local/share/vtmb-native/game')
GAME_PARTS = ('bin', 'docs', 'vampire', 'version.inf', 'vampire.dat', 'a_basetexture.tth')
PATCH_PARTS = ('bin', 'docs', 'vampire', 'unofficial_patch', 'unofficial_patch_basic', 'version.inf', 'vampire-loader.txt')
FOLDERS = {'original': 'Original_Game', 'basic': 'Unofficial_Patch_Basic', 'plus': 'Unofficial_Patch'}     # (port/edition.c)
ORIGINAL_NOTE = 'The game as it was sold. Its own saved games and settings go in this folder\'s place in the player\'s folder.\n'
LEFT_OUT = re.compile(r'\.(12|exe|sav)$', re.I)                             # (old versions, programs, saved games)
PATCH_SAVE = 'Vampire-999.sav'                                                # (the patch's own, not a player's)


def sha256(path):
    with open(path, 'rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def find_ci(top, rel):
    """rel under top, ignoring case part by part (a Windows game on Linux)"""
    p = top
    for part in rel.split('/'):
        try:
            hit = next((e for e in sorted(os.listdir(p)) if e.lower() == part.lower()), None)
        except OSError:
            return None
        if hit is None:
            return None
        p = os.path.join(p, hit)
    return p


def not_a_store_copy(game):
    """why GAME can't be used, or None: looked at as the player has it, before the patch's files go over it (the
    patch brings a vampire.exe and a vampire.dll of its own)"""
    if find_ci(game, 'Unofficial_Patch') or find_ci(game, 'Unofficial_Patch_Basic'):
        return 'the Unofficial Patch is already in this folder'
    known = runpy.run_path(os.path.join(ROOT, 'builds', 'store.py'))['VAMPIRE_EXE']
    exes = [e for e in os.listdir(game) if e.lower() == 'vampire.exe']
    if not exes:
        return 'it has no vampire.exe'
    if any(sha256(os.path.join(game, e)) not in known for e in exes):
        return 'its vampire.exe is not the one Steam installs'
    dll = next(m for m in runpy.run_path(os.path.join(ROOT, 'builds', 'vtmb.py'))['MODULES']
               if m['file'].lower() == 'vampire/dlls/vampire.dll')
    p = find_ci(game, dll['file'])
    if not p or sha256(p) != dll['sha256']:
        return 'its vampire.dll is not the one Steam installs'
    return None


MADE = '.made-by-setup'


def entries(top):
    """every name under top, links not followed: (name, its lstat)"""
    todo = [top]
    while todo:
        with os.scandir(todo.pop()) as it:
            for e in it:
                yield os.path.relpath(e.path, top), e.stat(follow_symlinks=False)
                if e.is_dir(follow_symlinks=False):
                    todo.append(e.path)


def mark(top):
    """what setup put in top, by name, size and date: written as the last thing, so any later change is newer"""
    made = {n: None if stat.S_ISDIR(s.st_mode) else [s.st_size, s.st_mtime_ns] for n, s in entries(top) if n != MADE}
    with open(os.path.join(top, MADE), 'w', encoding='ascii') as f:
        json.dump(made, f)


def touched(top):
    """is there anything in top that isn't as setup left it? (What the player took away doesn't count: nothing of
    theirs is lost with it.) In doubt, yes."""
    try:
        m = os.path.join(top, MADE)
        if not os.path.lexists(m):
            return bool(os.listdir(top))
        when = os.lstat(m)
        if not stat.S_ISREG(when.st_mode):
            return True
        with open(m, encoding='ascii') as f:
            made = json.load(f)
        for n, s in entries(top):
            if n == MADE:
                continue
            if n not in made or stat.S_ISDIR(s.st_mode) != (made[n] is None):
                return True
            # (st_ctime: the last change of any kind, which copying an old date onto a file can't hide)
            if made[n] is not None and (not stat.S_ISREG(s.st_mode) or [s.st_size, s.st_mtime_ns] != made[n] or
                                        s.st_ctime_ns > when.st_mtime_ns):
                return True
        return False
    except (OSError, ValueError, TypeError):
        return True


def pick_edition(app, edition):
    """app holds both editions, unpacked with --collisions=rename-all: a file they share in name is there as
    NAME#basic and NAME#plus, one packed twice as NAME$0 and NAME$1 (the last counts). {name: the edition's file}"""
    drop = set()
    if edition == 'basic':
        with open(os.path.join(ROOT, 'builds', 'patch_plus_only.txt'), encoding='utf-8') as f:
            drop = {line.strip().lower() for line in f if line[0] != '#'}
    best = {}
    for d, _, files in os.walk(app):
        for e in files:
            m = re.fullmatch(r'(.+?)(?:#(basic|plus))?(?:\$(\d+))?', e)
            rel = os.path.relpath(os.path.join(d, m[1]), app)
            if (m[2] == 'plus' and edition == 'basic') or rel.lower() in drop:
                continue
            rank = (m[2] == 'plus', int(m[3] or 0))
            if rel.lower() not in best or rank > best[rel.lower()][0]:
                best[rel.lower()] = (rank, os.path.join(d, e), rel)
    return {rel: p for _, p, rel in best.values()}


def split_editions(tmp):
    """the unpacked installer as one folder a program can read: Plus, whose files outside its own folder hold
    Basic's too, with Basic's folder beside Plus's; what they share is there once (hard links)"""
    app, out = find_ci(tmp, 'app') or tmp, os.path.join(tmp, 'both')
    for edition in ('plus', 'basic'):
        for rel, p in pick_edition(app, edition).items():
            top, _, rest = rel.replace(os.sep, '/').partition('/')
            if top.lower() == 'unofficial_patch':
                rel = FOLDERS[edition] + '/' + rest
            elif edition == 'basic':
                continue
            q = os.path.join(out, rel)
            os.makedirs(os.path.dirname(q), exist_ok=True)
            if os.path.lexists(q):
                os.unlink(q)
            os.link(p, q)
    return out


def fresh_graphs(new):
    """The patch adds the characters' ready-made path graphs for the game's own maps, dated 2015. The game makes a
    graph anew, with a message, when it is older than its map, as every one is beside maps Steam downloaded later."""
    d = find_ci(new, 'Vampire/maps/graphs')
    for e in os.listdir(d) if d else ():
        p = os.path.join(d, e)
        shutil.copyfile(p, p + '.new')      # (a file of our own: this one may be a link to the player's)
        os.replace(p + '.new', p)


def edition_of(top):
    p = find_ci(top, 'Unofficial_Patch/cfg/user.cfg')
    with open(p, encoding='latin-1') as f:
        return 'plus' if 'setplus' in f.read().lower() else 'basic'


def lay(src, dst, parts, link, count, rename=None):
    """src's files over dst's; a name dst has already in another case keeps dst's spelling"""
    names = {e.lower(): e for e in os.listdir(dst)}
    for e in sorted(os.listdir(src)):
        s = os.path.join(src, e)
        if (parts and e.lower() not in parts) or (LEFT_OUT.search(e) and e != PATCH_SAVE) or os.path.islink(s):
            continue
        d = os.path.join(dst, names.setdefault(e.lower(), (rename or {}).get(e.lower(), e)))
        if os.path.isdir(s):
            os.makedirs(d, exist_ok=True)
            lay(s, d, None, link, count)
            continue
        if os.path.lexists(d):
            os.unlink(d)                    # (never written through: it may be a link to the player's own file)
        try:
            if not link:
                raise OSError
            os.link(s, d)
        except OSError:
            shutil.copyfile(s, d)
        count[0] += 1
        if count[0] % 500 == 0:
            print(f'{count[0]} files copied ...', flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('game')
    ap.add_argument('--patch')
    ap.add_argument('--edition', choices=tuple(FOLDERS), default='basic')
    ap.add_argument('--to', default=DEFAULT_TO)
    ap.add_argument('--innoextract')
    ap.add_argument('--link', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--touched', action='store_true')
    a = ap.parse_args()
    if a.touched:
        sys.exit(4 if touched(a.game) else 0)
    game, to = (os.path.abspath(os.path.expanduser(p)) for p in (a.game, a.to))
    if not find_ci(game, 'Bin/engine.dll') or not find_ci(game, 'Vampire/pack000.vpk'):
        sys.exit(f'{game} is not the game\'s folder: no Bin/engine.dll and Vampire/pack000.vpk in it')
    why = not_a_store_copy(game)
    if why:
        print(f'This version sets up from an unpatched Steam copy of the game: {why}. Install the game fresh from Steam and '
              'choose that folder. CD and GOG copies are not supported yet. Nothing was changed.')
        sys.exit(3)
    if a.check:
        return
    if not a.patch:
        sys.exit('the Unofficial Patch 12.0 is needed too: pass its installer with --patch')
    if os.path.exists(to) and os.listdir(to):
        sys.exit(f'{to} is not empty: remove it first (or pass --to)')
    patch = os.path.abspath(os.path.expanduser(a.patch))
    tmp, new = None, to + '.new'
    os.makedirs(os.path.dirname(to), exist_ok=True)
    shutil.rmtree(new, ignore_errors=True)
    try:
        if not os.path.isdir(patch):
            inno = next((c for c in (a.innoextract, os.path.join(ROOT, 'innoextract'), shutil.which('innoextract'))
                         if c and os.access(c, os.X_OK)), None)
            if not inno:
                sys.exit('innoextract is needed to unpack the patch (or pass the folder it was unpacked to)')
            tmp = tempfile.mkdtemp(prefix='vtmb-patch-', dir=os.path.dirname(to))
            print(f'unpacking {os.path.basename(patch)} (nothing in it is run) ...', flush=True)
            r = subprocess.run([inno, '-e', '-s', '--collisions=rename-all', '-d', tmp, patch], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
            if r.returncode:
                sys.exit(f'{patch} could not be unpacked: {r.stderr.strip()[-300:]}')
            patch = split_editions(tmp)
        patch = find_ci(patch, 'app') or patch
        if not find_ci(patch, 'Unofficial_Patch/gameinfo.txt'):
            sys.exit(f'no Unofficial Patch in {patch}')
        has = ('basic', 'plus') if find_ci(patch, FOLDERS['basic']) else (edition_of(patch),)
        first = a.edition if a.edition == 'original' or a.edition in has else has[0]
        os.makedirs(new)
        count = [0]
        print('copying the game ...', flush=True)
        lay(game, new, GAME_PARTS, a.link, count)
        os.makedirs(os.path.join(new, FOLDERS['original']))
        with open(os.path.join(new, FOLDERS['original'], 'original.txt'), 'w', encoding='ascii') as f:
            f.write(ORIGINAL_NOTE)
        # (an empty placeholder as the patch has: without one the Load Game list shows a save twice)
        os.makedirs(os.path.join(new, FOLDERS['original'], 'save'))
        open(os.path.join(new, FOLDERS['original'], 'save', PATCH_SAVE), 'wb').close()
        print('copying the patch ...', flush=True)
        lay(patch, new, PATCH_PARTS, a.link or bool(tmp), count,
            {'unofficial_patch': FOLDERS[has[0]]} if len(has) == 1 else None)
        with open(os.path.join(new, 'edition.txt'), 'w', encoding='ascii') as f:
            f.write(first + '\n')            # (the one it starts with until the player picks another in the menu)
        fresh_graphs(new)
        startexe.write(new)
        wrong = []
        for m in runpy.run_path(os.path.join(ROOT, 'builds', 'vtmb.py'))['MODULES']:
            p = find_ci(new, m['file'])
            want = os.path.join(new, m['file'])
            if p and p != want and os.path.dirname(p) == os.path.dirname(want):
                os.rename(p, want)              # (the spelling the translator looks for)
                p = want
            if not p or sha256(p) != m['sha256']:
                wrong.append(m['file'] + (' (missing)' if not p else ' ' + sha256(p)[:16]))
        if wrong:
            print('These files are not from version 1.2 with the Unofficial Patch 12.0:\n  ' + '\n  '.join(wrong))
            sys.exit(2)
        if tmp:                             # (before the mark: files here are linked to new's, and losing a link is a change)
            shutil.rmtree(tmp)
        mark(new)
        if os.path.isdir(to):
            os.rmdir(to)
        os.rename(new, to)
        print(f'{count[0]} files ready in {to} (editions: original, {", ".join(has)}; it starts with {first})')
    finally:
        for d in (tmp, new):
            if d and os.path.isdir(d):
                shutil.rmtree(d, ignore_errors=True)


if __name__ == '__main__':
    main()
