import gzip, math, time
import numpy as np

FASTQ = '/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz'
LN2 = math.log(2.0)

def load_fastq(path=FASTQ):
    headers = []
    seqs = []
    quals = []
    with gzip.open(path, 'rb') as f:
        while True:
            h = f.readline()
            if not h:
                break
            s = f.readline().rstrip(b'\n')
            p = f.readline()
            q = f.readline().rstrip(b'\n')
            headers.append(h.rstrip(b'\n'))
            seqs.append(s)
            quals.append(q)
    return headers, seqs, quals

def to_arrays(seqs, quals):
    lengths = np.array([len(s) for s in seqs], dtype=np.int64)
    offsets = np.zeros(len(seqs), dtype=np.int64)
    if len(seqs) > 1:
        offsets[1:] = np.cumsum(lengths[:-1])
    seq_raw = np.frombuffer(b''.join(seqs), dtype=np.uint8)
    qual_raw = np.frombuffer(b''.join(quals), dtype=np.uint8)
    lut = np.zeros(256, dtype=np.uint8)
    lut[ord('A')] = 0
    lut[ord('C')] = 1
    lut[ord('G')] = 2
    lut[ord('T')] = 3
    seq = lut[seq_raw]
    qlut = np.zeros(256, dtype=np.uint8)
    qvals = [v for v in range(34, 124) if v != 122]
    for i, v in enumerate(qvals):
        qlut[v] = i
    qual = qlut[qual_raw]
    return seq, qual, offsets, lengths

def full_context(x, offsets, lengths, k, direction, alphabet, sentinel):
    """Context id for every position; missing symbols use sentinel.
    direction: 'prev', 'next', 'both' (k on each side).
    prev ctx = sum_{j=1..k} sym[i-j] * A^(j-1)
    next ctx = sum_{j=1..k} sym[i+j] * A^(j-1)
    both ctx = prev + next * A^k
    """
    N = len(x)
    dtype = np.uint32 if (alphabet ** (2 * k if direction == 'both' else k)) < 2**32 else np.uint64
    def one_side(dirn):
        ctx = np.zeros(N, dtype=dtype)
        for j in range(1, k + 1):
            sym = np.full(N, sentinel, dtype=dtype)
            if dirn == 'prev':
                sym[j:] = x[:-j]
                for s, l in zip(offsets, lengths):
                    if l > 0:
                        e = min(s + j, s + l)
                        sym[s:e] = sentinel
            else:
                sym[:-j] = x[j:]
                for s, l in zip(offsets, lengths):
                    if l > 0:
                        e = s + l
                        b = max(s, e - j)
                        sym[b:e] = sentinel
            ctx += sym * dtype(alphabet ** (j - 1))
        return ctx
    if direction == 'prev':
        return one_side('prev')
    if direction == 'next':
        return one_side('next')
    if direction == 'both':
        p = one_side('prev').astype(np.uint64)
        n = one_side('next').astype(np.uint64)
        return (p + n * np.uint64(alphabet ** k)).astype(dtype)
    raise ValueError(direction)

def entropy_from_counts(counts, A_q, N):
    """counts: 1-D int array of length n_ctx*A_q (or 2-D). Returns dict."""
    c = np.asarray(counts, dtype=np.int64).reshape(-1, A_q)
    n_c = c.sum(axis=1)
    nz = c > 0
    nz_cells = int(nz.sum())
    nz_ctx = int((n_c > 0).sum())
    clogc = np.zeros_like(c, dtype=np.float64)
    clogc[nz] = c[nz] * np.log2(c[nz].astype(np.float64))
    sum_clogc = clogc.sum(axis=1)
    with np.errstate(divide='ignore', invalid='ignore'):
        h_c = np.where(n_c > 0, np.log2(np.maximum(n_c, 1).astype(np.float64)) - sum_clogc / np.maximum(n_c, 1), 0.0)
    H = float((n_c * h_c).sum() / N)
    mm = (nz_cells - nz_ctx) / (2.0 * N * LN2)
    return {'H': H, 'H_mm': H + mm, 'mm': mm, 'cells': nz_cells, 'contexts': nz_ctx, 'N': int(N)}

def entropy_sparse_keys(keys, A_q, N):
    """keys uint64 = ctx*A_q + q. Returns dict."""
    uk, cnt = np.unique(keys, return_counts=True)
    ctx_u = uk // np.uint64(A_q)
    starts = np.flatnonzero(np.concatenate(([True], ctx_u[1:] != ctx_u[:-1])))
    n_ctx = np.add.reduceat(cnt, starts)
    sizes = np.diff(np.concatenate((starts, [len(uk)])))
    n_per_key = np.repeat(n_ctx, sizes)
    H = float(np.sum(cnt.astype(np.float64) * (np.log2(n_per_key.astype(np.float64)) - np.log2(cnt.astype(np.float64)))) / N)
    mm = (len(uk) - len(starts)) / (2.0 * N * LN2)
    return {'H': H, 'H_mm': H + mm, 'mm': mm, 'cells': int(len(uk)), 'contexts': int(len(starts)), 'N': int(N)}

def split_mask(offsets, lengths, test_mod=5, test_rem=0):
    """Boolean mask over positions: test reads are those with index % test_mod == test_rem."""
    N = int(offsets[-1] + lengths[-1]) if len(lengths) else 0
    mask = np.zeros(N, dtype=bool)
    for r, (s, l) in enumerate(zip(offsets, lengths)):
        if r % test_mod == test_rem:
            mask[s:s+l] = True
    return mask

def heldout_order_dense(x, ctx_max, mask_test, k, A_ctx, A_q, alphas=(1.0,)):
    """Interpolated held-out cross-entropy for orders 0..k using dense counts.
    ctx_max: full context id for order k (low digits = most recent symbols).
    Returns dict alpha -> list of bits/symbol for orders 0..k.
    """
    N = len(x)
    q_train = x[~mask_test].astype(np.int64)
    q_test = x[mask_test].astype(np.int64)
    ctx_train_max = ctx_max[~mask_test].astype(np.int64)
    ctx_test_max = ctx_max[mask_test].astype(np.int64)
    N_train = len(q_train)
    N_test = len(q_test)
    p = {}
    for a in alphas:
        c0 = np.bincount(q_train, minlength=A_q).astype(np.float64)
        p[a] = (c0[q_test] + a) / (N_train + a * A_q)
    res = {a: [] for a in alphas}
    for a in alphas:
        res[a].append(float(-np.mean(np.log2(p[a]))))
    for j in range(1, k + 1):
        mod = A_ctx ** j
        ctx_tr = ctx_train_max % mod
        ctx_te = ctx_test_max % mod
        key_tr = ctx_tr * A_q + q_train
        key_te = ctx_te * A_q + q_test
        counts = np.bincount(key_tr, minlength=mod * A_q)
        n_ctx = counts.reshape(-1, A_q).sum(axis=1)
        c_te = counts[key_te].astype(np.float64)
        n_te = n_ctx[ctx_te].astype(np.float64)
        for a in alphas:
            p[a] = (c_te + a * p[a]) / (n_te + a)
            res[a].append(float(-np.mean(np.log2(p[a]))))
        del counts, n_ctx, c_te, n_te, key_tr, key_te, ctx_tr, ctx_te
    return res

def heldout_dense_chain(x, ctx_max, mask_test, k, A_ctx, A_q, alpha=1.0):
    """Interpolated held-out cross-entropy for orders 0..k using dense counts.
    Returns (bits_list, p_last) where p_last is the test probability at order k.
    """
    q_train = x[~mask_test].astype(np.int64)
    q_test = x[mask_test].astype(np.int64)
    ctx_train_max = ctx_max[~mask_test].astype(np.int64)
    ctx_test_max = ctx_max[mask_test].astype(np.int64)
    N_train = len(q_train)
    c0 = np.bincount(q_train, minlength=A_q).astype(np.float64)
    p = (c0[q_test] + alpha) / (N_train + alpha * A_q)
    bits = [float(-np.mean(np.log2(p)))]
    for j in range(1, k + 1):
        mod = A_ctx ** j
        ctx_tr = ctx_train_max % mod
        ctx_te = ctx_test_max % mod
        key_tr = ctx_tr * A_q + q_train
        key_te = ctx_te * A_q + q_test
        counts = np.bincount(key_tr, minlength=mod * A_q)
        n_ctx = counts.reshape(-1, A_q).sum(axis=1)
        c_te = counts[key_te].astype(np.float64)
        n_te = n_ctx[ctx_te].astype(np.float64)
        p = (c_te + alpha * p) / (n_te + alpha)
        bits.append(float(-np.mean(np.log2(p))))
        del counts, n_ctx, c_te, n_te, key_tr, key_te, ctx_tr, ctx_te
    return bits, p

def heldout_sparse_ctx(ctx_train, q_train, ctx_test, q_test, p_backoff, A_q, ctx_space=None, alpha=1.0):
    """One interpolated sparse context layer: p = (count(ctx,q) + alpha*p_backoff)/(n_ctx+alpha)."""
    key_tr = ctx_train.astype(np.uint64) * np.uint64(A_q) + q_train.astype(np.uint64)
    key_te = ctx_test.astype(np.uint64) * np.uint64(A_q) + q_test.astype(np.uint64)
    uk, cnt = np.unique(key_tr, return_counts=True)
    idx = np.searchsorted(uk, key_te)
    idx_c = np.minimum(idx, len(uk) - 1)
    hit = (idx < len(uk)) & (uk[idx_c] == key_te)
    c_te = np.where(hit, cnt[idx_c], 0).astype(np.float64)
    if ctx_space is not None and ctx_space <= 120_000_000:
        n_arr = np.bincount(ctx_train.astype(np.int64), minlength=ctx_space)
        n_te = n_arr[ctx_test.astype(np.int64)].astype(np.float64)
        del n_arr
    else:
        uctx, ncnt = np.unique(ctx_train.astype(np.uint64), return_counts=True)
        idx2 = np.searchsorted(uctx, ctx_test.astype(np.uint64))
        idx2c = np.minimum(idx2, len(uctx) - 1)
        hit2 = (idx2 < len(uctx)) & (uctx[idx2c] == ctx_test.astype(np.uint64))
        n_te = np.where(hit2, ncnt[idx2c], 0).astype(np.float64)
        del uctx, ncnt
    p = (c_te + alpha * p_backoff) / (n_te + alpha)
    bits = float(-np.mean(np.log2(p)))
    return bits, p
