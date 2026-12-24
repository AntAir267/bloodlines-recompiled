"""tools/xref.py FILE STRING: where a module's code pushes or moves the address of STRING (its
preferred base), with a few instructions around each.

From tools/dis.py of Alyx-ML's Bloodlines-MacOS-Metal (GPL-3.0), changed in December 2026."""
import struct, sys, capstone
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; opt = pe + 24
base = struct.unpack_from('<I', d, opt + 28)[0]
nsec = struct.unpack_from('<H', d, pe + 6)[0]; so = opt + struct.unpack_from('<H', d, pe + 20)[0]
secs = [struct.unpack_from('<IIII', d, so + 40 * k + 8) for k in range(nsec)]
def va_of(off):
    for vs, rva, rs, raw in secs:
        if raw <= off < raw + rs: return base + rva + off - raw
s = sys.argv[2].encode() + b'\0'
o = d.find(s)
while o >= 0:
    va = va_of(o); print('string at %08x' % va)
    pat = struct.pack('<I', va); p = d.find(pat)
    while p >= 0:
        at = va_of(p - 1)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        for back in (12, 9, 6, 5):     # find an instruction start before the operand
            st = p - back
            ins = list(md.disasm(d[st:st + 80], va_of(st)))
            if ins and any(i.address <= va_of(p) < i.address + i.size for i in ins[:6]): break
        print('  ref %08x:' % va_of(p), ' | '.join('%x %s %s' % (i.address, i.mnemonic, i.op_str) for i in ins[:8]))
        p = d.find(pat, p + 1)
    o = d.find(s, o + 1)
