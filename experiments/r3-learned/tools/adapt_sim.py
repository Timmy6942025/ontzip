import numpy as np, time
from train import FEATS_EXT
w = np.load('m_ext.npz')
q = np.load('feats/q.npy'); read_id = np.load('feats/read_id.npy')
lens = np.load('lens.pkl', allow_pickle=True)
off = np.zeros(len(lens)+1, dtype=np.int64); off[1:] = np.cumsum(lens)
# pick 60 test reads
test_reads = [r for r in range(len(lens)) if r % 5 == 0][:15]
# build index of all positions in these reads
idx = np.concatenate([np.arange(off[r], off[r+1], dtype=np.int64) for r in test_reads])
print('positions', len(idx))
# compute logits in chunks
t0=time.time()
logits_all = np.zeros((len(idx), 89), dtype=np.float32)
B = 200000
for s in range(0, len(idx), B):
    ii = idx[s:s+B]
    xs = []
    for name, card, dim in FEATS_EXT:
        v = np.load(f'feats/{name}.npy', mmap_mode='r')[ii].astype(np.int64)
        xs.append(w['E_'+name][v])
    x = np.concatenate(xs, axis=1)
    h = np.maximum(x @ w['W0'].T + w['b0'], 0)
    logits_all[s:s+B] = h @ w['Wout'].T + w['bout']
y_all = q[idx].astype(np.int64)
# read boundaries within idx
rid = read_id[idx]
print('logits done', round(time.time()-t0,1))
def ce_bits(logits, y):
    mx = logits.max(1, keepdims=True)
    lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
    return (lse - logits[np.arange(len(y)), y]).mean()/np.log(2)
print('base bits', ce_bits(logits_all, y_all))
# load context features for adaptation
q1 = np.load('feats/q1.npy', mmap_mode='r')[idx].astype(np.int64)
m8 = np.load('feats/m8.npy', mmap_mode='r')[idx].astype(np.int64)
base = np.load('feats/base.npy', mmap_mode='r')[idx].astype(np.int64)
vol = np.load('feats/vol16.npy', mmap_mode='r')[idx].astype(np.int64)
# simulate online bias adaptation: loop over positions (slow in python ~3M iterations, maybe 10s)
def sim_bias(ctx, nctx, lr, reset_read=False):
    b = np.zeros((nctx, 89), dtype=np.float32)
    tot = 0.0
    prev_r = -1
    for i in range(len(y_all)):
        if reset_read and rid[i] != prev_r:
            b[:] = 0
        prev_r = rid[i]
        c = ctx[i]
        lg = logits_all[i] + b[c]
        mx = lg.max()
        ex = np.exp(lg - mx)
        Z = ex.sum()
        p = ex / Z
        y = y_all[i]
        tot += (mx + np.log(Z) - lg[y])
        # gradient step on bias: b += lr*(onehot - p)
        b[c] -= lr * (p)
        b[c, y] += lr
    return tot / len(y_all) / np.log(2)
for lr in [0.0003, 0.001, 0.003, 0.01]:
    print('bias q1 lr', lr, 'bits', round(sim_bias(q1, 90, lr), 4), flush=True)
for lr in [0.001, 0.003, 0.01]:
    print('bias m8 lr', lr, 'bits', round(sim_bias(m8, 45, lr), 4), flush=True)
for lr in [0.003, 0.01]:
    print('bias base lr', lr, 'bits', round(sim_bias(base, 4, lr), 4), flush=True)
