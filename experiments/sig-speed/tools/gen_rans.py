import sys
N = int(sys.argv[1])
p = 'src/rans.blood'
s = open(p).read()
if '/// N-way interleaved decode' in s:
    s = s[:s.index('/// N-way interleaved decode')]
out = []
out.append(f'''/// N-way interleaved decode of independent full chunks (hides the rANS state latency).
@inline(never)
@overflow(wrap)
pub fn decode_rans_multi(comp: [u8], descs: [ChunkDesc], start: u64, end: u64, table: [u32], mut out: [u8], out_base: u64) fails {{ CodecError }} requires table.len() == RANS_NCTX * RANS_T {{
    let ci = start
    while ci < end {{
        if ci + {N} > end {{
            let d = descs[ci]
            decode_rans_chunk(comp, d.stream_off, d.len.to_u64(), d.extra_off, d.extra_len.to_u64(), d.x0, d.state, d.n.to_u64(), table, mut out, d.out_off - out_base)?
            ci += 1
            continue
        }}
''')
for L in range(N):
    out.append(f'        let d{L} = descs[ci + {L}]\n')
cond = ' || '.join(f'd{L}.n != CHUNK_SIZE.to_u32()' for L in range(N))
out.append(f'''        if {cond} {{
            decode_rans_chunk(comp, d0.stream_off, d0.len.to_u64(), d0.extra_off, d0.extra_len.to_u64(), d0.x0, d0.state, d0.n.to_u64(), table, mut out, d0.out_off - out_base)?
            ci += 1
            continue
        }}
''')
for L in range(N):
    out.append(f'        let st{L} = d{L}.state\n')
for L in range(N):
    out.append(f'        let p{L} = d{L}.stream_off\n')
for L in range(N):
    out.append(f'        let lv{L} = d{L}.x0.to_i32()\n')
for L in range(N):
    out.append(f'        let pa{L}: i32 = 16\n')
for L in range(N):
    out.append(f'        let op{L} = d{L}.out_off - out_base\n')
out.append(f'        let ebb: [u64; {N}] = [0; {N}]\n')
out.append(f'        let ebc: [u32; {N}] = [0; {N}]\n')
out.append('        let ebp: [u64; ' + str(N) + '] = [' + ', '.join(f'd{L}.extra_off' for L in range(N)) + ']\n')
for L in range(N):
    out.append(f'        put_u16(mut out, op{L}, d{L}.x0.to_u16())\n')
for L in range(N):
    out.append(f'        op{L} += 2\n')
out.append('        let i: u64 = 1\n        while i < CHUNK_SIZE {\n')
for L in range(N):
    out.append(f'''            let c{L} = ctx4(pa{L})
            let s{L} = (st{L} & (RANS_T - 1).to_u32()).to_u64()
            let e{L} = table[c{L} * RANS_T + s{L}]
            let sym{L} = e{L} & RANS_SYM_MASK
            let f{L} = ((e{L} >> RANS_FREQ_SHIFT) & 2047) + 1
            let b{L} = e{L} >> RANS_BIAS_SHIFT
            st{L} = f{L} * (st{L} >> RANS_TBITS) + b{L}
            let n{L}a = st{L} < RANS_L
            let x{L}b: u32 = if p{L} < comp.len() {{ comp[p{L}].to_u32() }} else {{ 0 }}
            st{L} = if n{L}a {{ (st{L} << 8) | x{L}b }} else {{ st{L} }}
            p{L} += if n{L}a {{ 1 }} else {{ 0 }}
            if st{L} < RANS_L {{
                if p{L} >= comp.len() {{
                    fail .Truncated
                }}
                st{L} = (st{L} << 8) | comp[p{L}].to_u32()
                p{L} += 1
            }}
            let u{L}: u32 = 0
            if sym{L} == RANS_ESC {{
                let r = read_escape(comp, ebb[{L}], ebc[{L}], ebp[{L}])?
                u{L} = r.0
                ebb[{L}] = r.1
                ebc[{L}] = r.2
                ebp[{L}] = r.3
            }} else {{
                u{L} = sym{L}
            }}
            let ri{L} = unzigzag(u{L})
            let xv{L} = lv{L} + ri{L}
            let a{L} = if ri{L} < 0 {{ -ri{L} }} else {{ ri{L} }}
            lv{L} += (if a{L} > STEP_T {{ ri{L} }} else {{ ri{L} >> 1 }})
            pa{L} = a{L}
            put_u16(mut out, op{L}, xv{L}.to_i16().to_u16())
            op{L} += 2
''')
out.append('            i += 1\n        }\n')
over = ' || '.join(f'p{L} > d{L}.stream_off + d{L}.len.to_u64() + 2' for L in range(N))
out.append(f'''        if {over} {{
            fail .Invalid {{ reason: "rans stream overrun" }}
        }}
        ci += {N}
    }}
}}
''')
s += ''.join(out)
open(p, 'w').write(s)
