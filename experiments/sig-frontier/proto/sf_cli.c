#include "sf_codec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static double now_sec(void){struct timespec ts;clock_gettime(CLOCK_MONOTONIC,&ts);return ts.tv_sec+ts.tv_nsec*1e-9;}
int main(int argc,char**argv){
    if(argc<2){fprintf(stderr,"usage: sf_cli selftest <model> | enc_ontr|dec_ontr|enc_pod5|dec_pod5 <in> <out> <model> [threads] [lr] [decay]\n");return 1;}
    if(strcmp(argv[1],"selftest")==0){int rc=sf_selftest(argv[2]);printf("selftest: %s\n",rc==0?"OK":"FAIL");return rc==0?0:1;}
    if(argc<5){fprintf(stderr,"need in out model\n");return 1;}
    const char *in=argv[2],*out=argv[3],*model=argv[4];
    int threads=argc>5?atoi(argv[5]):8;
    double lr=argc>6?atof(argv[6]):0.003, decay=argc>7?atof(argv[7]):0.0;
    SfStats st; memset(&st,0,sizeof(st));
    double t0=now_sec(); int rc=-1;
    if(strcmp(argv[1],"enc_ontr")==0) rc=sf_encode_ontr(in,model,out,threads,lr,decay,&st);
    else if(strcmp(argv[1],"dec_ontr")==0) rc=sf_decode_ontr(in,out,threads,lr,decay,&st);
    else if(strcmp(argv[1],"enc_pod5")==0) rc=sf_encode_pod5(in,model,out,threads,lr,decay,&st);
    else if(strcmp(argv[1],"dec_pod5")==0) rc=sf_decode_pod5(in,out,threads,lr,decay,&st);
    else {fprintf(stderr,"bad cmd\n");return 1;}
    double t1=now_sec();
    if(rc!=0){fprintf(stderr,"FAILED rc=%d\n",rc);return 1;}
    double bps=st.samples?st.bytes*8.0/(double)st.samples:0;
    printf("%s: %s -> %s bytes=%llu samples=%llu bits/sample=%.5f rc=%llu eb=%llu model=%llu x0=%llu enc_s=%.2f dec_s=%.2f wall_s=%.2f rss_MB=%.1f\n",
        argv[1],in,out,(unsigned long long)st.bytes,(unsigned long long)st.samples,bps,
        (unsigned long long)st.rc,(unsigned long long)st.eb,(unsigned long long)st.model,(unsigned long long)st.x0,
        st.enc_s,st.dec_s,t1-t0,st.rss_mb);
    return 0;
}
