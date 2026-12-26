#!/usr/bin/env python3
"""Streaming analysis of the FASTQ corpus (no decompressed temp files)."""
import gzip, sys, re, collections, math

path = sys.argv[1] if len(sys.argv) > 1 else "corpora/gm24631_271.fastq.gz"

n_rec = 0
raw_bytes = 0
seq_bases = 0
hdr_lens = collections.Counter()
plus_vals = collections.Counter()
sampleids = collections.Counter()
runids = collections.Counter()
uuid_ok = 0
hdr_re = re.compile(rb'^@([0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}) runid=([0-9a-f]{40}) sampleid=(\S+) read=(\d+) ch=(\d+) start_time=(\S+)$')
hdr_bad = []
reads = []
chs = []
times = []
seq_alpha = collections.Counter()
qual_alpha = collections.Counter()
len_hist = collections.Counter()
first_records = []

with gzip.open(path, 'rb') as f:
    while True:
        h = f.readline()
        if not h:
            break
        s = f.readline()
        p = f.readline()
        q = f.readline()
        n_rec += 1
        raw_bytes += len(h) + len(s) + len(p) + len(q)
        if n_rec <= 3:
            first_records.append((h, s[:80], p, q[:80]))
        plus_vals[p] += 1
        m = hdr_re.match(h.rstrip(b'\n'))
        if m:
            uuid_ok += 1
            runids[m.group(2)] += 1
            sampleids[m.group(3)] += 1
            reads.append(int(m.group(4)))
            chs.append(int(m.group(5)))
            times.append(m.group(6))
        else:
            if len(hdr_bad) < 5:
                hdr_bad.append(h)
        seq = s.rstrip(b'\n')
        qual = q.rstrip(b'\n')
        if len(seq) != len(qual):
            print("LEN MISMATCH", n_rec, len(seq), len(qual))
        seq_bases += len(seq)
        len_hist[len(seq)] += 1
        seq_alpha.update(seq)
        qual_alpha.update(qual)

print("records", n_rec, "raw_bytes", raw_bytes, "seq_bases", seq_bases)
print("hdr_ok", uuid_ok, "hdr_bad", len(hdr_bad), hdr_bad[:3])
print("plus_vals", plus_vals.most_common(5))
print("sampleids", sampleids.most_common(10))
print("runids", len(runids), runids.most_common(3))
print("seq_alpha", sorted(seq_alpha.items()))
print("qual_alpha min/max/distinct", min(qual_alpha), max(qual_alpha), len(qual_alpha))
print("qual top", qual_alpha.most_common(10))
print("len min/max/mean", min(len_hist), max(len_hist), seq_bases / n_rec)
print("len top", len_hist.most_common(10))
print("reads first 10", reads[:10], "min/max", min(reads), max(reads))
print("ch first 10", chs[:10], "min/max", min(chs), max(chs))
print("times first 5", times[:5], "last 3", times[-3:])
print("first records:")
for h, s, p, q in first_records:
    print(" ", h, s, p, q)
