#!/usr/bin/env python3
"""Train the FQZ6 neural quality model (K-aware) with MLX.
Usage: train_fqz6.py --feat_dir DIR --K 50 --test_start N --hidden 320 --layers 2 --steps 30000 ...
"""
import numpy as np, time, os, sys, json, argparse
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim

FEATS_SEQ3 = [
 ('q1', 90, 8), ('q2', 90, 8), ('q3', 90, 8), ('q4', 90, 8), ('q5', 90, 4), ('q6', 90, 4),
 ('q7', 90, 4), ('q8', 90, 4), ('q9', 90, 4), ('q10', 90, 4), ('q11', 90, 4), ('q12', 90, 4),
 ('d1', 17, 4), ('d2', 17, 4), ('d3', 17, 4),
 ('m2', 45, 4), ('m4', 45, 4), ('m8', 45, 4), ('m16', 45, 4), ('m32', 45, 4), ('m64', 45, 4), ('m128', 45, 4), ('m256', 45, 4),
 ('s8', 16, 4), ('s32', 16, 4), ('rm', 45, 4),
 ('min8', 90, 4), ('max8', 90, 4), ('min16', 90, 4), ('max16', 90, 4), ('min32', 90, 4), ('max32', 90, 4),
 ('vol8', 16, 4), ('vol16', 16, 4),
 ('c88_16', 16, 4), ('c88_64', 16, 4), ('d88', 16, 4),
 ('tr1', 17, 4), ('tr2', 17, 4), ('tr3', 17, 4),
 ('base', 4, 4), ('sp1', 5, 4), ('sn1', 5, 4), ('sp2', 5, 4), ('sn2', 5, 4),
 ('hp', 10, 4), ('hpn', 10, 4), ('k3', 65, 8), ('k5', 1025, 8), ('k7', 4097, 8),
 ('gc16', 17, 4),
 ('posb', 34, 4), ('endb', 34, 4), ('posb2', 41, 4), ('endb2', 41, 4), ('relb', 10, 4), ('lenb', 21, 4), ('lenb2', 32, 4),
 ('qrun', 10, 4), ('chb', 16, 4), ('chb2', 32, 4), ('f64', 45, 4),
 ('ema8', 45, 4), ('ema32', 45, 4), ('ema128', 45, 4), ('rstd', 16, 4),
 ('k5a', 45, 4), ('k7a', 45, 4), ('k5g', 45, 4), ('k7g', 45, 4),
 ('k9', 16385, 8), ('hpl', 14, 4), ('hpnl', 14, 4),
 ('sp3', 5, 4), ('sn3', 5, 4), ('sp4', 5, 4), ('sn4', 5, 4), ('sp5', 5, 4), ('sn5', 5, 4),
 ('hp_prev', 10, 4), ('gc8', 9, 4),
 ('sp6', 5, 4), ('sn6', 5, 4), ('sp7', 5, 4), ('sn7', 5, 4), ('hp_prev2', 10, 4), ('gc4', 5, 4),
]

def feats_for_K(K):
    out = []
    for name, card, dim in FEATS_SEQ3:
        if card == 90:
            card = K + 1
        out.append((name, card, dim))
    return out

def load_feats_mx(feat_dir, feats, stride=1):
    data = {}
    for name, card, dim in feats:
        a = np.load(f'{feat_dir}/{name}.npy')
        if stride > 1:
            a = a[::stride]
        data[name] = mx.array(a)
        del a
    qa = np.load(f'{feat_dir}/q.npy')
    if stride > 1:
        qa = qa[::stride]
    q = mx.array(qa)
    return data, q

class QModel(nn.Module):
    def __init__(self, feats, hidden=128, nlayers=1, nout=89):
        super().__init__()
        self.feats = feats
        self.emb = [nn.Embedding(card, dim) for _, card, dim in feats]
        D = sum(d for _, _, d in feats)
        self.layers = []
        din = D
        for l in range(nlayers):
            self.layers.append(nn.Linear(din, hidden))
            din = hidden
        self.out = nn.Linear(din, nout)

    def __call__(self, data, idx):
        xs = []
        for (name, card, dim), E in zip(self.feats, self.emb):
            v = data[name][idx].astype(mx.int32)
            xs.append(E(v))
        x = mx.concatenate(xs, axis=1)
        h = x
        for l in self.layers:
            h = nn.relu(l(h))
        return self.out(h)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--feat_dir', type=str, required=True)
    ap.add_argument('--K', type=int, default=89)
    ap.add_argument('--test_start', type=int, required=True)
    ap.add_argument('--stride', type=int, default=1)
    ap.add_argument('--hidden', type=int, default=128)
    ap.add_argument('--layers', type=int, default=1)
    ap.add_argument('--steps', type=int, default=4000)
    ap.add_argument('--batch', type=int, default=8192)
    ap.add_argument('--lr', type=float, default=1e-3)
    ap.add_argument('--seed', type=int, default=0)
    ap.add_argument('--out', type=str, default='model_mlx.npz')
    ap.add_argument('--eval_every', type=int, default=1000)
    ap.add_argument('--eval_n', type=int, default=500000)
    ap.add_argument('--lr_end', type=float, default=0.0)
    ap.add_argument('--wd', type=float, default=0.0)
    ap.add_argument('--init', type=str, default='')
    args = ap.parse_args()
    feats = feats_for_K(args.K)
    t0 = time.time()
    data, q = load_feats_mx(args.feat_dir, feats, args.stride)
    N = q.size
    train_n = args.test_start // args.stride
    test_from = (args.test_start + args.stride - 1) // args.stride
    print('loaded', round(time.time() - t0, 1), 'N', N, 'train_n', train_n, 'test_from', test_from, 'K', args.K, flush=True)
    train_idx = mx.array(np.arange(0, train_n, dtype=np.int32))
    test_all = np.arange(test_from, N, dtype=np.int32)
    rng = np.random.default_rng(args.seed)
    eval_idx = mx.array(rng.choice(test_all, size=min(args.eval_n, len(test_all)), replace=False).astype(np.int32))
    mx.eval(train_idx, eval_idx)
    model = QModel(feats, hidden=args.hidden, nlayers=args.layers, nout=args.K)
    if args.init:
        z = np.load(args.init)
        for (name, card, dim), E in zip(feats, model.emb):
            E.weight = mx.array(z['E_' + name])
        for li, l in enumerate(model.layers):
            l.weight = mx.array(z[f'W{li}']); l.bias = mx.array(z[f'b{li}'])
        model.out.weight = mx.array(z['Wout']); model.out.bias = mx.array(z['bout'])
        print('initialized from', args.init, flush=True)
    mx.eval(model.parameters())
    lr_sched = optim.cosine_decay(args.lr, args.steps, args.lr_end) if args.lr_end > 0 else args.lr
    opt = optim.AdamW(learning_rate=lr_sched, weight_decay=args.wd) if args.wd > 0 else optim.Adam(learning_rate=lr_sched)
    def loss_fn(model, data, idx, y):
        logits = model(data, idx)
        return nn.losses.cross_entropy(logits, y, reduction='mean')
    loss_and_grad = nn.value_and_grad(model, loss_fn)
    state = [model.state, opt.state]
    nt = train_idx.size
    t1 = time.time()
    for step in range(1, args.steps + 1):
        ridx = mx.random.randint(0, nt, (args.batch,))
        idx = train_idx[ridx]
        y = q[idx].astype(mx.int32)
        loss, grads = loss_and_grad(model, data, idx, y)
        opt.update(model, grads)
        mx.eval(state)
        if step % 100 == 0:
            print(f'step {step} loss {loss.item():.4f} bits {loss.item()/np.log(2):.4f} {step/(time.time()-t1):.1f} steps/s', flush=True)
        if step % args.eval_every == 0 or step == args.steps:
            tot = 0.0; n = 0
            for s in range(0, eval_idx.size, 16384):
                ii = eval_idx[s:s+16384]
                logits = model(data, ii)
                y = q[ii].astype(mx.int32)
                l = nn.losses.cross_entropy(logits, y, reduction='sum')
                mx.eval(l)
                tot += l.item(); n += ii.size
            bits = tot / n / np.log(2)
            print(f'EVAL step {step} test_bits {bits:.4f} time {time.time()-t0:.1f}s', flush=True)
    out = {}
    for (name, card, dim), E in zip(feats, model.emb):
        out['E_' + name] = np.array(E.weight)
    for li, l in enumerate(model.layers):
        out[f'W{li}'] = np.array(l.weight); out[f'b{li}'] = np.array(l.bias)
    out['Wout'] = np.array(model.out.weight); out['bout'] = np.array(model.out.bias)
    np.savez(args.out, **out)
    print('saved', args.out, flush=True)

if __name__ == '__main__':
    main()
