// Diagnostics on GSF residuals: autocorr, step interval histogram, jump entropy.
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
    // stats
    double ac_num[9]={0}, ac_den=0; size_t ac_n=0;
    uint64_t age_hist[65]; memset(age_hist,0,sizeof(age_hist));
    static uint32_t step_hist[131072]; size_t nstep=0;
    static uint32_t nostep_hist[131072]; size_t nnostep=0;
    double nostep_m1=0,nostep_m2=0,nostep_m3=0,nostep_m4=0;
    double step_m1=0,step_m2=0,step_m3=0,step_m4=0;
    double prev_res[16]; int prev_age[16];
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        // per-read sigma
        static uint32_t hist[65536]; memset(hist, 0, sizeof(hist)); uint32_t cnt = 0;
        for (uint32_t i = 2; i < n; i++) { int d = abs((int)s[i] - 2*(int)s[i-1] + (int)s[i-2]); if (d < 65536) { hist[d]++; cnt++; } }
        uint32_t acc = 0, med = 0; for (int i = 0; i < 65536; i++) { acc += hist[i]; if (acc >= cnt/2) { med = i; break; } }
        double rsig = med / 0.6745 / sqrt(6.0);
        double R = Rscale * rsig * rsig;
        Comp c[64], nc[128]; int cn = 1;
        c[0] = (Comp){(double)s[0], 0.0, R, 0.0, 16.0, 1.0, 0};
        for (int i = 0; i < 16; i++) { prev_res[i] = 0; prev_age[i] = 0; }
        for (uint32_t t = 0; t < n; t++) {
            double x = (double)s[t];
            double lls[128]; int nchild = 0;
            // predictive mean
            double pmean = 0;
            for (int i = 0; i < cn; i++) pmean += c[i].w * ((1.0-lam)*(c[i].L + c[i].S) + lam*c[i].L);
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
            for (int i = 0; i < nchild; i++) nc[i].w /= sum;
            for (int i = 1; i < nchild; i++) { Comp key = nc[i]; double kl = lls[i]; int j = i-1; while (j >= 0 && nc[j].w < key.w) { nc[j+1] = nc[j]; lls[j+1] = lls[j]; j--; } nc[j+1] = key; lls[j+1] = kl; }
            int m = 0; for (int i = 0; i < nchild && m < K; i++) { if (nc[i].w < 1e-7) break; c[m++] = nc[i]; }
            double ws = 0; for (int i = 0; i < m; i++) ws += c[i].w; for (int i = 0; i < m; i++) c[i].w /= ws; cn = m;
            double res = x - pmean;
            int isstep = (c[0].age == 0);
            if (isstep) {
                nstep++; int v = (int)llround(res) + 65536; if (v>=0 && v<131072) step_hist[v]++;
                age_hist[c[0].age < 64 ? c[0].age : 64]++;
                step_m1 += res; step_m2 += res*res; step_m3 += res*res*res; step_m4 += res*res*res*res;
            } else {
                nnostep++; int v = (int)llround(res) + 65536; if (v>=0 && v<131072) nostep_hist[v]++;
                nostep_m1 += res; nostep_m2 += res*res; nostep_m3 += res*res*res; nostep_m4 += res*res*res*res;
            }
            // autocorr for non-step samples with age > 2
            if (!isstep && c[0].age > 2 && t >= 8) {
                for (int lag = 1; lag <= 8; lag++) ac_num[lag] += res * prev_res[lag];
                ac_den += res*res; ac_n++;
            }
            for (int lag = 8; lag > 1; lag--) prev_res[lag] = prev_res[lag-1];
            prev_res[1] = res;
        }
    }
    printf("nstep=%zu nnostep=%zu steprate=%.4f\n", nstep, nnostep, (double)nstep/(nstep+nnostep));
    printf("autocorr (non-step age>2): ");
    for (int lag = 1; lag <= 8; lag++) printf("lag%d=%.4f ", lag, ac_num[lag]/ac_den);
    printf("\n");
    double sm = step_m1/nstep, sv = step_m2/nstep - sm*sm;
    double sk = (step_m4/nstep - 4*sm*step_m3/nstep + 6*sm*sm*step_m2/nstep - 3*sm*sm*sm*sm)/(sv*sv);
    double nm = nostep_m1/nnostep, nv = nostep_m2/nnostep - nm*nm;
    double nk = (nostep_m4/nnostep - 4*nm*nostep_m3/nnostep + 6*nm*nm*nostep_m2/nnostep - 3*nm*nm*nm*nm)/(nv*nv);
    printf("step res: mean=%.2f var=%.1f sd=%.1f kurt=%.2f\n", sm, sv, sqrt(sv), sk);
    printf("nostep res: mean=%.2f var=%.1f sd=%.1f kurt=%.2f\n", nm, nv, sqrt(nv), nk);
    // entropies
    double hs = 0; for (int i = 0; i < 131072; i++) if (step_hist[i]) { double p = (double)step_hist[i]/nstep; hs -= p*log2(p); }
    double hn = 0; for (int i = 0; i < 131072; i++) if (nostep_hist[i]) { double p = (double)nostep_hist[i]/nnostep; hn -= p*log2(p); }
    printf("H0(step res)=%.3f H0(nostep res)=%.3f\n", hs, hn);
    // age histogram at step (top 10)
    printf("age at step hist (age:count): ");
    for (int i = 0; i < 12; i++) printf("%d:%llu ", i, (unsigned long long)age_hist[i]);
    printf("\n");
    return 0;
}
