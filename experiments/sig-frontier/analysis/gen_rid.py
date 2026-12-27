import struct, sys, numpy as np
ontr, list_path, stride, phase, out_path = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
d = open(ontr, 'rb').read()
n = struct.unpack_from('<Q', d, 8)[0]
pos = 16; lens = []
for r in range(n):
    pos += 16 + 2 + 1 + 3 + 4 + 8 + 4 + 4 + 4 + 4
    ns = struct.unpack_from('<I', d, pos)[0]; pos += 4
    lens.append(ns); pos += ns * 2
reads = [int(x) for x in open(list_path).read().split()]
out = []
CHUNK = 1048576
for r in reads:
    n = lens[r]; cstart = 0
    while cstart < n:
        cn = min(CHUNK, n - cstart)
        first = phase if phase >= 1 else stride
        if first < 1: first += stride
        cnt = 0 if first >= cn else (cn - 1 - first) // stride + 1
        out.append(np.full(cnt, r, dtype=np.uint16))
        cstart += cn
rid = np.concatenate(out) if out else np.zeros(0, dtype=np.uint16)
rid.tofile(out_path)
print(f'wrote {out_path}: {len(rid)} samples')
