#!/usr/bin/env python3
"""Print per-block FQZ5 section sizes from an ONTZ container."""
import struct, sys

def rv(d, p):
    v = 0; s = 0
    while True:
        b = d[p]; p += 1
        v |= (b & 127) << s
        if b < 128:
            return v, p
        s += 7

def main(path):
    d = open(path, 'rb').read()
    pos = 16
    bi = 0
    tot = {'hdr': 0, 'seq': 0, 'qual': 0, 'raw': 0, 'meta': 0, 'dict': 0, 'diff': 0}
    while pos + 40 <= len(d):
        h = d[pos:pos + 40]
        cl = struct.unpack_from('<I', h, 16)[0]
        if cl == 0:
            break
        comp = d[pos + 40:pos + 40 + cl]
        if comp[:4] == b'FQZ5':
            p = 5
            n, p = rv(comp, p); tb, p = rv(comp, p)
            hl, p = rv(comp, p); sl, p = rv(comp, p); ql, p = rv(comp, p)
            seq = comp[p + hl:p + hl + sl]
            q = 1; dl = 0
            if seq[0] & 1:
                dl, q = rv(seq, q); q += dl
            ml, q = rv(seq, q); q += ml
            rl, q = rv(seq, q); q += rl
            dfl, q = rv(seq, q); q += dfl
            print(f'b{bi} comp={cl} n={n} bases={tb} hdr={hl} seq={sl} qual={ql} '
                  f'qbpb={ql*8/tb:.4f} dict={dl} meta={ml} raw={rl} diff={dfl}')
            tot['hdr'] += hl; tot['seq'] += sl; tot['qual'] += ql
            tot['raw'] += rl; tot['meta'] += ml; tot['dict'] += dl; tot['diff'] += dfl
        else:
            print(f'b{bi} comp={cl} magic={comp[:4]}')
        pos += 40 + cl
        bi += 1
    print('blocks', bi, 'total', len(d), tot)

if __name__ == '__main__':
    main(sys.argv[1])
