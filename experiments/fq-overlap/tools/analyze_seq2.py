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

ctxs = {}
for k in [6,7,8,9,10]:
    ctxs[k] = build_ctx(k)
    print('ctx', k, time.time()-t0, flush=True)

def counts_for(k):
    nctx = 1 << (2*k)
    key = ctxs[k].astype(np.int64) * 4 + seq.astype(np.int64)
    c = np.bincount(key, minlength=nctx*4).reshape(nctx, 4).astype(np.float64)
    return c

counts = {}
for k in [6,7,8,9,10]:
    counts[k] = counts_for(k)
    print('counts', k, time.time()-t0, flush=True)

def quantize_rows(c, M):
    # c: (n,4) float counts; returns f (n,4) int64 summing to M, every symbol >= 1
    n = c.sum(axis=1)
    f = np.zeros_like(c, dtype=np.int64)
    nz = n > 0
    raw = c * M / np.maximum(n, 1)[:, None]
    f = np.floor(raw).astype(np.int64)
    f = np.where(nz[:, None] & (f < 1), 1, f)
    f = np.where(nz[:, None], f, 0)
    # ensure every symbol >= 1 for used contexts
    f = np.where(nz[:, None] & (f < 1), 1, f)
    s = f.sum(axis=1)
    diff = M - s
    # add diff to largest symbol for rows with diff > 0
    pos = diff > 0
    if pos.any():
        am = np.argmax(f[pos], axis=1)
        idx = np.flatnonzero(pos)
        f[idx, am] += diff[pos]
    # subtract for rows with diff < 0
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

def eval_hierarchy(M=1024, base_order=7, cost_bits_per_ctx=32.0, bitmap_factor=0.7, verbose=True):
    # base level: all contexts get a table
    c = counts[base_order]
    f = quantize_rows(c, M)
    p = f.astype(np.float64) / M
    # order base cost
    nz = c > 0
    base_bits = float(-np.sum(c[nz] * np.log2(p[nz])))
    eff = p.copy()
    total_bits = base_bits
    # table bytes: pack 3 freqs (10 bits each for M=1024) into 4 bytes per context
    def pack_tables(freqs):
        # freqs: (n,4) int64, sum M; pack f0,f1,f2 into 30 bits LE
        n = freqs.shape[0]
        v = freqs[:, 0] | (freqs[:, 1] << 10) | (freqs[:, 2] << 20)
        out = np.zeros((n, 4), dtype=np.uint8)
        out[:, 0] = v & 255
        out[:, 1] = (v >> 8) & 255
        out[:, 2] = (v >> 16) & 255
        out[:, 3] = (v >> 24) & 255
        return out.tobytes()
    tbl_bytes = bytearray(pack_tables(f))
    sel_counts = {}
    bitmap_bytes = 0
    for k in range(base_order + 1, 11):
        ck = counts[k]
        nk = ck.sum(axis=1)
        fk = quantize_rows(ck, M)
        pk = fk.astype(np.float64) / M
        nparent = 1 << (2*(k-1))
        pidx = np.arange(1 << (2*k)) & (nparent - 1)
        pp = eff[pidx]
        nz = ck > 0
        gain = np.where(nz, ck * (np.log2(pk) - np.log2(pp)), 0.0).sum(axis=1)
        sel = (gain > cost_bits_per_ctx) & (nk > 0)
        nsel = int(sel.sum())
        # bitmap
        bm = np.zeros((1 << (2*k) + 7) // 8, dtype=np.uint8)
        bits = sel.astype(np.uint8)
        bm[:len(bits)//8] = np.packbits(bits[:len(bits)//8*8].reshape(-1, 8), axis=1).ravel()
        # simpler: packbits full
        bm = np.packbits(sel.astype(np.uint8))
        bm_raw = len(bm)
        bm_z = len(zstd.ZstdCompressor(level=19).compress(bm.tobytes()))
        bitmap_bytes += bm_z
        # update eff
        eff_new = pp.copy()
        eff_new[sel] = pk[sel]
        eff = eff_new
        total_bits -= float(gain[sel].sum())
        sel_counts[k] = nsel
        if nsel > 0:
            tbl_bytes.extend(pack_tables(fk[sel]))
        if verbose:
            print(f'  order-{k}: selected={nsel} of {int((nk>0).sum())} used; gain={gain[sel].sum()/8:.0f}B; bitmap_raw={bm_raw}B zstd={bm_z}B', flush=True)
    raw_tbl = len(tbl_bytes)
    z_tbl = len(zstd.ZstdCompressor(level=19).compress(bytes(tbl_bytes))) if raw_tbl else 0
    arr = np.frombuffer(bytes(tbl_bytes), dtype=np.uint8) if raw_tbl else np.zeros(0, dtype=np.uint8)
    bc = np.bincount(arr, minlength=256).astype(np.float64) if len(arr) else np.zeros(256)
    nzb = bc > 0
    h0_tbl = float(-np.sum(bc[nzb] * np.log2(bc[nzb] / len(arr))) / 8.0) if len(arr) else 0.0
    data_bytes = total_bits / 8.0
    total_z = data_bytes + z_tbl + bitmap_bytes
    total_h0 = data_bytes + h0_tbl + bitmap_bytes
    print(f'M={M} base={base_order} cost={cost_bits_per_ctx}b: data={data_bytes/1e6:.3f}MB ({total_bits/N:.6f} b/base) tbl_raw={raw_tbl/1024:.1f}KB zstd={z_tbl/1024:.1f}KB h0={h0_tbl/1024:.1f}KB bm={bitmap_bytes/1024:.1f}KB total_z={total_z/1e6:.3f}MB total_h0={total_h0/1e6:.3f}MB sel={sel_counts}', flush=True)
    return total_z, total_h0, total_bits, sel_counts

print('=== hierarchy M=1024 base=7', flush=True)
eval_hierarchy(M=1024, base_order=7, cost_bits_per_ctx=32.0)
print('=== hierarchy M=1024 base=6', flush=True)
eval_hierarchy(M=1024, base_order=6, cost_bits_per_ctx=32.0)
print('=== hierarchy M=1024 base=7 cost=48', flush=True)
eval_hierarchy(M=1024, base_order=7, cost_bits_per_ctx=48.0)
print('=== hierarchy M=1024 base=7 cost=24', flush=True)
eval_hierarchy(M=1024, base_order=7, cost_bits_per_ctx=24.0)
print('done', time.time()-t0)
