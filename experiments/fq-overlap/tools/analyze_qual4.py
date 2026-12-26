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
next_base = np.full(N, 4, dtype=np.uint32); next_base[:-1] = base[1:]
hp = np.empty(N, dtype=np.uint32); hp_next = np.empty(N, dtype=np.uint32); qrun_prev = np.empty(N, dtype=np.uint32)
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
    prev_base[s] = 4; next_base[s+l-1] = 4
hp7 = np.select([hp <= 1, hp == 2, hp == 3, hp <= 5, hp <= 9, hp <= 19], [0,1,2,3,4,5], 6).astype(np.uint32)
hpn7 = np.select([hp_next <= 1, hp_next == 2, hp_next == 3, hp_next <= 5, hp_next <= 9, hp_next <= 19], [0,1,2,3,4,5], 6).astype(np.uint32)
qrp4 = np.select([qrun_prev <= 1, qrun_prev == 2, qrun_prev == 3, qrun_prev <= 5], [0,1,2,3], 4).astype(np.uint32)
d2 = np.where(prev2 == SENT, 8, np.minimum(np.abs(prev2.astype(np.int64) - prev1.astype(np.int64)), 7)).astype(np.uint32)
B1 = (prev1 * 5 + base).astype(np.uint64)
B2 = ((prev1 * 5 + base) * 7 + hp7).astype(np.uint64)
B3 = ((prev1 * 5 + base) * 3 + np.minimum(hp7, 2)).astype(np.uint64)
print('features', time.time()-t0, flush=True)

def quantize_rows(c, M):
    n = c.sum(axis=1)
    nz = n > 0
    f = np.floor(c * M / np.maximum(n, 1)[:, None]).astype(np.int64)
    f = np.where(nz[:, None] & (f < 1), 1, f)
    f = np.where(nz[:, None], f, 0)
    s = f.sum(axis=1)
    diff = M - s
    pos = diff > 0
    if pos.any():
        idx = np.flatnonzero(pos)
        am = np.argmax(f[idx], axis=1)
        f[idx, am] += diff[idx]
    neg = diff < 0
    while neg.any():
        idx = np.flatnonzero(neg)
        am = np.argmax(f[idx], axis=1)
        can = f[idx, am] > 1
        if not can.any(): break
        idx = idx[can]; am = am[can]
        f[idx, am] -= 1
        neg = np.zeros(len(diff), dtype=bool)
        neg[idx] = (f[idx].sum(axis=1) > M)
    return f

def table_bytes_sparse(c, f):
    # c, f: (n, K) for selected contexts; build sparse table bytes
    out = bytearray()
    for i in range(c.shape[0]):
        row = c[i]
        syms = np.flatnonzero(row > 0)
        v = len(syms)
        while v >= 128:
            out.append((v & 127) | 128); v >>= 7
        out.append(v)
        prev_sym = -1
        for s in syms:
            out.append(int(s) - prev_sym - 1)
            fv = int(f[i, s])
            while fv >= 128:
                out.append((fv & 127) | 128); fv >>= 7
            out.append(fv)
            prev_sym = int(s)
    return bytes(out)

def h0_bytes(b):
    if not b: return 0.0
    arr = np.frombuffer(b, dtype=np.uint8)
    bc = np.bincount(arr, minlength=256).astype(np.float64)
    nz = bc > 0
    return float(-np.sum(bc[nz] * np.log2(bc[nz] / len(arr))) / 8.0)

def run_hierarchy(name, base_ctx, chain, M=2048, cost_bits=384.0, verbose=True):
    # chain: list of (feature_array, nvals, label)
    t = time.time()
    nB = int(base_ctx.max()) + 1
    cB = np.bincount((base_ctx * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64), minlength=nB*K).reshape(nB, K).astype(np.float64)
    fB = quantize_rows(cB, M)
    pB = fB.astype(np.float64) / M
    nz = cB > 0
    data_bits = float(-np.sum(cB[nz] * np.log2(pB[nz])))
    eff = pB.copy()
    all_tbl = bytearray(table_bytes_sparse(cB, fB))
    all_bm = bytearray()
    sel_info = []
    cur_ctx = base_ctx
    cur_n = nB
    for (feat, nvals, label) in chain:
        C = cur_ctx * np.uint64(nvals) + feat.astype(np.uint64)
        nC = int(C.max()) + 1
        cC = np.bincount((C * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64), minlength=nC*K).reshape(nC, K).astype(np.float64)
        fC = quantize_rows(cC, M)
        pC = fC.astype(np.float64) / M
        # parent effective distribution: parent context = C // nvals = cur_ctx
        pidx = np.arange(nC) // nvals
        pp = eff[pidx]
        nz = cC > 0
        gain = np.where(nz, cC * (np.log2(pC) - np.log2(pp)), 0.0).sum(axis=1)
        sel = (gain > cost_bits) & (cC.sum(axis=1) > 0)
        nsel = int(sel.sum())
        # bitmap
        bm = np.packbits(sel.astype(np.uint8))
        all_bm.extend(bm.tobytes())
        # update eff
        eff_new = pp.copy()
        eff_new[sel] = pC[sel]
        eff = eff_new
        data_bits -= float(gain[sel].sum())
        if nsel > 0:
            all_tbl.extend(table_bytes_sparse(cC[sel], fC[sel]))
        sel_info.append((label, nsel, float(gain[sel].sum()/8.0)))
        if verbose:
            print(f'  {name} level {label}: sel={nsel} of {int((cC.sum(axis=1)>0).sum())} gain={gain[sel].sum()/8:.0f}B', flush=True)
        cur_ctx = C
        cur_n = nC
    tbl = bytes(all_tbl)
    bm = bytes(all_bm)
    tbl_z = len(zstd.ZstdCompressor(level=19).compress(tbl)) if tbl else 0
    bm_z = len(zstd.ZstdCompressor(level=19).compress(bm)) if bm else 0
    tbl_h0 = h0_bytes(tbl)
    bm_h0 = h0_bytes(bm)
    data_bytes = data_bits / 8.0
    total_z = data_bytes + tbl_z + bm_z
    total_h0 = data_bytes + tbl_h0 + bm_h0
    print(f'{name} M={M} cost={cost_bits}: data={data_bytes/1e6:.3f}MB ({data_bits/N:.5f} b/q) tbl_raw={len(tbl)/1024:.1f}KB zstd={tbl_z/1024:.1f}KB h0={tbl_h0/1024:.1f}KB bm={len(bm)/1024:.1f}KB bmz={bm_z/1024:.1f}KB total_z={total_z/1e6:.3f}MB total_h0={total_h0/1e6:.3f}MB ({time.time()-t:.1f}s)', flush=True)
    return total_z, total_h0, sel_info

chains = [
    ('B2->d2->prevbase->qrp4', B2, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (qrp4, 4, 'qrp4')]),
    ('B2->d2->qrp4->prevbase', B2, [(d2, 9, 'd2'), (qrp4, 4, 'qrp4'), (prev_base, 5, 'prevbase')]),
    ('B2->qrp4->d2->prevbase', B2, [(qrp4, 4, 'qrp4'), (d2, 9, 'd2'), (prev_base, 5, 'prevbase')]),
    ('B2->d2->prevbase->qrp4->nextbase', B2, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (qrp4, 4, 'qrp4'), (next_base, 5, 'nextbase')]),
    ('B2->d2->prevbase->qrp4->hpnext7', B2, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (qrp4, 4, 'qrp4'), (hpn7, 7, 'hpnext7')]),
    ('B1->d2->prevbase->qrp4->hp7', B1, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (qrp4, 4, 'qrp4'), (hp7, 7, 'hp7')]),
    ('B3->d2->prevbase->qrp4', B3, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (qrp4, 4, 'qrp4')]),
]
for name, base_ctx, chain in chains:
    for cost in [256.0, 384.0, 512.0]:
        run_hierarchy(name, base_ctx, chain, M=2048, cost_bits=cost)
print('done', time.time()-t0)
