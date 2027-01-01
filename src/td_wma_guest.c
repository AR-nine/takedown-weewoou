/* Native adapter for locally audited WBND/ASF stereo streams. The original
 * demuxer and XMedia completion own I/O, SSL and event signalling. */
#include "xr_game_hle.h"
#include "xr_telemetry.h"
#define RECOMP_GENERATED_CODE
#define XR_RECOMP_CACHED_CONTEXT 1
#include "recomp_types.h"
#include <string.h>
static inline uint32_t load32(const uint8_t *p) {
    uint32_t word;
    memcpy(&word,p,4);
    return __builtin_bswap32(word);
}

extern void td_original_00302441(void);
extern void td_original_003028AD(void);
extern void td_original_0030297D(void);
extern void td_original_00302AFA(void);
extern void td_original_00302BC1(void);
extern void td_original_00302EF3(void);

#ifdef TD_NATIVE_WMA
#include <stdatomic.h>
#include <coreinit/time.h>
#include "wma_native.h"
#include "td_pcm_ahead.h"
static atomic_uint decode_total_us, decode_blocks, next_total_us, pcm_out_us;
/* The mixer only observes a token, never the decoder or guest RAM.
 * Reopening the same XMedia object creates a new source generation. */
static atomic_uint next_source, live_source;
extern void sub_00302284(void);

enum { TD_WMA_BLOCK=7431, TD_WMA_SLOTS=4 };
typedef struct {
    atomic_uint id;
    TDWma *codec;
    unsigned used, blocks, align, track, source, fragments, callbacks;
    uint8_t bytes[TD_WMA_BLOCK];
    bool drained,failed;
#ifdef TD_WMA_CHECK
    unsigned frames,different,max_error,nonzero,head,count;
    uint8_t reference[65536*4];
    int16_t window[16384][2];
    uint8_t pcm[2048*4];
#endif
} TdMusic;
static TdMusic td_music[TD_WMA_SLOTS];

/* Validate each mapped page once. Never treat MMIO as guest RAM. */
static uint8_t *td_music_ptr(CPUContext *cpu,uint32_t va,unsigned n,unsigned access) {
    if (!n || va<4096 || va>UINT32_MAX-(n-1)) return NULL;
    XrMemory *mem=cpu->thread->memory;
    uint8_t *p=xr_ram_scalar_ptr(mem,va,1,access);
    if(!p) return NULL;
    for (unsigned i=4096-(va&4095);i<n;i+=4096)
        if(xr_ram_scalar_ptr(mem,va+i,1,access)!=p+i) return NULL;
    return p;
}

static TdMusic *td_find_music(uint32_t id) {
    if(id)for(unsigned i=0;i<TD_WMA_SLOTS;i++)
        if(atomic_load(&td_music[i].id)==id)return &td_music[i];
    return NULL;
}

static uint32_t td_music_arg(CPUContext *_xr_cpu,unsigned offset) {
    uint8_t *args=td_music_ptr(_xr_cpu,g_esp,offset+4,XR_ACCESS_READ);
    return args?load32(args+offset):0;
}

static void td_music_end_source(TdMusic *m) {
    unsigned expected=m->source;
    if(expected)atomic_compare_exchange_strong(&live_source,&expected,0);
}
static void td_music_close(TdMusic *m) {
    if (!m) return;
    td_music_end_source(m);
    if(m->codec) td_wma_close(m->codec);
    m->codec=NULL;
    atomic_store(&m->id,0);
}

/* The XMedia object serializes calls per decoder. Only slot allocation is
 * shared across decoders. Reopening the same object must discard overlap. */
static void td_music_new(CPUContext *_xr_cpu,uint32_t id) {
    td_music_close(td_find_music(id));
    if(!td_music_ptr(_xr_cpu,id,0x160,XR_ACCESS_READ) ||
       MEM_READ16(id+0x28)!=2 || MEM_READ16(id+0x38)!=2 ||
       MEM_READ32(id+0x3c)!=34816 || MEM_READ16(id+0x40)!=15 || MEM_READ32(id+0x150)) return;
    unsigned rate=MEM_READ32(id+0x2c),avg=MEM_READ32(id+0x30),align=MEM_READ32(id+0x34);
    if (!align || align>TD_WMA_BLOCK) return;
    for(unsigned i=0;i<TD_WMA_SLOTS;i++) {
        TdMusic *m=&td_music[i];
        unsigned free_id=0;
        if(!atomic_compare_exchange_strong(&m->id,&free_id,UINT32_MAX))continue;
        m->align=align;
        m->codec=td_wma_open(rate,avg,align,2,34816,15);
        if(!m->codec){atomic_store(&m->id,0);return;}
        m->failed=m->drained=false;
        m->used=m->blocks=m->source=m->fragments=m->callbacks=0;
        /* Guest playlist entry selected by 001537C0, for diagnostics only. */
        const uint8_t *entry=td_music_ptr(_xr_cpu,0x4115e8u+0x554u,4,XR_ACCESS_READ);
        m->track=entry && align==TD_WMA_BLOCK?load32(entry):UINT32_MAX;
#ifdef TD_WMA_CHECK
        m->head=m->count=m->frames=m->different=m->max_error=m->nonzero=0;
#endif
        atomic_store(&m->id,id);
        xr_telemetry_note("telemetry=td_wma_open decoder=%08x block=%u track=%u",id,align,m->track);
        return;
    }
}

static bool td_music_append(TdMusic *m,const uint8_t *src,unsigned count) {
    if(!src || count>128 || count>m->align-m->used || m->drained)return false;
    memcpy(m->bytes+m->used,src,count);
    m->used+=count;
    if(m->used==m->align) {
        m->used=0;
        uint64_t start=OSGetSystemTime();
        int result=td_wma_feed(m->codec,m->bytes,m->align);
        uint64_t ticks=OSGetSystemTime()-start;
        atomic_fetch_add_explicit(&decode_total_us,(unsigned)OSTicksToMicroseconds(ticks),memory_order_relaxed);
        atomic_fetch_add_explicit(&decode_blocks,1,memory_order_relaxed);
        if (++m->blocks<=2 || !(m->blocks&63) || result<0)
            xr_telemetry_note("telemetry=td_wma_decode decoder=%08x packet=%u result=%d ready=%u us=%u",
                atomic_load(&m->id),m->blocks,result,td_wma_available(m->codec),(unsigned)OSTicksToMicroseconds(ticks));
        if (result<0) {
            td_music_end_source(m);
            return false;
        }
        if(!m->source && m->align==TD_WMA_BLOCK && m->track<44) {
            m->source=atomic_fetch_add(&next_source,1)+1;
            atomic_store(&live_source,m->source);
        }
    }
    return true;
}
#ifdef TD_WMA_CHECK
/* The original decoder consumes 128-byte fragments on demand. Buffer its
 * PCM until the corresponding complete ASF block has reached FFmpeg. */
/* Positive shift means FFmpeg produced more leading samples. Test offsets
 * on real signed data; no guest buffer is ever modified by the probe. */
static void td_music_alignment(TdMusic *m) {
    unsigned energy=0,score=UINT32_MAX; int shift=0;
    for(unsigned i=4096;i<12288;i+=23)
        energy+=(unsigned)__builtin_abs(m->window[i][0]);
    if(!energy)return;
    for(int delta=-4096;delta<=4096;delta+=32) {
        unsigned err=0;
        for(int i=4096;i<12288;i+=23)
            err+=(unsigned)__builtin_abs(m->window[i][0]-m->window[i+delta][1]);
        if(err<score) {score=err;shift=delta;}
    }
    unsigned diff=0,maxdiff=0;
    for(int i=4096;i<12288;i++) {
        unsigned error=(unsigned)__builtin_abs(m->window[i][0]-m->window[i+shift][1]);
        diff+=(error!=0);
        if(error>maxdiff)maxdiff=error;
    }
    xr_telemetry_note("telemetry=td_wma_alignment decoder=%08x shift=%d energy=%u error=%u different=%u max_error=%u",
        atomic_load(&m->id),shift,energy,score,diff,maxdiff);
}
static void td_music_compare(TdMusic *m,const uint8_t *pcm,unsigned n) {
    if(!pcm || n>65536-m->count){m->failed=true;return;}
    while(n) {
        unsigned at=(m->head+m->count)&65535, chunk=65536-at;
        if(chunk>n)chunk=n;
        memcpy(m->reference+4*at,pcm,4*chunk);
        m->count+=chunk; n-=chunk; pcm+=4*chunk;
    }
    while(m->count && td_wma_available(m->codec)){
        unsigned want=m->count>2048?2048:m->count;
        unsigned got=td_wma_read(m->codec,m->pcm,want);
        if(!got || got>want){m->failed=true;return;}
        for(unsigned i=0;i<got;i++) {
            const uint8_t *a=m->reference+4*m->head,*z=m->pcm+4*i;
            for(unsigned k=0;k<4;k+=2) {
                int ref=(int16_t)(a[k]|a[k+1]<<8);
                int val=(int16_t)(z[k]|z[k+1]<<8);
                if(!k && m->frames+i<16384){
                    m->window[m->frames+i][0]=(int16_t)ref;
                    m->window[m->frames+i][1]=(int16_t)val;
                    if(m->frames+i==16383)td_music_alignment(m);
                }
                unsigned delta=(unsigned)__builtin_abs(val-ref);
                if(delta>m->max_error)m->max_error=delta;
                m->different+=(delta!=0);
                m->nonzero+=(ref!=0);
            }
            m->head=(m->head+1)&65535;
        }
        m->count-=got;
        if(!m->frames || m->frames/32768!=(m->frames+got)/32768)
            xr_telemetry_note("telemetry=td_wma_check decoder=%08x frames=%u different=%u max_error=%u nonzero=%u",
                atomic_load(&m->id),m->frames+got,m->different,m->max_error,m->nonzero);
        m->frames+=got;
    }
}
#else
/* 001CE290 advances the XMedia ring by the bytes requested. Combine
 * complete, resident inner fragments into one contiguous read.
 * Never ask its 128-byte wrap scratch for a larger fragment. Leave the
 * first and last calls, special payloads, EOF and refills to XMedia. */
static unsigned td_music_span(CPUContext *_xr_cpu,TdMusic *m,uint32_t id) {
    if(!m->used || m->align!=TD_WMA_BLOCK || MEM_READ8(id+0x141) ||
       MEM_READ32(id+0x150) || MEM_READ32(id+0xd4))return 0;
    uint32_t reader=MEM_READ32(id+0xc4);
    const uint8_t *r=td_music_ptr(_xr_cpu,reader,0x50,XR_ACCESS_READ);
    if(!r || load32(r+4)!=1 || load32(r+0x48)!=0x001ce290u)return 0;
    uint32_t ring=load32(r+0x4c), off=MEM_READ32(id+0xcc);
    const uint8_t *q=td_music_ptr(_xr_cpu,ring,0x18,XR_ACCESS_READ);
    if(!q || off!=load32(q) || !td_music_ptr(_xr_cpu,ring,0x14,XR_ACCESS_WRITE))return 0;
    uint32_t pos=load32(q+8), available=load32(q+0x10), base=load32(q+0x14);
    uint32_t left=MEM_READ32(id+0xd8);
    if(pos>=0x40000 || available>0x40000 || available>UINT32_MAX-off ||
       !base || base>UINT32_MAX-0x40000)return 0;
    unsigned n=td_asf_interior(pos,left,m->align-m->used,0x40000,pos+available);
    if(n<256)return 0;
    const uint8_t *src=td_music_ptr(_xr_cpu,base+pos,n,XR_ACCESS_READ);
    if(!src)return 0;
    memcpy(m->bytes+m->used,src,n);
    m->used+=n;
    MEM_WRITE32(ring+8,(pos+n)&0x3ffff);
    MEM_WRITE32(ring,off+n);
    MEM_WRITE32(ring+0x10,available-n);
    MEM_WRITE32(id+0xcc,off+n);
    MEM_WRITE32(id+0xd8,left-n);
    return n/128;
}

/* Do not replay a consumed callback. A malformed block ends this packet
 * with the normal guest error path instead of duplicating filesystem I/O. */
static unsigned td_music_next(CPUContext *_xr_cpu,TdMusic *m,uint32_t id) {
    uint32_t saved=g_esp,si=g_esi,bp=g_seh_ebp;
    if(saved<512 || !td_music_ptr(_xr_cpu,saved-512,512,XR_ACCESS_WRITE) ||
       !td_music_ptr(_xr_cpu,id,0x160,XR_ACCESS_WRITE))return 2;
    if(m->failed)return 1;
    if(td_wma_available(m->codec))return 0;
    if(m->drained)return 6;
    unsigned status=1;
    uint32_t scratch=saved-160;
    g_esp=scratch;
    for(unsigned n=0;n<256;n++) {
        unsigned state=MEM_READ32(id+0xc8);
        /* The callback maps end-of-stream to an empty fragment. Advance
         * the ordinary ASF state explicitly to preserve the EOF status. */
        if(state==7 && !MEM_READ32(id+0xd8) && !MEM_READ32(id+0xd0) &&
           !MEM_READ8(id+0x141)) {
            state=8;
            MEM_WRITE32(id+0xc8,state);
        }
        if(state!=6 && state!=7) {
            g_esi=id;
            PUSH32(g_esp,0x003029b7);
            sub_00302284();
            if(g_eax==6) {
                td_music_end_source(m);
                if(td_wma_feed(m->codec,NULL,0)<0)break;
                m->drained=true;
                xr_telemetry_note("telemetry=td_wma_eof decoder=%08x blocks=%u partial=%u track=%u",id,m->blocks,m->used,m->track);
                status=td_wma_available(m->codec)?0:6;
                break;
            }
            if(g_eax){status=g_eax;break;}
        }
        if(state==7 && MEM_READ32(id+0xd8)>128)
            m->fragments+=td_music_span(_xr_cpu,m,id);
        MEM_WRITE32(id+0xc8,7);
        PUSH32(g_esp,scratch+8);
        PUSH32(g_esp,id);
        PUSH32(g_esp,scratch+4);
        PUSH32(g_esp,scratch);
        PUSH32(g_esp,0x003029df);
        td_original_00302BC1();
        m->callbacks++;
        unsigned count=MEM_READ32(scratch+4);
        if((g_eax!=0 && g_eax!=3) || !count || count>128 ||
           MEM_READ32(scratch)!=scratch+8 ||
           !td_music_append(m,td_music_ptr(_xr_cpu,scratch+8,count,XR_ACCESS_READ),count))break;
        if(td_wma_available(m->codec)){
            if(m->align==TD_WMA_BLOCK && (m->blocks<=2 || !(m->blocks&63)))
                xr_telemetry_note("telemetry=td_asf track=%u blocks=%u callbacks=%u batched=%u",
                                  m->track,m->blocks,m->callbacks,m->fragments);
            status=0;break;
        }
    }
    g_esp=saved;
    g_esi=si;
    g_seh_ebp=bp;
    if(status!=0 && status!=6)xr_telemetry_note("telemetry=td_wma_status decoder=%08x code=%u state=%u remaining=%u blocks=%u",id,status,MEM_READ32(id+0xc8),MEM_READ32(id+0xd8),m->blocks);
    if(status==1){
        td_music_end_source(m);
        m->failed=true;
        xr_telemetry_note("telemetry=td_wma_error decoder=%08x blocks=%u partial=%u track=%u",id,m->blocks,m->used,m->track);
    }
    return status;
}
#endif
#endif

/* Final XMedia callback 001CE260 -> 001CEA80 marks the stream 14.
 * A subsequent unpause must not resurrect it as a playing stream.
 * Leave packet ownership and the choice of next track to 00152F30. */
unsigned td_radio_finished(uint32_t radio,uint32_t stream) {
    XR_RECOMP_CONTEXT();
    if(radio!=0x4115e8u || (stream!=0x40b318u && stream!=0x40b584u) ||
       MEM_READ32(stream+0x24)!=14 || MEM_READ8(stream+0x2c)!=1 ||
       MEM_READ32(stream+0x4c)!=0)return 0;
    for(unsigned i=0;i<32;i++)
        if(MEM_READ32(stream+0x9c+4*i)==0x8000000au)return 0;
    xr_telemetry_note("telemetry=td_radio_eof track=%u stream=%08x",MEM_READ32(radio+0x554),stream);
    return 1;
}

void sub_00302441(void) {
#ifdef TD_NATIVE_WMA
    XR_RECOMP_CONTEXT();
    uint32_t slot=td_music_arg(_xr_cpu,4);
    if(td_music_ptr(_xr_cpu,slot,4,XR_ACCESS_READ))
        td_music_close(td_find_music(MEM_READ32(slot)));
#endif
    td_original_00302441();
}

void sub_003028AD(void) {
#ifdef TD_NATIVE_WMA
    XR_RECOMP_CONTEXT();
    uint32_t id=td_music_arg(_xr_cpu,4);
#endif
    td_original_003028AD();
#ifdef TD_NATIVE_WMA
    if(td_find_music(id) && td_music_ptr(_xr_cpu,id,0x160,XR_ACCESS_READ) &&
       MEM_READ32(id+0xc8)==3)td_music_new(_xr_cpu,id);
#endif
}

void sub_00302EF3(void) {
#ifdef TD_NATIVE_WMA
    XR_RECOMP_CONTEXT();
    uint32_t id=td_music_arg(_xr_cpu,4);
#endif
    td_original_00302EF3();
#ifdef TD_NATIVE_WMA
    if(!g_eax && td_music_ptr(_xr_cpu,id,0x160,XR_ACCESS_READ)) {
        xr_telemetry_note("telemetry=wma_format id=%08x ret=%x ver=%u rate=%u avg=%u align=%u ch=%u samples=%u flags=%u extra=%x",id,
            g_eax,MEM_READ16(id+0x28),MEM_READ32(id+0x2c),MEM_READ32(id+0x30),MEM_READ32(id+0x34),
            MEM_READ16(id+0x38),MEM_READ32(id+0x3c),MEM_READ16(id+0x40),MEM_READ32(id+0x150));
    }
    if(!g_eax)td_music_new(_xr_cpu,id);
#endif
}

void sub_00302BC1(void) {
#if defined(TD_NATIVE_WMA) && defined(TD_WMA_CHECK)
    XR_RECOMP_CONTEXT();
    TdMusic *m=td_find_music(td_music_arg(_xr_cpu,12));
    uint32_t data=td_music_arg(_xr_cpu,4),length=td_music_arg(_xr_cpu,8);
#endif
    td_original_00302BC1();
#if defined(TD_NATIVE_WMA) && defined(TD_WMA_CHECK)
    if(m && !m->failed && td_music_ptr(_xr_cpu,data,4,XR_ACCESS_READ) &&
       td_music_ptr(_xr_cpu,length,4,XR_ACCESS_READ)) {
        unsigned count=MEM_READ32(length);
        if(count && (count>128 || !td_music_append(m,td_music_ptr(_xr_cpu,MEM_READ32(data),count,XR_ACCESS_READ),count)))
            m->failed=true;
    }
#endif
}

void sub_0030297D(void) {
#if defined(TD_NATIVE_WMA) && !defined(TD_WMA_CHECK)
    XR_RECOMP_CONTEXT();
    uint32_t id=td_music_arg(_xr_cpu,4);
    TdMusic *m=td_find_music(id);
    if(m){
        uint64_t start=OSGetSystemTime();
        g_eax=td_music_next(_xr_cpu,m,id);
        atomic_fetch_add_explicit(&next_total_us,(unsigned)OSTicksToMicroseconds(OSGetSystemTime()-start),memory_order_relaxed);
        g_esp+=8;
        return;
    }
#endif
    td_original_0030297D();
}

void sub_00302AFA(void) {
#ifdef TD_NATIVE_WMA
    XR_RECOMP_CONTEXT();
    uint32_t id=td_music_arg(_xr_cpu,4);
    TdMusic *m=td_find_music(id);
    uint32_t dest=td_music_arg(_xr_cpu,8),right=td_music_arg(_xr_cpu,12),want=td_music_arg(_xr_cpu,16);
#ifdef TD_WMA_CHECK
    td_original_00302AFA();
    static unsigned report;
    if(report++<6)xr_telemetry_note("telemetry=wma_pcm id=%08x right=%x want=%u got=%u",id,right,want,g_eax);
    if(m && !m->failed && !right && g_eax && g_eax<=want && want<=2048)
        td_music_compare(m,td_music_ptr(_xr_cpu,dest,4*g_eax,XR_ACCESS_READ),g_eax);
    return;
#else
    if(m){
        uint8_t *pcm=!right && want<=2048?td_music_ptr(_xr_cpu,dest,4*want,XR_ACCESS_WRITE):NULL;
        if (!want) {g_eax=0;g_esp+=20;return;}
        if(!pcm || !td_music_ptr(_xr_cpu,id,0x160,XR_ACCESS_WRITE)) {
            xr_telemetry_note("telemetry=td_wma_error decoder=%08x dest=%08x right=%x want=%u",id,dest,right,want);
            td_music_end_source(m);
            m->failed=true;
        }
        uint64_t start=OSGetSystemTime();
        unsigned got=m->failed?0:td_wma_read(m->codec,pcm,want);
        atomic_fetch_add_explicit(&pcm_out_us,(unsigned)OSTicksToMicroseconds(OSGetSystemTime()-start),memory_order_relaxed);
        if(got)MEM_WRITE32(id+0x154,MEM_READ32(id+0x154)+got);
        g_eax=got;
        g_esp+=20;
        return;
    }
#endif
#endif
    td_original_00302AFA();
}

uint32_t td_wma_generation(void) {
#if defined(TD_NATIVE_WMA) && !defined(TD_WMA_CHECK)
    return atomic_load(&live_source);
#else
    return 0;
#endif
}

/* The LAN heartbeat supplies the denominator (presented frames).
 * Read counters modulo 2^32, across all concurrent decoders. */
void td_wma_progress(void) {
#ifdef TD_NATIVE_WMA
    xr_telemetry_note("telemetry=td_wma_cost packets=%u decode_total_us=%u next_total_us=%u pcm_out_us=%u",
        atomic_load_explicit(&decode_blocks,memory_order_relaxed),
        atomic_load_explicit(&decode_total_us,memory_order_relaxed),
        atomic_load_explicit(&next_total_us,memory_order_relaxed),
        atomic_load_explicit(&pcm_out_us,memory_order_relaxed));
#endif
}

bool td_wma_register(void){
    return xr_register_hle_hook(0x00302441u,sub_00302441) &&
           xr_register_hle_hook(0x003028adu,sub_003028AD) &&
           xr_register_hle_hook(0x00302ef3u,sub_00302EF3) &&
           xr_register_hle_hook(0x00302bc1u,sub_00302BC1) &&
           xr_register_hle_hook(0x0030297du,sub_0030297D) &&
           xr_register_hle_hook(0x00302afau,sub_00302AFA);
}
