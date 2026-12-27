import numpy as np, sys, struct, time
import mlx.core as mx
import mlx.nn as nn

D = "/tmp/sig_frontier/feat"
NF = 80; NSYM = 144; NCTX = 1080; NRID = 208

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

def load(prefix, n=None):
    feat = np.fromfile(f"{prefix}_feat.bin", dtype=np.float16)
    nn_ = feat.size // NF
    if n is None: n = nn_
    feat = feat[:n*NF].reshape(n, NF)
    sym = np.fromfile(f"{prefix}_sym.bin", dtype=np.uint8, count=n).astype(np.int32)
    ctx = np.fromfile(f"{prefix}_ctx.bin", dtype=np.uint16, count=n).astype(np.int32)
    psym = np.fromfile(f"{prefix}_psym.bin", dtype=np.uint8, count=n).astype(np.int32)
    rid = np.fromfile(f"{prefix}_rid.bin", dtype=np.uint16, count=n).astype(np.int32)
    eb = np.fromfile(f"{prefix}_eb.bin", dtype=np.uint8, count=n).astype(np.float32)
    return feat, sym, ctx, psym, rid, eb

def main():
    model_path = sys.argv[1]
    tr_prefix = sys.argv[2]
    ho_prefix = sys.argv[3]
    h1 = int(sys.argv[4]) if len(sys.argv) > 4 else 128
    h2 = int(sys.argv[5]) if len(sys.argv) > 5 else 128
    rdim = int(sys.argv[6]) if len(sys.argv) > 6 else 8
    model = MLP(h1, h2, rdim=rdim)
    z = np.load(model_path)
    params = {}
    for k in z.files:
        parts = k.split("/")
        cur = params
        for p in parts[:-1]: cur = cur.setdefault(p, {})
        cur[parts[-1]] = mx.array(z[k])
    model.update(params); mx.eval(model.parameters())
    trf, trs, trc, trp, trr, tre = load(tr_prefix)
    hof, hos, hoc, hop, hor, hoe = load(ho_prefix)
    print(f"tr {len(trs)} ho {len(hos)} ho eb {hoe.mean():.4f}", flush=True)
    # block grouping of reads in read order (8M-byte threshold)
    p='/tmp/sig_frontier/plasmid.ontr'
    with open(p,'rb') as f:
        hdr=f.read(16); nreads=struct.unpack('<Q',hdr[8:16])[0]
        lens=[]
        for r in range(nreads):
            meta=f.read(54); ns=struct.unpack('<I',meta[50:54])[0]; f.seek(ns*2,1); lens.append(ns)
    reads = sorted(set(trr.tolist()))
    block_of_read = {}
    cur = 16; blk = 0; first = True
    for r in reads:
        rec = 54 + lens[r]*2
        if not first and cur + rec > 51782132: blk += 1; cur = 16
        cur += rec; block_of_read[r] = blk; first = False
        if cur >= 8388608: blk += 1; cur = 16; first = True
    nblk = blk + (0 if first else 1)
    print(f"reads {len(reads)} blocks {nblk}", flush=True)
    # build per-block static tables from tr counts with smoothing
    tables = np.zeros((nblk, NCTX, NSYM), dtype=np.float32)
    for r in reads:
        b = block_of_read[r]
        m = (trr == r)
        np.add.at(tables[b], (trc[m], trs[m]), 1.0)
    # normalize with alpha smoothing
    alpha = 0.5
    tables = (tables + alpha) / (tables.sum(axis=2, keepdims=True) + alpha*NSYM)
    # evaluate on holdout
    lams = [0.0, 0.05, 0.1, 0.2, 0.3, 0.5, 1.0]
    bits = {l: 0.0 for l in lams}
    n = len(hos); bs = 16384
    for i in range(0, n, bs):
        sl = slice(i, min(i+bs, n))
        xb = mx.array(hof[sl]); cb = mx.array(hoc[sl]); pb = mx.array(hop[sl]); rb = mx.array(hor[sl])
        logits = model(xb, cb, pb, rb)
        mx.eval(logits)
        lg = np.array(logits).astype(np.float32)
        lg -= lg.max(axis=1, keepdims=True)
        pn = np.exp(lg); pn /= pn.sum(axis=1, keepdims=True)
        y = hos[sl]; c = hoc[sl]; r = hor[sl]
        bl = np.array([block_of_read[int(x)] for x in r])
        pt = tables[bl, c, y]
        pny = pn[np.arange(len(y)), y]
        for l in lams:
            p = (1-l)*pny + l*pt
            bits[l] += np.sum(-np.log2(np.maximum(p, 1e-12)))
    for l in lams:
        ce = bits[l]/n
        print(f"lambda={l:.2f}: CE={ce:.5f} total={ce+hoe.mean():.5f}", flush=True)

if __name__ == "__main__":
    main()
