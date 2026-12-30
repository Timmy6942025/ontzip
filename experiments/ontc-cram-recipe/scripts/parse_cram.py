#!/usr/bin/env python3
import struct, sys, hashlib, collections

def read_itf8(b, pos):
    b0 = b[pos]
    if b0 < 0x80:
        return b0, pos + 1
    if b0 < 0xC0:
        return ((b0 & 0x3F) << 8) | b[pos+1], pos + 2
    if b0 < 0xE0:
        return ((b0 & 0x1F) << 16) | (b[pos+1] << 8) | b[pos+2], pos + 3
    if b0 < 0xF0:
        return ((b0 & 0x0F) << 24) | (b[pos+1] << 16) | (b[pos+2] << 8) | b[pos+3], pos + 4
    return ((b0 & 0x0F) << 28) | (b[pos+1] << 20) | (b[pos+2] << 12) | (b[pos+3] << 4) | (b[pos+4] & 0x0F), pos + 5

def read_ltf8(b, pos):
    b0 = b[pos]
    if b0 < 0x80:
        return b0, pos + 1
    if b0 < 0xC0:
        return ((b0 & 0x3F) << 8) | b[pos+1], pos + 2
    if b0 < 0xE0:
        return ((b0 & 0x1F) << 16) | (b[pos+1] << 8) | b[pos+2], pos + 3
    if b0 < 0xF0:
        return ((b0 & 0x0F) << 24) | (b[pos+1] << 16) | (b[pos+2] << 8) | b[pos+3], pos + 4
    if b0 < 0xF8:
        return ((b0 & 0x07) << 32) | (b[pos+1] << 24) | (b[pos+2] << 16) | (b[pos+3] << 8) | b[pos+4], pos + 5
    if b0 < 0xFC:
        return ((b0 & 0x03) << 40) | (b[pos+1] << 32) | (b[pos+2] << 24) | (b[pos+3] << 16) | (b[pos+4] << 8) | b[pos+5], pos + 6
    if b0 < 0xFE:
        return ((b0 & 0x01) << 48) | (b[pos+1] << 40) | (b[pos+2] << 32) | (b[pos+3] << 24) | (b[pos+4] << 16) | (b[pos+5] << 8) | b[pos+6], pos + 7
    if b0 < 0xFF:
        return (b[pos+1] << 48) | (b[pos+2] << 40) | (b[pos+3] << 32) | (b[pos+4] << 24) | (b[pos+5] << 16) | (b[pos+6] << 8) | b[pos+7], pos + 8
    return int.from_bytes(b[pos+1:pos+9], 'big'), pos + 9

def parse(path):
    b = open(path, 'rb').read()
    assert b[:4] == b'CRAM', b[:4]
    major, minor = b[4], b[5]
    fid = b[6:26]
    pos = 26
    containers = []
    while pos + 4 <= len(b):
        start = pos
        clen = struct.unpack_from('<i', b, pos)[0]
        p = pos + 4
        if clen == 15 and b[p:p+1] == b'\xff':
            containers.append(dict(pos=start, clen=clen, eof=True, end=start+38, nblocks=0, blocks=[], ref_id=-1, ref_start=0, ref_span=0, nrec=0, rec_ctr=0, nbases=0, nlandmarks=0, landmarks=[], hdr_len=38, data_start=start+38, data_end=start+38))
            pos = start + 38
            continue
        try:
            ref_id, p = read_itf8(b, p)
            ref_start, p = read_itf8(b, p)
            ref_span, p = read_itf8(b, p)
            nrec, p = read_itf8(b, p)
            rec_ctr, p = read_ltf8(b, p)
            nbases, p = read_ltf8(b, p)
            nblocks, p = read_itf8(b, p)
            nlandmarks, p = read_itf8(b, p)
            landmarks = []
            for _ in range(nlandmarks):
                lm, p = read_itf8(b, p); landmarks.append(lm)
        except Exception as e:
            print("ERR header at", start, e); break
        crc = struct.unpack_from('<I', b, p)[0]; p += 4
        hdr_len = p - start
        data_start = p
        data_end = data_start + clen
        if data_end > len(b):
            print("TRUNC at", start, "clen", clen, "remaining", len(b)-data_start, "nblocks", nblocks)
            break
        blocks = []
        q = data_start
        for bi in range(nblocks):
            hstart = q
            if q >= data_end:
                blocks.append(("MISSING", q, data_end)); break
            method = b[q]; ctype = b[q+1]; q += 2
            cid, q = read_itf8(b, q)
            csize, q = read_itf8(b, q)
            usize, q = read_itf8(b, q)
            payload = b[q:q+csize]
            bcrc = struct.unpack_from('<I', b, q+csize)[0] if q+csize+4 <= len(b) else 0
            blocks.append((method, ctype, cid, csize, usize, hashlib.sha256(payload).hexdigest()[:16], bcrc, q, hstart))
            q += csize + 4
        containers.append(dict(pos=start, clen=clen, ref_id=ref_id, ref_start=ref_start, ref_span=ref_span,
                               nrec=nrec, rec_ctr=rec_ctr, nbases=nbases, nblocks=nblocks,
                               nlandmarks=nlandmarks, landmarks=landmarks,
                               hdr_len=hdr_len, data_start=data_start, data_end=data_end,
                               crc=crc, blocks=blocks, end=data_end, eof=False))
        pos = data_end
        if clen == 0 and nblocks == 0:
            break
    return dict(path=path, size=len(b), major=major, minor=minor, fid=fid, containers=containers, endpos=pos)

if __name__ == '__main__':
    infos = []
    for path in sys.argv[1:]:
        info = parse(path)
        infos.append(info)
        print(f"== {path} size={info['size']} v{info['major']}.{info['minor']} fid={info['fid']!r} containers={len(info['containers'])} end={info['endpos']}")
        tot = collections.Counter()
        mtot = collections.Counter()
        tt = collections.Counter()
        for i, c in enumerate(info['containers']):
            for blk in c['blocks']:
                if len(blk) >= 6:
                    m, t, cid, cs, us, h = blk[:6]
                    tot[(t, cid)] += cs
                    mtot[m] += cs
                    tt[(m, t)] += cs
            if i < 3 or (i >= len(info['containers']) - 3):
                print(f"  c[{i}] pos={c['pos']} len={c['clen']} ref={c['ref_id']}:{c['ref_start']}+{c['ref_span']} nrec={c['nrec']} ctr={c['rec_ctr']} nbases={c['nbases']} nb={c['nblocks']} nl={c['nlandmarks']} lm={c['landmarks']} blocks={[b[:5] for b in c['blocks'][:8]]}")
        print("  block methods (compressed bytes):", dict(sorted(mtot.items())))
        print("  (method,type) bytes:", dict(sorted(tt.items(), key=lambda x: -x[1])))
        print("  top (type,cid) bytes:", sorted(tot.items(), key=lambda x: -x[1])[:10])
    if len(infos) > 1:
        base = infos[0]
        for other in infos[1:]:
            print(f"\n--- compare {base['path']} vs {other['path']} ---")
            print(f"containers: {len(base['containers'])} vs {len(other['containers'])}")
            n = min(len(base['containers']), len(other['containers']))
            same = 0; diffs = []
            for i in range(n):
                a = base['containers'][i]; b = other['containers'][i]
                if a['clen'] == b['clen'] and a['nrec'] == b['nrec'] and a['nblocks'] == b['nblocks'] and [x[:5] for x in a['blocks']] == [x[:5] for x in b['blocks']]:
                    same += 1
                else:
                    diffs.append((i, a['clen'], b['clen'], a['nrec'], b['nrec'], a['nblocks'], b['nblocks']))
            print(f"identical-shape containers: {same}/{n}; first diffs: {diffs[:10]}")
            # compare block hashes per container where shape matches
            hashdiff = 0; hashsame = 0
            for i in range(n):
                a = base['containers'][i]; b = other['containers'][i]
                if [x[:5] for x in a['blocks']] == [x[:5] for x in b['blocks']]:
                    for xa, xb in zip(a['blocks'], b['blocks']):
                        if xa[5] == xb[5]: hashsame += 1
                        else: hashdiff += 1
            print(f"blocks with same shape: identical payload {hashsame}, differing payload {hashdiff}")
