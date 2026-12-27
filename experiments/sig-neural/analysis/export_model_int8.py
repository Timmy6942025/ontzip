import numpy as np, struct, sys

def main():
    npz = sys.argv[1] if len(sys.argv) > 1 else "/tmp/sig_neural/mlp72_48_best.npz"
    out = sys.argv[2] if len(sys.argv) > 2 else "/tmp/sig_neural/model72_i8.bin"
    z = np.load(npz)
    W1, b1, W2, b2, W3, b3, E = z["W1"], z["b1"], z["W2"], z["b2"], z["W3"], z["b3"], z["E"]
    n_in, h1 = W1.shape
    h1b, h2 = W2.shape
    h2b, n_out = W3.shape
    n_ctx, emb_dim = E.shape
    NF = 44
    Sx = 16; Sh = 16; shift1 = 16; shift2 = 16
    # embedding input scale 128 vs feature scale 16 -> divide embedding columns of W1 by 8
    W1s = W1.copy()
    W1s[NF:, :] = W1s[NF:, :] / 8.0
    def qrow(W):
        s = np.abs(W).max(axis=0)
        s = np.where(s < 1e-9, 1e-9, s).astype(np.float32)
        Wq = np.clip(np.round(W * 127.0 / s[None, :]), -127, 127).astype(np.int8)
        return Wq, s
    W1q, s1 = qrow(W1s); W2q, s2 = qrow(W2); W3q, s3 = qrow(W3)
    mult1 = np.round(s1 * Sh / (127.0 * Sx) * (1 << shift1)).astype(np.int32)
    mult2 = np.round(s2 * Sh / (127.0 * Sh) * (1 << shift2)).astype(np.int32)
    b1q = np.round(b1 * Sh).astype(np.int32)
    b2q = np.round(b2 * Sh).astype(np.int32)
    sE = np.abs(E).max()
    if sE < 1e-9: sE = 1e-9
    Eq = np.clip(np.round(E * 127.0 / sE), -127, 127).astype(np.int8)
    n_in_pad = (n_in + 15) & ~15
    W1T = np.zeros((h1, n_in_pad), dtype=np.int8)
    W1T[:, :n_in] = W1q.T
    with open(out, "wb") as f:
        f.write(b"NSM2")
        f.write(struct.pack("<IIIIIIIIIII", n_in, n_in_pad, h1, h2, n_out, emb_dim, n_ctx, Sx, Sh, shift1, shift2))
        f.write(struct.pack("<f", float(sE)))
        f.write(W1T.tobytes()); f.write(mult1.tobytes()); f.write(b1q.tobytes()); f.write(s1.astype(np.float32).tobytes())
        f.write(np.ascontiguousarray(W2q.T).tobytes()); f.write(mult2.tobytes()); f.write(b2q.tobytes()); f.write(s2.astype(np.float32).tobytes())
        f.write(np.ascontiguousarray(W3q.T).tobytes()); f.write(s3.astype(np.float32).tobytes()); f.write(b3.astype(np.float32).tobytes())
        f.write(Eq.tobytes())
    print(f"wrote {out}: n_in={n_in} pad={n_in_pad} h1={h1} h2={h2} n_out={n_out} emb={emb_dim}x{n_ctx} sE={sE:.6f}")

if __name__ == "__main__":
    main()
