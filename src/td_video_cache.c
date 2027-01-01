#include "td_video_cache.h"
#include "td_assets.h"
#include "td_h264.h"
#include "wmv_native.h"
#include "xr_telemetry.h"
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t bytes,crc,len,check; } Picture;
typedef struct { uint32_t magic,w,h,count; Picture pic[]; } Timeline;
enum { MAX_HISTORY=4*1024*1024, MAX_AU=2*1024*1024 };
static struct {
    uint32_t key,stream,w,h,config;
    unsigned pos,used,capacity;
    FILE *file;
    Timeline *index;
    uint8_t *au,*last,*history;
} v;

static void release_video(void){
    td_h264_close();
    if(v.file)fclose(v.file);
    free(v.index);free(v.au);free(v.last);free(v.history);
    v.file=NULL;v.index=NULL;v.au=v.last=v.history=NULL;
    v.used=v.capacity=v.pos=0;
}

static bool open_video(uint32_t key,unsigned w,unsigned h){
    char path[64];
    snprintf(path,sizeof path,"video/%08x.idx",key);
    FILE *f=td_cache_open(path);
    if(!f)return false;
    Timeline header;
    uint32_t check=0;
    bool ok=fread(&header,1,sizeof header,f)==sizeof header&&
        header.magic==0x54445631&&header.w==w&&header.h==h&&
        header.count&&header.count<=65536;
    if(ok){
        unsigned n=sizeof header+header.count*sizeof(Picture);
        v.index=malloc(n);
        if(v.index)*v.index=header;
        ok=v.index&&fread(v.index->pic,sizeof(Picture),header.count,f)==header.count&&
           fread(&check,4,1,f)==1&&td_crc32((const uint8_t *)v.index,n)==check;
    }
    fclose(f);
    if(!ok)return false;
    snprintf(path,sizeof path,"video/%08x.264",key);
    v.file=td_cache_open(path);
    if(!v.file)return false;
    v.last=malloc(w*h*3/2);
    v.history=malloc(MAX_HISTORY);
    return v.last&&v.history&&td_h264_begin(w,h);
}

static bool cached_picture(const uint8_t *data,unsigned bytes,uint8_t *dst[3]){
    Picture p=v.index->pic[v.pos];
    if(bytes!=p.bytes||td_xmv_crc(data,bytes)!=p.crc||p.len>MAX_AU)return false;
    if(p.len){
        if(v.capacity<p.len){
            void *more=realloc(v.au,p.len);
            if(!more)return false;
            v.au=more;v.capacity=p.len;
        }
        if(fread(v.au,1,p.len,v.file)!=p.len||td_crc32(v.au,p.len)!=p.check||
           !td_h264_frame(v.au,p.len,dst))return false;
        if(!v.pos)xr_telemetry_note("telemetry=td_video_cache key=%08x width=%u height=%u frames=%u",
                                    v.key,v.w,v.h,v.index->count);
    }else if(!v.pos)return false;
    if(!p.len||(v.pos+1<v.index->count&&!v.index->pic[v.pos+1].len)){
        uint8_t *last=v.last;
        for(unsigned i=0;i<3;i++){
            unsigned n=(v.w*v.h)>>(i?2:0);
            if(!p.len)memcpy(dst[i],last,n);
            else memcpy(last,dst[i],n);
            last+=n;
        }
    }
    return true;
}

bool td_decode_picture(uint32_t stream,unsigned w,unsigned h,unsigned config,
                       const uint8_t *data,unsigned bytes,uint8_t *dst[3]){
    uint32_t key=td_video_key();
    if(key!=v.key||stream!=v.stream||w!=v.w||h!=v.h||config!=v.config){
        release_video();
        td_wmv_reset();
        v.key=key;v.stream=stream;v.w=w;v.h=h;v.config=config;
        if(key&&!open_video(key,w,h))release_video();
    }
    if(!v.index||!bytes||bytes%4||bytes>0x80000)
        return td_wmv_frame(stream,w,h,config,data,bytes,dst);
    /* Retain the original compressed GOP, not a second live decoder.
     * A failed mid-GOP SD read can rebuild WMV2 references from its I. */
    if(!(data[3]&0x80))v.used=0;
    if(bytes+4<=MAX_HISTORY-v.used&&cached_picture(data,bytes,dst)){
        memcpy(v.history+v.used,&bytes,4);
        memcpy(v.history+v.used+4,data,bytes);
        v.used+=bytes+4;
        if(++v.pos==v.index->count){
            release_video();
            v.key=0;
        }
        return true;
    }
    xr_telemetry_note("telemetry=td_video_fallback key=%08x at=%u",key,v.pos);
    td_wmv_reset();
    for(unsigned i=0;i<v.used;){
        unsigned n;
        memcpy(&n,v.history+i,4);
        if(!td_wmv_frame(stream,w,h,config,v.history+i+4,n,dst))break;
        i+=4+n;
    }
    release_video();
    return td_wmv_frame(stream,w,h,config,data,bytes,dst);
}
