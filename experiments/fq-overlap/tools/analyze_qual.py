import gzip, math, time, json, sys
import numpy as np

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
# quality alphabet: distinct values sorted
vals = np.unique(qual_raw)
K = len(vals)
qmap = np.zeros(256, dtype=np.uint8)
for i, v in enumerate(vals): qmap[v] = i
qual = qmap[qual_raw]
SENT = K
print(f'loaded N={N} K={K} vals={vals[:5]}..{vals[-5:]} in {time.time()-t0:.1f}s', flush=True)

# features
prev1 = np.full(N, SENT, dtype=np.uint32)
prev1[1:] = qual[:-1]
prev2 = np.full(N, SENT, dtype=np.uint32)
prev2[2:] = qual[:-2]
for s, l in zip(offsets, lengths):
    if l > 0: prev1[s] = SENT
    if l > 1: prev2[s+1] = SENT
    if l > 0: prev2[s] = SENT

base = seq.astype(np.uint32)
prev_base = np.full(N, 4, dtype=np.uint32)
prev_base[1:] = base[:-1]
for s, l in zip(offsets, lengths):
    if l > 0: prev_base[s] = 4

hp = np.empty(N, dtype=np.uint32)
qrun = np.empty(N, dtype=np.uint32)
posq = np.empty(N, dtype=np.uint32)
pos8 = np.empty(N, dtype=np.uint32)
near_end = np.empty(N, dtype=np.uint32)
for s, l in zip(offsets, lengths):
    b = seq[s:s+l]
    same = np.empty(l, dtype=bool); same[0] = False; same[1:] = b[1:] == b[:-1]
    idx = np.arange(l, dtype=np.int64)
    start = np.maximum.accumulate(np.where(~same, idx, 0))
    hp[s:s+l] = (idx - start + 1).astype(np.uint32)
    q = qual[s:s+l]
    qs = np.empty(l, dtype=bool); qs[0] = False; qs[1:] = q[1:] == q[:-1]
    qstart = np.maximum.accumulate(np.where(~qs, idx, 0))
    qrun[s:s+l] = (idx - qstart + 1).astype(np.uint32)
    posq[s:s+l] = ((idx * 4) // l).astype(np.uint32)
    pos8[s:s+l] = ((idx * 8) // l).astype(np.uint32)
    near_end[s:s+l] = ((l - 1 - idx) < 64).astype(np.uint32)

def bucket_hp(r):
    # r >= 1
    return np.select([r <= 1, r == 2, r == 3, r <= 5, r <= 9, r <= 19], [0, 1, 2, 3, 4, 5], 6).astype(np.uint32)

def bucket_qrun(r):
    return np.select([r <= 1, r == 2, r == 3, r <= 5, r <= 9], [0, 1, 2, 3, 4], 5).astype(np.uint32)

hp7 = bucket_hp(hp)
qrun6 = bucket_qrun(qrun)
# prev2 bucket: delta from prev1? or bucket of prev2 value
p2b4 = np.minimum(prev2, 3).astype(np.uint32)
# prev2 delta bucket relative to prev1
d2 = np.where(prev2 == SENT, 8, np.minimum(np.abs(prev2.astype(np.int64) - prev1.astype(np.int64)), 7)).astype(np.uint32)
print('features ready', time.time()-t0, flush=True)

# train/test mask: reads r % 5 == 0 are test
mask_test = np.zeros(N, dtype=bool)
for r, (s, l) in enumerate(zip(offsets, lengths)):
    if r % 5 == 0:
        mask_test[s:s+l] = True
N_test = int(mask_test.sum())
q_tr = qual[~mask_test].astype(np.int64)
q_te = qual[mask_test].astype(np.int64)
print(f'train={N-N_test} test={N_test}', flush=True)

def eval_ctx(name, ctx, A_q=K, do_tt=True):
    t = time.time()
    ctx = ctx.astype(np.uint64)
    key = ctx * np.uint64(A_q) + qual.astype(np.uint64)
    uk, cnt = np.unique(key, return_counts=True)
    del key
    ctx_u = uk // np.uint64(A_q)
    starts = np.flatnonzero(np.concatenate(([True], ctx_u[1:] != ctx_u[:-1])))
    n_ctx = np.add.reduceat(cnt, starts)
    sizes = np.diff(np.concatenate((starts, [len(uk)])))
    n_per_key = np.repeat(n_ctx, sizes)
    H = float(np.sum(cnt.astype(np.float64) * (np.log2(n_per_key.astype(np.float64)) - np.log2(cnt.astype(np.float64)))) / N)
    n_cells = len(uk); n_contexts = len(starts)
    mm = (n_cells - n_contexts) / (2.0 * N * LN2)
    # sparse table size estimate: per context: varint npres + per present sym: 1 byte delta + varint freq
    # approximate with 1 byte delta + 1-2 byte freq (freq <= 2048 -> 1-2 bytes)
    tbl_raw = 0
    # compute per-context present count distribution
    npres = sizes
    tbl_raw = int(np.sum(1 + npres * 2))  # rough: 1 byte npres + 2 bytes/sym
    # zstd compress a synthetic representation? skip; estimate via entropy of table bytes later
    res = {'H': H, 'H_mm': H + mm, 'contexts': int(n_contexts), 'cells': int(n_cells), 'tbl_est': tbl_raw}
    if do_tt:
        # heldout KT alpha=0.5 with backoff to order-1? Do simple plugin on train for test
        ctx_tr = ctx[~mask_test]; ctx_te = ctx[mask_test]
        key_tr = ctx_tr * np.uint64(A_q) + q_tr.astype(np.uint64)
        key_te = ctx_te * np.uint64(A_q) + q_te.astype(np.uint64)
        uk2, cnt2 = np.unique(key_tr, return_counts=True)
        idx = np.searchsorted(uk2, key_te)
        idxc = np.minimum(idx, len(uk2) - 1)
        hit = (idx < len(uk2)) & (uk2[idxc] == key_te)
        c_te = np.where(hit, cnt2[idxc], 0).astype(np.float64)
        del uk2, cnt2, key_tr, key_te, idx, idxc, hit
        # context totals on train
        uctx, ncnt = np.unique(ctx_tr, return_counts=True)
        idx2 = np.searchsorted(uctx, ctx_te)
        idx2c = np.minimum(idx2, len(uctx) - 1)
        hit2 = (idx2 < len(uctx)) & (uctx[idx2c] == ctx_te)
        n_te = np.where(hit2, ncnt[idx2c], 0).astype(np.float64)
        del uctx, ncnt, idx2, idx2c, hit2
        # backoff: order-0 train distribution
        c0 = np.bincount(q_tr, minlength=A_q).astype(np.float64)
        p0 = (c0 + 0.5) / (len(q_tr) + 0.5 * A_q)
        p = (c_te + 0.5 * p0[q_te]) / (n_te + 0.5)
        res['tt_bits'] = float(-np.mean(np.log2(p)))
        del p, c_te, n_te
    print(f'{name:42s} H={H:.5f} H_mm={H+mm:.5f} ctx={n_contexts:8d} cells={n_cells:9d} tbl_est={tbl_raw/1024:8.1f}KB' + (f' tt={res["tt_bits"]:.5f}' if do_tt else '') + f' ({time.time()-t:.1f}s)', flush=True)
    return res

out = {'N': N, 'K': K, 'N_test': N_test, 'variants': {}}
A = np.uint64(K + 1)
variants = [
    ('order-1', prev1),
    ('order-1+base', prev1 * 5 + base),
    ('order-1+hp7', prev1 * 7 + hp7),
    ('order-1+hp7+posq', (prev1 * 7 + hp7) * 4 + posq),
    ('order-1+hp7+pos8', (prev1 * 7 + hp7) * 8 + pos8),
    ('order-1+base+hp7', (prev1 * 5 + base) * 7 + hp7),
    ('order-1+base+hp7+posq', ((prev1 * 5 + base) * 7 + hp7) * 4 + posq),
    ('order-1+base+hp7+near_end', ((prev1 * 5 + base) * 7 + hp7) * 2 + near_end),
    ('order-1+base+prevbase', (prev1 * 5 + base) * 5 + prev_base),
    ('order-1+base+hp7+prevbase', ((prev1 * 5 + base) * 7 + hp7) * 5 + prev_base),
    ('order-1+base+hp7+qrun6', ((prev1 * 5 + base) * 7 + hp7) * 6 + qrun6),
    ('order-1+base+hp7+p2b4', ((prev1 * 5 + base) * 7 + hp7) * 4 + p2b4),
    ('order-1+base+hp7+d2', ((prev1 * 5 + base) * 7 + hp7) * 9 + d2),
    ('order-2', prev1 * A + prev2),
    ('order-2+base', (prev1 * A + prev2) * 5 + base),
    ('order-2+base+hp7', ((prev1 * A + prev2) * 5 + base) * 7 + hp7),
    ('order-2+base+hp3', ((prev1 * A + prev2) * 5 + base) * 3 + np.minimum(hp7, 2)),
]
for name, ctx in variants:
    out['variants'][name] = eval_ctx(name, ctx)
with open('/Users/Timothy/ontzip/experiments/fq-overlap/results/qual_models.json', 'w') as f:
    json.dump(out, f, indent=1)
print('done', time.time()-t0)
