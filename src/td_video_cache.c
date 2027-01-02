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
    uint32_t key,selected,stream,w,h,config;
    uint8_t *first;
    unsigned first_bytes;
    unsigned pos,used,capacity;
    FILE *file;
    Timeline *index;
    uint8_t *au,*last,*history;
} v;

static bool hardware_frame;
bool td_movie_hardware(void){return hardware_frame;}
static void release_video(void){
    td_h264_close();
    if(v.file)fclose(v.file);
    free(v.index);free(v.au);free(v.last);free(v.history);
    v.file=NULL;v.index=NULL;v.au=v.last=v.history=NULL;
    v.used=v.capacity=v.pos=0;
    free(v.first);v.first=NULL;v.first_bytes=0;
}

static bool open_video(uint32_t key,unsigned w,unsigned h,const uint8_t *data,unsigned bytes){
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
    if(!ok||v.index->pic[0].bytes!=bytes||v.index->pic[0].crc!=td_xmv_crc(data,bytes))return false;
    snprintf(path,sizeof path,"video/%08x.264",key);
    v.file=td_cache_open(path);
    if(!v.file)return false;
    v.last=malloc(w*h*3/2);
    v.history=malloc(MAX_HISTORY);
    v.selected=key;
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
                                    v.selected,v.w,v.h,v.index->count);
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

/* Regional and shortened intros can share both name and first black
 * picture. Look up an alternate only after TWO source packets. The
 * TDV1 index and compressed AU checks still apply to every picture. */
static uint32_t alternative(const uint8_t *first,unsigned bytes,
                            const uint8_t *second,unsigned n){
    uint32_t sig[]={v.w,v.h,bytes,td_xmv_crc(first,bytes),n,td_xmv_crc(second,n)};
    uint32_t key=0,header[3];
    FILE *f=td_cache_open("video/variants.bin");
    if(f){
        if(fread(header,sizeof header,1,f)==1&&header[0]==0x54445632&&
           header[1]&&header[1]<=4096){
            unsigned size=header[1]*7*4;
            uint32_t *table=malloc(size);
            if(table&&fread(table,1,size,f)==size&&td_crc32((uint8_t *)table,size)==header[2]){
                for(unsigned i=0;i<header[1];i++){
                    const uint32_t *entry=table+7*i;
                    if(memcmp(sig,entry,sizeof sig))continue;
                    if(key){key=0;break;}
                    key=entry[6];
                }
            }
            free(table);
        }
        fclose(f);
    }
    static unsigned logs;
    if(logs++<16)
        xr_telemetry_note("telemetry=td_video_variant key=%08x selected=%08x width=%u height=%u bytes0=%u crc0=%08x bytes1=%u crc1=%08x",
                          v.key,key,v.w,v.h,bytes,sig[3],n,sig[5]);
    return key;
}

static void remember_first(const uint8_t *data,unsigned bytes){
    v.first=malloc(bytes);
    if(v.first){
        memcpy(v.first,data,bytes);
        v.first_bytes=bytes;
    }
}

bool td_decode_picture(uint32_t stream,unsigned w,unsigned h,unsigned config,
                       const uint8_t *data,unsigned bytes,uint8_t *dst[3]){
    hardware_frame=false;
    if(!data||!bytes||bytes%4||bytes>0x80000)return false;
    uint32_t key=td_video_key();
    if(key!=v.key||stream!=v.stream||w!=v.w||h!=v.h||config!=v.config){
        release_video();
        td_wmv_reset();
        v.key=key;v.stream=stream;v.w=w;v.h=h;v.config=config;
        if(key&&!open_video(key,w,h,data,bytes)){
            release_video();
            remember_first(data,bytes);
            return td_wmv_frame(stream,w,h,config,data,bytes,dst);
        }
    }
    /* Menu playback can rewind without reopening the XMV stream. Only
     * accept a verified restart, never feed a discontinuous P frame. */
    if(v.index&&v.pos&&v.index->pic[0].bytes==bytes&&
       v.index->pic[0].crc==td_xmv_crc(data,bytes)&&
       (v.index->pic[v.pos].bytes!=bytes||v.index->pic[v.pos].crc!=v.index->pic[0].crc)){
        uint32_t selected=v.selected;
        release_video();
        if(!open_video(selected,w,h,data,bytes)){release_video();td_wmv_reset();}
    }
    if(v.index&&v.pos==1&&(v.index->pic[1].bytes!=bytes||
       v.index->pic[1].crc!=td_xmv_crc(data,bytes))){
        /* The nominal first packet matched. Prime software from it before
         * testing another candidate so a miss can continue with this P. */
        unsigned n=v.index->pic[0].bytes;
        td_wmv_reset();
        bool primed=td_wmv_frame(stream,w,h,config,v.history+4,n,dst);
        uint8_t *history=v.history;
        v.history=NULL;
        release_video();
        if(primed)remember_first(history+4,n);
        free(history);
    }
    if(v.first){
        uint8_t *first=v.first;
        unsigned n=v.first_bytes;
        v.first=NULL;v.first_bytes=0;
        uint32_t alt=alternative(first,n,data,bytes);
        if(alt&&alt!=v.key&&open_video(alt,w,h,first,n)&&v.index->count>1&&
           v.index->pic[1].bytes==bytes&&v.index->pic[1].crc==td_xmv_crc(data,bytes)&&
           cached_picture(first,n,dst)){
            memcpy(v.history,&n,4);
            memcpy(v.history+4,first,n);
            v.used=n+4;v.pos=1;
            td_wmv_reset();
        }else release_video();
        free(first);
    }
    if(!v.index)return td_wmv_frame(stream,w,h,config,data,bytes,dst);
    /* Retain the original compressed GOP, not a second live decoder.
     * A failed mid-GOP SD read can rebuild WMV2 references from its I. */
    if(!(data[3]&0x80))v.used=0;
    if(bytes+4<=MAX_HISTORY-v.used&&cached_picture(data,bytes,dst)){
        memcpy(v.history+v.used,&bytes,4);
        memcpy(v.history+v.used+4,data,bytes);
        v.used+=bytes+4;
        hardware_frame=true;
        if(++v.pos==v.index->count){
            release_video();
            v.key=0;
        }
        return true;
    }
    Picture want=v.index->pic[v.pos];
    xr_telemetry_note("telemetry=td_video_fallback key=%08x at=%u got=%u crc=%08x expected=%u expected_crc=%08x history=%u io=%d",
        key,v.pos,bytes,td_xmv_crc(data,bytes),want.bytes,want.crc,v.used,ferror(v.file));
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
