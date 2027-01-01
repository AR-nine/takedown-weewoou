/* Only the GX2 owner calls the provider. The shared HAL retains the
 * immutable BC source and manages GX2 texture lifetime and synchronization. */
#include "td_assets.h"
#include "hal/gx2_material.h"
#include "xr_telemetry.h"
#include <coreinit/memdefaultheap.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t hash,format,width,height,length,source,pixels,crc;
} Level;

static struct {
    FILE *file;
    Level *levels;
    uint8_t *scratch;
    unsigned count,capacity,hits;
    bool attempted,geometry[3][13][13];
} cache;

static unsigned family(unsigned fmt){
    return fmt==12?0:fmt==14?1:fmt==15?2:3;
}
static bool power(unsigned x){return x&&x<=4096&&!(x&(x-1));}

static bool open_dictionary(void){
    FILE *f=td_cache_open("textures/textures.idx");
    if(!f)return false;
    uint32_t header[4];
    Level *table=NULL;
    if(fread(header,4,4,f)!=4||header[0]!=0x54445431||!header[1]||
       header[1]>65536||header[2]>0x7fffffffu)goto fail;
    unsigned count=header[1],size=header[2];
    table=malloc(count*sizeof(Level));
    if(!table||fread(table,sizeof(Level),count,f)!=count||
       td_crc32((const uint8_t *)table,count*sizeof(Level))!=header[3])goto fail;
    for(unsigned i=0;i<count;i++){
        const Level *l=table+i;
        unsigned k=family(l->format);
        if(k>=3||!power(l->width)||!power(l->height)||
           (i&&l->hash<table[i-1].hash)||((l->source|l->pixels)&255)||
           l->length!=(k?16u:8u)*((l->width+3)/4)*((l->height+3)/4)||
           l->source>size||l->length>size-l->source||
           l->pixels<l->source+l->length||l->pixels-l->source-l->length>=256||
           l->pixels>size||4*l->width*l->height>size-l->pixels)goto fail;
        cache.geometry[k][__builtin_ctz(l->width)][__builtin_ctz(l->height)]=true;
    }
    fclose(f);
    f=td_cache_open("textures/textures.rgba");
    if(!f||fseek(f,0,SEEK_END)||ftell(f)!=(long)size)goto fail;
    cache.file=f;
    cache.count=count;
    cache.levels=table;
    xr_telemetry_note("telemetry=td_texture_index levels=%u bytes=%u",count,size);
    return true;
fail:
    if(f)fclose(f);
    free(table);
    return false;
}

static const uint8_t *lookup(const HalTexImage *m,size_t *bytes){
    if(!cache.attempted){
        cache.attempted=true;
        if(!open_dictionary())return NULL;
    }
    unsigned k=m->format-HAL_TEX_BC1;
    if(!cache.file||k>=3||!power(m->width)||!power(m->height)||
       !cache.geometry[k][__builtin_ctz(m->width)][__builtin_ctz(m->height)])return NULL;
    unsigned n=(k?16u:8u)*((m->width+3)/4)*((m->height+3)/4);
    if(m->length<n)return NULL;
    uint32_t hash=td_crc32(m->data,n);
    unsigned lo=0,hi=cache.count;
    while(lo<hi){
        unsigned mid=(lo+hi)/2;
        if(cache.levels[mid].hash<hash)lo=mid+1;
        else hi=mid;
    }
    for(unsigned i=lo;i<cache.count&&cache.levels[i].hash==hash;i++){
        const Level *l=cache.levels+i;
        if(family(l->format)!=k||m->width!=l->width||m->height!=l->height||l->length!=n)continue;
        unsigned offset=l->pixels-l->source,rgba=4*l->width*l->height,total=offset+rgba;
        if(total>8u*1024*1024)return NULL;
        if(total>cache.capacity){
            if(cache.scratch)MEMFreeToDefaultHeap(cache.scratch);
            cache.capacity=0;
            cache.scratch=MEMAllocFromDefaultHeapEx(total,256);
            if(!cache.scratch)return NULL;
            cache.capacity=total;
        }
        if(fseek(cache.file,l->source,SEEK_SET)||
           fread(cache.scratch,1,total,cache.file)!=total)return NULL;
        if(memcmp(m->data,cache.scratch,n))continue;
        uint8_t *pixels=cache.scratch+offset;
        if(td_crc32(pixels,rgba)!=l->crc)return NULL;
        *bytes=rgba;
        if(++cache.hits<=3||!(cache.hits&31))
            xr_telemetry_note("telemetry=td_texture_cache hits=%u fmt=%u width=%u height=%u",
                              cache.hits,l->format,l->width,l->height);
        return pixels;
    }
    return NULL;
}

void td_install_textures(void){hal_gx2_set_bc_provider(lookup);}
