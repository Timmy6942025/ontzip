#include "common.h"
#include "pod5_reader.h"
int main(int argc,char**argv){
    char err[256]={0};
    pod5_layout *l=pod5_layout_open_path(argv[1],err,sizeof(err));
    if(!l){fprintf(stderr,"open: %s\n",err);return 1;}
    uint64_t nb=pod5_layout_num_blobs(l);
    FILE *f=fopen(argv[2],"wb");
    uint8_t *buf=malloc(300000*2+16);
    uint64_t tot=0;
    for(uint64_t i=0;i<nb;i++){
        pod5_blob_info bi; pod5_layout_blob_info(l,i,&bi,err,sizeof(err));
        if(bi.samples==0) continue;
        int64_t got=pod5_layout_blob_samples_bytes(l,i,buf,bi.samples*2,err,sizeof(err));
        if(got!=(int64_t)bi.samples*2){fprintf(stderr,"fail %llu: %s\n",(unsigned long long)i,err);return 1;}
        fwrite(buf,1,got,f); tot+=bi.samples;
    }
    fclose(f);
    printf("wrote %llu samples\n",(unsigned long long)tot);
    return 0;
}
