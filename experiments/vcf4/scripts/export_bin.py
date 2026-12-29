#!/usr/bin/env python3
import sys, numpy as np
d = np.load(sys.argv[1])
fields = [
 ('pos', np.int32), ('chrom', np.int16), ('cls', np.uint8), ('nalt', np.uint8),
 ('gtq', np.uint8), ('gtt', np.uint8), ('qqq', np.int32), ('qqt', np.int32),
 ('bi', np.uint8), ('bd', np.uint8), ('bk', np.uint8), ('bvt', np.uint8), ('blt', np.uint8),
 ('reg', np.uint16), ('fmt', np.uint8), ('bsdelta', np.int32), ('rlen', np.uint16), ('alen', np.uint16),
 ('snpref', np.uint8), ('snpalt', np.uint8), ('regconf', np.uint8), ('acls', np.uint8),
 ('gtqid', np.uint8), ('gttid', np.uint8), ('tbi', np.uint8), ('tbd', np.uint8),
 ('tbk', np.uint8), ('tbvt', np.uint8), ('tblt', np.uint8),
]
out = open(sys.argv[2], 'wb')
N = len(d['pos'])
out.write(np.int32(N).tobytes())
for name, dt in fields:
    arr = d[name].astype(dt)
    out.write(arr.tobytes())
out.close()
print("wrote", sys.argv[2], "N", N)
