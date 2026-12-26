import gzip, collections, re, datetime, math
path='corpora/gm24631_271.fastq.gz'
headers=[]; seqs=[]; quals=[]
with gzip.open(path,'rb') as f:
    while True:
        h=f.readline()
        if not h: break
        s=f.readline().rstrip(b'\n'); f.readline(); q=f.readline().rstrip(b'\n')
        headers.append(h.rstrip(b'\n').decode()); seqs.append(s); quals.append(q)
rows=[]
for h in headers:
    p=h.split(' ')
    d={'uuid':p[0][1:]}
    for x in p[1:]:
        k,v=x.split('=',1); d[k]=v
    rows.append(d)
# uuid version/variant
ver=collections.Counter(r['uuid'][14] for r in rows)
var=collections.Counter(r['uuid'][19] for r in rows)
print('uuid version nibble',ver,'variant nibble',var)
# uuid hex char position entropy
for pos in range(32):
    c=collections.Counter(r['uuid'].replace('-','')[pos] for r in rows)
    H=-sum(v/len(rows)*math.log2(v/len(rows)) for v in c.values())
    if pos<4 or H<3.9: print('uuid pos',pos,'H',round(H,4),'distinct',len(c))
# read numbers
reads=[int(r['read']) for r in rows]
chs=[int(r['ch']) for r in rows]
ts=[r['start_time'] for r in rows]
print('read min/max/distinct',min(reads),max(reads),len(set(reads)))
print('ch min/max/distinct',min(chs),max(chs),len(set(chs)))
print('time min/max/distinct',min(ts),max(ts),len(set(ts)))
# duplicate read groups
rc=collections.Counter(reads)
dups=[(k,v) for k,v in rc.items() if v>1]
print('read dup groups',len(dups),'max mult',max(rc.values()),'extra records',sum(v-1 for k,v in dups))
# check whether duplicate read groups have same ch/time/seq
byread=collections.defaultdict(list)
for i,r in enumerate(rows): byread[int(r['read'])].append(i)
same_ch=0; same_ts=0; same_seq=0; same_len=0; groups=0
for k,idxs in byread.items():
    if len(idxs)>1:
        groups+=1
        if len(set(chs[i] for i in idxs))==1: same_ch+=1
        if len(set(ts[i] for i in idxs))==1: same_ts+=1
        if len(set(seqs[i] for i in idxs))==1: same_seq+=1
        if len(set(len(seqs[i]) for i in idxs))==1: same_len+=1
print('dup read groups',groups,'same_ch',same_ch,'same_ts',same_ts,'same_seq',same_seq,'same_len',same_len)
# show a duplicate group
for k,idxs in list(byread.items()):
    if len(idxs)>1:
        print('example read',k,'idxs',idxs)
        for i in idxs: print(' ',headers[i][:160], 'len',len(seqs[i]), 'seqhead',seqs[i][:30])
        break
# check if read numbers unique per (ch,time)?
print('unique (read,ch)',len(set(zip(reads,chs))),'unique (read,ch,ts)',len(set(zip(reads,chs,ts))))
# check duplicates of full header? uuid unique yes
# time parse
def parse(t): return datetime.datetime.strptime(t,'%Y-%m-%dT%H:%M:%SZ').replace(tzinfo=datetime.timezone.utc).timestamp()
tsec=[int(parse(t)) for t in ts]
print('time range sec',min(tsec),max(tsec),max(tsec)-min(tsec))
# deltas in file order
deltas=[tsec[i+1]-tsec[i] for i in range(len(tsec)-1)]
print('delta min/max/mean',min(deltas),max(deltas),sum(deltas)/len(deltas))
# check correlation read vs time
import statistics
print('corr read/time', statistics.correlation(reads,tsec))
# check if read numbers are 0..N? gaps
sr=sorted(set(reads))
print('read range span',max(reads)-min(reads)+1,'distinct',len(sr),'missing',max(reads)-min(reads)+1-len(sr))
# ch range span
print('ch range span',max(chs)-min(chs)+1,'distinct',len(set(chs)))
# check if records sorted by anything
print('first 10 reads',reads[:10])
print('first 10 ch',chs[:10])
print('first 10 ts',ts[:10])
# check if read numbers correlate with ch
print('unique read per ch?', len(set(zip(chs,reads))), 'unique ch', len(set(chs)))
# check duplicate ch groups
cc=collections.Counter(chs)
print('ch dup groups',sum(1 for v in cc.values() if v>1),'max mult',max(cc.values()))
# check if same ch has same read?
bych=collections.defaultdict(list)
for i,r in enumerate(rows): bych[int(r['ch'])].append(i)
for k,idxs in list(bych.items()):
    if len(idxs)>1:
        print('example ch',k,'idxs',idxs,'reads',[reads[i] for i in idxs],'ts',[ts[i] for i in idxs],'lens',[len(seqs[i]) for i in idxs])
        break
# check if same start_time has same ch?
byts=collections.defaultdict(list)
for i,r in enumerate(rows): byts[r['start_time']].append(i)
for k,idxs in list(byts.items()):
    if len(idxs)>1:
        print('example ts',k,'n',len(idxs),'reads',[reads[i] for i in idxs][:10],'chs',[chs[i] for i in idxs][:10],'lens',[len(seqs[i]) for i in idxs][:10])
        break
