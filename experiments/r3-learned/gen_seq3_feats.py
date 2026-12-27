import numpy as np
from features import load

def main():
    lens, off, q, s, read_id, pos = load()
    N = len(q)
    idx = np.arange(N, dtype=np.int64)
    def shift_s(k):
        a = np.full(N, 4, dtype=np.uint8)
        if k > 0:
            a[k:] = s[:-k].astype(np.uint8); a[k:][read_id[k:] != read_id[:-k]] = 4
        else:
            kk = -k; a[:-kk] = s[kk:].astype(np.uint8); a[:-kk][read_id[:-kk] != read_id[kk:]] = 4
        return a
    for k in [3, 4, 5, 6, 7]:
        np.save(f'feats/sp{k}.npy', shift_s(k))
        np.save(f'feats/sn{k}.npy', shift_s(-k))
    change = np.ones(N, dtype=bool)
    change[1:] = (s[1:] != s[:-1]) | (read_id[1:] != read_id[:-1])
    last_change = np.maximum.accumulate(np.where(change, idx, 0))
    run = (idx - last_change + 1).astype(np.int32)
    hp_prev = np.zeros(N, dtype=np.uint8)
    hp_prev[1:] = np.minimum(run[:-1], 9)
    hp_prev[1:][read_id[1:] != read_id[:-1]] = 0
    np.save('feats/hp_prev.npy', hp_prev)
    hp_prev2 = np.zeros(N, dtype=np.uint8)
    hp_prev2[2:] = np.minimum(run[:-2], 9)
    hp_prev2[2:][read_id[2:] != read_id[:-2]] = 0
    np.save('feats/hp_prev2.npy', hp_prev2)
    isgc = ((s == 1) | (s == 2)).astype(np.int32)
    gcg = np.concatenate([[0], np.cumsum(isgc)])
    st = np.repeat(off[:-1], lens)
    for name, half in [('gc8', 4), ('gc4', 2)]:
        lo = np.maximum(pos - half, 0)
        hi = np.minimum(pos + half, np.repeat(lens, lens))
        gc = gcg[st + hi] - gcg[st + lo]
        np.save(f'feats/{name}.npy', np.clip(gc, 0, 2 * half).astype(np.uint8))
    print('seq3 features written to feats/')

if __name__ == '__main__':
    main()
