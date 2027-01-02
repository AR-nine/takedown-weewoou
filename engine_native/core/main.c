#include "engine.h"
#include <hal/gx2_wiiu.h>
#include <hal/input_wiiu.h>
#include <hal/audio_ax.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/event.h>
#include <coreinit/core.h>
#include <whb/proc.h>
#include <whb/sdcard.h>
atomic_bool quitting,loaded;
atomic_uint rpm,hitSerial;
static OSThread workers[2] __attribute__((aligned(64)));
static uint8_t stacks[2][256*1024] __attribute__((aligned(64)));
static OSEvent ready,kick;
static State sim;
static unsigned steps;
static int physics(int argc,void *argv){
    (void)argc;(void)argv;
    xr_telemetry_note("telemetry=physics core=%u",OSGetCoreId());
    for(;;){
        OSWaitEvent(&kick);
        if(atomic_load(&quitting))break;
        for(unsigned i=0;i<steps;i++){
            Pad p[2]={0};read_input(&sim,p);
            advance(&sim,p);
        }
        OSSignalEvent(&ready);
    }
    return 0;
}
static bool start(unsigned id,OSThreadEntryPointFn fn,OSThreadAttributes cpu){
    if(!OSCreateThread(workers+id,fn,0,NULL,stacks[id]+sizeof stacks[id],sizeof stacks[id],14,cpu))return false;
    OSResumeThread(workers+id);return true;
}
typedef struct {unsigned frames;uint64_t elapsed;} Bucket;
static void report(Bucket b,unsigned category){
    if(!b.frames||!b.elapsed)return;
    uint64_t us=OSTicksToMicroseconds(b.elapsed);
    if(!us)return;
    HalAudioAxStats ax=hal_audio_ax_stats();
    xr_telemetry_note("telemetry=native_profile mode=%u frames=%u us=%llu fps_x100=%u frame_us=%u ax_played=%llu ax_nonzero=%llu underruns=%u",
        category,b.frames,(unsigned long long)us,(unsigned)(100000000ull*b.frames/us),
        (unsigned)(us/b.frames),(unsigned long long)ax.delivered,(unsigned long long)ax.nonzero,hal_audio_ax_underruns());
}
static int run(void){
    OSInitEvent(&kick,FALSE,OS_EVENT_MODE_AUTO);OSInitEvent(&ready,FALSE,OS_EVENT_MODE_AUTO);
#ifdef NATIVE_LAN
    sim.pilot=true;
    sim.capture=sd_option("native-capture.flag");
#endif
    if(!start(1,physics,OS_THREAD_ATTRIB_AFFINITY_CPU2))return 4;
    xr_telemetry_note("telemetry=native_loop core=%u pilot=%u dt=1/60",OSGetCoreId(),sim.pilot);
    Bucket b[8]={0};
    uint64_t last=OSGetSystemTime(),account=last,credit=0,hz=OSSecondsToTicks(1);
    unsigned frames=0;
    int result=0;
    while(WHBProcIsRunning()){
        State snapshot=sim;
        uint64_t now=OSGetSystemTime();
        credit+=(now-last)*60;last=now;
        if(credit>4*hz)credit=4*hz;
        steps=credit/hz;credit%=hz;
        OSSignalEvent(&kick);
        bool ok=present(&snapshot);
        OSWaitEvent(&ready);
        if(!ok){result=5;break;}
        Bucket *stats=b+snapshot.mode;
        stats->frames++;
        uint64_t end=OSGetSystemTime();
        stats->elapsed+=end-account;account=end;
        if(++frames%120==0||(sim.mode!=snapshot.mode))report(*stats,snapshot.mode);
    }
    atomic_store(&quitting,true);OSSignalEvent(&kick);OSJoinThread(workers+1,NULL);
    return result;
}
int main(void){
    WHBProcInit();
    bool sd=WHBMountSdCard();
    begin_log();
    xr_telemetry_note("telemetry=native_init sd=%u",sd);
    int rc=1;
    hal_input_init();
    if(start(0,stream_thread,OS_THREAD_ATTRIB_AFFINITY_CPU0)){
        while(!atomic_load(&loaded)&&WHBProcIsRunning())OSSleepTicks(OSMillisecondsToTicks(5));
        if(atomic_load(&loaded)&&assets.count>=8&&hal_gx2_init()){
            rc=3;
            if(graphics_init()){
                rc=run();graphics_free();
            }
            hal_gx2_shutdown();
        }
        atomic_store(&quitting,true);OSJoinThread(workers,NULL);
    }
    release_assets();hal_input_shutdown();
    xr_telemetry_note("telemetry=native_exit rc=%d",rc);
    end_log();if(sd)WHBUnmountSdCard();WHBProcShutdown();
    return rc;
}
