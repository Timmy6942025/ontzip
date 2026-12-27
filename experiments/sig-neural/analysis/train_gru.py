import numpy as np, time, sys

D = "/tmp/sig_neural"
NF = 85
NSYM = 144
# selected feature columns for GRU input
COLS = [0, 1, 17, 18, 19, 21, 22, 27, 52, 65, 67, 83]
DIN = len(COLS)

def load(split):
    feat = np.fromfile(f"{D}/{split}_feat.bin", dtype=np.float32).reshape(-1, NF)
    sym = np.fromfile(f"{D}/{split}_sym.bin", dtype=np.uint8).astype(np.int64)
    return feat, sym

def sigmoid(x):
    return 1.0 / (1.0 + np.exp(-np.clip(x, -30, 30)))

def main():
    H = int(sys.argv[1]) if len(sys.argv) > 1 else 48
    T = int(sys.argv[2]) if len(sys.argv) > 2 else 64
    epochs = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    B = 128
    warm = 8
    t0 = time.time()
    feat, sym = load("train2")
    vfeat, vsym = load("val2")
    print(f"loaded {feat.shape} in {time.time()-t0:.1f}s", flush=True)
    rng = np.random.default_rng(42)
    # params
    def init(shape, scale): return (rng.normal(0, scale, shape)).astype(np.float32)
    Wz = init((DIN, H), np.sqrt(2.0 / (DIN + H))); Uz = init((H, H), np.sqrt(1.0 / H)); bz = np.zeros(H, dtype=np.float32)
    Wr = init((DIN, H), np.sqrt(2.0 / (DIN + H))); Ur = init((H, H), np.sqrt(1.0 / H)); br = np.zeros(H, dtype=np.float32)
    Wn = init((DIN, H), np.sqrt(2.0 / (DIN + H))); Un = init((H, H), np.sqrt(1.0 / H)); bn = np.zeros(H, dtype=np.float32)
    Wo = init((H, NSYM), np.sqrt(1.0 / H)) * 0.1; bo = np.zeros(NSYM, dtype=np.float32)
    params = [Wz, Uz, bz, Wr, Ur, br, Wn, Un, bn, Wo, bo]
    m = [np.zeros_like(p) for p in params]; v = [np.zeros_like(p) for p in params]
    step = 0
    lr = 3e-3
    n = len(sym)
    # sequence starts: sample random start indices in [0, n-T-1]
    nseq = (n - T - 1) // T
    best = 1e9
    for ep in range(epochs):
        starts = rng.integers(0, n - T - 2, size=nseq)
        perm = rng.permutation(nseq)
        tot_ce = 0.0; nb = 0
        t1 = time.time()
        for bi in range(0, nseq, B):
            idx = starts[perm[bi:bi+B]]
            if len(idx) < 2: continue
            b = len(idx)
            # build X (b, T, DIN), Y (b, T) = sym at t+1
            X = np.empty((b, T, DIN), dtype=np.float32)
            Y = np.empty((b, T), dtype=np.int64)
            for k in range(b):
                s = idx[k]
                X[k] = feat[s:s+T][:, COLS]
                Y[k] = sym[s+1:s+T+1]
            # forward
            h = np.zeros((b, H), dtype=np.float32)
            hs = np.empty((b, T, H), dtype=np.float32)
            hprev = np.empty((b, T, H), dtype=np.float32)
            zs = np.empty((b, T, H), dtype=np.float32)
            rs = np.empty((b, T, H), dtype=np.float32)
            ns = np.empty((b, T, H), dtype=np.float32)
            ps = np.empty((b, T, NSYM), dtype=np.float32)
            for t in range(T):
                xt = X[:, t, :]
                hp = h
                z = sigmoid(xt @ Wz + hp @ Uz + bz)
                r = sigmoid(xt @ Wr + hp @ Ur + br)
                rh = r * hp
                nn = np.tanh(xt @ Wn + rh @ Un + bn)
                h = (1.0 - z) * hp + z * nn
                logits = h @ Wo + bo
                logits -= logits.max(axis=1, keepdims=True)
                e = np.exp(logits); p = e / e.sum(axis=1, keepdims=True)
                hprev[:, t] = hp; zs[:, t] = z; rs[:, t] = r; ns[:, t] = nn; hs[:, t] = h; ps[:, t] = p
            # loss (t >= warm)
            ce = 0.0
            for t in range(warm, T):
                ce += -np.log(ps[:, t, :][np.arange(b), Y[:, t]] + 1e-30).mean()
            ce /= (T - warm)
            tot_ce += ce * b; nb += b
            # backward
            gWz = np.zeros_like(Wz); gUz = np.zeros_like(Uz); gbz = np.zeros_like(bz)
            gWr = np.zeros_like(Wr); gUr = np.zeros_like(Ur); gbr = np.zeros_like(br)
            gWn = np.zeros_like(Wn); gUn = np.zeros_like(Un); gbn = np.zeros_like(bn)
            gWo = np.zeros_like(Wo); gbo = np.zeros_like(bo)
            dh_next = np.zeros((b, H), dtype=np.float32)
            scale = 1.0 / (b * (T - warm))
            for t in range(T - 1, -1, -1):
                xt = X[:, t, :]
                hp = hprev[:, t]; z = zs[:, t]; r = rs[:, t]; nn = ns[:, t]; h = hs[:, t]
                if t >= warm:
                    dlogits = ps[:, t, :].copy()
                    dlogits[np.arange(b), Y[:, t]] -= 1.0
                    dlogits *= scale
                    gWo += h.T @ dlogits; gbo += dlogits.sum(axis=0)
                    dh = dlogits @ Wo.T + dh_next
                else:
                    dh = dh_next
                dz = dh * (nn - hp)
                dn = dh * z
                da_n = dn * (1.0 - nn * nn)
                rh = r * hp
                gWn += xt.T @ da_n; gUn += rh.T @ da_n; gbn += da_n.sum(axis=0)
                drh = da_n @ Un.T
                dr = drh * hp
                dhp_from_r = drh * r
                da_r = dr * r * (1.0 - r)
                gWr += xt.T @ da_r; gUr += hp.T @ da_r; gbr += da_r.sum(axis=0)
                da_z = dz * z * (1.0 - z)
                gWz += xt.T @ da_z; gUz += hp.T @ da_z; gbz += da_z.sum(axis=0)
                dh_next = dh * (1.0 - z) + da_z @ Uz.T + da_r @ Ur.T + dhp_from_r
            grads = [gWz, gUz, gbz, gWr, gUr, gbr, gWn, gUn, gbn, gWo, gbo]
            step += 1
            lr_t = lr * (0.5 ** (ep / 4.0))
            for k in range(len(params)):
                m[k] = 0.9 * m[k] + 0.1 * grads[k]
                v[k] = 0.999 * v[k] + 0.001 * (grads[k] * grads[k])
                mh = m[k] / (1 - 0.9 ** step); vh = v[k] / (1 - 0.999 ** step)
                params[k] -= lr_t * mh / (np.sqrt(vh) + 1e-8)
        # validation on fixed sequences
        vstarts = np.linspace(0, len(vsym) - T - 2, 400).astype(np.int64)
        vce = eval_gru(vfeat, vsym, vstarts, T, warm, H, Wz, Uz, bz, Wr, Ur, br, Wn, Un, bn, Wo, bo)
        vbits = vce / np.log(2)
        print(f"epoch {ep}: train CE {tot_ce/nb/np.log(2):.4f} bits, val CE {vbits:.4f} bits (total {vbits+1.0817:.4f}), {time.time()-t1:.1f}s", flush=True)
        if vbits < best:
            best = vbits
            np.savez(f"{D}/gru_best.npz", Wz=Wz, Uz=Uz, bz=bz, Wr=Wr, Ur=Ur, br=br, Wn=Wn, Un=Un, bn=bn, Wo=Wo, bo=bo, H=H, T=T, warm=warm)
    print(f"best val CE {best:.4f} bits (total {best+1.0817:.4f})")

def eval_gru(feat, sym, starts, T, warm, H, Wz, Uz, bz, Wr, Ur, br, Wn, Un, bn, Wo, bo):
    b = len(starts)
    X = np.empty((b, T, DIN), dtype=np.float32)
    Y = np.empty((b, T), dtype=np.int64)
    for k in range(b):
        s = starts[k]
        X[k] = feat[s:s+T][:, COLS]
        Y[k] = sym[s+1:s+T+1]
    h = np.zeros((b, H), dtype=np.float32)
    tot = 0.0
    for t in range(T):
        xt = X[:, t, :]
        z = sigmoid(xt @ Wz + h @ Uz + bz)
        r = sigmoid(xt @ Wr + h @ Ur + br)
        nn = np.tanh(xt @ Wn + (r * h) @ Un + bn)
        h = (1.0 - z) * h + z * nn
        if t >= warm:
            logits = h @ Wo + bo
            logits -= logits.max(axis=1, keepdims=True)
            e = np.exp(logits); p = e / e.sum(axis=1, keepdims=True)
            tot += -np.log(p[np.arange(b), Y[:, t]] + 1e-30).mean()
    return tot / (T - warm)

if __name__ == "__main__":
    main()
