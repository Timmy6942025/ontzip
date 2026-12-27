import sys, subprocess
url, uid, out = sys.argv[1], sys.argv[2], sys.argv[3]
p = subprocess.Popen(['curl','-s',url], stdout=subprocess.PIPE, bufsize=1<<20)
buf=b''; f=open(out,'wb'); n=0
while True:
    chunk = p.stdout.read(1<<20)
    if not chunk: break
    buf += chunk
    lines = buf.split(b'\n'); buf = lines.pop()
    i=0
    while i+4 <= len(lines):
        if lines[i].startswith(b'@'+uid.encode()):
            f.write(b'\n'.join(lines[i:i+4])+b'\n'); n+=1
        i+=4
    rem = lines[i:]
    buf = b'\n'.join(rem+[buf]) if buf else b'\n'.join(rem)+(b'\n' if rem else b'')
p.wait(); f.close(); print('found', n)
