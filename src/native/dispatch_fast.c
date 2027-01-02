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
