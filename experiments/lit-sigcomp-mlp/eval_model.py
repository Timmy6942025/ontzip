import numpy as np, sys
import mlx.core as mx
import mlx.nn as nn

D = sys.argv[1]; NPZ = sys.argv[2]; E = int(sys.argv[3]); H = int(sys.argv[4]); NL = int(sys.argv[5])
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

model = Model()
d = np.load(NPZ)
params = {}
for k in d.files:
    parts = k.split(".")
    if parts[0] == "emb": params.setdefault("emb", {})["weight"] = mx.array(d[k])
    elif parts[0] == "layers":
        i = int(parts[1]); params.setdefault("layers", [None]*NL)
        if params["layers"][i] is None: params["layers"][i] = {}
        params["layers"][i][parts[2]] = mx.array(d[k])
    elif parts[0] == "out": params.setdefault("out", {})[parts[1]] = mx.array(d[k])
model.update(params); mx.eval(model.parameters())
for split in ["val", "test"]:
    try:
        X = np.load(f"{D}/{split}_x.npy", mmap_mode="r"); Y = np.load(f"{D}/{split}_y.npy", mmap_mode="r")
    except FileNotFoundError:
        continue
    n = len(Y); rng = np.random.default_rng(7); idx = np.sort(rng.choice(n, size=min(2_000_000, n), replace=False))
    tot = 0.0; bs = 8192
    for i in range(0, len(idx), bs):
        ii = idx[i:i+bs]
        xb = mx.array(np.asarray(X[ii]).astype(np.int32)); yb = mx.array(np.asarray(Y[ii]).astype(np.int32))
        ce = mx.mean(nn.losses.cross_entropy(model(xb), yb, reduction="none"))
        tot += float(ce) * len(ii)
    ce = tot / len(idx) / np.log(2)
    print(f"{split}: n={n} eval={len(idx)} CE={ce:.4f} b/sym  +Rice6 0.15235 = {ce+0.15235:.4f} b/sample")
