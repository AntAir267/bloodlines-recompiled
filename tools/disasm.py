"""tools/disasm.py FILE VA [N]: N instructions from VA (the DLL's preferred base) in a game module.

From tools/dis.py of Alyx-ML's Bloodlines-MacOS-Metal (GPL-3.0), changed in December 2026."""
import struct, sys, capstone
d = open(sys.argv[1], 'rb').read()
pe = struct.unpack_from('<I', d, 0x3c)[0]; opt = pe + 24
base = struct.unpack_from('<I', d, opt + 28)[0]
nsec = struct.unpack_from('<H', d, pe + 6)[0]; so = opt + struct.unpack_from('<H', d, pe + 20)[0]
va = int(sys.argv[2], 16); n = int(sys.argv[3]) if len(sys.argv) > 3 else 6
for k in range(nsec):
    vs, rva, rs, raw = struct.unpack_from('<IIII', d, so + 40 * k + 8)
    if rva <= va - base < rva + max(vs, rs):
        off = raw + va - base - rva
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        for i, ins in enumerate(md.disasm(d[off:off + 15 * n], va)):
            if i >= n: break
            print('%08x  %-24s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))
