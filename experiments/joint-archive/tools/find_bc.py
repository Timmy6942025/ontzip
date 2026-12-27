import sys, subprocess, os
bc = int(sys.argv[1])
ids = set(open('/tmp/plasmid_ids.txt').read().split())
out = f'/tmp/r1/bc_{bc:02d}.fastq'
url = f'https://ont-open-data.s3.amazonaws.com/plasmid_2025.04/basecalls/hac/FBC24981/barcode{bc:02d}/ce156b78d924b8568aa7640fdd6e276c55da8547_SQK-RBK114-96_barcode{bc:02d}.fastq'
p = subprocess.Popen(['curl','-s',url], stdout=subprocess.PIPE, bufsize=1<<20)
found = 0; nrec = 0; nbytes = 0
f = open(out,'wb')
buf = b''
while True:
    chunk = p.stdout.read(1<<20)
    if not chunk: break
    nbytes += len(chunk)
    buf += chunk
    lines = buf.split(b'\n')
    buf = lines.pop()
    i = 0
    while i + 4 <= len(lines):
        h = lines[i]
        if h.startswith(b'@') and h[1:37].decode('ascii','ignore') in ids:
            f.write(b'\n'.join(lines[i:i+4]) + b'\n')
            found += 1
        i += 4
    rem = lines[i:]
    if buf:
        buf = b'\n'.join(rem + [buf])
    else:
        buf = b'\n'.join(rem) + (b'\n' if rem else b'')
    nrec += i//4
p.wait()
f.close()
print(f'bc{bc:02d} bytes={nbytes} recs={nrec} found={found}', flush=True)
