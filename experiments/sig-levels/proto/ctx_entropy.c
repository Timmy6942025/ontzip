// Conditional entropy of GSF predictive residual under various contexts.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}
typedef struct { double L, S, Pa, Pb, Pc, w; int age; } Comp;
static inline void cov_F(double Pa, double Pb, double Pc, double f01, double f11, double *oa, double *ob, double *oc) {
    *oa = Pa + 2.0*f01*Pb + f01*f01*Pc; *ob = f11*(Pb + f01*Pc); *oc = f11*f11*Pc;
}
#define MAXV 4096
#define NCTX 512
static uint32_t cnt[5][NCTX][MAXV]; static uint32_t tot[5][NCTX];
static double cond_ent(int scheme, int nctx, size_t n) {
    double h = 0;
    for (int c = 0; c < nctx; c++) if (tot[scheme][c]) {
        double hc = 0;
        for (int i = 0; i < MAXV; i++) if (cnt[scheme][c][i]) { double p = (double)cnt[scheme][c][i]/tot[scheme][c]; hc -= p*log2(p); }
        h += hc * tot[scheme][c];
    }
    return h / n;
}
int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    uint64_t max_reads = argc > 2 ? (uint64_t)atoll(argv[2]) : 20;
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) { pos += 50; uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4; sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; }
    if (max_reads < n_reads) n_reads = max_reads;
    double ql=16, qs=0.01, damp=0.9, qstep=8000, lam=0.16, Rscale=0.9, qs_reset=0.05;
    int K = 16;
    size_t total = 0;
    double nll = 0;
    uint64_t age_hist[65]; memset(age_hist,0,sizeof(age_hist));
    // contexts: qvar (16) * age (8), qvar * steppost (4), qvar * (age+steppost)
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r]; total += n;
        static uint32_t hist[65536]; memset(hist, 0, sizeof(hist)); uint32_t cntd = 0;
        for (uint32_t i = 2; i < n; i++) { int d = abs((int)s[i] - 2*(int)s[i-1] + (int)s[i-2]); if (d < 65536) { hist[d]++; cntd++; } }
        uint32_t acc = 0, med = 0; for (int i = 0; i < 65536; i++) { acc += hist[i]; if (acc >= cntd/2) { med = i; break; } }
        double rsig = med / 0.6745 / sqrt(6.0);
        double R = Rscale * rsig * rsig;
        Comp c[64], nc[128]; int cn = 1;
        c[0] = (Comp){(double)s[0], 0.0, R, 0.0, 16.0, 1.0, 0};
        int top_age = 0;
        for (uint32_t t = 0; t < n; t++) {
            double x = (double)s[t];
            double lls[128]; int nchild = 0;
            double pmean = 0, pvar = 0;
            for (int i = 0; i < cn; i++) pmean += c[i].w * ((1.0-lam)*(c[i].L + c[i].S) + lam*c[i].L);
            for (int i = 0; i < cn; i++) {
                double mL0 = c[i].L + c[i].S, mL1 = c[i].L;
                double Pa0, Pb0, Pc0; cov_F(c[i].Pa, c[i].Pb, c[i].Pc, 1.0, damp, &Pa0, &Pb0, &Pc0); Pa0 += ql;
                double Pa1 = c[i].Pa + qstep;
                double d0 = mL0 - pmean, d1 = mL1 - pmean;
                pvar += c[i].w * ((1.0-lam)*(Pa0 + d0*d0) + lam*(Pa1 + d1*d1));
            }
            pvar += R;
            for (int i = 0; i < cn; i++) {
                Comp *ci = &c[i];
                {
                    double Pa, Pb, Pc; cov_F(ci->Pa, ci->Pb, ci->Pc, 1.0, damp, &Pa, &Pb, &Pc); Pa += ql; Pc += qs;
                    double mL = ci->L + ci->S, mS = damp*ci->S; double Sv = Pa + R; double nu = x - mL;
                    double ll = -0.5*(log(2.0*M_PI*Sv) + nu*nu/Sv); double K0 = Pa/Sv;
                    Comp o = { mL + K0*nu, mS + (Pb/Sv)*nu, (1.0-K0)*Pa, (1.0-K0)*Pb, Pc - Pb*Pb/Sv, ci->w*(1.0-lam), ci->age+1 };
                    nc[nchild] = o; lls[nchild] = ll; nchild++;
                }
                {
                    double Pa = ci->Pa + qstep; double Sv = Pa + R; double nu = x - ci->L;
                    double ll = -0.5*(log(2.0*M_PI*Sv) + nu*nu/Sv); double K0 = Pa/Sv;
                    Comp o = { ci->L + K0*nu, 0.0, (1.0-K0)*Pa, 0.0, qs_reset, ci->w*lam, 0 };
                    nc[nchild] = o; lls[nchild] = ll; nchild++;
                }
            }
            double mx = -1e300; for (int i = 0; i < nchild; i++) { double v = log(nc[i].w) + lls[i]; if (v > mx) mx = v; }
            double sum = 0; for (int i = 0; i < nchild; i++) { double v = exp(log(nc[i].w) + lls[i] - mx); nc[i].w = v; sum += v; }
            nll += -(mx + log(sum)) / log(2.0);
            for (int i = 0; i < nchild; i++) nc[i].w /= sum;
            for (int i = 1; i < nchild; i++) { Comp key = nc[i]; double kl = lls[i]; int j = i-1; while (j >= 0 && nc[j].w < key.w) { nc[j+1] = nc[j]; lls[j+1] = lls[j]; j--; } nc[j+1] = key; lls[j+1] = kl; }
            int m = 0; for (int i = 0; i < nchild && m < K; i++) { if (nc[i].w < 1e-7) break; c[m++] = nc[i]; }
            double ws = 0; for (int i = 0; i < m; i++) ws += c[i].w; for (int i = 0; i < m; i++) c[i].w /= ws; cn = m;
            int isstep = (c[0].age == 0);
            if (isstep) { age_hist[top_age < 64 ? top_age : 64]++; top_age = 0; } else top_age++;
            int32_t res = (int32_t)llround(x - pmean);
            int v = res + 2048; if (v < 0) v = 0; if (v >= MAXV) v = MAXV-1;
            // qvar: log2(pvar) bucket 0..15
            double lv = log2(pvar);
            int qv = (int)((lv - 4.0) * 2.0); if (qv < 0) qv = 0; if (qv > 15) qv = 15;
            int ab = c[0].age < 1 ? 0 : c[0].age < 2 ? 1 : c[0].age < 4 ? 2 : c[0].age < 8 ? 3 : c[0].age < 16 ? 4 : c[0].age < 32 ? 5 : c[0].age < 64 ? 6 : 7;
            // step posterior: sum of weights of components with age 0
            double sp = 0; for (int i = 0; i < cn; i++) if (c[i].age == 0) sp += c[i].w;
            int spb = sp < 0.05 ? 0 : sp < 0.3 ? 1 : sp < 0.7 ? 2 : 3;
            cnt[0][0][v]++; tot[0][0]++;
            cnt[1][qv][v]++; tot[1][qv]++;
            cnt[2][qv*8 + ab][v]++; tot[2][qv*8 + ab]++;
            cnt[3][qv*4 + spb][v]++; tot[3][qv*4 + spb]++;
            cnt[4][qv*8 + (isstep ? 7 : ab)][v]++; tot[4][qv*8 + (isstep ? 7 : ab)]++;
        }
    }
    printf("samples=%zu NLL=%.4f\n", total, nll/total);
    printf("H0=%.4f\n", cond_ent(0, 1, total));
    printf("H(qvar)=%.4f\n", cond_ent(1, 16, total));
    printf("H(qvar,age)=%.4f\n", cond_ent(2, 128, total));
    printf("H(qvar,steppost)=%.4f\n", cond_ent(3, 64, total));
    printf("H(qvar,age,step)=%.4f\n", cond_ent(4, 128, total));
    printf("age at step hist: "); for (int i = 0; i < 16; i++) printf("%d:%llu ", i, (unsigned long long)age_hist[i]); printf("\n");
    return 0;
}
