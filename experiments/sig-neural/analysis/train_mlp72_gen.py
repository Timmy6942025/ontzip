import numpy as np, time, sys

D = "/tmp/sig_neural"
NF = 44
NSYM = 72

def sym72_of(r):
    a = np.abs(r.astype(np.int32)); neg = (r < 0).astype(np.int32)
    sym = np.zeros_like(a); eb = np.zeros_like(a)
    m = a <= 3; sym[m] = np.where(a[m] == 0, 0, 1 + (a[m] - 1) * 2 + neg[m])
    for k in range(8):
        lo = 4 * ((1 << (k + 1)) - 1); w = 2 << k; hi = lo + 4 * w; base = 7 + 8 * k
        m = (a >= lo) & (a < hi); d = a[m] - lo
        sym[m] = base + (d // w) * 2 + neg[m]; eb[m] = k + 1
    m = a >= 2044; sym[m] = 71; eb[m] = 16
    return sym.astype(np.uint8), eb.astype(np.uint8)

def load(prefix):
    feat = np.fromfile(f"{prefix}_feat.bin", dtype=np.float32).reshape(-1, NF)
    ctx = np.fromfile(f"{prefix}_ctx.bin", dtype=np.uint16).astype(np.int64)
    res = np.fromfile(f"{prefix}_res.bin", dtype=np.int16)
    sym, eb = sym72_of(res)
    return feat, sym.astype(np.int64), ctx, eb

def softmax_ce(logits, y):
    m = logits.max(axis=1, keepdims=True); e = np.exp(logits - m); s = e.sum(axis=1, keepdims=True); p = e / s
    return -(np.log(p[np.arange(len(y)), y] + 1e-30)).mean(), p

def eval_mlp(feat, sym, ctx, W1, b1, W2, b2, W3, b3, E, bs=65536):
    n = len(sym); tot = 0.0
    for i in range(0, n, bs):
        x = np.concatenate([feat[i:i+bs], E[ctx[i:i+bs]]], axis=1)
        h1 = np.maximum(x @ W1 + b1, 0); h2 = np.maximum(h1 @ W2 + b2, 0); logits = h2 @ W3 + b3
        ce, _ = softmax_ce(logits, sym[i:i+bs]); tot += ce * len(x)
    return tot / n

def main():
    tr = sys.argv[1] if len(sys.argv) > 1 else f"{D}/tr100"
    va = sys.argv[2] if len(sys.argv) > 2 else f"{D}/va140"
    H1 = int(sys.argv[3]) if len(sys.argv) > 3 else 48
    H2 = int(sys.argv[4]) if len(sys.argv) > 4 else 48
    epochs = int(sys.argv[5]) if len(sys.argv) > 5 else 10
    out = sys.argv[6] if len(sys.argv) > 6 else f"{D}/mlp72_tr100_best.npz"
    feat, sym, ctx, eb = load(tr); vfeat, vsym, vctx, veb = load(va)
    print(f"train {feat.shape} val {vfeat.shape} avg eb train {eb.mean():.4f} val {veb.mean():.4f}", flush=True)
    EDIM = 8; rng = np.random.default_rng(1234); nin = NF + EDIM
    W1 = rng.normal(0, np.sqrt(2.0 / nin), (nin, H1)).astype(np.float32); b1 = np.zeros(H1, dtype=np.float32)
    W2 = rng.normal(0, np.sqrt(2.0 / H1), (H1, H2)).astype(np.float32); b2 = np.zeros(H2, dtype=np.float32)
    W3 = rng.normal(0, np.sqrt(1.0 / H2), (H2, NSYM)).astype(np.float32) * 0.1; b3 = np.zeros(NSYM, dtype=np.float32)
    E = rng.normal(0, 0.05, (1080, EDIM)).astype(np.float32)
    params = [W1, b1, W2, b2, W3, b3, E]; m = [np.zeros_like(p) for p in params]; v = [np.zeros_like(p) for p in params]
    lr = 3e-3; bs = 4096; n = len(sym); step = 0; best = 1e9
    for ep in range(epochs):
        perm = rng.permutation(n); tot = 0.0; t1 = time.time()
        for i in range(0, n, bs):
            idx = perm[i:i+bs]
            x = np.concatenate([feat[idx], E[ctx[idx]]], axis=1); y = sym[idx]
            z1 = x @ W1 + b1; h1 = np.maximum(z1, 0); z2 = h1 @ W2 + b2; h2 = np.maximum(z2, 0); logits = h2 @ W3 + b3
            ce, p = softmax_ce(logits, y); tot += ce * len(idx)
            g = p; g[np.arange(len(idx)), y] -= 1.0; g /= len(idx)
            gW3 = h2.T @ g; gb3 = g.sum(axis=0); gh2 = g @ W3.T; gh2[z2 <= 0] = 0
            gW2 = h1.T @ gh2; gb2 = gh2.sum(axis=0); gh1 = gh2 @ W2.T; gh1[z1 <= 0] = 0
            gW1 = x.T @ gh1; gb1 = gh1.sum(axis=0)
            gx = gh1 @ W1.T
            gE = np.zeros_like(E)
            for d in range(EDIM): gE[:, d] = np.bincount(ctx[idx], weights=gx[:, NF + d], minlength=1080)
            grads = [gW1, gb1, gW2, gb2, gW3, gb3, gE]; step += 1; lr_t = lr * (0.5 ** (ep / 4.0))
            for k in range(len(params)):
                m[k] = 0.9 * m[k] + 0.1 * grads[k]; v[k] = 0.999 * v[k] + 0.001 * (grads[k] * grads[k])
                mh = m[k] / (1 - 0.9 ** step); vh = v[k] / (1 - 0.999 ** step); params[k] -= lr_t * mh / (np.sqrt(vh) + 1e-8)
        val = eval_mlp(vfeat, vsym, vctx, W1, b1, W2, b2, W3, b3, E); vb = val / np.log(2)
        print(f"epoch {ep}: train CE {tot/n/np.log(2):.4f}, val CE {vb:.4f}, total {vb+veb.mean():.4f}, {time.time()-t1:.1f}s", flush=True)
        if vb < best:
            best = vb; np.savez(out, W1=W1, b1=b1, W2=W2, b2=b2, W3=W3, b3=b3, E=E)
    print(f"best val CE {best:.4f} total {best+veb.mean():.4f}")

if __name__ == "__main__":
    main()
