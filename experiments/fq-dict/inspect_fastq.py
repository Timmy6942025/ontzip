import gzip, sys, collections, json, time
t0=time.time()
path='corpora/gm24631_271.fastq.gz'
headers=[]; seqs=[]; quals=[]
with gzip.open(path,'rb') as f:
    while True:
        h=f.readline()
        if not h: break
        s=f.readline().rstrip(b'\n')
        p=f.readline()
        q=f.readline().rstrip(b'\n')
        headers.append(h.rstrip(b'\n'))
        seqs.append(s); quals.append(q)
print('records',len(headers),'time',time.time()-t0)
print('seq total',sum(map(len,seqs)),'qual total',sum(map(len,quals)))
print('plus lines unique', set())
# alphabet
sc=collections.Counter(); qc=collections.Counter()
for s in seqs: sc.update(s)
for q in quals: qc.update(q)
print('seq alphabet', sorted((chr(k),v) for k,v in sc.items()))
print('qual alphabet min/max/distinct', min(qc), max(qc), len(qc), 'top', qc.most_common(5))
print('first 3 headers:')
for h in headers[:3]: print(h.decode())
# header fields
fields=collections.defaultdict(collections.Counter)
for h in headers:
    parts=h.decode().split(' ')
    fields['uuid'][parts[0][1:]]+=1
    for p in parts[1:]:
        k,v=p.split('=',1); fields[k][v]+=1
for k,c in fields.items():
    print(k, 'distinct', len(c), 'sample', list(c.items())[:3])
# lengths
lens=[len(s) for s in seqs]
print('len min/max/mean', min(lens), max(lens), sum(lens)/len(lens))
print('seq==qual len all', all(len(s)==len(q) for s,q in zip(seqs,quals)))
