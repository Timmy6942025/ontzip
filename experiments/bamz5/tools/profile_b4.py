#!/usr/bin/env python3
"""Profile a BAMZ v4 ONTZ container: per-section sizes, global AUX sub-streams,
QUAL/SEQ breakdown. Reads only the container; no decompression of big blobs."""
import struct, sys, collections

SEC_NAMES = ['META','NAMES','CIGAR','QUAL','SEQ','AUX_MM','AUX_MD','AUX_ML','AUX_REST','AUX_STRUCT','MISC']

def rd32(b, o): return struct.unpack_from('<I', b, o)[0]
def rd16(b, o): return struct.unpack_from('<H', b, o)[0]

def parse_ontz(path):
    data = open(path, 'rb').read()
    assert data[:4] == b'ONTZ'
    pos = 16
    blocks = []
    while pos + 4 <= len(data) and data[pos:pos+4] == b'OBLK':
        hdr = data[pos:pos+40]
        raw_len = rd32(hdr, 12); comp_len = rd32(hdr, 16)
        pay = data[pos+40:pos+40+comp_len]
        blocks.append((raw_len, comp_len, pay))
        pos += 40 + comp_len
    footer = len(data) - pos
    return blocks, pos, footer

def parse_section_table(pay, pos):
    secs = []
    for j in range(11):
        sid, method = pay[pos], pay[pos+1]
        raw = rd32(pay, pos+2); comp = rd32(pay, pos+6)
        assert sid == j, (sid, j)
        secs.append((method, raw, comp))
        pos += 12
    return secs, pos

def parse_block0_global(pay):
    """Returns (global_bytes, header_end_without_global)"""
    pflags = pay[5]
    pos = 20
    if pflags & 1:
        hl = rd32(pay, pos); hc = rd32(pay, pos+4); pos += 9 + hc
    if pflags & 2:
        n_map = rd32(pay, pos+8); pos += 12 + n_map*2
    gl = rd32(pay, pos); pos += 4
    gs = pay[pos:pos+gl]
    return gs, pos + gl

def read_ps(blob, p):
    raw, comp, method = struct.unpack_from('<IIB', blob, p); p += 9
    d = blob[p:p+comp]; p += comp
    return (method, raw, comp, d), p

def main():
    path = sys.argv[1]
    blocks, endpos, footer = parse_ontz(path)
    print(f'file {path} blocks={len(blocks)} size={endpos+footer} footer={footer}')
    sec_tot = collections.defaultdict(lambda: [0,0,0])  # method -> count? store [raw, comp, bytes]
    sec_methods = collections.defaultdict(collections.Counter)
    total_payload = 0
    raw_total = 0
    for bi, (rl, cl, pay) in enumerate(blocks):
        raw_total += rl; total_payload += cl
        assert pay[:4] == b'BAMZ', pay[:4]
        pflags = pay[5]
        pos = 20
        if pflags & 1:
            hl = rd32(pay, pos); hc = rd32(pay, pos+4); pos += 9 + hc
        if pflags & 2:
            n_map = rd32(pay, pos+8); pos += 12 + n_map*2
        if pflags & 8:
            gl = rd32(pay, pos); pos += 4 + gl
        secs, spos = parse_section_table(pay, pos)
        # compute actual bytes: for normal methods comp_len; for global aux (method 5) comp stored in global
        for j, (method, raw, comp) in enumerate(secs):
            sec_tot[j][0] += raw
            if method == 5:
                sec_methods[j][5] += 1
                # actual bytes accounted in global
            else:
                sec_tot[j][1] += comp
                sec_methods[j][method] += 1
        total_payload += 0
    # global
    gs, gpos = parse_block0_global(blocks[0][2])
    gp = 4
    aux_names = ['AUX_MM','AUX_MD','AUX_ML','AUX_REST','AUX_STRUCT']
    gaux = {}
    nblocks = len(blocks)
    for k in range(5):
        total, clen = struct.unpack_from('<II', gs, gp); method = gs[gp+8]; gp += 9
        blob = gs[gp:gp+clen]; gp += clen
        lens = struct.unpack_from('<%dI' % nblocks, gs, gp); gp += 4*nblocks
        gaux[aux_names[k]] = (method, total, clen, blob, lens)
        sec_tot[5+k][1] = clen
        sec_methods[5+k][method] += 1
    n_plan, raw_len, clen = struct.unpack_from('<III', gs, gp); method = gs[gp+12]; gp += 13
    dedup_blob = gs[gp:gp+clen]; gp += clen
    assert gp == len(gs), (gp, len(gs))
    print(f'raw_bam={raw_total} ontz_blocks={len(blocks)} overhead_headers={16+len(blocks)*40} footer={footer} payload_sum={total_payload}')
    print(f'global_section={len(gs)} dedup_plan: n={n_plan} raw={raw_len} comp={clen} method={method}')
    print('\n=== SECTIONS (raw_sum, comp_sum, methods) ===')
    grand = 0
    for j in range(11):
        r, c, _ = sec_tot[j]
        grand += c
        print(f'{SEC_NAMES[j]:10s} raw {r:12d} comp {c:12d} methods {dict(sec_methods[j])}')
    print(f'{"SECTIONS":10s} comp_sum {grand:12d}')
    print('\n=== GLOBAL AUX ===')
    for name in aux_names:
        method, total, clen, blob, lens = gaux[name]
        print(f'{name:10s} method={method} raw={total} comp={clen} per_block_raw={list(lens)}')
    # parse nested global AUX streams
    def parse_mm(blob):
        p = 0
        nh = blob[p]; p += 1
        hdrs = []
        for _ in range(nh):
            l = blob[p]; p += 1; hdrs.append(blob[p:p+l]); p += l
        hdr = blob[:p]
        out = []
        # three pack_stream
        q = p
        for nm in ['mm_hdr','mm_delta','mm_raw']:
            st, q = read_ps(blob, q)
            out.append((nm, st))
        return out, hdr
    def parse_ml(blob):
        q = 0; out = []
        for nm in ['ml1','mlx','ml2','ml_raw']:
            st, q = read_ps(blob, q); out.append((nm, st))
        return out
    def parse_md(blob):
        q = 0; out = []
        for nm in ['md_raw']:
            st, q = read_ps(blob, q); out.append((nm, st))
        return out
    def parse_rest(blob):
        p = 0
        nf = blob[p]; p += 1
        for _ in range(nf):
            l = blob[p]; p += 1; p += l
        ns = rd16(blob, p); p += 2
        table = []
        for _ in range(ns):
            tag, sub, method, raw, comp = struct.unpack_from('<HBBII', blob, p); p += 12
            table.append((tag, sub, method, raw, comp))
        out = []
        for (tag, sub, method, raw, comp) in table:
            d = blob[p:p+comp]; p += comp
            out.append((tag, sub, method, raw, comp))
        return out
    def parse_struct(blob):
        st, q = read_ps(blob, 0)
        return [('struct', st)]
    print('\n--- nested streams (raw -> comp, method) ---')
    for name in aux_names:
        method, total, clen, blob, lens = gaux[name]
        if method == 1:
            print(f'{name}: zstd global blob; nested parse skipped (compressed)')
            continue
        try:
            if name == 'AUX_MM':
                res, hdr = parse_mm(blob)
                print(f'AUX_MM headers={hdr[1:][:3]}..')
                for nm, st in res:
                    print(f'  {nm:10s} raw {st[1]:10d} comp {st[2]:10d} method {st[0]}')
            elif name == 'AUX_ML':
                for nm, st in parse_ml(blob):
                    print(f'  {nm:10s} raw {st[1]:10d} comp {st[2]:10d} method {st[0]}')
            elif name == 'AUX_MD':
                for nm, st in parse_md(blob):
                    print(f'  {nm:10s} raw {st[1]:10d} comp {st[2]:10d} method {st[0]}')
            elif name == 'AUX_REST':
                for (tag, sub, method, raw, comp) in parse_rest(blob):
                    print(f'  stream tag={tag} sub={sub} raw {raw:10d} comp {comp:10d} method {method}')
            elif name == 'AUX_STRUCT':
                for nm, st in parse_struct(blob):
                    print(f'  {nm:10s} raw {st[1]:10d} comp {st[2]:10d} method {st[0]}')
        except Exception as e:
            print(f'{name}: parse error {e}')
    # QUAL / SEQ / MISC breakdown per block
    print('\n=== PER-BLOCK DETAIL ===')
    qual_bin = qual_freq = qual_stats = 0
    seq_range = seq_clip = 0
    misc_total = 0
    for bi, (rl, cl, pay) in enumerate(blocks):
        pflags = pay[5]; pos = 20
        if pflags & 1:
            hc = rd32(pay, pos+4); pos += 9 + hc
        if pflags & 2:
            n_map = rd32(pay, pos+8); pos += 12 + n_map*2
        if pflags & 8:
            gl = rd32(pay, pos); pos += 4 + gl
        secs, spos = parse_section_table(pay, pos)
        data_off = spos
        offs = []
        for j, (method, raw, comp) in enumerate(secs):
            offs.append((data_off, comp, method, raw))
            data_off += comp
        # QUAL section: has_esc(1) + u32 bin_len + u32 freq_len + bin + freq
        qoff, qcomp, qm, qraw = offs[3]
        qb = pay[qoff:qoff+qcomp]
        has_esc = qb[0]; blen = rd32(qb, 1); flen = rd32(qb, 5)
        qual_bin += blen; qual_freq += flen
        # MISC
        moff, mcomp, mm, mraw = offs[10]
        misc_total += mcomp
        # SEQ
        soff, scomp, sm, sraw = offs[4]
        sb = pay[soff:soff+scomp]
        if sm == 2:  # range
            rl2 = rd32(sb, 0)
            seq_range += rl2
            cl2 = rd32(sb, 4 + rl2)
            ccl = rd32(sb, 4 + rl2 + 4)
            seq_clip += ccl
        else:
            seq_range += scomp
        print(f'block {bi:2d} raw {rl:9d} comp {cl:9d} ' + ' '.join(f'{SEC_NAMES[j]}={secs[j][2]}' for j in range(11)))
    print(f'\nQUAL bin_bits={qual_bin} B  freq_range={qual_freq} B  (total {qual_bin+qual_freq})')
    print(f'SEQ range={seq_range} B  clip={seq_clip} B')
    print(f'MISC comp={misc_total} B')

if __name__ == '__main__':
    main()
