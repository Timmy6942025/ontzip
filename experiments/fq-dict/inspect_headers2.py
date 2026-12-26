import gzip, collections, math, datetime, statistics
import numpy as np
path='corpora/gm24631_271.fastq.gz'
headers=[]
with gzip.open(path,'rb') as f:
    while True:
        h=f.readline()
        if not h: break
        f.readline(); f.readline(); f.readline()
        headers.append(h.rstrip(b'\n').decode())
rows=[]
for h in headers:
    p=h.split(' '); d={'uuid':p[0][1:]}
    for x in p[1:]:
        k,v=x.split('=',1); d[k]=v
    rows.append(d)
reads=np.array([int(r['read']) for r in rows])
chs=np.array([int(r['ch']) for r in rows])
def parse(t): return int(datetime.datetime.strptime(t,'%Y-%m-%dT%H:%M:%SZ').replace(tzinfo=datetime.timezone.utc).timestamp())
ts=np.array([parse(r['start_time']) for r in rows])
def H(x):
    c=collections.Counter(x); n=len(x)
    return -sum(v/n*math.log2(v/n) for v in c.values())
print('H(read) empirical',H(reads),'log2 distinct',math.log2(len(set(reads))),'log2 range',math.log2(reads.max()-reads.min()+1))
print('H(ch) empirical',H(chs),'log2 distinct',math.log2(len(set(chs))),'log2 range',math.log2(chs.max()-chs.min()+1))
print('H(time) empirical',H(ts),'log2 distinct',math.log2(len(set(ts))),'log2 range',math.log2(ts.max()-ts.min()+1))
print('H(read,time) empirical',H(list(zip(reads,ts))))
print('H(read|time)',H(list(zip(reads,ts)))-H(ts),'H(time|read)',H(list(zip(reads,ts)))-H(reads))
# linear fit time ~ read
A=np.vstack([reads,np.ones_like(reads)]).T
coef,res,rank,sv=np.linalg.lstsq(A,ts,rcond=None)
pred=A@coef
resid=ts-pred
print('fit time = %.6f*read + %.3f'%(coef[0],coef[1]))
print('resid min/max/std',resid.min(),resid.max(),resid.std(),'R2',1-resid.var()/ts.var())
# residual entropy in bins of 1 sec, 10 sec, 60 sec
for w in [1,10,60,300]:
    print('resid H bin',w, H(np.round(resid/w).astype(int)))
# fit read ~ time
A2=np.vstack([ts,np.ones_like(ts)]).T
c2=np.linalg.lstsq(A2,reads,rcond=None)[0]
r2=reads-(A2@c2)
print('fit read = %.4f*time + %.3f'%(c2[0],c2[1]),'resid std',r2.std(),'R2',1-r2.var()/reads.var())
# check sorted by read: time vs read monotonic?
order=np.argsort(reads)
print('first 20 sorted by read: read,time,ch')
for i in order[:20]: print(reads[i],ts[i]-ts.min(),chs[i])
# check correlation of ch with read/time
print('corr ch/read',statistics.correlation(chs,reads),'corr ch/time',statistics.correlation(chs,ts))
# check if read numbers are unique per time? duplicates
print('unique (read,time)',len(set(zip(reads,ts))),'unique (read,ch)',len(set(zip(reads,chs))),'unique (ch,time)',len(set(zip(chs,ts))))
# check if read numbers form contiguous blocks? gaps
sr=np.sort(np.unique(reads))
gaps=np.diff(sr)
print('read gaps min/median/max',gaps.min(),np.median(gaps),gaps.max(),'n gaps',len(gaps))
# check ch distribution top
print('ch top',collections.Counter(chs).most_common(10))
print('read top',collections.Counter(reads).most_common(10))
print('time top',collections.Counter(ts).most_common(5))
# raw header bytes
raw=sum(len(h)+1 for h in headers)
print('raw header bytes incl newline',raw,'without',sum(len(h) for h in headers))
# uuid entropy total
uuid_bits=0
for pos in range(32):
    c=collections.Counter(r['uuid'].replace('-','')[pos] for r in rows)
    uuid_bits+=H(list(c.elements())) if False else -sum(v/len(rows)*math.log2(v/len(rows)) for v in c.values())
print('uuid empirical bits/record',uuid_bits,'total bytes',uuid_bits*len(rows)/8)
