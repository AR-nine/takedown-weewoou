/* Retain the engine ABI and DMA reservation size for both the native
 * mesh record and the Kelvin fallback used by recorded command lists. */
extern _Bool td_renderer_submit(unsigned char *,const unsigned char *,unsigned,
                                unsigned,unsigned,unsigned,unsigned);
#include "recomp_types.h"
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
    return a<b ? (uintptr_t)(b-a)<an : (uintptr_t)(a-b)<bn;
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

uint32_t td_indexed(CPUContext *cpu,uint32_t frame,uint32_t cursor) {
    if(cpu->df || (cursor&3) || cursor<4096)return 0;
    XrMemory *mem=cpu->thread->memory;
    uint8_t *sp=xr_vector_span(cpu,frame-20,40,XR_ACCESS_WRITE);
    if(!sp || !xr_vector_span(cpu,frame-20,40,XR_ACCESS_READ))return 0;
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
    const uint32_t device=get32(sp+12);
    const uint8_t *dev=xr_vector_span(cpu,device,12,XR_ACCESS_READ);
    if(!dev || get32(dev)!=cursor)return 0;
    const uint8_t *global=NULL;
    if(wide) {
        global=xr_vector_span(cpu,0x35fb48,4,XR_ACCESS_READ);
        if(!global || get32(global)!=device || get32(dev+4)>UINT32_MAX-0x200u ||
            (uint64_t)cursor+before_tail+0x810 >= (uint64_t)get32(dev+4)+0x200)return 0;
    }
    /* No live kernel exports, wrapped ranges, forward aliasing, or
     * callbacks inside the copy. Check all spans before the first store. */
    const uint8_t *src=xr_ram_read_span(mem,base,2*n);
    uint8_t *out=xr_ram_span(mem,cursor,bytes+8);
    if(!src || !out || src+2*n>mem->ram+XR_KERNEL_DATA_BASE ||
       out+bytes+8>mem->ram+XR_KERNEL_DATA_BASE ||
       intersects(src,2*n,out,bytes+8) || intersects(sp,40,src,2*n) ||
       intersects(sp,40,out,bytes+8) || intersects(dev,12,out,bytes+8) ||
       intersects(dev,12,src,2*n) || intersects(dev,12,sp,40) ||
       (global && (intersects(global,4,out,bytes+8) || intersects(global,4,sp,40))))return 0;
    DrawTail t={cursor+before_tail,base+4*(prefix+middle),tail,middle};
#ifdef TD_RACE_CHECK
    bool compare=atomic_load(&samples[wide])<8 && !atomic_flag_test_and_set(&taken);
    if(compare)out=probe.packet;
#endif
    bool direct=false;
#ifdef TD_RACE_CHECK
    if(!compare)
#endif
        direct=td_renderer_submit(out,src,n,prim,bytes+8,get32(sp+24),get32(dev+8));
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
    /* Low bit tells the shared epilogue not to overwrite the trailer. */
    return (cursor+bytes)|(unsigned)direct;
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
