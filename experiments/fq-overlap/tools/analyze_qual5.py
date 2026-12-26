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
qrp4 = np.select([qrun_prev <= 1, qrun_prev == 2, qrun_prev == 3], [0,1,2], 3).astype(np.uint32)
d2 = np.where(prev2 == SENT, 8, np.minimum(np.abs(prev2.astype(np.int64) - prev1.astype(np.int64)), 7)).astype(np.uint32)
B2 = ((prev1 * 5 + base) * 7 + hp7).astype(np.uint64)
print('features', time.time()-t0, flush=True)

def greedy_quant(c, M):
    # c: (n, K) float counts for used rows only; returns f (n,K) int64 sum M
    n = c.sum(axis=1)
    nz = c > 0
    exact = c * M / n[:, None]
    f = np.rint(exact).astype(np.int64)
    f = np.where(nz, f, 0)
    f = np.where(nz & (f < 1), 1, f)
    diff = M - f.sum(axis=1)
    maxit = int(np.abs(diff).max()) if len(diff) else 0
    for _ in range(maxit):
        pos = diff > 0
        if pos.any():
            idx = np.flatnonzero(pos)
            fs = f[idx].astype(np.float64); cs = c[idx]
            benefit = np.where(cs > 0, cs * np.log2((fs + 1.0) / fs), -1.0)
            am = np.argmax(benefit, axis=1)
            f[idx, am] += 1; diff[idx] -= 1
        neg = diff < 0
        if neg.any():
            idx = np.flatnonzero(neg)
            fs = f[idx].astype(np.float64); cs = c[idx]
            cost = np.where((fs > 1) & (cs > 0), cs * np.log2(fs / (fs - 1.0)), 1e18)
            am = np.argmin(cost, axis=1)
            f[idx, am] -= 1; diff[idx] += 1
    return f

def table_stats(c, f):
    # layout A sparse table bytes; returns raw bytes, h0, h_field (4 field types)
    data = bytearray(); ft = bytearray()
    for i in range(c.shape[0]):
        row = c[i]
        syms = np.flatnonzero(row > 0)
        v = len(syms)
        while v >= 128:
            data.append((v & 127) | 128); ft.append(0); v >>= 7
        data.append(v); ft.append(0)
        prev_sym = -1
        for s in syms:
            data.append(int(s) - prev_sym - 1); ft.append(1)
            fv = int(f[i, s]); first = True
            while fv >= 128:
                data.append((fv & 127) | 128); ft.append(2 if first else 3); first = False; fv >>= 7
            data.append(fv); ft.append(2 if first else 3)
            prev_sym = int(s)
    data = bytes(data); ft = np.frombuffer(bytes(ft), dtype=np.uint8)
    arr = np.frombuffer(data, dtype=np.uint8)
    def h0(a):
        if len(a) == 0: return 0.0
        bc = np.bincount(a, minlength=256).astype(np.float64); nz = bc > 0
        return float(-np.sum(bc[nz] * np.log2(bc[nz] / len(a))) / 8.0)
    hf = 0.0
    for t in np.unique(ft):
        hf += h0(arr[ft == t])
    return len(data), h0(arr), hf

def eval_model(name, base_ctx, chain, M=4096, cost_bits=384.0, full=False):
    t = time.time()
    nB = int(base_ctx.max()) + 1
    cB = np.bincount((base_ctx * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64), minlength=nB*K).reshape(nB, K).astype(np.float64)
    usedB = np.flatnonzero(cB.sum(axis=1) > 0)
    fB = greedy_quant(cB[usedB], M)
    pB = np.zeros((nB, K), dtype=np.float64)
    pB[usedB] = fB.astype(np.float64) / M
    nz = cB > 0
    data_bits = float(-np.sum(cB[nz] * np.log2(pB[nz])))
    eff = pB.copy()
    tbl_raw, tbl_h0, tbl_hf = table_stats(cB[usedB], fB)
    bm_raw = 0; bm_h0 = 0.0
    sel_info = []
    cur_ctx = base_ctx
    for (feat, nvals, label) in chain:
        C = cur_ctx * np.uint64(nvals) + feat.astype(np.uint64)
        nC = int(C.max()) + 1
        cC = np.bincount((C * np.uint64(K) + qual.astype(np.uint64)).astype(np.int64), minlength=nC*K).reshape(nC, K).astype(np.float64)
        usedC = np.flatnonzero(cC.sum(axis=1) > 0)
        fC = greedy_quant(cC[usedC], M)
        pC = np.zeros((nC, K), dtype=np.float64)
        pC[usedC] = fC.astype(np.float64) / M
        pidx = np.arange(nC) // nvals
        pp = eff[pidx]
        nz = cC > 0
        # gain computed only for used contexts
        gain = np.zeros(nC, dtype=np.float64)
        g = np.where(nz[usedC], cC[usedC] * (np.log2(pC[usedC]) - np.log2(pp[usedC])), 0.0).sum(axis=1)
        gain[usedC] = g
        if full:
            sel = np.zeros(nC, dtype=bool); sel[usedC] = True
        else:
            sel = (gain > cost_bits) & (cC.sum(axis=1) > 0)
        nsel = int(sel.sum())
        bm = np.packbits(sel.astype(np.uint8))
        bm_raw += len(bm)
        arr = np.frombuffer(bm.tobytes(), dtype=np.uint8)
        bc = np.bincount(arr, minlength=256).astype(np.float64); nzb = bc > 0
        bm_h0 += float(-np.sum(bc[nzb] * np.log2(bc[nzb] / len(arr))) / 8.0)
        eff_new = pp.copy()
        eff_new[sel] = pC[sel]
        eff = eff_new
        data_bits -= float(gain[sel].sum())
        if nsel > 0:
            sel_used = np.flatnonzero(sel)
            # map to index in usedC
            pos = np.searchsorted(usedC, sel_used)
            tr, th0, thf = table_stats(cC[sel_used], fC[pos])
            tbl_raw += tr; tbl_h0 += th0; tbl_hf += thf
        sel_info.append((label, nsel, float(gain[sel].sum()/8.0)))
        cur_ctx = C
    data_bytes = data_bits / 8.0
    total_hf = data_bytes + tbl_hf + bm_h0 + 2048  # +2KB rANS coder table
    total_h0 = data_bytes + tbl_h0 + bm_h0 + 2048
    print(f'{name} M={M} cost={cost_bits} full={full}: data={data_bytes/1e6:.3f}MB ({data_bits/N:.5f} b/q) tbl_raw={tbl_raw/1024:.1f}KB h0={tbl_h0/1024:.1f}KB hf={tbl_hf/1024:.1f}KB bm={bm_raw/1024:.1f}KB bmh0={bm_h0/1024:.1f}KB total_hf={total_hf/1e6:.3f}MB total_h0={total_h0/1e6:.3f}MB sel={sel_info} ({time.time()-t:.1f}s)', flush=True)
    return total_hf

# full-table models
eval_model('B2+prevbase+d2', B2, [(prev_base, 5, 'prevbase'), (d2, 9, 'd2')], M=2048, full=True)
eval_model('B2+prevbase+d2', B2, [(prev_base, 5, 'prevbase'), (d2, 9, 'd2')], M=4096, full=True)
for M in [2048, 4096]:
    for cost in [256.0, 384.0, 512.0]:
        eval_model('B2->d2->prevbase->qrp4', B2, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (qrp4, 4, 'qrp4')], M=M, cost_bits=cost)
        eval_model('B2->d2->prevbase->nextbase', B2, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (next_base, 5, 'nextbase')], M=M, cost_bits=cost)
        eval_model('B2->d2->prevbase->qrp4->nextbase', B2, [(d2, 9, 'd2'), (prev_base, 5, 'prevbase'), (qrp4, 4, 'qrp4'), (next_base, 5, 'nextbase')], M=M, cost_bits=cost)
print('done', time.time()-t0)
