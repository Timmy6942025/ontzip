import json, math
N=123012560
def B(bits): return bits*N/8
def MB(x): return x/1e6
base=json.load(open('results/base_entropy.json'))
qo=json.load(open('results/qual_order_entropy.json'))
qc=json.load(open('results/qual_ctx_entropy.json'))
qb=json.load(open('results/qual_bidir_ach.json'))
qt=json.load(open('results/qual_twopass.json'))
rle=json.load(open('results/rle_entropy.json'))
hdr=json.load(open('results/header_entropy.json'))
print('=== SEQUENCE (N=%d) ==='%N)
for k in ['0','1','2','3','4','5','6','7','8','9','10']:
    o=base['orders'][k]
    print('order %-2s plugin %.6f (%.3f MB) H_mm %.6f (%.3f MB) heldout a0.5 %.6f (%.3f MB) a1.0 %.6f (%.3f MB) a2.0 %.6f (%.3f MB)'%(
        k,o['plugin']['H'],MB(B(o['plugin']['H'])),o['plugin']['H_mm'],MB(B(o['plugin']['H_mm'])),
        o['heldout_a0.5'],MB(B(o['heldout_a0.5'])),o['heldout_a1.0'],MB(B(o['heldout_a1.0'])),o['heldout_a2.0'],MB(B(o['heldout_a2.0']))))
print('xz -9e seq nonl 26886924 B = %.6f bits/base'%(26886924*8/N))
print('zstd -19 seq nl 28704894 B = %.6f bits/base'%(28704894*8/N))
print('zstd -19 seq nonl 28077577 B = %.6f bits/base'%(28077577*8/N))
print('zstd -19 --long=27 seq nonl 28010903 B = %.6f bits/base'%(28010903*8/N))
print('LZ m16 bits_ideal 1.761024 = %.3f MB; bits_gamma 1.798969 = %.3f MB; bits_fixed 1.833070 = %.3f MB'%(MB(B(1.761024)),MB(B(1.798969)),MB(B(1.833070))))
print('=== QUALITY (N=%d) ==='%N)
for k in ['1','2','3','4']:
    o=qo['prev'][k]
    print('prev order %s plugin %.6f H_mm %.6f heldout a0.5 %.6f a1.0 %.6f (%.3f MB)'%(k,o['plugin']['H'],o['plugin']['H_mm'],o['heldout_a0.5'],o['heldout_a1.0'],MB(B(o['heldout_a1.0']))))
for k in ['1','2','3','4']:
    o=qo['next'][k]
    print('next order %s plugin %.6f H_mm %.6f heldout a0.5 %.6f a1.0 %.6f'%(k,o['plugin']['H'],o['plugin']['H_mm'],o['heldout_a0.5'],o['heldout_a1.0']))
for k in ['1','2','4']:
    o=qo['both'][k]
    print('both k%s'%k, {kk:round(vv,6) if isinstance(vv,float) else vv for kk,vv in o.items() if kk!='plugin'}, 'plugin', o.get('plugin',{}).get('H'))
print('--- context variants ---')
for name,v in qc['variants'].items():
    print('%-34s plugin %.6f H_mm %.6f heldout %.6f (%.3f MB)'%(name,v['plugin']['H'],v['plugin']['H_mm'],v['heldout_a1.0'],MB(B(v['heldout_a1.0']))))
print('--- two-pass ---')
for b,v in qt['b'].items():
    print('b',b,'pass1 %.6f pass2 %.6f total %.6f (%.3f MB)'%(v['pass1_heldout'],v['pass2_heldout'],v['total_heldout'],MB(B(v['total_heldout']))))
print('--- stride ---')
for k,v in qb['stride'].items():
    print('stride',k,'total %.6f (%.3f MB)'%(v['total_bits_per_qual'],MB(B(v['total_bits_per_qual']))))
print('--- neighbor dist ---')
for d,v in qb['neighbor_dist'].items():
    print('dist',d,'heldout %.6f plugin %.6f'%(v['heldout'],v['plugin']['H']))
print('--- RLE ---')
print('base RLE bits/base cond prevbase %.6f; cond prevbase+prevrunlen %.6f'%(rle['base']['bits_per_base_cond_prevbase'],rle['base']['bits_per_base_cond_prevbase_prevrunlen']))
print('qual RLE bits/qual cond prevval %.6f; cond prevval+prevrunlen %.6f'%(rle['qual']['bits_per_qual_cond_prevval'],rle['qual']['bits_per_qual_cond_prevval_prevrunlen_b8']))
print('zstd -19 qual nl 65304597 B = %.6f bits/qual; nonl 65299463 B = %.6f'%(65304597*8/N,65299463*8/N))
print('=== HEADER ===')
print('H_mm total %.1f B; range total %.1f B; zstd19 108390 B; xz9e 105164 B'%(hdr['header_floor']['total_bytes_H_mm'],hdr['header_floor']['total_bytes_range']))
print('lengths H_mm %.1f B; log2range %.1f B; fixed18 %.1f B; varint %d B'%(hdr['lengths']['bytes_H_mm'],hdr['lengths']['bytes_log2range'],hdr['lengths']['bytes_fixed18'],hdr['lengths']['bytes_varint']))
print('=== TOTAL FLOORS ===')
seq6=B(base['orders']['6']['plugin']['H']); seq8=B(base['orders']['8']['heldout_a1.0']); seq10=B(base['orders']['10']['heldout_a1.0'])
q2=B(qo['prev']['2']['heldout_a1.0']); qbase=B(qc['variants']['prev1_prev2_base']['heldout_a1.0']); qbh=B(qc['variants']['prev1_prev2_base_hp8']['heldout_a1.0'])
qboth1=B(qo['both']['1']['heldout_a1.0']); qboth2=B(qo['both']['2']['heldout_a1.0_bo_both1'])
hdrB=hdr['header_floor']['total_bytes_range']; lenB=hdr['lengths']['bytes_log2range']
for name,seq,q in [('order6+order2',seq6,q2),('order8+base_hp8',seq8,qbh),('order10+base_hp8',seq10,qbh),('xz9e+order2',26886924,q2),('order10+both1(bound)',seq10,qboth1),('order8+both2(bound)',seq8,qboth2)]:
    tot=seq+q+hdrB+lenB
    print('%-24s seq %.3f MB + qual %.3f MB + hdr %.3f MB + len %.3f MB = %.3f MB (%d B)'%(name,MB(seq),MB(q),MB(hdrB),MB(lenB),MB(tot),int(tot)))
