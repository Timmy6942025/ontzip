import numpy as np, struct, time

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

def read_lens(path, r0, r1):
    f = open(path, 'rb'); f.seek(8)
    n = struct.unpack('<Q', f.read(8))[0]
    lens = []
    for r in range(n):
        f.read(16 + 2 + 1 + 3 + 4 + 8 + 16)
        ns = struct.unpack('<I', f.read(4))[0]
        f.seek(ns * 2, 1)
        lens.append(ns)
    f.close()
    return lens[r0:r1]

def main():
    t0 = time.time()
    # load full train for static table, subset val for mixing
    feat, sym, ctx, psym = load("train2")
    nv = 1500000
    vfeat, vsym, vctx, vpsym = load("val2", nv)
    z = np.load(f"{D}/mlp2_best.npz")
    W1, b1, W2, b2, W3, b3, E, P = z["W1"], z["b1"], z["W2"], z["b2"], z["W3"], z["b3"], z["E"], z["P"]
    n = len(vsym)
    logits = np.zeros((n, NSYM), dtype=np.float32)
    bs = 65536
    for i in range(0, n, bs):
        x = np.concatenate([vfeat[i:i+bs], E[vctx[i:i+bs]], P[vpsym[i:i+bs]]], axis=1)
        h1 = np.maximum(x @ W1 + b1, 0)
        h2 = np.maximum(h1 @ W2 + b2, 0)
        logits[i:i+bs] = h2 @ W3 + b3
    m = logits.max(axis=1, keepdims=True)
    e = np.exp(logits - m); pmlp = e / e.sum(axis=1, keepdims=True)
    ce_mlp = -np.log(pmlp[np.arange(n), vsym] + 1e-30).mean() / np.log(2)
    print(f"MLP val sym CE (1.5M subset) = {ce_mlp:.4f} bits (total {ce_mlp+1.0817:.4f})", flush=True)
    cnt = np.zeros((1080, NSYM), dtype=np.float64)
    np.add.at(cnt, (ctx, sym), 1.0)
    pstat = (cnt + 0.1) / (cnt.sum(axis=1, keepdims=True) + 0.1 * NSYM)
    ps = pstat[vctx]
    ce_stat = -np.log(ps[np.arange(n), vsym] + 1e-30).mean() / np.log(2)
    print(f"static val sym CE = {ce_stat:.4f} bits", flush=True)
    best = (1e9, 0)
    for lam in np.linspace(0, 1, 21):
        pm = lam * pmlp + (1 - lam) * ps
        ce = -np.log(pm[np.arange(n), vsym] + 1e-30).mean() / np.log(2)
        if ce < best[0]: best = (ce, lam)
    print(f"linear mix best: lam={best[1]:.2f} CE={best[0]:.4f} bits (total {best[0]+1.0817:.4f})", flush=True)
    best2 = (1e9, 0)
    lp = np.log(pmlp + 1e-30); ls = np.log(ps + 1e-30)
    for a in np.linspace(0, 1, 21):
        l = a * lp + (1 - a) * ls
        l -= l.max(axis=1, keepdims=True)
        pm = np.exp(l); pm /= pm.sum(axis=1, keepdims=True)
        ce = -np.log(pm[np.arange(n), vsym] + 1e-30).mean() / np.log(2)
        if ce < best2[0]: best2 = (ce, a)
    print(f"log-linear mix best: alpha={best2[1]:.2f} CE={best2[0]:.4f} bits (total {best2[0]+1.0817:.4f})", flush=True)
    # per-read experiments on first 5 val reads (need full val logits for those reads)
    lens = read_lens("/Users/Timothy/ontzip/corpora/signal_subset.ontr", 40, 60)
    need = sum(L - 1 for L in lens[:5])
    vfeat2, vsym2, vctx2, vpsym2 = load("val2", need)
    logits2 = np.zeros((need, NSYM), dtype=np.float32)
    for i in range(0, need, bs):
        x = np.concatenate([vfeat2[i:i+bs], E[vctx2[i:i+bs]], P[vpsym2[i:i+bs]]], axis=1)
        h1 = np.maximum(x @ W1 + b1, 0); h2 = np.maximum(h1 @ W2 + b2, 0)
        logits2[i:i+bs] = h2 @ W3 + b3
    G = 8
    grp = np.minimum((np.arange(NSYM) * G) // NSYM, G - 1)
    off = 0; tot_T = 0.0; tot_G = 0.0; tot_n = 0; tot_base = 0.0
    for ri, L in enumerate(lens[:5]):
        sl = slice(off, off + L - 1)
        lg = logits2[sl]; y = vsym2[sl]
        l0 = lg - lg.max(axis=1, keepdims=True); ee = np.exp(l0); pp = ee / ee.sum(axis=1, keepdims=True)
        tot_base += (-np.log(pp[np.arange(len(y)), y] + 1e-30).mean() / np.log(2)) * len(y)
        T = 1.0
        for it in range(6):
            l = lg / T; l -= l.max(axis=1, keepdims=True); ee = np.exp(l); pp = ee / ee.sum(axis=1, keepdims=True)
            ly = lg[np.arange(len(y)), y]
            g = (((pp * lg).sum(axis=1) - ly) / (T * T)).mean()
            h = 1e-3; T2 = T + h
            l2 = lg / T2; l2 -= l2.max(axis=1, keepdims=True); ee2 = np.exp(l2); pp2 = ee2 / ee2.sum(axis=1, keepdims=True)
            g2 = (((pp2 * lg).sum(axis=1) - ly) / (T2 * T2)).mean()
            dg = (g2 - g) / h
            if abs(dg) < 1e-12: break
            T = min(max(T - g / dg, 0.5), 2.0)
        l = lg / T; l -= l.max(axis=1, keepdims=True); ee = np.exp(l); pp = ee / ee.sum(axis=1, keepdims=True)
        ce = -np.log(pp[np.arange(len(y)), y] + 1e-30).mean() / np.log(2)
        tot_T += ce * len(y); tot_n += len(y)
        gb = np.zeros(G, dtype=np.float32)
        for it in range(8):
            l = lg + gb[grp][None, :]; l -= l.max(axis=1, keepdims=True); ee = np.exp(l); pp = ee / ee.sum(axis=1, keepdims=True)
            grad = np.zeros(G)
            for g in range(G):
                mask = grp == g
                grad[g] = (pp[:, mask].sum(axis=1) - (grp[y] == g)).mean()
            gb -= 1.0 * grad
        l = lg + gb[grp][None, :]; l -= l.max(axis=1, keepdims=True); ee = np.exp(l); pp = ee / ee.sum(axis=1, keepdims=True)
        ce = -np.log(pp[np.arange(len(y)), y] + 1e-30).mean() / np.log(2)
        tot_G += ce * len(y)
        off += L - 1
    print(f"5-read baseline CE={tot_base/tot_n:.4f} bits (total {tot_base/tot_n+1.0817:.4f})", flush=True)
    print(f"per-read temperature (1 param/read): CE={tot_T/tot_n:.4f} bits (total {tot_T/tot_n+1.0817:.4f})", flush=True)
    print(f"per-read group bias G={G} (in-sample): CE={tot_G/tot_n:.4f} bits (total {tot_G/tot_n+1.0817:.4f})", flush=True)
    print(f"elapsed {time.time()-t0:.1f}s")

if __name__ == "__main__":
    main()
