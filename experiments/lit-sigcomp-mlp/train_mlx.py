import numpy as np, time, sys, os
import mlx.core as mx
import mlx.nn as nn
import mlx.optimizers as optim
from mlx.utils import tree_flatten

D = sys.argv[1] if len(sys.argv) > 1 else "/tmp/lit_sigcomp"
E = int(sys.argv[2]) if len(sys.argv) > 2 else 32
H = int(sys.argv[3]) if len(sys.argv) > 3 else 512
NL = int(sys.argv[4]) if len(sys.argv) > 4 else 2
EPOCHS = int(sys.argv[5]) if len(sys.argv) > 5 else 2
MAXSTEPS = int(sys.argv[6]) if len(sys.argv) > 6 else 0
W = 64

class Model(nn.Module):
    def __init__(self):
        super().__init__()
        self.emb = nn.Embedding(256, E)
        self.layers = [nn.Linear(W * E, H)] + [nn.Linear(H, H) for _ in range(NL - 1)]
        self.out = nn.Linear(H, 256)
    def __call__(self, x):
        h = self.emb(x).reshape(x.shape[0], W * E)
        for l in self.layers:
            h = nn.relu(l(h))
        return self.out(h)

def load(name):
    return np.load(f"{D}/{name}_x.npy"), np.load(f"{D}/{name}_y.npy")

def eval_ce(model, X, Y, bs=8192, limit=None):
    n = len(Y) if limit is None else min(limit, len(Y))
    tot = 0.0
    for i in range(0, n, bs):
        xb = mx.array(X[i:i+bs].astype(np.int32)); yb = mx.array(Y[i:i+bs].astype(np.int32))
        logits = model(xb)
        ce = mx.mean(nn.losses.cross_entropy(logits, yb, reduction="none"))
        tot += float(ce) * len(yb)
    return tot / n

def main():
    Xtr, Ytr = load("train"); Xva, Yva = load("val")
    model = Model(); mx.eval(model.parameters())
    nparams = sum(v.size for _, v in tree_flatten(model.parameters()))
    print(f"params {nparams} E={E} H={H} NL={NL} train={len(Ytr)} val={len(Yva)}", flush=True)
    opt = optim.AdamW(learning_rate=1e-3, weight_decay=0.01)
    def loss_fn(model, xb, yb):
        return mx.mean(nn.losses.cross_entropy(model(xb), yb))
    lg = nn.value_and_grad(model, loss_fn)
    bs = 4096; n = len(Ytr); rng = np.random.default_rng(0)
    step = 0; best = 1e9; t0 = time.time()
    for ep in range(EPOCHS):
        perm = rng.permutation(n)
        tot = 0.0; nb = 0; te = time.time()
        for i in range(0, n, bs):
            idx = perm[i:i+bs]
            xb = mx.array(Xtr[idx].astype(np.int32)); yb = mx.array(Ytr[idx].astype(np.int32))
            loss, grads = lg(model, xb, yb)
            opt.update(model, grads); mx.eval(model.parameters(), opt.state, loss)
            tot += float(loss); nb += 1; step += 1
            if step % 200 == 0:
                print(f"ep {ep} step {step} loss {tot/nb:.4f} ({time.time()-te:.1f}s)", flush=True)
            if MAXSTEPS and step >= MAXSTEPS: break
        val = eval_ce(model, Xva, Yva, limit=1_000_000)
        print(f"epoch {ep}: train CE {tot/nb/np.log(2):.4f} val CE {val/np.log(2):.4f} total+exc {val/np.log(2)+0.15235:.4f} ({time.time()-te:.1f}s)", flush=True)
        if val < best:
            best = val
            np.savez(f"{D}/model_best.npz", **{k: np.array(v) for k, v in tree_flatten(model.parameters())})
        if MAXSTEPS and step >= MAXSTEPS: break
    print(f"best val CE {best/np.log(2):.4f} total+exc {best/np.log(2)+0.15235:.4f} elapsed {time.time()-t0:.1f}s", flush=True)

if __name__ == "__main__":
    main()
