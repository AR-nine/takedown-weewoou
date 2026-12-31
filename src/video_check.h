// Private Cemu fixture. Record four full YUV420 frames in a baseline run,
// then compare each plane in the native run before RGB conversion.
#include <stdio.h>
#include "xr_telemetry.h"
static bool td_reference(void){
    static int ref=-1;
    if(ref<0){
        FILE *f=fopen("/vol/external01/td-reference.flag","rb");
        ref=f!=NULL;
        if(f)fclose(f);
    }
    return ref!=0;
}
static void td_frame_check(CPUContext *_xr_cpu){
    static unsigned samples[2];
    unsigned cols=MEM_READ32(g_esp+4),rows=MEM_READ32(g_esp+8);
    static unsigned reports;
    if(reports++<2)xr_telemetry_note("telemetry=video_shape cols=%u rows=%u",cols,rows);
    unsigned slot=rows==22;
    if(cols!=40||(rows!=30&&rows!=22))return;
    static unsigned frames[2];
    static uint64_t first[2];
    if(samples[slot]>=4){
        unsigned n=frames[slot]++;
        if(!n)first[slot]=OSGetSystemTime();
        if(n==48&&!td_reference()){
            char path[80];
            snprintf(path,sizeof path,"/vol/external01/td-preview-%u.yuv",rows);
            FILE *out=fopen(path,"wb");
            if(out){
                for(unsigned plane=0;plane<3;plane++){
                    unsigned size=(cols*rows*256)>>(plane?2:0);
                    const uint8_t *pixels=xr_ram_span(_xr_cpu->thread->memory,
                        MEM_READ32(g_esp+12+plane*4),size);
                    if(!pixels||fwrite(pixels,1,size,out)!=size)break;
                }
                fclose(out);
            }
        }
        if(n&&!(n%8)){
            uint64_t ticks=OSGetSystemTime()-first[slot];
            xr_telemetry_note("telemetry=video_pace height=%u frames=%u elapsed_ms=%u",
                              rows*16,n,(unsigned)OSTicksToMilliseconds(ticks));
        }
        return;
    }
    // Skip flat lead-in frames. Neutral chroma alone is not evidence
    // that the luma reconstruction produced an image.
    unsigned pixels=cols*rows*256;
    const uint8_t *y=xr_ram_span(_xr_cpu->thread->memory,MEM_READ32(g_esp+12),pixels);
    if(!y)return;
    unsigned varied=0;
    for(unsigned i=0;i<pixels;i+=31)if(y[i]!=y[0]&&++varied==64)break;
    if(varied<64)return;
    unsigned sample=samples[slot]++;
    bool ref=td_reference();
    char name[96];
    snprintf(name,sizeof name,"/vol/external01/td-yuv-%u-%u.tmp",rows,sample);
    FILE *f=fopen(name,ref?"wb":"rb");
    bool ok=f!=NULL;
    uint32_t nz=0, changed=0, absolute=0, peak=0;
    for(unsigned plane=0;plane<3&&ok;plane++){
        unsigned width=cols*(plane?8:16),height=rows*(plane?8:16);
        uint32_t addr=MEM_READ32(g_esp+12+4*plane);
        const uint8_t *src=xr_ram_span(_xr_cpu->thread->memory,addr,width*height);
        if(!src){ok=false;break;}
        uint8_t buf[640];
        for(unsigned row=0;row<height&&ok;row++,src+=width){
            for(unsigned i=0;i<width;i++)nz|=src[i];
            ok=ref?fwrite(src,1,width,f)==width:
                fread(buf,1,width,f)==width;
            if(ok&&!ref)for(unsigned i=0;i<width;i++){
                unsigned error=src[i]>buf[i]?src[i]-buf[i]:buf[i]-src[i];
                changed+=error!=0;
                absolute+=error;
                if(error>peak)peak=error;
            }
        }
    }
    if(f&&fclose(f))ok=false;
    xr_telemetry_note("telemetry=video_check height=%u sample=%u reference=%u nonzero=%u ok=%u changed=%u abs=%u peak=%u complete=%u",
                      rows*16,sample,ref,nz!=0,ok&&nz&&!changed,changed,absolute,peak,ok);
}

#ifdef TD_NATIVE_WMV
/* The pre-conversion YUV comparison cannot catch a black RGB destination.
 * Capture the arguments before the callee pops its nine stack arguments. */
static void td_check_output(CPUContext *_xr_cpu){
    uint32_t sp=g_esp;
    unsigned w=MEM_READ32(sp+24),h=MEM_READ32(sp+28),pitch=MEM_READ32(sp+36);
    uint32_t dst=MEM_READ32(sp+32);
    uint32_t addr[3]={MEM_READ32(sp+12),MEM_READ32(sp+16),MEM_READ32(sp+20)};
    bool whole=MEM_READ32(sp)==0x002cdd3f && w==640 && (h==352||h==480) && pitch==2560;
    td_video_convert(_xr_cpu);
    static unsigned checked[2];
    if(!whole||checked[h==480]>=4)return;
    XrMemory *mem=_xr_cpu->thread->memory;
    const uint8_t *out=xr_ram_span(mem,dst,h*pitch);
    const uint8_t *y=xr_ram_span(mem,addr[0],w*h);
    const uint8_t *u=xr_ram_span(mem,addr[1],w*h/4),*v=xr_ram_span(mem,addr[2],w*h/4);
    if(!out||!y||!u||!v)return;
    uint8_t ref[5120];
    unsigned different=0,lit=0;
    for(unsigned row=0;row<h;row+=2){
        xr_yuv420_argb(y+row*w,u+row*w/4,v+row*w/4,w,2,w,w/2,ref,pitch);
        different+=memcmp(ref,out+row*pitch,sizeof ref)!=0;
        for(unsigned i=0;i<sizeof ref;i+=4)
            lit+=(ref[i]|ref[i+1]|ref[i+2])!=0;
    }
    if(!different&&lit<w)return;
    checked[h==480]++;
    xr_telemetry_note("telemetry=rgb_check height=%u lit=%u mismatch_pairs=%u",h,lit,different);
}
#undef TD_RUN_VIDEO
#define TD_RUN_VIDEO(id) do { if(0x##id==0x002CDA91u)td_check_output(_xr_cpu);else td_##id(_xr_cpu); } while(0)
#endif
