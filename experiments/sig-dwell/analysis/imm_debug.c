#include "common.h"
int main() {
    Corpus c = load_corpus("/Users/Timothy/ontzip/corpora/signal_subset.ontr");
    int16_t *s = c.sigs[0]; uint32_t n = c.lens[0];
    double sigma = 12.0;
    double ql0=2, qs0=0.05, ql1=400, qs1=1, R=100, p_step=0.08, p_return=0.5;
    double R_eff = R * (sigma*sigma)/(12.0*12.0);
    double mu0 = 0.99, mu1 = 0.01;
    double l0 = s[0], sl0 = 0, Pll0 = R_eff, Pls0 = 0, Pss0 = 0.01;
    double l1 = s[0], sl1 = 0, Pll1 = R_eff*4, Pls1 = 0, Pss1 = 0.01;
    double bits = 0;
    for (uint32_t i = 0; i < 30; i++) {
        double x = s[i];
        double c0 = mu0*(1-p_step) + mu1*p_return;
        double c1 = mu0*p_step + mu1*(1-p_return);
        double w00 = mu0*(1-p_step)/c0, w10 = mu1*p_return/c0;
        double w01 = mu0*p_step/c1, w11 = mu1*(1-p_return)/c1;
        double ml0 = w00*l0 + w10*l1, msl0 = w00*sl0 + w10*sl1;
        double ml1 = w01*l0 + w11*l1, msl1 = w01*sl0 + w11*sl1;
        double mPll0 = w00*Pll0 + w10*Pll1, mPls0 = w00*Pls0 + w10*Pls1, mPss0 = w00*Pss0 + w10*Pss1;
        double mPll1 = w01*Pll0 + w11*Pll1, mPls1 = w01*Pls0 + w11*Pls1, mPss1 = w01*Pss0 + w11*Pss1;
        double pl0 = ml0 + msl0;
        double Pll0p = mPll0 + 2*mPls0 + mPss0 + ql0, Pls0p = mPls0 + mPss0, Pss0p = mPss0 + qs0;
        double pl1 = ml1;
        double Pll1p = mPll1 + ql1, Pls1p = 0, Pss1p = qs1;
        double e0 = x - pl0, S0 = Pll0p + R_eff;
        double e1 = x - pl1, S1 = Pll1p + R_eff;
        double L0 = exp(-0.5*e0*e0/S0)/sqrt(S0), L1 = exp(-0.5*e1*e1/S1)/sqrt(S1);
        double p0 = c0*L0, p1 = c1*L1, psum = p0+p1;
        double px = psum/2.5066282746310002;
        bits += -log2(px);
        if (i < 12) printf("i=%u x=%.0f pl0=%.2f S0=%.2f e0=%.2f pl1=%.2f S1=%.2f mu0=%.4f mu1=%.4f bits=%.3f\n", i, x, pl0, S0, e0, pl1, S1, mu0, mu1, -log2(px));
        mu0 = p0/psum; mu1 = p1/psum;
        double K0 = Pll0p/S0, Ks0 = Pls0p/S0;
        l0 = pl0 + K0*e0; sl0 = msl0 + Ks0*e0;
        Pll0 = (1-K0)*Pll0p; Pls0 = (1-K0)*Pls0p; Pss0 = Pss0p - Ks0*Pls0p; if (Pss0 < 1e-6) Pss0 = 1e-6;
        double K1 = Pll1p/S1;
        l1 = pl1 + K1*e1; sl1 = 0; Pll1 = (1-K1)*Pll1p; Pls1 = 0; Pss1 = Pss1p;
    }
    printf("bits first 30 = %.2f (%.3f bits/sample)\n", bits, bits/30);
    return 0;
}
