import gzip, json, math, collections, datetime, time
import numpy as np
from fqcommon import FASTQ, LN2, load_fastq

t0=time.time()
headers, seqs, quals = load_fastq()
n=len(headers)
rows=[]
for h in headers:
    p=h.decode().split(' ')
    d={'uuid':p[0][1:]}
    for x in p[1:]:
        k,v=x.split('=',1); d[k]=v
    rows.append(d)
reads=np.array([int(r['read']) for r in rows], dtype=np.int64)
chs=np.array([int(r['ch']) for r in rows], dtype=np.int64)
def parse(t): return int(datetime.datetime.strptime(t,'%Y-%m-%dT%H:%M:%SZ').replace(tzinfo=datetime.timezone.utc).timestamp())
ts=np.array([parse(r['start_time']) for r in rows], dtype=np.int64)
lens=np.array([len(s) for s in seqs], dtype=np.int64)
N=int(lens.sum())

def H_emp(x):
    c=collections.Counter(x); n=len(x)
    return -sum(v/n*math.log2(v/n) for v in c.values()), len(c)
def H_mm(x):
    H,k=H_emp(x); n=len(x)
    return H, H + (k-1)/(2*n*LN2), k

res={'n_records':n,'N_bases':N,'raw_header_bytes_incl_nl':int(sum(len(h)+1 for h in headers)),
     'raw_header_bytes_no_nl':int(sum(len(h) for h in headers))}
# uuid
uuid_bits=0.0
for pos in range(32):
    c=collections.Counter(r['uuid'].replace('-','')[pos] for r in rows)
    uuid_bits += -sum(v/n*math.log2(v/n) for v in c.values())
ver=collections.Counter(r['uuid'][14] for r in rows); var=collections.Counter(r['uuid'][19] for r in rows)
res['uuid']={'exact_bits_v4':122,'empirical_bits':uuid_bits,'bytes_exact':n*122/8,'bytes_empirical':uuid_bits*n/8,
             'version_nibbles':dict(ver),'variant_nibbles':dict(var)}
# read
Hr, Hrmm, kr = H_mm(reads)
res['read']={'min':int(reads.min()),'max':int(reads.max()),'distinct':int(len(set(reads))),
             'H_emp':Hr,'H_mm':Hrmm,'log2_range':math.log2(int(reads.max()-reads.min()+1)),
             'bytes_fixed16':n*16/8,'bytes_log2range':n*math.log2(int(reads.max()-reads.min()+1))/8,
             'bytes_H_mm':n*Hrmm/8}
# ch
Hc, Hcmm, kc = H_mm(chs)
res['ch']={'min':int(chs.min()),'max':int(chs.max()),'distinct':int(len(set(chs))),
           'H_emp':Hc,'H_mm':Hcmm,'log2_range':math.log2(int(chs.max()-chs.min()+1)),
           'bytes_fixed12':n*12/8,'bytes_log2range':n*math.log2(int(chs.max()-chs.min()+1))/8,
           'bytes_H_mm':n*Hcmm/8}
# time
Ht, Htmm, kt = H_mm(ts)
res['time']={'min':int(ts.min()),'max':int(ts.max()),'range_sec':int(ts.max()-ts.min()),'distinct':int(len(set(ts))),
             'H_emp':Ht,'H_mm':Htmm,'log2_range':math.log2(int(ts.max()-ts.min()+1)),
             'bytes_fixed13':n*13/8,'bytes_log2range':n*math.log2(int(ts.max()-ts.min()+1))/8,
             'bytes_H_mm':n*Htmm/8}
# deltas in file order
dr=np.diff(reads); dc=np.diff(chs); dt=np.diff(ts)
res['deltas']={'read_H_mm':H_mm(dr)[1],'ch_H_mm':H_mm(dc)[1],'time_H_mm':H_mm(dt)[1],
               'read_log2_range':math.log2(int(dr.max()-dr.min()+1)),
               'time_log2_range':math.log2(int(dt.max()-dt.min()+1))}
# joint read/time: linear fit residual
A=np.vstack([reads, np.ones_like(reads)]).T
coef=np.linalg.lstsq(A, ts, rcond=None)[0]
resid=ts-(A@coef)
res['read_time_fit']={'slope':float(coef[0]),'intercept':float(coef[1]),'resid_std':float(resid.std()),'R2':float(1-resid.var()/ts.var())}
for w in [1,10,60,300]:
    rb=np.round(resid/w).astype(np.int64)
    H=H_mm(rb)[1]
    res['read_time_fit']['resid_bin%d_H_mm'%w]=H
    res['read_time_fit']['resid_bin%d_bits_plus_log2w'%w]=H+math.log2(w)
# binned MI read vs time (coarse)
for nb in [8,16,32]:
    tb=np.minimum(((ts-ts.min())*nb)//(ts.max()-ts.min()+1), nb-1)
    rb=np.minimum(((reads-reads.min())*nb)//(reads.max()-reads.min()+1), nb-1)
    Ht_b=H_mm(tb)[1]; Hr_b=H_mm(rb)[1]; Hj_b=H_mm(list(zip(tb,rb)))[1]
    res['read_time_fit']['MI_bins%d'%nb]=Ht_b+Hr_b-Hj_b
# constants
res['constants']={'runid_distinct':len(set(r['runid'] for r in rows)),'sampleid_distinct':len(set(r['sampleid'] for r in rows)),
                  'runid_len':len(rows[0]['runid']),'sampleid':rows[0]['sampleid']}
# lengths
Hl, Hlmm, kl = H_mm(lens)
# varint bytes (unsigned LEB128)
def varint_len(v):
    c=1
    while v>=128: v>>=7; c+=1
    return c
varint_bytes=sum(varint_len(int(v)) for v in lens)
# log-bucket + offset code: bucket=floor(log2(v)), encode bucket (5 bits) + offset (bucket bits)
logbucket_bits=sum(5 + int(math.floor(math.log2(int(v)))) for v in lens)
res['lengths']={'min':int(lens.min()),'max':int(lens.max()),'mean':float(lens.mean()),'distinct':int(len(set(lens))),
                'H_emp':Hl,'H_mm':Hlmm,'log2_range':math.log2(int(lens.max()-lens.min()+1)),
                'bytes_fixed18':n*18/8,'bytes_log2range':n*math.log2(int(lens.max()-lens.min()+1))/8,
                'bytes_H_mm':n*Hlmm/8,'bytes_varint':varint_bytes,'bytes_logbucket':logbucket_bits/8}
# header floor estimates
hdr_entropy_mm = n*122/8 + n*Hrmm/8 + n*Hcmm/8 + n*Htmm/8
hdr_range = n*122/8 + n*math.log2(int(reads.max()-reads.min()+1))/8 + n*math.log2(int(chs.max()-chs.min()+1))/8 + n*math.log2(int(ts.max()-ts.min()+1))/8
res['header_floor']={'uuid_bytes':n*122/8,'read_bytes_H_mm':n*Hrmm/8,'ch_bytes_H_mm':n*Hcmm/8,'time_bytes_H_mm':n*Htmm/8,
                     'total_bytes_H_mm':hdr_entropy_mm,
                     'read_bytes_log2range':n*math.log2(int(reads.max()-reads.min()+1))/8,
                     'ch_bytes_log2range':n*math.log2(int(chs.max()-chs.min()+1))/8,
                     'time_bytes_log2range':n*math.log2(int(ts.max()-ts.min()+1))/8,
                     'total_bytes_range':hdr_range,
                     'zstd19_header_bytes':108390}
with open('results/header_entropy.json','w') as f: json.dump(res,f,indent=1)
print(json.dumps(res,indent=1))
print('done',time.time()-t0)
