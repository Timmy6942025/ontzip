import numpy as np, struct, sys, argparse, json, os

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

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--model', required=True)
    ap.add_argument('--feat_dirs', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--pct', type=float, default=100.0)
    ap.add_argument('--calib_n', type=int, default=200000)
    ap.add_argument('--eval_n', type=int, default=500000)
    ap.add_argument('--gmean_dir', default='feats_t20')
    args = ap.parse_args()
    meta = json.load(open(args.model + '.json'))
    feats = [(n, c, d) for n, c, d in meta['feats']]
    E, layers, Wout, bout = load_model_npz(args.model, feats)
    dirs = args.feat_dirs.split(',')
    # load q and read_id across dirs
    qs = [np.load(f'{d}/q.npy') for d in dirs]
    rids = [np.load(f'{d}/read_id.npy') + 100000*di for di, d in enumerate(dirs)]
    q = np.concatenate(qs); read_id = np.concatenate(rids)
    train_idx = np.nonzero((read_id % 5) != 0)[0]
    test_idx = np.nonzero((read_id % 5) == 0)[0]
    rng = np.random.default_rng(0)
    calib_idx = rng.choice(train_idx, size=min(args.calib_n, len(train_idx)), replace=False); calib_idx.sort()
    ev = rng.choice(test_idx, size=min(args.eval_n, len(test_idx)), replace=False); ev.sort()
    def load_feat(name, idx):
        parts = []
        off = 0
        for d in dirs:
            a = np.load(f'{d}/{name}.npy', mmap_mode='r')
            parts.append((off, off + len(a), a)); off += len(a)
        out = np.empty(len(idx), dtype=np.uint16)
        for s, e, a in parts:
            m = (idx >= s) & (idx < e)
            if m.any(): out[m] = a[idx[m] - s]
        return out
    # quantize embeddings per table
    E_q = []; E_s = []
    for e in E:
        mx = np.abs(e).max()
        s = (mx / 127.0) if mx > 0 else 1.0
        qq = np.clip(np.round(e / s), -127, 127).astype(np.int8)
        E_q.append(qq); E_s.append(np.float32(s))
    col_scale = np.concatenate([np.full(dim, E_s[i], dtype=np.float32) for i, (_,_,dim) in enumerate(feats)])
    W0, b0 = layers[0]
    W0_eff = W0 * col_scale[None, :]
    s_W0 = np.maximum(np.abs(W0_eff).max(axis=1) / 127.0, 1e-12).astype(np.float32)
    W0_q = np.clip(np.round(W0_eff / s_W0[:,None]), -127, 127).astype(np.int8)
    # calibration activations (quantized path)
    xs = []
    for (name, card, dim), eq in zip(feats, E_q):
        v = load_feat(name, calib_idx).astype(np.int64)
        xs.append(eq[v].astype(np.float32))
    xq = np.concatenate(xs, axis=1)
    z1 = xq @ W0_eff.T + b0
    h1 = np.maximum(z1, 0)
    s_h1 = np.float32(np.percentile(h1, args.pct) / 127.0) if args.pct < 100 else np.float32(h1.max() / 127.0)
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
        s_h = np.float32(np.percentile(h, args.pct) / 127.0) if args.pct < 100 else np.float32(h.max() / 127.0)
        h_q = np.clip(np.round(h / s_h), 0, 127).astype(np.int8)
        qlayers.append((Wl_q, s_Wl, bl))
        hlast_q = h_q; s_hlast = s_h
    Wout_eff = Wout * s_hlast
    s_Wout = np.maximum(np.abs(Wout_eff).max(axis=1) / 127.0, 1e-12).astype(np.float32)
    Wout_q = np.clip(np.round(Wout_eff / s_Wout[:,None]), -127, 127).astype(np.int8)
    out_q = (Wout_q, s_Wout, bout)
    s_h2 = s_hlast if len(layers) > 1 else np.float32(1.0)
    # evaluate quantized on eval
    def eval_quant(idx):
        xs = []
        for (name, card, dim), eq in zip(feats, E_q):
            v = load_feat(name, idx).astype(np.int64)
            xs.append(eq[v].astype(np.int32))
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
    bits = eval_quant(ev)
    print('quantized eval bits/qual', bits)
    # float reference
    xs = []
    for (name, card, dim), e in zip(feats, E):
        v = load_feat(name, ev).astype(np.int64)
        xs.append(e[v])
    x = np.concatenate(xs, axis=1)
    h = x
    for Wl, bl in layers:
        h = np.maximum(h @ Wl.T + bl, 0)
    logits = h @ Wout.T + bout
    mx = logits.max(1, keepdims=True)
    lse = mx[:,0] + np.log(np.exp(logits-mx).sum(1))
    y = q[ev].astype(np.int64)
    print('float32 eval bits/qual', ((lse - logits[np.arange(len(y)), y])/np.log(2)).mean())
    # write model file
    g5 = np.fromfile(f'{args.gmean_dir}/gmean5.bin', dtype=np.float32)
    g7 = np.fromfile(f'{args.gmean_dir}/gmean7.bin', dtype=np.float32)
    gm3 = np.fromfile(f'{args.gmean_dir}/gm3.bin', dtype=np.float32)
    gmbh = np.fromfile(f'{args.gmean_dir}/gmbh.bin', dtype=np.float32)
    with open(args.out, 'wb') as f:
        f.write(b'BAMQ')
        f.write(struct.pack('<IIIII', len(feats), sum(d for _,_,d in feats), qlayers[0][0].shape[0], qlayers[1][0].shape[0] if len(qlayers)>1 else 0, out_q[0].shape[0]))
        for (name, card, dim), qq, s in zip(feats, E_q, E_s):
            f.write(struct.pack('<IIf', card, dim, float(s)))
        for qq in E_q: f.write(qq.tobytes())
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
            f.write(struct.pack('<II', H, pad)); f.write(Wp.tobytes()); f.write(sW.astype(np.float32).tobytes()); f.write(b.astype(np.float32).tobytes())
        Wq, sW, b = out_q
        H, Din = Wq.shape
        pad = H2pad if len(qlayers) > 1 else H1pad
        Wp = padcols(Wq, pad)
        f.write(struct.pack('<II', H, pad)); f.write(Wp.tobytes()); f.write(sW.astype(np.float32).tobytes()); f.write(b.astype(np.float32).tobytes())
        for arr in (g5, g7, gm3, gmbh):
            f.write(struct.pack('<I', len(arr))); f.write(arr.astype(np.float32).tobytes())
    print('model size', os.path.getsize(args.out))

if __name__ == '__main__':
    main()
