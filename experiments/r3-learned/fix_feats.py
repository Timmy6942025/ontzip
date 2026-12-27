import numpy as np, time, re, gzip
from features import load
lens, off, q, s, read_id, pos = load()
N = len(q); idx = np.arange(N, dtype=np.int64)
t0=time.time()
def shift_arr(a, k, fill=0):
    if k == 0: return a.copy()
    out = np.full(N, fill, dtype=a.dtype)
    out[k:] = a[:-k]
    out[k:][read_id[k:] != read_id[:-k]] = fill
    return out
# vol: mean |q[t-1-i] - q[t-2-i]| for i=0..K-1 -> shift d by 1..K
d = np.zeros(N, dtype=np.uint8)
d[1:] = np.abs(q[1:].astype(np.int16) - q[:-1].astype(np.int16)).astype(np.uint8)
d[1:][read_id[1:] != read_id[:-1]] = 0
for K in [8,16]:
    acc = np.zeros(N, dtype=np.int32)
    for k in range(1,K+1):
        acc += shift_arr(d, k)
    np.save(f'feats/vol{K}.npy', np.minimum(acc//K, 15).astype(np.uint8))
# d88: distance since last q88 strictly before t
last88 = np.maximum.accumulate(np.where(q==88, idx, -1000000))
prev88 = np.full(N, -1000000, dtype=np.int64)
prev88[1:] = last88[:-1]
dist = np.minimum(idx - prev88, 15).astype(np.uint8)
dist[prev88 < 0] = 15
np.save('feats/d88.npy', dist)
# f64 causal: mean of q[0..min(t,64)-1]
g = np.concatenate([[0], np.cumsum(q.astype(np.int64))])
st = np.repeat(off[:-1], lens)
cnt = np.minimum(pos, 64)
sm = g[idx] - g[st]
f64 = np.where(cnt>0, sm/np.maximum(cnt,1), 30.0)
np.save('feats/f64.npy', np.clip((f64*0.5).astype(np.int32),0,44).astype(np.uint8))
print('fixed', round(time.time()-t0,1))
