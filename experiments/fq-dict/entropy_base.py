import json, time, math
import numpy as np
from fqcommon import *

t0=time.time()
headers, seqs, quals = load_fastq()
seq, qual, offsets, lengths = to_arrays(seqs, quals)
N=len(seq)
print('loaded',N,'bases',time.time()-t0, flush=True)
mask_test = split_mask(offsets, lengths, 5, 0)
print('test positions',int(mask_test.sum()),'train',int((~mask_test).sum()), flush=True)

A=4; SENT=4; ACTX=5
res={'N':int(N),'N_test':int(mask_test.sum()),'N_train':int((~mask_test).sum()),'orders':{}}
# plug-in + MM for orders 0..10
ctx_max = full_context(seq, offsets, lengths, 10, 'prev', ACTX, SENT)
print('ctx_max built',time.time()-t0, flush=True)
for k in range(0,11):
    if k==0:
        counts=np.bincount(seq.astype(np.int64), minlength=A)
    else:
        mod=ACTX**k
        ctx=(ctx_max.astype(np.int64) % mod)
        key=ctx*A + seq.astype(np.int64)
        counts=np.bincount(key, minlength=mod*A)
    e=entropy_from_counts(counts, A, N)
    res['orders'][str(k)]={'plugin':e}
    print('order',k,'plugin H=%.6f H_mm=%.6f mm=%.6f cells=%d ctx=%d'%(e['H'],e['H_mm'],e['mm'],e['cells'],e['contexts']), flush=True)
    del counts
# held-out interpolated alpha 0.5, 1.0, 2.0
ho=heldout_order_dense(seq, ctx_max, mask_test, 10, ACTX, A, alphas=(0.5,1.0,2.0))
for a in (0.5,1.0,2.0):
    for k in range(0,11):
        res['orders'][str(k)]['heldout_a%s'%a]=ho[a][k]
    print('heldout alpha',a, ['%.6f'%x for x in ho[a]], flush=True)
with open('results/base_entropy.json','w') as f: json.dump(res,f,indent=1)
print('done',time.time()-t0)
