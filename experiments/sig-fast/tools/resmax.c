#include "ontr.h"
#include <stdio.h>
#include <stdlib.h>
static const uint16_t WTAB[64] = {
    2,2,2,2,2,2,3,3,3,3,3,4,4,5,5,6,7,8,9,11,13,16,19,23,29,35,43,53,64,78,94,112,
    130,150,169,186,202,215,226,234,241,245,249,251,253,254,255,255,
    255,256,256,256,256,256,256,256,256,256,256,256,256,256,256,256};
int main(int argc,char**argv){
    Ontr o=ontr_load(argc>1?argv[1]:"corpora/signal_subset.ontr");
    uint64_t n2047=0,n511=0,n32767=0,tot=0; int32_t mx=0;
    for(uint64_t r=0;r<o.n_reads;r++){
        const int16_t*s=o.reads[r].samples; uint32_t n=o.reads[r].n;
        if(n==0) continue;
        int32_t level=(int32_t)s[0]<<8; int age=100, act=256;
        for(uint32_t i=1;i<n;i++){
            int32_t x=(int32_t)s[i]<<8;
            int32_t ri=(int32_t)s[i]-((level+128)>>8);
            int32_t rr=x-level;
            int a=ri<0?-ri:ri;
            int wi=a<63?a:63; int w=WTAB[wi]; int32_t g=96+((w*160)>>8);
            level=level+(int32_t)(((int64_t)rr*g)>>8);
            act+=((a<<4)-act)>>3;
            if(w>128) age=0; else if(age<65535) age++;
            tot++;
            if(a>511) n511++;
            if(a>2047) n2047++;
            if(a>32767) n32767++;
            if(a>mx) mx=a;
        }
    }
    printf("tot=%llu >511=%llu (%.5f) >2047=%llu (%.5f) >32767=%llu max=%d\n",
        (unsigned long long)tot,(unsigned long long)n511,(double)n511/tot,
        (unsigned long long)n2047,(double)n2047/tot,(unsigned long long)n32767,mx);
    return 0;
}
