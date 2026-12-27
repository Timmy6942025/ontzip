import numpy as np, time, sys, os
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim

D = "/tmp/sig_frontier/feat"
NF = 80
NSYM = 144
NCTX = 1080

def load(prefix, maxn=None):
    feat = np.fromfile(f"{prefix}_feat.bin", dtype=np.float16)
    n = feat.size // NF
    if maxn and maxn < n: n = maxn
    feat = feat[:n*NF].reshape(n, NF)
    sym = np.fromfile(f"{prefix}_sym.bin", dtype=np.uint8, count=n).astype(np.int32)
    ctx = np.fromfile(f"{prefix}_ctx.bin", dtype=np.uint16, count=n).astype(np.int32)
    psym = np.fromfile(f"{prefix}_psym.bin", dtype=np.uint8, count=n).astype(np.int32)
    eb = np.fromfile(f"{prefix}_eb.bin", dtype=np.uint8, count=n).astype(np.float32)
    return feat, sym, ctx, psym, eb

class MLP(nn.Module):
    def __init__(self, h1=256, h2=256, edim=16, pdim=8, nin=NF):
        super().__init__()
        self.emb = nn.Embedding(NCTX, edim)
        self.pemb = nn.Embedding(NSYM, pdim)
        self.l1 = nn.Linear(nin + edim + pdim, h1)
        self.l2 = nn.Linear(h1, h2)
        self.l3 = nn.Linear(h2, NSYM)
    def __call__(self, x, ctx, psym):
        e = mx.concatenate([x, self.emb(ctx), self.pemb(psym)], axis=1)
        h = nn.relu(self.l1(e))
        h = nn.relu(self.l2(h))
        return self.l3(h)

def main():
    h1 = int(sys.argv[1]) if len(sys.argv) > 1 else 256
    h2 = int(sys.argv[2]) if len(sys.argv) > 2 else 256
    epochs = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    maxn = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    out = sys.argv[5] if len(sys.argv) > 5 else "/tmp/sig_frontier/feat/mlp_best.npz"
    hold_prefix = sys.argv[6] if len(sys.argv) > 6 else None
    t0 = time.time()
    trf, trs, trc, trp, tre = load(f"{D}/tr", maxn if maxn else None)
    vaf, vas, vac, vap, vae = load(f"{D}/va")
    if hold_prefix:
        hof, hos, hoc, hop, hoe = load(hold_prefix)
        Xho = mx.array(hof); Cho = mx.array(hoc); Pho = mx.array(hop); Yho = mx.array(hos)
        mx.eval(Xho, Cho, Pho, Yho)
        print(f"holdout {hof.shape} eb {hoe.mean():.4f}", flush=True)
    print(f"train {trf.shape} val {vaf.shape} val eb {vae.mean():.4f} load {time.time()-t0:.1f}s", flush=True)
    # static-table baselines on val
    cnt = np.zeros((NCTX, NSYM), dtype=np.float64)
    np.add.at(cnt, (trc, trs), 1.0)
    for alpha in [0.5, 2.0]:
        p = (cnt + alpha) / (cnt.sum(axis=1, keepdims=True) + alpha * NSYM)
        ce = -np.log(p[vac, vas] + 1e-30).mean() / np.log(2)
        print(f"global static table val CE (alpha={alpha}): {ce:.4f} + eb {vae.mean():.4f} = {ce+vae.mean():.4f}", flush=True)
    # per-read in-sample static table CE on val (approximate: contiguous val reads are separate; we don't know read boundaries here, so skip)
    Xtr = mx.array(trf); Ctr = mx.array(trc); Ptr = mx.array(trp); Ytr = mx.array(trs)
    Xva = mx.array(vaf); Cva = mx.array(vac); Pva = mx.array(vap); Yva = mx.array(vas)
    mx.eval(Xtr, Ctr, Ptr, Ytr, Xva, Cva, Pva, Yva)
    model = MLP(h1, h2)
    mx.eval(model.parameters())
    nparams = sum(v.size for _, v in nn.utils.tree_flatten(model.parameters()))
    print(f"params {nparams}", flush=True)
    opt = optim.AdamW(learning_rate=2e-3, weight_decay=1e-4)
    def loss_fn(model, x, ctx, psym, y):
        logits = model(x, ctx, psym)
        return mx.mean(nn.losses.cross_entropy(logits, y, reduction="mean"))
    loss_and_grad = nn.value_and_grad(model, loss_fn)
    n = len(trs); bs = 8192
    rng = np.random.default_rng(1234)
    best = 1e9
    for ep in range(epochs):
        perm = rng.permutation(n)
        tot = 0.0; t1 = time.time(); steps = 0
        for i in range(0, n - bs + 1, bs):
            idx = mx.array(perm[i:i+bs].astype(np.int32))
            xb = Xtr[idx]; cb = Ctr[idx]; pb = Ptr[idx]; yb = Ytr[idx]
            loss, grads = loss_and_grad(model, xb, cb, pb, yb)
            opt.update(model, grads)
            mx.eval(model.parameters(), opt.state, loss)
            tot += float(loss) * bs; steps += 1
        vtot = 0.0; vn = 0
        for i in range(0, len(vas), 16384):
            sl = mx.array(np.arange(i, min(i+16384, len(vas)), dtype=np.int32))
            xb = Xva[sl]; cb = Cva[sl]; pb = Pva[sl]; yb = Yva[sl]
            logits = model(xb, cb, pb)
            l = nn.losses.cross_entropy(logits, yb, reduction="mean")
            mx.eval(l)
            vtot += float(l) * len(yb); vn += len(yb)
        ce_tr = tot / (steps * bs) / np.log(2); ce_va = vtot / vn / np.log(2)
        ho_str = ""
        if hold_prefix:
            htot = 0.0; hn = 0
            for i in range(0, len(hos), 16384):
                sl = mx.array(np.arange(i, min(i+16384, len(hos)), dtype=np.int32))
                logits = model(Xho[sl], Cho[sl], Pho[sl])
                l = nn.losses.cross_entropy(logits, Yho[sl], reduction="mean")
                mx.eval(l)
                htot += float(l) * len(sl); hn += len(sl)
            ce_ho = htot / hn / np.log(2)
            ho_str = f" hold CE {ce_ho:.4f} total {ce_ho+hoe.mean():.4f}"
        print(f"epoch {ep}: train CE {ce_tr:.4f} val CE {ce_va:.4f} total {ce_va+vae.mean():.4f}{ho_str} ({time.time()-t1:.1f}s)", flush=True)
        flat = {}
        for k, v in nn.utils.tree_flatten(model.parameters()):
            flat[k.replace(".", "/") if isinstance(k, str) else "/".join(k)] = np.array(v)
        if ce_va < best:
            best = ce_va
            np.savez(out, **flat)
        np.savez(out.replace('.npz', '_last.npz'), **flat)
    print(f"best val CE {best:.4f} total {best+vae.mean():.4f}")

if __name__ == "__main__":
    main()
