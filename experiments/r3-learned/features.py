import numpy as np, pickle, time, os, re, gzip

def load():
    lens = pickle.load(open('lens.pkl','rb'))
    seqs = open('seqs.bin','rb').read()
    quals = open('quals.bin','rb').read()
    N = len(quals)
    off = np.zeros(len(lens)+1, dtype=np.int64); off[1:] = np.cumsum(lens)
    qmap = np.full(256, 255, dtype=np.uint8)
    for b in range(34,122): qmap[b] = b-34
    qmap[123] = 88
    q = qmap[np.frombuffer(quals, dtype=np.uint8)].astype(np.int16)
    lut = np.zeros(256, dtype=np.uint8); lut[ord('A')]=0; lut[ord('C')]=1; lut[ord('G')]=2; lut[ord('T')]=3
    s = lut[np.frombuffer(seqs, dtype=np.uint8)].astype(np.int8)
    read_id = np.repeat(np.arange(len(lens), dtype=np.int32), lens)
    pos = (np.arange(N, dtype=np.int64) - np.repeat(off[:-1], lens)).astype(np.int32)
    return lens, off, q, s, read_id, pos

def build_features(lens, off, q, s, read_id, pos):
    N = len(q)
    t0=time.time()
    idx = np.arange(N, dtype=np.int64)
    qm = []
    for k in range(1,9):
        a = np.full(N, 89, dtype=np.uint8)
        a[k:] = q[:-k].astype(np.uint8)
        a[k:][read_id[k:] != read_id[:-k]] = 89
        qm.append(a)
    print('qm', round(time.time()-t0,1), flush=True)
    cs = np.cumsum(q.astype(np.int64))
    g = np.concatenate([[0], cs])
    st = np.repeat(off[:-1], lens)
    def lmean(K):
        lo = np.maximum(pos - K, 0)
        sm = g[idx] - g[st + lo]
        cnt = np.maximum(np.minimum(pos, K), 1)
        return (sm / cnt).astype(np.float32)
    means = {K: lmean(K) for K in [4,8,16,32,64,128,256]}
    print('means', round(time.time()-t0,1), flush=True)
    q2 = q.astype(np.int64)*q.astype(np.int64)
    g2 = np.concatenate([[0], np.cumsum(q2)])
    def lstd(K, m):
        lo = np.maximum(pos - K, 0)
        sm2 = g2[idx] - g2[st + lo]
        cnt = np.maximum(np.minimum(pos, K), 1)
        return np.sqrt(np.maximum(sm2/cnt - m.astype(np.float64)**2, 0)).astype(np.float32)
    std8 = lstd(8, means[8]); std32 = lstd(32, means[32])
    rm = ((g[idx] - g[st]) / np.maximum(pos, 1)).astype(np.float32)
    rm[pos==0] = 30.0
    print('std/rm', round(time.time()-t0,1), flush=True)
    def shift_s(k):
        a = np.full(N, 4, dtype=np.uint8)
        if k>0:
            a[k:] = s[:-k].astype(np.uint8); a[k:][read_id[k:] != read_id[:-k]] = 4
        elif k<0:
            kk=-k
            a[:-kk] = s[kk:].astype(np.uint8); a[:-kk][read_id[:-kk] != read_id[kk:]] = 4
        return a
    sp1 = shift_s(1); sp2 = shift_s(2); sn1 = shift_s(-1); sn2 = shift_s(-2)
    su = s.astype(np.uint8)
    change = np.ones(N, dtype=bool)
    change[1:] = (s[1:] != s[:-1]) | (read_id[1:] != read_id[:-1])
    last_change = np.maximum.accumulate(np.where(change, idx, 0))
    hp = np.minimum(idx - last_change + 1, 9).astype(np.uint8)
    ch_next = np.ones(N, dtype=bool)
    ch_next[:-1] = (s[1:] != s[:-1]) | (read_id[1:] != read_id[:-1])
    # next change index at or after t
    nxt_change = np.minimum.accumulate(np.where(ch_next[::-1], idx[::-1], N))[::-1]
    same_next = np.zeros(N, dtype=bool)
    same_next[:-1] = (s[1:] == s[:-1]) & (read_id[1:] == read_id[:-1])
    tmp = np.zeros(N, dtype=np.int64)
    tmp[:-1] = nxt_change[1:] - idx[1:]
    hpn = np.where(same_next, np.minimum(tmp, 9), 0).astype(np.uint8)
    print('hp', round(time.time()-t0,1), flush=True)
    k3 = ((sp1.astype(np.int16)*4 + su.astype(np.int16))*4 + sn1.astype(np.int16)).astype(np.uint16)
    k3[(sp1==4)|(sn1==4)] = 64
    k5 = ((((sp2.astype(np.int32)*4 + sp1.astype(np.int32))*4 + su.astype(np.int32))*4 + sn1.astype(np.int32))*4 + sn2.astype(np.int32)).astype(np.uint16)
    k5[(sp2==4)|(sp1==4)|(sn1==4)|(sn2==4)] = 1024
    posb = np.where(pos < 16, pos, 16 + np.minimum((np.log2(np.maximum(pos,1))).astype(np.int32), 24)).astype(np.uint8)
    endpos = np.repeat(lens, lens).astype(np.int32) - 1 - pos
    endb = np.where(endpos < 16, endpos, 16 + np.minimum((np.log2(np.maximum(endpos,1))).astype(np.int32), 24)).astype(np.uint8)
    relb = np.minimum((pos.astype(np.int64) * 10 // np.repeat(lens, lens)).astype(np.uint8), 9)
    lenb = np.minimum((np.log2(lens.astype(np.float64))).astype(np.int32), 20).astype(np.uint8)
    lenb_p = np.repeat(lenb, lens)
    qch = np.ones(N, dtype=bool)
    qch[1:] = (q[1:] != q[:-1]) | (read_id[1:] != read_id[:-1])
    qlast = np.maximum.accumulate(np.where(qch, idx, 0))
    qrun = np.zeros(N, dtype=np.uint8)
    qrun[1:] = np.minimum(idx[1:] - qlast[:-1], 9)
    qrun[1:][read_id[1:] != read_id[:-1]] = 0
    d1 = np.clip(qm[0].astype(np.int16) - qm[1].astype(np.int16) + 8, 0, 16).astype(np.uint8)
    d2 = np.clip(qm[1].astype(np.int16) - qm[2].astype(np.int16) + 8, 0, 16).astype(np.uint8)
    def mb(m): return np.clip((m * 0.5).astype(np.int32), 0, 44).astype(np.uint8)
    # channel bucket from header
    raw = gzip.open('/Users/Timothy/ontzip/corpora/gm24631_271.fastq.gz','rb').read()
    lines = raw.split(b'\n')
    hdr_re = re.compile(rb'^@([0-9a-f-]{36}) runid=([0-9a-f]{40}) sampleid=(\S+) read=(\d+) ch=(\d+) start_time=(\S+)$')
    chs = np.zeros(len(lens), dtype=np.int32)
    for i in range(len(lens)):
        m = hdr_re.match(lines[4*i]); chs[i] = int(m.group(5))
    chb = np.minimum((chs >> 5), 15).astype(np.uint8)
    chb_p = np.repeat(chb, lens)
    feats = {
        'q1': qm[0], 'q2': qm[1], 'q3': qm[2], 'q4': qm[3], 'q5': qm[4], 'q6': qm[5],
        'd1': d1, 'd2': d2,
        'm4': mb(means[4]), 'm8': mb(means[8]), 'm16': mb(means[16]), 'm32': mb(means[32]),
        'm64': mb(means[64]), 'm128': mb(means[128]), 'm256': mb(means[256]),
        's8': np.minimum((std8*0.5).astype(np.int32), 15).astype(np.uint8),
        's32': np.minimum((std32*0.5).astype(np.int32), 15).astype(np.uint8),
        'rm': mb(rm),
        'base': su, 'sp1': sp1, 'sn1': sn1, 'sp2': sp2, 'sn2': sn2,
        'hp': hp, 'hpn': hpn, 'k3': k3, 'k5': k5,
        'posb': posb, 'endb': endb, 'relb': relb, 'lenb': lenb_p,
        'qrun': qrun, 'chb': chb_p,
    }
    print('features built', round(time.time()-t0,2), 's', flush=True)
    return feats

if __name__ == '__main__':
    lens, off, q, s, read_id, pos = load()
    feats = build_features(lens, off, q, s, read_id, pos)
    os.makedirs('feats', exist_ok=True)
    np.save('feats/q.npy', q.astype(np.uint8))
    np.save('feats/read_id.npy', read_id)
    for k,v in feats.items():
        np.save(f'feats/{k}.npy', v)
        print(k, v.dtype, int(v.min()), int(v.max()), flush=True)
    print('saved')
