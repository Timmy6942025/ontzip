/*
 * tok3 (CRAM block method 8) name decoder.
 *
 * Ported from htscodecs tokenise_name3.c (BSD-3-Clause, Genome Research Ltd).
 * Only the decode path used by CRAM is implemented; descriptor streams use
 * rANS Nx16 (use_arith == 0).
 */
#include "cram_codecs.h"
#include "cram_common.h"

#define TOK3_MAX_TOKENS 128
#define TOK3_MAX_TBLOCKS (TOK3_MAX_TOKENS << 4)

enum {
    N_ERR = -1, N_TYPE = 0, N_ALPHA, N_CHAR, N_DIGITS0, N_DZLEN, N_DUP,
    N_DIFF, N_DIGITS, N_DDELTA, N_DDELTA0, N_MATCH, N_NOP, N_END, N_ALL
};

typedef struct {
    int token_type;
    int token_int;
    int token_str;
} Tok3LastTok;

typedef struct {
    char *last_name;
    int last_ntok;
    Tok3LastTok *last;
} Tok3LastCtx;

typedef struct {
    uint8_t *buf;
    size_t buf_a, buf_l;
    int tnum, ttype;
    int dup_from;
} Tok3Desc;

typedef struct {
    Tok3LastCtx *lc;
    int counter;
    Tok3Desc desc[TOK3_MAX_TBLOCKS];
    int max_tok;
    int max_names;
} Tok3Ctx;

static Tok3Ctx *tok3_ctx_new(int max_names) {
    if (max_names <= 0 || max_names > 10000000) return NULL;
    Tok3Ctx *ctx = (Tok3Ctx *)calloc(1, sizeof(Tok3Ctx));
    if (!ctx) return NULL;
    ctx->max_names = max_names + 1;
    ctx->lc = (Tok3LastCtx *)calloc((size_t)ctx->max_names, sizeof(Tok3LastCtx));
    if (!ctx->lc) { free(ctx); return NULL; }
    ctx->max_tok = 1;
    return ctx;
}

static void tok3_ctx_free(Tok3Ctx *ctx) {
    if (!ctx) return;
    for (int i = 0; i < ctx->max_tok * 16; i++) free(ctx->desc[i].buf);
    for (int i = 0; i < ctx->max_names; i++) free(ctx->lc[i].last);
    free(ctx->lc);
    free(ctx);
}

static int tok3_token_type(Tok3Ctx *ctx, int ntok) {
    int id = ntok << 4;
    if (ctx->desc[id].buf_l >= ctx->desc[id].buf_a) return -1;
    return ctx->desc[id].buf[ctx->desc[id].buf_l++];
}

static int tok3_token_int(Tok3Ctx *ctx, int ntok, int type, uint32_t *val) {
    int id = (ntok << 4) | type;
    if (ctx->desc[id].buf_l + 4 > ctx->desc[id].buf_a) return -1;
    uint8_t *cp = ctx->desc[id].buf + ctx->desc[id].buf_l;
    *val = (uint32_t)cp[0] | ((uint32_t)cp[1] << 8) | ((uint32_t)cp[2] << 16) | ((uint32_t)cp[3] << 24);
    ctx->desc[id].buf_l += 4;
    return 0;
}

static int tok3_token_int1(Tok3Ctx *ctx, int ntok, int type, uint32_t *val) {
    int id = (ntok << 4) | type;
    if (ctx->desc[id].buf_l >= ctx->desc[id].buf_a) return -1;
    *val = ctx->desc[id].buf[ctx->desc[id].buf_l++];
    return 0;
}

static int tok3_token_alpha(Tok3Ctx *ctx, int ntok, char *str, int max_len) {
    int id = (ntok << 4) | N_ALPHA;
    if (ctx->desc[id].buf_l >= ctx->desc[id].buf_a) return -1;
    int len = 0;
    char c;
    do {
        c = (char)ctx->desc[id].buf[ctx->desc[id].buf_l++];
        str[len++] = c;
    } while (c && len < max_len && ctx->desc[id].buf_l < ctx->desc[id].buf_a);
    return len - 1;
}

static int tok3_token_char(Tok3Ctx *ctx, int ntok, char *str) {
    int id = (ntok << 4) | N_CHAR;
    if (ctx->desc[id].buf_l >= ctx->desc[id].buf_a) return -1;
    *str = (char)ctx->desc[id].buf[ctx->desc[id].buf_l++];
    return 1;
}

static int tok3_append_uint32_fixed(char *cp, uint32_t i, uint8_t l) {
    switch (l) {
    case 9: *cp++ = (char)(i / 100000000 + '0'); i %= 100000000; /* fall through */
    case 8: *cp++ = (char)(i / 10000000 + '0'); i %= 10000000;
    case 7: *cp++ = (char)(i / 1000000 + '0'); i %= 1000000;
    case 6: *cp++ = (char)(i / 100000 + '0'); i %= 100000;
    case 5: *cp++ = (char)(i / 10000 + '0'); i %= 10000;
    case 4: *cp++ = (char)(i / 1000 + '0'); i %= 1000;
    case 3: *cp++ = (char)(i / 100 + '0'); i %= 100;
    case 2: *cp++ = (char)(i / 10 + '0'); i %= 10;
    case 1: *cp++ = (char)(i + '0');
    case 0: break;
    }
    return l;
}

static int tok3_append_uint32_var(char *cp, uint32_t i) {
    char *op = cp;
    uint32_t j;
    if (i < 100) goto b1;
    if (i < 10000) goto b3;
    if (i < 1000000) goto b5;
    if (i < 100000000) goto b7;
    if ((j = i / 1000000000)) { *cp++ = (char)(j + '0'); i -= j * 1000000000; goto x8; }
    if ((j = i / 100000000)) { *cp++ = (char)(j + '0'); i -= j * 100000000; goto x7; }
b7: if ((j = i / 10000000)) { *cp++ = (char)(j + '0'); i -= j * 10000000; goto x6; }
    if ((j = i / 1000000)) { *cp++ = (char)(j + '0'); i -= j * 1000000; goto x5; }
b5: if ((j = i / 100000)) { *cp++ = (char)(j + '0'); i -= j * 100000; goto x4; }
    if ((j = i / 10000)) { *cp++ = (char)(j + '0'); i -= j * 10000; goto x3; }
b3: if ((j = i / 1000)) { *cp++ = (char)(j + '0'); i -= j * 1000; goto x2; }
    if ((j = i / 100)) { *cp++ = (char)(j + '0'); i -= j * 100; goto x1; }
b1: if ((j = i / 10)) { *cp++ = (char)(j + '0'); i -= j * 10; goto x0; }
    if (i) *cp++ = (char)(i + '0');
    return (int)(cp - op);
x8: *cp++ = (char)(i / 100000000 + '0'); i %= 100000000;
x7: *cp++ = (char)(i / 10000000 + '0'); i %= 10000000;
x6: *cp++ = (char)(i / 1000000 + '0'); i %= 1000000;
x5: *cp++ = (char)(i / 100000 + '0'); i %= 100000;
x4: *cp++ = (char)(i / 10000 + '0'); i %= 10000;
x3: *cp++ = (char)(i / 1000 + '0'); i %= 1000;
x2: *cp++ = (char)(i / 100 + '0'); i %= 100;
x1: *cp++ = (char)(i / 10 + '0'); i %= 10;
x0: *cp++ = (char)(i + '0');
    return (int)(cp - op);
}

static int tok3_decode_name(Tok3Ctx *ctx, char *name, int name_len) {
    int t0 = tok3_token_type(ctx, 0);
    uint32_t dist;
    int pnum, cnum = ctx->counter++;
    if (cnum >= ctx->max_names) return -1;
    if (t0 < 0 || t0 >= ctx->max_tok * 16) return 0;
    if (tok3_token_int(ctx, 0, t0, &dist) < 0 || dist > (uint32_t)cnum) return -1;
    pnum = cnum - (int)dist;
    if (pnum < 0) pnum = 0;
    if (t0 == N_DUP) {
        if (pnum == cnum) return -1;
        if (!ctx->lc[pnum].last_name) return -1;
        if ((int)strlen(ctx->lc[pnum].last_name) + 1 >= name_len) return -1;
        strcpy(name, ctx->lc[pnum].last_name);
        ctx->lc[cnum].last_name = name;
        ctx->lc[cnum].last_ntok = ctx->lc[pnum].last_ntok;
        int nc = ctx->lc[cnum].last_ntok ? ctx->lc[cnum].last_ntok : TOK3_MAX_TOKENS;
        ctx->lc[cnum].last = (Tok3LastTok *)malloc((size_t)nc * sizeof(Tok3LastTok));
        if (!ctx->lc[cnum].last) return -1;
        if (ctx->lc[cnum].last_ntok > 0)
            memcpy(ctx->lc[cnum].last, ctx->lc[pnum].last,
                   (size_t)ctx->lc[cnum].last_ntok * sizeof(Tok3LastTok));
        return (int)strlen(name) + 1;
    }
    *name = 0;
    int ntok, len = 0, len2;
    ctx->lc[cnum].last = (Tok3LastTok *)malloc(TOK3_MAX_TOKENS * sizeof(Tok3LastTok));
    if (!ctx->lc[cnum].last) return -1;
    for (ntok = 1; ntok < TOK3_MAX_TOKENS && ntok < ctx->max_tok; ntok++) {
        uint32_t v = 0, vl = 0;
        int tok = tok3_token_type(ctx, ntok);
        ctx->lc[cnum].last_ntok = 0;
        switch (tok) {
        case N_CHAR:
            if (len + 1 >= name_len) return -1;
            if (tok3_token_char(ctx, ntok, &name[len]) < 0) return -1;
            ctx->lc[cnum].last[ntok].token_type = N_CHAR;
            ctx->lc[cnum].last[ntok].token_int = name[len++];
            break;
        case N_ALPHA:
            if ((len2 = tok3_token_alpha(ctx, ntok, &name[len], name_len - len)) < 0) return -1;
            ctx->lc[cnum].last[ntok].token_type = N_ALPHA;
            ctx->lc[cnum].last[ntok].token_str = len;
            ctx->lc[cnum].last[ntok].token_int = len2;
            len += len2;
            break;
        case N_DIGITS0:
            if (tok3_token_int1(ctx, ntok, N_DZLEN, &vl) < 0) return -1;
            if (tok3_token_int(ctx, ntok, N_DIGITS0, &v) < 0) return -1;
            if (len + 20 + (int)vl >= name_len) return -1;
            len += tok3_append_uint32_fixed(&name[len], v, (uint8_t)vl);
            ctx->lc[cnum].last[ntok].token_type = N_DIGITS0;
            ctx->lc[cnum].last[ntok].token_int = (int)v;
            ctx->lc[cnum].last[ntok].token_str = (int)vl;
            break;
        case N_DDELTA0:
            if (ntok >= ctx->lc[pnum].last_ntok) return -1;
            if (tok3_token_int1(ctx, ntok, N_DDELTA0, &v) < 0) return -1;
            v += (uint32_t)ctx->lc[pnum].last[ntok].token_int;
            if (len + ctx->lc[pnum].last[ntok].token_str + 1 >= name_len) return -1;
            len += tok3_append_uint32_fixed(&name[len], v, (uint8_t)ctx->lc[pnum].last[ntok].token_str);
            ctx->lc[cnum].last[ntok].token_type = N_DIGITS0;
            ctx->lc[cnum].last[ntok].token_int = (int)v;
            ctx->lc[cnum].last[ntok].token_str = ctx->lc[pnum].last[ntok].token_str;
            break;
        case N_DIGITS:
            if (tok3_token_int(ctx, ntok, N_DIGITS, &v) < 0) return -1;
            if (len + 20 >= name_len) return -1;
            len += tok3_append_uint32_var(&name[len], v);
            ctx->lc[cnum].last[ntok].token_type = N_DIGITS;
            ctx->lc[cnum].last[ntok].token_int = (int)v;
            break;
        case N_DDELTA:
            if (ntok >= ctx->lc[pnum].last_ntok) return -1;
            if (tok3_token_int1(ctx, ntok, N_DDELTA, &v) < 0) return -1;
            v += (uint32_t)ctx->lc[pnum].last[ntok].token_int;
            if (len + 20 >= name_len) return -1;
            len += tok3_append_uint32_var(&name[len], v);
            ctx->lc[cnum].last[ntok].token_type = N_DIGITS;
            ctx->lc[cnum].last[ntok].token_int = (int)v;
            break;
        case N_NOP:
            ctx->lc[cnum].last[ntok].token_type = N_NOP;
            break;
        case N_MATCH:
            if (ntok >= ctx->lc[pnum].last_ntok) return -1;
            switch (ctx->lc[pnum].last[ntok].token_type) {
            case N_CHAR:
                if (len + 1 >= name_len) return -1;
                name[len++] = (char)ctx->lc[pnum].last[ntok].token_int;
                ctx->lc[cnum].last[ntok].token_type = N_CHAR;
                ctx->lc[cnum].last[ntok].token_int = ctx->lc[pnum].last[ntok].token_int;
                break;
            case N_ALPHA:
                if (ctx->lc[pnum].last[ntok].token_int < 0 ||
                    len + ctx->lc[pnum].last[ntok].token_int >= name_len) return -1;
                memcpy(&name[len],
                       &ctx->lc[pnum].last_name[ctx->lc[pnum].last[ntok].token_str],
                       (size_t)ctx->lc[pnum].last[ntok].token_int);
                ctx->lc[cnum].last[ntok].token_type = N_ALPHA;
                ctx->lc[cnum].last[ntok].token_str = len;
                ctx->lc[cnum].last[ntok].token_int = ctx->lc[pnum].last[ntok].token_int;
                len += ctx->lc[pnum].last[ntok].token_int;
                break;
            case N_DIGITS:
                if (len + 20 >= name_len) return -1;
                len += tok3_append_uint32_var(&name[len], (uint32_t)ctx->lc[pnum].last[ntok].token_int);
                ctx->lc[cnum].last[ntok].token_type = N_DIGITS;
                ctx->lc[cnum].last[ntok].token_int = ctx->lc[pnum].last[ntok].token_int;
                break;
            case N_DIGITS0:
                if (len + ctx->lc[pnum].last[ntok].token_str >= name_len) return -1;
                len += tok3_append_uint32_fixed(&name[len], (uint32_t)ctx->lc[pnum].last[ntok].token_int,
                                                (uint8_t)ctx->lc[pnum].last[ntok].token_str);
                ctx->lc[cnum].last[ntok].token_type = N_DIGITS0;
                ctx->lc[cnum].last[ntok].token_int = ctx->lc[pnum].last[ntok].token_int;
                ctx->lc[cnum].last[ntok].token_str = ctx->lc[pnum].last[ntok].token_str;
                break;
            default:
                return -1;
            }
            break;
        default:
        case N_END:
            if (len + 1 >= name_len) return -1;
            name[len++] = 0;
            ctx->lc[cnum].last[ntok].token_type = N_END;
            ctx->lc[cnum].last_name = name;
            ctx->lc[cnum].last_ntok = ntok;
            {
                Tok3LastTok *shrunk = (Tok3LastTok *)realloc(ctx->lc[cnum].last,
                                                             (size_t)(ntok + 1) * sizeof(Tok3LastTok));
                if (shrunk) ctx->lc[cnum].last = shrunk;
            }
            if (!ctx->lc[cnum].last) return -1;
            return len;
        }
    }
    return -1;
}

int tok3_decompress(const uint8_t *in, size_t n, Buf *out) {
    if (n < 9) return -1;
    uint32_t ulen = (uint32_t)in[0] | ((uint32_t)in[1] << 8) | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
    uint32_t nreads = (uint32_t)in[4] | ((uint32_t)in[5] << 8) | ((uint32_t)in[6] << 16) | ((uint32_t)in[7] << 24);
    int use_arith = in[8];
    if (ulen >= INT32_MAX - 1024 || nreads == 0 || nreads > 10000000) return -1;
    if (use_arith) {
        fprintf(stderr, "cram_decode: tok3 arith streams not implemented\n");
        return -2;
    }
    Tok3Ctx *ctx = tok3_ctx_new((int)nreads);
    if (!ctx) return -1;
    size_t o = 9;
    int tnum = -1;
    int ok = 0;
    while (o < n) {
        uint8_t ttype = in[o++];
        if (ttype & 64) {
            if (o + 2 > n) goto done;
            int j = (int)in[o++] << 4;
            j += in[o++];
            if (ttype & 128) {
                tnum++;
                if (tnum >= TOK3_MAX_TOKENS) goto done;
                ctx->max_tok = tnum + 1;
                memset(&ctx->desc[tnum << 4], 0, 16 * sizeof(ctx->desc[tnum]));
            }
            if ((ttype & 15) != 0 && (ttype & 128)) {
                if (tnum < 0) goto done;
                ctx->desc[tnum << 4].buf = (uint8_t *)malloc(nreads);
                if (!ctx->desc[tnum << 4].buf) goto done;
                ctx->desc[tnum << 4].buf_l = 0;
                ctx->desc[tnum << 4].buf_a = nreads;
                ctx->desc[tnum << 4].buf[0] = ttype & 15;
                memset(&ctx->desc[tnum << 4].buf[1], N_MATCH, nreads - 1);
            }
            if (tnum < 0) goto done;
            int i = (tnum << 4) | (ttype & 15);
            if (j >= i) goto done;
            if (!ctx->desc[j].buf) goto done;
            ctx->desc[i].buf_l = 0;
            ctx->desc[i].buf_a = ctx->desc[j].buf_a;
            free(ctx->desc[i].buf);
            ctx->desc[i].buf = (uint8_t *)malloc(ctx->desc[i].buf_a);
            if (!ctx->desc[i].buf) goto done;
            memcpy(ctx->desc[i].buf, ctx->desc[j].buf, ctx->desc[i].buf_a);
            continue;
        }
        if (ttype & 128) {
            tnum++;
            if (tnum >= TOK3_MAX_TOKENS) goto done;
            ctx->max_tok = tnum + 1;
            memset(&ctx->desc[tnum << 4], 0, 16 * sizeof(ctx->desc[tnum]));
        }
        if ((ttype & 15) != 0 && (ttype & 128)) {
            if (tnum < 0) goto done;
            free(ctx->desc[tnum << 4].buf);
            ctx->desc[tnum << 4].buf = (uint8_t *)malloc(nreads);
            if (!ctx->desc[tnum << 4].buf) goto done;
            ctx->desc[tnum << 4].buf_l = 0;
            ctx->desc[tnum << 4].buf_a = nreads;
            ctx->desc[tnum << 4].buf[0] = ttype & 15;
            memset(&ctx->desc[tnum << 4].buf[1], N_MATCH, nreads - 1);
        }
        if (tnum < 0) goto done;
        int i = (tnum << 4) | (ttype & 15);
        if (i >= TOK3_MAX_TBLOCKS) goto done;
        {
            const uint8_t *p = in + o;
            const uint8_t *end = in + n;
            uint32_t clen = 0;
            int nb = hts_var_get_u32(&p, end, &clen);
            if (nb < 0 || p + clen > end) goto done;
            const uint8_t *rp = p;
            const uint8_t *rend = p + clen;
            if (rp >= rend) goto done;
            rp++; /* format byte */
            uint32_t exp_ulen = 0;
            if (hts_var_get_u32(&rp, rend, &exp_ulen) < 0) goto done;
            Buf tmp; buf_init(&tmp);
            if (rans_nx16_decompress(p, clen, &tmp) < 0) { buf_free(&tmp); goto done; }
            if (tmp.len != exp_ulen) { buf_free(&tmp); goto done; }
            free(ctx->desc[i].buf);
            ctx->desc[i].buf = tmp.data;
            ctx->desc[i].buf_a = tmp.len;
            ctx->desc[i].buf_l = 0;
            o += (size_t)nb + clen;
        }
    }
    {
        size_t cap = (size_t)ulen + 1024;
        uint8_t *outbuf = (uint8_t *)malloc(cap);
        if (!outbuf) goto done;
        size_t out_sz = 0;
        int ret;
        while ((ret = tok3_decode_name(ctx, (char *)outbuf + out_sz, (int)(cap - out_sz))) > 0) {
            out_sz += (size_t)ret;
        }
        if (ret < 0) { free(outbuf); goto done; }
        out->data = outbuf;
        out->len = out_sz;
        out->cap = cap;
        ok = 1;
    }
done:
    tok3_ctx_free(ctx);
    return ok ? 0 : -1;
}
