/* Compile the external mixer in this target without changing its ABI.
 * Only the port can correlate a paused music voice with game updates. */
#define xr_apu_clock td_runtime_clock
#define xr_apu_mmio_create td_runtime_create
#include "xr_apu_mmio.c"
#undef xr_apu_clock
#undef xr_apu_mmio_create

extern uint32_t td_wma_generation(void);
XrApuMmio *xr_apu_mmio_create(XrMemory *m) {
    XrApuMmio *a=td_runtime_create(m);
    if(a)xr_apu_watch_ssl_pcm(a,0x46,td_wma_generation,44100);
    return a;
}

#ifdef TD_SSL_CHECK
#include <stdatomic.h>
#endif

extern unsigned td_impact_count(void);
extern unsigned td_update_count(void);

static bool td_can_resume(unsigned advancing,uint64_t age,bool locked,unsigned a,unsigned b) {
    return advancing>=3 && age>=4500 && !locked && xr_ssl_ready(a,b);
}

bool xr_apu_clock(XrApuMmio *a, XrApuClock *out) {
    if (!td_runtime_clock(a, out)) return false;
#ifdef TD_SSL_CHECK
    static atomic_flag checked=ATOMIC_FLAG_INIT;
    if (!atomic_flag_test_and_set(&checked)) {
        bool pass=td_can_resume(3,4500,false,0,8) && td_can_resume(3,4500,false,1,0) &&
            !td_can_resume(3,4500,true,0,8) && !td_can_resume(3,4500,false,0,0) &&
            !td_can_resume(2,4500,false,0,8) && !td_can_resume(3,4499,false,8,0);
        xr_telemetry_note("telemetry=td_resume_check pass=%u",(unsigned)pass);
    }
#endif
    static unsigned impacts, updates, advancing;
    static uint64_t flow, hit, last;
    static bool armed;
    const unsigned voice=0x46;
    unsigned particles=td_impact_count(), motion=td_update_count();
    uint64_t now=out->vp_frames;
    bool resumed=false;
    OSLockMutex(&a->lock);
    if (now<last || now-last>4500) {
        flow=hit=0;
        armed=false;
    }
    last=now;
    uint32_t va;
    if (!voice_addr(a,voice,&va)) {
        armed=false;
        flow=0;
        OSUnlockMutex(&a->lock);
        return true;
    }
    uint32_t state=vg(a,va,NV_PAVS_VOICE_PAR_STATE);
    bool active=(state & NV_PAVS_VOICE_PAR_STATE_ACTIVE_VOICE)!=0;
    bool paused=(state & NV_PAVS_VOICE_PAR_STATE_PAUSED)!=0;
    unsigned n0=a->ssl[voice][0]&255u, n1=a->ssl[voice][1]&255u;

    bool streaming=active && stream_format(vg(a,va,NV_PAVS_VOICE_CFG_FMT));
    if (!streaming) {
        flow=0;
        armed=false;
    } else if (!paused && xr_ssl_ready(n0,n1)) flow=now;

    // A primed menu voice has never been playing. A stopped guest does
    // not advance the race update. Neither should trigger recovery.
    if (particles!=impacts && flow && now-flow<=4500 && !armed) {
        hit=now;
        armed=true;
        advancing=0;
    }
    if (armed && (now-hit>15000 || (!paused && now-hit>3000))) armed=false;
    if (armed) {
        if (paused && motion!=updates) ++advancing;
        else advancing=0;
        if (td_can_resume(advancing,now-hit,a->voice_lock[voice],n0,n1)) {
            // Preserve bank ownership, notifier state, segment and phase.
            vs(a,va,NV_PAVS_VOICE_PAR_STATE,NV_PAVS_VOICE_PAR_STATE_PAUSED,0);
            a->streams[voice].primed=false;
            a->pcm_rate[voice].prefill_owner=0;
            resumed=true;
            armed=false;
            flow=0;
        }
    }
    impacts=particles;
    updates=motion;
#ifdef TD_LAN_STREAM
    PcmStream *s=&a->streams[voice];
    unsigned locked=a->voice_lock[voice], bank=s->bank, seg=s->seg;
    unsigned cursor=(unsigned)(s->cursor>>16), held=s->held;
    /* Window actual accepted source movement against monotonic time.
     * The AX ratio independently measures pitch, excluding silence. */
    static uint64_t start_ns;
    static XrSslPlayback base;
    XrSslPlayback total=a->pcm_rate[voice].total;
    uint64_t at=a->clock_last,elapsed=0,q=0,frames=0;
    unsigned waits=0,drains=0,reserves=0,single=0;
    if(!start_ns||at<start_ns||total.output_frames<base.output_frames||
       at-start_ns>=5000000000ull){
        if(start_ns&&at>=start_ns&&total.output_frames>=base.output_frames){
            elapsed=at-start_ns;
            q=total.source_q16-base.source_q16;
            frames=total.output_frames-base.output_frames;
            waits=total.prefill_periods-base.prefill_periods;
            drains=total.drains-base.drains;
            reserves=total.reserves-base.reserves;
            single=total.single_bank_starts-base.single_bank_starts;
        }
        base=total;
        start_ns=at;
    }
#endif
    OSUnlockMutex(&a->lock);
    if (resumed) xr_telemetry_note("telemetry=td_impact_resume voice=0046");
#ifdef TD_LAN_STREAM
    if(elapsed&&(frames||waits||drains||td_wma_generation())){
        double consumed=(double)q/65536.0;
        unsigned wall=(unsigned)(consumed*1e12/(44100.0*elapsed)+0.5);
        unsigned ratio=frames?(unsigned)(consumed*48000000.0/(44100.0*frames)+0.5):0;
        xr_telemetry_note("telemetry=td_tempo voice=0046 hz=44100 source_frames=%u ax_frames=%u "
                          "wall_ms=%u wall_milli=%u active_milli=%u prefill_periods=%u drains=%u reserves=%u single_bank_starts=%u",
                          (unsigned)(q>>16),(unsigned)frames,(unsigned)(elapsed/1000000),
                          wall,ratio,waits,drains,reserves,single);
    }
    extern void td_wma_progress(void);
    td_wma_progress();
    xr_telemetry_note("telemetry=td_stream voice=0046 active=%u paused=%u locked=%u "
                      "a=%u b=%u bank=%u seg=%u cursor=%u impacts=%u updates=%u held=%u",
                      (unsigned)active,(unsigned)paused,locked,n0,n1,bank,seg,cursor,particles,motion,held);
#endif
    return true;
}
