import numpy as np, pickle, time, re, gzip
from features import load

lens, off, q, s, read_id, pos = load()
N = len(q)
idx = np.arange(N, dtype=np.int64)
t0=time.time()
def shift_q(k):
    a = np.full(N, 89, dtype=np.uint8)
    a[k:] = q[:-k].astype(np.uint8)
    a[k:][read_id[k:] != read_id[:-k]] = 89
    return a
def shift_arr(a, k, fill=0):
    if k == 0: return a.copy()
    out = np.full(N, fill, dtype=a.dtype)
    out[k:] = a[:-k]
    out[k:][read_id[k:] != read_id[:-k]] = fill
    return out
qm = [shift_q(k) for k in range(1,13)]
print('qm', round(time.time()-t0,1), flush=True)
for k in range(7,13):
    np.save(f'feats/q{k}.npy', qm[k-1])
cs = np.cumsum(q.astype(np.int64)); g = np.concatenate([[0], cs]); st = np.repeat(off[:-1], lens)
def lmean(K):
    lo = np.maximum(pos - K, 0)
    sm = g[idx] - g[st + lo]
    cnt = np.maximum(np.minimum(pos, K), 1)
    return (sm / cnt).astype(np.float32)
m2 = lmean(2)
np.save('feats/m2.npy', np.clip((m2*0.5).astype(np.int32),0,44).astype(np.uint8))
# min/max over last K, vol, c88
for K in [8,16,32]:
    mn = qm[0].copy(); mx = qm[0].copy()
    for k in range(1,K):
        a = qm[k] if k < len(qm) else shift_q(k+1)
        mn = np.minimum(mn, a); mx = np.maximum(mx, a)
    np.save(f'feats/min{K}.npy', mn)
    np.save(f'feats/max{K}.npy', mx)
print('minmax', round(time.time()-t0,1), flush=True)
d = np.zeros(N, dtype=np.uint8)
d[1:] = np.abs(q[1:].astype(np.int16) - q[:-1].astype(np.int16)).astype(np.uint8)
d[1:][read_id[1:] != read_id[:-1]] = 0
for K in [8,16]:
    acc = np.zeros(N, dtype=np.int32)
    for k in range(K):
        acc += shift_arr(d, k)
    np.save(f'feats/vol{K}.npy', np.minimum(acc//K, 15).astype(np.uint8))
print('vol', round(time.time()-t0,1), flush=True)
is88 = (q==88).astype(np.uint8)
for K in [16,64]:
    acc = np.zeros(N, dtype=np.int32)
    for k in range(1,K+1):
        acc += shift_arr(is88, k)
    np.save(f'feats/c88_{K}.npy', np.minimum(acc, 15).astype(np.uint8))
last88 = np.maximum.accumulate(np.where(q==88, idx, -1000000))
dist = np.minimum(idx - last88, 15).astype(np.uint8)
dist[last88 < 0] = 15
np.save('feats/d88.npy', dist)
print('q88', round(time.time()-t0,1), flush=True)
m4 = lmean(4); m16 = lmean(16); m64 = lmean(64); m256 = lmean(256)
for name, a, b in [('tr1', m4, m16), ('tr2', m16, m64), ('tr3', m64, m256)]:
    v = np.clip((a - b) * 0.5 + 8, 0, 16).astype(np.uint8)
    np.save(f'feats/{name}.npy', v)
d3 = np.clip(qm[2].astype(np.int16) - qm[3].astype(np.int16) + 8, 0, 16).astype(np.uint8)
np.save('feats/d3.npy', d3)
def shift_s(k):
    a = np.full(N, 4, dtype=np.uint8)
    if k>0:
        a[k:] = s[:-k].astype(np.uint8); a[k:][read_id[k:] != read_id[:-k]] = 4
    elif k<0:
        kk=-k; a[:-kk] = s[kk:].astype(np.uint8); a[:-kk][read_id[:-kk] != read_id[kk:]] = 4
    return a
sp1=shift_s(1); sp2=shift_s(2); sp3=shift_s(3); sn1=shift_s(-1); sn2=shift_s(-2); sn3=shift_s(-3)
su = s.astype(np.uint8)
k7 = sp3.astype(np.int32)
for _x in [sp2, sp1, su, sn1, sn2, sn3]:
    k7 = k7 * 4 + _x.astype(np.int32)
valid = (sp3<4)&(sp2<4)&(sp1<4)&(sn1<4)&(sn2<4)&(sn3<4)
k7h = ((k7.astype(np.int64) * 2654435761) >> 16) & 4095
k7h[~valid] = 4096
np.save('feats/k7.npy', k7h.astype(np.uint16))
isgc = ((s==1)|(s==2)).astype(np.int32)
gcg = np.concatenate([[0], np.cumsum(isgc)])
lo = np.maximum(pos - 8, 0); hi = np.minimum(pos + 8, np.repeat(lens, lens))
gc = gcg[st + hi] - gcg[st + lo]
np.save('feats/gc16.npy', np.clip(gc, 0, 16).astype(np.uint8))
print('seq', round(time.time()-t0,1), flush=True)
posb2 = np.where(pos < 32, pos, 32 + np.minimum((np.log2(np.maximum(pos,1))).astype(np.int32), 8)).astype(np.uint8)
endpos = np.repeat(lens, lens).astype(np.int32) - 1 - pos
endb2 = np.where(endpos < 32, endpos, 32 + np.minimum((np.log2(np.maximum(endpos,1))).astype(np.int32), 8)).astype(np.uint8)
np.save('feats/posb2.npy', posb2); np.save('feats/endb2.npy', endb2)
first64 = np.array([q[off[i]:off[i]+min(64,lens[i])].mean() for i in range(len(lens))])
f64b = np.clip((first64*0.5).astype(np.int32),0,44).astype(np.uint8)
np.save('feats/f64.npy', np.repeat(f64b, lens))
lenb2 = np.minimum(lens >> 10, 31).astype(np.uint8)
np.save('feats/lenb2.npy', np.repeat(lenb2, lens))
raw = gzip.open('/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz','rb').read()
lines = raw.split(b'\n')
hdr_re = re.compile(rb'^@([0-9a-f-]{36}) runid=([0-9a-f]{40}) sampleid=(\S+) read=(\d+) ch=(\d+) start_time=(\S+)$')
chs = np.zeros(len(lens), dtype=np.int32)
for i in range(len(lens)):
    m = hdr_re.match(lines[4*i]); chs[i] = int(m.group(5))
chb2 = np.minimum((np.log2(chs+1)*2).astype(np.int32), 31).astype(np.uint8)
np.save('feats/chb2.npy', np.repeat(chb2, lens))
print('done', round(time.time()-t0,1), flush=True)
