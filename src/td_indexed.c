/* Retain the engine ABI and DMA reservation size for both the native
 * mesh record and the Kelvin fallback used by recorded command lists. */
extern _Bool td_renderer_submit(unsigned char *,const unsigned char *,unsigned,
                                unsigned,unsigned,unsigned,unsigned);
extern _Bool td_renderer_entry(unsigned,unsigned);
#include "recomp_types.h"
#include "xr_indexed_draw.h"
#include "xr_telemetry.h"
#include <stdatomic.h>
#include <string.h>

static inline unsigned get32(const uint8_t *p) {
    return (unsigned)xr_ram_scalar_read(p,4);
}
static inline void put32(uint8_t *p,unsigned v) {
    xr_ram_scalar_write(p,4,v);
}
static inline int intersects(const uint8_t *a,unsigned an,const uint8_t *b,unsigned bn) {
    /* Validated, non-wrapping RAM windows. Both unsigned comparisons
     * lower to straight-line code even for different aperture aliases. */
    return ((uintptr_t)b-(uintptr_t)a<an) | ((uintptr_t)a-(uintptr_t)b<bn);
}

typedef struct {
    uint32_t cursor, source, words, bulk;
} DrawTail;

#ifdef TD_RACE_CHECK
/* Observe a real call once. The translated writer drives the device.
 * Compare the predicted packet and live stack/MMX state at its epilogue. */
static struct {
    _Atomic(CPUContext *) owner;
    uint32_t frame, start, end;
    DrawTail tail;
    uint8_t packet[2112], mm[64];
} probe;
static atomic_flag taken=ATOMIC_FLAG_INIT;
static atomic_uint samples[2];
#endif

static inline void pairs(uint8_t **dst,const uint8_t **src,unsigned words) {
    put32(*dst,0x40001800u|(words<<18));
    memcpy(*dst+4,*src,words*4);
    *dst+=4+words*4;
    *src+=words*4;
}

static uint32_t submit(CPUContext *cpu,uint32_t frame,uint32_t cursor,bool early) {
    if(cpu->df)return 0;
    XrMemory *mem=cpu->thread->memory;
    const unsigned below=early?44:20,stack_size=early?68:40;
    if(frame<4096+below)return 0;
    uint8_t *stack=xr_vector_span(cpu,frame-below,stack_size,XR_ACCESS_READ|XR_ACCESS_WRITE);
    if(!stack)return 0;
    uint8_t *sp=stack+below-20;
    const uint8_t *global=NULL;
    uint32_t device;
    uint8_t *clear_dirty=NULL;
    const unsigned dev_size=early?36:12;
    if(early) {
        if(!td_renderer_entry(get32(sp+24),get32(sp+40)))return 0;
        global=xr_vector_span(cpu,0x35fb48,12,XR_ACCESS_READ);
        /* Only skip 00359040 when its dirty mask, stream rebind and
         * FVF paths are all inert. Bits 31 and 5 pass through unchanged. */
        if(!global)return 0;
        unsigned dirty=get32(global+8);
        if((dirty&0x3fffff8fu)||((dirty&0x40)&&!(dirty&0x40000000u)))return 0;
        if(dirty&0x50){
            clear_dirty=xr_vector_span(cpu,0x35fb50,4,XR_ACCESS_WRITE);
            if(!clear_dirty)return 0;
        }
        device=get32(global);
    } else {
        device=get32(sp+12);
    }
    uint8_t *dev=xr_vector_span(cpu,device,dev_size,early?(XR_ACCESS_READ|XR_ACCESS_WRITE):XR_ACCESS_READ);
    if(!dev)return 0;
    const unsigned flags=get32(dev+8);
    if(early) {
        cursor=get32(dev);
        /* 00359066 exits before the FVF comparison for prebound
         * sectors (bit 30), including stale dev+20 values. */
        if((flags&0x1804) ||
           (!(get32(global+8)&0x40000000u)&&get32(dev+0x1c)!=get32(dev+0x20)) ||
           get32(dev+4)>UINT32_MAX-0x200u ||
           (uint64_t)cursor+0x824 >= (uint64_t)get32(dev+4)+0x200 ||
           /* The entire device header was checked on one page above. */
           intersects(global,12,dev,dev_size))return 0;
    }
    if((cursor&3) || cursor<4096 || get32(dev)!=cursor)return 0;
    const unsigned prim=get32(sp+28),n=get32(sp+32),base=get32(sp+36);
    if((prim!=5 && prim!=6) || n<3 || n>1022 || (prim==5&&n%3) ||
       (base&1) || base<4096)return 0;

    /* Align the main run to a cache line, without changing even the
     * zero-length headers used for aligned tails. Larger submissions
     * can publish partial PUTs and retain the game's refill path. */
    const unsigned align=((0u-(cursor+8))>>2)&7;
    const bool wide=n>=2*align+62;
    const unsigned prefix=wide&&align?align-1:0;
    const unsigned middle=wide?(((n/2-prefix+1)&~15u)-1):0;
    const unsigned tail=n/2-prefix-middle;
    const unsigned prefix_bytes=wide&&align?4*align:0;
    const unsigned before_tail=8+prefix_bytes+(wide?4+4*middle:0);
    const unsigned bytes=before_tail+4+4*tail+(n&1)*8;
    if(cursor>UINT32_MAX-bytes-8)return 0;
    if(wide) {
        if(!global)global=xr_vector_span(cpu,0x35fb48,4,XR_ACCESS_READ);
        if(!global || get32(global)!=device || get32(dev+4)>UINT32_MAX-0x200u ||
            (uint64_t)cursor+before_tail+0x810 >= (uint64_t)get32(dev+4)+0x200)return 0;
    }
    /* No live kernel exports, wrapped ranges, forward aliasing, or
     * callbacks inside the copy. Check all spans before the first store. */
    const uint8_t *src=xr_ram_read_span(mem,base,2*n);
    uint8_t *out=xr_ram_span(mem,cursor,bytes+8);
    if(!src || !out || src+2*n>mem->ram+XR_KERNEL_DATA_BASE ||
       out+bytes+8>mem->ram+XR_KERNEL_DATA_BASE ||
       intersects(src,2*n,out,bytes+8) || intersects(stack,stack_size,src,2*n) ||
       intersects(stack,stack_size,out,bytes+8) || intersects(dev,dev_size,out,bytes+8) ||
       intersects(dev,dev_size,src,2*n) || intersects(dev,dev_size,stack,stack_size) ||
       (global && (intersects(global,early?12:4,out,bytes+8) ||
                   intersects(global,early?12:4,stack,stack_size))))return 0;
    if(clear_dirty && intersects(clear_dirty,4,src,2*n))return 0;
    DrawTail t={cursor+before_tail,base+4*(prefix+middle),tail,middle};
#ifdef TD_RACE_CHECK
    if(early && atomic_load(&samples[wide])<8)return 0;
    bool compare=atomic_load(&samples[wide])<8 && !atomic_flag_test_and_set(&taken);
    if(compare)out=probe.packet;
#endif
    bool direct=false;
#ifdef TD_RACE_CHECK
    if(!compare)
#endif
        direct=td_renderer_submit(out,src,n,prim,bytes+8,get32(sp+24),flags|(early?0x800:0));
    if(early&&!direct)return 0;
    const uint8_t *mm_end=src+4*(prefix+middle);
    if(!direct) {
        put32(out,0x417fc); put32(out+4,prim);
        out+=8;
        if(prefix_bytes)pairs(&out,&src,prefix);
        if(wide)pairs(&out,&src,middle);
        pairs(&out,&src,tail);
        if(n&1) {
            put32(out,0x41808);
            put32(out+4,(unsigned)src[0]|((unsigned)src[1]<<8));
        }
    }
#ifdef TD_RACE_CHECK
    if(compare) {
        probe.frame=frame;probe.start=cursor;probe.end=cursor+bytes;
        probe.tail=t;
        memcpy(probe.mm,wide?mm_end-64:(const uint8_t *)cpu->mm,64);
        probe.owner=cpu;
        return 0;
    }
#endif
    put32(sp,cpu->thread->edi);
    put32(sp+28,t.cursor);
    put32(sp+32,t.words);
    if(wide) {
        memcpy(cpu->mm,mm_end-64,64);
        put32(sp+16,511);
        put32(sp+36,t.source);
    }
    if(early) {
        /* Recreate the live frame left by 00350000 and its inert
         * 00359040 stream check, including the frameless SEH link. */
        XrGuestThread *thread=cpu->thread;
        /* Commit the 00359040 dirty-bit clear only after every
         * possible fallback. It must remain visible to the next pass. */
        if(clear_dirty)put32(clear_dirty,get32(global+8)&~0x50u);
        put32(stack,thread->edi);
        put32(stack+4,thread->ebx);
        put32(stack+16,0x0035001bu);
        put32(stack+20,device);
        put32(sp+4,thread->esi);
        put32(sp+8,thread->ebx);
        put32(sp+12,device);
        put32(sp+20,thread->ebp);
        thread->ebp=cpu->seh_ebp=frame;
        thread->frame.eax=flags|0x800;
        thread->ecx=device;
        thread->frame.edx=flags;
        thread->frame.esp=frame+20;
        put32(dev,cursor+bytes+8);
    }
    /* Low bit tells the shared epilogue not to overwrite the trailer. */
    return (cursor+bytes)|(unsigned)direct;
}

uint32_t td_indexed(CPUContext *cpu,uint32_t frame,uint32_t cursor) {
    return submit(cpu,frame,cursor,false);
}

bool td_indexed_ready(CPUContext *cpu) {
    uint32_t top=cpu->thread->frame.esp;
    return top>=4 && submit(cpu,top-4,0,true)!=0;
}

/* Reserve only ordinary, linear, live DMA. The caller has already
 * completed stream binding, and remains responsible for publishing PUT. */
static uint8_t *live_span(CPUContext *cpu,unsigned device,unsigned cursor,
                          unsigned bytes,uint8_t **state) {
    if((cursor|device)&3u || cursor<4096 || cursor>UINT32_MAX-bytes ||
       device<4096 || device>UINT32_MAX-0xc58)return NULL;
    const uint8_t *global=xr_vector_span(cpu,0x35fb48,4,XR_ACCESS_READ);
    uint8_t *d=xr_vector_span(cpu,device,12,XR_ACCESS_READ|XR_ACCESS_WRITE);
    if(!global || get32(global)!=device || !d || get32(d)!=cursor ||
       (get32(d+8)&0x1804) || get32(d+4)>UINT32_MAX-0x200 ||
       cursor+bytes>=get32(d+4)+0x200)return NULL;
    XrMemory *mem=cpu->thread->memory;
    uint8_t *out=xr_ram_span(mem,cursor,bytes);
    if(!out || out+bytes>mem->ram+XR_KERNEL_DATA_BASE ||
       intersects(out,bytes,d,0xc58) || intersects(out,bytes,global,4) ||
       intersects(d,0xc58,global,4))return NULL;
    *state=d;
    return out;
}

static bool drawable(unsigned p,unsigned n) {
    if(!n || n>4095)return false;
    switch(p) {
    case 1:return true;
    case 2:return !(n%2);
    case 5:return !(n%3);
    case 6:case 7:return n>=3;
    case 8:return !(n%4);
    default:return false;
    }
}

/* Device DrawVertices at 0034FF88. A single first/count pair replaces
 * up to 16 consecutive ranges without changing the reserved DMA size. */
bool td_arrays(CPUContext *cpu,uint32_t sp,uint32_t cursor) {
    XrGuestThread *t=cpu->thread;
    const uint8_t *frame=xr_vector_span(cpu,sp,28,XR_ACCESS_READ);
    if(!frame)return false;
    unsigned caller=get32(frame+12),prim=get32(frame+16);
    unsigned first=get32(frame+20),n=get32(frame+24);
    if((caller!=0x001d7d49 && caller!=0x001e6483) ||
       !drawable(prim,n) || first>65536-n)return false;
    unsigned groups=(n+255)/256,words=4+groups,bytes=4*(words+1);
    uint8_t *dev,*out=live_span(cpu,t->ebx,cursor,bytes,&dev);
    if(!out || intersects(frame,28,out,bytes) || intersects(frame,28,dev,12))return false;
    unsigned meta=xr_mesh_meta(words,prim,n);
    put32(out,XR_NATIVE_ARRAY_TAG);
    put32(out+4,meta);
    put32(out+8,first);
    memset(out+12,0,bytes-16);
    put32(out+bytes-4,~meta);
    t->frame.eax=cursor+bytes;
    t->ecx=first+256*(groups-1);
    t->frame.edx=groups==1?prim:0;
    put32(dev,cursor+bytes);
    return true;
}

/* Rx non-indexed wrapper, after the material barrier and before D3D.
 * Preserve the successful device prologue's stack footprint for SEH. */
bool td_arrays_ready(CPUContext *cpu){
    XrGuestThread *t=cpu->thread;
    unsigned top=t->frame.esp;
    if(top<4096+24)return false;
    const uint8_t *global=xr_vector_span(cpu,0x35fb48,12,XR_ACCESS_READ);
    if(!global||(get32(global+8)&0x7fffffdfu))return false;
    unsigned device=get32(global);
    uint8_t *stack=xr_vector_span(cpu,top-24,40,XR_ACCESS_READ|XR_ACCESS_WRITE);
    const uint8_t *dev=xr_vector_span(cpu,device,36,XR_ACCESS_READ);
    if(!stack||!dev||get32(stack+24)!=0x001d7d49||get32(dev+28)!=get32(dev+32)||
       intersects(stack,40,dev,0xc58)||intersects(stack,40,global,12))return false;
    unsigned cursor=get32(dev);
    const uint8_t *block=xr_ram_read_span(t->memory,cursor,84);
    if(!block||intersects(stack,40,block,84))return false;
    unsigned saved=t->ebx;
    t->ebx=device;
    bool ok=td_arrays(cpu,top-12,cursor);
    t->ebx=saved;
    if(!ok)return false;
    put32(stack,0x0034ff41);put32(stack+4,device);put32(stack+8,0);
    put32(stack+12,t->edi);put32(stack+16,t->esi);put32(stack+20,saved);
    t->frame.esp=top+16;
    return true;
}

/* One live reservation, including long packed HUD and smoke strips.
 * Scatter layouts and multi-PUT packets stay on the device path. */
static uint32_t packed_inline(CPUContext *cpu,uint32_t frame,uint32_t cursor,
                              uint32_t ready) {
    if(cpu->df || frame<4096+60 || frame>UINT32_MAX-24)return 0;
    uint8_t *stack=xr_vector_span(cpu,frame-60,84,XR_ACCESS_READ|XR_ACCESS_WRITE);
    if(!stack)return 0;
    uint8_t *fp=stack+60;
    unsigned device=ready?ready:get32(fp-20),caller=get32(fp+4),prim=get32(fp+8),n=get32(fp+12);
    if((!ready && device!=cpu->thread->esi) || device>UINT32_MAX-0xc58 ||
       (caller!=0x001d7d6e && caller!=0x001e6292) || !drawable(prim,n))return 0;
    const uint8_t *layout=xr_vector_span(cpu,device+0xbc8,16,XR_ACCESS_READ);
    const uint8_t *runs=xr_vector_span(cpu,device+0xc54,4,XR_ACCESS_READ);
    uint8_t *gap=xr_vector_span(cpu,device+0xbd8,4,XR_ACCESS_WRITE);
    if(!layout || !runs || !gap || get32(runs)!=1 ||
       get32(layout+8)+get32(fp+20)!=0)return 0;
    unsigned stride=get32(layout),source=get32(fp+16)+get32(layout+4);
    if(!stride || stride>64 || get32(layout+12)!=stride ||
       n*stride>2047 || source<4096 || (source&3) ||
       source<get32(fp+16) || source>UINT32_MAX-4*n*stride)return 0;
    unsigned words=n*stride,size=words*4,bytes=size+20;
    XrMemory *mem=cpu->thread->memory;
    const uint8_t *src=xr_ram_read_span(mem,source,size);
    uint8_t *dev,*out=live_span(cpu,device,cursor,bytes,&dev);
    if(!out || !src || src+size>mem->ram+XR_KERNEL_DATA_BASE ||
       intersects(src,size,out,bytes) || intersects(dev,0xc58,src,size) ||
       intersects(dev,0xc58,stack,84) || intersects(stack,84,out,bytes) ||
       intersects(stack,84,src,size) || intersects(stack,84,mem->ram+0x35fb48,12) ||
       intersects(out,bytes,mem->ram+0x35fb48,12))return 0;
    unsigned meta=xr_mesh_meta(4+words,prim,n);
    put32(out,XR_NATIVE_INLINE_TAG);
    put32(out+4,meta);
    put32(out+8,stride);
    /* Common XYZRHW, color and UV sprites fit one 32-word copy. */
    if(words==32)memcpy(out+12,src,128);
    else if(words==28)memcpy(out+12,src,112);
    else if(words==24)memcpy(out+12,src,96);
    else if(words==16)memcpy(out+12,src,64);
    else memcpy(out+12,src,size);
    put32(out+12+size,0);
    put32(out+16+size,~meta);
    /* Preserve the per-call layout fixup and stack/ECX on entry to
     * 0034FEED. Its original epilogue owns the flag clear and PUT. */
    put32(gap,0);
    put32(dev+8,get32(dev+8)|0x800);
    put32(fp-16,device+0xbd4);
    put32(fp-12,0);
    put32(fp-8,n);
    put32(fp-4,1);
    put32(fp+8,source+size);
    put32(fp+12,0);
    put32(fp+20,n<=16?16:2047/stride);
    XrGuestThread *t=cpu->thread;
    if(ready) {
        put32(fp,t->ebp);
        put32(fp-20,device);
        put32(fp-24,t->ebx);
        put32(fp-28,t->esi);
        put32(fp-32,t->edi);
        put32(fp-36,0x34fd97);
        t->ebp=cpu->seh_ebp=frame;
    }
    if(words>=128) {
        /* 0034FCF0 aligns to 32 bytes then moves 16 dwords per MMX
         * burst. Its live register image excludes the scalar tail. */
        unsigned prefix=(0u-(cursor+12))&31u;
        unsigned end=prefix+((size-prefix)&~63u);
        memcpy(cpu->mm,src+end-64,64);
        put32(fp+16,cursor+12);
        put32(fp-36,n*stride);
        put32(fp-40,source);
        put32(fp-44,cursor+12);
        put32(fp-48,0x34fea6);
        put32(fp-52,frame);
        put32(fp-56,device);
        put32(fp-60,n*stride);
        t->ebp=cpu->seh_ebp=frame-52;
        t->ecx=size;
    } else {
        put32(fp+16,cursor+bytes-8);
        t->ecx=0;
    }
    if(ready) {
        put32(dev,cursor+bytes);
        t->frame.eax=get32(dev+8);
        t->frame.edx=t->frame.eax&~0x1800u;
        put32(dev+8,t->frame.edx);
        t->frame.esp=frame+24;
    }
    return cursor+bytes-8;
}

uint32_t td_inline(CPUContext *cpu,uint32_t frame,uint32_t cursor) {
    return packed_inline(cpu,frame,cursor,0);
}

/* Check the two actual dirty masks in 003591F0 before committing.
 * The CPU1 reader sees a self-contained record, never a guest pointer. */
bool td_inline_ready(CPUContext *cpu) {
    const uint8_t *global=xr_vector_span(cpu,0x35fb48,12,XR_ACCESS_READ);
    if(!global || (get32(global+8)&0x3fffffafu))return false;
    uint32_t device=get32(global),sp=cpu->thread->frame.esp;
    if(device<4096 || sp<4)return false;
    const uint8_t *dev=xr_vector_span(cpu,device,12,XR_ACCESS_READ);
    if(!dev || get32(dev)>=get32(dev+4))return false;
    return packed_inline(cpu,sp-4,get32(dev),device)!=0;
}

/* 00044170 writes all four groups into a single checked reservation.
 * The simulation emits only packed XYZ/color. Reuse the original group
 * header space as padding, keeping every subsequent DMA offset intact. */
uint8_t *td_points_begin(CPUContext *cpu,uint32_t cursor) {
    const uint8_t *global=xr_vector_span(cpu,0x35fb48,4,XR_ACCESS_READ);
    uint8_t *dev;
    return global?live_span(cpu,get32(global),cursor,0x1908*4,&dev):NULL;
}

uint32_t td_points_end(uint8_t *dst,uint32_t start,uint32_t past,unsigned runs) {
    if(!dst || runs>4 || past-start<12 || past-start>12+16*1600 ||
       (past-start-12)%16 || (!runs)!=(past-start==12))return start;
    if(!runs) {
        put32(dst,0x417fc);put32(dst+4,1);
        put32(dst+8,0x417fc);put32(dst+12,0);
        return start+16;
    }
    unsigned n=(past-start-12)/16,words=3+4*n+runs;
    unsigned meta=xr_mesh_meta(words,1,n);
    put32(dst,XR_NATIVE_INLINE_TAG);
    put32(dst+4,meta);
    put32(dst+8,4);
    /* The reserve includes at most four run separators. */
    for(unsigned k=0;k<runs;k++)put32(dst+12+16*n+4*k,0);
    put32(dst+4*words,~meta);
    return start+4*words+4;
}

void td_indexed_check(CPUContext *cpu,uint32_t frame,uint32_t end) {
#ifdef TD_RACE_CHECK
    if(probe.owner!=cpu || probe.frame!=frame)return;
    const DrawTail *t=&probe.tail;
    unsigned len=probe.end-probe.start;
    const uint8_t *p=xr_ram_read_span(cpu->thread->memory,probe.start,len);
    const uint8_t *sp=xr_vector_span(cpu,frame-20,40,XR_ACCESS_READ);
    int ok=end==probe.end && p && !memcmp(p,probe.packet,len) &&
           sp && get32(sp)==cpu->thread->edi && get32(sp+28)==t->cursor &&
           get32(sp+32)==t->words && get32(sp+36)==t->source &&
           (!t->bulk || get32(sp+16)==511) && !memcmp(probe.mm,cpu->mm,64);
    unsigned sample=atomic_fetch_add(&samples[!!t->bulk],1)+1;
    xr_telemetry_note("telemetry=td_draw_check wide=%u sample=%u bytes=%u match=%u",
                      !!t->bulk,sample,len,ok);
    probe.owner=NULL;
    atomic_flag_clear(&taken);
#else
    (void)cpu;(void)frame;(void)end;
#endif
}

/* 001D7040 is the material barrier used by every geometry wrapper.
 * Fuse the no-change case. A dirty setter can issue DMA, change the
 * guest stack or invalidate an earlier texture, so defer it as a unit. */
bool td_material_ready(CPUContext *cpu){
    XrGuestThread *t=cpu->thread;
    uint32_t sp=t->frame.esp;
    if(sp<4116)return false;
    /* The dirty queues and desired bindings share one mapped page.
     * Equality is endian-independent. Avoid swapping every stage just
     * to check the common clean path. */
    const uint8_t *units=xr_vector_span(cpu,0x75d940,0x240,XR_ACCESS_READ);
    if(!units)return false;
    const uint8_t *s=units+0x220;
    if(get32(s))return false;
    const uint8_t *bound=xr_vector_span(cpu,0x41aa34,16,XR_ACCESS_READ);
    if(!bound)return false;
    uint32_t dirty=0;
#pragma GCC unroll 4
    for(unsigned i=0;i<16;i+=4){
        uint32_t pending,want,current;
        memcpy(&pending,units+i,4);memcpy(&want,s+16+i,4);memcpy(&current,bound+i,4);
        dirty|=pending|(want^current);
    }
    if(dirty)return false;
    uint8_t *stack=xr_vector_span(cpu,sp-20,20,XR_ACCESS_WRITE);
    if(!stack)return false;
    uintptr_t off=stack-t->memory->ram;
    if((off<0x75de40&&off+20>0x75d2a0)||(off<0x41aa44&&off+20>0x41aa34))return false;
    xr_ram_scalar_write(stack,4,t->edi);
    xr_ram_scalar_write(stack+4,4,t->esi);
    xr_ram_scalar_write(stack+8,4,cpu->seh_ebp);
    xr_ram_scalar_write(stack+12,4,t->ebx);
    xr_ram_scalar_write(stack+16,4,t->ecx);
    t->frame.eax=xr_ram_scalar_read(s+28,4);
    t->frame.esp=sp+4;
    return true;
}
