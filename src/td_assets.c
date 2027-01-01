#include "td_assets.h"
#include <whb/sdcard.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>

FILE *td_cache_open(const char *relative) {
    const char *sd=WHBGetSdCardMountPath();
    if(!sd)return NULL;
    char path[256];
    int len=snprintf(path,sizeof path,"%s/wiiu/apps/takedown_weewoou/wiiu_cache/%s",sd,relative);
    return len>0 && (size_t)len<sizeof path ? fopen(path,"rb") : NULL;
}

static uint32_t crc_table[256];
void td_cache_init(void) {
    for(unsigned i=0;i<256;i++){
        uint32_t v=i;
        for(unsigned j=0;j<8;j++)v=(v>>1)^((v&1)?0xedb88320u:0);
        crc_table[i]=v;
    }
}
static inline uint32_t checksum(const uint8_t *data,unsigned n,unsigned order) {
    uint32_t crc=~0u;
    for(unsigned i=0;i<n;i++)crc=crc_table[(uint8_t)(crc^data[i^order])]^(crc>>8);
    return ~crc;
}
uint32_t td_crc32(const uint8_t *data,unsigned n){return checksum(data,n,0);}
uint32_t td_xmv_crc(const uint8_t *data,unsigned n){return checksum(data,n,3);}

static atomic_uint video_key;
uint32_t td_video_key(void){return atomic_load(&video_key);}
void td_pilot_open(const char *name) __attribute__((weak));
void __real_xr_telemetry_vfs(bool,unsigned,const char *,uint32_t);
void __wrap_xr_telemetry_vfs(bool returned,unsigned ordinal,const char *path,uint32_t status) {
    __real_xr_telemetry_vfs(returned,ordinal,path,status);
    if(!returned||status||!path)return;
    const char *name=path;
    for(const char *p=path;*p;p++)
        if(*p=='\\'||*p=='/')name=p+1;
    const char *ext=strrchr(name,'.');
    if(ext&&!strcasecmp(ext,".xmv")){
        unsigned key=2166136261u;
        for(const unsigned char *p=(const unsigned char *)name;*p;p++){
            unsigned c=*p;
            if(c>='A'&&c<='Z')c+=32;
            key=(key^c)*16777619u;
        }
        atomic_store(&video_key,key);
    }
    if(td_pilot_open)td_pilot_open(name);
}
