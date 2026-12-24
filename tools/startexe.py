#!/usr/bin/env python3
"""The program the port starts from: a tiny Windows program of our own, in place of the game's vampire.exe.

    tools/startexe.py GAME_FOLDER      writes GAME_FOLDER/vtmb-start.exe

The stores ship different vampire.exe files and the patch brings another, but the port never runs any of them:
port/launcher.c, hooked at the program's entry, loads launcher.dll in its place. The translator and the runtime
still need a program to start from, the same for everyone, and that's this: one page of code whose entry returns."""
import os
import struct
import sys

NAME = 'vtmb-start.exe'
BASE, ENTRY = 0x400000, 0x13d7         # (the hook's address is BASE + ENTRY: builds/mkconfig.py)


def build():
    code = bytearray(b'\xcc' * 0x1000)
    code[ENTRY - 0x1000:ENTRY - 0x1000 + 3] = b'\x31\xc0\xc3'          # xor eax, eax; ret
    dos = b'MZ' + bytes(58) + struct.pack('<I', 0x40)
    coff = struct.pack('<HHIIIHH', 0x14c, 1, 0, 0, 0, 0xe0, 0x103)     # i386, no relocations, 32-bit program
    opt = struct.pack('<HBBIIIIII', 0x10b, 6, 0, 0x1000, 0, 0, ENTRY, 0x1000, 0x2000)
    opt += struct.pack('<IIIHHHHHHIIIIHH', BASE, 0x1000, 0x200, 4, 0, 0, 0, 4, 0, 0, 0x2000, 0x200, 0, 2, 0)
    opt += struct.pack('<IIIIII', 0x100000, 0x1000, 0x100000, 0x1000, 0, 16) + bytes(16 * 8)
    sec = b'.text\0\0\0' + struct.pack('<IIIIIIHHI', 0x1000, 0x1000, 0x1000, 0x200, 0, 0, 0, 0, 0x60000020)
    head = dos + b'PE\0\0' + coff + opt + sec
    return head + bytes(0x200 - len(head)) + bytes(code)


def write(folder):
    p, d = os.path.join(folder, NAME), build()
    if not os.path.exists(p) or open(p, 'rb').read() != d:
        with open(p + '.new', 'wb') as f:
            f.write(d)
        os.replace(p + '.new', p)


if __name__ == '__main__':
    write(sys.argv[1])
