// Signal E: Gaussian-sum filter (K components) predictive NLL exploration.
// Build: clang -O3 -o gsf gsf.c -lm
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#define MAXV 65536

static uint8_t *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) exit(1);
    fclose(f); *out_len = n; return b;
}

typedef struct { double L, S, Pa, Pb, Pc, w; int age; } Comp;

static inline double loglik_t(double nu, double Sv, double df) {
    if (df <= 0.0) return -0.5*(log(2.0*M_PI*Sv) + nu*nu/Sv);
    // student-t with variance Sv: scale^2 = Sv*(df-2)/df
    double s2 = Sv * (df - 2.0) / df;
    double z = nu*nu / (df * s2);
    // log Gamma((df+1)/2) - log Gamma(df/2) - 0.5*log(df*pi*s2) - (df+1)/2 * log(1+z)
    double lg = lgamma(0.5*(df+1.0)) - lgamma(0.5*df);
    return lg - 0.5*log(df*M_PI*s2) - 0.5*(df+1.0)*log(1.0+z);
}

typedef struct { uint32_t start, len; } Dwell;
static size_t segment_read(const int16_t *s, uint32_t n, double sigma, double k, int m, Dwell *out, size_t cap) {
    size_t nd = 0; uint32_t start = 0; double sum = s[0]; uint32_t cnt = 1; int outn = 0;
    for (uint32_t i = 1; i < n; i++) {
        double mean = sum / cnt; double r = s[i] - mean;
        if (fabs(r) > k * sigma) {
            outn++;
            if (outn >= m) {
                uint32_t ns = i - outn + 1;
                if (nd < cap) out[nd++] = (Dwell){start, ns - start};
                start = ns; sum = 0; cnt = 0;
                for (uint32_t j = ns; j <= i; j++) { sum += s[j]; cnt++; }
                outn = 0;
            }
        } else { outn = 0; sum += s[i]; cnt++; }
    }
    if (nd < cap) out[nd++] = (Dwell){start, n - start};
    return nd;
}
typedef struct {
    double ql, qs, damp, R, qstep, lam, s0, qs_reset;
    int K;
    int adaptR; double Rmin, Rmax, Ralpha;
    double Rscale; // if > 0, R = Rscale * rsig^2
    double qstep2, wstep2; // second step component (if wstep2 > 0)
    double df; // student-t df (0 = gaussian)
} Params;

static inline void cov_F(double Pa, double Pb, double Pc, double f01, double f11, double *oa, double *ob, double *oc) {
    *oa = Pa + 2.0*f01*Pb + f01*f01*Pc;
    *ob = f11*(Pb + f01*Pc);
    *oc = f11*f11*Pc;
}

static double run_read(const int16_t *s, uint32_t n, const Params *p, double *out_nll,
                       int32_t *res, int32_t *ctx, int *ctxn, int *age_out, double *sd_out, int32_t *stepflag, float *nll_out, double rsig) {
    double ql = p->ql, qs = p->qs, damp = p->damp, R = p->R, qstep = p->qstep, lam = p->lam;
    if (p->Rscale > 0) R = p->Rscale * rsig * rsig;
    double qstep2 = p->qstep2, wstep2 = p->wstep2;
    double *Rarr = NULL;
    if (p->adaptR == 2) {
        Rarr = malloc(sizeof(double) * n);
        static Dwell dw[200000];
        size_t nd = segment_read(s, n, rsig, 2.0, 2, dw, 200000);
        for (uint32_t i = 0; i < n; i++) Rarr[i] = p->Rscale * rsig * rsig;
        for (size_t d = 0; d < nd; d++) {
            uint32_t st = dw[d].start, L = dw[d].len;
            if (L >= 8) {
                double sx=0, sy=0, sxx=0, sxy=0;
                for (uint32_t j = 0; j < L; j++) { double y = s[st+j]; sx += j; sy += y; sxx += (double)j*j; sxy += j*y; }
                double den = L*sxx - sx*sx;
                double slope = den > 0 ? (L*sxy - sx*sy)/den : 0;
                double intercept = (sy - slope*sx)/L;
                double ss = 0; for (uint32_t j = 0; j < L; j++) { double e = s[st+j] - (intercept + slope*j); ss += e*e; }
                double sig = sqrt(ss/(L-2));
                double Rv = p->Rscale * sig * sig;
                if (Rv < 16) Rv = 16; if (Rv > 2000) Rv = 2000;
                for (uint32_t j = 0; j < L; j++) Rarr[st+j] = Rv;
            }
        }
    }
    int K = p->K;
    Comp c[64], nc[128];
    int nc_n = 0;
    // init: one component at first sample
    c[0] = (Comp){ (double)s[0], 0.0, R, 0.0, p->s0*p->s0, 1.0, 0 };
    int cn = 1;
    double nll = 0.0;
    double Rcur = R;
    double e2 = R;
    double a0 = (p->qstep2 > 0) ? p->qstep2 : 4.0;
    double a_ig = a0;
    double b_ig = (a_ig - 1.0) * R;
    double Rmin = (p->adaptR == 3) ? 16.0 : p->Rmin;
    double Rmax = (p->adaptR == 3) ? 2000.0 : p->Rmax;
    for (uint32_t t = 0; t < n; t++) {
        double x = (double)s[t];
        double R_t = Rarr ? Rarr[t] : Rcur;
        if (p->adaptR == 3) {
            R_t = b_ig / (a_ig - 1.0);
            if (R_t < Rmin) R_t = Rmin;
            if (R_t > Rmax) R_t = Rmax;
        }
        double loglik_total = -1e300;
        double lls[128];
        int nchild = 0;
        // generate children
        for (int i = 0; i < cn; i++) {
            Comp *ci = &c[i];
            // no-step child
            {
                double Pa, Pb, Pc;
                cov_F(ci->Pa, ci->Pb, ci->Pc, 1.0, damp, &Pa, &Pb, &Pc);
                Pa += ql; Pc += qs;
                double mL = ci->L + ci->S, mS = damp * ci->S;
                double Sv = Pa + R_t;
                double nu = x - mL;
                double ll = loglik_t(nu, Sv, p->df);
                double w = ci->w * (1.0 - lam);
                double K0 = Pa / Sv;
                Comp o;
                o.L = mL + K0*nu;
                o.S = mS + (Pb/Sv)*nu;
                o.Pa = (1.0-K0)*Pa;
                o.Pb = (1.0-K0)*Pb;
                o.Pc = Pc - (Pb*Pb)/Sv;
                o.w = w; o.age = ci->age + 1;
                nc[nchild] = o; lls[nchild] = ll; nchild++;
            }
            // step child(ren)
            {
                int nstepc = (wstep2 > 0) ? 2 : 1;
                for (int sc = 0; sc < nstepc; sc++) {
                    double qs_c = (sc == 0) ? qstep : qstep2;
                    double w_c = (sc == 0) ? (wstep2 > 0 ? (1.0 - wstep2) : 1.0) : wstep2;
                    double Pa = ci->Pa + qs_c;
                    double Pb = 0.0;
                    double Pc = p->qs_reset;
                    double mL = ci->L, mS = 0.0;
                    double Sv = Pa + R_t;
                    double nu = x - mL;
                    double ll = loglik_t(nu, Sv, p->df);
                    double w = ci->w * lam * w_c;
                    double K0 = Pa / Sv;
                    Comp o;
                    o.L = mL + K0*nu;
                    o.S = mS;
                    o.Pa = (1.0-K0)*Pa;
                    o.Pb = 0.0;
                    o.Pc = Pc;
                    o.w = w; o.age = 0;
                    nc[nchild] = o; lls[nchild] = ll; nchild++;
                }
            }
        }
        // predictive mean/var from parents (before update)
        double pmean = 0.0, pvar = 0.0;
        {
            double wsum = 0.0;
            for (int i = 0; i < cn; i++) wsum += c[i].w;
            for (int i = 0; i < cn; i++) {
                double wi = c[i].w / wsum;
                double mL0 = c[i].L + c[i].S;
                double mL1 = c[i].L;
                pmean += wi * ((1.0 - lam) * mL0 + lam * mL1);
            }
            for (int i = 0; i < cn; i++) {
                double wi = c[i].w / wsum;
                double mL0 = c[i].L + c[i].S;
                double mL1 = c[i].L;
                double Pa0, Pb0, Pc0;
                cov_F(c[i].Pa, c[i].Pb, c[i].Pc, 1.0, damp, &Pa0, &Pb0, &Pc0);
                Pa0 += ql;
                double Pa1 = c[i].Pa + qstep;
                double d0 = mL0 - pmean, d1 = mL1 - pmean;
                pvar += wi * ((1.0 - lam) * (Pa0 + d0*d0) + lam * (Pa1 + d1*d1));
            }
            pvar += R_t;
        }
        // total likelihood and posterior weights
        double mx = -1e300;
        for (int i = 0; i < nchild; i++) { double v = log(nc[i].w) + lls[i]; if (v > mx) mx = v; }
        double sum = 0.0;
        for (int i = 0; i < nchild; i++) { double v = exp(log(nc[i].w) + lls[i] - mx); nc[i].w = v; sum += v; }
        loglik_total = mx + log(sum);
        double nll_t = -log2(exp(loglik_total)); nll += nll_t; if (nll_out) nll_out[t] = (float)nll_t;
        for (int i = 0; i < nchild; i++) nc[i].w /= sum;
        if (p->adaptR == 3) {
            // top parent (c[0]) no-step innovation
            double Pa0, Pb0, Pc0;
            cov_F(c[0].Pa, c[0].Pb, c[0].Pc, 1.0, damp, &Pa0, &Pb0, &Pc0);
            Pa0 += ql;
            double mL0 = c[0].L + c[0].S;
            double nu0 = x - mL0;
            double Sv0 = Pa0 + R_t;
            // step posterior from children weights: sum of children with age==0
            double wstep = 0.0, wsum = 0.0;
            for (int i = 0; i < nchild; i++) { wsum += nc[i].w; if (nc[i].age == 0) wstep += nc[i].w; }
            double w = 1.0 - (wsum > 0 ? wstep / wsum : 0.0);
            if (c[0].age > 0 && w > 0.5) {
                double y = nu0 * nu0 * R_t / Sv0;
                a_ig += 0.5 * w;
                b_ig += 0.5 * w * y;
            }
            if (wstep / (wsum > 0 ? wsum : 1.0) > 0.5) {
                // step detected: reset prior to read R
                a_ig = a0;
                b_ig = (a_ig - 1.0) * R;
            }
        }
        // predictive mean/var for residual & context (before update? children are posterior after update)
        // We need predictive distribution: mixture of children's prior predictive. Compute from children posterior? 
        // Simpler: predictive mean = sum over children of w * (x - nu) ... we didn't store nu. Recompute predictive mean from parents:
        // We'll compute predictive mean/var from the pre-update mixture using stored values below.
        // Prune/merge: sort by weight descending, keep top K, merge close ones
        // insertion sort by w desc
        for (int i = 1; i < nchild; i++) {
            Comp key = nc[i]; double kl = lls[i]; int j = i - 1;
            while (j >= 0 && nc[j].w < key.w) { nc[j+1] = nc[j]; lls[j+1] = lls[j]; j--; }
            nc[j+1] = key; lls[j+1] = kl;
        }
        // drop tiny weights
        int m = 0;
        for (int i = 0; i < nchild && m < K; i++) {
            if (nc[i].w < 1e-7) break;
            c[m++] = nc[i];
        }
        // renormalize
        double ws = 0; for (int i = 0; i < m; i++) ws += c[i].w;
        for (int i = 0; i < m; i++) c[i].w /= ws;
        cn = m;
        // combined posterior
        double est = 0, var = 0;
        for (int i = 0; i < cn; i++) est += c[i].w * c[i].L;
        for (int i = 0; i < cn; i++) { double d = c[i].L - est; var += c[i].w * (c[i].Pa + d*d); }
        if (res) res[t] = (int32_t)llround(x - pmean);
        if (sd_out) sd_out[t] = sqrt(pvar);
        if (age_out) age_out[t] = c[0].age;
        if (ctx) {
            double sd = sqrt(pvar);
            int sb = sd < 8 ? 0 : sd < 11 ? 1 : sd < 14 ? 2 : sd < 18 ? 3 : sd < 24 ? 4 : sd < 34 ? 5 : sd < 50 ? 6 : 7;
            int ab = c[0].age < 1 ? 0 : c[0].age < 2 ? 1 : c[0].age < 4 ? 2 : c[0].age < 8 ? 3 : c[0].age < 16 ? 4 : c[0].age < 32 ? 5 : c[0].age < 64 ? 6 : 7;
            ctx[t] = sb * 8 + ab;
        }
        if (ctxn) ctxn[t] = c[0].age == 0 ? 1 : 0;
        if (stepflag) stepflag[t] = c[0].age == 0 ? 1 : 0;
        if (p->adaptR == 1) {
            double inn = x - pmean;
            if (c[0].age > 2 && fabs(inn) < 3.0*sqrt(pvar)) {
                e2 = (1.0 - p->Ralpha) * e2 + p->Ralpha * inn * inn;
                Rcur = e2;
                if (Rcur < p->Rmin) Rcur = p->Rmin;
                if (Rcur > p->Rmax) Rcur = p->Rmax;
            }
        }
    }
    if (Rarr) free(Rarr);
    *out_nll = nll;
    return nll;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "corpora/signal_subset.ontr";
    uint64_t max_reads = argc > 2 ? (uint64_t)atoll(argv[2]) : 0;
    size_t len; uint8_t *buf = read_file(path, &len);
    uint64_t n_reads; memcpy(&n_reads, buf + 8, 8);
    size_t pos = 16;
    int16_t **sigs = malloc(sizeof(void*) * n_reads); uint32_t *lens = malloc(sizeof(uint32_t) * n_reads);
    size_t total = 0;
    for (uint64_t r = 0; r < n_reads; r++) {
        pos += 50;
        uint32_t ns; memcpy(&ns, buf + pos, 4); pos += 4;
        sigs[r] = (int16_t *)(buf + pos); lens[r] = ns; pos += (size_t)ns * 2; total += ns;
    }
    double *rsig = malloc(sizeof(double) * n_reads);
    for (uint64_t r = 0; r < n_reads; r++) {
        int16_t *s = sigs[r]; uint32_t n = lens[r];
        static uint32_t hist[65536]; memset(hist, 0, sizeof(hist)); uint32_t cnt = 0;
        for (uint32_t i = 2; i < n; i++) { int d = abs((int)s[i] - 2*(int)s[i-1] + (int)s[i-2]); if (d < 65536) { hist[d]++; cnt++; } }
        uint32_t acc = 0, med = 0;
        for (int i = 0; i < 65536; i++) { acc += hist[i]; if (acc >= cnt/2) { med = i; break; } }
        rsig[r] = med / 0.6745 / sqrt(6.0);
    }
    if (max_reads && max_reads < n_reads) { n_reads = max_reads; total = 0; for (uint64_t r = 0; r < n_reads; r++) total += lens[r]; }
    printf("reads=%llu samples=%zu\n", (unsigned long long)n_reads, total);
    int32_t *res = malloc(sizeof(int32_t) * (total + 16));
    int32_t *ctx = malloc(sizeof(int32_t) * (total + 16));
    int32_t *ctxn = malloc(sizeof(int32_t) * (total + 16));
    int32_t *stepf = malloc(sizeof(int32_t) * (total + 16));
    int *age = malloc(sizeof(int) * (total + 16));
    double *sd = malloc(sizeof(double) * (total + 16));
    float *nllv = malloc(sizeof(float) * (total + 16));
    Params tests[64]; int nt = 0;
    if (argc > 3) {
        // args: path max_reads ql qs damp R qstep lam K Rscale qstep2 wstep2 [more sets of 11]
        int a = 3;
        while (a + 13 < argc && nt < 64) {
            Params q = {0};
            q.ql = atof(argv[a]); q.qs = atof(argv[a+1]); q.damp = atof(argv[a+2]); q.R = atof(argv[a+3]);
            q.qstep = atof(argv[a+4]); q.lam = atof(argv[a+5]); q.s0 = 4; q.qs_reset = 0.05;
            q.K = atoi(argv[a+6]); q.Rscale = atof(argv[a+7]); q.qstep2 = atof(argv[a+8]); q.wstep2 = atof(argv[a+9]);
            q.adaptR = atoi(argv[a+10]); q.df = atof(argv[a+11]); q.s0 = atof(argv[a+12]); q.qs_reset = atof(argv[a+13]); q.Rmin = 0; q.Rmax = 0; q.Ralpha = 0;
            tests[nt++] = q; a += 14;
        }
    } else {
        Params q = {4, 0.05, 0.98, 144, 10000, 0.11, 4, 0.05, 8, 0, 0, 0, 0, 1.0, 0, 0};
        tests[nt++] = q;
    }

    for (int t = 0; t < nt; t++) {
        double nll = 0; size_t k = 0;
        for (uint64_t r = 0; r < n_reads; r++) {
            double a;
            run_read(sigs[r], lens[r], &tests[t], &a, res + k, ctx + k, ctxn + k, age + k, sd + k, stepf + k, nllv + k, rsig[r]);
            nll += a; k += lens[r];
        }
        // diagnostics: step rate, H0 of residual, conditional entropy
        size_t nstep = 0; for (size_t i = 0; i < total; i++) nstep += stepf[i];
        static uint32_t cnt[MAXV]; memset(cnt, 0, sizeof(cnt));
        for (size_t i = 0; i < total; i++) { int32_t v = res[i] + 32768; if (v < 0) v = 0; if (v >= MAXV) v = MAXV-1; cnt[v]++; }
        double h0 = 0; for (int i = 0; i < MAXV; i++) if (cnt[i]) { double p = (double)cnt[i]/total; h0 -= p*log2(p); }
        double nll_step = 0, nll_nostep = 0, var_step = 0, var_nostep = 0; size_t ns_step = 0, ns_nostep = 0, tail = 0;
        for (size_t i = 0; i < total; i++) {
            if (stepf[i]) { nll_step += nllv[i]; var_step += (double)res[i]*res[i]; ns_step++; }
            else { nll_nostep += nllv[i]; var_nostep += (double)res[i]*res[i]; ns_nostep++; }
            if (abs(res[i]) > 60) tail++;
        }
        printf("ql=%.2f qs=%.3f d=%.2f R=%.0f qstep=%.0f lam=%.2f K=%d adapt=%d | NLL=%.4f steprate=%.4f H0(res)=%.4f\n",
            tests[t].ql, tests[t].qs, tests[t].damp, tests[t].R, tests[t].qstep, tests[t].lam, tests[t].K, tests[t].adaptR, nll/total, (double)nstep/total, h0);
        printf("   step: nll=%.3f var=%.1f frac=%.4f | nostep: nll=%.3f var=%.1f frac=%.4f | tail(|r|>60)=%.5f\n",
            nll_step/ns_step, var_step/ns_step, (double)ns_step/total, nll_nostep/ns_nostep, var_nostep/ns_nostep, (double)ns_nostep/total, (double)tail/total);
    }
    return 0;
}
