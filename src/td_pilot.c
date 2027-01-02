/* Diagnostic executable only. The HAL input mutex serializes capture,
 * takeover and XID publication. VFS and presentation can run elsewhere. */
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include <strings.h>
#include <string.h>
#include <coreinit/time.h>
#include "xr_telemetry.h"

#include "td_pilot_phase.h"
static atomic_uint phase, displayed;
#include "td_takeover.h"

void td_pilot_open(const char *name) {
    unsigned current=atomic_load(&phase),next;
    do {
        next=td_next_phase(current,name);
        if(next==current)return;
    } while(!atomic_compare_exchange_weak(&phase,&current,next));
}

void __real_xr_telemetry_heartbeat(uint64_t,unsigned,unsigned,bool,bool);
void td_stop_report(void);
void __wrap_xr_telemetry_heartbeat(uint64_t pcm,unsigned frames,unsigned shown,bool done,bool final) {
    displayed=shown;
    __real_xr_telemetry_heartbeat(pcm,frames,shown,done,final);
    td_stop_report();
}

static bool td_pilot(uint8_t *out) {
#ifdef TD_PILOT_CHECK
    static bool checked;
    if (!checked && !manual) {
        checked=true;
        td_take(-1,0,0.02f,0,0,0);
        bool pass=!manual;
        td_take(2,0,0,0,-0.4f,0);
        td_take(2,0,0,0,0,0);
        pass=pass && manual && owner==2;
        manual=false;
        td_take(-1,1,0,0,0,0);
        pass=pass && manual && owner==-1;
        manual=false;
        xr_telemetry_note("telemetry=td_takeover_check pass=%u",(unsigned)pass);
    }
#endif
    static unsigned prior,base;
    static uint64_t start;
    static bool announced;
    if (manual) {
        if (!announced) {xr_telemetry_note("telemetry=td_pilot manual=1 pad=%d",owner);announced=true;}
        return false;
    }
    unsigned mode=phase,frame=displayed;
    uint64_t now=OSGetSystemTime();
    if (mode!=prior) {
        prior=mode;start=now;base=frame;
        xr_telemetry_note("telemetry=td_pilot phase=%u presented=%u",mode,frame);
    }
    uint64_t ms=OSTicksToMilliseconds(now-start);
    if (mode==DRIVE) {
        unsigned offset=(frame-base)%640;
        out[4]=out[11]=255;
        int steer=offset>=370 && offset<410?24576:offset>=490 && offset<540?-22282:0;
        out[12]=(uint8_t)steer;out[13]=(uint16_t)steer>>8;
    } else if (mode==TUTORIAL) {
        /* Release the selection buttons before sending a fresh Start edge. */
        if (ms>=700 && (ms-700)%1800<500) out[2]|=16;
    } else if (mode==INTRO) {
        if (ms%3600<1650) {out[2]|=16;out[4]=255;}
    } else if (mode==MENU || mode==CAR) {
        unsigned delay=mode==MENU?8000:4000;
        if (ms>=delay && (ms-delay)%5800<2000) {
            if (mode==MENU && ms<delay+5800) out[2]|=16;
            else out[4]=255;
        }
    }
    return true;
}
#include "td_input.inc"
