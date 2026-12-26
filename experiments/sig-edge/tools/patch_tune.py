p = 'blocks.c'
s = open(p).read()

# add modes 12-16 in ctx_variant before the final else (mode 11)
old = """    } else { // mode 11: stepmag4 + ao + prevsign_nr: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + psn);
    }
}"""
new = """    } else if (mode == 11) { // stepmag4 + ao + prevsign_nr: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            uint64_t ao = age < 16 ? 0 : 1;
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + (ao * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 12) { // stepmag4 + prevsign_nr + age 2/3 split: 180 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age == 2) base = 48 + lv;
        else if (age == 3) base = 54 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 60 + mag * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 13) { // stepmag4 + prevsign_nr + act2@age>=4: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        int ab2 = prev < 16 ? 0 : 1;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + (ab2 * 5 + mag) * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 14) { // stepmag4 + prevsign_nr + mag6@age>=4: 180 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            int mb = ac < 4 ? 0 : ac < 8 ? 1 : ac < 12 ? 2 : ac < 16 ? 3 : ac < 24 ? 4 : 5;
            base = 54 + mb * 6 + lv;
        }
        return (int)(base * 2 + psn);
    } else if (mode == 15) { // stepmag4 + prevsign_nr + lv8@age>=4: 188 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        int64_t d = (int64_t)((level >> 8) - mean16);
        int64_t dn = (d * 16 * (int64_t)inv_std) >> 20;
        int l8 = dn < -24 ? 0 : dn < -12 ? 1 : dn < -5 ? 2 : dn < 0 ? 3 : dn < 5 ? 4 : dn < 12 ? 5 : dn < 24 ? 6 : 7;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + mag * 8 + l8;
        }
        return (int)(base * 2 + psn);
    } else { // mode 16: stepmag4 + prevsign_nr + sigma2@age>=4: 228 ctx
        int sm = stepmag < 16 ? 0 : stepmag < 32 ? 1 : stepmag < 64 ? 2 : 3;
        int psn = prevsign_nr < 0 ? 1 : 0;
        int sb2 = (stepmag >= 0 && prev < 0) ? 0 : 0;
        (void)sb2;
        if (age < 2) base = ((uint64_t)age * 4 + sm) * 6 + lv;
        else if (age < 4) base = 48 + lv;
        else {
            int32_t a = prev < 0 ? -prev : prev;
            int32_t ac = a > 63 ? 63 : a;
            uint64_t mag = MAG_TAB[ac & 63];
            base = 54 + mag * 6 + lv;
        }
        return (int)(base * 2 + psn);
    }
}"""
assert old in s
s = s.replace(old, new)

old_nctx = """        case 5: case 7: case 11: return 228;
        case 10: return 204;
        default: return 156;"""
new_nctx = """        case 5: case 7: case 11: case 13: case 16: return 228;
        case 10: return 204;
        case 12: case 14: return 180;
        case 15: return 188;
        default: return 156;"""
assert old_nctx in s
s = s.replace(old_nctx, new_nctx)

old_end = """    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.prec = 13; v.per_read_tmul = 1; eval_variant(&c, &v, "combo3 + prec13 + per_read_tmul");
    return 0;"""
new_end = """    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.prec = 13; v.per_read_tmul = 1; eval_variant(&c, &v, "combo3 + prec13 + per_read_tmul");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 8; eval_variant(&c, &v, "combo3 ar1=8");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 12; eval_variant(&c, &v, "combo3 ar1=12");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 20; eval_variant(&c, &v, "combo3 ar1=20");
    v = base; v.ctx_mode = 8; v.tmul = 108; v.ar1 = 16; eval_variant(&c, &v, "combo3 tmul=108");
    v = base; v.ctx_mode = 8; v.tmul = 112; v.ar1 = 16; eval_variant(&c, &v, "combo3 tmul=112");
    v = base; v.ctx_mode = 8; v.tmul = 115; v.ar1 = 16; eval_variant(&c, &v, "combo3 tmul=115");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.rnum = 2; eval_variant(&c, &v, "combo3 rnum=2");
    v = base; v.ctx_mode = 8; v.tmul = 110; v.ar1 = 16; v.rnum = 4; eval_variant(&c, &v, "combo3 rnum=4");
    v = base; v.ctx_mode = 12; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode12 age2/3 split");
    v = base; v.ctx_mode = 13; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode13 act2@age>=4");
    v = base; v.ctx_mode = 14; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode14 mag6@age>=4");
    v = base; v.ctx_mode = 15; v.tmul = 110; v.ar1 = 16; eval_variant(&c, &v, "mode15 lv8@age>=4");
    return 0;"""
assert old_end in s
s = s.replace(old_end, new_end)
open(p, 'w').write(s)
print("tune patched")
