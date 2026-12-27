import numpy as np

D = "/tmp/sig_neural"

def sym72_of(r):
    a = np.abs(r.astype(np.int32))
    neg = (r < 0).astype(np.int32)
    sym = np.zeros_like(a)
    eb = np.zeros_like(a)
    # exact 0..3
    m = a <= 3
    sym[m] = np.where(a[m] == 0, 0, 1 + (a[m] - 1) * 2 + neg[m])
    # ranges: (lo, width, base)
    ranges = [(4, 2, 7), (12, 4, 15), (28, 8, 23), (60, 16, 31), (124, 32, 39), (252, 64, 47), (508, 128, 55), (1024, 256, 63)]
    for lo, w, base in ranges:
        hi = lo + 4 * w
        m = (a >= lo) & (a < hi)
        d = a[m] - lo
        sym[m] = base + (d // w) * 2 + neg[m]
        eb[m] = np.log2(w).astype(np.int32)
    m = a >= 2048
    sym[m] = 71
    eb[m] = 32
    return sym, eb

def main():
    for split in ["train", "val"]:
        res = np.fromfile(f"{D}/{split}_res.bin", dtype=np.int16)
        ctx = np.fromfile(f"{D}/{split}_ctx.bin", dtype=np.uint16).astype(np.int64)
        sym, eb = sym72_of(res)
        N = len(res)
        print(split, "N", N, "sym range", sym.min(), sym.max(), "avg eb", eb.mean())
        # H0 sym
        cnt = np.bincount(sym, minlength=72)
        p = cnt / N; h0 = -(p[p > 0] * np.log2(p[p > 0])).sum()
        print("  H0(sym72) =", h0, "total =", h0 + eb.mean())
        # H(sym|ctx) static
        c = np.zeros((1080, 72), dtype=np.float64)
        np.add.at(c, (ctx, sym), 1.0)
        p2 = (c + 0.1) / (c.sum(axis=1, keepdims=True) + 0.1 * 72)
        ce = -np.log(p2[ctx, sym]).mean() / np.log(2)
        print("  static H(sym72|ctx) =", ce, "total =", ce + eb.mean())
        # extra bit entropy given sym
        # compute per-symbol extra bit distribution: for each sample, eb bits; entropy of eb value given sym
        # group by sym and eb value
        tot = 0.0
        for s in range(72):
            m = sym == s
            if not m.any(): continue
            e = eb[m][0]
            if e == 0: continue
            vals = (np.abs(res[m].astype(np.int32)) - 0)  # low bits
            # compute low e bits of |r|
            low = np.abs(res[m].astype(np.int32)) & ((1 << e) - 1)
            cc = np.bincount(low, minlength=1 << e)
            pp = cc / cc.sum()
            h = -(pp[pp > 0] * np.log2(pp[pp > 0])).sum()
            tot += h * m.sum()
        print("  extra-bit entropy given sym =", tot / N, "total =", ce + tot / N)

if __name__ == "__main__":
    main()
