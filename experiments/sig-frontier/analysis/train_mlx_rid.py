import numpy as np, time, sys, os
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim

D = "/tmp/sig_frontier/feat"
NF = 80; NSYM = 144; NCTX = 1080; NRID = 208

class MLP(nn.Module):
    def __init__(self, h1=128, h2=128, edim=16, pdim=8, rdim=8, use_rbias=False, nin=NF):
        super().__init__()
        self.emb = nn.Embedding(NCTX, edim)
        self.pemb = nn.Embedding(NSYM, pdim)
        self.remb = nn.Embedding(NRID, rdim) if rdim > 0 else None
        self.use_rbias = use_rbias
        self.rbias = nn.Embedding(NRID, NSYM) if use_rbias else None
        if use_rbias:
            self.rbias.weight = mx.zeros_like(self.rbias.weight)
        self.l1 = nn.Linear(nin + edim + pdim + rdim, h1)
        self.l2 = nn.Linear(h1, h2)
        self.l3 = nn.Linear(h2, NSYM)
    def __call__(self, x, ctx, psym, rid):
        parts = [x, self.emb(ctx), self.pemb(psym)]
        if self.remb is not None:
            parts.append(self.remb(rid))
        e = mx.concatenate(parts, axis=1)
        h = nn.relu(self.l1(e))
        h = nn.relu(self.l2(h))
        out = self.l3(h)
        if self.use_rbias:
            out = out + self.rbias(rid)
        return out

def load(prefix, maxn=None):
    feat = np.fromfile(f"{prefix}_feat.bin", dtype=np.float16)
    n = feat.size // NF
    if maxn and maxn < n: n = maxn
    feat = feat[:n*NF].reshape(n, NF)
    sym = np.fromfile(f"{prefix}_sym.bin", dtype=np.uint8, count=n).astype(np.int32)
    ctx = np.fromfile(f"{prefix}_ctx.bin", dtype=np.uint16, count=n).astype(np.int32)
    psym = np.fromfile(f"{prefix}_psym.bin", dtype=np.uint8, count=n).astype(np.int32)
    rid = np.fromfile(f"{prefix}_rid.bin", dtype=np.uint16, count=n).astype(np.int32)
    eb = np.fromfile(f"{prefix}_eb.bin", dtype=np.uint8, count=n).astype(np.float32)
    return feat, sym, ctx, psym, rid, eb

def main():
    h1 = int(sys.argv[1]); h2 = int(sys.argv[2]); epochs = int(sys.argv[3])
    rdim = int(sys.argv[4]); use_rbias = int(sys.argv[5])
    out = sys.argv[6]
    tr_prefix = sys.argv[7] if len(sys.argv) > 7 else f"{D}/tr"
    ho_prefix = sys.argv[8] if len(sys.argv) > 8 else f"{D}/trh"
    t0 = time.time()
    trf, trs, trc, trp, trr, tre = load(tr_prefix)
    hof, hos, hoc, hop, hor, hoe = load(ho_prefix)
    print(f"train {trf.shape} hold {hof.shape} hold eb {hoe.mean():.4f} load {time.time()-t0:.1f}s", flush=True)
    Xtr = mx.array(trf); Ctr = mx.array(trc); Ptr = mx.array(trp); Rtr = mx.array(trr); Ytr = mx.array(trs)
    Xho = mx.array(hof); Cho = mx.array(hoc); Pho = mx.array(hop); Rho = mx.array(hor); Yho = mx.array(hos)
    mx.eval(Xtr, Ctr, Ptr, Rtr, Ytr, Xho, Cho, Pho, Rho, Yho)
    model = MLP(h1, h2, rdim=rdim, use_rbias=bool(use_rbias))
    mx.eval(model.parameters())
    nparams = sum(v.size for _, v in nn.utils.tree_flatten(model.parameters()))
    print(f"params {nparams}", flush=True)
    opt = optim.AdamW(learning_rate=2e-3, weight_decay=1e-4)
    def loss_fn(model, x, ctx, psym, rid, y):
        logits = model(x, ctx, psym, rid)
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
            loss, grads = loss_and_grad(model, Xtr[idx], Ctr[idx], Ptr[idx], Rtr[idx], Ytr[idx])
            opt.update(model, grads)
            mx.eval(model.parameters(), opt.state, loss)
            tot += float(loss) * bs; steps += 1
        htot = 0.0; hn = 0
        for i in range(0, len(hos), 16384):
            sl = mx.array(np.arange(i, min(i+16384, len(hos)), dtype=np.int32))
            logits = model(Xho[sl], Cho[sl], Pho[sl], Rho[sl])
            l = nn.losses.cross_entropy(logits, Yho[sl], reduction="mean")
            mx.eval(l)
            htot += float(l) * len(sl); hn += len(sl)
        ce_tr = tot / (steps * bs) / np.log(2); ce_ho = htot / hn / np.log(2)
        print(f"epoch {ep}: train CE {ce_tr:.4f} hold CE {ce_ho:.4f} total {ce_ho+hoe.mean():.4f} ({time.time()-t1:.1f}s)", flush=True)
        flat = {}
        for k, v in nn.utils.tree_flatten(model.parameters()):
            flat[k.replace(".", "/") if isinstance(k, str) else "/".join(k)] = np.array(v)
        np.savez(out.replace('.npz', '_last.npz'), **flat)
        if ce_ho < best:
            best = ce_ho
            np.savez(out, **flat)
    print(f"best hold CE {best:.4f} total {best+hoe.mean():.4f}")

if __name__ == "__main__":
    main()
