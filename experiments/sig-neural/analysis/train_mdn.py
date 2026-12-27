import numpy as np, time, sys

D = "/tmp/sig_neural"
NF = 44
NSYM = 144

def load(split):
    feat = np.fromfile(f"{D}/{split}_feat.bin", dtype=np.float32).reshape(-1, NF)
    sym = np.fromfile(f"{D}/{split}_sym.bin", dtype=np.uint8).astype(np.int64)
    ctx = np.fromfile(f"{D}/{split}_ctx.bin", dtype=np.uint16).astype(np.int64)
    res = np.fromfile(f"{D}/{split}_res.bin", dtype=np.int16).astype(np.float32)
    return feat, sym, ctx, res

def mdn_nll(logits, mu, logsig, y):
    # logits (n,K), mu (n,K), logsig (n,K), y (n,)
    K = logits.shape[1]
    m = logits.max(axis=1, keepdims=True)
    e = np.exp(logits - m); w = e / e.sum(axis=1, keepdims=True)
    sig = np.exp(np.clip(logsig, 0.0, 5.5))
    d = y[:, None] - mu
    var = sig * sig
    logp_k = np.log(w + 1e-30) - 0.5 * np.log(2 * np.pi * var) - 0.5 * d * d / var
    mx = logp_k.max(axis=1, keepdims=True)
    p = np.exp(logp_k - mx).sum(axis=1)
    nll = -(mx[:, 0] + np.log(p + 1e-30))
    # responsibilities
    pk = np.exp(logp_k - mx) / (p[:, None] + 1e-30)
    return nll, pk, w, sig, d, var

def eval_mdn(feat, ctx, res, W1, b1, W2, b2, W3, b3, E, K, bs=65536):
    n = len(res); tot = 0.0
    for i in range(0, n, bs):
        x = np.concatenate([feat[i:i+bs], E[ctx[i:i+bs]]], axis=1)
        h1 = np.maximum(x @ W1 + b1, 0)
        h2 = np.maximum(h1 @ W2 + b2, 0)
        out = h2 @ W3 + b3
        logits = out[:, :K]; mu = out[:, K:2*K] * 64.0; logsig = out[:, 2*K:3*K]
        nll, _, _, _, _, _ = mdn_nll(logits, mu, logsig, res[i:i+bs])
        tot += nll.sum()
    return tot / n

def main():
    K = int(sys.argv[1]) if len(sys.argv) > 1 else 6
    H1 = int(sys.argv[2]) if len(sys.argv) > 2 else 64
    H2 = int(sys.argv[3]) if len(sys.argv) > 3 else 64
    epochs = int(sys.argv[4]) if len(sys.argv) > 4 else 8
    EDIM = 8
    feat, sym, ctx, res = load("train")
    vfeat, vsym, vctx, vres = load("val")
    rng = np.random.default_rng(7)
    nin = NF + EDIM
    W1 = rng.normal(0, np.sqrt(2.0 / nin), (nin, H1)).astype(np.float32); b1 = np.zeros(H1, dtype=np.float32)
    W2 = rng.normal(0, np.sqrt(2.0 / H1), (H1, H2)).astype(np.float32); b2 = np.zeros(H2, dtype=np.float32)
    W3 = rng.normal(0, np.sqrt(1.0 / H2), (H2, 3 * K)).astype(np.float32) * 0.1; b3 = np.zeros(3 * K, dtype=np.float32)
    # initialize means spread, log-sigmas around log(30)
    b3[:K] = 0.0
    b3[K:2*K] = np.linspace(-1.5, 1.5, K)
    b3[2*K:3*K] = np.log(np.linspace(8.0, 80.0, K))
    E = rng.normal(0, 0.05, (1080, EDIM)).astype(np.float32)
    params = [W1, b1, W2, b2, W3, b3, E]
    m = [np.zeros_like(p) for p in params]; v = [np.zeros_like(p) for p in params]
    lr = 1e-3; bs = 4096; n = len(res); step = 0; best = 1e9
    for ep in range(epochs):
        perm = rng.permutation(n)
        tot = 0.0; t1 = time.time()
        for i in range(0, n, bs):
            idx = perm[i:i+bs]
            x = np.concatenate([feat[idx], E[ctx[idx]]], axis=1)
            y = res[idx]
            z1 = x @ W1 + b1; h1 = np.maximum(z1, 0)
            z2 = h1 @ W2 + b2; h2 = np.maximum(z2, 0)
            out = h2 @ W3 + b3
            logits = out[:, :K]; mu = out[:, K:2*K] * 64.0; logsig = out[:, 2*K:3*K]
            nll, pk, w, sig, d, var = mdn_nll(logits, mu, logsig, y)
            tot += nll.sum()
            # gradients wrt out
            g = np.zeros_like(out)
            g[:, :K] = -(pk - w) / len(idx)
            g[:, K:2*K] = (-pk * (d / var)) * 64.0 / len(idx)
            g[:, 2*K:3*K] = (pk * (1.0 - d * d / var)) / len(idx)
            g[:, 2*K:3*K][(logsig <= 0.0) | (logsig >= 5.5)] = 0.0
            gW3 = h2.T @ g; gb3 = g.sum(axis=0)
            gh2 = g @ W3.T; gh2[z2 <= 0] = 0
            gW2 = h1.T @ gh2; gb2 = gh2.sum(axis=0)
            gh1 = gh2 @ W2.T; gh1[z1 <= 0] = 0
            gW1 = x.T @ gh1; gb1 = gh1.sum(axis=0)
            gE = np.zeros_like(E)
            for dd in range(EDIM):
                gE[:, dd] = np.bincount(ctx[idx], weights=gh1[:, NF + dd], minlength=1080)
            grads = [gW1, gb1, gW2, gb2, gW3, gb3, gE]
            step += 1
            lr_t = lr * (0.5 ** (ep / 4.0))
            for k in range(len(params)):
                m[k] = 0.9 * m[k] + 0.1 * grads[k]
                v[k] = 0.999 * v[k] + 0.001 * (grads[k] * grads[k])
                mh = m[k] / (1 - 0.9 ** step); vh = v[k] / (1 - 0.999 ** step)
                params[k] -= lr_t * mh / (np.sqrt(vh) + 1e-8)
        val = eval_mdn(vfeat, vctx, vres, W1, b1, W2, b2, W3, b3, E, K)
        vb = val / np.log(2)
        print(f"epoch {ep}: train NLL {tot/n/np.log(2):.4f} bits, val NLL {vb:.4f} bits, {time.time()-t1:.1f}s", flush=True)
        if vb < best:
            best = vb
            np.savez(f"{D}/mdn_best.npz", W1=W1, b1=b1, W2=W2, b2=b2, W3=W3, b3=b3, E=E, K=K)
    print(f"best val NLL {best:.4f} bits")

if __name__ == "__main__":
    main()
