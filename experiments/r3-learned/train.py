import numpy as np, time, os, sys, json, argparse

FEATS = [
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
]

FEATS_EXT = FEATS + [
 ('ema8', 45, 4), ('ema32', 45, 4), ('ema128', 45, 4), ('rstd', 16, 4),
 ('k5a', 45, 4), ('k7a', 45, 4), ('k5g', 45, 4), ('k7g', 45, 4),
 ('k9', 16385, 8), ('hpl', 14, 4), ('hpnl', 14, 4),
]
FEATS_ORACLE = FEATS_EXT + [
 ('fm16', 45, 4), ('fm64', 45, 4), ('fm256', 45, 4),
]
FEATS_SEQ2 = FEATS_EXT + [
 ('sp3', 5, 4), ('sn3', 5, 4), ('sp4', 5, 4), ('sn4', 5, 4), ('sp5', 5, 4), ('sn5', 5, 4),
 ('hp_prev', 10, 4), ('gc8', 9, 4),
]
FEATS_SEQ3 = FEATS_SEQ2 + [
 ('sp6', 5, 4), ('sn6', 5, 4), ('sp7', 5, 4), ('sn7', 5, 4), ('hp_prev2', 10, 4), ('gc4', 5, 4),
]
FEATS_SEQ4 = FEATS_SEQ3 + [
 ('sp8', 5, 4), ('sn8', 5, 4), ('sp9', 5, 4), ('sn9', 5, 4), ('sp10', 5, 4), ('sn10', 5, 4),
 ('sp11', 5, 4), ('sn11', 5, 4), ('sp12', 5, 4), ('sn12', 5, 4),
]
FEATS_R = FEATS_EXT + [
 ('rmn', 45, 4), ('rstd_all', 16, 4), ('rq10', 90, 4), ('rq50', 90, 4), ('rq90', 90, 4),
 ('rmin_all', 90, 4), ('rmax_all', 90, 4), ('rflow', 16, 4), ('rfhigh', 16, 4),
]
FEATS_EXT2 = FEATS_EXT + [
 ('q13', 90, 4), ('q14', 90, 4), ('q15', 90, 4), ('q16', 90, 4), ('q17', 90, 4), ('q18', 90, 4),
 ('q19', 90, 4), ('q20', 90, 4), ('q21', 90, 4), ('q22', 90, 4), ('q23', 90, 4), ('q24', 90, 4),
 ('med8', 90, 4), ('med16', 90, 4), ('m512', 45, 4), ('m1024', 45, 4),
 ('k11', 16385, 4), ('k13', 16385, 4), ('gc32', 33, 4),
 ('rmin', 90, 4), ('rmax', 90, 4), ('ddip', 16, 4), ('clow', 16, 4), ('chigh', 16, 4),
 ('k3a', 45, 4), ('bha', 45, 4), ('tr0', 17, 4), ('tr4', 17, 4),
]
FEATS_S8 = FEATS_EXT + [
 ('pc', 90, 8), ('nc', 90, 8), ('nc2', 90, 4), ('pc2', 90, 4),
 ('cavg', 45, 4), ('cdiff', 17, 4), ('rem8', 8, 4), ('dn8', 8, 4),
]

def load_feats(feat_dir='feats', names=None):
    data = {}
    for name, card, dim in FEATS:
        if names and name not in names: continue
        data[name] = np.load(f'{feat_dir}/{name}.npy')
    q = np.load(f'{feat_dir}/q.npy')
    read_id = np.load(f'{feat_dir}/read_id.npy')
    return data, q, read_id

class Model:
    def __init__(self, feats, hidden=128, nlayers=1, nout=89, seed=0):
        rng = np.random.default_rng(seed)
        self.feats = feats
        self.D = sum(d for _,_,d in feats)
        self.H = hidden
        self.nlayers = nlayers
        self.nout = nout
        self.E = [rng.normal(0, 0.05, size=(card, dim)).astype(np.float32) for _,card,dim in feats]
        self.W = []
        self.b = []
        din = self.D
        for l in range(nlayers):
            dout = hidden if l < nlayers-1 else hidden
            self.W.append((rng.normal(0, np.sqrt(2.0/din), size=(din, dout))).astype(np.float32))
            self.b.append(np.zeros(dout, dtype=np.float32))
            din = dout
        self.Wout = (rng.normal(0, np.sqrt(1.0/din), size=(nout, din))).astype(np.float32)
        self.bout = np.zeros(nout, dtype=np.float32)
        self.params = []
        for i,e in enumerate(self.E): self.params.append(('E', i, e))
        for i,w in enumerate(self.W): self.params.append(('W', i, w))
        for i,b in enumerate(self.b): self.params.append(('b', i, b))
        self.params.append(('Wout', 0, self.Wout))
        self.params.append(('bout', 0, self.bout))
        self.m = [np.zeros_like(p) for _,_,p in self.params]
        self.v = [np.zeros_like(p) for _,_,p in self.params]
        self.t = 0

    def forward(self, data, idx):
        xs = []
        vals = []
        for (name, card, dim), E in zip(self.feats, self.E):
            v = data[name][idx].astype(np.int64)
            vals.append(v)
            xs.append(E[v])
        x = np.concatenate(xs, axis=1)
        hs = [x]
        h = x
        for l in range(self.nlayers):
            z = h @ self.W[l] + self.b[l]
            h = np.maximum(z, 0)
            hs.append(h)
        logits = h @ self.Wout.T + self.bout
        return logits, hs, vals

    def loss_grad(self, data, idx, y):
        logits, hs, vals = self.forward(data, idx)
        B = len(y)
        mx = logits.max(axis=1, keepdims=True)
        ex = np.exp(logits - mx)
        P = ex / ex.sum(axis=1, keepdims=True)
        loss = -np.log(P[np.arange(B), y] + 1e-12).mean()
        dlogits = P
        dlogits[np.arange(B), y] -= 1.0
        dlogits /= B
        grads = {}
        h = hs[-1]
        grads['Wout'] = dlogits.T @ h
        grads['bout'] = dlogits.sum(0)
        dh = dlogits @ self.Wout
        for l in range(self.nlayers-1, -1, -1):
            dz = dh * (hs[l+1] > 0)
            grads[('W', l)] = hs[l].T @ dz
            grads[('b', l)] = dz.sum(0)
            dh = dz @ self.W[l].T
        dx = dh
        off = 0
        for fi, ((name, card, dim), E) in enumerate(zip(self.feats, self.E)):
            g = np.zeros_like(E)
            np.add.at(g, vals[fi], dx[:, off:off+dim])
            grads[('E', fi)] = g
            off += dim
        return loss, grads

    def step(self, grads, lr=1e-3, b1=0.9, b2=0.999, eps=1e-8, wd=0.0):
        self.t += 1
        bc1 = 1 - b1**self.t; bc2 = 1 - b2**self.t
        for pi, (kind, i, p) in enumerate(self.params):
            if kind == 'E': g = grads[('E', i)]
            elif kind == 'W': g = grads[('W', i)]
            elif kind == 'b': g = grads[('b', i)]
            else: g = grads[kind]
            if wd and kind in ('W','Wout','E'): g = g + wd * p
            self.m[pi] = b1*self.m[pi] + (1-b1)*g
            self.v[pi] = b2*self.v[pi] + (1-b2)*(g*g)
            mh = self.m[pi]/bc1; vh = self.v[pi]/bc2
            p -= lr * mh / (np.sqrt(vh) + eps)

def eval_bits(model, data, q, idx, batch=16384):
    tot = 0.0; n = 0
    for s in range(0, len(idx), batch):
        ii = idx[s:s+batch]
        logits, _, _ = model.forward(data, ii)
        mx = logits.max(axis=1, keepdims=True)
        lse = mx[:,0] + np.log(np.exp(logits-mx).sum(axis=1))
        y = q[ii].astype(np.int64)
        tot += (lse - logits[np.arange(len(ii)), y]).sum()
        n += len(ii)
    return tot / n / np.log(2)

if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--hidden', type=int, default=128)
    ap.add_argument('--layers', type=int, default=1)
    ap.add_argument('--steps', type=int, default=2000)
    ap.add_argument('--batch', type=int, default=4096)
    ap.add_argument('--lr', type=float, default=2e-3)
    ap.add_argument('--seed', type=int, default=0)
    ap.add_argument('--out', type=str, default='model.npz')
    ap.add_argument('--eval_every', type=int, default=500)
    ap.add_argument('--max_train', type=int, default=0)
    ap.add_argument('--feat_subset', type=str, default='')
    args = ap.parse_args()
    t0 = time.time()
    feats = FEATS
    if args.feat_subset:
        keep = set(args.feat_subset.split(','))
        feats = [f for f in FEATS if f[0] in keep]
    data, q, read_id = load_feats(names=[f[0] for f in feats])
    print('loaded', round(time.time()-t0,1), flush=True)
    test_mask = (read_id % 5) == 0
    train_idx_all = np.nonzero(~test_mask)[0]
    test_idx_all = np.nonzero(test_mask)[0]
    rng = np.random.default_rng(args.seed)
    if args.max_train and len(train_idx_all) > args.max_train:
        train_idx_all = rng.choice(train_idx_all, size=args.max_train, replace=False)
    # fixed eval subset
    eval_idx = test_idx_all[rng.choice(len(test_idx_all), size=min(500000, len(test_idx_all)), replace=False)]
    model = Model(feats, hidden=args.hidden, nlayers=args.layers, seed=args.seed)
    nparams = sum(p.size for _,_,p in model.params)
    print('params', nparams, 'D', model.D, flush=True)
    t1 = time.time()
    for step in range(1, args.steps+1):
        idx = train_idx_all[rng.integers(0, len(train_idx_all), size=args.batch)]
        y = q[idx].astype(np.int64)
        loss, grads = model.loss_grad(data, idx, y)
        model.step(grads, lr=args.lr)
        if step % 100 == 0:
            print(f'step {step} loss {loss:.4f} bits {loss/np.log(2):.4f} {step/(time.time()-t1):.1f} steps/s', flush=True)
        if step % args.eval_every == 0 or step == args.steps:
            bits = eval_bits(model, data, q, eval_idx)
            print(f'EVAL step {step} test_bits {bits:.4f} est_MB {bits*123012560/8/1e6:.2f} time {time.time()-t0:.1f}s', flush=True)
    # save
    save = {}
    for (name, card, dim), E in zip(feats, model.E):
        save['E_'+name] = E
    for l in range(model.nlayers):
        save[f'W{l}'] = model.W[l]; save[f'b{l}'] = model.b[l]
    save['Wout'] = model.Wout; save['bout'] = model.bout
    np.savez(args.out, **save)
    print('saved', args.out)
