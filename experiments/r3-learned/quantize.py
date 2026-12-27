import numpy as np, struct, sys, argparse
from train import FEATS, FEATS_EXT, FEATS_EXT2, FEATS_SEQ3

def load_model_npz(path, feats):
    w = np.load(path)
    E = [w['E_'+name].astype(np.float32) for name,_,_ in feats]
    layers = []
    li = 0
    while f'W{li}' in w.files:
        layers.append((w[f'W{li}'].astype(np.float32), w[f'b{li}'].astype(np.float32)))
        li += 1
    Wout = w['Wout'].astype(np.float32); bout = w['bout'].astype(np.float32)
    return E, layers, Wout, bout

def quantize(feats, E, layers, Wout, bout, calib_idx, feat_dir='feats', pct=100.0):
    # load calibration features
    xs = []
    for (name, card, dim), e in zip(feats, E):
        v = np.load(f'{feat_dir}/{name}.npy', mmap_mode='r')[calib_idx].astype(np.int64)
        xs.append(e[v])
    x = np.concatenate(xs, axis=1)  # (N, D)
    # quantize embeddings per table
    E_q = []; E_s = []
    for e in E:
        mx = np.abs(e).max()
        s = (mx / 127.0) if mx > 0 else 1.0
        q = np.clip(np.round(e / s), -127, 127).astype(np.int8)
        E_q.append(q); E_s.append(np.float32(s))
    # build W0_eff with per-table scales folded
    D = x.shape[1]
    col_scale = np.concatenate([np.full(dim, E_s[i], dtype=np.float32) for i, (_,_,dim) in enumerate(feats)])
    W0, b0 = layers[0]
    W0_eff = W0 * col_scale[None, :]
    s_W0 = np.maximum(np.abs(W0_eff).max(axis=1) / 127.0, 1e-12).astype(np.float32)
    W0_q = np.clip(np.round(W0_eff / s_W0[:,None]), -127, 127).astype(np.int8)
    # quantized input x_q
    xq = np.concatenate([eq[v].astype(np.float32) for (name, card, dim), eq in zip(feats, E_q) for v in [np.load(f'{feat_dir}/{name}.npy', mmap_mode='r')[calib_idx].astype(np.int64)]], axis=1)
    # activation h1 (quantized path)
    z1 = xq @ W0_eff.T + b0
    h1 = np.maximum(z1, 0)
    s_h1 = np.float32(np.percentile(h1, pct) / 127.0) if pct < 100 else np.float32(h1.max() / 127.0)
    h1_q = np.clip(np.round(h1 / s_h1), 0, 127).astype(np.int8)
    qlayers = [(W0_q, s_W0, b0)]
    hlast_q = h1_q; s_hlast = s_h1
    for li in range(1, len(layers)):
        Wl, bl = layers[li]
        Wl_eff = Wl * s_hlast
        s_Wl = np.maximum(np.abs(Wl_eff).max(axis=1) / 127.0, 1e-12).astype(np.float32)
        Wl_q = np.clip(np.round(Wl_eff / s_Wl[:,None]), -127, 127).astype(np.int8)
        z = hlast_q.astype(np.float32) @ (Wl_q.astype(np.float32) * s_Wl[:,None]).T + bl
        h = np.maximum(z, 0)
        s_h = np.float32(np.percentile(h, pct) / 127.0) if pct < 100 else np.float32(h.max() / 127.0)
        h_q = np.clip(np.round(h / s_h), 0, 127).astype(np.int8)
        qlayers.append((Wl_q, s_Wl, bl))
        hlast_q = h_q; s_hlast = s_h
    Wout_eff = Wout * s_hlast
    s_Wout = np.maximum(np.abs(Wout_eff).max(axis=1) / 127.0, 1e-12).astype(np.float32)
    Wout_q = np.clip(np.round(Wout_eff / s_Wout[:,None]), -127, 127).astype(np.int8)
    return E_q, E_s, qlayers, (Wout_q, s_Wout, bout), (s_h1, s_hlast)

def save_model(path, feats, E_q, E_s, qlayers, out_q, s_h1, s_h2, gmean5, gmean7):
    with open(path, 'wb') as f:
        f.write(b'R3MQ')
        f.write(struct.pack('<IIIII', len(feats), sum(d for _,_,d in feats), qlayers[0][0].shape[0], qlayers[1][0].shape[0] if len(qlayers)>1 else 0, out_q[0].shape[0]))
        for (name, card, dim), q, s in zip(feats, E_q, E_s):
            f.write(struct.pack('<IIf', card, dim, float(s)))
        for q in E_q:
            f.write(q.tobytes())
        f.write(struct.pack('<ff', float(s_h1), float(s_h2)))
        def padcols(W, n):
            if W.shape[1] == n: return W
            out = np.zeros((W.shape[0], n), dtype=np.int8); out[:, :W.shape[1]] = W; return out
        Dpad = (sum(d for _,_,d in feats) + 15) & ~15
        H1pad = (qlayers[0][0].shape[0] + 15) & ~15
        H2pad = (qlayers[1][0].shape[0] + 15) & ~15 if len(qlayers) > 1 else 0
        for li, (Wq, sW, b) in enumerate(qlayers):
            H, Din = Wq.shape
            pad = Dpad if li == 0 else H1pad
            Wp = padcols(Wq, pad)
            f.write(struct.pack('<II', H, pad))
            f.write(Wp.tobytes())
            f.write(sW.astype(np.float32).tobytes())
            f.write(b.astype(np.float32).tobytes())
        Wq, sW, b = out_q
        H, Din = Wq.shape
        pad = H2pad if len(qlayers) > 1 else H1pad
        Wp = padcols(Wq, pad)
        f.write(struct.pack('<II', H, pad))
        f.write(Wp.tobytes())
        f.write(sW.astype(np.float32).tobytes())
        f.write(b.astype(np.float32).tobytes())
        f.write(struct.pack('<I', len(gmean5))); f.write(gmean5.astype(np.float32).tobytes())
        f.write(struct.pack('<I', len(gmean7))); f.write(gmean7.astype(np.float32).tobytes())

def eval_quant(feats, E_q, E_s, qlayers, out_q, s_h1, s_h2, idx, q, feat_dir='feats'):
    xs = []
    for (name, card, dim), e, s in zip(feats, E_q, E_s):
        v = np.load(f'{feat_dir}/{name}.npy', mmap_mode='r')[idx].astype(np.int64)
        xs.append(e[v].astype(np.int32))
    x = np.concatenate(xs, axis=1)
    h = x
    for li, (Wq, sW, b) in enumerate(qlayers):
        acc = h @ Wq.astype(np.int32).T
        z = acc.astype(np.float32) * sW[None,:] + b[None,:]
        h = np.maximum(z, 0)
        sh = s_h1 if li == 0 else s_h2
        h = np.clip(np.round(h / sh), 0, 127).astype(np.int32)
    Wq, sW, b = out_q
    acc = h @ Wq.astype(np.int32).T
    logits = acc.astype(np.float32) * sW[None,:] + b[None,:]
    mx = logits.max(1, keepdims=True)
    lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
    y = q[idx].astype(np.int64)
    return ((lse - logits[np.arange(len(y)), y])/np.log(2)).mean()

if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--model', default='m_ext_big.npz')
    ap.add_argument('--featset', default='ext')
    ap.add_argument('--out', default='model_q.bin')
    ap.add_argument('--pct', type=float, default=100.0)
    ap.add_argument('--eval_n', type=int, default=500000)
    args = ap.parse_args()
    feats = {'base': FEATS, 'ext': FEATS_EXT, 'ext2': FEATS_EXT2, 'seq3': FEATS_SEQ3}[args.featset]
    E, layers, Wout, bout = load_model_npz(args.model, feats)
    q = np.load('feats/q.npy'); read_id = np.load('feats/read_id.npy')
    rng = np.random.default_rng(0)
    train_idx = np.nonzero((read_id % 5) != 0)[0]
    test_idx = np.nonzero((read_id % 5) == 0)[0]
    calib_idx = rng.choice(train_idx, size=200000, replace=False); calib_idx.sort()
    E_q, E_s, qlayers, out_q, (s_h1, s_h2) = quantize(feats, E, layers, Wout, bout, calib_idx, pct=args.pct)
    g5 = np.fromfile('gmean5.bin', dtype=np.float32); g7 = np.fromfile('gmean7.bin', dtype=np.float32)
    save_model(args.out, feats, E_q, E_s, qlayers, out_q, s_h1, s_h2, g5, g7)
    import os
    print('model_q size', os.path.getsize(args.out))
    ev = rng.choice(test_idx, size=args.eval_n, replace=False); ev.sort()
    bits = eval_quant(feats, E_q, E_s, qlayers, out_q, s_h1, s_h2, ev, q)
    print('quantized test bits', bits, 'est_MB', bits*123012560/8/1e6)
    # float32 reference
    xs = []
    for (name, card, dim), e in zip(feats, E):
        v = np.load(f'feats/{name}.npy', mmap_mode='r')[ev].astype(np.int64)
        xs.append(e[v])
    x = np.concatenate(xs, axis=1)
    h = x
    for Wl, bl in layers:
        h = np.maximum(h @ Wl.T + bl, 0)
    logits = h @ Wout.T + bout
    mx = logits.max(1, keepdims=True)
    lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
    y = q[ev].astype(np.int64)
    print('float32 test bits', ((lse - logits[np.arange(len(y)), y])/np.log(2)).mean())
