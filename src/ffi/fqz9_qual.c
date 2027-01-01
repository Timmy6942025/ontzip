// FQZ9 neural quality coder: learned embedding-MLP quality model over causal
// features, range-coded with a 65536-total frequency table.  Alphabet-general
// (K symbols, model nout must equal K).  Multi-threaded variant splits reads
// into T balanced groups, each with its own range-coded stream (independent
// feature state per group).  Exported to Blood via FFI.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sched.h>
#include <unistd.h>
#include "rc.h"
#include "model.h"
#include "featstate.h"
#include "featstate_split.h"
#include "fast_split.h"
#include "fqz9_model.h"

#define QTOT (1u << 20)
#define SPLIT_MIN_BASES 4096

static inline uint32_t base_code(uint8_t c) { return c == 'A' ? 0 : c == 'C' ? 1 : c == 'G' ? 2 : 3; }

// exp(-d/256)*65536+0.5 is 0 for all d >= 3017, so the table only needs 3017
// entries; storing w-1 in uint16 keeps w=65536 for d=0 and w=1 for d>=3017.
#define EXP_TABLE_N 3017
static void build_exp_table(uint16_t *t) {
    for (int d = 0; d < EXP_TABLE_N; d++) {
        double v = exp(-(double)d / 256.0) * 65536.0;
        uint32_t w = (uint32_t)(v + 0.5);
        if (w < 1) w = 1;
        t[d] = (uint16_t)(w - 1);
    }
}

static void logits_to_freq(const float *logits, int n, const uint16_t *exp_table, uint32_t *freq, uint32_t *cum) {
    float mx = logits[0];
#ifdef __ARM_NEON
    if (n >= 8) {
        float32x4_t vm = vld1q_f32(logits);
        for (int k = 4; k + 4 <= n; k += 4) vm = vmaxq_f32(vm, vld1q_f32(logits + k));
        mx = vmaxvq_f32(vm);
        for (int k = n - (n & 3); k < n; k++) if (logits[k] > mx) mx = logits[k];
    } else {
        for (int k = 1; k < n; k++) if (logits[k] > mx) mx = logits[k];
    }
#else
    for (int k = 1; k < n; k++) if (logits[k] > mx) mx = logits[k];
#endif
    uint32_t w[256];
    int32_t di[256];
#ifdef __ARM_NEON
    float32x4_t vmx = vdupq_n_f32(mx);
    float32x4_t v256 = vdupq_n_f32(256.0f);
    int32x4_t vzero = vdupq_n_s32(0), vmax = vdupq_n_s32(EXP_TABLE_N - 1);
    int k = 0;
    for (; k + 4 <= n; k += 4) {
        float32x4_t l = vld1q_f32(logits + k);
        float32x4_t d = vmulq_f32(vsubq_f32(vmx, l), v256);
        int32x4_t i = vcvtq_s32_f32(d);
        i = vminq_s32(vmaxq_s32(i, vzero), vmax);
        vst1q_s32(di + k, i);
    }
    for (; k < n; k++) {
        float d = (mx - logits[k]) * 256.0f;
        int v = (int)d; if (v < 0) v = 0; if (v > EXP_TABLE_N - 1) v = EXP_TABLE_N - 1;
        di[k] = v;
    }
#else
    for (int k = 0; k < n; k++) {
        float d = (mx - logits[k]) * 256.0f;
        int v = (int)d; if (v < 0) v = 0; if (v > EXP_TABLE_N - 1) v = EXP_TABLE_N - 1;
        di[k] = v;
    }
#endif
    uint64_t W0 = 0, W1 = 0, W2 = 0, W3 = 0;
    int j = 0;
    for (; j + 4 <= n; j += 4) {
        uint32_t w0 = (uint32_t)exp_table[di[j]] + 1;
        uint32_t w1 = (uint32_t)exp_table[di[j + 1]] + 1;
        uint32_t w2 = (uint32_t)exp_table[di[j + 2]] + 1;
        uint32_t w3 = (uint32_t)exp_table[di[j + 3]] + 1;
        w[j] = w0; w[j + 1] = w1; w[j + 2] = w2; w[j + 3] = w3;
        W0 += w0; W1 += w1; W2 += w2; W3 += w3;
    }
    for (; j < n; j++) { w[j] = (uint32_t)exp_table[di[j]] + 1; W0 += w[j]; }
    uint64_t W = (W0 + W1) + (W2 + W3);
    uint64_t invW = (1ULL << 52) / W;
    uint32_t sum = 0; int kmax = 0; uint32_t fmax = 0;
    j = 0;
    for (; j + 4 <= n; j += 4) {
        uint32_t f0 = (uint32_t)(((uint64_t)w[j] * invW) >> 32); if (f0 < 1) f0 = 1;
        uint32_t f1 = (uint32_t)(((uint64_t)w[j + 1] * invW) >> 32); if (f1 < 1) f1 = 1;
        uint32_t f2 = (uint32_t)(((uint64_t)w[j + 2] * invW) >> 32); if (f2 < 1) f2 = 1;
        uint32_t f3 = (uint32_t)(((uint64_t)w[j + 3] * invW) >> 32); if (f3 < 1) f3 = 1;
        freq[j] = f0; freq[j + 1] = f1; freq[j + 2] = f2; freq[j + 3] = f3;
        uint32_t a = f0 + f1, b = f2 + f3;
        uint32_t s1 = sum + f0, s2 = sum + a, s3 = s2 + f2;
        cum[j] = sum; cum[j + 1] = s1; cum[j + 2] = s2; cum[j + 3] = s3;
        sum = s2 + b;
        uint32_t m0 = f0; int k0 = j;
        if (f1 > m0) { m0 = f1; k0 = j + 1; }
        if (f2 > m0) { m0 = f2; k0 = j + 2; }
        if (f3 > m0) { m0 = f3; k0 = j + 3; }
        if (m0 > fmax) { fmax = m0; kmax = k0; }
    }
    for (; j < n; j++) {
        uint32_t f = (uint32_t)(((uint64_t)w[j] * invW) >> 32);
        if (f < 1) f = 1;
        freq[j] = f; cum[j] = sum; sum += f;
        if (f > fmax) { fmax = f; kmax = j; }
    }
    if (sum < QTOT) {
        uint32_t delta = QTOT - sum;
        freq[kmax] += delta;
        for (int k = kmax + 1; k < n; k++) cum[k] += delta;
    } else if (sum > QTOT) {
        uint32_t excess = sum - QTOT;
        if (freq[kmax] > excess + 1) {
            freq[kmax] -= excess;
            for (int k = kmax + 1; k < n; k++) cum[k] -= excess;
        } else {
            for (int k = 0; k < n && excess > 0; k++) {
                if (k != kmax && freq[k] > 1) {
                    uint32_t d = freq[k] - 1; if (d > excess) d = excess;
                    freq[k] -= d; excess -= d;
                }
            }
            uint32_t c = 0;
            for (int k = 0; k < n; k++) { cum[k] = c; c += freq[k]; }
        }
    }
}

typedef struct {
    uint16_t exp_table[EXP_TABLE_N];
    int8_t *scratch;
    float logits[256];
    uint32_t freq[256], cum[256];
} QCtx;

static int qctx_init(QCtx *q, const Model *m) {
    build_exp_table(q->exp_table);
    q->scratch = (int8_t*)malloc((size_t)m->scratch_size);
    return q->scratch != NULL;
}
static void qctx_free(QCtx *q) { free(q->scratch); }

static int model_alphabet(const Model *m, uint8_t *alphabet, uint8_t *qmap) {
    if (!m->has_alphabet) return 0;
    int K = m->nout;
    memset(qmap, 255, 256);
    for (int i = 0; i < K; i++) { alphabet[i] = m->alphabet[i]; qmap[m->alphabet[i]] = (uint8_t)i; }
    return K;
}

int64_t fqz9_model_nout(const uint8_t *model_buf, size_t model_len) {
    Model m;
    if (!model_load_buf(&m, model_buf, model_len)) return -1;
    int64_t nout = (int64_t)m.nout;
    model_free(&m);
    return nout;
}

int64_t fqz9_default_model_len(void) {
    return (int64_t)sizeof(fqz9_default_model_data);
}

int64_t fqz9_default_model_copy(uint8_t *dst, size_t cap) {
    size_t n = sizeof(fqz9_default_model_data);
    if (!dst || cap < n) return -1;
    memcpy(dst, fqz9_default_model_data, n);
    return (int64_t)n;
}

// ---------------- stream partition policy ----------------
// T <= 16 keeps the canonical contiguous balanced split (byte-identical to
// pre-SME archives).  T > 16 (new FQZ10 stream counts) uses deterministic LPT
// read assignment so all 16 SME lanes stay balanced; it depends only on lens[]
// so encoder and decoder reproduce it.
#define SME_MIN_BASES 262144
#define SME_MIN_READS 64
#define SME_MIN_STREAMS 64
#define SME_MAX_WORKERS 12
#define SME_MAX_STREAMS 255

typedef struct { uint64_t len; uint32_t idx; } LenIdx;
static int lenidx_cmp(const void *pa, const void *pb) {
    const LenIdx *a = (const LenIdx *)pa, *b = (const LenIdx *)pb;
    if (a->len != b->len) return a->len < b->len ? 1 : -1;
    return a->idx < b->idx ? -1 : (a->idx > b->idx ? 1 : 0);
}
static int u32idx_cmp(const void *pa, const void *pb) {
    uint32_t a = *(const uint32_t *)pa, b = *(const uint32_t *)pb;
    return a < b ? -1 : (a > b ? 1 : 0);
}
static int lpt_assign(const uint64_t *lens, uint64_t n, int T, uint32_t **sreads_out, uint32_t **soff_out) {
    if (n == 0 || T < 1) return 0;
    LenIdx *li = (LenIdx *)malloc(sizeof(LenIdx) * (size_t)n);
    uint64_t *tot = (uint64_t *)calloc((size_t)T, 8);
    uint32_t *cnt = (uint32_t *)calloc((size_t)T, 4);
    uint32_t *stream_of = (uint32_t *)malloc(4 * (size_t)n);
    uint32_t *soff = (uint32_t *)malloc(4 * ((size_t)T + 1));
    uint32_t *sreads = (uint32_t *)malloc(4 * (size_t)n);
    uint32_t *cur = (uint32_t *)malloc(4 * (size_t)T);
    if (!li || !tot || !cnt || !stream_of || !soff || !sreads || !cur) {
        free(li); free(tot); free(cnt); free(stream_of); free(soff); free(sreads); free(cur);
        return 0;
    }
    for (uint64_t i = 0; i < n; i++) { li[i].len = lens[i]; li[i].idx = (uint32_t)i; }
    qsort(li, (size_t)n, sizeof(LenIdx), lenidx_cmp);
    for (uint64_t i = 0; i < n; i++) {
        int best = 0;
        for (int t = 1; t < T; t++) if (tot[t] < tot[best]) best = t;
        stream_of[li[i].idx] = (uint32_t)best;
        tot[best] += li[i].len;
        cnt[best]++;
    }
    uint32_t acc = 0;
    for (int t = 0; t < T; t++) { soff[t] = acc; acc += cnt[t]; }
    soff[T] = acc;
    memcpy(cur, soff, 4 * (size_t)T);
    for (uint64_t i = 0; i < n; i++) sreads[cur[stream_of[i]]++] = (uint32_t)i;
    for (int t = 0; t < T; t++) {
        uint32_t a = soff[t], b = soff[t + 1];
        if (b - a > 1) qsort(sreads + a, b - a, 4, u32idx_cmp);
    }
    free(cur); free(stream_of); free(tot); free(cnt); free(li);
    *sreads_out = sreads; *soff_out = soff;
    return 1;
}

// ---------------- CPU feature gate ----------------
#if defined(__APPLE__)
#include <sys/sysctl.h>
#elif defined(__linux__)
#include <sys/auxv.h>
#ifndef HWCAP2_SME
#define HWCAP2_SME (1UL << 23)
#endif
#endif
#if defined(__aarch64__)
#include <arm_sme.h>
#endif

static int fqz_sme_cpu(void) {
    static int cached = -1;
    if (cached >= 0) return cached;
    int v = 0;
#if defined(__aarch64__) && defined(__APPLE__)
    int val = 0; size_t len = sizeof(val);
    if (sysctlbyname("hw.optional.arm.FEAT_SME", &val, &len, NULL, 0) == 0 && val != 0) v = 1;
#elif defined(__aarch64__) && defined(__linux__)
    unsigned long hw = getauxval(AT_HWCAP2);
    if (hw & HWCAP2_SME) v = 1;
#endif
    cached = v;
    return v;
}

static int sme_env_disabled(void) {
    const char *e = getenv("ONTZIP_SME");
    return e && e[0] == '0' && e[1] == '\0';
}
static int sme_runtime_ok(void) {
    if (sme_env_disabled()) return 0;
    return fqz_sme_cpu();
}
// Test/experiment hook: ONTZIP_SME_T forces a stream count for the SME path.
static int sme_force_t(void) {
    const char *e = getenv("ONTZIP_SME_T");
    if (!e || !e[0]) return 0;
    int t = atoi(e);
    if (t < 16 || t > SME_MAX_STREAMS) return 0;
    return t;
}
static int sme_model_ok(const Model *m) {
    if (m->nlayers != 2) return 0;
    if (m->H[0] != 192 || m->H[1] != 192) return 0;
    if (m->Hpad[0] != 192 || m->Hpad[1] != 192) return 0;
    if (m->nout < 1 || m->nout > 96) return 0;
    if (m->Dpad < 4 || m->Dpad > 640 || (m->Dpad % 4) != 0) return 0;
    return 1;
}

// ---------------- SME batch-16 MLP kernels ----------------
#if defined(__aarch64__)
static int8_t *sme_repack_rows(const int8_t *W, int H, int Hpad, int K) {
    int R = Hpad / 16, KB = K / 4;
    int8_t *out = (int8_t *)calloc((size_t)R * KB * 64, 1);
    if (!out) return NULL;
    for (int rb = 0; rb < R; rb++) {
        for (int kb = 0; kb < KB; kb++) {
            int8_t *dst = out + ((size_t)rb * KB + kb) * 64;
            for (int i = 0; i < 16; i++) {
                int row = rb * 16 + i;
                if (row < H) memcpy(dst + i * 4, W + (size_t)row * K + kb * 4, 4);
            }
        }
    }
    return out;
}

__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_gemm_relu_fqz(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                              const float *sW, const float *b, const float *inv_h, int8_t *out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8(), pg32 = svptrue_b32(), pg16 = svptrue_pat_b8(SV_VL16);
    int R = (H + 15) / 16, KB = K / 4;
    svfloat32_t zero = svdup_f32(0.0f);
    svint32_t v127 = svdup_s32(127);
    for (int rb4 = 0; rb4 < R; rb4 += 4) {
        svzero_za();
        int nrb = (R - rb4 < 4) ? (R - rb4) : 4;
        if (nrb == 4) {
            const int8_t *p0 = Wp + (size_t)(rb4 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb4 + 1) * KB * 64;
            const int8_t *p2 = Wp + (size_t)(rb4 + 2) * KB * 64;
            const int8_t *p3 = Wp + (size_t)(rb4 + 3) * KB * 64;
            const int8_t *pb = B;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, pb); pb += 64;
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t a2 = svld1_s8(pg8, p2); p2 += 64;
                svint8_t a3 = svld1_s8(pg8, p3); p3 += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bv);
                svmopa_za32_s8_m(1, pg8, pg8, a1, bv);
                svmopa_za32_s8_m(2, pg8, pg8, a2, bv);
                svmopa_za32_s8_m(3, pg8, pg8, a3, bv);
            }
        } else {
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, B + (size_t)kb * 64);
                for (int t = 0; t < nrb; t++) {
                    svint8_t av = svld1_s8(pg8, Wp + ((size_t)(rb4 + t) * KB + kb) * 64);
                    switch (t) {
                        case 0: svmopa_za32_s8_m(0, pg8, pg8, av, bv); break;
                        case 1: svmopa_za32_s8_m(1, pg8, pg8, av, bv); break;
                        case 2: svmopa_za32_s8_m(2, pg8, pg8, av, bv); break;
                        default: svmopa_za32_s8_m(3, pg8, pg8, av, bv); break;
                    }
                }
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb4 + t) * 16;
            if (row0 >= H) break;
            svfloat32_t sw = svld1_f32(pg32, sW + row0);
            svfloat32_t bb = svld1_f32(pg32, b + row0);
            svfloat32_t iv = svld1_f32(pg32, inv_h + row0);
            for (int c = 0; c < C; c++) {
                svint32_t acc;
                switch (t) {
                    case 0: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, c); break;
                    case 1: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, c); break;
                    case 2: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, c); break;
                    default: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, c); break;
                }
                svfloat32_t f = svcvt_f32_s32_x(pg32, acc);
                svfloat32_t z = svadd_f32_x(pg32, svmul_f32_x(pg32, f, sw), bb);
                z = svmax_f32_x(pg32, z, zero);
                svfloat32_t q = svmul_f32_x(pg32, z, iv);
                svint32_t qi = svcvt_s32_f32_x(pg32, svrintn_f32_x(pg32, q));
                qi = svmin_s32_x(pg32, qi, v127);
                svint16_t h16 = svqxtnb_s32(qi);
                svint8_t h8 = svqxtnb_s16(h16);
                h8 = svuzp1_s8(h8, h8);
                h8 = svuzp1_s8(h8, h8);
                svst1_s8(pg16, out + (size_t)c * out_stride + row0, h8);
            }
        }
    }
}

__attribute__((target("sme"))) __arm_new("za") __attribute__((noinline))
static void sme_gemm_out_fqz(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                             const float *sW, const float *b, float *out, int out_stride) __arm_streaming {
    svbool_t pg8 = svptrue_b8(), pg32 = svptrue_b32();
    int R = (H + 15) / 16, KB = K / 4;
    for (int rb4 = 0; rb4 < R; rb4 += 4) {
        svzero_za();
        int nrb = (R - rb4 < 4) ? (R - rb4) : 4;
        if (nrb == 4) {
            const int8_t *p0 = Wp + (size_t)(rb4 + 0) * KB * 64;
            const int8_t *p1 = Wp + (size_t)(rb4 + 1) * KB * 64;
            const int8_t *p2 = Wp + (size_t)(rb4 + 2) * KB * 64;
            const int8_t *p3 = Wp + (size_t)(rb4 + 3) * KB * 64;
            const int8_t *pb = B;
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, pb); pb += 64;
                svint8_t a0 = svld1_s8(pg8, p0); p0 += 64;
                svint8_t a1 = svld1_s8(pg8, p1); p1 += 64;
                svint8_t a2 = svld1_s8(pg8, p2); p2 += 64;
                svint8_t a3 = svld1_s8(pg8, p3); p3 += 64;
                svmopa_za32_s8_m(0, pg8, pg8, a0, bv);
                svmopa_za32_s8_m(1, pg8, pg8, a1, bv);
                svmopa_za32_s8_m(2, pg8, pg8, a2, bv);
                svmopa_za32_s8_m(3, pg8, pg8, a3, bv);
            }
        } else {
            for (int kb = 0; kb < KB; kb++) {
                svint8_t bv = svld1_s8(pg8, B + (size_t)kb * 64);
                for (int t = 0; t < nrb; t++) {
                    svint8_t av = svld1_s8(pg8, Wp + ((size_t)(rb4 + t) * KB + kb) * 64);
                    switch (t) {
                        case 0: svmopa_za32_s8_m(0, pg8, pg8, av, bv); break;
                        case 1: svmopa_za32_s8_m(1, pg8, pg8, av, bv); break;
                        case 2: svmopa_za32_s8_m(2, pg8, pg8, av, bv); break;
                        default: svmopa_za32_s8_m(3, pg8, pg8, av, bv); break;
                    }
                }
            }
        }
        for (int t = 0; t < nrb; t++) {
            int row0 = (rb4 + t) * 16;
            if (row0 >= H) break;
            svfloat32_t sw = svld1_f32(pg32, sW + row0);
            svfloat32_t bb = svld1_f32(pg32, b + row0);
            for (int c = 0; c < C; c++) {
                svint32_t acc;
                switch (t) {
                    case 0: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 0, c); break;
                    case 1: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 1, c); break;
                    case 2: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 2, c); break;
                    default: acc = svread_ver_za32_s32_m(svdup_s32(0), pg32, 3, c); break;
                }
                svfloat32_t f = svcvt_f32_s32_x(pg32, acc);
                svfloat32_t z = svadd_f32_x(pg32, svmul_f32_x(pg32, f, sw), bb);
                // out_rows8_192 uses fmaf only for the tail row 88 (K=89 models):
                // lane 8 of the row-80 block.  Reproduce that fused FMA exactly.
                if (row0 == 80) {
                    svbool_t p8 = svcmpeq_s32(pg32, svindex_s32(0, 1), svdup_s32(8));
                    svfloat32_t zf = svmad_f32_x(pg32, f, sw, bb);
                    z = svsel_f32(p8, zf, z);
                }
                svst1_f32(pg32, out + (size_t)c * out_stride + row0, z);
            }
        }
    }
}
__attribute__((target("sme"))) __attribute__((noinline))
static void sme_gemm_relu_call(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                               const float *sW, const float *b, const float *inv_h, int8_t *out, int out_stride) {
    sme_gemm_relu_fqz(Wp, B, H, K, C, sW, b, inv_h, out, out_stride);
}
__attribute__((target("sme"))) __attribute__((noinline))
static void sme_gemm_out_call(const int8_t *Wp, const int8_t *B, int H, int K, int C,
                              const float *sW, const float *b, float *out, int out_stride) {
    sme_gemm_out_fqz(Wp, B, H, K, C, sW, b, out, out_stride);
}
#endif

typedef struct {
    const Model *m;
    int8_t *W0p, *W1p, *Woutp;
    float *sWout, *bout;
    int8_t *B, *h1, *h2;
    float *logits;
    int ok;
} SmePack;

static void sme_pack_free(SmePack *p) {
    free(p->W0p); free(p->W1p); free(p->Woutp); free(p->sWout); free(p->bout);
    free(p->B); free(p->h1); free(p->h2); free(p->logits);
    memset(p, 0, sizeof(*p));
}

static int sme_pack_init(SmePack *p, const Model *m) {
    memset(p, 0, sizeof(*p));
    p->m = m;
#if defined(__aarch64__)
    if (!sme_model_ok(m)) return 0;
    int wout_rows = (m->nout + 15) & ~15;
    p->W0p = sme_repack_rows(m->W[0], m->H[0], m->Hpad[0], m->Dpad);
    p->W1p = sme_repack_rows(m->W[1], m->H[1], m->Hpad[1], m->Hpad[0]);
    int8_t *Wout_pad = (int8_t *)calloc((size_t)wout_rows * m->Hpad[1], 1);
    if (Wout_pad) {
        for (int r = 0; r < m->nout; r++) memcpy(Wout_pad + (size_t)r * m->Hpad[1], m->Wout + (size_t)r * m->Hpad[1], m->Hpad[1]);
        p->Woutp = sme_repack_rows(Wout_pad, m->nout, wout_rows, m->Hpad[1]);
    }
    free(Wout_pad);
    p->sWout = (float *)calloc((size_t)wout_rows, 4);
    p->bout = (float *)calloc((size_t)wout_rows, 4);
    if (!p->W0p || !p->W1p || !p->Woutp || !p->sWout || !p->bout) { sme_pack_free(p); return 0; }
    memcpy(p->sWout, m->s_Wout, 4 * (size_t)m->nout);
    memcpy(p->bout, m->bout, 4 * (size_t)m->nout);
    p->B = (int8_t *)aligned_alloc(64, ((size_t)(m->Dpad / 4) * 64 + 63) & ~(size_t)63);
    p->h1 = (int8_t *)aligned_alloc(64, 16 * (size_t)m->Hpad[0]);
    p->h2 = (int8_t *)aligned_alloc(64, 16 * (size_t)m->Hpad[1]);
    p->logits = (float *)aligned_alloc(64, 16 * 96 * sizeof(float));
    if (!p->B || !p->h1 || !p->h2 || !p->logits) { sme_pack_free(p); return 0; }
    memset(p->B, 0, (size_t)(m->Dpad / 4) * 64);
    p->ok = 1;
    return 1;
#else
    (void)m;
    return 0;
#endif
}

static void sme_forward(SmePack *p, const int8_t *x16, int xstride, int C) {
#if defined(__aarch64__)
    const Model *m = p->m;
    int K0 = m->Dpad, KB0 = K0 / 4;
    for (int kb = 0; kb < KB0; kb++) {
        int8_t *d = p->B + (size_t)kb * 64;
        for (int c = 0; c < C; c++) memcpy(d + c * 4, x16 + (size_t)c * xstride + kb * 4, 4);
    }
    sme_gemm_relu_call(p->W0p, p->B, m->H[0], K0, C, m->sW[0], m->b[0], m->inv_h[0], p->h1, m->Hpad[0]);
    int K1 = m->Hpad[0], KB1 = K1 / 4;
    for (int kb = 0; kb < KB1; kb++) {
        int8_t *d = p->B + (size_t)kb * 64;
        for (int c = 0; c < C; c++) memcpy(d + c * 4, p->h1 + (size_t)c * m->Hpad[0] + kb * 4, 4);
    }
    sme_gemm_relu_call(p->W1p, p->B, m->H[1], K1, C, m->sW[1], m->b[1], m->inv_h[1], p->h2, m->Hpad[1]);
    int K2 = m->Hpad[1], KB2 = K2 / 4;
    for (int kb = 0; kb < KB2; kb++) {
        int8_t *d = p->B + (size_t)kb * 64;
        for (int c = 0; c < C; c++) memcpy(d + c * 4, p->h2 + (size_t)c * m->Hpad[1] + kb * 4, 4);
    }
    sme_gemm_out_call(p->Woutp, p->B, m->nout, K2, C, p->sWout, p->bout, p->logits, 96);
#else
    (void)p; (void)x16; (void)xstride; (void)C;
#endif
}

// ---------------- SME batch encode/decode across streams ----------------
typedef struct {
    SeqState ss;
    QualState qs;
    uint16_t fv[FS_NFEAT];
    uint8_t *sbuf;
    int sbuf_cap;
    const uint32_t *reads;
    uint32_t nreads, ri;
    uint32_t r, r1;
    uint64_t boff;
    const uint8_t *qsrc;
    uint8_t *qdst;
    int64_t global_last88;
    int L, t;
    int active, finished;
    RangeEnc enc;
    RangeDec dec;
} SmeLane;

typedef struct {
    const uint8_t *seqs, *quals, *raw;
    const uint64_t *seq_off, *qual_off;
    const uint64_t *roff;
    int use_off;
    const uint64_t *lens;
    const uint32_t *chs;
    uint8_t *out;
    const Model *m;
    const uint8_t *qmap, *alphabet;
    const uint16_t *exp_table;
    const size_t *bounds;
    const uint64_t *baseoffs;
    const uint32_t *sreads;
    const uint32_t *soff;
    int encode;
    int T;
    uint8_t **enc_streams;
    size_t *enc_lens;
    const uint8_t *const *dec_streams;
    const size_t *dec_lens;
} SmeBatchCtx;

typedef struct {
    const SmeBatchCtx *c;
    int t0, C;
    int rc;
} SmeBatchArg;

static int sme_lane_load(SmeLane *ln, const SmeBatchCtx *c) {
    const Model *m = c->m;
    for (;;) {
        uint32_t r;
        if (ln->reads) {
            if (ln->ri >= ln->nreads) { ln->active = 0; ln->finished = 1; return 0; }
            r = ln->reads[ln->ri];
        } else {
            if (ln->r >= ln->r1) { ln->active = 0; ln->finished = 1; return 0; }
            r = ln->r;
        }
        int L = (int)c->lens[r];
        if (L <= 0) { if (ln->reads) ln->ri++; else ln->r++; continue; }
        if (L + 64 > ln->sbuf_cap) {
            int nc = L + 1024;
            uint8_t *ns = (uint8_t *)realloc(ln->sbuf, (size_t)nc);
            if (!ns) return -1;
            ln->sbuf = ns; ln->sbuf_cap = nc;
        }
        const uint8_t *seqp = c->use_off ? c->raw + c->seq_off[r] : c->seqs + c->roff[r];
        const uint8_t *qsrc = NULL;
        uint8_t *qdst = NULL;
        if (c->use_off) {
            if (c->encode) qsrc = c->raw + c->qual_off[r];
            else qdst = c->out + c->qual_off[r];
        } else {
            if (c->encode) qsrc = c->quals + c->roff[r];
            else qdst = c->out + c->roff[r];
        }
        memset(ln->sbuf, 4, 16);
        for (int i = 0; i < L; i++) ln->sbuf[16 + i] = (uint8_t)base_code(seqp[i]);
        memset(ln->sbuf + 16 + L, 4, 16);
        int l88 = (ln->global_last88 < 0) ? 1000000 : (int)(ln->boff - (uint64_t)ln->global_last88);
        seq_init(&ln->ss, ln->sbuf + 16, L, (int)c->chs[r], m->gmean5, m->gmean7, m->nout);
        qual_init(&ln->qs, ln->sbuf + 16, L, m->nout, -l88, m->gmean5, m->gmean7);
        ln->L = L; ln->t = 0; ln->qsrc = qsrc; ln->qdst = qdst;
        if (!ln->reads) ln->r = r;
        ln->active = 1;
        return 1;
    }
}

static void *sme_batch_worker(void *argp) {
    SmeBatchArg *a = (SmeBatchArg *)argp;
    const SmeBatchCtx *c = a->c;
    const Model *m = c->m;
    int C = a->C;
    SmeLane *lanes = (SmeLane *)calloc((size_t)C, sizeof(SmeLane));
    if (!lanes) { a->rc = -1; return NULL; }
    SmePack pack;
    if (!sme_pack_init(&pack, m)) {
        free(lanes);
        a->rc = -1;
        return NULL;
    }
    for (int k = 0; k < C; k++) {
        SmeLane *ln = &lanes[k];
        int sidx = a->t0 + k;
        if (c->sreads) {
            ln->reads = c->sreads + c->soff[sidx];
            ln->nreads = c->soff[sidx + 1] - c->soff[sidx];
            ln->ri = 0; ln->r = 0; ln->r1 = 0; ln->boff = 0;
        } else {
            ln->reads = NULL;
            ln->r = (uint32_t)c->bounds[sidx];
            ln->r1 = (uint32_t)c->bounds[sidx + 1];
            ln->boff = c->baseoffs[sidx];
        }
        ln->global_last88 = -1000000;
        if (c->encode) rc_enc_init(&ln->enc, 1 << 16);
        else rc_dec_init(&ln->dec, c->dec_streams[sidx], c->dec_lens[sidx]);
    }
    int8_t *x16 = (int8_t *)calloc((size_t)C * 640, 1);
    if (!x16) {
        for (int k = 0; k < C; k++) { if (c->encode) free(lanes[k].enc.out); free(lanes[k].sbuf); }
        sme_pack_free(&pack); free(lanes);
        a->rc = -1;
        return NULL;
    }
    uint32_t freq[256], cum[256];
    int rc = 0;
    for (;;) {
        int any = 0;
        for (int k = 0; k < C; k++) {
            SmeLane *ln = &lanes[k];
            if (!ln->active && !ln->finished) {
                int lr = sme_lane_load(ln, c);
                if (lr < 0) { rc = -1; goto done; }
            }
            if (ln->active) any = 1;
        }
        if (!any) break;
        for (int k = 0; k < C; k++) {
            SmeLane *ln = &lanes[k];
            if (!ln->active) continue;
            int mpt = -1;
            seq_compute(&ln->ss, ln->fv, &mpt);
            qual_compute(&ln->qs, ln->fv, mpt);
            build_x(m, ln->fv, x16 + (size_t)k * 640);
        }
        sme_forward(&pack, x16, 640, C);
        for (int k = 0; k < C; k++) {
            SmeLane *ln = &lanes[k];
            if (!ln->active) continue;
            logits_to_freq(pack.logits + (size_t)k * 96, m->nout, c->exp_table, freq, cum);
            uint32_t y;
            if (c->encode) {
                int yy = (int)c->qmap[ln->qsrc[ln->t]];
                if (yy < 0 || yy > 255) { rc = -7; goto done; }
                y = (uint32_t)yy;
                rc_encode_freq_20(&ln->enc, cum[y], freq[y]);
            } else {
                y = rc_decode_freq_20(&ln->dec, cum, freq, m->nout);
                ln->qdst[ln->t] = c->alphabet[y];
            }
            seq_update(&ln->ss);
            qual_update(&ln->qs, (uint8_t)y);
            ln->t++;
            if (ln->t >= ln->L) {
                if (ln->qs.last88 >= 0) ln->global_last88 = (int64_t)(ln->boff + (uint64_t)ln->qs.last88);
                ln->boff += (uint64_t)ln->L;
                if (ln->reads) ln->ri++; else ln->r++;
                ln->active = 0;
            }
        }
    }
done:
    for (int k = 0; k < C; k++) {
        SmeLane *ln = &lanes[k];
        int sidx = a->t0 + k;
        if (c->encode) {
            if (rc == 0) {
                rc_enc_finish(&ln->enc);
                c->enc_streams[sidx] = ln->enc.out;
                c->enc_lens[sidx] = ln->enc.len;
            } else {
                free(ln->enc.out);
            }
        } else if (ln->dec.over != 0) {
            rc = -6;
        }
        free(ln->sbuf);
    }
    free(x16);
    sme_pack_free(&pack);
    free(lanes);
    a->rc = rc;
    return NULL;
}

static int sme_run_batch(const SmeBatchCtx *c, int T) {
    int ngroups = (T + 15) / 16;
    if (ngroups > 16) return -1;
    SmeBatchArg args[16];
    pthread_t th[16];
    int made[16];
    for (int g = 0; g < ngroups; g++) {
        args[g].c = c;
        args[g].t0 = g * 16;
        int rem = T - g * 16;
        args[g].C = rem < 16 ? rem : 16;
        args[g].rc = -99;
        made[g] = 0;
    }
    if (ngroups == 1) {
        sme_batch_worker(&args[0]);
    } else {
        for (int g = 0; g < ngroups; g++) {
            if (pthread_create(&th[g], NULL, sme_batch_worker, &args[g]) == 0) made[g] = 1;
            else sme_batch_worker(&args[g]);
        }
        for (int g = 0; g < ngroups; g++) if (made[g]) pthread_join(th[g], NULL);
    }
    int rc = 0;
    for (int g = 0; g < ngroups; g++) if (args[g].rc != 0) { rc = args[g].rc; break; }
    return rc;
}

// Encode reads [r0, r1) starting at base offset base_off into a fresh range stream.
// With use_off, seq/qual bytes are read from raw at seq_off[r]/qual_off[r]; otherwise
// from contiguous seqs/quals at base_off. On success returns 0 and stores the malloc'd
// stream in *out_ptr / *out_len (caller frees).
static int encode_range(const uint8_t *seqs, const uint8_t *quals, const uint8_t *raw,
                        const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                        const uint64_t *lens, const uint32_t *chs,
                        size_t r0, size_t r1, uint64_t base_off, const Model *model, const uint8_t *qmap,
                        uint8_t **out_ptr, size_t *out_len) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -4;
    RangeEnc e; rc_enc_init(&e, 1 << 20);
    FeatState st;
    int64_t global_last88 = -1000000;
    uint16_t fv[NFEAT];
    uint8_t *sbuf = NULL; int sbuf_cap = 0;
    int K = model->nout;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        if (L > sbuf_cap) { sbuf_cap = L; sbuf = (uint8_t*)realloc(sbuf, (size_t)L); }
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + base_off;
        const uint8_t *qual = use_off ? raw + qual_off[r] : quals + base_off;
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = (int)chs[r];
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88, K);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, qc.logits, qc.scratch);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            int y = qmap[qual[t]];
            rc_encode_freq_20(&e, qc.cum[y], qc.freq[y]);
            fs_update(&st, (uint8_t)y);
        }
        if (st.last88 >= 0) global_last88 = base_off + st.last88;
        base_off += L;
    }
    rc_enc_finish(&e);
    free(sbuf);
    qctx_free(&qc);
    *out_ptr = e.out;
    *out_len = e.len;
    return 0;
}

static int decode_range(const uint8_t *seqs, const uint8_t *raw,
                        const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                        const uint64_t *lens, const uint32_t *chs,
                        size_t r0, size_t r1, const uint32_t *reads, uint32_t nreads,
                        const uint64_t *roff, uint64_t base_off, const Model *model, const uint8_t *alphabet,
                        const uint8_t *stream, size_t stream_len, uint8_t *out) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -5;
    RangeDec d; rc_dec_init(&d, stream, stream_len);
    FeatState st;
    int64_t global_last88 = -1000000;
    uint16_t fv[NFEAT];
    uint8_t *sbuf = NULL; int sbuf_cap = 0;
    int K = model->nout;
    size_t count = reads ? (size_t)nreads : (r1 - r0);
    for (size_t k = 0; k < count; k++) {
        size_t r = reads ? (size_t)reads[k] : (r0 + k);
        int L = (int)lens[r];
        if (L > sbuf_cap) { sbuf_cap = L; sbuf = (uint8_t*)realloc(sbuf, (size_t)L); }
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + (roff ? roff[r] : base_off);
        uint8_t *dst = use_off ? out + qual_off[r] : out + (roff ? roff[r] : base_off);
        for (int i = 0; i < L; i++) sbuf[i] = (uint8_t)base_code(seq[i]);
        int ch = (int)chs[r];
        int l88 = (global_last88 < 0) ? 1000000 : (int)(base_off - global_last88);
        fs_init(&st, sbuf, L, ch, model->gmean5, model->gmean7, -l88, K);
        for (int t = 0; t < L; t++) {
            fs_compute(&st, fv);
            model_forward(model, fv, qc.logits, qc.scratch);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            uint32_t y = rc_decode_freq_20(&d, qc.cum, qc.freq, model->nout);
            dst[t] = alphabet[y];
            fs_update(&st, (uint8_t)y);
        }
        if (st.last88 >= 0) global_last88 = base_off + st.last88;
        base_off += L;
    }
    free(sbuf);
    qctx_free(&qc);
    if (d.over != 0) return -6;
    return 0;
}

#if FAST_SPLIT_AVAILABLE
// Split pipeline: a helper thread computes sequence-only features and the
// W0_seq half of layer 0 into a ring; the main thread computes quality
// features, the W0_qual half, layers 1/2, logits_to_freq and the range coder.
// Each stream uses one helper, so T streams use up to 2T worker threads.
#define SPLIT_RING_SIZE 1024

// Enable the two-thread pipeline only when the host has idle cores for it
// (load average + 2T <= online CPUs); otherwise keep the original path so a
// concurrent workload is not starved. ONTZIP_SPLIT=1/0 forces the choice.
static int split_should_use(int T) {
    const char *env = getenv("ONTZIP_SPLIT");
    if (env) {
        if (env[0] == '1') return 1;
        if (env[0] == '0') return 0;
    }
    long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
    if (ncpu < 1) ncpu = 1;
    double load = 0.0;
    if (getloadavg(&load, 1) != 1) load = 0.0;
    return (load + 2.0 * (double)T <= (double)ncpu) ? 1 : 0;
}

typedef struct {
    int32_t acc[192];
    int32_t match_prev_t;
    int32_t pad[15];
} SplitEntry;

typedef struct {
    SplitEntry entries[SPLIT_RING_SIZE];
    _Alignas(64) _Atomic uint32_t head;
    _Alignas(64) _Atomic uint32_t req;
    _Alignas(64) _Atomic uint32_t done;
    _Alignas(64) _Atomic uint32_t stop;
    _Alignas(64) _Atomic int main_waiting;
    _Alignas(64) int8_t res[64];
    pthread_mutex_t mu;
    pthread_cond_t cond_data;
    const Model *model;
    const FastModel *fm;
    const uint8_t *seqs, *raw;
    const uint64_t *seq_off;
    int use_off;
    const uint64_t *lens;
    const uint32_t *chs;
    size_t r0, r1;
    uint64_t base_off;
    uint64_t total_bases;
    int K;
    const int8_t *xq;
    uint8_t *hsbuf;
    int8_t *hxseq;
} SplitRing;

static inline void split_cpu_relax(void) {
#if defined(__aarch64__)
    __asm__ volatile("yield" ::: "memory");
#elif defined(__x86_64__)
    __builtin_ia32_pause();
#else
    __asm__ volatile("" ::: "memory");
#endif
}

// Short spin first (low latency when the peer is running), then sleep on a
// condition variable so a descheduled peer does not cause spin storms.
static void split_main_wait(SplitRing *rg, uint32_t tail, uint32_t *head_cached) {
    for (int i = 0; i < 256; i++) {
        uint32_t h = atomic_load_explicit(&rg->head, memory_order_acquire);
        if (h != tail) { *head_cached = h; return; }
        split_cpu_relax();
    }
    pthread_mutex_lock(&rg->mu);
    atomic_store_explicit(&rg->main_waiting, 1, memory_order_seq_cst);
    for (;;) {
        uint32_t h = atomic_load_explicit(&rg->head, memory_order_acquire);
        if (h != tail) { *head_cached = h; break; }
        pthread_cond_wait(&rg->cond_data, &rg->mu);
    }
    atomic_store_explicit(&rg->main_waiting, 0, memory_order_seq_cst);
    pthread_mutex_unlock(&rg->mu);
}

static void *split_helper(void *arg) {
    SplitRing *rg = (SplitRing *)arg;
    const Model *m = rg->model;
    const FastModel *fm = rg->fm;
    int K = rg->K;
    uint8_t *sbuf = rg->hsbuf;
    int8_t *xseq = rg->hxseq;
    uint16_t fvs[FS_NFEAT];
    uint32_t head = 0;
    uint32_t req_seen = 0;
    uint64_t produced = 0;
    uint64_t total = rg->total_bases;
    uint64_t boff = rg->base_off;
    size_t r = rg->r0;
    int t = 0, L = 0;
    int in_read = 0;
    SeqState ss;
    for (;;) {
        uint32_t rq = atomic_load_explicit(&rg->req, memory_order_acquire);
        if (rq != req_seen) {
            SplitEntry *e = &rg->entries[req_seen & (SPLIT_RING_SIZE - 1)];
            l0_qual_t_tail64_dispatch(fm, rg->xq, e->acc, m->sW[0], m->b[0], m->inv_h[0], rg->res);
            req_seen++;
            atomic_store_explicit(&rg->done, req_seen, memory_order_release);
            continue;
        }
        if (atomic_load_explicit(&rg->stop, memory_order_acquire)) break;
        if (produced < total && head - req_seen < 2) {
            while (!in_read && r < rg->r1) {
                L = (int)rg->lens[r];
                if (L == 0) { r++; continue; }
                const uint8_t *seq = rg->use_off ? rg->raw + rg->seq_off[r] : rg->seqs + boff;
                memset(sbuf, 4, 16); memset(sbuf + 16 + L, 4, 16);
                for (int i = 0; i < L; i++) sbuf[16 + i] = (uint8_t)base_code(seq[i]);
                seq_init(&ss, sbuf + 16, L, (int)rg->chs[r], m->gmean5, m->gmean7, K);
                t = 0; in_read = 1;
            }
            if (!in_read) { produced = total; continue; }
            SplitEntry *e = &rg->entries[head & (SPLIT_RING_SIZE - 1)];
            int mpt = -1;
            seq_compute(&ss, fvs, &mpt);
            build_x_seq(m, fm, fvs, xseq);
            l0_seq_t_dispatch(fm, xseq, e->acc);
            e->match_prev_t = mpt;
            head++;
            atomic_store_explicit(&rg->head, head, memory_order_seq_cst);
            if (atomic_load_explicit(&rg->main_waiting, memory_order_seq_cst)) {
                pthread_mutex_lock(&rg->mu);
                pthread_cond_signal(&rg->cond_data);
                pthread_mutex_unlock(&rg->mu);
            }
            seq_update(&ss);
            produced++;
            t++;
            if (t == L) { boff += (uint64_t)L; r++; in_read = 0; }
            continue;
        }
        split_cpu_relax();
    }
    return NULL;
}

static int encode_range_split(const uint8_t *seqs, const uint8_t *quals, const uint8_t *raw,
                              const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                              const uint64_t *lens, const uint32_t *chs,
                              size_t r0, size_t r1, uint64_t base_off, const Model *model,
                              const FastModel *fm, const uint8_t *qmap,
                              uint8_t **out_ptr, size_t *out_len) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -4;
    int maxL = 0;
    for (size_t r = r0; r < r1; r++) if ((int)lens[r] > maxL) maxL = (int)lens[r];
    uint8_t *hsbuf = (uint8_t*)malloc((size_t)maxL + 32);
    uint8_t *sbuf = (uint8_t*)malloc((size_t)maxL + 32);
    int8_t *hxseq = (int8_t*)calloc((size_t)fm->D_seq_pad, 1);
    int8_t *xqual = (int8_t*)calloc((size_t)fm->D_qual_pad, 1);
    SplitRing *rg = (SplitRing*)calloc(1, sizeof(SplitRing));
    if (!hsbuf || !sbuf || !hxseq || !xqual || !rg) {
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -4;
    }
    pthread_mutex_init(&rg->mu, NULL);
    pthread_cond_init(&rg->cond_data, NULL);
    rg->model = model; rg->fm = fm; rg->seqs = seqs; rg->raw = raw; rg->seq_off = seq_off;
    rg->use_off = use_off; rg->lens = lens; rg->chs = chs; rg->r0 = r0; rg->r1 = r1;
    rg->base_off = base_off; rg->K = model->nout; rg->hsbuf = hsbuf; rg->hxseq = hxseq;
    rg->xq = xqual;
    uint64_t total_bases = 0;
    for (size_t r = r0; r < r1; r++) total_bases += lens[r];
    rg->total_bases = total_bases;
    pthread_t th;
    if (pthread_create(&th, NULL, split_helper, rg) != 0) {
        pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -4;
    }
    RangeEnc e; rc_enc_init(&e, 1 << 20);
    QualState qs;
    int64_t global_last88 = -1000000;
    uint16_t fvq[FS_NFEAT];
    int8_t *h0 = qc.scratch + model->Dpad;
    int8_t *h1 = h0 + model->Hpad[0];
    int K = model->nout;
    uint32_t tail = 0, head_cached = 0, req_cnt = 0;
    uint64_t boff = base_off;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + boff;
        const uint8_t *qual = use_off ? raw + qual_off[r] : quals + boff;
        memset(sbuf, 4, 16); memset(sbuf + 16 + L, 4, 16);
        for (int i = 0; i < L; i++) sbuf[16 + i] = (uint8_t)base_code(seq[i]);
        const uint8_t *sp = sbuf + 16;
        int l88 = (global_last88 < 0) ? 1000000 : (int)(boff - global_last88);
        qual_init(&qs, sp, L, K, -l88, model->gmean5, model->gmean7);
        for (int t = 0; t < L; t++) {
            if (tail == head_cached) split_main_wait(rg, tail, &head_cached);
            SplitEntry *en = &rg->entries[tail & (SPLIT_RING_SIZE - 1)];
            qual_compute(&qs, fvq, en->match_prev_t);
            build_x_qual(model, fm, fvq, xqual);
            atomic_store_explicit(&rg->req, req_cnt + 1, memory_order_release);
            l0_qual_t_main128_dispatch(fm, xqual, en->acc, model->sW[0], model->b[0], model->inv_h[0], h0);
            while (atomic_load_explicit(&rg->done, memory_order_acquire) != req_cnt + 1) split_cpu_relax();
            memcpy(h0 + 128, rg->res, 64);
            req_cnt++;
            tail++;
            if (fm->t_ok) l0_192_t(fm->W1_t, h0, model->sW[1], model->b[1], model->inv_h[1], h1);
            else l0_192(model->W[1], h0, 192, model->sW[1], model->b[1], model->inv_h[1], h1);
            out_rows8_192(model->Wout, h1, model->nout, model->s_Wout, model->bout, qc.logits);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            int y = qmap[qual[t]];
            rc_encode_freq_20(&e, qc.cum[y], qc.freq[y]);
            qual_update(&qs, (uint8_t)y);
        }
        if (qs.last88 >= 0) global_last88 = boff + qs.last88;
        boff += L;
    }
    rc_enc_finish(&e);
    atomic_store_explicit(&rg->stop, 1, memory_order_release);
    pthread_join(th, NULL);
    pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
    free(sbuf); free(hsbuf); free(hxseq); free(xqual); free(rg);
    qctx_free(&qc);
    *out_ptr = e.out;
    *out_len = e.len;
    return 0;
}

static int decode_range_split(const uint8_t *seqs, const uint8_t *raw,
                              const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                              const uint64_t *lens, const uint32_t *chs,
                              size_t r0, size_t r1, uint64_t base_off, const Model *model,
                              const FastModel *fm, const uint8_t *alphabet,
                              const uint8_t *stream, size_t stream_len, uint8_t *out) {
    QCtx qc;
    if (!qctx_init(&qc, model)) return -5;
    int maxL = 0;
    for (size_t r = r0; r < r1; r++) if ((int)lens[r] > maxL) maxL = (int)lens[r];
    uint8_t *hsbuf = (uint8_t*)malloc((size_t)maxL + 32);
    uint8_t *sbuf = (uint8_t*)malloc((size_t)maxL + 32);
    int8_t *hxseq = (int8_t*)calloc((size_t)fm->D_seq_pad, 1);
    int8_t *xqual = (int8_t*)calloc((size_t)fm->D_qual_pad, 1);
    SplitRing *rg = (SplitRing*)calloc(1, sizeof(SplitRing));
    if (!hsbuf || !sbuf || !hxseq || !xqual || !rg) {
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -5;
    }
    pthread_mutex_init(&rg->mu, NULL);
    pthread_cond_init(&rg->cond_data, NULL);
    rg->model = model; rg->fm = fm; rg->seqs = seqs; rg->raw = raw; rg->seq_off = seq_off;
    rg->use_off = use_off; rg->lens = lens; rg->chs = chs; rg->r0 = r0; rg->r1 = r1;
    rg->base_off = base_off; rg->K = model->nout; rg->hsbuf = hsbuf; rg->hxseq = hxseq;
    rg->xq = xqual;
    uint64_t total_bases = 0;
    for (size_t r = r0; r < r1; r++) total_bases += lens[r];
    rg->total_bases = total_bases;
    pthread_t th;
    if (pthread_create(&th, NULL, split_helper, rg) != 0) {
        pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
        free(hsbuf); free(sbuf); free(hxseq); free(xqual); free(rg); qctx_free(&qc); return -5;
    }
    RangeDec d; rc_dec_init(&d, stream, stream_len);
    QualState qs;
    int64_t global_last88 = -1000000;
    uint16_t fvq[FS_NFEAT];
    int8_t *h0 = qc.scratch + model->Dpad;
    int8_t *h1 = h0 + model->Hpad[0];
    int K = model->nout;
    uint32_t tail = 0, head_cached = 0, req_cnt = 0;
    uint64_t boff = base_off;
    for (size_t r = r0; r < r1; r++) {
        int L = (int)lens[r];
        const uint8_t *seq = use_off ? raw + seq_off[r] : seqs + boff;
        uint8_t *dst = use_off ? out + qual_off[r] : out + boff;
        memset(sbuf, 4, 16); memset(sbuf + 16 + L, 4, 16);
        for (int i = 0; i < L; i++) sbuf[16 + i] = (uint8_t)base_code(seq[i]);
        const uint8_t *sp = sbuf + 16;
        int l88 = (global_last88 < 0) ? 1000000 : (int)(boff - global_last88);
        qual_init(&qs, sp, L, K, -l88, model->gmean5, model->gmean7);
        for (int t = 0; t < L; t++) {
            if (tail == head_cached) split_main_wait(rg, tail, &head_cached);
            SplitEntry *en = &rg->entries[tail & (SPLIT_RING_SIZE - 1)];
            qual_compute(&qs, fvq, en->match_prev_t);
            build_x_qual(model, fm, fvq, xqual);
            atomic_store_explicit(&rg->req, req_cnt + 1, memory_order_release);
            l0_qual_t_main128_dispatch(fm, xqual, en->acc, model->sW[0], model->b[0], model->inv_h[0], h0);
            while (atomic_load_explicit(&rg->done, memory_order_acquire) != req_cnt + 1) split_cpu_relax();
            memcpy(h0 + 128, rg->res, 64);
            req_cnt++;
            tail++;
            if (fm->t_ok) l0_192_t(fm->W1_t, h0, model->sW[1], model->b[1], model->inv_h[1], h1);
            else l0_192(model->W[1], h0, 192, model->sW[1], model->b[1], model->inv_h[1], h1);
            out_rows8_192(model->Wout, h1, model->nout, model->s_Wout, model->bout, qc.logits);
            logits_to_freq(qc.logits, model->nout, qc.exp_table, qc.freq, qc.cum);
            uint32_t y = rc_decode_freq_20(&d, qc.cum, qc.freq, model->nout);
            dst[t] = alphabet[y];
            qual_update(&qs, (uint8_t)y);
        }
        if (qs.last88 >= 0) global_last88 = boff + qs.last88;
        boff += L;
    }
    atomic_store_explicit(&rg->stop, 1, memory_order_release);
    pthread_join(th, NULL);
    pthread_mutex_destroy(&rg->mu); pthread_cond_destroy(&rg->cond_data);
    free(sbuf); free(hsbuf); free(hxseq); free(xqual); free(rg);
    qctx_free(&qc);
    if (d.over != 0) return -6;
    return 0;
}
#endif

// Deterministic balanced split of reads into T groups (same on encode and decode).
static void split_reads(const uint64_t *lens, size_t n, int T, size_t *bounds) {
    uint64_t total = 0;
    for (size_t r = 0; r < n; r++) total += lens[r];
    bounds[0] = 0;
    size_t r = 0;
    uint64_t cum = 0;
    for (int t = 1; t < T; t++) {
        uint64_t target = (total * (uint64_t)t) / (uint64_t)T;
        while (r < n && cum < target) { cum += lens[r]; r++; }
        bounds[t] = r;
    }
    bounds[T] = n;
}

typedef struct {
    const uint8_t *seqs, *quals, *raw;
    const uint64_t *seq_off, *qual_off;
    int use_off;
    const uint64_t *lens;
    const uint32_t *chs;
    const Model *model;
    const uint8_t *qmap;
    const uint8_t *alphabet;
    size_t r0, r1;
    const uint32_t *reads;
    uint32_t nreads;
    const uint64_t *roff;
    uint64_t base_off;
    uint8_t *out;
    size_t out_cap;
    uint8_t *alloc_out;
    size_t alloc_len;
    const uint8_t *stream;
    size_t stream_len;
    const FastModel *fm;
    int use_split;
    int64_t result;
} Job;

static void *enc_thread(void *arg) {
    Job *j = (Job *)arg;
    j->alloc_out = NULL; j->alloc_len = 0;
#if FAST_SPLIT_AVAILABLE
    if (j->use_split) {
        j->result = encode_range_split(j->seqs, j->quals, j->raw, j->seq_off, j->qual_off, j->use_off,
                                       j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->fm, j->qmap,
                                       &j->alloc_out, &j->alloc_len);
        return NULL;
    }
#endif
    j->result = encode_range(j->seqs, j->quals, j->raw, j->seq_off, j->qual_off, j->use_off,
                             j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->qmap,
                             &j->alloc_out, &j->alloc_len);
    return NULL;
}
static void *dec_thread(void *arg) {
    Job *j = (Job *)arg;
#if FAST_SPLIT_AVAILABLE
    if (j->use_split) {
        j->result = decode_range_split(j->seqs, j->raw, j->seq_off, j->qual_off, j->use_off,
                                       j->lens, j->chs, j->r0, j->r1, j->base_off, j->model, j->fm, j->alphabet,
                                       j->stream, j->stream_len, j->out);
        return NULL;
    }
#endif
    j->result = decode_range(j->seqs, j->raw, j->seq_off, j->qual_off, j->use_off,
                             j->lens, j->chs, j->r0, j->r1, j->reads, j->nreads, j->roff,
                             j->base_off, j->model, j->alphabet,
                             j->stream, j->stream_len, j->out);
    return NULL;
}

static int64_t fqz9_qual_encode_common(const uint8_t *seqs, const uint8_t *quals, const uint8_t *raw,
                                       const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                                       const uint64_t *lens, const uint32_t *chs, uint64_t n,
                                       const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                                       uint8_t *out, size_t out_cap) {
    Model model;
    if (!model_load_buf(&model, model_buf, model_len)) return -1;
    uint64_t total = 0;
    for (size_t r = 0; r < n; r++) total += lens[r];
    uint8_t alphabet[256], qmap[256];
    int K = model_alphabet(&model, alphabet, qmap);
    if (K <= 0 || K > 255) { model_free(&model); return -2; }
    if (use_off) {
        for (uint64_t r = 0; r < n; r++) {
            const uint8_t *q = raw + qual_off[r];
            uint64_t L = lens[r];
            for (uint64_t i = 0; i < L; i++) if (qmap[q[i]] == 255) { model_free(&model); return -7; }
        }
    } else {
        for (uint64_t i = 0; i < total; i++) if (qmap[quals[i]] == 255) { model_free(&model); return -7; }
    }
    // Stream partition: SME hosts with an eligible model use 16-lane batches and
    // T = 16 * workers streams (T > 16, deterministic LPT read assignment).  Other
    // hosts and small inputs keep the canonical T <= 16 contiguous split.
    int sme = 0, T = 1;
    int force_t = sme_force_t();
    if (sme_runtime_ok() && sme_model_ok(&model) && n >= 16) {
        int want = force_t;
        if (!want && total >= SME_MIN_BASES && n >= SME_MIN_READS) {
            long th = nthreads < 1 ? 1 : nthreads;
            if (th > 16) th = 16;
            int workers = (int)(th * 2);
            if (workers > SME_MAX_WORKERS) workers = SME_MAX_WORKERS;
            if (workers < 1) workers = 1;
            want = 16 * workers;
        }
        if (want > 0) {
            uint64_t cap = (n / 16) * 16;
            if (cap < (uint64_t)want) want = (int)cap;
            if (want > SME_MAX_STREAMS) want = SME_MAX_STREAMS;
            int min_t = force_t ? 16 : SME_MIN_STREAMS;
            if (want >= min_t) { T = want; sme = 1; }
        }
    }
    if (!sme) {
        T = (int)nthreads;
        if (T < 1) T = 1;
        if (T > 16) T = 16;
        if ((uint64_t)T > n) T = (int)n;
    }
    size_t hdr = (size_t)(1 + K + 1 + 4 * T);
    if (out_cap < hdr) { model_free(&model); return -3; }
    if (sme) {
        uint16_t *exp_table = (uint16_t *)malloc(sizeof(uint16_t) * EXP_TABLE_N);
        uint8_t **streams = (uint8_t **)calloc((size_t)T, sizeof(uint8_t *));
        size_t *slens = (size_t *)calloc((size_t)T, sizeof(size_t));
        uint64_t *roff = NULL;
        uint32_t *sreads = NULL, *soff = NULL;
        size_t *bounds = NULL;
        uint64_t *baseoffs = NULL;
        int err = 0;
        if (!exp_table || !streams || !slens) err = 1;
        if (!err && !use_off) {
            roff = (uint64_t *)malloc(sizeof(uint64_t) * (size_t)n);
            if (!roff) err = 1;
            else {
                uint64_t acc = 0;
                for (uint64_t r = 0; r < n; r++) { roff[r] = acc; acc += lens[r]; }
            }
        }
        if (!err && T > 16) {
            if (!lpt_assign(lens, n, T, &sreads, &soff)) err = 1;
        } else if (!err) {
            bounds = (size_t *)malloc(sizeof(size_t) * (size_t)(T + 1));
            baseoffs = (uint64_t *)malloc(sizeof(uint64_t) * (size_t)T);
            if (!bounds || !baseoffs) err = 1;
            else {
                split_reads(lens, (size_t)n, T, bounds);
                uint64_t acc = 0;
                for (int t = 0; t < T; t++) {
                    baseoffs[t] = acc;
                    for (size_t r = bounds[t]; r < bounds[t + 1]; r++) acc += lens[r];
                }
            }
        }
        if (!err) {
            build_exp_table(exp_table);
            SmeBatchCtx c;
            memset(&c, 0, sizeof(c));
            c.seqs = seqs; c.quals = quals; c.raw = raw;
            c.seq_off = seq_off; c.qual_off = qual_off; c.roff = roff;
            c.use_off = use_off; c.lens = lens; c.chs = chs;
            c.m = &model; c.qmap = qmap; c.alphabet = alphabet;
            c.exp_table = exp_table; c.encode = 1; c.T = T;
            c.bounds = bounds; c.baseoffs = baseoffs;
            c.sreads = sreads; c.soff = soff;
            c.enc_streams = streams; c.enc_lens = slens;
            int rc = sme_run_batch(&c, T);
            if (rc != 0) err = (rc == -7) ? 7 : 3;
        }
        if (err == 0) {
            size_t pos = hdr;
            for (int t = 0; t < T; t++) {
                if (slens[t] > 0xFFFFFFFFu) { err = 3; break; }
                if (pos + slens[t] > out_cap) { err = 2; break; }
                pos += slens[t];
            }
            if (err == 0) {
                out[0] = (uint8_t)K;
                memcpy(out + 1, alphabet, (size_t)K);
                out[1 + K] = (uint8_t)T;
                pos = hdr;
                for (int t = 0; t < T; t++) {
                    uint32_t l = (uint32_t)slens[t];
                    memcpy(out + 1 + K + 1 + 4 * t, &l, 4);
                    if (slens[t]) memcpy(out + pos, streams[t], slens[t]);
                    pos += slens[t];
                }
                for (int t = 0; t < T; t++) free(streams[t]);
                free(streams); free(slens); free(roff); free(sreads); free(soff);
                free(bounds); free(baseoffs); free(exp_table);
                model_free(&model);
                return (int64_t)pos;
            }
        }
        for (int t = 0; t < T; t++) free(streams[t]);
        free(streams); free(slens); free(roff); free(sreads); free(soff);
        free(bounds); free(baseoffs); free(exp_table);
        model_free(&model);
        if (err == 2) return -5;
        if (err == 7) return -7;
        return -9;
    }
    size_t bounds[17];
    split_reads(lens, (size_t)n, T, bounds);
    FastModel fm;
#if FAST_SPLIT_AVAILABLE
    int split_ok = split_should_use(T);
#else
    int split_ok = 0;
#endif
    int fm_ok = (total >= SPLIT_MIN_BASES && split_ok) ? fast_model_init(&fm, &model) : 0;
    out[0] = (uint8_t)K;
    memcpy(out + 1, alphabet, (size_t)K);
    out[1 + K] = (uint8_t)T;
    Job jobs[16];
    pthread_t th[16];
    for (int t = 0; t < T; t++) {
        uint64_t boff = 0;
        for (size_t r = 0; r < bounds[t]; r++) boff += lens[r];
        uint64_t sbases = 0;
        for (size_t r = bounds[t]; r < bounds[t + 1]; r++) sbases += lens[r];
        jobs[t].seqs = seqs; jobs[t].quals = quals; jobs[t].raw = raw;
        jobs[t].seq_off = seq_off; jobs[t].qual_off = qual_off; jobs[t].use_off = use_off;
        jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].qmap = qmap; jobs[t].alphabet = alphabet;
        jobs[t].r0 = bounds[t]; jobs[t].r1 = bounds[t + 1];
        jobs[t].reads = NULL; jobs[t].nreads = 0; jobs[t].roff = NULL;
        jobs[t].base_off = boff;
        jobs[t].out = out; jobs[t].out_cap = out_cap;
        jobs[t].alloc_out = NULL; jobs[t].alloc_len = 0;
        jobs[t].stream = NULL; jobs[t].stream_len = 0; jobs[t].result = -99;
        jobs[t].fm = fm_ok ? &fm : NULL;
        jobs[t].use_split = (fm_ok && fm.split && sbases >= SPLIT_MIN_BASES);
    }
    if (T == 1) {
        enc_thread(&jobs[0]);
    } else {
        for (int t = 0; t < T; t++) pthread_create(&th[t], NULL, enc_thread, &jobs[t]);
        for (int t = 0; t < T; t++) pthread_join(th[t], NULL);
    }
    int err = 0;
    size_t pos = hdr;
    for (int t = 0; t < T; t++) {
        if (jobs[t].result < 0) { err = 1; break; }
        if (pos + jobs[t].alloc_len > out_cap) { err = 2; break; }
        pos += jobs[t].alloc_len;
    }
    if (err == 0) {
        pos = hdr;
        for (int t = 0; t < T; t++) {
            uint32_t l = (uint32_t)jobs[t].alloc_len;
            memcpy(out + 1 + K + 1 + 4 * t, &l, 4);
            if (jobs[t].alloc_len) memcpy(out + pos, jobs[t].alloc_out, jobs[t].alloc_len);
            pos += jobs[t].alloc_len;
        }
    }
    for (int t = 0; t < T; t++) free(jobs[t].alloc_out);
    if (fm_ok) fast_model_free(&fm);
    model_free(&model);
    if (err == 1) return -9;
    if (err == 2) return -5;
    return (int64_t)pos;
}

static int64_t fqz9_qual_decode_common(const uint8_t *seqs, uint8_t *raw,
                                       const uint64_t *seq_off, const uint64_t *qual_off, int use_off,
                                       const uint64_t *lens, const uint32_t *chs, uint64_t n,
                                       const uint8_t *sec, size_t sec_len,
                                       const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                                       uint8_t *out, size_t out_cap) {
    (void)nthreads;
    Model model;
    if (!model_load_buf(&model, model_buf, model_len)) return -1;
    if (sec_len < 2) { model_free(&model); return -2; }
    int K = (int)sec[0];
    if (K <= 0 || K > 255 || model.nout != K) { model_free(&model); return -3; }
    if (sec_len < (size_t)(1 + K + 1)) { model_free(&model); return -2; }
    const uint8_t *alphabet = sec + 1;
    int T = (int)sec[1 + K];
    if (T < 1 || T > SME_MAX_STREAMS) { model_free(&model); return -2; }
    size_t hdr = (size_t)(1 + K + 1 + 4 * T);
    if (sec_len < hdr) { model_free(&model); return -2; }
    uint64_t total = 0;
    for (size_t r = 0; r < n; r++) total += lens[r];
    if (total > out_cap) { model_free(&model); return -4; }
    size_t *slens = (size_t *)calloc((size_t)T, sizeof(size_t));
    if (!slens) { model_free(&model); return -5; }
    size_t pos = hdr;
    for (int t = 0; t < T; t++) {
        uint32_t l = 0;
        memcpy(&l, sec + 1 + K + 1 + 4 * t, 4);
        if (pos + l > sec_len) { free(slens); model_free(&model); return -2; }
        slens[t] = l;
        pos += l;
    }
    if (pos != sec_len) { free(slens); model_free(&model); return -2; }
    uint32_t *sreads = NULL, *soff = NULL;
    size_t *bounds = NULL;
    uint64_t *baseoffs = NULL;
    uint64_t *roff = NULL;
    int alloc_err = 0;
    if (T > 16) {
        if (!lpt_assign(lens, n, T, &sreads, &soff)) alloc_err = 1;
        if (!alloc_err && !use_off) {
            roff = (uint64_t *)malloc(sizeof(uint64_t) * (size_t)n);
            if (!roff) alloc_err = 1;
            else {
                uint64_t acc = 0;
                for (uint64_t r = 0; r < n; r++) { roff[r] = acc; acc += lens[r]; }
            }
        }
    } else {
        bounds = (size_t *)malloc(sizeof(size_t) * (size_t)(T + 1));
        baseoffs = (uint64_t *)malloc(sizeof(uint64_t) * (size_t)T);
        if (!bounds || !baseoffs) alloc_err = 1;
        else {
            split_reads(lens, (size_t)n, T, bounds);
            uint64_t acc = 0;
            for (int t = 0; t < T; t++) {
                baseoffs[t] = acc;
                for (size_t r = bounds[t]; r < bounds[t + 1]; r++) acc += lens[r];
            }
        }
    }
    if (alloc_err) {
        free(slens); free(sreads); free(soff); free(roff); free(bounds); free(baseoffs);
        model_free(&model);
        return -5;
    }
    int force_t = sme_force_t();
    int sme = 0;
    if (sme_runtime_ok() && sme_model_ok(&model) &&
        (T >= SME_MIN_STREAMS || (force_t && T >= 16))) sme = 1;
    if (sme) {
        uint16_t *exp_table = (uint16_t *)malloc(sizeof(uint16_t) * EXP_TABLE_N);
        const uint8_t **streams = (const uint8_t **)calloc((size_t)T, sizeof(uint8_t *));
        int err = 0;
        if (!exp_table || !streams) err = 1;
        if (!err) {
            build_exp_table(exp_table);
            const uint8_t *p = sec + hdr;
            for (int t = 0; t < T; t++) { streams[t] = p; p += slens[t]; }
            SmeBatchCtx c;
            memset(&c, 0, sizeof(c));
            c.seqs = seqs; c.raw = raw;
            c.seq_off = seq_off; c.qual_off = qual_off; c.roff = roff;
            c.use_off = use_off; c.lens = lens; c.chs = chs;
            c.out = out; c.m = &model; c.alphabet = alphabet;
            c.exp_table = exp_table; c.encode = 0; c.T = T;
            c.bounds = bounds; c.baseoffs = baseoffs;
            c.sreads = sreads; c.soff = soff;
            c.dec_streams = streams; c.dec_lens = slens;
            int rc = sme_run_batch(&c, T);
            if (rc != 0) err = 2;
        }
        free(exp_table); free(streams);
        free(slens); free(sreads); free(soff); free(roff); free(bounds); free(baseoffs);
        model_free(&model);
        if (err == 2) return -6;
        if (err == 1) return -5;
        return (int64_t)total;
    }
    FastModel fm;
#if FAST_SPLIT_AVAILABLE
    int split_ok = (T <= 16) ? split_should_use(T) : 0;
#else
    int split_ok = 0;
#endif
    int fm_ok = (T <= 16 && total >= SPLIT_MIN_BASES && split_ok) ? fast_model_init(&fm, &model) : 0;
    Job *jobs = (Job *)calloc((size_t)T, sizeof(Job));
    pthread_t *th = (pthread_t *)malloc(sizeof(pthread_t) * (size_t)T);
    if (!jobs || !th) {
        free(jobs); free(th); free(slens); free(sreads); free(soff); free(roff); free(bounds); free(baseoffs);
        if (fm_ok) fast_model_free(&fm);
        model_free(&model);
        return -5;
    }
    size_t sp = hdr;
    for (int t = 0; t < T; t++) {
        uint32_t l = (uint32_t)slens[t];
        uint64_t boff = 0;
        uint64_t sbases = 0;
        if (T > 16) {
            for (uint32_t k = soff[t]; k < soff[t + 1]; k++) sbases += lens[sreads[k]];
        } else {
            boff = baseoffs[t];
            for (size_t r = bounds[t]; r < bounds[t + 1]; r++) sbases += lens[r];
        }
        jobs[t].seqs = seqs; jobs[t].quals = NULL; jobs[t].raw = raw;
        jobs[t].seq_off = seq_off; jobs[t].qual_off = qual_off; jobs[t].use_off = use_off;
        jobs[t].lens = lens; jobs[t].chs = chs;
        jobs[t].model = &model; jobs[t].qmap = NULL; jobs[t].alphabet = alphabet;
        jobs[t].r0 = (T > 16) ? 0 : bounds[t];
        jobs[t].r1 = (T > 16) ? 0 : bounds[t + 1];
        jobs[t].reads = (T > 16) ? (sreads + soff[t]) : NULL;
        jobs[t].nreads = (T > 16) ? (soff[t + 1] - soff[t]) : 0;
        jobs[t].roff = roff;
        jobs[t].base_off = boff;
        jobs[t].stream = sec + sp; jobs[t].stream_len = l;
        jobs[t].out = out; jobs[t].out_cap = out_cap;
        jobs[t].alloc_out = NULL; jobs[t].alloc_len = 0; jobs[t].result = -99;
        jobs[t].fm = fm_ok ? &fm : NULL;
        jobs[t].use_split = (T <= 16 && fm_ok && fm.split && sbases >= SPLIT_MIN_BASES);
        sp += l;
    }
    if (T == 1) {
        dec_thread(&jobs[0]);
    } else {
        int *made = (int *)calloc((size_t)T, sizeof(int));
        for (int t = 0; t < T; t++) {
            if (made && pthread_create(&th[t], NULL, dec_thread, &jobs[t]) == 0) made[t] = 1;
            else dec_thread(&jobs[t]);
        }
        if (made) for (int t = 0; t < T; t++) if (made[t]) pthread_join(th[t], NULL);
        free(made);
    }
    int bad = 0;
    for (int t = 0; t < T; t++) if (jobs[t].result != 0) bad = 1;
    if (fm_ok) fast_model_free(&fm);
    model_free(&model);
    free(jobs); free(th); free(slens); free(sreads); free(soff); free(roff); free(bounds); free(baseoffs);
    if (bad) return -6;
    return (int64_t)total;
}

int64_t fqz9_qual_encode_mt(const uint8_t *seqs, size_t seqs_len, const uint8_t *quals, size_t quals_len,
                            const uint64_t *lens, size_t lens_len, const uint32_t *chs, size_t chs_len,
                            uint64_t n, const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                            uint8_t *out, size_t out_cap) {
    (void)seqs_len; (void)quals_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_encode_common(seqs, quals, NULL, NULL, NULL, 0, lens, chs, n,
                                   model_buf, model_len, nthreads, out, out_cap);
}

int64_t fqz9_qual_encode_mt_off(const uint8_t *raw, size_t raw_len,
                                const uint64_t *seq_off, size_t seq_off_len,
                                const uint64_t *qual_off, size_t qual_off_len,
                                const uint64_t *lens, size_t lens_len,
                                const uint32_t *chs, size_t chs_len,
                                uint64_t n, const uint8_t *model_buf, size_t model_len,
                                int64_t nthreads, uint8_t *out, size_t out_cap) {
    (void)raw_len; (void)seq_off_len; (void)qual_off_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_encode_common(NULL, NULL, raw, seq_off, qual_off, 1, lens, chs, n,
                                   model_buf, model_len, nthreads, out, out_cap);
}

int64_t fqz9_qual_decode_mt(const uint8_t *seqs, size_t seqs_len, const uint64_t *lens, size_t lens_len,
                            const uint32_t *chs, size_t chs_len, uint64_t n,
                            const uint8_t *sec, size_t sec_len,
                            const uint8_t *model_buf, size_t model_len, int64_t nthreads,
                            uint8_t *out, size_t out_cap) {
    (void)seqs_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_decode_common(seqs, NULL, NULL, NULL, 0, lens, chs, n,
                                   sec, sec_len, model_buf, model_len, nthreads, out, out_cap);
}

int64_t fqz9_qual_decode_mt_off(uint8_t *buf, size_t buf_len,
                                const uint64_t *seq_off, size_t seq_off_len,
                                const uint64_t *qual_off, size_t qual_off_len,
                                const uint64_t *lens, size_t lens_len,
                                const uint32_t *chs, size_t chs_len,
                                uint64_t n, const uint8_t *sec, size_t sec_len,
                                const uint8_t *model_buf, size_t model_len, int64_t nthreads) {
    (void)buf_len; (void)seq_off_len; (void)qual_off_len; (void)lens_len; (void)chs_len;
    return fqz9_qual_decode_common(NULL, buf, seq_off, qual_off, 1, lens, chs, n,
                                   sec, sec_len, model_buf, model_len, nthreads, buf, buf_len);
}

// Single-stream compatibility wrappers (T=1).
int64_t fqz9_qual_encode(const uint8_t *seqs, size_t seqs_len, const uint8_t *quals, size_t quals_len,
                         const uint64_t *lens, size_t lens_len, const uint32_t *chs, size_t chs_len,
                         uint64_t n, const uint8_t *model_buf, size_t model_len, uint8_t *out, size_t out_cap) {
    return fqz9_qual_encode_mt(seqs, seqs_len, quals, quals_len, lens, lens_len, chs, chs_len, n, model_buf, model_len, 1, out, out_cap);
}
int64_t fqz9_qual_decode(const uint8_t *seqs, size_t seqs_len, const uint64_t *lens, size_t lens_len,
                         const uint32_t *chs, size_t chs_len, uint64_t n,
                         const uint8_t *sec, size_t sec_len,
                         const uint8_t *model_buf, size_t model_len, uint8_t *out, size_t out_cap) {
    return fqz9_qual_decode_mt(seqs, seqs_len, lens, lens_len, chs, chs_len, n, sec, sec_len, model_buf, model_len, 1, out, out_cap);
}
