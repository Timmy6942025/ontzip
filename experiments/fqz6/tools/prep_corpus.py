#!/usr/bin/env python3
"""Extract train/test read arrays (q, s, lens, chs) for a FASTQ corpus.
Usage: prep_corpus.py <fastq[.gz]> <outdir> <train_mod> <train_rem> <test_mod> <test_rem> <n_test_reads>
Quality alphabet is the sorted unique set of quality bytes (must be contiguous 34..K+33).
"""
import sys, gzip, hashlib, re, os
import numpy as np

def main():
    src, outdir = sys.argv[1], sys.argv[2]
    train_mod, train_rem = int(sys.argv[3]), int(sys.argv[4])
    test_mod, test_rem = int(sys.argv[5]), int(sys.argv[6])
    n_test = int(sys.argv[7])
    os.makedirs(outdir, exist_ok=True)
    f = gzip.open(src, 'rb') if src.endswith('.gz') else open(src, 'rb')
    qs = []; ss = []; lens = []; chs = []
    n_reads = 0; total_bases = 0; n_train = 0; n_test_got = 0
    qmin = 255; qmax = 0
    h = hashlib.sha256()
    ch_re = re.compile(rb' ch=(\d+)')
    while True:
        hdr = f.readline()
        if not hdr: break
        seq = f.readline(); plus = f.readline(); qual = f.readline()
        h.update(hdr); h.update(seq); h.update(plus); h.update(qual)
        seq = seq.rstrip(b'\n'); qual = qual.rstrip(b'\n')
        L = len(seq)
        total_bases += L
        r = n_reads; n_reads += 1
        take = False
        if r % train_mod == train_rem:
            take = True; n_train += 1
        elif r % test_mod == test_rem and n_test_got < n_test:
            take = True; n_test_got += 1
        if take:
            q = np.frombuffer(qual, dtype=np.uint8)
            if len(q):
                qmin = min(qmin, int(q.min())); qmax = max(qmax, int(q.max()))
            qs.append(q)
            lut = np.zeros(256, dtype=np.uint8)
            lut[ord('A')] = 0; lut[ord('C')] = 1; lut[ord('G')] = 2; lut[ord('T')] = 3
            ss.append(lut[np.frombuffer(seq, dtype=np.uint8)])
            lens.append(L)
            m = ch_re.search(hdr)
            chs.append(int(m.group(1)) if m else 0)
    f.close()
    print(f'reads={n_reads} bases={total_bases} train_reads={n_train} test_reads={n_test_got} qmin={qmin} qmax={qmax} sha256={h.hexdigest()}')
    K = qmax - qmin + 1
    assert qmin == 34, qmin
    qall = np.concatenate(qs).astype(np.uint8) - np.uint8(qmin)
    sall = np.concatenate(ss).astype(np.uint8)
    lens_arr = np.array(lens, dtype=np.int32)
    chs_arr = np.array(chs, dtype=np.int32)
    qall.tofile(os.path.join(outdir, 'q.bin'))
    sall.tofile(os.path.join(outdir, 's.bin'))
    lens_arr.tofile(os.path.join(outdir, 'lens.bin'))
    chs_arr.tofile(os.path.join(outdir, 'chs.bin'))
    with open(os.path.join(outdir, 'meta.txt'), 'w') as mf:
        mf.write(f'K={K} qmin={qmin} qmax={qmax} nreads={len(lens)} bases={len(qall)} train_reads={n_train} test_reads={n_test_got} test_start={n_train}\n')
    print('K', K, 'positions', len(qall), 'test_start', n_train)

if __name__ == '__main__':
    main()
