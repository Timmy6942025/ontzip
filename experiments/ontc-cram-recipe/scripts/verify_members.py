#!/usr/bin/env python3
"""Extract every manifest member and compare its SHA-256 with the original file.

Usage: verify_members.py <ontzip-bin> <archive.ontc> <manifest.tsv> <out.tsv> [workers] [threads]
"""
import concurrent.futures
import hashlib
import os
import subprocess
import sys


def sha_file(path, bufsize=1 << 20):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(bufsize)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def run_one(args):
    binary, archive, member, orig, threads = args
    cmd = [binary, "corpus", "extract", archive, member, "-", "--threads", str(threads)]
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    h = hashlib.sha256()
    total = 0
    while True:
        b = p.stdout.read(1 << 20)
        if not b:
            break
        h.update(b)
        total += len(b)
    err = p.stderr.read().decode("utf-8", "replace").strip()
    rc = p.wait()
    orig_sha = sha_file(orig)
    got = h.hexdigest()
    ok = rc == 0 and got == orig_sha
    return member, orig, total, got, orig_sha, rc, ok, err


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    binary, archive, manifest, out_path = sys.argv[1:5]
    workers = int(sys.argv[5]) if len(sys.argv) > 5 else 4
    threads = int(sys.argv[6]) if len(sys.argv) > 6 else 4
    jobs = []
    with open(manifest) as f:
        for line in f:
            t = line.strip()
            if not t or t.startswith("#"):
                continue
            parts = t.split("\t")
            path = parts[0].strip()
            member = parts[4].strip() if len(parts) >= 5 and parts[4].strip() not in ("", "-") else path
            jobs.append((binary, archive, member, path, threads))
    results = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        futs = [ex.submit(run_one, j) for j in jobs]
        for fut in concurrent.futures.as_completed(futs):
            r = fut.result()
            results.append(r)
            print("%s %s %d %s" % ("OK" if r[6] else "FAIL", r[0], r[2], r[3]), flush=True)
    order = {j[2]: i for i, j in enumerate(jobs)}
    results.sort(key=lambda r: order[r[0]])
    with open(out_path, "w") as f:
        f.write("member\tbytes\tarchive_sha256\toriginal_sha256\tresult\n")
        for member, orig, total, got, orig_sha, rc, ok, err in results:
            f.write("%s\t%d\t%s\t%s\t%s\n" % (member, total, got, orig_sha, "OK" if ok else "FAIL:" + str(rc) + ":" + err))
    bad = [r for r in results if not r[6]]
    print("members=%d ok=%d failed=%d" % (len(results), len(results) - len(bad), len(bad)))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
