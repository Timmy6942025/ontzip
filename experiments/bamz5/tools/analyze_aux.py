#!/usr/bin/env python3
"""Analyze BAMZ v4 global AUX streams: decompress global blobs, parse inner
streams, measure entropy and alternative compression sizes."""
import struct, sys, collections, math, zlib
import zstandard as zstd

def rd32(b,o): return struct.unpack_from('<I',b,o)[0]
def rd16(b,o): return struct.unpack_from('<H',b,o)[0]

def parse_ontz(path):
    data = open(path,'rb').read(); pos = 16; blocks=[]
    while pos+4 <= len(data) and data[pos:pos+4]==b'OBLK':
        hdr=data[pos:pos+40]; cl=rd32(hdr,16)
        blocks.append(data[pos+40:pos+40+cl]); pos += 40+cl
    return blocks

def parse_global(blocks):
    pay = blocks[0]; pflags = pay[5]; pos = 20
    if pflags & 1: pos += 9 + rd32(pay,pos+4)
    if pflags & 2: n_map=rd32(pay,pos+8); pos += 12+n_map*2
    gl = rd32(pay,pos); pos += 4; gs = pay[pos:pos+gl]
    return gs, gl

def read_ps(blob,p):
    raw,comp,method = struct.unpack_from('<IIB',blob,p); p+=9
    return (method,raw,comp,blob[p:p+comp]), p+comp

def H0(d):
    if not d: return 0.0
    c=collections.Counter(d); n=len(d)
    return -sum(v*math.log2(v/n) for v in c.values())/8
def H1(d):
    if len(d)<2: return 0.0
    c=collections.defaultdict(collections.Counter)
    for i in range(1,len(d)): c[d[i-1]][d[i]]+=1
    bits=0.0
    for prev,cnt in c.items():
        n=sum(cnt.values()); bits += -sum(v*math.log2(v/n) for v in cnt.values())
    return bits/8

c19=zstd.ZstdCompressor(level=19); c22=zstd.ZstdCompressor(level=22)
def zs(d,c=c19): return len(c.compress(d)) if d else 0
try:
    import brotli; HAVE_BROTLI=True
except Exception: HAVE_BROTLI=False
try:
    import lzma; HAVE_LZMA=True
except Exception: HAVE_LZMA=False

def main():
    path=sys.argv[1]
    blocks=parse_ontz(path)
    gs,gl=parse_global(blocks)
    gp=4; names=['MM','MD','ML','REST','STRUCT']
    raw_aux={}
    for k in range(5):
        total,clen=struct.unpack_from('<II',gs,gp); method=gs[gp+8]; gp+=9
        blob=gs[gp:gp+clen]; gp+=clen
        nblocks=len(blocks); lens=struct.unpack_from('<%dI'%nblocks,gs,gp); gp+=4*nblocks
        raw = zstd.ZstdDecompressor().decompress(blob, max_output_size=total) if method==1 else blob
        assert len(raw)==total
        raw_aux[names[k]] = (raw, lens, clen, method)
        print(f'{names[k]:6s} raw={total:9d} comp={clen:9d} ratio={clen/total:.3f} H0={H0(raw):9.0f} H1={H1(raw):9.0f} z19={zs(raw):9d} z22={zs(raw,c22):9d}' + (f' brotli={len(brotli.compress(raw,quality=11)):9d}' if HAVE_BROTLI else '') + (f' lzma={len(lzma.compress(raw,preset=9|lzma.PRESET_EXTREME)):9d}' if HAVE_LZMA else ''))
    # ---- MM ----
    print('\n=== MM inner streams (per block, concat) ===')
    raw,lens,clen,method=raw_aux['MM']
    cat={'mm_hdr':bytearray(),'mm_delta':bytearray(),'mm_raw':bytearray()}
    off=0
    for bi,L in enumerate(lens):
        blob=raw[off:off+L]; off+=L
        p=0
        nh=blob[p]; p+=1
        for _ in range(nh):
            l=blob[p]; p+=1; p+=l
        for nm in ['mm_hdr','mm_delta','mm_raw']:
            st,p=read_ps(blob,p); cat[nm].extend(st[3])
    for nm,d in cat.items():
        d=bytes(d)
        print(f'{nm:9s} raw={len(d):9d} H0={H0(d):9.0f} H1={H1(d):9.0f} z19={zs(d):8d} z22={zs(d,c22):8d}')
    allcat=b''.join(bytes(cat[n]) for n in ['mm_hdr','mm_delta','mm_raw'])
    print(f'MM concat split z19={zs(allcat):8d} vs whole-section z19={zs(raw):8d} (actual {clen})')
    # ---- ML ----
    print('\n=== ML inner streams ===')
    raw,lens,clen,method=raw_aux['ML']
    cat={'ml1':bytearray(),'mlx':bytearray(),'ml2':bytearray(),'ml_raw':bytearray()}
    off=0
    for bi,L in enumerate(lens):
        blob=raw[off:off+L]; off+=L
        p=0
        for nm in ['ml1','mlx','ml2','ml_raw']:
            st,p=read_ps(blob,p); cat[nm].extend(st[3])
    for nm,d in cat.items():
        d=bytes(d)
        print(f'{nm:7s} raw={len(d):9d} H0={H0(d):9.0f} H1={H1(d):9.0f} z19={zs(d):8d} z22={zs(d,c22):8d}' + (f' brotli={len(brotli.compress(d,quality=11)):8d}' if HAVE_BROTLI else ''))
    allcat=b''.join(bytes(cat[n]) for n in ['ml1','mlx','ml2','ml_raw'])
    print(f'ML concat split z19={zs(allcat):8d} vs whole z19={zs(raw):8d} (actual {clen})')
    # distribution of ml values
    for nm in ['ml1','mlx','ml2']:
        d=bytes(cat[nm]); c=collections.Counter(d)
        print(f'  {nm} top: {c.most_common(12)}')
    # ---- MD ----
    print('\n=== MD inner ===')
    raw,lens,clen,method=raw_aux['MD']
    cat=bytearray(); off=0
    for bi,L in enumerate(lens):
        blob=raw[off:off+L]; off+=L
        st,p=read_ps(blob,0); cat.extend(st[3])
    d=bytes(cat)
    print(f'md_raw raw={len(d):9d} H0={H0(d):9.0f} H1={H1(d):9.0f} z19={zs(d):8d} z22={zs(d,c22):8d}')
    # ---- REST ----
    print('\n=== REST inner streams by (tag,sub) ===')
    raw,lens,clen,method=raw_aux['REST']
    bytag=collections.defaultdict(bytearray)
    nstreams=0
    off=0
    for bi,L in enumerate(lens):
        blob=raw[off:off+L]; off+=L
        outer,p=read_ps(blob,0); blob=outer[3]; p=0
        nf=blob[p]; p+=1
        for _ in range(nf):
            l=blob[p]; p+=1; p+=l
        ns=rd16(blob,p); p+=2
        table=[]
        for _ in range(ns):
            tag,sub,method2,raw2,comp2=struct.unpack_from('<HBBII',blob,p); p+=12
            table.append((tag,sub,method2,raw2,comp2))
        for (tag,sub,method2,raw2,comp2) in table:
            d=blob[p:p+comp2]; p+=comp2
            bytag[(tag,sub)].extend(d)
    tot_raw=tot_z=0
    for (tag,sub) in sorted(bytag, key=lambda k:-len(bytag[k])):
        d=bytes(bytag[(tag,sub)]); z=zs(d); tot_raw+=len(d); tot_z+=z
        print(f'tag={tag:5d} sub={sub} raw={len(d):9d} H0={H0(d):9.0f} H1={H1(d):9.0f} z19={z:8d} z22={zs(d,c22):8d}')
    allcat=b''.join(bytes(bytag[k]) for k in sorted(bytag))
    print(f'REST split z19={tot_z:8d} concat z19={zs(allcat):8d} vs whole z19={zs(raw):8d} (actual {clen})')
    # ---- STRUCT ----
    print('\n=== STRUCT ===')
    raw,lens,clen,method=raw_aux['STRUCT']
    cat=bytearray(); off=0
    for bi,L in enumerate(lens):
        blob=raw[off:off+L]; off+=L
        st,p=read_ps(blob,0); cat.extend(st[3])
    d=bytes(cat)
    print(f'struct raw={len(d):9d} H0={H0(d):9.0f} H1={H1(d):9.0f} z19={zs(d):8d} z22={zs(d,c22):8d}')
if __name__=='__main__': main()
