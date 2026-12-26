import re
p = 'blocks.c'
s = open(p).read()

s = s.replace("""    int prec;        // 12 baseline
    int table_v2;    // 0 current, 1 compact
} Variant;""", """    int prec;        // 12 baseline
    int table_v2;    // 0 current, 1 compact
    int per_read_tmul; // 0 off, 1 on (2 bits/read)
} Variant;""")

old = """            int32_t prevsign_nr = 0;
            for (uint32_t i = 1; i < n; i++) {
                int32_t x = s[i];
                int32_t ctx;
                int32_t ri;"""
new = """            int32_t prevsign_nr = 0;
            if (v->per_read_tmul) {
                int tms[4] = {100, 105, 110, 115};
                double bestc = 1e30;
                int bestt = v->tmul;
                for (int ti = 0; ti < 4; ti++) {
                    PredA q;
                    predA_init(&q, s, n);
                    q.T = (q.sigq * tms[ti] + 80) / 160;
                    int32_t r0 = (q.sigq * v->rnum + 5) / 10;
                    q.ramp = r0 < 1 ? 1 : r0;
                    q.inv_ramp = 32768 / q.ramp;
                    q.t_lo = q.T - q.ramp;
                    q.t_hi = q.T + q.ramp;
                    double cost = 0;
                    for (uint32_t i = 1; i < n; i++) {
                        int32_t rr = predA_step(&q, s[i]);
                        int32_t aa = rr < 0 ? -rr : rr;
                        cost += log2(1.0 + (double)aa);
                    }
                    if (cost < bestc) { bestc = cost; bestt = tms[ti]; }
                }
                p.T = (p.sigq * bestt + 80) / 160;
                p.t_lo = p.T - p.ramp;
                p.t_hi = p.T + p.ramp;
            }
            for (uint32_t i = 1; i < n; i++) {
                int32_t x = s[i];
                int32_t ctx;
                int32_t ri;"""
assert old in s
s = s.replace(old, new)

s = s.replace("    if (v->table_v2 == 2) {", "    if (1) {")
s = s.replace("""        printf(" | bm_raw=%.0f bm_xor=%.0f bm_dict=%.0f | est_h0=%.0f est_gr3=%.0f est_dict=%.0f\\n",
               tot.bm_raw_bytes, tot.bm_xor_bytes, tot.bm_dict_bytes,
               payload + h0bytes + tot.bm_dict_bytes + tot.meta_bytes,
               payload + tot.gr_bits[3] / 8.0 + tot.bm_dict_bytes + tot.meta_bytes,
               payload + tot.freq_cur_bytes + tot.bm_dict_bytes + tot.meta_bytes);""",
"""        printf(" | bm_raw=%.0f bm_xor=%.0f bm_dict=%.0f | est_h0=%.0f est_gr5=%.0f est_dict=%.0f\\n",
               tot.bm_raw_bytes, tot.bm_xor_bytes, tot.bm_dict_bytes,
               payload + h0bytes + tot.bm_dict_bytes + tot.meta_bytes,
               payload + tot.gr_bits[5] / 8.0 + tot.bm_xor_bytes + tot.meta_bytes,
               payload + tot.freq_cur_bytes + tot.bm_dict_bytes + tot.meta_bytes);""")

old_end = """    v = base; v.table_v2 = 2; eval_variant(&c, &v, "DETAIL baseline");
    return 0;"""
new_end = """    v = base; v.table_v2 = 2; eval_variant(&c, &v, "DETAIL baseline");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "DETAIL combo3 prec12");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.per_read_tmul = 1; eval_variant(&c, &v, "combo3 + per_read_tmul");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.prec = 13; v.per_read_tmul = 1; eval_variant(&c, &v, "combo3 + prec13 + per_read_tmul");
    return 0;"""
assert old_end in s
s = s.replace(old_end, new_end)
open(p, 'w').write(s)
print("patched ok")
