#include "common.h"
#include "pod5_reader.h"
int main(int argc,char**argv){
    Corpus c=load_corpus(argv[1]);
    int chunk = argc>2?atoi(argv[2]):0; // 0 = whole read
    uint64_t total=0, samples=0;
    for(uint64_t r=0;r<c.n_reads;r++){
        uint32_t n=c.lens[r]; const int16_t *s=c.sigs[r];
        uint32_t off=0;
        while(off<n){
            uint32_t cn = chunk>0 && n-off>(uint32_t)chunk ? (uint32_t)chunk : (n-off);
            size_t cap=vbz_compress_bound(cn); uint8_t *out=malloc(cap);
            size_t key=(cn+7)/8; size_t sc=key+2*(size_t)cn; uint8_t *scratch=malloc(sc?sc:1);
            int64_t got=vbz_compress_into(s+off,cn,out,cap,scratch,sc);
            if(got<0){fprintf(stderr,"vbz fail read %llu\n",(unsigned long long)r);return 1;}
            total+=(uint64_t)got; samples+=cn;
            free(out); free(scratch); off+=cn;
        }
    }
    printf("vbz chunk=%d samples=%llu bytes=%llu bits/sample=%.5f\n",chunk,(unsigned long long)samples,(unsigned long long)total,total*8.0/(double)samples);
    return 0;
}
