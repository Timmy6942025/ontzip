#include "common.h"
#include "pod5_reader.h"
int main(int argc,char**argv){
    char err[256]={0};
    pod5_layout *l=pod5_layout_open_path(argv[1],err,sizeof(err));
    if(!l){fprintf(stderr,"open: %s\n",err);return 1;}
    uint64_t nb=pod5_layout_num_blobs(l);
    uint64_t fb=0, fbs=0, rows=0, tot=0;
    for(uint64_t i=0;i<nb;i++){
        pod5_blob_info bi; if(pod5_layout_blob_info(l,i,&bi,err,sizeof(err))!=0){fprintf(stderr,"info: %s\n",err);return 1;}
        if(bi.samples==0) continue;
        rows++; tot+=bi.samples;
        if(bi.fallback){ fb++; fbs+=bi.samples; printf("fallback blob %llu samples=%u orig_len=%u kind=%u\n",(unsigned long long)i,bi.samples,bi.orig_len,bi.kind); }
    }
    printf("blobs=%llu rows=%llu samples=%llu fallback_blobs=%llu fallback_samples=%llu\n",(unsigned long long)nb,(unsigned long long)rows,(unsigned long long)tot,(unsigned long long)fb,(unsigned long long)fbs);
    pod5_layout_close(l);
    return 0;
}
