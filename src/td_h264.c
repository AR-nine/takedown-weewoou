#include "td_h264.h"
#include "xr_telemetry.h"
#include <coreinit/cache.h>
#include <coreinit/dynload.h>
#include <coreinit/memdefaultheap.h>
#include <h264.h>
#include <string.h>

/* No import relocation for h264.rpl. The same WUHB boots on systems
 * without that module or without the per-frame callback API. */
#define DEC_EXPORTS(X) \
    X(MemoryRequirement) X(InitParam) X(SetParam_FPTR_OUTPUT) \
    X(SetParam_OUTPUT_PER_FRAME) X(Open) X(Begin) X(SetBitstream) X(Execute) \
    X(End) X(Close)

enum { DEC_ALIGNMENT = 0x100, SURFACES = 3, INPUT_LIMIT = 2 * 1024 * 1024, PADDING = 256 };
static struct {
    OSDynLoad_Module module;
#define DECLARE(name) __typeof__(&H264DEC##name) name;
    DEC_EXPORTS(DECLARE)
#undef DECLARE
    __typeof__(&H264DECCheckMemSegmentation) check;
    void *work;
    uint8_t *input, *surface[SURFACES];
    unsigned width, height, capacity, number;
    bool opened, begun;
    unsigned callbacks, pitch;
    int status;
} dec;

void td_h264_close(void) {
    if (dec.begun) dec.End(dec.work);
    if (dec.opened) dec.Close(dec.work);
    for (unsigned i = 0; i < SURFACES; ++i)
        if (dec.surface[i]) MEMFreeToDefaultHeap(dec.surface[i]);
    if (dec.input) MEMFreeToDefaultHeap(dec.input);
    if (dec.work) MEMFreeToDefaultHeap(dec.work);
    if (dec.module) OSDynLoad_Release(dec.module);
    memset(&dec, 0, sizeof dec);
}

static bool failed(const char *phase, unsigned rc) {
    static unsigned messages;
    if (messages++ < 8)
        xr_telemetry_note("telemetry=td_h264_fallback phase=%s rc=%08x frame=%u callbacks=%u status=%d",
                          phase, rc, dec.number, dec.callbacks, dec.status);
    td_h264_close();
    return false;
}

/* Decoder-owned metadata expires when the callback returns. Only keep the
 * validated pitch of the buffer we supplied to this Execute. The cache
 * contains uncropped, progressive frames with one reference and no B frames. */
static void output(H264DecodeOutput *out) {
    ++dec.callbacks;
    if (!out || out->frameCount != 1 || !out->decodeResults) return;
    const H264DecodeResult *r = out->decodeResults[0];
    if (!r) return;
    dec.status = r->status;
    if ((r->status != 0 && r->status != 100) ||
        r->framebuffer != dec.surface[dec.number % SURFACES] ||
        r->width != (int)dec.width || r->height != (int)dec.height ||
        r->nextLine < r->width || (unsigned)r->nextLine > ((dec.width + 255u) & ~255u) ||
        (r->cropEnableFlag && (r->cropTop || r->cropBottom || r->cropLeft || r->cropRight))) return;
    dec.pitch = r->nextLine;
}

#define CALL(name, ...) do { \
    unsigned error = dec.name(__VA_ARGS__); \
    if (error) return failed(#name, error); \
} while (0)

/* Cafe checks the physical segment including the first byte past the
 * buffer. Keep rejected blocks live so retry cannot return the same page.
 * Cemu revisions without the optional export still use aligned MEM2. */
static void *decoder_memory(unsigned size) {
    unsigned align=4096;
    while(align<=size)align*=2;
    void *reject[3]={0}, *p=NULL;
    for(unsigned i=0;i<3;i++){
        p=MEMAllocFromDefaultHeapEx(size,i==1?(int)align:4096);
        if(!p)continue;
        unsigned rc=dec.check?dec.check(p,size):0;
        if(!rc)break;
        xr_telemetry_note("telemetry=td_h264_segment attempt=%u bytes=%u rc=%08x",i,size,rc);
        reject[i]=p;p=NULL;
    }
    for(unsigned i=0;i<3;i++)if(reject[i])MEMFreeToDefaultHeap(reject[i]);
    return p;
}

bool td_h264_begin(unsigned width, unsigned height) {
    td_h264_close();
    if (!width || !height || ((width | height) & 15) || width > 1280 || height > 720)
        return false;
    OSDynLoad_Module module = NULL;
    unsigned rc = OSDynLoad_Acquire("h264.rpl", &module);
    if (rc || !module) return failed("module", rc);
    dec.module = module;
#define RESOLVE(name) do { \
    void *fn = NULL; \
    rc = OSDynLoad_FindExport(module, OS_DYNLOAD_EXPORT_FUNC, "H264DEC" #name, &fn); \
    if (rc || !fn) return failed("export_" #name, rc); \
    dec.name = (__typeof__(dec.name))fn; \
} while (0);
    DEC_EXPORTS(RESOLVE)
#undef RESOLVE
    uint32_t bytes = 0;
    CALL(MemoryRequirement, 66, 31, width, height, &bytes);
    if (!bytes || bytes > 192u * 1024 * 1024) return failed("requirement", bytes);
    dec.width = width;
    dec.height = height;
    dec.capacity = ((width + 255u) & ~255u) * height * 3 / 2;
    void *check=NULL;
    if(!OSDynLoad_FindExport(module, OS_DYNLOAD_EXPORT_FUNC, "H264DECCheckMemSegmentation", &check))
        dec.check=(__typeof__(dec.check))check;
    dec.work = decoder_memory(bytes);
    dec.input = decoder_memory(INPUT_LIMIT + PADDING);
    if (!dec.work || !dec.input) return failed("allocation", bytes);
    if (((uintptr_t)dec.work | (uintptr_t)dec.input) & (DEC_ALIGNMENT-1))
        return failed("alignment", bytes);
    for (unsigned i = 0; i < SURFACES; ++i) {
        dec.surface[i] = decoder_memory(dec.capacity);
        if (!dec.surface[i] || ((uintptr_t)dec.surface[i] & (DEC_ALIGNMENT-1)))
            return failed("surface", dec.capacity);
        DCFlushRange(dec.surface[i], dec.capacity);
    }
    memset(dec.work,0,bytes);
    DCFlushRange(dec.work,bytes);
    xr_telemetry_note("telemetry=td_h264_workspace bytes=%u check=%u",bytes,dec.check!=NULL);
    CALL(InitParam, bytes, dec.work);
    /* Install both output parameters on the initialized work area.
     * An Open with no output callback failed on Cafe OS before frame 0. */
    CALL(SetParam_FPTR_OUTPUT, dec.work, output);
    CALL(SetParam_OUTPUT_PER_FRAME, dec.work, 1);
    CALL(Open, dec.work);
    dec.opened = true;
    CALL(Begin, dec.work);
    dec.begun = true;
    static unsigned reports;
    if (reports++ < 8)
        xr_telemetry_note("telemetry=td_h264_begin width=%u height=%u work_bytes=%u output_before_open=1",
                          width, height, bytes);
    return true;
}

/* Bound the unsigned Exp-Golomb fields needed for Baseline geometry.
 * A short or overlong field invalidates the entire header. */
typedef struct {
    uint8_t bytes[32];
    unsigned bit, end;
} Sps;

static unsigned bit(Sps *s) {
    if (s->bit >= s->end) { s->end = 0; return 0; }
    unsigned i = s->bit++;
    return (s->bytes[i / 8] >> (7 - i % 8)) & 1;
}

static unsigned ue(Sps *s) {
    unsigned zeros = 0, value = 1;
    while (!bit(s)) {
        if (!s->end || ++zeros > 15) { s->end = 0; return 0; }
    }
    while (zeros--) value = 2 * value + bit(s);
    return value - 1;
}

/* Avoid depending on GetImageSize, absent in some emulator builds.
 * Our encoder emits progressive Baseline, one reference and POC type
 * zero or two. Reject other syntax rather than guessing field offsets. */
static bool check_sps(const uint8_t *data, unsigned length) {
    if (length < 4 || data[0] != 66 || data[2] > 31) return false;
    Sps s = {0};
    for (unsigned i = 3; i < length && s.end / 8 < sizeof s.bytes; ++i) {
        if (i >= 5 && !data[i-1] && !data[i-2]) {
            if (data[i] == 1) break;
            if (data[i] == 3) continue;
        }
        s.bytes[s.end / 8] = data[i];
        s.end += 8;
    }
    if (ue(&s) > 31 || ue(&s) > 12) return false;
    unsigned poc = ue(&s);
    if (poc == 0) {
        if (ue(&s) > 12) return false;
    } else if (poc != 2) return false;
    if (ue(&s) > 1) return false;
    bit(&s); /* gaps_in_frame_num_value_allowed_flag */
    if ((ue(&s) + 1) * 16 != dec.width || (ue(&s) + 1) * 16 != dec.height ||
        !bit(&s)) return false;
    bit(&s); /* direct_8x8_inference_flag */
    return !bit(&s) && s.end; /* no crop */
}

/* Check the coded dimensions before the decoder sees an output buffer.
 * Annex B emulation prevention excludes start codes from the NAL payload.
 * A new SPS in a later access unit must match the same allocation. */
static bool check_stream(uint8_t *data, unsigned length) {
    bool configured = dec.number != 0;
    for (unsigned i = 2; i + 1 < length; ++i) {
        if (data[i] != 1 || data[i-1] || data[i-2]) continue;
        unsigned type = data[i+1] & 31;
        if (type == 1 || type == 5) return configured;
        if (type != 7) continue;
        if (!check_sps(data + i + 2, length - i - 2)) return false;
        configured = true;
    }
    return false;
}

bool td_h264_frame(const uint8_t *annex_b, unsigned length, uint8_t *dst[3]) {
    if (!dec.begun) return false;
    if (!annex_b || length < 5 || length > INPUT_LIMIT ||
        !dst || !dst[0] || !dst[1] || !dst[2]) return failed("input", length);
    memcpy(dec.input, annex_b, length);
    memset(dec.input + length, 0, PADDING);
    DCFlushRange(dec.input, length + PADDING);
    if (!check_stream(dec.input, length)) return failed("sps", length);
    dec.callbacks = dec.pitch = 0;
    dec.status = -1;
    uint8_t *picture = dec.surface[dec.number % SURFACES];
    CALL(SetBitstream, dec.work, dec.input, length, (double)dec.number);
    unsigned rc = dec.Execute(dec.work, picture);
    /* Some implementations return a nonzero completion code. Never
     * consume a delayed, failed or missing picture as this frame. */
    if (rc >= H264_ERROR_GENERIC || dec.callbacks != 1 || !dec.pitch)
        return failed("execute", rc);
    DCInvalidateRange(picture, dec.capacity);
    const unsigned w = dec.width, h = dec.height, pitch = dec.pitch;
    for (unsigned y = 0; y < h; ++y)
        memcpy(dst[0] + y * w, picture + y * pitch, w);
    for (unsigned y = 0; y < h / 2; ++y) {
        const uint8_t *uv = picture + (h + y) * pitch;
        uint8_t *u = dst[1] + y * (w / 2);
        uint8_t *v = dst[2] + y * (w / 2);
        for (unsigned x = 0; x < w / 2; ++x) {
            u[x] = uv[2*x];
            v[x] = uv[2*x+1];
        }
    }
    ++dec.number;
    return true;
}
