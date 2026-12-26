import gzip, math, time
import numpy as np
import zstandard as zstd

FASTQ = '/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz'
t0 = time.time()
seqs, quals = [], []
with gzip.open(FASTQ, 'rb') as f:
    while True:
        h = f.readline()
        if not h: break
        s = f.readline().rstrip(b'\n'); f.readline(); q = f.readline().rstrip(b'\n')
        seqs.append(s); quals.append(q)
lengths = np.array([len(s) for s in seqs], dtype=np.int64)
offsets = np.zeros(len(seqs), dtype=np.int64); offsets[1:] = np.cumsum(lengths[:-1])
N = int(lengths.sum())
seq_raw = np.frombuffer(b''.join(seqs), dtype=np.uint8)
qual_raw = np.frombuffer(b''.join(quals), dtype=np.uint8)
lut = np.zeros(256, dtype=np.uint8); lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3
seq = lut[seq_raw]
vals = np.unique(qual_raw); K = len(vals)
qmap = np.zeros(256, dtype=np.uint8)
for i, v in enumerate(vals): qmap[v] = i
qual = qmap[qual_raw]
SENT = K
prev1 = np.full(N, SENT, dtype=np.uint32); prev1[1:] = qual[:-1]
prev2 = np.full(N, SENT, dtype=np.uint32); prev2[2:] = qual[:-2]
for s, l in zip(offsets, lengths):
    if l > 0: prev1[s] = SENT; prev2[s] = SENT
    if l > 1: prev2[s+1] = SENT
base = seq.astype(np.uint32)
prev_base = np.full(N, 4, dtype=np.uint32); prev_base[1:] = base[:-1]
hp = np.empty(N, dtype=np.uint32); qrun_prev = np.empty(N, dtype=np.uint32)
for s, l in zip(offsets, lengths):
    b = seq[s:s+l]
    same = np.empty(l, dtype=bool); same[0] = False; same[1:] = b[1:] == b[:-1]
    idx = np.arange(l, dtype=np.int64)
    start = np.maximum.accumulate(np.where(~same, idx, 0))
    hp[s:s+l] = (idx - start + 1).astype(np.uint32)
    q = qual[s:s+l]
    qs = np.empty(l, dtype=bool); qs[0] = False; qs[1:] = q[1:] == q[:-1]
    qstart = np.maximum.accumulate(np.where(~qs, idx, 0))
    qr = (idx - qstart + 1).astype(np.uint32)
    qrun_prev[s:s+l] = np.concatenate(([1], qr[:-1])).astype(np.uint32)
    prev_base[s] = 4
hp7 = np.select([hp <= 1, hp == 2, hp == 3, hp <= 5, hp <= 9, hp <= 19], [0,1,2,3,4,5], 6).astype(np.uint32)
qrp4 = np.select([qrun_prev <= 1, qrun_prev == 2, qrun_prev == 3, qrun_prev <= 5], [0,1,2,3], 4).astype(np.uint32)
d2 = np.where(prev2 == SENT, 8, np.minimum(np.abs(prev2.astype(np.int64) - prev1.astype(np.int64)), 7)).astype(np.uint32)
B = ((prev1 * 5 + base) * 7 + hp7).astype(np.uint64)
print('features', time.time()-t0, flush=True)

def quantize_row(row, M):
    tot = row.sum(); nz = row > 0
    if tot == 0: return np.zeros(K, dtype=np.int64)
    f = row * M // tot
    f = np.where(nz & (f == 0), 1, f)
    f = np.where(nz, f, 0)
    s = int(f.sum())
    if s < M:
        rem = np.where(nz, row * M - f * tot, -1)
        order = np.argsort(-rem)
        i = 0
        while s < M:
            f[order[i % K]] += 1; s += 1; i += 1
    elif s > M:
        diff = s - M
        while diff > 0:
            b = int(np.argmax(f))
            if f[b] <= 1: break
            f[b] -= 1; diff -= 1
    return f

def build_table(ctx, M=2048, layout='A'):
    nctx = int(ctx.max()) + 1
    c = np.bincount((ctx * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64), minlength=nctx*K).reshape(nctx, K).astype(np.float64)
    n = c.sum(axis=1)
    used = np.flatnonzero(n > 0)
    # bytes + field type per byte
    # field types: 0=npres varint, 1=delta, 2=freq varint first, 3=freq varint cont
    data = bytearray(); ftypes = bytearray()
    if layout == 'A':
        for ci in used:
            row = c[ci]
            syms = np.flatnonzero(row > 0)
            f = quantize_row(row, M)
            v = len(syms)
            while v >= 128:
                data.append((v & 127) | 128); ftypes.append(0); v >>= 7
            data.append(v); ftypes.append(0)
            prev_sym = -1
            for s in syms:
                data.append(int(s) - prev_sym - 1); ftypes.append(1)
                fv = int(f[s]); first = True
                while fv >= 128:
                    data.append((fv & 127) | 128); ftypes.append(2 if first else 3); first = False; fv >>= 7
                data.append(fv); ftypes.append(2 if first else 3)
                prev_sym = int(s)
    elif layout == 'B':
        # 12-byte presence bitmap (89 bits) + varint freqs for present symbols
        for ci in used:
            row = c[ci]
            syms = np.flatnonzero(row > 0)
            f = quantize_row(row, M)
            bm = bytearray(12)
            for s in syms:
                bm[int(s) >> 3] |= 1 << (int(s) & 7)
            for b in bm:
                data.append(b); ftypes.append(4)
            for s in syms:
                fv = int(f[s]); first = True
                while fv >= 128:
                    data.append((fv & 127) | 128); ftypes.append(2 if first else 3); first = False; fv >>= 7
                data.append(fv); ftypes.append(2 if first else 3)
    data = bytes(data); ft = np.frombuffer(bytes(ftypes), dtype=np.uint8)
    arr = np.frombuffer(data, dtype=np.uint8)
    def h0(a):
        bc = np.bincount(a, minlength=256).astype(np.float64); nz = bc > 0
        return float(-np.sum(bc[nz] * np.log2(bc[nz] / len(a))) / 8.0)
    z = len(zstd.ZstdCompressor(level=19).compress(data))
    # field-conditioned entropy
    hf = 0.0
    for t in np.unique(ft):
        a = arr[ft == t]
        hf += h0(a)
    # field + prev byte class conditioned
    # class of previous byte: 0..15, 16..63, 64..127, 128..255 (4 classes)
    cls = np.zeros(len(arr), dtype=np.uint8)
    if len(arr) > 1:
        p = arr[:-1]
        c = np.where(p < 16, 0, np.where(p < 64, 1, np.where(p < 128, 2, 3)))
        cls[1:] = c
    hfc = 0.0
    for t in np.unique(ft):
        for cc in range(4):
            a = arr[(ft == t) & (cls == cc)]
            if len(a): hfc += h0(a)
    print(f'layout {layout} M={M}: raw={len(data)/1024:.1f}KB h0={h0(arr)/1024:.1f}KB h_field={hf/1024:.1f}KB h_field_cls={hfc/1024:.1f}KB zstd={z/1024:.1f}KB', flush=True)

for name, ctx in [
    ('B+qrp4', (B * 4 + qrp4.astype(np.uint64))),
    ('B+prevbase+d2', ((B * 5 + prev_base.astype(np.uint64)) * 9 + d2.astype(np.uint64))),
]:
    print('===', name, flush=True)
    build_table(ctx, 2048, 'A')
    build_table(ctx, 2048, 'B')
    build_table(ctx, 4096, 'A')
print('done', time.time()-t0)
