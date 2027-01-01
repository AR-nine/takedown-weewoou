/* Cemu RPX. Wrap the resolved exports, including the ones used on the
 * normal path, so a permissive emulated Open cannot hide an order bug. */
#include <coreinit/dynload.h>
#include <h264.h>
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>
#include "td_h264.h"

static unsigned checks, fail, required, errors, success;
static void *area;
static char order[24], inject;
static unsigned pos;
#define CHECK(x) do { checks++; if (!(x)) fail++; } while (0)

void __wrap_xr_telemetry_note(const char *format, ...) {
    if(strstr(format,"td_h264_fallback"))errors++;
    if(strstr(format,"td_h264_begin"))success++;
}

static void record(char step,void *p) {
    if(pos+1<sizeof order)order[pos++]=step;
    order[pos]=0;
    CHECK(p && p==area && ((uintptr_t)p&255)==0);
}

#define FUNCTIONS(X) X(MemoryRequirement) X(InitParam) X(SetParam_FPTR_OUTPUT) \
    X(SetParam_OUTPUT_PER_FRAME) X(Open) X(Begin) X(End) X(Close)
#define DECLARE(n) static __typeof__(&H264DEC##n) real_##n;
FUNCTIONS(DECLARE)
#undef DECLARE

static H264Error trace_MemoryRequirement(int32_t profile,int32_t level,int32_t w,int32_t h,uint32_t *size) {
    CHECK(!pos && profile==66 && level==31 && w==640 && (h==352||h==480));
    order[pos++]='M';
    H264Error rc=real_MemoryRequirement(profile,level,w,h,size);
    required=rc?0:*size;
    CHECK(required>0);
    return rc;
}
static H264Error trace_InitParam(int32_t n,void *p) {
    area=p;
    record('I',p);
    CHECK(n>0 && (unsigned)n==required);
    return real_InitParam(n,p);
}
static H264Error trace_SetParam_FPTR_OUTPUT(void *p,H264DECFptrOutputFn fn) {
    record('F',p);
    CHECK(fn!=NULL);
    return real_SetParam_FPTR_OUTPUT(p,fn);
}
static H264Error trace_SetParam_OUTPUT_PER_FRAME(void *p,uint32_t value) {
    record('P',p);
    CHECK(value==1);
    if(inject=='P')return H264_ERROR_INVALID_PARAMETER;
    return real_SetParam_OUTPUT_PER_FRAME(p,value);
}
static H264Error trace_Open(void *p) {
    record('O',p);
    CHECK(!strcmp(order,"MIFPO"));
    if(inject=='O')return (H264Error)0x01050000;
    return real_Open(p);
}
static H264Error trace_Begin(void *p) {
    record('B',p);
    if(inject=='B')return H264_ERROR_GENERIC;
    return real_Begin(p);
}
static H264Error trace_End(void *p) {
    record('E',p);
    return real_End(p);
}
static H264Error trace_Close(void *p) {
    record('C',p);
    return real_Close(p);
}

extern __typeof__(OSDynLoad_FindExport) __real_OSDynLoad_FindExport;
OSDynLoad_Error __wrap_OSDynLoad_FindExport(OSDynLoad_Module mod,OSDynLoad_ExportType type,
                                             const char *symbol,void **address) {
    OSDynLoad_Error rc=__real_OSDynLoad_FindExport(mod,type,symbol,address);
    if(rc||!*address)return rc;
#define TRACE(n) if(!strcmp(symbol,"H264DEC" #n)){real_##n=(__typeof__(real_##n))*address;*address=(void *)trace_##n;}
    FUNCTIONS(TRACE)
#undef TRACE
    return rc;
}
static void run(unsigned height,char fault,const char *expect) {
    inject=fault;pos=0;order[0]=0;
    CHECK(td_h264_begin(640,height)==!fault);
    td_h264_close();
    td_h264_close();
    CHECK(!strcmp(order,expect));
}
int main(void) {
    WHBProcInit();
    CHECK(!td_h264_begin(641,352)&&!pos);
    run(480,'P',"MIFP");
    run(480,'O',"MIFPO");
    run(352,'B',"MIFPOBC");
    run(352,0,"MIFPOBEC");
    run(480,0,"MIFPOBEC");
    CHECK(errors==3 && success==2);
    if(WHBMountSdCard()){
        char path[256];
        snprintf(path,sizeof path,"%s/td-h264-order.txt",WHBGetSdCardMountPath());
        FILE *out=fopen(path,"w");
        if(out){
            fprintf(out,"sequence=%s\nstarted=%u\ninjected=%u\nchecks=%u\nfail=%u\n",
                    order,success,errors,checks,fail);
            fclose(out);
        }
        WHBUnmountSdCard();
    }
    WHBProcShutdown();
    return fail!=0;
}
