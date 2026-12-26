import gzip, math, time, json
import numpy as np
import zstandard as zstd

FASTQ = '/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz'
t0 = time.time()
seqs, quals = [], []
with gzip.open(FASTQ, 'rb') as f:
    while True:
        h = f.readline()
        if not h: break
        s = f.readline().rstrip(b'\n')
        f.readline()
        q = f.readline().rstrip(b'\n')
        seqs.append(s); quals.append(q)
lengths = np.array([len(s) for s in seqs], dtype=np.int64)
offsets = np.zeros(len(seqs), dtype=np.int64)
offsets[1:] = np.cumsum(lengths[:-1])
N = int(lengths.sum())
seq_raw = np.frombuffer(b''.join(seqs), dtype=np.uint8)
qual_raw = np.frombuffer(b''.join(quals), dtype=np.uint8)
lut = np.zeros(256, dtype=np.uint8)
lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3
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
next_base = np.full(N, 4, dtype=np.uint32); next_base[:-1] = base[1:]
hp = np.empty(N, dtype=np.uint32)
qrun_prev = np.empty(N, dtype=np.uint32)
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
    prev_base[s] = 4; next_base[s+l-1] = 4
hp7 = np.select([hp <= 1, hp == 2, hp == 3, hp <= 5, hp <= 9, hp <= 19], [0,1,2,3,4,5], 6).astype(np.uint32)
qrp4 = np.select([qrun_prev <= 1, qrun_prev == 2, qrun_prev == 3, qrun_prev <= 5], [0,1,2,3], 4).astype(np.uint32)
d2 = np.where(prev2 == SENT, 8, np.minimum(np.abs(prev2.astype(np.int64) - prev1.astype(np.int64)), 7)).astype(np.uint32)
B = ((prev1 * 5 + base) * 7 + hp7).astype(np.uint64)
print('features ready', time.time()-t0, flush=True)

# parent B counts dense
nB = int(B.max()) + 1
cB = np.bincount((B * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64), minlength=nB*K).reshape(nB, K).astype(np.float64)
nBtot = cB.sum(axis=1)
pB = (cB + 0.5) / (nBtot[:, None] + 0.5*K)
print('parent counts ready', time.time()-t0, flush=True)

def quantize_row(row, M):
    tot = row.sum()
    nz = row > 0
    if tot == 0:
        return np.zeros(K, dtype=np.int64)
    f = row * M // tot
    f = np.where(nz & (f == 0), 1, f)
    f = np.where(nz, f, 0)
    s = int(f.sum())
    if s < M:
        # largest remainder
        rem = row * M - f * tot
        rem = np.where(nz, rem, -1)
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

def table_bytes_for_ctx(row, M):
    nz = row > 0
    syms = np.flatnonzero(nz)
    f = quantize_row(row, M)
    out = bytearray()
    v = len(syms)
    while v >= 128:
        out.append((v & 127) | 128); v >>= 7
    out.append(v)
    prev_sym = -1
    for s in syms:
        out.append(int(s) - prev_sym - 1)
        fv = int(f[s])
        while fv >= 128:
            out.append((fv & 127) | 128); fv >>= 7
        out.append(fv)
        prev_sym = int(s)
    return bytes(out), f

def analyze(name, C, parent_ctx, parent_p, M=2048):
    t = time.time()
    nC = int(C.max()) + 1
    key = (C * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64)
    cC = np.bincount(key, minlength=nC*K).reshape(nC, K).astype(np.float64)
    del key
    nCtot = cC.sum(axis=1)
    used = np.flatnonzero(nCtot > 0)
    pair = C * np.uint64(1 << 32) + parent_ctx
    up = np.unique(pair)
    del pair
    child_ids = (up >> np.uint64(32)).astype(np.int64)
    parent_ids = (up & np.uint64(0xFFFFFFFF)).astype(np.int64)
    p_of = np.zeros(nC, dtype=np.int64)
    p_of[child_ids] = parent_ids
    pp = parent_p[p_of]
    pc = (cC + 0.5) / (nCtot[:, None] + 0.5*K)
    nz = cC > 0
    gain = np.where(nz, cC * (np.log2(pc) - np.log2(pp)), 0.0).sum(axis=1)
    cand = used[gain[used] > 0]
    order = cand[np.argsort(-gain[cand])]
    maxn = min(len(order), 120000)
    order = order[:maxn]
    lens = np.zeros(len(order), dtype=np.int64)
    allb = bytearray()
    for idx, ci in enumerate(order):
        tb, f = table_bytes_for_ctx(cC[ci], M)
        lens[idx] = len(tb)
        allb.extend(tb)
    zc = len(zstd.ZstdCompressor(level=19).compress(bytes(allb))) if len(allb) else 0
    arr = np.frombuffer(bytes(allb), dtype=np.uint8) if len(allb) else np.zeros(0, dtype=np.uint8)
    bc = np.bincount(arr, minlength=256).astype(np.float64) if len(arr) else np.zeros(256)
    nzb = bc > 0
    h0 = float(-np.sum(bc[nzb] * np.log2(bc[nzb] / len(arr))) / 8.0) if len(arr) else 0.0
    ratio = (zc / len(allb)) if len(allb) else 0.6
    print(f'{name}: used={len(used)} cand={len(cand)} gain_total={gain[used].sum()/8:.0f}B tbl_raw={len(allb)/1024:.1f}KB zstd={zc/1024:.1f}KB h0={h0/1024:.1f}KB ({time.time()-t:.1f}s)', flush=True)
    res = {}
    g_order = gain[order]
    for cost_bits in [0, 16, 32, 48, 64, 96, 128, 192, 256, 384, 512]:
        sel = g_order > cost_bits
        nsel = int(sel.sum())
        raw = int(lens[sel].sum())
        comp = raw * ratio
        gain_b = float(g_order[sel].sum() / 8.0)
        net = gain_b - comp
        res[cost_bits] = (nsel, gain_b, raw, comp, net)
        print(f'   cost>{cost_bits:4d}b: sel={nsel:6d} gain={gain_b:9.0f}B raw={raw/1024:8.1f}KB comp~{comp/1024:8.1f}KB net={net/1024:8.1f}KB', flush=True)
    return gain, res

# child contexts and their parent context arrays
variants = [
    ('B+prevbase', B * 5 + prev_base.astype(np.uint64), B),
    ('B+nextbase', B * 5 + next_base.astype(np.uint64), B),
    ('B+qrp4', B * 4 + qrp4.astype(np.uint64), B),
    ('B+d2', B * 9 + d2.astype(np.uint64), B),
    ('B+prevbase+d2', (B * 5 + prev_base.astype(np.uint64)) * 9 + d2.astype(np.uint64), B * 5 + prev_base.astype(np.uint64)),
    ('B+prevbase+nextbase', (B * 5 + prev_base.astype(np.uint64)) * 5 + next_base.astype(np.uint64), B * 5 + prev_base.astype(np.uint64)),
    ('B+prevbase+qrp4', (B * 5 + prev_base.astype(np.uint64)) * 4 + qrp4.astype(np.uint64), B * 5 + prev_base.astype(np.uint64)),
]
out = {}
for name, C, P in variants:
    # parent distribution: if parent is B use pB; else compute parent counts
    if P is B:
        pp = pB
    else:
        nP = int(P.max()) + 1
        cP = np.bincount((P * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64), minlength=nP*K).reshape(nP, K).astype(np.float64)
        nPt = cP.sum(axis=1)
        pp = (cP + 0.5) / (nPt[:, None] + 0.5*K)
    g, r = analyze(name, C, P, pp, M=2048)
    out[name] = {str(k): v for k, v in r.items()}
with open('/Users/Timothy/ontzip/experiments/fq-overlap/results/qual_prune.json', 'w') as f:
    json.dump(out, f, indent=1)
print('done', time.time()-t0)
