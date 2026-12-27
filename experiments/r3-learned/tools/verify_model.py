import numpy as np, time
from train import FEATS
w = np.load('m3.npz')
# check keys
print('keys', len(w.files))
q = np.load('feats/q.npy')
read_id = np.load('feats/read_id.npy')
# evaluate on test reads (read_id % 5 == 0), sample 2M positions
rng = np.random.default_rng(123)
test_idx = np.nonzero((read_id % 5) == 0)[0]
idx = rng.choice(test_idx, size=2000000, replace=False)
idx.sort()
t0=time.time()
xs = []
for name, card, dim in FEATS:
    v = np.load(f'feats/{name}.npy', mmap_mode='r')[idx].astype(np.int64)
    E = w['E_'+name]
    xs.append(E[v])
x = np.concatenate(xs, axis=1)
print('x', x.shape, round(time.time()-t0,1))
h = np.maximum(x @ w['W0'].T + w['b0'], 0)
logits = h @ w['Wout'].T + w['bout']
mx = logits.max(1, keepdims=True)
lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
y = q[idx].astype(np.int64)
ce = (lse - logits[np.arange(len(y)), y])
print('numpy test bits', ce.mean()/np.log(2), 'est_MB', ce.mean()/np.log(2)*123012560/8/1e6)
# predicted entropy
P = np.exp(logits - lse[:,None])
H = -(P * np.log(np.maximum(P,1e-30))).sum(1)
print('pred entropy bits', H.mean()/np.log(2))
# calibration: bin by predicted max prob
pmax = P.max(1)
for lo,hi in [(0,0.1),(0.1,0.2),(0.2,0.3),(0.3,0.5),(0.5,0.8),(0.8,1.01)]:
    m = (pmax>=lo)&(pmax<hi)
    if m.sum():
        print(f'pmax {lo}-{hi} n={m.sum()} predH={H[m].mean()/np.log(2):.3f} actual={ce[m].mean()/np.log(2):.3f}')
# evaluate on another split (read_id % 5 == 1) to check generalization
test_idx2 = np.nonzero((read_id % 5) == 1)[0]
idx2 = rng.choice(test_idx2, size=500000, replace=False)
xs = []
for name, card, dim in FEATS:
    v = np.load(f'feats/{name}.npy', mmap_mode='r')[idx2].astype(np.int64)
    xs.append(w['E_'+name][v])
x = np.concatenate(xs, axis=1)
h = np.maximum(x @ w['W0'].T + w['b0'], 0)
logits = h @ w['Wout'].T + w['bout']
mx = logits.max(1, keepdims=True)
lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
y2 = q[idx2].astype(np.int64)
ce2 = lse - logits[np.arange(len(y2)), y2]
print('split1 bits', ce2.mean()/np.log(2))
