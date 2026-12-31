// FST2 fast decode kernels (scalar C, 4-way interleaved chunks) for ontzip.
// Mirrors src/signal/fst2.blood decode_into/decode_chunk/decode_chunk4 bit-exactly.
// Tables and container framing are validated in Blood; these kernels decode chunks
// and return 0 on success or a nonzero error code:
//   1 = truncated rANS/extra stream, 2 = bad chunk stream finish,
//   3 = output overflow, 4 = stream bounds, 5 = bad arguments/group.
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define FST2_NCTX 24u
#define FST2_NSYM 144u
#define FST2_TOT 8192u
#define FST2_TBITS 13u
#define FST2_RANS_L 8388608u
#define FST2_STEP_T 40

typedef struct {
    int16_t x0;
    uint32_t n;
    uint32_t state;
    uint32_t rlen;
    uint32_t elen;
    uint64_t stream_off;
    uint64_t extra_off;
    uint64_t out_off;
    int32_t mean;
    uint16_t stdq;
    uint16_t pad;
} Fst2Chunk;

_Static_assert(sizeof(Fst2Chunk) == 56, "Fst2Chunk layout");

static const uint32_t FST2_SYMINFO[FST2_NSYM] = {
    0x00000000u, 0x00000001u, 0x80000001u, 0x00000002u, 0x80000002u, 0x00000003u, 0x80000003u, 0x00010004u, 0x80010004u, 0x00010006u, 0x80010006u, 0x00010008u,
    0x80010008u, 0x0001000au, 0x8001000au, 0x0001000cu, 0x8001000cu, 0x0001000eu, 0x8001000eu, 0x00010010u, 0x80010010u, 0x00010012u, 0x80010012u, 0x00010014u,
    0x80010014u, 0x00010016u, 0x80010016u, 0x00010018u, 0x80010018u, 0x0001001au, 0x8001001au, 0x0002001cu, 0x8002001cu, 0x00020020u, 0x80020020u, 0x00020024u,
    0x80020024u, 0x00020028u, 0x80020028u, 0x0002002cu, 0x8002002cu, 0x00020030u, 0x80020030u, 0x00020034u, 0x80020034u, 0x00020038u, 0x80020038u, 0x0003003cu,
    0x8003003cu, 0x00030044u, 0x80030044u, 0x0003004cu, 0x8003004cu, 0x00030054u, 0x80030054u, 0x0003005cu, 0x8003005cu, 0x00030064u, 0x80030064u, 0x0003006cu,
    0x8003006cu, 0x00030074u, 0x80030074u, 0x0004007cu, 0x8004007cu, 0x0004008cu, 0x8004008cu, 0x0004009cu, 0x8004009cu, 0x000400acu, 0x800400acu, 0x000400bcu,
    0x800400bcu, 0x000400ccu, 0x800400ccu, 0x000400dcu, 0x800400dcu, 0x000400ecu, 0x800400ecu, 0x000500fcu, 0x800500fcu, 0x0005011cu, 0x8005011cu, 0x0005013cu,
    0x8005013cu, 0x0005015cu, 0x8005015cu, 0x0005017cu, 0x8005017cu, 0x0005019cu, 0x8005019cu, 0x000501bcu, 0x800501bcu, 0x000501dcu, 0x800501dcu, 0x000601fcu,
    0x800601fcu, 0x0006023cu, 0x8006023cu, 0x0006027cu, 0x8006027cu, 0x000602bcu, 0x800602bcu, 0x000602fcu, 0x800602fcu, 0x0006033cu, 0x8006033cu, 0x0006037cu,
    0x8006037cu, 0x000603bcu, 0x800603bcu, 0x000703fcu, 0x800703fcu, 0x0007047cu, 0x8007047cu, 0x000704fcu, 0x800704fcu, 0x0007057cu, 0x8007057cu, 0x000705fcu,
    0x800705fcu, 0x0007067cu, 0x8007067cu, 0x000706fcu, 0x800706fcu, 0x0007077cu, 0x8007077cu, 0x000807fcu, 0x800807fcu, 0x000808fcu, 0x800808fcu, 0x000809fcu,
    0x800809fcu, 0x00080afcu, 0x80080afcu, 0x00080bfcu, 0x80080bfcu, 0x00080cfcu, 0x80080cfcu, 0x00080dfcu, 0x80080dfcu, 0x00080efcu, 0x80080efcu, 0x00200000u,};

static const uint8_t FST2_LV_TAB[64] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5
};

typedef struct {
    const uint8_t *rp;
    const uint8_t *rend;
    const uint8_t *ep;
    const uint8_t *eend;
    uint8_t *op;
    uint32_t st;
    uint32_t bitcnt;
    uint64_t bitbuf;
    int32_t level;
    int32_t prev_abs;
    int32_t inv_std;
    int32_t mean;
} Fst2Lane;

static inline __attribute__((always_inline)) uint32_t fst2_ctx(const Fst2Lane *L) {
    int64_t d = (int64_t)L->level - (int64_t)L->mean;
    int64_t dn = (d * (int64_t)L->inv_std) >> 16;
    if (dn < -32) dn = -32;
    else if (dn > 31) dn = 31;
    uint32_t lv = FST2_LV_TAB[(uint32_t)(dn + 32)];
    int32_t pa = L->prev_abs;
    uint32_t b4 = (uint32_t)(pa >= 8) + (uint32_t)(pa >= 16) + (uint32_t)(pa >= 32);
    return b4 * 6u + lv;
}

static inline __attribute__((always_inline)) void fst2_store16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline __attribute__((always_inline)) void fst2_lane_finish_sym(Fst2Lane *L, uint32_t sym) {
    uint32_t si = FST2_SYMINFO[sym];
    uint32_t eb = (si >> 16) & 0xffu;
    uint32_t ev = (uint32_t)(L->bitbuf & ((1ULL << eb) - 1ULL));
    L->bitbuf >>= eb;
    L->bitcnt -= eb;
    int32_t base = (int16_t)(si & 0xffffu);
    int32_t v = base + (int32_t)ev;
    int32_t negmask = -(int32_t)(si >> 31);
    int32_t ri = (v ^ negmask) - negmask;
    uint32_t xu = (uint32_t)L->level + (uint32_t)ri;
    uint8_t *op = L->op;
    fst2_store16(op, xu);
    L->op = op + 2;
    int32_t a = ri < 0 ? (int32_t)(0u - (uint32_t)ri) : ri;
    int32_t step = (a > FST2_STEP_T) ? ri : (ri >> 1);
    L->level = (int32_t)((uint32_t)L->level + (uint32_t)step);
    L->prev_abs = a;
}

static inline __attribute__((always_inline)) void fst2_step_fast(Fst2Lane *restrict L,
        const uint32_t *restrict fc, const uint8_t *restrict dec, const uint8_t *restrict comp) {
    (void)comp;
    uint32_t ctx = fst2_ctx(L);
    uint32_t slot = L->st & (FST2_TOT - 1u);
    uint32_t sym = dec[(ctx << 13) + slot];
    uint32_t fcu = fc[ctx * FST2_NSYM + sym];
    uint32_t f = fcu & 0xffffu;
    uint32_t cu = fcu >> 16;
    uint32_t st = f * (L->st >> FST2_TBITS) + slot - cu;
    uint32_t nb = (uint32_t)(st < FST2_RANS_L) + (uint32_t)(st < (FST2_RANS_L >> 8));
    uint32_t sh = nb << 3;
    uint32_t raw = ((uint32_t)L->rp[0] << 8) | (uint32_t)L->rp[1];
    uint32_t v = raw >> ((2u - nb) << 3);
    L->st = (st << sh) | v;
    L->rp += nb;
    uint32_t w = (uint32_t)L->ep[0] | ((uint32_t)L->ep[1] << 8)
               | ((uint32_t)L->ep[2] << 16) | ((uint32_t)L->ep[3] << 24);
    uint32_t need = (uint32_t)(L->bitcnt < 32u);
    L->bitbuf |= need ? ((uint64_t)w << L->bitcnt) : 0;
    L->ep += need ? 4u : 0u;
    L->bitcnt += need ? 32u : 0u;
    fst2_lane_finish_sym(L, sym);
}

static __attribute__((noinline)) int fst2_step_slow(Fst2Lane *restrict L,
        const uint32_t *restrict fc, const uint8_t *restrict dec, const uint8_t *restrict comp) {
    (void)comp;
    uint32_t ctx = fst2_ctx(L);
    uint32_t slot = L->st & (FST2_TOT - 1u);
    uint32_t sym = dec[(ctx << 13) + slot];
    uint32_t fcu = fc[ctx * FST2_NSYM + sym];
    uint32_t f = fcu & 0xffffu;
    uint32_t cu = fcu >> 16;
    uint32_t st = f * (L->st >> FST2_TBITS) + slot - cu;
#pragma clang loop vectorize(disable) unroll(disable)
    while (st < FST2_RANS_L) {
        if (L->rp >= L->rend) return 1;
        st = (st << 8) | (uint32_t)*L->rp++;
    }
    L->st = st;
    uint32_t si = FST2_SYMINFO[sym];
    uint32_t eb = (si >> 16) & 0xffu;
#pragma clang loop vectorize(disable) unroll(disable)
    while (L->bitcnt < eb) {
        if (L->ep >= L->eend) return 1;
        L->bitbuf |= (uint64_t)(*L->ep++) << L->bitcnt;
        L->bitcnt += 8;
    }
    fst2_lane_finish_sym(L, sym);
    return 0;
}

static inline __attribute__((always_inline)) int fst2_lane_finish(const Fst2Lane *L) {
    return L->st == FST2_RANS_L && L->rp == L->rend && L->ep == L->eend && L->bitbuf == 0;
}

static inline int fst2_lane_init(Fst2Lane *L, const Fst2Chunk *d, const uint8_t *comp, uint8_t *dst, size_t comp_len, size_t dst_len) {
    if (d->n == 0) return 5;
    if (d->out_off > dst_len || (uint64_t)d->n * 2u > dst_len - d->out_off) return 3;
    if (d->stream_off > comp_len || (uint64_t)d->rlen > comp_len - d->stream_off) return 4;
    if (d->extra_off > comp_len || (uint64_t)d->elen > comp_len - d->extra_off) return 4;
    if (d->stdq == 0) return 5;
    uint8_t *op = dst + d->out_off;
    fst2_store16(op, (uint16_t)d->x0);
    L->op = op + 2;
    L->st = d->state;
    L->rp = comp + d->stream_off;
    L->rend = L->rp + d->rlen;
    L->ep = comp + d->extra_off;
    L->eend = L->ep + d->elen;
    L->bitcnt = 0;
    L->bitbuf = 0;
    L->level = d->x0;
    L->prev_abs = 16;
    L->inv_std = 1048576 / (int32_t)d->stdq;
    L->mean = d->mean;
    return 0;
}

int fst2_decode_chunk_c(const uint8_t *restrict comp, size_t comp_len,
                        const uint32_t *restrict fc, size_t fc_len,
                        const uint8_t *restrict dec, size_t dec_len,
                        const Fst2Chunk *restrict chunks, size_t n_chunks,
                        uint8_t *restrict dst, size_t dst_len,
                        uint32_t ci) {
    if (ci >= n_chunks || fc_len < (size_t)FST2_NCTX * FST2_NSYM || dec_len < (size_t)FST2_NCTX * FST2_TOT) return 5;
    const Fst2Chunk *d = &chunks[ci];
    Fst2Lane L;
    int rc = fst2_lane_init(&L, d, comp, dst, comp_len, dst_len);
    if (rc != 0) return rc;
    uint32_t n = d->n;
    if (n <= 1) return 0;
    uint32_t i = 1;
    while (i < n && L.rp + 2 <= L.rend && L.ep + 4 <= L.eend) {
        fst2_step_fast(&L, fc, dec, comp);
        i++;
    }
    while (i < n) {
        rc = fst2_step_slow(&L, fc, dec, comp);
        if (rc != 0) return rc;
        i++;
    }
    return fst2_lane_finish(&L) ? 0 : 2;
}

int fst2_decode_group4_c(const uint8_t *restrict comp, size_t comp_len,
                         const uint32_t *restrict fc, size_t fc_len,
                         const uint8_t *restrict dec, size_t dec_len,
                         const Fst2Chunk *restrict chunks, size_t n_chunks,
                         uint8_t *restrict dst, size_t dst_len,
                         uint32_t ci0, uint32_t ci1, uint32_t ci2, uint32_t ci3) {
    if (ci0 >= n_chunks || ci1 >= n_chunks || ci2 >= n_chunks || ci3 >= n_chunks) return 5;
    if (fc_len < (size_t)FST2_NCTX * FST2_NSYM || dec_len < (size_t)FST2_NCTX * FST2_TOT) return 5;
    const Fst2Chunk *c0 = &chunks[ci0], *c1 = &chunks[ci1], *c2 = &chunks[ci2], *c3 = &chunks[ci3];
    uint32_t n = c0->n;
    if (n <= 1 || c1->n != n || c2->n != n || c3->n != n) return 5;
    Fst2Lane la, lb, lc, ld;
    int rc;
    rc = fst2_lane_init(&la, c0, comp, dst, comp_len, dst_len); if (rc != 0) return rc;
    rc = fst2_lane_init(&lb, c1, comp, dst, comp_len, dst_len); if (rc != 0) return rc;
    rc = fst2_lane_init(&lc, c2, comp, dst, comp_len, dst_len); if (rc != 0) return rc;
    rc = fst2_lane_init(&ld, c3, comp, dst, comp_len, dst_len); if (rc != 0) return rc;
    uint32_t i = 1;
    while (i < n) {
        if (la.rp + 2 <= la.rend && la.ep + 4 <= la.eend
            && lb.rp + 2 <= lb.rend && lb.ep + 4 <= lb.eend
            && lc.rp + 2 <= lc.rend && lc.ep + 4 <= lc.eend
            && ld.rp + 2 <= ld.rend && ld.ep + 4 <= ld.eend) {
            fst2_step_fast(&la, fc, dec, comp);
            fst2_step_fast(&lb, fc, dec, comp);
            fst2_step_fast(&lc, fc, dec, comp);
            fst2_step_fast(&ld, fc, dec, comp);
        } else {
            rc = fst2_step_slow(&la, fc, dec, comp); if (rc != 0) return rc;
            rc = fst2_step_slow(&lb, fc, dec, comp); if (rc != 0) return rc;
            rc = fst2_step_slow(&lc, fc, dec, comp); if (rc != 0) return rc;
            rc = fst2_step_slow(&ld, fc, dec, comp); if (rc != 0) return rc;
        }
        i++;
    }
    if (!fst2_lane_finish(&la) || !fst2_lane_finish(&lb) || !fst2_lane_finish(&lc) || !fst2_lane_finish(&ld)) return 2;
    return 0;
}
