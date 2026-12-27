import numpy as np, sys, struct
import mlx.core as mx
import mlx.nn as nn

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

def load_npz(path, h1, h2, rdim):
    global NRID
    z = np.load(path)
    NRID = int(z["remb/weight"].shape[0])
    model = MLP(h1, h2, rdim=rdim)
    params = {}
    for k in z.files:
        parts = k.split("/")
        cur = params
        for p in parts[:-1]: cur = cur.setdefault(p, {})
        cur[parts[-1]] = mx.array(z[k])
    model.update(params); mx.eval(model.parameters())
    return model, z

def main():
    npz_path = sys.argv[1]
    out_path = sys.argv[2]
    calib_prefix = sys.argv[3] if len(sys.argv) > 3 else "/tmp/sig_frontier/feat/all_tr"
    h1 = int(sys.argv[4]) if len(sys.argv) > 4 else 128
    h2 = int(sys.argv[5]) if len(sys.argv) > 5 else 128
    rdim = int(sys.argv[6]) if len(sys.argv) > 6 else 8
    model, z = load_npz(npz_path, h1, h2, rdim)
    W1 = np.array(z["l1/weight"]).astype(np.float64)  # (h1, nin)
    b1 = np.array(z["l1/bias"]).astype(np.float64)
    W2 = np.array(z["l2/weight"]).astype(np.float64)
    b2 = np.array(z["l2/bias"]).astype(np.float64)
    W3 = np.array(z["l3/weight"]).astype(np.float64)
    b3 = np.array(z["l3/bias"]).astype(np.float64)
    E = np.array(z["emb/weight"]).astype(np.float64)   # (1080, 16)
    P = np.array(z["pemb/weight"]).astype(np.float64)  # (144, 8)
    R = np.array(z["remb/weight"]).astype(np.float64)  # (208, 8)
    nin = W1.shape[1]
    assert nin == NF + E.shape[1] + P.shape[1] + R.shape[1], (nin, W1.shape)
    # calibration: hidden activations on sample of training features
    feat = np.memmap(f"{calib_prefix}_feat.bin", dtype=np.float16, mode="r")
    n = feat.size // NF
    feat = feat.reshape(n, NF)
    ctx = np.fromfile(f"{calib_prefix}_ctx.bin", dtype=np.uint16, count=n).astype(np.int32)
    psym = np.fromfile(f"{calib_prefix}_psym.bin", dtype=np.uint8, count=n).astype(np.int32)
    rid = np.fromfile(f"{calib_prefix}_rid.bin", dtype=np.uint16, count=n).astype(np.int32)
    nsamp = min(n, 200000)
    idx = np.linspace(0, n-1, nsamp).astype(np.int64)
    h1s = []; h2s = []
    for i in range(0, nsamp, 8192):
        sl = idx[i:i+8192]
        x = mx.array(np.array(feat[sl]))
        c = mx.array(ctx[sl]); p = mx.array(psym[sl]); r = mx.array(rid[sl])
        e = mx.concatenate([x, model.emb(c), model.pemb(p), model.remb(r)], axis=1)
        a1 = nn.relu(model.l1(e)); a2 = nn.relu(model.l2(a1))
        mx.eval(a1, a2)
        h1s.append(np.array(a1)); h2s.append(np.array(a2))
    H1 = np.concatenate(h1s, axis=0); H2 = np.concatenate(h2s, axis=0)
    sa1 = np.percentile(H1, 99.9, axis=0) / 127.0
    sa2 = np.percentile(H2, 99.9, axis=0) / 127.0
    sa1 = np.maximum(sa1, 1e-6); sa2 = np.maximum(sa2, 1e-6)
    # input scales
    sx = 1.0 / 16.0
    s_emb = np.maximum(np.max(np.abs(E), axis=0) / 127.0, 1e-6)
    s_pemb = np.maximum(np.max(np.abs(P), axis=0) / 127.0, 1e-6)
    s_remb = np.maximum(np.max(np.abs(R), axis=0) / 127.0, 1e-6)
    s_in = np.concatenate([np.full(NF, sx), s_emb, s_pemb, s_remb])
    # quantize embeddings per dimension
    Eq = np.clip(np.round(E / s_emb[None, :]), -127, 127).astype(np.int8)
    Pq = np.clip(np.round(P / s_pemb[None, :]), -127, 127).astype(np.int8)
    Rq = np.clip(np.round(R / s_remb[None, :]), -127, 127).astype(np.int8)
    # layer 1: fold s_in into W1
    W1p = W1 * s_in[None, :]
    sw1 = np.maximum(np.max(np.abs(W1p), axis=1) / 127.0, 1e-9)
    W1q = np.clip(np.round(W1p / sw1[:, None]), -127, 127).astype(np.int8)
    mult1 = sw1 / sa1
    bias1 = b1 / sa1
    mult1_q = np.round(mult1 * 65536.0).astype(np.int64)
    bias1_q = np.round(bias1 * 65536.0).astype(np.int64)
    # layer 2: fold sa1 into W2
    W2p = W2 * sa1[None, :]
    sw2 = np.maximum(np.max(np.abs(W2p), axis=1) / 127.0, 1e-9)
    W2q = np.clip(np.round(W2p / sw2[:, None]), -127, 127).astype(np.int8)
    mult2 = sw2 / sa2
    bias2 = b2 / sa2
    mult2_q = np.round(mult2 * 65536.0).astype(np.int64)
    bias2_q = np.round(bias2 * 65536.0).astype(np.int64)
    # layer 3: fold sa2 into W3
    W3p = W3 * sa2[None, :]
    sw3 = np.maximum(np.max(np.abs(W3p), axis=1) / 127.0, 1e-9)
    W3q = np.clip(np.round(W3p / sw3[:, None]), -127, 127).astype(np.int8)
    # write model file
    with open(out_path, "wb") as f:
        f.write(b"SFM1")
        f.write(struct.pack("<IIIIIIII", NF, E.shape[1], P.shape[1], R.shape[1], h1, h2, NSYM, NCTX))
        f.write(struct.pack("<I", NRID))
        f.write(W1q.tobytes())
        f.write(mult1_q.astype("<i8").tobytes())
        f.write(bias1_q.astype("<i8").tobytes())
        f.write(W2q.tobytes())
        f.write(mult2_q.astype("<i8").tobytes())
        f.write(bias2_q.astype("<i8").tobytes())
        f.write(W3q.tobytes())
        f.write(sw3.astype("<f4").tobytes())
        f.write(b3.astype("<f4").tobytes())
        f.write(Eq.tobytes()); f.write(Pq.tobytes()); f.write(Rq.tobytes())
        f.write(s_in.astype("<f4").tobytes())
    print(f"wrote {out_path}: h1={h1} h2={h2} rdim={rdim} nin={nin} size={__import__('os').path.getsize(out_path)} B")
    # quick sanity: compare quantized int8 inference vs float on a few samples
    # (done in C codec; here print scales summary)
    print(f"sa1 range {sa1.min():.4f}..{sa1.max():.4f} sa2 {sa2.min():.4f}..{sa2.max():.4f}")

if __name__ == "__main__":
    main()
