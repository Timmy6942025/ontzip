import subprocess, json, datetime, re
meta = json.load(open('/tmp/r1/parent_meta.json'))
# parse parent st to epoch seconds
def parse_st(s):
    return datetime.datetime.fromisoformat(s).timestamp()
pst = sorted((parse_st(v['st']), k) for k,v in meta.items())
url='https://ont-open-data.s3.amazonaws.com/plasmid_2025.04/basecalls/hac/FBC24981/unclassified/ce156b78d924b8568aa7640fdd6e276c55da8547_unclassified.fastq'
p = subprocess.Popen(['curl','-s',url], stdout=subprocess.PIPE, bufsize=1<<20)
buf=b''; out=open('/tmp/r1/unclass_near.fastq','wb'); n=0; near=0; longrec=0; hits=[]
import bisect
while True:
    chunk = p.stdout.read(1<<20)
    if not chunk: break
    buf += chunk
    lines = buf.split(b'\n'); buf = lines.pop()
    i=0
    while i+4 <= len(lines):
        h = lines[i].decode('ascii','ignore'); n+=1
        m = re.search(r'st:Z:([0-9T:.\-+]+)', h)
        L = len(lines[i+1])
        keep = False
        if m:
            t = parse_st(m.group(1))
            j = bisect.bisect_left(pst, (t-0.05, ''))
            if j < len(pst) and abs(pst[j][0]-t) <= 0.05: keep=True; near+=1
        if L > 100000: keep=True; longrec+=1
        if keep:
            out.write(b'\n'.join(lines[i:i+4])+b'\n')
            hits.append((h[1:37], m.group(1)[11:23] if m else '', L))
        i+=4
    rem = lines[i:]
    buf = b'\n'.join(rem+[buf]) if buf else b'\n'.join(rem)+(b'\n' if rem else b'')
p.wait(); out.close()
print('records', n, 'near parent st', near, 'long>100k', longrec, 'saved', len(hits))
print(hits[:20])
