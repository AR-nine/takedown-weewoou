/* Cemu standalone test. Use synthetic bytes on a private test SD card. */
#include "td_pcm_ahead.h"
#include "native/audio/td_impact.h"
#include "td_assets.h"
#include "xr_apu_port.h"
#include "xr_mem2_pressure.h"
#include <whb/proc.h>
#include <whb/sdcard.h>
#include <coreinit/time.h>
#include <coreinit/thread.h>
#include <string.h>

enum { PACKETS=96, BYTES=65536 };
static uint8_t input[BYTES],head[BYTES],tail[BYTES];
static PcmRecord table[PACKETS+1];
static unsigned checks,failed,held,blocks;
#define CHECK(x) do { checks++; if(!(x))failed++; } while(0)

static void sfx_contract(void){
    uint8_t block[72];
    int16_t ref[128],got[129];
    uint32_t seed=0x01234567u;
    for(unsigned ch=1;ch<=2;ch++){
        unsigned n=36*ch,frames=64*ch;
        /* Sweep every possible index byte, random nibbles and predictor
         * clipping in both directions. Verify the 65th frame is untouched. */
        for(unsigned i=0;i<256;i++){
            for(unsigned j=0;j<n;j++){
                seed=1664525u*seed+1013904223u;
                block[j]=(uint8_t)(seed>>24);
            }
            block[2]=(uint8_t)i;
            if(ch==2)block[6]=(uint8_t)(255-i);
            got[frames]=0x5678;
            CHECK(xr_apu_decode_adpcm(block,n,ch,ref,frames)&&
                  xr_port_decode_adpcm(block,n,ch,got,frames)&&
                  !memcmp(got,ref,frames*sizeof(*ref))&&got[frames]==0x5678);
        }
        CHECK(!xr_port_decode_adpcm(block,n-1,ch,got,frames));
        CHECK(!xr_port_decode_adpcm(block,n,ch,got,frames-1));
    }
    CHECK(!xr_port_decode_adpcm(NULL,36,1,got,64));
    CHECK(!xr_port_decode_adpcm(block,36,1,NULL,64));
    CHECK(!xr_port_decode_adpcm(block,72,3,got,128));
}

static void exercise(FILE *f) {
    CHECK(td_asf_interior(128,7303,7303,65536,UINT32_MAX)==7296);
    CHECK(td_asf_interior(0,256,1024,8192,UINT32_MAX)==128);
    CHECK(td_asf_interior(8065,512,512,8192,UINT32_MAX)==0);
    CHECK(td_asf_interior(8192,512,512,8192,8448)==256);
    CHECK(td_asf_interior(0,512,512,0,UINT32_MAX)==0);
    CHECK(td_asf_interior(UINT32_MAX-63,512,512,8192,UINT32_MAX)==0);
    CHECK(td_asf_interior(0,512,128,8192,UINT32_MAX)==0);
    for(unsigned i=0;i<PACKETS;i++) {
        for(unsigned j=0;j<BYTES;j++)input[j]=(uint8_t)(i+j);
        table[i]=(PcmRecord){0,BYTES/4,td_crc32(input,BYTES)};
        CHECK(fwrite(input,1,BYTES,f)==BYTES);
    }
    table[PACKETS]=table[0]; /* missing last packet */
    rewind(f);
    TdPcmAhead *a=td_pcm_start(f,table,PACKETS+1);
    CHECK(a!=NULL);
    if(!a)return;
    for(unsigned i=0;i<PACKETS;i++) {
        unsigned cut=(i%5)*(BYTES/4);
        CHECK(td_pcm_take(a,i,head,cut,tail));
        for(unsigned j=0;j<BYTES;j++)input[j]=(uint8_t)(i+j);
        CHECK(!memcmp(head,input,cut)&&!memcmp(tail,input+cut,BYTES-cut));
    }
    CHECK(!td_pcm_take(a,PACKETS,head,BYTES,NULL));
    blocks=td_pcm_stats(a).blocks;
    CHECK(blocks>16 && blocks<PACKETS);
    CHECK(td_pcm_stop(a));

    /* Drain pinned 64 KiB packets in the same 2,048-frame chunks as
     * XMedia. Cross a full producer ring and switch back to the split
     * copy path for the last packet of each group. */
    rewind(f);
    a=td_pcm_start(f,table,PACKETS+1);
    CHECK(a!=NULL);
    if(a) {
        for(unsigned i=0;i<PACKETS;i++) {
            memset(head,0,BYTES);
            if(i%4==3) {
                CHECK(td_pcm_take(a,i,head,BYTES,NULL));
            } else {
                const uint8_t *view=td_pcm_peek(a,i);
                CHECK(view!=NULL);
                if(!view)break;
                CHECK(!td_pcm_peek(a,i+1)&&!td_pcm_take(a,i,head,BYTES,NULL));
                for(unsigned j=0;j<BYTES;j+=8192)
                    memcpy(head+j,view+j,8192);
                CHECK(td_pcm_peek(a,i)==view);
                td_pcm_release(a);
                td_pcm_release(a); /* a repeated release cannot skip data */
            }
            for(unsigned j=0;j<BYTES;j++)input[j]=(uint8_t)(i+j);
            CHECK(!memcmp(head,input,BYTES));
        }
        CHECK(!td_pcm_peek(a,PACKETS));
        CHECK(td_pcm_stop(a));
    }

    rewind(f);
    table[3].output^=1;
    a=td_pcm_start(f,table,PACKETS);
    CHECK(a!=NULL);
    if(a){
        CHECK(!td_pcm_take(a,1,head,BYTES,NULL));
        for(unsigned i=0;i<3;i++)CHECK(td_pcm_take(a,i,head,BYTES,NULL));
        memset(head,0x55,BYTES);
        CHECK(!td_pcm_take(a,3,head,BYTES,NULL)&&head[0]==0x55);
        CHECK(td_pcm_stop(a));
    }
    table[3].output^=1;
    rewind(f);
    a=td_pcm_start(f,table,PACKETS);
    CHECK(a!=NULL);
    if(a){
        for(unsigned i=0;i<400 && td_pcm_stats(a).ready<16;i++)
            OSSleepTicks(OSMillisecondsToTicks(5));
        CHECK(td_pcm_stats(a).ready==16);
        CHECK(td_pcm_peek(a,0)!=NULL && td_pcm_stats(a).ready==16);
        CHECK(td_pcm_stop(a)); /* producer blocked on a full ring */
    }
    rewind(f);
    table[0].frames=0xffffffffu;
    CHECK(!td_pcm_start(f,table,PACKETS)&&ftell(f)==0);
}
int main(void){
    WHBProcInit();
    td_cache_init();
    if(!WHBMountSdCard())return 1;
    char path[256];
    const char *sd=WHBGetSdCardMountPath();
    snprintf(path,sizeof path,"%s/td-pcm-%llx.tmp",sd,(unsigned long long)OSGetSystemTime());
    FILE *f=fopen(path,"w+b");
    CHECK(f!=NULL);
    XrMem2Pressure p={0};
    held=xr_mem2_press(&p);
    CHECK(held==512);
    CHECK(td_camera_contract());
    sfx_contract();
    if(f){exercise(f);fclose(f);remove(path);}
    xr_mem2_release(&p);
    snprintf(path,sizeof path,"%s/td-pcm-queue.txt",sd);
    FILE *out=fopen(path,"w");
    if(out){
        fprintf(out,"mem2_held_mib=%u\nblocks=%u\nchecks=%u\nfail=%u\n",held,blocks,checks,failed);
        fclose(out);
    }
    WHBUnmountSdCard();
    WHBProcShutdown();
    return failed!=0;
}
