import numpy as np, json, sys, argparse, time
import mlx.core as mx
import mlx.nn as nn
ap = argparse.ArgumentParser()
ap.add_argument('--model', required=True)
ap.add_argument('--cache', default='/tmp/bamv4/test_p8')
ap.add_argument('--split', default='test')
args = ap.parse_args()
t0=time.time()
w = np.load(args.model); meta = json.load(open(args.model + '.json')); feats = meta['feats']
hidden = meta.get('hidden', [256,256])
E = [mx.array(w['E_'+name].astype(np.float32)) for name,_,_ in feats]
layers=[]; li=0
while f'W{li}' in w.files:
    layers.append((mx.array(w[f'W{li}'].astype(np.float32)), mx.array(w[f'b{li}'].astype(np.float32)))); li+=1
Wout = mx.array(w['Wout'].astype(np.float32)); bout = mx.array(w['bout'].astype(np.float32))
skip = meta.get('skip', False)
Wskip = mx.array(w['Wskip'].astype(np.float32)) if skip and 'Wskip' in w.files else None
bskip = mx.array(w['bskip'].astype(np.float32)) if skip and 'bskip' in w.files else None
q = mx.array(np.load(f'{args.cache}/q.npy').astype(np.int32))
corpus = np.load(f'{args.cache}/corpus.npy')
data = {}
for (name, card, dim), e in zip(feats, E):
    v = mx.array(np.load(f'{args.cache}/{name}.npy').astype(np.int32))
    data[name] = v
N = q.size
tot = 0.0; per = np.zeros(3); cnt = np.zeros(3)
B = 65536
for s in range(0, N, B):
    e = min(N, s+B)
    xs = [E[i][data[name][s:e]] for i,(name,card,dim) in enumerate(feats)]
    x = mx.concatenate(xs, axis=1)
    h = x
    for Wl, bl in layers:
        h = mx.maximum(h @ Wl.T + bl, 0)
    logits = h @ Wout.T + bout
    if Wskip is not None: logits = logits + x @ Wskip.T + bskip
    mx.eval(logits)
    l = np.array(logits)
    y = np.array(q[s:e])
    mx_ = l.max(1, keepdims=True); lse = mx_[:,0] + np.log(np.exp(l-mx_).sum(1))
    loss = (lse - l[np.arange(len(y)), y]) / np.log(2)
    tot += loss.sum()
    c = corpus[s:e]
    for ci in range(3):
        m = c==ci
        if m.any(): per[ci] += loss[m].sum(); cnt[ci] += m.sum()
print(f'{args.model}: combined {tot/N:.5f}  tumor {per[0]/cnt[0]:.5f}  normal {per[1]/cnt[1]:.5f}  demo {per[2]/cnt[2]:.5f}  ({time.time()-t0:.1f}s)')
