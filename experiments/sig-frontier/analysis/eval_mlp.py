import numpy as np, sys, time
import mlx.core as mx
import mlx.nn as nn

D = "/tmp/sig_frontier/feat"
NF = 80; NSYM = 144; NCTX = 1080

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

def main():
    model_path = sys.argv[1]
    prefix = sys.argv[2]
    h1 = int(sys.argv[3]) if len(sys.argv) > 3 else 256
    h2 = int(sys.argv[4]) if len(sys.argv) > 4 else 256
    model = MLP(h1, h2)
    z = np.load(model_path)
    params = {}
    for k in z.files:
        kk = k.replace("/", "") if k.startswith("e/m/b") or "/./" in k else k
        parts = kk.split("/") if "/" in kk and "/./" not in k else kk.replace(".", "/").split("/")
        cur = params
        for p in parts[:-1]:
            cur = cur.setdefault(p, {})
        cur[parts[-1]] = mx.array(z[k])
    model.update(params)
    mx.eval(model.parameters())
    feat, sym, ctx, psym, eb = load(prefix)
    n = len(sym)
    print(f"eval {prefix} n={n} eb={eb.mean():.4f}", flush=True)
    t0 = time.time(); tot = 0.0; vn = 0
    for i in range(0, n, 16384):
        sl = slice(i, min(i+16384, n))
        xb = mx.array(feat[sl]); cb = mx.array(ctx[sl]); pb = mx.array(psym[sl]); yb = mx.array(sym[sl])
        logits = model(xb, cb, pb)
        l = nn.losses.cross_entropy(logits, yb, reduction="mean")
        mx.eval(l)
        tot += float(l) * len(yb); vn += len(yb)
    ce = tot / vn / np.log(2)
    print(f"CE={ce:.5f} + eb={eb.mean():.5f} = {ce+eb.mean():.5f} ({time.time()-t0:.1f}s)", flush=True)

if __name__ == "__main__":
    main()
