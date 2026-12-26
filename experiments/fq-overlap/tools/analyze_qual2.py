import gzip, math, time, json
import numpy as np
import zstandard as zstd

FASTQ = '/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz'
LN2 = math.log(2.0)

def load_fastq(path=FASTQ):
    headers, seqs, quals = [], [], []
    with gzip.open(path, 'rb') as f:
        while True:
            h = f.readline()
            if not h: break
            s = f.readline().rstrip(b'\n')
            p = f.readline()
            q = f.readline().rstrip(b'\n')
            headers.append(h.rstrip(b'\n')); seqs.append(s); quals.append(q)
    return headers, seqs, quals

t0 = time.time()
headers, seqs, quals = load_fastq()
lengths = np.array([len(s) for s in seqs], dtype=np.int64)
offsets = np.zeros(len(seqs), dtype=np.int64)
offsets[1:] = np.cumsum(lengths[:-1])
N = int(lengths.sum())
seq_raw = np.frombuffer(b''.join(seqs), dtype=np.uint8)
qual_raw = np.frombuffer(b''.join(quals), dtype=np.uint8)
lut = np.zeros(256, dtype=np.uint8)
lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3
seq = lut[seq_raw]
vals = np.unique(qual_raw)
K = len(vals)
qmap = np.zeros(256, dtype=np.uint8)
for i, v in enumerate(vals): qmap[v] = i
qual = qmap[qual_raw]
SENT = K
print(f'loaded N={N} K={K} in {time.time()-t0:.1f}s', flush=True)

prev1 = np.full(N, SENT, dtype=np.uint32); prev1[1:] = qual[:-1]
prev2 = np.full(N, SENT, dtype=np.uint32); prev2[2:] = qual[:-2]
for s, l in zip(offsets, lengths):
    if l > 0: prev1[s] = SENT; prev2[s] = SENT
    if l > 1: prev2[s+1] = SENT
base = seq.astype(np.uint32)
prev_base = np.full(N, 4, dtype=np.uint32); prev_base[1:] = base[:-1]
next_base = np.full(N, 4, dtype=np.uint32); next_base[:-1] = base[1:]
hp = np.empty(N, dtype=np.uint32)
hp_next = np.empty(N, dtype=np.uint32)
qrun_prev = np.empty(N, dtype=np.uint32)
posq = np.empty(N, dtype=np.uint32)
near_end = np.empty(N, dtype=np.uint32)
for s, l in zip(offsets, lengths):
    b = seq[s:s+l]
    same = np.empty(l, dtype=bool); same[0] = False; same[1:] = b[1:] == b[:-1]
    idx = np.arange(l, dtype=np.int64)
    start = np.maximum.accumulate(np.where(~same, idx, 0))
    hp[s:s+l] = (idx - start + 1).astype(np.uint32)
    same_f = np.empty(l, dtype=bool); same_f[l-1] = False; same_f[:-1] = b[:-1] == b[1:]
    rev_idx = np.arange(l, dtype=np.int64)
    rev_start = np.maximum.accumulate(np.where(~same_f[::-1], rev_idx, 0))
    hp_next[s:s+l] = (rev_idx - rev_start + 1)[::-1].astype(np.uint32)
    q = qual[s:s+l]
    qs = np.empty(l, dtype=bool); qs[0] = False; qs[1:] = q[1:] == q[:-1]
    qstart = np.maximum.accumulate(np.where(~qs, idx, 0))
    qr = (idx - qstart + 1).astype(np.uint32)
    qrun_prev[s:s+l] = np.concatenate(([1], qr[:-1])).astype(np.uint32)
    posq[s:s+l] = ((idx * 4) // l).astype(np.uint32)
    near_end[s:s+l] = ((l - 1 - idx) < 64).astype(np.uint32)
    prev_base[s] = 4; next_base[s+l-1] = 4
hp7 = np.select([hp <= 1, hp == 2, hp == 3, hp <= 5, hp <= 9, hp <= 19], [0,1,2,3,4,5], 6).astype(np.uint32)
hpn7 = np.select([hp_next <= 1, hp_next == 2, hp_next == 3, hp_next <= 5, hp_next <= 9, hp_next <= 19], [0,1,2,3,4,5], 6).astype(np.uint32)
qrp4 = np.select([qrun_prev <= 1, qrun_prev == 2, qrun_prev == 3, qrun_prev <= 5], [0,1,2,3], 4).astype(np.uint32)
qrp6 = np.select([qrun_prev <= 1, qrun_prev == 2, qrun_prev == 3, qrun_prev <= 5, qrun_prev <= 9], [0,1,2,3,4], 5).astype(np.uint32)
d2 = np.where(prev2 == SENT, 8, np.minimum(np.abs(prev2.astype(np.int64) - prev1.astype(np.int64)), 7)).astype(np.uint32)
print('features ready', time.time()-t0, flush=True)

mask_test = np.zeros(N, dtype=bool)
for r, (s, l) in enumerate(zip(offsets, lengths)):
    if r % 5 == 0: mask_test[s:s+l] = True
q_tr = qual[~mask_test].astype(np.int64)
q_te = qual[mask_test].astype(np.int64)
c0 = np.bincount(q_tr, minlength=K).astype(np.float64)
p0 = (c0 + 0.5) / (len(q_tr) + 0.5 * K)

def quantize(counts_row, M):
    # counts_row: int64 array length K
    tot = int(counts_row.sum())
    f = np.zeros(K, dtype=np.int64)
    if tot == 0:
        base = M // K; rem = M % K
        f[:] = base; f[:rem] += 1
        return f
    nz = counts_row > 0
    raw = counts_row * M // tot
    raw = np.where(nz & (raw == 0), 1, raw)
    f = np.where(nz, raw, 0)
    s = int(f.sum())
    if s < M:
        f[int(np.argmax(f))] += M - s
    elif s > M:
        diff = s - M
        while diff > 0:
            b = int(np.argmax(f))
            if f[b] <= 1: break
            f[b] -= 1; diff -= 1
    return f

def eval_ctx(name, ctx, do_table=True, M=2048):
    t = time.time()
    ctx = ctx.astype(np.uint64)
    key = ctx * np.uint64(K) + qual.astype(np.uint64)
    uk, cnt = np.unique(key, return_counts=True)
    del key
    ctx_u = uk // np.uint64(K)
    starts = np.flatnonzero(np.concatenate(([True], ctx_u[1:] != ctx_u[:-1])))
    n_ctx = np.add.reduceat(cnt, starts)
    sizes = np.diff(np.concatenate((starts, [len(uk)])))
    n_per_key = np.repeat(n_ctx, sizes)
    H = float(np.sum(cnt.astype(np.float64) * (np.log2(n_per_key.astype(np.float64)) - np.log2(cnt.astype(np.float64)))) / N)
    n_cells = len(uk); n_contexts = len(starts)
    # quantization loss + table bytes
    quant_bits = 0.0
    tbl = bytearray()
    # iterate contexts
    pos = 0
    for ci in range(n_contexts):
        sz = int(sizes[ci])
        syms = (uk[pos:pos+sz] % np.uint64(K)).astype(np.int64)
        cs = cnt[pos:pos+sz].astype(np.int64)
        pos += sz
        row = np.zeros(K, dtype=np.int64)
        row[syms] = cs
        f = quantize(row, M)
        nz = row > 0
        # KL in bits: sum_s c_s * log2( (c_s/tot) / (f_s/M) )
        tot = float(row.sum())
        # vectorized KL
        p = row[nz].astype(np.float64) / tot
        q = f[nz].astype(np.float64) / M
        quant_bits += float(np.sum(row[nz].astype(np.float64) * np.log2(p / q)))
        if do_table:
            # sparse table encoding like fq-compete: varint npres, then per present sym: 1B delta + varint freq
            npres = int(nz.sum())
            v = npres
            while v >= 128:
                tbl.append((v & 127) | 128); v >>= 7
            tbl.append(v)
            prev_sym = -1
            for s in syms:
                d = int(s) - prev_sym - 1
                tbl.append(d)
                fv = int(f[s])
                while fv >= 128:
                    tbl.append((fv & 127) | 128); fv >>= 7
                tbl.append(fv)
                prev_sym = int(s)
    quant_loss = quant_bits / N
    tbl_raw = len(tbl)
    if do_table:
        cctx = zstd.ZstdCompressor(level=19)
        tbl_zstd = len(cctx.compress(bytes(tbl)))
        # order-0 entropy of table bytes
        arr = np.frombuffer(bytes(tbl), dtype=np.uint8)
        bc = np.bincount(arr, minlength=256).astype(np.float64)
        nz = bc > 0
        h0 = float(-np.sum(bc[nz] * np.log2(bc[nz] / len(arr))) / 8.0)
    else:
        tbl_zstd = 0; h0 = 0.0
    # train/test heldout
    ctx_tr = ctx[~mask_test]; ctx_te = ctx[mask_test]
    key_tr = ctx_tr * np.uint64(K) + q_tr.astype(np.uint64)
    key_te = ctx_te * np.uint64(K) + q_te.astype(np.uint64)
    uk2, cnt2 = np.unique(key_tr, return_counts=True)
    idx = np.searchsorted(uk2, key_te)
    idxc = np.minimum(idx, len(uk2) - 1)
    hit = (idx < len(uk2)) & (uk2[idxc] == key_te)
    c_te = np.where(hit, cnt2[idxc], 0).astype(np.float64)
    del uk2, cnt2, key_tr, key_te, idx, idxc, hit
    uctx, ncnt = np.unique(ctx_tr, return_counts=True)
    idx2 = np.searchsorted(uctx, ctx_te)
    idx2c = np.minimum(idx2, len(uctx) - 1)
    hit2 = (idx2 < len(uctx)) & (uctx[idx2c] == ctx_te)
    n_te = np.where(hit2, ncnt[idx2c], 0).astype(np.float64)
    del uctx, ncnt, idx2, idx2c, hit2
    p = (c_te + 0.5 * p0[q_te]) / (n_te + 0.5)
    tt = float(-np.mean(np.log2(p)))
    del p, c_te, n_te
    total_bytes = (H + quant_loss) * N / 8.0 + tbl_zstd
    res = {'H': H, 'quant_loss': quant_loss, 'contexts': int(n_contexts), 'cells': int(n_cells),
           'tbl_raw': tbl_raw, 'tbl_zstd': tbl_zstd, 'tbl_h0': h0, 'tt': tt,
           'total_bytes': total_bytes, 'data_bytes': H * N / 8.0}
    print(f'{name:44s} H={H:.5f} ql={quant_loss:.5f} tt={tt:.5f} ctx={n_contexts:7d} cells={n_cells:8d} tbl={tbl_raw/1024:7.1f}KB zstd={tbl_zstd/1024:7.1f}KB h0={h0/1024:7.1f}KB total={total_bytes/1e6:7.3f}MB ({time.time()-t:.1f}s)', flush=True)
    return res

out = {'N': N, 'K': K, 'variants': {}}
B = (prev1 * 5 + base) * 7 + hp7  # base context: order-1+base+hp7
variants = [
    ('order-1+base+hp7', B),
    ('order-1+base+hp7+prevbase', B * 5 + prev_base),
    ('order-1+base+hp7+nextbase', B * 5 + next_base),
    ('order-1+base+hp7+hpnext7', B * 7 + hpn7),
    ('order-1+base+hp7+qrp4', B * 4 + qrp4),
    ('order-1+base+hp7+qrp6', B * 6 + qrp6),
    ('order-1+base+hp7+prevbase+qrp4', (B * 5 + prev_base) * 4 + qrp4),
    ('order-1+base+hp7+prevbase+nextbase', (B * 5 + prev_base) * 5 + next_base),
    ('order-1+base+hp7+prevbase+hpnext7', (B * 5 + prev_base) * 7 + hpn7),
    ('order-1+base+hp7+d2', B * 9 + d2),
    ('order-1+base+hp7+prevbase+d2', (B * 5 + prev_base) * 9 + d2),
    ('order-1+base+hp7+prevbase+qrp4+nextbase', ((B * 5 + prev_base) * 4 + qrp4) * 5 + next_base),
    ('order-1+base+hp7+prevbase+qrp4+hpnext7', ((B * 5 + prev_base) * 4 + qrp4) * 7 + hpn7),
    ('order-1+base+hp7+prevbase+qrp4+posq', ((B * 5 + prev_base) * 4 + qrp4) * 4 + posq),
    ('order-2+base+hp7', ((prev1 * (K+1) + prev2) * 5 + base) * 7 + hp7),
]
for name, ctx in variants:
    out['variants'][name] = eval_ctx(name, ctx)
with open('/Users/Timothy/ontzip/experiments/fq-overlap/results/qual_models2.json', 'w') as f:
    json.dump(out, f, indent=1)
print('done', time.time()-t0)
