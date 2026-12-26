import subprocess, numpy as np, math
FASTQ = "/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz"
p = subprocess.Popen(["gzip", "-dc", FASTQ], stdout=subprocess.PIPE, bufsize=1<<20)
data = p.stdout.read(); p.wait()
lines = data.split(b"\n")
if lines and lines[-1] == b"": lines.pop()
n = len(lines)//4
seqs = [lines[4*i+1] for i in range(n)]
quals = [lines[4*i+3] for i in range(n)]
def runlen_vec(a):
    L = len(a)
    if L == 0: return np.zeros(0, dtype=np.int32)
    idx = np.arange(L, dtype=np.int32)
    b = np.empty(L, dtype=bool); b[0] = True; b[1:] = a[1:] != a[:-1]
    starts = np.where(b, idx, 0)
    start = np.maximum.accumulate(starts)
    return idx - start + 1
def hp_bucket(run):
    b = np.zeros_like(run)
    for k, e in enumerate([1,2,3,5,9,19]): b[run > e] = k + 1
    return b
allq = b"".join(quals)
qa = np.frombuffer(allq, dtype=np.uint8)
qc = np.bincount(qa, minlength=256)
nzq = np.nonzero(qc)[0].astype(np.int32)
K = len(nzq)
remap = np.zeros(256, dtype=np.int32); remap[nzq] = np.arange(K, dtype=np.int32)
qr = [remap[np.frombuffer(q, dtype=np.uint8)] for q in quals]
bmap = np.zeros(256, dtype=np.int32)
bmap[ord('A')]=0; bmap[ord('C')]=1; bmap[ord('G')]=2; bmap[ord('T')]=3; bmap[ord('N')]=4
br = [bmap[np.frombuffer(s, dtype=np.uint8)] for s in seqs]
hpr = [hp_bucket(runlen_vec(b)) for b in br]
pbr = []
for b in br:
    pb = np.full(len(b), 4, dtype=np.int32)
    if len(b) > 1: pb[1:] = b[:-1]
    pbr.append(pb)
nctx_raw = (K+1)*5*7*5
counts = np.zeros(nctx_raw*K, dtype=np.int64)
for i in range(n):
    q = qr[i]; L = len(q)
    if L == 0: continue
    p1 = np.full(L, K, dtype=np.int64); p1[1:] = q[:-1]
    ctx = ((p1*5 + br[i])*7 + hpr[i])*5 + pbr[i]
    counts += np.bincount(ctx*K + q, minlength=nctx_raw*K)
counts = counts.reshape(nctx_raw, K)
used = counts.sum(axis=1) > 0
cu = counts[used].astype(np.float64)
tot = cu.sum(axis=1)
for M in [256, 512, 1024, 2048, 4096]:
    f = np.floor(cu * M / tot[:, None]).astype(np.int64)
    present = cu > 0
    f = np.where(present & (f < 1), 1, f)
    diff = M - f.sum(axis=1)
    argmax = np.argmax(f, axis=1)
    rows = np.arange(f.shape[0])
    f[rows, argmax] += diff
    # fix negative (if any)
    q = f / M
    p = cu / tot[:, None]
    with np.errstate(divide='ignore', invalid='ignore'):
        kl = np.where(p > 0, p * np.log2(p / np.where(q > 0, q, 1)), 0.0).sum(axis=1)
    bits = float((kl * tot).sum())
    print(f"M={M}: KL={bits/123012560:.5f} bits/qual = {bits/8/1e6:.3f} MB  used={used.sum()}")
