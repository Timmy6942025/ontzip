import numpy as np, struct, sys, argparse
ap = argparse.ArgumentParser()
ap.add_argument('--model', required=True)
ap.add_argument('--feat_dir', required=True)
ap.add_argument('--split', default='all')
ap.add_argument('--n', type=int, default=0)
args = ap.parse_args()
buf = open(args.model,'rb').read()
assert buf[:4]==b'BAMQ'
nfeat, D, H1, H2, nout = struct.unpack_from('<IIIII', buf, 4)
p = 24
feats=[]
for i in range(nfeat):
    card, dim, sc = struct.unpack_from('<IIf', buf, p); p += 12
    feats.append((card, dim, sc))
E=[]
for i,(card,dim,sc) in enumerate(feats):
    a = np.frombuffer(buf, dtype=np.int8, count=card*dim, offset=p).reshape(card, dim).astype(np.float32)
    E.append(a); p += card*dim
s_h1, s_h2 = struct.unpack_from('<ff', buf, p); p += 8
def read_layer(p, H, Din):
    Hh, Dp = struct.unpack_from('<II', buf, p); p += 8
    assert Hh==H and Dp==Din, (Hh,H,Dp,Din)
    W = np.frombuffer(buf, dtype=np.int8, count=H*Dp, offset=p).reshape(H, Dp).astype(np.float32); p += H*Dp
    sW = np.frombuffer(buf, dtype=np.float32, count=H, offset=p).copy(); p += 4*H
    b = np.frombuffer(buf, dtype=np.float32, count=H, offset=p).copy(); p += 4*H
    return W, sW, b, p
Dpad = (D+15)&~15; H1pad=(H1+15)&~15; H2pad=(H2+15)&~15 if H2>0 else 0
W0, sW0, b0, p = read_layer(p, H1, Dpad)
layers=[(W0, sW0, b0, s_h1)]
if H2>0:
    W1, sW1, b1, p = read_layer(p, H2, H1pad)
    layers.append((W1, sW1, b1, s_h2))
Wout, sWout, bout, p = read_layer(p, nout, H2pad if H2>0 else H1pad)
names = [l.split()[0] for l in open(f'{args.feat_dir}/manifest.txt')]
assert len(names)==nfeat, (len(names), nfeat)
q = np.load(f'{args.feat_dir}/q.npy'); rid = np.load(f'{args.feat_dir}/read_id.npy')
if args.split=='test': idx = np.nonzero((rid%5)==0)[0]
elif args.split=='train': idx = np.nonzero((rid%5)!=0)[0]
else: idx = np.arange(len(q))
if args.n and len(idx)>args.n:
    rng=np.random.default_rng(0); idx=np.sort(rng.choice(idx,size=args.n,replace=False))
tot=0.0; n=0; B=32768
for s in range(0, len(idx), B):
    ii = idx[s:s+B]
    xs=[]
    for (card,dim,sc), e, fn in zip(feats, E, names):
        v = np.load(f'{args.feat_dir}/{fn}.npy', mmap_mode='r')[ii].astype(np.int64)
        xs.append(e[np.minimum(v, card-1)])
    x = np.concatenate(xs, axis=1)
    # pad to Dpad
    if x.shape[1] < Dpad: x = np.concatenate([x, np.zeros((len(ii), Dpad-x.shape[1]), dtype=np.float32)], axis=1)
    h = x
    for li,(W, sW, b, sh) in enumerate(layers):
        z = h @ W.T * sW[None,:] + b[None,:]
        h = np.maximum(z, 0)
        hq = np.clip(np.round(h / sh), 0, 127)
        pad = H1pad if li==0 else H2pad
        if hq.shape[1] < pad: hq = np.concatenate([hq, np.zeros((len(ii), pad-hq.shape[1]), dtype=np.float32)], axis=1)
        h = hq
    logits = h @ Wout.T * sWout[None,:] + bout[None,:]
    mx = logits.max(1, keepdims=True); lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
    y = q[ii].astype(np.int64)
    tot += ((lse - logits[np.arange(len(y)), y])/np.log(2)).sum(); n += len(y)
print(f'{args.feat_dir} {args.split}: quantized bits/q = {tot/n:.5f} (n={n})')
