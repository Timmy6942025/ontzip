import numpy as np, struct, sys, os
OUT = sys.argv[1] if len(sys.argv) > 1 else "/tmp/lit_sigcomp"
W = 64
buf = open("<repo>/corpora/signal_subset.ontr", "rb").read()
assert buf[:4] == b"ONTR"
n_reads = struct.unpack_from("<Q", buf, 8)[0]
off = 16
streams = []
for r in range(n_reads):
    n = struct.unpack_from("<I", buf, off + 50)[0]
    s = np.frombuffer(buf, dtype="<i2", count=n, offset=off + 54).astype(np.int32)
    d = np.diff(s)
    z = np.where(d >= 0, 2 * d, -2 * d - 1)
    streams.append(z[z < 256].astype(np.uint8))
    off += 54 + 2 * n

def windows(lo, hi, max_n=None, seed=0):
    rng = np.random.default_rng(seed)
    xs, ys = [], []
    total = sum(max(0, len(streams[r]) - W) for r in range(lo, hi))
    take = total if max_n is None or max_n >= total else max_n
    # sample positions uniformly across reads
    per = []
    for r in range(lo, hi):
        L = len(streams[r])
        if L > W:
            per.append((r, L - W))
    if take < total:
        # choose reads weighted by positions, sample positions
        weights = np.array([p for _, p in per], dtype=np.float64); weights /= weights.sum()
        counts = rng.multinomial(take, weights)
    else:
        counts = np.array([p for _, p in per], dtype=np.int64)
    for (r, P), c in zip(per, counts):
        if c <= 0: continue
        b = streams[r]
        if c >= P:
            pos = np.arange(P)
        else:
            pos = rng.choice(P, size=int(c), replace=False)
            pos.sort()
        # build windows via sliding_window_view on padded stream
        pad = np.zeros(W, dtype=np.uint8)
        bp = np.concatenate([pad, b])
        sw = np.lib.stride_tricks.sliding_window_view(bp, W)  # sw[i] = bp[i:i+W]
        xs.append(sw[pos].copy())
        ys.append(b[pos + W].copy())
    X = np.concatenate(xs); Y = np.concatenate(ys)
    return X, Y

os.makedirs(OUT, exist_ok=True)
for name, lo, hi, maxn in [("train", 0, 100, 10_000_000), ("val", 100, 140, None), ("test", 140, 242, 4_000_000)]:
    X, Y = windows(lo, hi, maxn, seed=1234)
    np.save(f"{OUT}/{name}_x.npy", X); np.save(f"{OUT}/{name}_y.npy", Y)
    print(name, X.shape, Y.shape, "unique y", len(np.unique(Y)), flush=True)
