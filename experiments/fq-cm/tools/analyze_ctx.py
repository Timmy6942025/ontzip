#!/usr/bin/env python3
"""Fast context exploration for FASTQ quality and sequence (bincount KT, 80/20 split by read)."""
import gzip, sys, re, time, datetime
import numpy as np

path = sys.argv[1] if len(sys.argv) > 1 else "corpora/gm24631_271.fastq.gz"
step = int(sys.argv[2]) if len(sys.argv) > 2 else 4
t0 = time.time()
seqs = []; quals = []; lens = []; reads = []; chs = []; times = []
hdr_re = re.compile(rb'^@([0-9a-f-]{36}) runid=([0-9a-f]{40}) sampleid=(\S+) read=(\d+) ch=(\d+) start_time=(\S+)$')
with gzip.open(path, 'rb') as f:
    while True:
        h = f.readline()
        if not h: break
        s = f.readline().rstrip(b'\n')
        p = f.readline()
        q = f.readline().rstrip(b'\n')
        m = hdr_re.match(h.rstrip(b'\n'))
        reads.append(int(m.group(4))); chs.append(int(m.group(5))); times.append(m.group(6))
        seqs.append(s); quals.append(q); lens.append(len(s))
print("loaded", len(seqs), "reads", sum(lens), "bases in %.1fs" % (time.time()-t0), flush=True)
# keep every `step`-th read
keep = np.arange(len(seqs)) % step == 0
seqs = [s for s,k in zip(seqs,keep) if k]
quals = [q for q,k in zip(quals,keep) if k]
lens = np.array([l for l,k in zip(lens,keep) if k], dtype=np.int64)
reads = np.array([r for r,k in zip(reads,keep) if k]); chs = np.array([c for c,k in zip(chs,keep) if k])
times = [t for t,k in zip(times,keep) if k]
lut = np.zeros(256, dtype=np.uint8)
lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3
seq = lut[np.frombuffer(b''.join(seqs), dtype=np.uint8)]
qual = np.frombuffer(b''.join(quals), dtype=np.uint8) - 34
N = len(seq)
read_id = np.repeat(np.arange(len(lens), dtype=np.int32), lens)
starts = np.zeros(N, dtype=bool); starts[np.repeat(np.cumsum(lens)-lens, lens)] = True
pos = np.arange(N, dtype=np.int32) - np.repeat((np.cumsum(lens) - lens).astype(np.int32), lens)
train_mask = (read_id % 5) != 0
test_mask = ~train_mask
print("sample N", N, "train", train_mask.sum(), "test", test_mask.sum(), flush=True)

def kt_cost(ctx, sym, K, name):
    c = ctx.astype(np.int64)
    key = c * K + sym.astype(np.int64)
    nctx = int(c.max()) + 1
    tr_cnt = np.bincount(key[train_mask], minlength=nctx*K)
    ctx_cnt = np.bincount(c[train_mask], minlength=nctx)
    te_key = key[test_mask]
    cnt_s = tr_cnt[te_key]
    tot = ctx_cnt[c[test_mask]]
    p = (cnt_s + 0.5) / (tot + 0.5 * K)
    bits = -np.log2(p).sum()
    bps = bits / len(te_key)
    print(f"{name:42s} ctxs={int((ctx_cnt>0).sum()):8d} bits/sym={bps:.4f} est_full_MB={bps*123012560/8/1e6:.2f}", flush=True)
    return bps

print("\n== sequence order-k KT (80/20 by read) ==", flush=True)
for k in [1,2,3,4,5,6,7,8,9,10]:
    ctx = np.zeros(N, dtype=np.int64)
    for j in range(1, k+1):
        sh = np.zeros(N, dtype=np.int64); sh[j:] = seq[:-j]
        ctx = ctx * 4 + sh
    kt_cost(ctx, seq, 4, f"seq order-{k}")
    del ctx

print("\n== quality contexts KT (80/20 by read) ==", flush=True)
K = 89
prev1 = np.zeros(N, dtype=np.int64); prev1[1:] = qual[:-1]; prev1[starts] = 0
prev2 = np.zeros(N, dtype=np.int64); prev2[2:] = qual[:-2]; prev2[starts] = 0
si = np.where(starts)[0]
for off in [1]:
    idx = si + off; idx = idx[idx < N]; prev2[idx] = 0
prev3 = np.zeros(N, dtype=np.int64); prev3[3:] = qual[:-3]; prev3[starts] = 0
for off in [1,2]:
    idx = si + off; idx = idx[idx < N]; prev3[idx] = 0
same = np.zeros(N, dtype=bool); same[1:] = (seq[1:] == seq[:-1]) & (~starts[1:])
idx = np.arange(N, dtype=np.int64)
last_break = np.maximum.accumulate(np.where(~same, idx, 0))
hp = np.minimum(idx - last_break + 1, 15)
qsame = np.zeros(N, dtype=bool); qsame[1:] = (qual[1:] == qual[:-1]) & (~starts[1:])
qlast = np.maximum.accumulate(np.where(~qsame, idx, 0))
qrun = np.minimum(idx - qlast + 1, 15)
posb = np.minimum(pos, 63).astype(np.int64)
rm = np.bincount(read_id, weights=qual.astype(np.float64), minlength=len(lens)) / lens
rmb = np.clip((rm / 4).astype(np.int64), 0, 20)[read_id]
base = seq.astype(np.int64)
kt_cost(prev1, qual, K, "q order-1")
kt_cost(prev1*K + prev2, qual, K, "q order-2")
kt_cost(prev1*K*K + prev2*K + prev3, qual, K, "q order-3")
kt_cost(prev1*K + hp, qual, K, "q (prev1,hp)")
kt_cost(prev1*K*K + prev2*K + hp, qual, K, "q (prev1,prev2,hp)")
kt_cost(prev1*K*K + prev2*K + posb, qual, K, "q (prev1,prev2,posb64)")
kt_cost(prev1*K*K + prev2*K + base, qual, K, "q (prev1,prev2,base)")
kt_cost(prev1*K*K + prev2*K + qrun, qual, K, "q (prev1,prev2,qrun)")
kt_cost(prev1*K*K + prev2*K + rmb, qual, K, "q (prev1,prev2,readmean)")
kt_cost(prev1*K*K + prev2*K + hp*4 + base, qual, K, "q (prev1,prev2,hp,base)")
kt_cost(prev1*K*K + prev2*K + hp*64 + posb, qual, K, "q (prev1,prev2,hp,posb)")
kt_cost(prev1*K*K + prev2*K + hp*16 + qrun, qual, K, "q (prev1,prev2,hp,qrun)")
kt_cost(prev1*K*K + prev2*K + base*16 + qrun, qual, K, "q (prev1,prev2,base,qrun)")
kt_cost(prev1*K*K + prev2*K + rmb*16 + qrun, qual, K, "q (prev1,prev2,readmean,qrun)")
kt_cost(prev1*K*K + prev2*K + rmb*64 + posb, qual, K, "q (prev1,prev2,readmean,posb)")
kt_cost(prev1*K*K + prev2*K + hp*16 + base*4 + rmb, qual, K, "q (prev1,prev2,hp,base,rm)")
kt_cost(prev1*K*K + prev2*K + posb*4 + base, qual, K, "q (prev1,prev2,posb,base)")

print("\n== headers ==", flush=True)
print("read min/max", reads.min(), reads.max(), "unique", len(np.unique(reads)))
print("ch min/max", chs.min(), chs.max(), "unique", len(np.unique(chs)))
ts = np.array([int(datetime.datetime.strptime(t.decode(), "%Y-%m-%dT%H:%M:%SZ").timestamp()) for t in times])
print("time min/max", ts.min(), ts.max(), "span", ts.max()-ts.min())
d = np.diff(ts)
print("time delta abs mean", np.abs(d).mean(), "min/max", d.min(), d.max())
print("lens mean", lens.mean(), "min/max", lens.min(), lens.max())
print("total time %.1fs" % (time.time()-t0))
