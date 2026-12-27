import numpy as np

D = "/tmp/sig_neural"
NF = 85
NSYM = 144

def load(split, n=None):
    cnt = n if n else -1
    feat = np.fromfile(f"{D}/{split}_feat.bin", dtype=np.float32, count=(n*NF if n else -1)).reshape(-1, NF)
    sym = np.fromfile(f"{D}/{split}_sym.bin", dtype=np.uint8, count=cnt).astype(np.int64)
    ctx = np.fromfile(f"{D}/{split}_ctx.bin", dtype=np.uint16, count=cnt).astype(np.int64)
    psym = np.fromfile(f"{D}/{split}_psym.bin", dtype=np.uint8, count=cnt).astype(np.int64)
    return feat, sym, ctx, psym

def quant_row(W, bits):
    qmax = (1 << (bits - 1)) - 1
    mx = np.abs(W).max(axis=0, keepdims=True) + 1e-12
    scale = mx / qmax
    Wq = np.clip(np.round(W / scale), -qmax - 1, qmax)
    return (Wq * scale).astype(np.float32)

def quant_tensor(W, bits):
    qmax = (1 << (bits - 1)) - 1
    mx = np.abs(W).max() + 1e-12
    scale = mx / qmax
    Wq = np.clip(np.round(W / scale), -qmax - 1, qmax)
    return (Wq * scale).astype(np.float32)

def eval_ce(feat, sym, ctx, psym, W1, b1, W2, b2, W3, b3, E, P, act_bits=None, bs=65536):
    n = len(sym); tot = 0.0
    for i in range(0, n, bs):
        x = np.concatenate([feat[i:i+bs], E[ctx[i:i+bs]], P[psym[i:i+bs]]], axis=1)
        if act_bits is not None:
            qmax = (1 << (act_bits - 1)) - 1
            sc = qmax / 8.0  # features clipped to [-8,8]
            x = np.round(np.clip(x, -8, 8) * sc) / sc
        h1 = np.maximum(x @ W1 + b1, 0)
        if act_bits is not None:
            qmax = (1 << (act_bits - 1)) - 1
            mx = np.abs(h1).max(axis=1, keepdims=True) + 1e-12
            sc = mx / qmax
            h1 = np.round(h1 / sc) * sc
        h2 = np.maximum(h1 @ W2 + b2, 0)
        if act_bits is not None:
            qmax = (1 << (act_bits - 1)) - 1
            mx = np.abs(h2).max(axis=1, keepdims=True) + 1e-12
            sc = mx / qmax
            h2 = np.round(h2 / sc) * sc
        logits = h2 @ W3 + b3
        m = logits.max(axis=1, keepdims=True)
        e = np.exp(logits - m); p = e / e.sum(axis=1, keepdims=True)
        tot += -np.log(p[np.arange(len(x)), sym[i:i+bs]] + 1e-30).sum()
    return tot / n / np.log(2)

def main():
    feat, sym, ctx, psym = load("train2")
    vfeat, vsym, vctx, vpsym = load("val2")
    z = np.load(f"{D}/mlp2_best.npz")
    W1, b1, W2, b2, W3, b3, E, P = z["W1"], z["b1"], z["W2"], z["b2"], z["W3"], z["b3"], z["E"], z["P"]
    print("float:", eval_ce(vfeat, vsym, vctx, vpsym, W1, b1, W2, b2, W3, b3, E, P))
    for bits in [8, 16]:
        W1q = quant_row(W1, bits); W2q = quant_row(W2, bits); W3q = quant_row(W3, bits)
        Eq = quant_row(E, bits); Pq = quant_row(P, bits)
        print(f"W int{bits} per-row, float act:", eval_ce(vfeat, vsym, vctx, vpsym, W1q, b1, W2q, b2, W3q, b3, Eq, Pq))
        print(f"W int{bits} per-row, act int16:", eval_ce(vfeat, vsym, vctx, vpsym, W1q, b1, W2q, b2, W3q, b3, Eq, Pq, act_bits=16))
        print(f"W int{bits} per-row, act int8:", eval_ce(vfeat, vsym, vctx, vpsym, W1q, b1, W2q, b2, W3q, b3, Eq, Pq, act_bits=8))
    # tensor quantization
    W1t = quant_tensor(W1, 8); W2t = quant_tensor(W2, 8); W3t = quant_tensor(W3, 8); Et = quant_tensor(E, 8); Pt = quant_tensor(P, 8)
    print("W int8 per-tensor, float act:", eval_ce(vfeat, vsym, vctx, vpsym, W1t, b1, W2t, b2, W3t, b3, Et, Pt))

if __name__ == "__main__":
    main()
