import subprocess
ids = set(open('/tmp/r1/missing_ids.txt').read().split())
url='https://ont-open-data.s3.amazonaws.com/plasmid_2025.04/basecalls/hac/FBC24981/unclassified/ce156b78d924b8568aa7640fdd6e276c55da8547_unclassified.fastq'
p = subprocess.Popen(['curl','-s',url], stdout=subprocess.PIPE, bufsize=1<<20)
buf=b''; out=open('/tmp/r1/unclass_matched.fastq','wb'); n=0
while True:
    chunk = p.stdout.read(1<<20)
    if not chunk: break
    buf += chunk
    lines = buf.split(b'\n'); buf = lines.pop()
    i=0
    while i+4 <= len(lines):
        h = lines[i]
        if h.startswith(b'@') and h[1:37].decode('ascii','ignore') in ids:
            out.write(b'\n'.join(lines[i:i+4])+b'\n'); n+=1
        i+=4
    rem = lines[i:]
    buf = b'\n'.join(rem+[buf]) if buf else b'\n'.join(rem)+(b'\n' if rem else b'')
p.wait(); out.close(); print('extracted', n)
