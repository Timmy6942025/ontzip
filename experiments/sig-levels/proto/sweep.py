import subprocess, sys, itertools
base = dict(ql=4, qs=0.05, damp=0.98, R=144, qstep=10000, lam=0.11, K=8, Rscale=1.0, qstep2=0, wstep2=0)
def run(cfgs, reads=20):
    args = ['./gsf', '/Users/Timothy/ontzip/corpora/signal_subset.ontr', str(reads)]
    for c in cfgs:
        args += [str(c[k]) for k in ['ql','qs','damp','R','qstep','lam','K','Rscale','qstep2','wstep2']]
    out = subprocess.run(args, capture_output=True, text=True).stdout
    res = []
    for line in out.splitlines():
        if 'NLL=' in line:
            nll = float(line.split('NLL=')[1].split()[0])
            res.append(nll)
    return res
def sweep(key, vals, reads=20):
    cfgs = []
    for v in vals:
        c = dict(base); c[key] = v; cfgs.append(c)
    r = run(cfgs, reads)
    for v, n in zip(vals, r):
        print(f"{key}={v}: {n:.4f}")
    return r
if __name__ == '__main__':
    for key, vals in [
        ('ql', [0.5, 1, 2, 4, 8, 16, 32]),
        ('qs', [0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5]),
        ('damp', [0.9, 0.95, 0.98, 0.99, 1.0]),
        ('qstep', [4000, 6000, 8000, 10000, 12000, 15000, 20000]),
        ('lam', [0.06, 0.08, 0.09, 0.10, 0.11, 0.12, 0.14, 0.16]),
        ('Rscale', [0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3]),
        ('K', [2, 4, 8, 16]),
    ]:
        sweep(key, vals)
