#include "core/engine.h"
#include <gx2/display.h>
#include <gx2/event.h>
#include <coreinit/thread.h>
#include <whb/sdcard.h>

GX2TVScanMode __real_GX2GetSystemTVScanMode(void);
BOOL __real_GX2WaitTimeStamp(OSTime target);

bool sd_option(const char *name){
    char path[384];
    const char *root=WHBGetSdCardMountPath();
    if(!root||snprintf(path,sizeof path,"%s/%s",root,name)>=(int)sizeof path)return false;
    FILE *f=fopen(path,"rb");
    if(!f)return false;
    fclose(f);
    return true;
}

GX2TVScanMode __wrap_GX2GetSystemTVScanMode(void){
    static GX2TVScanMode chosen;
    if(!chosen){
        GX2TVScanMode scan=__real_GX2GetSystemTVScanMode();
        chosen=scan==GX2_TV_SCAN_MODE_1080P&&!sd_option("native-720p.flag")
            ? GX2_TV_SCAN_MODE_1080P : GX2_TV_SCAN_MODE_720P;
        xr_telemetry_note("telemetry=native_scan detected=%u target=%u",scan,chosen);
    }
    return chosen;
}

/* The HAL checks retirement again on return. Never recycle a vertex stream
   just because a wait timed out. Retry the same timestamp, without adding
   another fence each time. Keep the HAL's fatal path for a real GPU stall. */
BOOL __wrap_GX2WaitTimeStamp(OSTime target){
    if(target<=0)return __real_GX2WaitTimeStamp(target);
    OSTime begin=OSGetSystemTime(),progress=begin,last=GX2GetRetiredTimeStamp();
    unsigned waits=0;
    while(last<target){
        __real_GX2WaitTimeStamp(target);
        OSTime now=OSGetSystemTime(),retired=GX2GetRetiredTimeStamp();
        waits++;
        if(retired>last)progress=now;
        last=retired;
        if(last>=target)break;
        if(now-progress>=(OSTime)OSSecondsToTicks(5)){
            xr_telemetry_note("telemetry=native_stall target=%lld retired=%lld waits=%u",
                (long long)target,(long long)last,waits);
            return FALSE;
        }
        OSSleepTicks(OSMicrosecondsToTicks(waits<4?500:2000));
    }
    if(waits>1)xr_telemetry_note("telemetry=native_retired target=%lld waits=%u us=%llu",
        (long long)target,waits,(unsigned long long)OSTicksToMicroseconds(OSGetSystemTime()-begin));
    return TRUE;
}
