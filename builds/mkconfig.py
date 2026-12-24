#!/usr/bin/env python3
"""Writes builds/vtmb.py (the AntiStatic build config) from the player's install:
addresses and hashes only. Usage: mkconfig.py <game folder>"""
import sys, os, glob, hashlib, struct
game = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
# binkw32 has more code sections than the toolkit's table holds; Miles (Mss32 and its MP3
# provider) is the runtime's own stand-in (runtime/music/mss32.c), its mixer being assembly
names = '''zlib1 tier0 vstdlib FileSystem_Stdio launcher engine MaterialSystem StudioRender shaderapidx9
    stdshader_dx6 stdshader_dx7 stdshader_dx8 stdshader_dx9 stdshader_dbg vgui2 vguimatsurface vphysics
    vaudio_miles voice_miles vampire_python21 msvcrt GameUI client vampire'''.split()
sys.path.insert(0, os.path.join(here, '../tools'))
import startexe
files = {}
for root, _, fs in os.walk(game):
    for f in fs:
        stem, ext = os.path.splitext(f)
        if ext.lower() in ('.dll', '.asi'):
            files.setdefault(stem.lower(), os.path.relpath(os.path.join(root, f), game))
paths = [startexe.NAME] + [files[n.lower()] for n in names]
# Modules that move go into the gap below 0x10000000, and so does every one that would sit above engine.dll:
# the program's memory is then one block from port.h's PORT_ARENA_START up (a level needs 0.9 GB or more:
# with 832 MB sp_theatre ran out, run 20261221-180516-727)
used, mods, free, bases = [], [], 0x03000000, {}
ARENA = 0x21400000
for i, p in enumerate(paths):
    d = startexe.build() if p == startexe.NAME else open(os.path.join(game, p), 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    opt = pe + 24
    base = struct.unpack_from('<I', d, opt + 28)[0]
    size = (struct.unpack_from('<I', d, opt + 56)[0] + 0xffff) & ~0xffff
    reloc = struct.unpack_from('<I', d, opt + 96 + 5 * 8 + 4)[0] != 0
    moved = None
    if base + size > ARENA or any(base < e and base + size > s for s, e in used):
        if not reloc:
            sys.exit(p + ' has to move and has no relocations')
        moved, base = free, free
        free += size + 0x10000
        assert free < 0x10000000
    used.append((base, base + size))
    bases[p] = (struct.unpack_from('<I', d, opt + 28)[0], moved or base)
    mods.append("    dict(file=%r, sha256=%r, base=%s, load=%r)," % (
        p, hashlib.sha256(d).hexdigest(), hex(moved) if moved else None,
        'start' if i == 0 else 'loadlibrary'))        # (a DLL's imports start before it: the translator)
open(os.path.join(here, 'vtmb.py'), 'w').write(
    '"""Vampire: Bloodlines 1.2, as installed. Addresses and hashes only."""\n'
    "NAME = 'vtmb-1.2'\nNORETURN_IMPORTS = ['ExitProcess', 'ExitThread', 'TerminateProcess']\n"
    # (gameui.dll 0x1002d610: a list control's cell text, only in its function table; taken for the inside of
    # another function without this, and Load Game crashed)
    "EXTRA_ENTRIES = [0x1e149e90, 0x1e167ec0, 0x%x]\nNOT_ENTRIES = []\nJUMP_TABLES = {}\n" % (bases['Vampire/cl_dlls/gameui.dll'][1] + 0x2d610) +
    "# port/launcher.c at the start program's entry (tools/startexe.py); port/videomem.c; port/zlib.c (zlib1.dll's exports); port/packfind.c\nHOOKS = {0x4013d7: 'launcher', "
    + "0x%x: 'texture_memory',\n" % (bases['Bin/shaderapidx9.dll'][1] + 0x26250) + ' ' * 9 + ', '.join('0x%x: %r' % (bases['Bin/zlib1.dll'][1] + r, n) for r, n in (
        (0x5810, 'z_inflate_init'), (0x5950, 'z_inflate'), (0x6db0, 'z_inflate_end'), (0x9050, 'z_uncompress')))
    + ',\n' + ' ' * 9 + "0x%x: 'pack_find'" % (bases['Bin/FileSystem_Stdio.dll'][1] + 0x7c40)
    + ", 0x%x: 'font_name'" % (bases['Vampire/cl_dlls/client.dll'][1] + 0x18c870)
    + ", 0x%x: 'py_run'" % (bases['Bin/vampire_python21.dll'][1] + 0x527f0)
    + ", 0x%x: 'vpanel_solve'" % (bases['Bin/vgui2.dll'][1] + 0x14000)
    + ", 0x%x: 'overlay_paint'" % 0x2010c390
    + ", 0x%x: 'dialog_answer'" % (bases['Vampire/cl_dlls/client.dll'][1] + 0x53c70)
    + ", 0x%x: 'menu_items', 0x%x: 'menu_label', 0x%x: 'menu_press'" % tuple(bases['Vampire/cl_dlls/client.dll'][1] + r for r in (0x678a0, 0x65eb0, 0x67610))
    + ", 0x%x: 'translucents'" % (bases['Vampire/cl_dlls/client.dll'][1] + 0x199ed0)
    + "}\nMODULES = [\n" + '\n'.join(mods) + '\n]\n')
# the patch loader's fixes (builds/sites.py) at the addresses the modules are loaded at
sys.path.insert(0, here)
from sites import SITES
from ui_sites import UI_RULES, UI_TEXTS
def at(m, a):
    pref, now = bases[m]
    return a - pref + now
sl = ['    0x%x: (%r, [%s]),' % (at(m, a), n, ', '.join('0x%x' % at(m, t) for t in to)) for m, a, n, to in SITES]
with open(os.path.join(here, 'vtmb.py'), 'a') as f:
    C = 'Vampire/cl_dlls/client.dll'
    f.write('# builds/ui_sites.py\nMEM_OVERRIDES = {\n' + ''.join('    %r: ([%s], 0x%x),\n' % (
        r, ', '.join('0x%x' % at(C, a) for a in v), at(C, op)) for r, (op, v) in UI_RULES.items()) + '}\n')
    f.write('CONSTS = {' + ', '.join('%r: dict(value=0x%x, insns=[0x%x])' % (n, at(C, v), at(C, a)) for n, a, v in UI_TEXTS) + '}\n')
    f.write('# builds/sites.py\nSITE_HOOKS = {\n' + '\n'.join(sl) + '\n}\n')
short = {'Vampire/dlls/vampire.dll': 'VAMPIRE', 'Vampire/cl_dlls/client.dll': 'CLIENT', 'Vampire/cl_dlls/gameui.dll': 'GAMEUI', 'Bin/engine.dll': 'ENGINE',
         'Bin/FileSystem_Stdio.dll': 'FILESYSTEM'}
with open(os.path.join(here, '..', 'port', 'bases.h'), 'w') as f:
    f.write('/* Generated by builds/mkconfig.py: where the game modules the port reaches into are loaded.\n'
            '   AT_<MODULE>(a): an address at the module\'s own base, where it is now. */\n#pragma once\n')
    for m, n in short.items():
        pref, now = bases[m]
        f.write('#define AT_%s(a) ((uint32_t)(a) - 0x%xu + 0x%xu)\n' % (n, pref, now))
    f.write('/* the translated originals behind hooks that call them */\n#define F_PACK_FIND_orig F_%08x_orig\n#define F_DIALOG_ANSWER_orig F_%08x_orig\n#define F_MENU_ITEMS_orig F_%08x_orig\n'
            % (bases['Bin/FileSystem_Stdio.dll'][1] + 0x7c40, bases['Vampire/cl_dlls/client.dll'][1] + 0x53c70, bases['Vampire/cl_dlls/client.dll'][1] + 0x678a0))
print(len(mods), 'modules', len(SITES), 'sites')
