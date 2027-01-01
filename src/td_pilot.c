/* Diagnostic executable only. The HAL input mutex serializes capture,
 * takeover and XID publication. VFS and presentation can run elsewhere. */
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include <strings.h>
#include <string.h>
#include <coreinit/time.h>
#include "xr_telemetry.h"

enum Phase { BOOT, INTRO, MENU, CAR, TUTORIAL, LOAD, DRIVE };
static atomic_uint phase, displayed;
static bool manual;
static int owner=-1;

void __real_xr_telemetry_vfs(bool,unsigned,const char *,uint32_t);
void __wrap_xr_telemetry_vfs(bool returned,unsigned ordinal,const char *path,uint32_t status) {
    __real_xr_telemetry_vfs(returned,ordinal,path,status);
    if (!returned || status || !path) return;
    const char *name=strrchr(path,'\\');
    name=name?name+1:path;
    if (!strcasecmp(name,"englis30.xmv") || !strcasecmp(name,"cri_rw30.xmv") ||
        !strcasecmp(name,"Titles30.xmv")) phase=INTRO;
    else if (!strcasecmp(name,"_femain.rws")) phase=MENU;
    else if (!strcasecmp(name,"CAR1.bgv")) phase=CAR;
    else if (!strcasecmp(name,"TrD_ENG.xmv")) phase=TUTORIAL;
    else if (!strcasecmp(name,"crash1.rws")) phase=LOAD;
    else if (phase==LOAD && (!strcasecmp(name,"ident0.awd") || !strcasecmp(name,"ident1.awd"))) phase=DRIVE;
}

void __real_xr_telemetry_heartbeat(uint64_t,unsigned,unsigned,bool,bool);
void td_stop_report(void);
void __wrap_xr_telemetry_heartbeat(uint64_t pcm,unsigned frames,unsigned shown,bool done,bool final) {
    displayed=shown;
    __real_xr_telemetry_heartbeat(pcm,frames,shown,done,final);
    td_stop_report();
}

static void td_take(int pad,uint32_t buttons,float x,float y,float u,float v) {
    if (buttons || x*x+y*y>0.01f || u*u+v*v>0.01f) {
        manual=true;
        owner=pad;
    }
}
#define TD_CAPTURE(p,s) td_take(p,(s).trigger|(s).hold,(s).leftStick.x,(s).leftStick.y,(s).rightStick.x,(s).rightStick.y)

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
    } else if (mode==INTRO || mode==TUTORIAL) {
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
