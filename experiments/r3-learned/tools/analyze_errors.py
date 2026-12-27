import numpy as np, time
from train import FEATS
w = np.load('m3.npz')
q = np.load('feats/q.npy')
read_id = np.load('feats/read_id.npy')
rng = np.random.default_rng(123)
test_idx = np.nonzero((read_id % 5) == 0)[0]
idx = rng.choice(test_idx, size=2000000, replace=False)
idx.sort()
xs = []
for name, card, dim in FEATS:
    v = np.load(f'feats/{name}.npy', mmap_mode='r')[idx].astype(np.int64)
    xs.append(w['E_'+name][v])
x = np.concatenate(xs, axis=1)
h = np.maximum(x @ w['W0'].T + w['b0'], 0)
logits = h @ w['Wout'].T + w['bout']
mx = logits.max(1, keepdims=True)
lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
y = q[idx].astype(np.int64)
ce = lse - logits[np.arange(len(y)), y]
bits = ce/np.log(2)
print('overall bits', bits.mean())
# by q value
for lo,hi in [(0,5),(5,10),(10,20),(20,30),(30,40),(40,60),(60,88),(88,89)]:
    m=(y>=lo)&(y<hi)
    if m.sum(): print(f'q {lo}-{hi} frac={m.mean():.4f} bits={bits[m].mean():.3f} contrib={bits[m].sum()/len(bits):.4f}')
# by position bucket
posb = np.load('feats/posb2.npy', mmap_mode='r')[idx]
for lo,hi in [(0,4),(4,16),(16,32),(32,40)]:
    m=(posb>=lo)&(posb<hi)
    if m.sum(): print(f'posb {lo}-{hi} frac={m.mean():.4f} bits={bits[m].mean():.3f} contrib={bits[m].sum()/len(bits):.4f}')
endb = np.load('feats/endb2.npy', mmap_mode='r')[idx]
for lo,hi in [(0,4),(4,16),(16,32),(32,40)]:
    m=(endb>=lo)&(endb<hi)
    if m.sum(): print(f'endb {lo}-{hi} frac={m.mean():.4f} bits={bits[m].mean():.3f} contrib={bits[m].sum()/len(bits):.4f}')
# by q1==88
q1 = np.load('feats/q1.npy', mmap_mode='r')[idx]
m = q1==88
print('q1==88 frac', m.mean(), 'bits', bits[m].mean(), 'other', bits[~m].mean())
# by base
base = np.load('feats/base.npy', mmap_mode='r')[idx]
for b in range(4):
    m=base==b
    print('base',b,'frac',round(float(m.mean()),4),'bits',round(float(bits[m].mean()),3))
# by hp
hp = np.load('feats/hp.npy', mmap_mode='r')[idx]
for h_ in [1,2,3,4,5]:
    m = (hp==h_) if h_<5 else (hp>=5)
    if m.sum(): print('hp',h_,'frac',round(float(m.mean()),4),'bits',round(float(bits[m].mean()),3))
# by read length bucket
lenb = np.load('feats/lenb.npy', mmap_mode='r')[idx]
for l in sorted(np.unique(lenb)):
    m=lenb==l
    if m.sum()>1000: print('lenb',l,'frac',round(float(m.mean()),4),'bits',round(float(bits[m].mean()),3))
# by volatility
vol = np.load('feats/vol16.npy', mmap_mode='r')[idx]
for v in range(0,16,3):
    m=(vol>=v)&(vol<v+3)
    if m.sum(): print('vol16',v,'frac',round(float(m.mean()),4),'bits',round(float(bits[m].mean()),3))
