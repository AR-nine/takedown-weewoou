#include "td_phase.h"
#ifdef TD_NATIVE_FIXTURE
#undef TD_TIMED
#define TD_TIMED(slot,expr) do{expr;}while(0)
#endif
/* Internal dispatch uses the attached context. Retain the public entry
 * and the original call frame for guest returns, exceptions and profiling. */
#define TD_NATIVE_ENTRY(id) \
    static void td_ctx_##id(CPUContext *); \
    void sub_##id(void){ XR_RECOMP_CONTEXT(); td_ctx_##id(_xr_cpu); } \
    static void td_ctx_##id(CPUContext *_xr_cpu)
#if XR_PROFILE_TOP10
#define TD_NATIVE_CALL(id) sub_##id()
#else
#define TD_NATIVE_CALL(id) td_ctx_##id(_xr_cpu)
#endif
static void td_ctx_00110AF0(CPUContext *);
static void td_ctx_002434C0(CPUContext *);

/* Preserve the return PC and the caller's two arguments at one native
 * boundary. No register synchronization or function table lookup. */
static inline void td_push_pair(CPUContext *_xr_cpu,uint32_t first,uint32_t second,uint32_t ret){
    uint8_t *p=esp>=4108?xr_vector_span(_xr_cpu,esp-12,12,XR_ACCESS_WRITE):NULL;
    if(!p){
        PUSH32(esp,second);PUSH32(esp,first);PUSH32(esp,ret);
        return;
    }
    xr_ram_scalar_write(p+8,4,second);
    xr_ram_scalar_write(p+4,4,first);
    xr_ram_scalar_write(p,4,ret);
    esp-=12;
}
