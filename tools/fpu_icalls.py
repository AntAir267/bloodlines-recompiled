"""tools/fpu_icalls.py [GAME]: calls through a module's global function pointers (Source's mathlib picks
sqrt, normalise... at start) whose targets return a float, for the build config's ICALL_FPU: every
call [P] where the values P starts with or is given (mov [P], imm) are functions of that module.
Prints, per module: P, its call sites, its candidate targets."""
import struct, sys, re
from collections import defaultdict
game = sys.argv[1] if len(sys.argv) > 1 else 'game'
sys.path.insert(0, 'builds')
import vtmb
for m in vtmb.MODULES:
    d = open(game + '/' + m['file'], 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]; opt = pe + 24
    base = struct.unpack_from('<I', d, opt + 28)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]; so = opt + struct.unpack_from('<H', d, pe + 20)[0]
    S = [(d[so+40*k:so+40*k+8].rstrip(b'\0').decode('latin1'),) + struct.unpack_from('<IIII', d, so + 40 * k + 8) + struct.unpack_from('<I', d, so + 40*k + 36) for k in range(n)]
    code = [(base + rva, base + rva + rs, raw) for _, vs, rva, rs, raw, ch in S if ch & 0x20]
    data = [(base + rva, base + rva + max(vs, rs), raw, rs) for _, vs, rva, rs, raw, ch in S if ch & 0x80000000]
    incode = lambda a: any(s <= a < e for s, e, _ in code)
    calls, given = defaultdict(set), defaultdict(set)
    for s, e, raw in code:
        b = d[raw:raw + e - s]
        for x in re.finditer(rb'\xff\x15(....)', b, re.S):
            calls[struct.unpack('<I', x.group(1))[0]].add(s + x.start())
        for x in re.finditer(rb'\xc7\x05(....)(....)', b, re.S):
            p, v = struct.unpack('<II', x.group(1) + x.group(2))
            if incode(v): given[p].add(v)
    for p in sorted(calls):
        where = [x for x in data if x[0] <= p < x[1]]
        if not where: continue
        s, e, raw, rs = where[0]
        if p - s + 4 <= rs:
            v = struct.unpack_from('<I', d, raw + p - s)[0]
            if incode(v): given[p].add(v)
        if given[p]:
            print(m['file'], hex(base), 'P=%x' % p, 'sites=%d' % len(calls[p]), 'targets=' + ','.join('%x' % t for t in sorted(given[p])))
