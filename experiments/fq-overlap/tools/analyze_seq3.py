import gzip, math, time, json
import numpy as np
import zstandard as zstd

FASTQ = '/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz'
t0 = time.time()
seqs = []
with gzip.open(FASTQ, 'rb') as f:
    while True:
        h = f.readline()
        if not h: break
        s = f.readline().rstrip(b'\n')
        f.readline(); f.readline()
        seqs.append(s)
lengths = np.array([len(s) for s in seqs], dtype=np.int64)
N = int(lengths.sum())
raw = np.frombuffer(b''.join(seqs), dtype=np.uint8)
lut = np.zeros(256, dtype=np.uint8)
lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3
seq = lut[raw].astype(np.uint32)
print('loaded', N, time.time()-t0, flush=True)

def build_ctx(k):
    ctx = np.zeros(N, dtype=np.uint32)
    off = 0
    for L in lengths:
        s = seq[off:off+L]
        v = np.zeros(L, dtype=np.uint32)
        for j in range(1, k+1):
            if j < L:
                v[j:] |= s[:-j] << (2*(j-1))
        ctx[off:off+L] = v
        off += L
    return ctx

MAXK = 11
ctxs = {}
for k in [7,8,9,10,11]:
    ctxs[k] = build_ctx(k)
    print('ctx', k, time.time()-t0, flush=True)
counts = {}
for k in [7,8,9,10,11]:
    nctx = 1 << (2*k)
    key = ctxs[k].astype(np.int64) * 4 + seq.astype(np.int64)
    counts[k] = np.bincount(key, minlength=nctx*4).reshape(nctx, 4).astype(np.float64)
    print('counts', k, time.time()-t0, flush=True)

def quantize_rows(c, M):
    n = c.sum(axis=1)
    nz = n > 0
    exact = c * M / np.maximum(n, 1)[:, None]
    f = np.rint(exact).astype(np.int64)
    f = np.where(nz[:, None], f, 0)
    f = np.where(nz[:, None] & (f < 1), 1, f)
    diff = M - f.sum(axis=1)
    maxit = int(np.abs(diff).max())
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

def pack_tables(freqs, M):
    n = freqs.shape[0]
    if M == 256:
        v = freqs[:, 0] | (freqs[:, 1] << 8) | (freqs[:, 2] << 16)
        out = np.zeros((n, 3), dtype=np.uint8)
        out[:, 0] = v & 255; out[:, 1] = (v >> 8) & 255; out[:, 2] = (v >> 16) & 255
        return out.tobytes()
    if M == 512:
        v = freqs[:, 0] | (freqs[:, 1] << 9) | (freqs[:, 2] << 18)
        out = np.zeros((n, 4), dtype=np.uint8)
        out[:, 0] = v & 255; out[:, 1] = (v >> 8) & 255; out[:, 2] = (v >> 16) & 255; out[:, 3] = (v >> 24) & 255
        return out.tobytes()
    if M == 1024:
        v = freqs[:, 0] | (freqs[:, 1] << 10) | (freqs[:, 2] << 20)
        out = np.zeros((n, 4), dtype=np.uint8)
        out[:, 0] = v & 255; out[:, 1] = (v >> 8) & 255; out[:, 2] = (v >> 16) & 255; out[:, 3] = (v >> 24) & 255
        return out.tobytes()
    if M == 2048:
        v = freqs[:, 0] | (freqs[:, 1] << 11) | (freqs[:, 2] << 22)
        out = np.zeros((n, 5), dtype=np.uint8)
        for j in range(5):
            out[:, j] = (v >> (8*j)) & 255
        return out.tobytes()
    raise ValueError(M)

def h0_bytes(b):
    if not b: return 0.0
    arr = np.frombuffer(b, dtype=np.uint8)
    bc = np.bincount(arr, minlength=256).astype(np.float64); nz = bc > 0
    return float(-np.sum(bc[nz] * np.log2(bc[nz] / len(arr))) / 8.0)

def eval_hierarchy(M, base_order, max_order, cost_bits):
    c = counts[base_order]
    f = quantize_rows(c, M)
    p = f.astype(np.float64) / M
    nz = c > 0
    total_bits = float(-np.sum(c[nz] * np.log2(p[nz])))
    eff = p.copy()
    tbl = bytearray(pack_tables(f, M))
    bm_all = bytearray()
    sel_counts = {}
    for k in range(base_order + 1, max_order + 1):
        ck = counts[k]
        nk = ck.sum(axis=1)
        fk = quantize_rows(ck, M)
        pk = fk.astype(np.float64) / M
        nparent = 1 << (2*(k-1))
        pidx = np.arange(1 << (2*k)) & (nparent - 1)
        pp = eff[pidx]
        nz = ck > 0
        gain = np.where(nz, ck * (np.log2(pk) - np.log2(pp)), 0.0).sum(axis=1)
        sel = (gain > cost_bits) & (nk > 0)
        nsel = int(sel.sum())
        bm = np.packbits(sel.astype(np.uint8))
        bm_all.extend(bm.tobytes())
        eff_new = pp.copy()
        eff_new[sel] = pk[sel]
        eff = eff_new
        total_bits -= float(gain[sel].sum())
        sel_counts[k] = nsel
        if nsel > 0:
            tbl.extend(pack_tables(fk[sel], M))
    tbl = bytes(tbl); bm = bytes(bm_all)
    tbl_h0 = h0_bytes(tbl)
    bm_h0 = h0_bytes(bm)
    data_bytes = total_bits / 8.0
    total = data_bytes + tbl_h0 + bm_h0
    print(f'M={M} base={base_order} max={max_order} cost={cost_bits}: data={data_bytes/1e6:.3f}MB ({total_bits/N:.6f} b/base) tbl_raw={len(tbl)/1024:.1f}KB tbl_h0={tbl_h0/1024:.1f}KB bm_raw={len(bm)/1024:.1f}KB bm_h0={bm_h0/1024:.1f}KB total={total/1e6:.3f}MB sel={sel_counts}', flush=True)
    return total

for M in [256, 512, 1024, 2048]:
    for cost in [32.0, 48.0, 64.0]:
        eval_hierarchy(M, 7, 10, cost)
print('=== order 11', flush=True)
for M in [512, 1024]:
    for cost in [32.0, 48.0, 64.0]:
        eval_hierarchy(M, 7, 11, cost)
print('done', time.time()-t0)
