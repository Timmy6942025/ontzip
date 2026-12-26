import json, time, math, gc
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(seq); n_reads=len(lengths)
print('loaded',N,time.time()-t0, flush=True)

def codes_for_read(b, k):
    l=len(b); n=l-k+1
    code=np.zeros(n, dtype=np.uint64)
    for j in range(k):
        code = (code << np.uint64(2)) | b[j:j+n].astype(np.uint64)
    return code

res={'N':int(N),'n_reads':int(n_reads),'k':{}}
for k in [15,21,31]:
    tk=time.time()
    codes_by_read=[codes_for_read(seq[offsets[r]:offsets[r]+lengths[r]], k) for r in range(n_reads)]
    total=int(sum(len(c) for c in codes_by_read))
    all_codes=np.concatenate(codes_by_read)
    uk, cnt = np.unique(all_codes, return_counts=True)
    del all_codes
    D=len(uk)
    mask=(np.uint64(1) << np.uint64(2*(k-1))) - np.uint64(1)
    prefix = uk >> np.uint64(2)
    suffix = uk & mask
    up, out_cnt = np.unique(prefix, return_counts=True)
    us, in_cnt = np.unique(suffix, return_counts=True)
    # out-degree of prefix node (always exists)
    idx_p = np.searchsorted(up, prefix)
    out_deg_prefix = out_cnt[idx_p].astype(np.uint32)
    # in-degree of prefix node (0 if absent)
    idx_p_in = np.searchsorted(us, prefix)
    idx_p_in_c = np.minimum(idx_p_in, len(us)-1)
    hit_p = (idx_p_in < len(us)) & (us[idx_p_in_c] == prefix)
    in_deg_prefix = np.where(hit_p, in_cnt[idx_p_in_c], 0).astype(np.uint32)
    # out-degree of suffix node (0 if absent)
    idx_s_out = np.searchsorted(up, suffix)
    idx_s_out_c = np.minimum(idx_s_out, len(up)-1)
    hit_s = (idx_s_out < len(up)) & (up[idx_s_out_c] == suffix)
    out_deg_suffix = np.where(hit_s, out_cnt[idx_s_out_c], 0).astype(np.uint32)
    start = (in_deg_prefix != 1) | (out_deg_prefix != 1)
    U = int(start.sum())
    unitig_bases = D + U*(k-1)
    # path cost uniform: sum log2(out_deg) over all k-mer occurrences
    sum_log2_out = 0.0
    for codes in codes_by_read:
        idx = np.searchsorted(uk, codes)
        od = out_deg_prefix[idx]
        m = od > 1
        if m.any():
            sum_log2_out += float(np.sum(np.log2(od[m].astype(np.float64))))
    # empirical path cost: H(next_base | prefix node) over all k-mer occurrences
    # keys = prefix * 4 + (kmer & 3); prefix fits 2(k-1) bits, key fits 2k bits
    keys_list=[]
    for codes in codes_by_read:
        keys_list.append((codes >> np.uint64(2)) * np.uint64(4) + (codes & np.uint64(3)))
    keys=np.concatenate(keys_list); del keys_list
    uk2, cnt2 = np.unique(keys, return_counts=True)
    node = uk2 >> np.uint64(2)
    starts = np.flatnonzero(np.concatenate(([True], node[1:] != node[:-1])))
    n_node = np.add.reduceat(cnt2, starts)
    sizes = np.diff(np.concatenate((starts, [len(uk2)])))
    n_per = np.repeat(n_node, sizes)
    H_next = float(np.sum(cnt2.astype(np.float64)*(np.log2(n_per.astype(np.float64))-np.log2(cnt2.astype(np.float64))))/total)
    del keys, uk2, cnt2, node, starts, n_node, sizes, n_per
    first_bits = n_reads * 2 * k
    path_bits_uniform = first_bits + sum_log2_out
    path_bits_emp = first_bits + H_next * total
    dict_bits_2D = 2.0 * D
    dict_bits_unitig = 2.0 * unitig_bases
    stats={
      'total_kmers':total,'distinct':int(D),'frac_distinct':D/total,
      'nodes_prefix':int(len(up)),'nodes_suffix':int(len(us)),
      'unitigs':U,'unitig_bases':int(unitig_bases),
      'dict_2D_bits_per_base':dict_bits_2D/N,
      'dict_unitig_bits_per_base':dict_bits_unitig/N,
      'path_uniform_bits_per_base':path_bits_uniform/N,
      'path_empirical_bits_per_base':path_bits_emp/N,
      'H_next_given_node':H_next,
      'total_2D_uniform_bits_per_base':(dict_bits_2D+path_bits_uniform)/N,
      'total_unitig_uniform_bits_per_base':(dict_bits_unitig+path_bits_uniform)/N,
      'total_2D_empirical_bits_per_base':(dict_bits_2D+path_bits_emp)/N,
      'total_unitig_empirical_bits_per_base':(dict_bits_unitig+path_bits_emp)/N,
    }
    res['k'][str(k)]=stats
    print('k',k,json.dumps(stats),'time %.1f'%(time.time()-tk), flush=True)
    with open('results/debruijn_bound.json','w') as f: json.dump(res,f,indent=1)
    del codes_by_read, uk, cnt, prefix, suffix, up, out_cnt, us, in_cnt, out_deg_prefix, in_deg_prefix, out_deg_suffix, start
    gc.collect()
print('done',time.time()-t0)
