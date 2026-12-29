#!/usr/bin/env python3
"""Evaluate one or more float .npz / quantized .bamq models on combined or
per-corpus test splits of feature dirs. Supports logit ensembles."""
import numpy as np, struct, argparse, json, time

def load_npz(path):
    w = np.load(path)
    meta = json.load(open(path + '.json'))
    feats = [(n, c, d) for n, c, d in meta['feats']]
    E = [w['E_' + n].astype(np.float32) for n, _, _ in feats]
    layers = []; li = 0
    while f'W{li}' in w.files:
        layers.append((w[f'W{li}'].astype(np.float32), w[f'b{li}'].astype(np.float32))); li += 1
    Wout = w['Wout'].astype(np.float32); bout = w['bout'].astype(np.float32)
    return {'kind': 'float', 'feats': feats, 'E': E, 'layers': layers, 'Wout': Wout, 'bout': bout}

def load_bamq(path):
    buf = open(path, 'rb').read(); assert buf[:4] == b'BAMQ'
    nfeat, D, H1, H2, nout = struct.unpack_from('<IIIII', buf, 4); p = 24
    feats = []
    for i in range(nfeat):
        card, dim, sc = struct.unpack_from('<IIf', buf, p); p += 12
        feats.append((f'f{i}', card, dim, sc))
    # names come from manifest of first feat dir
    E = []
    for i, (nm, card, dim, sc) in enumerate(feats):
        a = np.frombuffer(buf, dtype=np.int8, count=card * dim, offset=p).reshape(card, dim).astype(np.float32)
        E.append(a); p += card * dim
    s_h1, s_h2 = struct.unpack_from('<ff', buf, p); p += 8
    def read_layer(p, H, Din):
        Hh, Dp = struct.unpack_from('<II', buf, p); p += 8
        assert Hh == H and Dp == Din, (Hh, H, Dp, Din)
        W = np.frombuffer(buf, dtype=np.int8, count=H * Dp, offset=p).reshape(H, Dp).astype(np.float32); p += H * Dp
        sW = np.frombuffer(buf, dtype=np.float32, count=H, offset=p).copy(); p += 4 * H
        b = np.frombuffer(buf, dtype=np.float32, count=H, offset=p).copy(); p += 4 * H
        return W, sW, b, p
    Dpad = (D + 15) & ~15; H1pad = (H1 + 15) & ~15; H2pad = (H2 + 15) & ~15 if H2 > 0 else 0
    layers = []; W0, sW0, b0, p = read_layer(p, H1, Dpad); layers.append(('q', W0, sW0, b0, s_h1))
    if H2 > 0:
        W1, sW1, b1, p = read_layer(p, H2, H1pad); layers.append(('q', W1, sW1, b1, s_h2))
    Wout, sWout, bout, p = read_layer(p, nout, H2pad if H2 > 0 else H1pad)
    return {'kind': 'quant', 'feats': feats, 'E': E, 'layers': layers, 'Wout': Wout, 'sWout': sWout, 'bout': bout,
            'Dpad': Dpad, 'H1pad': H1pad, 'H2pad': H2pad, 'nout': nout, 's_h1': s_h1, 's_h2': s_h2}

def load_model(path, feat_names):
    m = load_bamq(path) if path.endswith('.bamq') else load_npz(path)
    if m['kind'] == 'quant':
        m['feats'] = [(feat_names[i], c, d) for i, (_, c, d, _) in enumerate(m['feats'])]
    return m

def forward(m, x):
    if m['kind'] == 'float':
        h = x
        for W, b in m['layers']:
            h = np.maximum(h @ W.T + b, 0)
        return h @ m['Wout'].T + m['bout']
    h = x
    for li, (_, W, sW, b, sh) in enumerate(m['layers']):
        z = (h @ W.T) * sW[None, :] + b[None, :]
        h = np.maximum(z, 0)
        h = np.clip(np.round(h / sh), 0, 127)
        pad = m['H1pad'] if li == 0 else m['H2pad']
        if h.shape[1] < pad:
            h = np.concatenate([h, np.zeros((len(h), pad - h.shape[1]), dtype=np.float32)], axis=1)
    logits = (h @ m['Wout'].T) * m['sWout'][None, :] + m['bout'][None, :]
    return logits

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--models', required=True)
    ap.add_argument('--weights', default='')
    ap.add_argument('--feat_dirs', required=True)
    ap.add_argument('--n', type=int, default=300000)
    ap.add_argument('--split', default='test')
    ap.add_argument('--seed', type=int, default=0)
    args = ap.parse_args()
    t0 = time.time()
    dirs = args.feat_dirs.split(',')
    names = [l.split()[0] for l in open(f'{dirs[0]}/manifest.txt')]
    model_paths = args.models.split(',')
    models = [load_model(p, names) for p in model_paths]
    weights = [float(x) for x in args.weights.split(',')] if args.weights else [1.0] * len(models)
    # load q/rid
    qs = [np.load(f'{d}/q.npy') for d in dirs]
    rids = [np.load(f'{d}/read_id.npy') + 100000 * di for di, d in enumerate(dirs)]
    q = np.concatenate(qs); rid = np.concatenate(rids)
    offs = np.cumsum([0] + [len(x) for x in qs])
    if args.split == 'test': base_idx = np.nonzero((rid % 5) == 0)[0]
    elif args.split == 'train': base_idx = np.nonzero((rid % 5) != 0)[0]
    else: base_idx = np.arange(len(q))
    if args.n and len(base_idx) > args.n:
        rng = np.random.default_rng(args.seed)
        idx = np.sort(rng.choice(base_idx, size=args.n, replace=False))
    else:
        idx = base_idx
    feats = models[0]['feats']
    assert all([(n, c, d) for n, c, d in m['feats']] == feats for m in models)
    B = 16384
    tot = 0.0; per = np.zeros(len(dirs)); cnt = np.zeros(len(dirs)); n_all = 0
    # preload feature arrays as memmaps per dir
    arrs = {}
    for name, card, dim in feats:
        arrs[name] = [np.load(f'{d}/{name}.npy', mmap_mode='r') for d in dirs]
    for s in range(0, len(idx), B):
        ii = idx[s:s + B]
        # gather per feature across dirs
        xparts = []
        # determine per-sample dir index (assume sorted idx, handle boundaries)
        for fi, (name, card, dim) in enumerate(feats):
            col = np.empty(len(ii), dtype=np.int64)
            for di in range(len(dirs)):
                m = (ii >= offs[di]) & (ii < offs[di + 1])
                if m.any():
                    v = arrs[name][di][ii[m] - offs[di]].astype(np.int64)
                    col[m] = np.minimum(v, card - 1)
            xparts.append(col)
        # gather embeddings per model (different E if feats differ in dims? same)
        logits_sum = None
        for mi, m in enumerate(models):
            xs = [m['E'][fi][xparts[fi]] for fi in range(len(feats))]
            x = np.concatenate(xs, axis=1).astype(np.float32)
            if m['kind'] == 'quant':
                D = x.shape[1]
                if D < m['Dpad']: x = np.concatenate([x, np.zeros((len(ii), m['Dpad'] - D), dtype=np.float32)], axis=1)
            lg = forward(m, x)
            logits_sum = lg * weights[mi] if logits_sum is None else logits_sum + lg * weights[mi]
        logits = logits_sum
        y = q[ii].astype(np.int64)
        mx = logits.max(1, keepdims=True); lse = mx[:, 0] + np.log(np.exp(logits - mx).sum(1))
        loss = (lse - logits[np.arange(len(y)), y]) / np.log(2)
        tot += loss.sum(); n_all += len(y)
        for di in range(len(dirs)):
            m = (ii >= offs[di]) & (ii < offs[di + 1])
            if m.any(): per[di] += loss[m].sum(); cnt[di] += m.sum()
    line = f'models={args.models} weights={weights} n={n_all}: combined {tot/n_all:.5f}'
    for di, d in enumerate(dirs):
        line += f'  {d.split("/")[-1]} {per[di]/max(1,cnt[di]):.5f} (n={int(cnt[di])})'
    print(line, f'({time.time()-t0:.1f}s)')

if __name__ == '__main__':
    main()
