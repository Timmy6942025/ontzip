import numpy as np, time, sys
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim

D = "/tmp/w3s1/feat"
NF = 48
NSYM = 144
NCTX = 1080

def load(prefix, maxn=None):
    feat = np.fromfile(f"{prefix}_feat.bin", dtype=np.float16)
    n = feat.size // NF
    if maxn and maxn < n: n = maxn
    feat = feat[:n*NF].reshape(n, NF)
    ctx = np.fromfile(f"{prefix}_ctx.bin", dtype=np.uint16, count=n).astype(np.int32)
    psym = np.fromfile(f"{prefix}_psym.bin", dtype=np.uint8, count=n).astype(np.int32)
    res = np.fromfile(f"{prefix}_res.bin", dtype=np.int16, count=n).astype(np.float32)
    return feat, ctx, psym, res

class MDN(nn.Module):
    def __init__(self, h1=128, h2=128, K=8, edim=16, pdim=8, nin=NF):
        super().__init__()
        self.K = K
        self.emb = nn.Embedding(NCTX, edim)
        self.pemb = nn.Embedding(NSYM, pdim)
        self.l1 = nn.Linear(nin + edim + pdim, h1)
        self.l2 = nn.Linear(h1, h2)
        self.out = nn.Linear(h2, 3 * K)
    def __call__(self, x, ctx, psym):
        e = mx.concatenate([x, self.emb(ctx), self.pemb(psym)], axis=1)
        h = nn.relu(self.l1(e))
        h = nn.relu(self.l2(h))
        o = self.out(h)
        K = self.K
        logits = o[:, :K]
        mu = o[:, K:2*K] * 64.0
        logb = mx.clip(o[:, 2*K:], -3.0, 6.0) + 2.0
        return logits, mu, logb

def nll(logits, mu, logb, y):
    # y: (B,) residual; logits/mu/logb: (B,K)
    lw = logits - mx.logsumexp(logits, axis=1, keepdims=True)
    b = mx.exp(logb)
    lp = -np.log(2.0) - logb - mx.abs(y[:, None] - mu) / b
    return -mx.mean(mx.logsumexp(lw + lp, axis=1))

def main():
    h1 = int(sys.argv[1]) if len(sys.argv) > 1 else 128
    h2 = int(sys.argv[2]) if len(sys.argv) > 2 else 128
    K = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    epochs = int(sys.argv[4]) if len(sys.argv) > 4 else 6
    out = sys.argv[5] if len(sys.argv) > 5 else "/tmp/w3s1/feat/mdn_best.npz"
    t0 = time.time()
    trf, trc, trp, trr = load(f"{D}/tr")
    vaf, vac, vap, var = load(f"{D}/va")
    print(f"train {trf.shape} val {vaf.shape} load {time.time()-t0:.1f}s", flush=True)
    Xtr = mx.array(trf); Ctr = mx.array(trc); Ptr = mx.array(trp); Rtr = mx.array(trr)
    Xva = mx.array(vaf); Cva = mx.array(vac); Pva = mx.array(vap); Rva = mx.array(var)
    mx.eval(Xtr, Ctr, Ptr, Rtr, Xva, Cva, Pva, Rva)
    model = MDN(h1, h2, K)
    mx.eval(model.parameters())
    opt = optim.AdamW(learning_rate=2e-3, weight_decay=1e-4)
    def loss_fn(model, x, ctx, psym, y):
        lg, mu, lb = model(x, ctx, psym)
        return nll(lg, mu, lb, y)
    loss_and_grad = nn.value_and_grad(model, loss_fn)
    n = len(trr); bs = 8192
    rng = np.random.default_rng(1234)
    best = 1e9
    for ep in range(epochs):
        perm = rng.permutation(n)
        tot = 0.0; t1 = time.time(); steps = 0
        for i in range(0, n - bs + 1, bs):
            idx = mx.array(perm[i:i+bs].astype(np.int32))
            xb = Xtr[idx]; cb = Ctr[idx]; pb = Ptr[idx]; yb = Rtr[idx]
            loss, grads = loss_and_grad(model, xb, cb, pb, yb)
            opt.update(model, grads)
            mx.eval(model.parameters(), opt.state, loss)
            tot += float(loss) * bs; steps += 1
        vtot = 0.0; vn = 0
        for i in range(0, len(var), 16384):
            sl = mx.array(np.arange(i, min(i+16384, len(var)), dtype=np.int32))
            lg, mu, lb = model(Xva[sl], Cva[sl], Pva[sl])
            l = nll(lg, mu, lb, Rva[sl])
            mx.eval(l)
            vtot += float(l) * len(sl); vn += len(sl)
        nll_tr = tot / (steps * bs) / np.log(2); nll_va = vtot / vn / np.log(2)
        print(f"epoch {ep}: train NLL {nll_tr:.4f} val NLL {nll_va:.4f} ({time.time()-t1:.1f}s)", flush=True)
        if nll_va < best:
            best = nll_va
            flat = {}
            for k, v in nn.utils.tree_flatten(model.parameters()):
                flat["/".join(k)] = np.array(v)
            np.savez(out, **flat)
    print(f"best val NLL {best:.4f} bits")

if __name__ == "__main__":
    main()
