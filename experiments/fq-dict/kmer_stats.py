import json, time, math, gc
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(seq); n_reads=len(lengths)
print('loaded',N,'reads',n_reads,time.time()-t0, flush=True)

def codes_for_read(b, k):
    l=len(b); n=l-k+1
    code=np.zeros(n, dtype=np.uint64)
    for j in range(k):
        code = (code << np.uint64(2)) | b[j:j+n].astype(np.uint64)
    return code

def coverage_multi(codes_by_read, lengths, k, uk, flags):
    """flags: dict name -> bool array aligned with uk. Returns dict name -> covered bases fraction."""
    covered={name:0 for name in flags}
    total=0
    for r,codes in enumerate(codes_by_read):
        l=int(lengths[r]); total+=l
        idx=np.searchsorted(uk, codes)
        p=np.arange(l, dtype=np.int64)
        lo=np.maximum(0, p-k+1)
        for name,fl in flags.items():
            f=fl[idx]
            cs=np.concatenate(([0], np.cumsum(f, dtype=np.int32)))
            hi=np.minimum(p, len(f)-1)+1
            cnt=cs[hi]-cs[lo]
            covered[name]+=int((cnt>0).sum())
    return {name: covered[name]/total for name in flags}

res={'N':int(N),'n_reads':int(n_reads),'k':{}}
for k in [11,15,21,31]:
    tk=time.time()
    codes_by_read=[codes_for_read(seq[offsets[r]:offsets[r]+lengths[r]], k) for r in range(n_reads)]
    total=int(sum(len(c) for c in codes_by_read))
    all_codes=np.concatenate(codes_by_read)
    uk, cnt = np.unique(all_codes, return_counts=True)
    del all_codes
    D=len(uk)
    rep = cnt >= 2
    stats={
      'total_kmers':total,'distinct':int(D),'frac_distinct':D/total,
      'occ_rep_frac':float(cnt[rep].sum()/total),'distinct_rep_frac':float(rep.sum()/D),
      'max_count':int(cnt.max()),'mean_count':float(total/D),
      'count_hist':{'1':int((cnt==1).sum()),'2':int((cnt==2).sum()),'3-4':int(((cnt>=3)&(cnt<=4)).sum()),
                    '5-10':int(((cnt>=5)&(cnt<=10)).sum()),'11-100':int(((cnt>=11)&(cnt<=100)).sum()),'>100':int((cnt>100).sum())},
      'dict_2bit_bits_per_base':float(2*D/N),'naive_2k_bits_per_base':float(2*k*D/N),
    }
    # entropy of k-mer distribution
    p=cnt.astype(np.float64)/total
    stats['H_kmer_bits']=float(-np.sum(p*np.log2(p)))
    print('k',k,'total',total,'distinct',D,'frac_distinct %.6f'%(D/total),'occ_rep %.6f'%(cnt[rep].sum()/total),'2D/N %.6f'%(2*D/N),'time %.1f'%(time.time()-tk), flush=True)
    # coverage by repeated k-mers (global count>=2)
    cov=coverage_multi(codes_by_read, lengths, k, uk, {'rep':rep})
    stats['base_cov_rep']=cov['rep']
    print('  base_cov_rep %.6f'%cov['rep'], flush=True)
    if k <= 21:
        # cross-read document frequency
        packed_list=[]
        for r,codes in enumerate(codes_by_read):
            u=np.unique(codes)
            packed_list.append((u << np.uint64(12)) | np.uint64(r))
        packed=np.concatenate(packed_list); del packed_list
        packed.sort()
        cs = packed >> np.uint64(12)
        starts=np.flatnonzero(np.concatenate(([True], cs[1:] != cs[:-1])))
        df=np.diff(np.concatenate((starts, [len(packed)]))).astype(np.uint32)
        uk_df=cs[starts]
        first_read=(packed[starts] & np.uint64(4095)).astype(np.uint16)
        assert np.array_equal(uk_df, uk), 'uk mismatch'
        del packed, cs, starts
        cross = df >= 2
        stats.update({
          'cross_shared_kmers':int(cross.sum()),'cross_shared_distinct_frac':float(cross.sum()/D),
          'cross_shared_occ_frac':float(cnt[cross].sum()/total),
          'max_df':int(df.max()),'mean_df':float(df.mean()),
          'df_hist':{'1':int((df==1).sum()),'2':int((df==2).sum()),'3-4':int(((df>=3)&(df<=4)).sum()),
                     '5-10':int(((df>=5)&(df<=10)).sum()),'11-100':int(((df>=11)&(df<=100)).sum()),'>100':int((df>100).sum())},
        })
        print('  cross_shared_kmers',int(cross.sum()),'distinct_frac %.6f'%(cross.sum()/D),'occ_frac %.6f'%(cnt[cross].sum()/total),'max_df',int(df.max()), flush=True)
        # coverage by cross-shared, novel (first_read == r), seen (first_read < r)
        # compute per-read novel/seen occurrence counts and coverage
        novel_occ=0; seen_occ=0; intra_occ=0
        cov2={}
        # custom loop for coverage of cross, novel, seen
        covered_cross=0; covered_novel=0; covered_seen=0; total_bases=0
        for r,codes in enumerate(codes_by_read):
            l=int(lengths[r]); total_bases+=l
            idx=np.searchsorted(uk, codes)
            fr=first_read[idx]
            novel = fr == r
            seen = fr < r
            novel_occ += int(novel.sum()); seen_occ += int(seen.sum())
            # intra-read repeats: occurrences in first read beyond first occurrence per kmer
            # count distinct codes with first_read==r in this read
            # (we'll compute total novel distinct = D; intra = novel_occ - D)
            p=np.arange(l, dtype=np.int64); lo=np.maximum(0, p-k+1)
            for name, f in [('cross', cross[idx]), ('novel', novel), ('seen', seen)]:
                cs=np.concatenate(([0], np.cumsum(f, dtype=np.int32)))
                hi=np.minimum(p, len(f)-1)+1
                cntpos=cs[hi]-cs[lo]
                c=int((cntpos>0).sum())
                if name=='cross': covered_cross+=c
                elif name=='novel': covered_novel+=c
                else: covered_seen+=c
        stats.update({
          'novel_occ_frac':novel_occ/total,'seen_occ_frac':seen_occ/total,
          'intra_read_repeat_occ_frac':(novel_occ-D)/total,
          'base_cov_cross':covered_cross/total_bases,
          'base_cov_novel':covered_novel/total_bases,
          'base_cov_seen':covered_seen/total_bases,
        })
        print('  novel_occ %.6f seen_occ %.6f intra_occ %.6f cov_cross %.6f cov_novel %.6f cov_seen %.6f'%(
            novel_occ/total, seen_occ/total, (novel_occ-D)/total, covered_cross/total_bases, covered_novel/total_bases, covered_seen/total_bases), flush=True)
        del df, uk_df, first_read, cross
    res['k'][str(k)]=stats
    with open('results/kmer_stats.json','w') as f: json.dump(res,f,indent=1)
    del codes_by_read, uk, cnt, rep
    gc.collect()
print('done',time.time()-t0)
