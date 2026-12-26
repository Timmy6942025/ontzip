import subprocess, numpy as np, zstandard as zstd, time
FASTQ = "/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz"
p = subprocess.Popen(["gzip", "-dc", FASTQ], stdout=subprocess.PIPE, bufsize=1<<20)
data = p.stdout.read(); p.wait()
lines = data.split(b"\n")
if lines and lines[-1] == b"": lines.pop()
n = len(lines)//4
seqs = [lines[4*i+1] for i in range(n)]
bmap = np.zeros(256, dtype=np.int32)
bmap[ord('A')]=0; bmap[ord('C')]=1; bmap[ord('G')]=2; bmap[ord('T')]=3
sr = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
def quantize(counts, M=4096):
    c = counts.astype(np.float64); tot = c.sum(axis=1)
    f = np.zeros_like(counts, dtype=np.int64); used = tot > 0
    cu = c[used]; tu = tot[used]
    fu = np.floor(cu * M / tu[:, None]).astype(np.int64)
    present = cu > 0
    fu = np.where(present & (fu < 1), 1, fu)
    diff = M - fu.sum(axis=1)
    argmax = np.argmax(fu, axis=1); rows = np.arange(fu.shape[0])
    fu[rows, argmax] += diff
    f[used] = fu
    return f.astype(np.uint16)
def o0(b):
    a = np.frombuffer(b, dtype=np.uint8); c = np.bincount(a, minlength=256).astype(np.float64)
    nz = c[c>0]; return float((nz*np.log2(c.sum()/nz)).sum())/8
for order in [7, 8]:
    nctx = 4**order
    counts = np.zeros(nctx*4, dtype=np.int64)
    for i in range(n):
        b = sr[i]; L = len(b)
        if L < order: continue
        ctx = np.zeros(L, dtype=np.int64)
        for j in range(1, order+1):
            prev = np.zeros(L, dtype=np.int64)
            prev[j:] = b[:-j]
            ctx = ctx*4 + prev
        # only positions >= order
        counts += np.bincount(ctx[order:]*4 + b[order:], minlength=nctx*4)
    counts = counts.reshape(nctx, 4)
    freqs = quantize(counts, 4096)
    used = freqs.sum(axis=1) > 0
    print(f"order-{order}: used={used.sum()}")
    # dense3 u16
    d3 = freqs[:, :3].astype('<u2').tobytes()
    print(f"  dense3 u16 raw={len(d3)/1e3:.1f}KB o0={o0(d3)/1e3:.1f}KB zstd={len(zstd.ZstdCompressor(level=19).compress(d3))/1e3:.1f}KB")
    # 12-bit packed 3 freqs per ctx
    pk = bytearray()
    for ctx in range(nctx):
        if not used[ctx]: continue
        f0,f1,f2 = int(freqs[ctx,0]), int(freqs[ctx,1]), int(freqs[ctx,2])
        v = f0 | (f1 << 12) | (f2 << 24)  # 36 bits
        pk += v.to_bytes(5, 'little')  # 40 bits
    pk = bytes(pk)
    print(f"  packed5 raw={len(pk)/1e3:.1f}KB o0={o0(pk)/1e3:.1f}KB zstd={len(zstd.ZstdCompressor(level=19).compress(pk))/1e3:.1f}KB")
    # delta from parent ctx>>2, zigzag varint of 3 freqs
    out = bytearray()
    for ctx in range(nctx):
        if not used[ctx]: continue
        par = freqs[ctx >> 2]
        for s in range(3):
            d = int(freqs[ctx,s]) - int(par[s])
            z = (d << 1) ^ (d >> 63) if d < 0 else (d << 1)
            while z >= 128:
                out.append((z & 0x7f) | 0x80); z >>= 7
            out.append(z)
    out = bytes(out)
    print(f"  delta-varint raw={len(out)/1e3:.1f}KB o0={o0(out)/1e3:.1f}KB zstd={len(zstd.ZstdCompressor(level=19).compress(out))/1e3:.1f}KB")
    # sparse: ctx delta varint + 4 freqs varint
    out = bytearray(); prev = 0
    for ctx in np.nonzero(used)[0]:
        d = int(ctx)-prev; prev=int(ctx)
        while d >= 128: out.append((d&0x7f)|0x80); d >>= 7
        out.append(d)
        for s in range(3):
            v = int(freqs[ctx,s])
            while v >= 128: out.append((v&0x7f)|0x80); v >>= 7
            out.append(v)
    out = bytes(out)
    print(f"  sparse raw={len(out)/1e3:.1f}KB o0={o0(out)/1e3:.1f}KB zstd={len(zstd.ZstdCompressor(level=19).compress(out))/1e3:.1f}KB")
