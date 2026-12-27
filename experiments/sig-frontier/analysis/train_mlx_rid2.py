import numpy as np, time, sys, os
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim

D = "/tmp/sig_frontier/feat"
NF = 104; NSYM = 144; NCTX = 1080; NRID = 208

class MLP(nn.Module):
    def __init__(self, h1=128, h2=128, edim=16, pdim=8, rdim=8, nin=NF):
        super().__init__()
        self.emb = nn.Embedding(NCTX, edim)
        self.pemb = nn.Embedding(NSYM, pdim)
        self.remb = nn.Embedding(NRID, rdim)
        self.l1 = nn.Linear(nin + edim + pdim + rdim, h1)
        self.l2 = nn.Linear(h1, h2)
        self.l3 = nn.Linear(h2, NSYM)
    def __call__(self, x, ctx, psym, rid):
        e = mx.concatenate([x, self.emb(ctx), self.pemb(psym), self.remb(rid)], axis=1)
        h = nn.relu(self.l1(e))
        h = nn.relu(self.l2(h))
        return self.l3(h)

def load_small(prefix, n):
    sym = np.fromfile(f"{prefix}_sym.bin", dtype=np.uint8, count=n).astype(np.int32)
    ctx = np.fromfile(f"{prefix}_ctx.bin", dtype=np.uint16, count=n).astype(np.int32)
    psym = np.fromfile(f"{prefix}_psym.bin", dtype=np.uint8, count=n).astype(np.int32)
    rid = np.fromfile(f"{prefix}_rid.bin", dtype=np.uint16, count=n).astype(np.int32)
    eb = np.fromfile(f"{prefix}_eb.bin", dtype=np.uint8, count=n).astype(np.float32)
    return sym, ctx, psym, rid, eb

def main():
    h1 = int(sys.argv[1]) if len(sys.argv) > 1 else 128
    h2 = int(sys.argv[2]) if len(sys.argv) > 2 else 128
    epochs = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    rdim = int(sys.argv[4]) if len(sys.argv) > 4 else 8
    out = sys.argv[5] if len(sys.argv) > 5 else "/tmp/sig_frontier/feat/all_mlp128_rid8.npz"
    tr_prefix = sys.argv[6] if len(sys.argv) > 6 else f"{D}/all_tr"
    ho_prefix = sys.argv[7] if len(sys.argv) > 7 else f"{D}/all_ho"
    global NRID
    if len(sys.argv) > 8: NRID = int(sys.argv[8])
    t0 = time.time()
    feat_mm = np.memmap(f"{tr_prefix}_feat.bin", dtype=np.float16, mode="r")
    n = feat_mm.size // NF
    feat_mm = feat_mm.reshape(n, NF)
    trs, trc, trp, trr, tre = load_small(tr_prefix, n)
    ho_feat_mm = np.memmap(f"{ho_prefix}_feat.bin", dtype=np.float16, mode="r")
    nh = ho_feat_mm.size // NF
    ho_feat_mm = ho_feat_mm.reshape(nh, NF)
    hos, hoc, hop, hor, hoe = load_small(ho_prefix, nh)
    print(f"train n={n} holdout n={nh} holdout eb {hoe.mean():.4f} load {time.time()-t0:.1f}s", flush=True)
    Xtr = mx.array(np.array(feat_mm)); Ctr = mx.array(trc); Ptr = mx.array(trp); Rtr = mx.array(trr); Ytr = mx.array(trs)
    mx.eval(Xtr, Ctr, Ptr, Rtr, Ytr)
    del feat_mm
    model = MLP(h1, h2, rdim=rdim)
    mx.eval(model.parameters())
    nparams = sum(v.size for _, v in nn.utils.tree_flatten(model.parameters()))
    print(f"params {nparams}", flush=True)
    opt = optim.AdamW(learning_rate=2e-3, weight_decay=1e-4)
    def loss_fn(model, x, ctx, psym, rid, y):
        logits = model(x, ctx, psym, rid)
        return mx.mean(nn.losses.cross_entropy(logits, y, reduction="mean"))
    loss_and_grad = nn.value_and_grad(model, loss_fn)
    bs = 8192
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
        for i in range(0, nh, 16384):
            sl = slice(i, min(i+16384, nh))
            xb = mx.array(np.array(ho_feat_mm[sl])); cb = mx.array(hoc[sl]); pb = mx.array(hop[sl]); rb = mx.array(hor[sl]); yb = mx.array(hos[sl])
            logits = model(xb, cb, pb, rb)
            l = nn.losses.cross_entropy(logits, yb, reduction="mean")
            mx.eval(l)
            htot += float(l) * len(yb); hn += len(yb)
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
