import gzip, math, time, json
import numpy as np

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
seq = lut[raw]
print('loaded', N, time.time()-t0, flush=True)

# build contexts per read with reset: ctx = 0 for first k bases, then rolling
def build_ctx(k):
    ctx = np.zeros(N, dtype=np.uint32)
    mask = (1 << (2*k)) - 1
    off = 0
    for L in lengths:
        s = seq[off:off+L]
        c = np.zeros(L, dtype=np.uint32)
        v = 0
        for i in range(L):
            if i >= k:
                c[i] = v
            v = ((v << 2) | int(s[i])) & mask
        ctx[off:off+L] = c
        off += L
    return ctx

# faster: vectorized rolling context using shifts
def build_ctx_fast(k):
    ctx = np.zeros(N, dtype=np.uint32)
    off = 0
    for L in lengths:
        s = seq[off:off+L].astype(np.uint32)
        c = np.zeros(L, dtype=np.uint32)
        v = np.zeros(L, dtype=np.uint32)
        for j in range(1, k+1):
            # base at i-j contributes at position (j-1) from low bits
            sh = 2*(j-1)
            if j < L:
                v[j:] |= s[:-j] << sh
        c[k:] = v[k:]
        ctx[off:off+L] = c
        off += L
    return ctx

ctx8 = build_ctx_fast(8)
ctx9 = build_ctx_fast(9)
ctx10 = build_ctx_fast(10)
print('ctx built', time.time()-t0, flush=True)
sym = seq.astype(np.uint32)

def counts_for(ctx, nctx):
    key = ctx.astype(np.int64) * 4 + sym.astype(np.int64)
    c = np.bincount(key, minlength=nctx*4).reshape(nctx, 4).astype(np.float64)
    return c

def entropy(c, alpha=0.5):
    n = c.sum(axis=1)
    p = (c + alpha) / (n[:, None] + 4*alpha)
    nz = c > 0
    bits = -np.sum(c[nz] * np.log2(p[nz]))
    return bits, n

c8 = counts_for(ctx8, 65536)
c9 = counts_for(ctx9, 262144)
c10 = counts_for(ctx10, 1048576)
print('counts built', time.time()-t0, flush=True)
for name, c in [('order-8', c8), ('order-9', c9), ('order-10', c10)]:
    bits, n = entropy(c)
    used = int((n > 0).sum())
    print(f'{name}: H={bits/N:.6f} bits/base bytes={bits/8:.0f} used_ctx={used} cells={int((c>0).sum())}', flush=True)

# pruning analysis: child order-k vs parent order-(k-1)
def prune_analysis(c_child, c_parent, name, table_bytes_per_ctx=4.0, bitmap_bits=0):
    # parent counts: sum children by parent index = child & (nparent-1)
    nparent = c_parent.shape[0]
    nchild = c_child.shape[0]
    # verify parent counts match
    # compute parent distribution from c_parent (which is counts of order-(k-1) contexts)
    np_ = c_parent.sum(axis=1)
    pp = (c_parent + 0.5) / (np_[:, None] + 2.0)
    nc = c_child.sum(axis=1)
    pc = (c_child + 0.5) / (nc[:, None] + 2.0)
    # parent index for each child: child context low bits = parent context
    # context encoding: most recent base in low 2 bits; order-k ctx = (older << 2) | recent...
    # Actually build_ctx_fast: v = sum_{j=1..k} s[i-j] << 2*(j-1), so low 2 bits = s[i-1] (most recent),
    # high bits = older. Parent order-(k-1) = child & ((1<<(2*(k-1)))-1).
    pmask = nparent - 1
    pidx = np.arange(nchild) & pmask
    pp_child = pp[pidx]
    nz = c_child > 0
    gain = np.zeros(nchild)
    # gain = sum_s c * log2(pp / pc)
    g = np.where(nz, c_child * (np.log2(pc) - np.log2(pp_child)), 0.0).sum(axis=1)
    # cost in bits: table bytes * 8 (raw) or compressed estimate; plus bitmap
    cost_bits = table_bytes_per_ctx * 8.0
    sel = (g > cost_bits) & (nc > 0)
    total_gain = float(g[sel].sum())
    total_cost = float(sel.sum() * cost_bits + bitmap_bits)
    net = total_gain - total_cost
    print(f'{name}: selected={int(sel.sum())} of {int((nc>0).sum())} used; gain={total_gain/8:.0f}B cost={total_cost/8:.0f}B net={net/8:.0f}B (raw table {table_bytes_per_ctx}B/ctx)', flush=True)
    # also report for thresholds
    for thr in [16, 32, 64, 128, 256, 512, 1024, 2048]:
        s2 = (g > thr) & (nc > 0)
        net2 = float(g[s2].sum()) - float(s2.sum() * cost_bits + bitmap_bits)
        print(f'   thr={thr:5d}: selected={int(s2.sum()):7d} gain={float(g[s2].sum())/8:9.0f}B cost={float(s2.sum()*cost_bits+bitmap_bits)/8:9.0f}B net={net2/8:9.0f}B', flush=True)
    return g

g9 = prune_analysis(c9, c8, 'order-9 vs order-8', table_bytes_per_ctx=4.0, bitmap_bits=262144)
g10 = prune_analysis(c10, c9, 'order-10 vs order-9', table_bytes_per_ctx=4.0, bitmap_bits=1048576)
# order-10 vs order-8 directly (skip order-9)
print('done', time.time()-t0)
