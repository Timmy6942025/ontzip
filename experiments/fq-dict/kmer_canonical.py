import json, time, math, gc
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(seq); n_reads=len(lengths)
comp_lut=np.array([3,2,1,0], dtype=np.uint8)  # A<->T (0<->3), C<->G (1<->2)
print('loaded',time.time()-t0, flush=True)

def codes_for_read(b, k):
    l=len(b); n=l-k+1
    code=np.zeros(n, dtype=np.uint64)
    for j in range(k):
        code = (code << np.uint64(2)) | b[j:j+n].astype(np.uint64)
    return code

res={'N':int(N),'n_reads':int(n_reads),'k':{}}
for k in [15,21,31]:
    tk=time.time()
    canon_by_read=[]
    rev_frac_num=0; rev_frac_den=0
    for r in range(n_reads):
        b=seq[offsets[r]:offsets[r]+lengths[r]]
        cf=codes_for_read(b,k)
        rc=comp_lut[b[::-1]]
        cr=codes_for_read(rc,k)
        # revcomp of forward kmer at i is cr[l-k-i]
        cr_rev=cr[::-1]
        canon=np.minimum(cf, cr_rev)
        canon_by_read.append(canon)
        rev_frac_num += int((cr_rev < cf).sum()); rev_frac_den += len(cf)
    total=int(sum(len(c) for c in canon_by_read))
    all_codes=np.concatenate(canon_by_read)
    uk, cnt = np.unique(all_codes, return_counts=True)
    del all_codes
    D=len(uk); rep=cnt>=2
    stats={'total_kmers':total,'distinct':int(D),'frac_distinct':D/total,
           'occ_rep_frac':float(cnt[rep].sum()/total),'distinct_rep_frac':float(rep.sum()/D),
           'max_count':int(cnt.max()),'mean_count':float(total/D),
           'dict_2bit_bits_per_base':float(2*D/N),
           'rev_orientation_frac':rev_frac_num/rev_frac_den}
    # coverage by repeated canonical kmers
    covered=0; total_bases=0
    for r,codes in enumerate(canon_by_read):
        l=int(lengths[r]); total_bases+=l
        idx=np.searchsorted(uk, codes)
        f=rep[idx]
        p=np.arange(l, dtype=np.int64); lo=np.maximum(0,p-k+1)
        cs=np.concatenate(([0], np.cumsum(f, dtype=np.int32)))
        hi=np.minimum(p, len(f)-1)+1
        covered += int(((cs[hi]-cs[lo])>0).sum())
    stats['base_cov_rep']=covered/total_bases
    # cross-read df/first_read
    packed_list=[]
    for r,codes in enumerate(canon_by_read):
        u=np.unique(codes)
        packed_list.append((u << np.uint64(12)) | np.uint64(r))
    packed=np.concatenate(packed_list); del packed_list
    packed.sort()
    cs = packed >> np.uint64(12)
    starts=np.flatnonzero(np.concatenate(([True], cs[1:] != cs[:-1])))
    df=np.diff(np.concatenate((starts, [len(packed)]))).astype(np.uint32)
    uk_df=cs[starts]
    first_read=(packed[starts] & np.uint64(4095)).astype(np.uint16)
    assert np.array_equal(uk_df, uk)
    del packed, cs, starts
    cross=df>=2
    stats.update({'cross_shared_kmers':int(cross.sum()),'cross_shared_distinct_frac':float(cross.sum()/D),
                  'cross_shared_occ_frac':float(cnt[cross].sum()/total),'max_df':int(df.max()),'mean_df':float(df.mean())})
    novel_occ=0; seen_occ=0; covered_cross=0; covered_novel=0; covered_seen=0; total_bases=0
    for r,codes in enumerate(canon_by_read):
        l=int(lengths[r]); total_bases+=l
        idx=np.searchsorted(uk, codes)
        fr=first_read[idx]
        novel=fr==r; seen=fr<r
        novel_occ+=int(novel.sum()); seen_occ+=int(seen.sum())
        p=np.arange(l, dtype=np.int64); lo=np.maximum(0,p-k+1)
        for name,f in [('cross',cross[idx]),('novel',novel),('seen',seen)]:
            cs2=np.concatenate(([0], np.cumsum(f, dtype=np.int32)))
            hi=np.minimum(p, len(f)-1)+1
            c=int(((cs2[hi]-cs2[lo])>0).sum())
            if name=='cross': covered_cross+=c
            elif name=='novel': covered_novel+=c
            else: covered_seen+=c
    stats.update({'novel_occ_frac':novel_occ/total,'seen_occ_frac':seen_occ/total,
                  'intra_read_repeat_occ_frac':(novel_occ-D)/total,
                  'base_cov_cross':covered_cross/total_bases,'base_cov_novel':covered_novel/total_bases,'base_cov_seen':covered_seen/total_bases})
    res['k'][str(k)]=stats
    print('k',k,json.dumps(stats),'time %.1f'%(time.time()-tk), flush=True)
    with open('results/kmer_canonical.json','w') as f: json.dump(res,f,indent=1)
    del canon_by_read, uk, cnt, rep, df, uk_df, first_read, cross
    gc.collect()
print('done',time.time()-t0)
