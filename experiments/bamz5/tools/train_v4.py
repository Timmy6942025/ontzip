import numpy as np, time, os, sys, argparse, json
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim

def load_manifest(feat_dir):
    feats = []
    for line in open(f'{feat_dir}/manifest.txt'):
        name, card, dim, u16 = line.split()
        feats.append((name, int(card), int(dim), int(u16)))
    return feats

class QModel(nn.Module):
    def __init__(self, feats, hidden=(256,256), nout=91, dropout=0.0, residual=False, skip=False):
        super().__init__()
        self.feats = feats
        self.emb = [nn.Embedding(card, dim) for _, card, dim, _ in feats]
        D = sum(dim for _, _, dim, _ in feats)
        self.layers = []
        din = D
        for h in hidden:
            self.layers.append(nn.Linear(din, h))
            din = h
        self.out = nn.Linear(din, nout)
        self.dropout = dropout
        self.residual = residual
        self.skip = skip
        if skip: self.skip_proj = nn.Linear(D, nout)

    def __call__(self, data, idx):
        xs = []
        for (name, card, dim, u16), E in zip(self.feats, self.emb):
            v = data[name][idx].astype(mx.int32)
            xs.append(E(v))
        x = mx.concatenate(xs, axis=1)
        h = x
        for li, l in enumerate(self.layers):
            z = l(h)
            if self.residual and li > 0 and z.shape[-1] == h.shape[-1]:
                h = nn.relu(z) + h
            else:
                h = nn.relu(z)
            if self.dropout > 0:
                h = nn.dropout(h, self.dropout)
        out = self.out(h)
        if self.skip: out = out + self.skip_proj(x)
        return out

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--feat_dir', default='/tmp/bamv4/feats_t_v2fix')
    ap.add_argument('--feat_dirs', default='')
    ap.add_argument('--hidden', default='256,256')
    ap.add_argument('--steps', type=int, default=12000)
    ap.add_argument('--batch', type=int, default=8192)
    ap.add_argument('--lr', type=float, default=1e-3)
    ap.add_argument('--lr_end', type=float, default=5e-5)
    ap.add_argument('--warmup', type=int, default=0)
    ap.add_argument('--wd', type=float, default=0.01)
    ap.add_argument('--dropout', type=float, default=0.0)
    ap.add_argument('--residual', action='store_true')
    ap.add_argument('--skip', action='store_true')
    ap.add_argument('--seed', type=int, default=0)
    ap.add_argument('--out', default='/tmp/bamv4/m_v4.npz')
    ap.add_argument('--eval_every', type=int, default=2000)
    ap.add_argument('--eval_n', type=int, default=300000)
    ap.add_argument('--test_mod', type=int, default=5)
    ap.add_argument('--max_train', type=int, default=0)
    ap.add_argument('--dims', default='')
    ap.add_argument('--feats', default='all')
    ap.add_argument('--drop', default='')
    ap.add_argument('--compile', action='store_true')
    ap.add_argument('--resume', default='')
    ap.add_argument('--mmap', action='store_true')
    ap.add_argument('--eval_full', action='store_true')
    args = ap.parse_args()
    t0 = time.time()
    hidden = tuple(int(x) for x in args.hidden.split(','))
    allf = load_manifest(args.feat_dir)
    dim_override = json.loads(args.dims) if args.dims else {}
    keep = set(args.feats.split(',')) if args.feats != 'all' else None
    drop = set(args.drop.split(',')) if args.drop else set()
    feats = []
    for name, card, dim, u16 in allf:
        if keep is not None and name not in keep: continue
        if name in drop: continue
        if name in dim_override: dim = dim_override[name]
        feats.append((name, card, dim, u16))
    print('nfeat', len(feats), 'D', sum(d for _,_,d,_ in feats), 'hidden', hidden, flush=True)
    dirs = args.feat_dirs.split(',') if args.feat_dirs else [args.feat_dir]
    data = {}
    if args.mmap:
        # keep numpy memmaps; gather per batch
        np_data = {}
        for name, card, dim, u16 in feats:
            parts = [np.load(f'{d}/{name}.npy', mmap_mode='r') for d in dirs]
            np_data[name] = parts
        q_np = np.concatenate([np.load(f'{d}/q.npy') for d in dirs], axis=0)
        read_id = np.concatenate([np.load(f'{d}/read_id.npy') + 100000 * di for di, d in enumerate(dirs)], axis=0)
        q = mx.array(q_np)
    else:
        for name, card, dim, u16 in feats:
            parts = [np.load(f'{d}/{name}.npy') for d in dirs]
            a = np.concatenate(parts, axis=0) if len(parts) > 1 else parts[0]
            data[name] = mx.array(a)
            del a, parts
        q = mx.array(np.concatenate([np.load(f'{d}/q.npy') for d in dirs], axis=0))
        read_id = np.concatenate([np.load(f'{d}/read_id.npy') + 100000 * di for di, d in enumerate(dirs)], axis=0)
    print('loaded', round(time.time()-t0,1), 's', flush=True)
    test_mask = (read_id % args.test_mod) == 0
    train_idx_np = np.nonzero(~test_mask)[0].astype(np.int32)
    test_idx_np = np.nonzero(test_mask)[0].astype(np.int32)
    if args.max_train and len(train_idx_np) > args.max_train:
        rng0 = np.random.default_rng(1)
        train_idx_np = rng0.choice(train_idx_np, size=args.max_train, replace=False).astype(np.int32)
    train_idx = mx.array(train_idx_np)
    rng = np.random.default_rng(args.seed)
    eval_idx_np = np.sort(rng.choice(test_idx_np, size=min(args.eval_n, len(test_idx_np)), replace=False).astype(np.int32))
    eval_idx = mx.array(eval_idx_np)
    mx.eval(train_idx, eval_idx)
    model = QModel(feats, hidden=hidden, dropout=args.dropout, residual=args.residual, skip=args.skip)
    if args.resume:
        w = np.load(args.resume)
        # load embeddings and layers by name
        for (name, card, dim, u16), E in zip(feats, model.emb):
            E.weight = mx.array(w['E_'+name].astype(np.float32))
        for li, l in enumerate(model.layers):
            l.weight = mx.array(w[f'W{li}'].astype(np.float32)); l.bias = mx.array(w[f'b{li}'].astype(np.float32))
        model.out.weight = mx.array(w['Wout'].astype(np.float32)); model.out.bias = mx.array(w['bout'].astype(np.float32))
        if args.skip and 'Wskip' in w.files:
            model.skip_proj.weight = mx.array(w['Wskip'].astype(np.float32)); model.skip_proj.bias = mx.array(w['bskip'].astype(np.float32))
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
    print('params', count_params(model.parameters()), flush=True)
    def lr_at(step):
        if args.warmup > 0 and step < args.warmup:
            return args.lr * (step + 1) / args.warmup
        if args.lr_end <= 0: return args.lr
        p = (step - args.warmup) / max(1, args.steps - args.warmup)
        p = min(max(p, 0.0), 1.0)
        return args.lr_end + 0.5 * (args.lr - args.lr_end) * (1 + np.cos(np.pi * p))
    opt = optim.AdamW(learning_rate=args.lr, weight_decay=args.wd) if args.wd > 0 else optim.Adam(learning_rate=args.lr)
    def loss_fn(model, data, idx, y):
        logits = model(data, idx)
        return nn.losses.cross_entropy(logits, y, reduction='mean')
    loss_and_grad = nn.value_and_grad(model, loss_fn)
    state = [model.state, opt.state]
    def get_batch(ridx_np):
        if args.mmap:
            d = {}
            for name, card, dim, u16 in feats:
                parts = np_data[name]
                out = np.empty(len(ridx_np), dtype=np.uint16 if u16 else np.uint8)
                off = 0
                for p in parts:
                    n = len(p); m = (ridx_np >= off) & (ridx_np < off + n)
                    if m.any(): out[m] = p[ridx_np[m] - off]
                    off += n
                d[name] = mx.array(out)
            return d
        return data
    nt = len(train_idx_np)
    t1 = time.time()
    step_fn = None
    if args.compile:
        @mx.compile
        def step_fn(model, opt, state, data, idx, y):
            loss, grads = loss_and_grad(model, data, idx, y)
            opt.update(model, grads)
            return loss, state
    for step in range(1, args.steps+1):
        opt.learning_rate = lr_at(step - 1)
        ridx_np = np.random.default_rng(args.seed * 1000003 + step).integers(0, nt, size=args.batch).astype(np.int32)
        idx = train_idx[mx.array(ridx_np)]
        y = q[idx].astype(mx.int32)
        d = get_batch(ridx_np)
        if args.compile:
            loss, state = step_fn(model, opt, state, d, idx, y)
            mx.eval(state)
        else:
            loss, grads = loss_and_grad(model, d, idx, y)
            opt.update(model, grads)
            mx.eval(state)
        if step % 200 == 0:
            print(f'step {step} loss {loss.item():.4f} bits {loss.item()/np.log(2):.4f} {step/(time.time()-t1):.1f} steps/s lr {opt.learning_rate.item():.2e}', flush=True)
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
    for (name, card, dim, u16), E in zip(feats, model.emb):
        out['E_'+name] = np.array(E.weight)
    for li, l in enumerate(model.layers):
        out[f'W{li}'] = np.array(l.weight); out[f'b{li}'] = np.array(l.bias)
    out['Wout'] = np.array(model.out.weight); out['bout'] = np.array(model.out.bias)
    if args.skip:
        out['Wskip'] = np.array(model.skip_proj.weight); out['bskip'] = np.array(model.skip_proj.bias)
    np.savez(args.out, **out)
    json.dump({'feats': [[n,c,d] for n,c,d,_ in feats], 'hidden': list(hidden), 'layers': len(hidden), 'residual': args.residual, 'skip': args.skip}, open(args.out + '.json', 'w'))
    print('saved', args.out, flush=True)

if __name__ == '__main__':
    main()
