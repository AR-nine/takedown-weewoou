// Diagnostic-only differential execution. Record one real call, then run
// translated arithmetic against the same reads. The replay never stores to
// guest memory or calls back into the game a second time.
#include <setjmp.h>

typedef struct {
    uint32_t reg[10], seh, mx;
    int top, cmp, dir;
    uint16_t control, cc;
    double fp[8];
    RecompMmx m[8];
    RecompXmm x[8];
} TdState;

static void td_state(CPUContext *c,TdState *s,bool restore) {
    for (unsigned i=0;i<10;i++) {
        uint32_t *p=xr_recomp_reg_ctx(c,i);
        if (restore) *p=s->reg[i]; else s->reg[i]=*p;
    }
#define COPY(k,v) do { if (restore) memcpy(&c->v,&s->k,sizeof s->k); \
                       else memcpy(&s->k,&c->v,sizeof s->k); } while(0)
    COPY(seh,seh_ebp); COPY(mx,mxcsr); COPY(top,fp_top); COPY(cmp,fp_cmp);
    COPY(dir,df); COPY(control,fp_control_word); COPY(cc,fp_cc);
    COPY(fp,fp_stack); COPY(m,mm); COPY(x,xmm);
#undef COPY
}

typedef struct {
    jmp_buf abort_replay;
    bool replay, full;
    unsigned pos, size, math_calls;
    uint8_t data[4*1024*1024];
    TdState before, after;
} TdTape;

static __attribute__((noinline)) void td_event(TdTape *t,uint32_t addr,int kind,void *value,size_t n) {
    uint32_t header[]={addr,(uint32_t)kind};
    if (t->full) return;
    if (t->pos+sizeof header+n>sizeof t->data) {
        if (t->replay) longjmp(t->abort_replay,1);
        t->full=true;
        return;
    }
    uint8_t *p=t->data+t->pos;
    t->pos+=sizeof header+n;
    if (!t->replay) {
        memcpy(p,header,sizeof header);
        memcpy(p+sizeof header,value,n);
    } else {
        if (t->pos>t->size || memcmp(p,header,sizeof header)) longjmp(t->abort_replay,1);
        if (kind>0) memcpy(value,p+sizeof header,n);
        else if (memcmp(value,p+sizeof header,n)) longjmp(t->abort_replay,2);
    }
}

static void td_boundary(TdTape *t,CPUContext *c,uint32_t addr,int mode) {
    TdState s={0};
    td_state(c,&s,false);
    td_event(t,addr,mode,&s,sizeof s);
    if (mode>0 && t->replay) td_state(c,&s,true);
}

#define TD_EDGE(addr,call) do { td_boundary(tape,_xr_cpu,addr,-100); \
    if (!tape->replay) { call; } td_boundary(tape,_xr_cpu,addr,100); } while(0)
#define TD_GET(a,T,expr) ({ uint32_t read_va=(a); T input={0}; \
    if (!tape->replay) input=(expr); \
    uint8_t in_bytes[sizeof(T)]; memcpy(in_bytes,&input,sizeof input); \
    td_event(tape,read_va,sizeof(T),in_bytes,sizeof input); \
    memcpy(&input,in_bytes,sizeof input); input; })
#define TD_PUT(a,v,T,expr) do { uint32_t write_va=(a); T output=(v); \
    uint8_t out_bytes[sizeof(T)]; memcpy(out_bytes,&output,sizeof output); \
    td_event(tape,write_va,-(int)sizeof(T),out_bytes,sizeof output); \
    if (!tape->replay) { expr; } } while(0)

#undef xr_recomp_fast_load
#undef xr_recomp_fast_store
#define xr_recomp_fast_load(a,n) TD_GET(a,TD_TYPE_##n,xr_recomp_fast_load_ctx(_xr_cpu,read_va,n))
#define TD_TYPE_1 uint8_t
#define TD_TYPE_2 uint16_t
#define TD_TYPE_4 uint32_t
#define TD_TYPE_8 uint64_t
#define xr_recomp_fast_store(a,n,v) TD_PUT(a,v,TD_TYPE_##n,xr_recomp_fast_store_ctx(_xr_cpu,write_va,n,output))
#undef MEM_READF
#undef MEM_READD
#undef MEM_WRITEF
#undef MEM_WRITED
#define MEM_READF(a) TD_GET(a,float,xr_cached_readf(_xr_cpu,read_va))
#define MEM_READD(a) TD_GET(a,double,xr_cached_readd(_xr_cpu,read_va))
#define MEM_WRITEF(a,v) TD_PUT(a,v,float,xr_cached_writef(_xr_cpu,write_va,output))
#define MEM_WRITED(a,v) TD_PUT(a,v,double,xr_cached_writed(_xr_cpu,write_va,output))

#undef TD_STREAM_GET
#undef TD_STREAM_PUT
#define TD_STREAM_GET(p,a,n) TD_GET(a,TD_TYPE_##n,td_read(_xr_cpu,td_stream_page(_xr_cpu,&(p),read_va),read_va,n))
#define TD_STREAM_PUT(p,a,n,v) TD_PUT(a,v,TD_TYPE_##n,td_write(_xr_cpu,td_stream_page(_xr_cpu,&(p),write_va),write_va,n,output))

#undef TD_FRAME_READ32
#undef TD_FRAME_READ16
#undef TD_FRAME_WRITE32
#undef TD_FRAME_WRITE16
#define TD_FRAME_READ32(a) TD_GET(a,uint32_t,td_read(_xr_cpu,page,read_va,4))
#define TD_FRAME_READ16(a) TD_GET(a,uint16_t,td_read(_xr_cpu,page,read_va,2))
#define TD_FRAME_WRITE32(a,v) TD_PUT(a,v,uint32_t,td_write(_xr_cpu,page,write_va,4,output))
#define TD_FRAME_WRITE16(a,v) TD_PUT(a,v,uint16_t,td_write(_xr_cpu,page,write_va,2,output))

#undef MMX_MEM
#undef MMX_STORE
#undef TD_VECTOR_LOAD
#undef TD_STACK_STORE
#define TD_VECTOR_LOAD(cache,a) TD_GET(a,RecompXmm,td_vector_load(_xr_cpu,&(cache),read_va))
#define TD_STACK_STORE(a,v) TD_PUT(a,v,RecompXmm,td_stack_store(_xr_cpu,&span_t_esp,write_va,output))
#undef XMM_MEM
#undef XMM_STORE
#undef XMM_LOAD_LOW
#undef XMM_STORE_LOW
#undef XMM_STORE_HIGH
#define MMX_MEM(a) TD_GET(a,RecompMmx,xr_mmx_load_ctx(_xr_cpu,read_va))
#define XMM_MEM(a) TD_GET(a,RecompXmm,xr_xmm_load_ctx(_xr_cpu,read_va))
#define MMX_STORE(a,v) TD_PUT(a,v,RecompMmx,xr_mmx_store_ctx(_xr_cpu,write_va,output))
#define XMM_STORE(a,v) TD_PUT(a,v,RecompXmm,xr_xmm_store_ctx(_xr_cpu,write_va,output))
#define XMM_LOAD_LOW(d,a) do { (d).u[0]=MEM_READ32(a); (d).u[1]=MEM_READ32((a)+4); } while(0)
#define XMM_STORE_HIGH(a,v) do { MEM_WRITE32(a,(v).u[2]); MEM_WRITE32((a)+4,(v).u[3]); } while(0)
#define XMM_STORE_LOW(a,v) do { MEM_WRITE32(a,(v).u[0]); MEM_WRITE32((a)+4,(v).u[1]); } while(0)
#define xr_mmx_store_pair(c,a,l,h) do { MMX_STORE(a,l); MMX_STORE((a)+8,h); } while(0)
#pragma GCC push_options
#pragma GCC optimize ("O1","fp-contract=off")
static void record_001CF153(TdTape *);
static void reference_001CF153(TdTape *);
static void record_001B23F0(TdTape *);
static void reference_001B23F0(TdTape *);
#include "td_checks.inc"
#pragma GCC pop_options

typedef void (*TdRun)(TdTape *);
static TdTape trace;
static atomic_flag busy=ATOMIC_FLAG_INIT;
static bool td_compare(unsigned va,unsigned sample,TdRun record,TdRun reference) {
    CPUContext *c=(xr_recomp_current)();
    TdTape *t=&trace;
    t->math_calls=0; t->pos=0; t->replay=false; t->full=false;
    td_state(c,&t->before,false);
    record(t);
    td_state(c,&t->after,false);
    t->size=t->pos; t->pos=0; t->replay=true;
    int result=setjmp(t->abort_replay);
    if (!result && !t->full) {
        td_state(c,&t->before,true);
        reference(t);
        TdState end={0};
        td_state(c,&end,false);
        if (t->pos!=t->size || memcmp(&end,&t->after,sizeof end)) result=3;
    }
    td_state(c,&t->after,true);
    bool parent=va==0x0003fa20u||va==0x001ad5e0u||va==0x001ad510u;
    /* Do not count an empty visibility list or skipped cubemap. */
    if(parent&&!result&&!t->full&&t->math_calls<(va==0x0003fa20u?6u:1u))return false;
    if (parent || sample==1 || sample==8 || result || t->full)
        xr_telemetry_note("telemetry=kernel_check va=%08x sample=%u result=%d pos=%u bytes=%u math=%u",
                          va,sample,t->full?4:result,t->pos,t->size,t->math_calls);
    return true;
}

#define TD_KERNEL(id) void sub_##id(void) { \
    td_game_event(0x##id); \
    static atomic_uint samples; \
    if (atomic_load(&samples)<8 && !atomic_flag_test_and_set(&busy)) { \
        if(td_compare(0x##id,atomic_load(&samples)+1,record_##id,reference_##id))atomic_fetch_add(&samples,1); \
        atomic_flag_clear(&busy); \
    } else fast_##id(); \
}
