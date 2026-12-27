import numpy as np, time
from train import FEATS_EXT
w = np.load('m_ext_big.npz')
q = np.load('feats/q.npy'); read_id = np.load('feats/read_id.npy')
lens = np.load('lens.pkl', allow_pickle=True)
off = np.zeros(len(lens)+1, dtype=np.int64); off[1:] = np.cumsum(lens)
test_reads = [r for r in range(len(lens)) if r % 5 == 0][:10]
idx = np.concatenate([np.arange(off[r], off[r+1], dtype=np.int64) for r in test_reads])
print('positions', len(idx))
# neural logits
xs = []
for name, card, dim in FEATS_EXT:
    v = np.load(f'feats/{name}.npy', mmap_mode='r')[idx].astype(np.int64)
    xs.append(w['E_'+name][v])
x = np.concatenate(xs, axis=1)
h = np.maximum(x @ w['W0'].T + w['b0'], 0)
h = np.maximum(h @ w['W1'].T + w['b1'], 0)
logits = (h @ w['Wout'].T + w['bout']).astype(np.float32)
y = q[idx].astype(np.int64)
q1 = np.load('feats/q1.npy', mmap_mode='r')[idx].astype(np.int64)
q2 = np.load('feats/q2.npy', mmap_mode='r')[idx].astype(np.int64)
base = np.load('feats/base.npy', mmap_mode='r')[idx].astype(np.int64)
hp = np.load('feats/hp.npy', mmap_mode='r')[idx].astype(np.int64)
qrun = np.load('feats/qrun.npy', mmap_mode='r')[idx].astype(np.int64)
rid = read_id[idx]
def bits(logits):
    mx = logits.max(1, keepdims=True)
    lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
    return ((lse - logits[np.arange(len(y)), y])/np.log(2)).mean()
print('neural bits', bits(logits))
# adaptive context model with counts, mixed in log space
def run_adapt(ctx, nctx, alpha=0.5, beta=0.0, reset_read=False):
    counts = np.zeros((nctx, 89), dtype=np.float32)
    tot = np.zeros(nctx, dtype=np.float32)
    lg = logits.copy()
    prev_r = -1
    adapt_bits = 0.0
    for i in range(len(y)):
        if reset_read and rid[i] != prev_r:
            counts[:] = 0; tot[:] = 0
        prev_r = rid[i]
        c = ctx[i]; yy = y[i]
        p = (counts[c] + alpha) / (tot[c] + alpha*89)
        if beta != 0.0:
            lg[i] += beta * np.log(p)
        else:
            adapt_bits += -np.log2(p[yy])
        counts[c, yy] += 1; tot[c] += 1
    if beta == 0.0: return adapt_bits / len(y)
    return bits(lg)
c12 = q1*90 + q2
c12b = (q1*90 + q2)*4 + base
c12h = (q1*90 + q2)*10 + hp
c12r = (q1*90 + q2)*10 + qrun
for name, ctx, nctx in [('q1q2', c12, 90*90), ('q1q2base', c12b, 90*90*4), ('q1q2hp', c12h, 90*90*10), ('q1q2qrun', c12r, 90*90*10)]:
    t0=time.time()
    b0 = run_adapt(ctx, nctx, 0.5, 0.0)
    print(name, 'adapt alone bits', round(b0,4), 'time', round(time.time()-t0,1), flush=True)
    for beta in [0.05, 0.1, 0.2, 0.4]:
        b = run_adapt(ctx, nctx, 0.5, beta)
        print('  mix beta', beta, 'bits', round(b,4), flush=True)
