import numpy as np, time, sys, os

D = "/tmp/sig_neural"
NF = 85
NSYM = 144

def load(split):
    feat = np.fromfile(f"{D}/{split}_feat.bin", dtype=np.float32).reshape(-1, NF)
    sym = np.fromfile(f"{D}/{split}_sym.bin", dtype=np.uint8).astype(np.int64)
    ctx = np.fromfile(f"{D}/{split}_ctx.bin", dtype=np.uint16).astype(np.int64)
    psym = np.fromfile(f"{D}/{split}_psym.bin", dtype=np.uint8).astype(np.int64)
    return feat, sym, ctx, psym

def softmax_ce(logits, y):
    m = logits.max(axis=1, keepdims=True)
    e = np.exp(logits - m)
    s = e.sum(axis=1, keepdims=True)
    p = e / s
    n = len(y)
    ce = -(np.log(p[np.arange(n), y] + 1e-30)).mean()
    return ce, p

def eval_mlp(feat, sym, ctx, psym, W1, b1, W2, b2, W3, b3, E, P, bs=65536):
    n = len(sym); tot = 0.0
    for i in range(0, n, bs):
        x = np.concatenate([feat[i:i+bs], E[ctx[i:i+bs]], P[psym[i:i+bs]]], axis=1)
        h1 = np.maximum(x @ W1 + b1, 0)
        h2 = np.maximum(h1 @ W2 + b2, 0)
        logits = h2 @ W3 + b3
        ce, _ = softmax_ce(logits, sym[i:i+bs])
        tot += ce * len(x)
    return tot / n

def main():
    t0 = time.time()
    feat, sym, ctx, psym = load("train2")
    vfeat, vsym, vctx, vpsym = load("val2")
    print(f"loaded train {feat.shape} val {vfeat.shape} in {time.time()-t0:.1f}s", flush=True)
    H1 = int(sys.argv[1]) if len(sys.argv) > 1 else 128
    H2 = int(sys.argv[2]) if len(sys.argv) > 2 else 128
    epochs = int(sys.argv[3]) if len(sys.argv) > 3 else 10
    EDIM = 8; PDIM = 8
    rng = np.random.default_rng(1234)
    nin = NF + EDIM + PDIM
    W1 = rng.normal(0, np.sqrt(2.0 / nin), (nin, H1)).astype(np.float32)
    b1 = np.zeros(H1, dtype=np.float32)
    W2 = rng.normal(0, np.sqrt(2.0 / H1), (H1, H2)).astype(np.float32)
    b2 = np.zeros(H2, dtype=np.float32)
    W3 = rng.normal(0, np.sqrt(1.0 / H2), (H2, NSYM)).astype(np.float32) * 0.1
    b3 = np.zeros(NSYM, dtype=np.float32)
    E = rng.normal(0, 0.05, (1080, EDIM)).astype(np.float32)
    P = rng.normal(0, 0.05, (NSYM, PDIM)).astype(np.float32)
    params = [W1, b1, W2, b2, W3, b3, E, P]
    m = [np.zeros_like(p) for p in params]
    v = [np.zeros_like(p) for p in params]
    lr = 3e-3
    bs = 4096
    n = len(sym)
    step = 0
    best = 1e9
    for ep in range(epochs):
        perm = rng.permutation(n)
        tot_ce = 0.0
        t1 = time.time()
        for i in range(0, n, bs):
            idx = perm[i:i+bs]
            x = np.concatenate([feat[idx], E[ctx[idx]], P[psym[idx]]], axis=1)
            y = sym[idx]
            z1 = x @ W1 + b1; h1 = np.maximum(z1, 0)
            z2 = h1 @ W2 + b2; h2 = np.maximum(z2, 0)
            logits = h2 @ W3 + b3
            ce, p = softmax_ce(logits, y)
            tot_ce += ce * len(idx)
            g = p; g[np.arange(len(idx)), y] -= 1.0; g /= len(idx)
            gW3 = h2.T @ g; gb3 = g.sum(axis=0)
            gh2 = g @ W3.T; gh2[z2 <= 0] = 0
            gW2 = h1.T @ gh2; gb2 = gh2.sum(axis=0)
            gh1 = gh2 @ W2.T; gh1[z1 <= 0] = 0
            gW1 = x.T @ gh1; gb1 = gh1.sum(axis=0)
            gE = np.zeros_like(E); gP = np.zeros_like(P)
            gx = gh1 @ W1.T
            for d in range(EDIM):
                gE[:, d] = np.bincount(ctx[idx], weights=gx[:, NF + d], minlength=1080)
            for d in range(PDIM):
                gP[:, d] = np.bincount(psym[idx], weights=gx[:, NF + EDIM + d], minlength=NSYM)
            grads = [gW1, gb1, gW2, gb2, gW3, gb3, gE, gP]
            step += 1
            lr_t = lr * (0.5 ** (ep / 4.0))
            for k in range(len(params)):
                m[k] = 0.9 * m[k] + 0.1 * grads[k]
                v[k] = 0.999 * v[k] + 0.001 * (grads[k] * grads[k])
                mh = m[k] / (1 - 0.9 ** step)
                vh = v[k] / (1 - 0.999 ** step)
                params[k] -= lr_t * mh / (np.sqrt(vh) + 1e-8)
        val_ce = eval_mlp(vfeat, vsym, vctx, vpsym, W1, b1, W2, b2, W3, b3, E, P)
        val_bits = val_ce / np.log(2)
        print(f"epoch {ep}: train CE {tot_ce/n/np.log(2):.4f} bits, val CE {val_bits:.4f} bits, total {val_bits+1.0817:.4f} bits, {time.time()-t1:.1f}s", flush=True)
        if val_bits < best:
            best = val_bits
            np.savez(f"{D}/mlp2_best.npz", W1=W1, b1=b1, W2=W2, b2=b2, W3=W3, b3=b3, E=E, P=P)
    print(f"best val sym CE {best:.4f} bits, total {best+1.0817:.4f} bits")

if __name__ == "__main__":
    main()
