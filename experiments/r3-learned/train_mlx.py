import numpy as np, time, os, sys, json, argparse
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim
from train import FEATS, FEATS_EXT, FEATS_ORACLE, FEATS_S8, FEATS_EXT2, FEATS_R, FEATS_SEQ2, FEATS_SEQ3, FEATS_SEQ4

def load_feats_mx(feat_dir, feats):
    data = {}
    for name, card, dim in feats:
        a = np.load(f'{feat_dir}/{name}.npy')
        data[name] = mx.array(a)
        del a
    q = mx.array(np.load(f'{feat_dir}/q.npy'))
    read_id = np.load(f'{feat_dir}/read_id.npy')
    return data, q, read_id

class QModel(nn.Module):
    def __init__(self, feats, hidden=128, nlayers=1, nout=89):
        super().__init__()
        self.feats = feats
        self.emb = [nn.Embedding(card, dim) for _, card, dim in feats]
        D = sum(d for _,_,d in feats)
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
    ap.add_argument('--hidden', type=int, default=128)
    ap.add_argument('--layers', type=int, default=1)
    ap.add_argument('--steps', type=int, default=4000)
    ap.add_argument('--batch', type=int, default=8192)
    ap.add_argument('--lr', type=float, default=1e-3)
    ap.add_argument('--seed', type=int, default=0)
    ap.add_argument('--out', type=str, default='model_mlx.npz')
    ap.add_argument('--eval_every', type=int, default=1000)
    ap.add_argument('--feat_subset', type=str, default='')
    ap.add_argument('--feat_dir', type=str, default='feats')
    ap.add_argument('--eval_n', type=int, default=500000)
    ap.add_argument('--lr_end', type=float, default=0.0)
    ap.add_argument('--featset', type=str, default='base')
    ap.add_argument('--wd', type=float, default=0.0)
    ap.add_argument('--init', type=str, default='')
    args = ap.parse_args()
    feats = {'base': FEATS, 'ext': FEATS_EXT, 'oracle': FEATS_ORACLE, 's8': FEATS_S8, 'ext2': FEATS_EXT2, 'r': FEATS_R, 'seq2': FEATS_SEQ2, 'seq3': FEATS_SEQ3, 'seq4': FEATS_SEQ4}[args.featset]
    if args.feat_subset:
        keep = set(args.feat_subset.split(','))
        feats = [f for f in feats if f[0] in keep]
    t0 = time.time()
    data, q, read_id = load_feats_mx(args.feat_dir, feats)
    print('loaded', round(time.time()-t0,1), flush=True)
    test_mask = (read_id % 5) == 0
    train_idx = mx.array(np.nonzero(~test_mask)[0].astype(np.int32))
    test_idx_all = np.nonzero(test_mask)[0].astype(np.int32)
    rng = np.random.default_rng(args.seed)
    eval_idx = mx.array(rng.choice(test_idx_all, size=min(args.eval_n, len(test_idx_all)), replace=False).astype(np.int32))
    mx.eval(train_idx, eval_idx)
    model = QModel(feats, hidden=args.hidden, nlayers=args.layers)
    if args.init:
        z = np.load(args.init)
        for (name, card, dim), E in zip(feats, model.emb):
            E.weight = mx.array(z['E_'+name])
        for li, l in enumerate(model.layers):
            l.weight = mx.array(z[f'W{li}']); l.bias = mx.array(z[f'b{li}'])
        model.out.weight = mx.array(z['Wout']); model.out.bias = mx.array(z['bout'])
        print('initialized from', args.init, flush=True)
    mx.eval(model.parameters())
    def count_params(m):
        tot = 0
        for k, v in m.items():
            if isinstance(v, dict): tot += count_params(v)
            elif isinstance(v, list):
                for x in v:
                    if isinstance(x, dict): tot += count_params(x)
                    elif hasattr(x, 'size'): tot += x.size
            elif hasattr(v, 'size'): tot += v.size
        return tot
    print('params', count_params(model.parameters()), 'D', sum(d for _,_,d in feats), flush=True)
    lr_sched = optim.cosine_decay(args.lr, args.steps, args.lr_end) if args.lr_end > 0 else args.lr
    opt = optim.AdamW(learning_rate=lr_sched, weight_decay=args.wd) if args.wd > 0 else optim.Adam(learning_rate=lr_sched)
    def loss_fn(model, data, idx, y):
        logits = model(data, idx)
        return nn.losses.cross_entropy(logits, y, reduction='mean')
    loss_and_grad = nn.value_and_grad(model, loss_fn)
    state = [model.state, opt.state]
    nt = len(train_idx)
    t1 = time.time()
    for step in range(1, args.steps+1):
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
            print(f'EVAL step {step} test_bits {bits:.4f} est_MB {bits*123012560/8/1e6:.2f} time {time.time()-t0:.1f}s', flush=True)
    # save weights as npz
    out = {}
    for (name, card, dim), E in zip(feats, model.emb):
        out['E_'+name] = np.array(E.weight)
    for li, l in enumerate(model.layers):
        out[f'W{li}'] = np.array(l.weight); out[f'b{li}'] = np.array(l.bias)
    out['Wout'] = np.array(model.out.weight); out['bout'] = np.array(model.out.bias)
    np.savez(args.out, **out)
    print('saved', args.out, flush=True)

if __name__ == '__main__':
    main()
