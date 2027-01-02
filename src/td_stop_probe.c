/* Stop recovery and deferred LAN diagnostics for the blocking sound-buffer stop in 0020B590.
 * GetStatus runs inside DirectSound's critical section. Snapshot ordinary
 * RAM there and defer all logging to the existing heartbeat. */
#include <stdatomic.h>
#include <coreinit/time.h>
#include "xr_cafe_recomp_types.h"
#include "xr_telemetry.h"

typedef struct {
    uint32_t thread, object, polls, ms, status, flags, list, link, count;
    uint32_t handles[3], manager, busy, mapped, fmt, state;
} StopSample;

static atomic_flag gate = ATOMIC_FLAG_INIT;
static StopSample pending;
static struct {
    uint32_t thread, object, stack, polls;
    OSTime start;
    bool reported;
    uint32_t handle;
} stop_poll;

/* Never go through the guest fault or MMIO paths for a diagnostic read.
 * An unreadable field is reported as ffffffff. */
static uint32_t peek(XrMemory *m, uint32_t base, unsigned offset, unsigned width) {
    if (base < 4096 || base > UINT32_MAX - offset) return UINT32_MAX;
    const uint8_t *p = xr_ram_scalar_ptr(m, base + offset, width, XR_ACCESS_READ);
    return p ? (uint32_t)xr_ram_scalar_read(p, width) : UINT32_MAX;
}

void __real_sub_002FC090(void);
void __wrap_sub_002FC090(void) {
    XrGuestThread *t = xr_recomp_current()->thread;
    uint32_t sp = t->frame.esp, d = t->ecx;
    __real_sub_002FC090();

    /* Original RET 4 leaves the input stack bytes intact. Only sample
     * 0020B5EA -> 002F570D -> 002F4B40, never general playback queries. */
    XrMemory *m = t->memory;
    if (peek(m, sp, 28, 4) != 0x0020B5EA || peek(m, sp, 16, 4) != 0x002F570D ||
        peek(m, sp, 0, 4) != 0x002F4B40 || peek(m, sp, 4, 4) != sp + 56)
        return;
    uint32_t status = peek(m, sp, 56, 4);
    if (atomic_flag_test_and_set_explicit(&gate, memory_order_acquire)) return;
    if (status != 1 && status != 5) {
        if (stop_poll.thread == t->kthread && stop_poll.stack == sp) stop_poll.polls = 0;
    } else if (!stop_poll.polls || stop_poll.thread != t->kthread || stop_poll.stack != sp || stop_poll.object != d) {
        stop_poll.thread = t->kthread;
        stop_poll.stack = sp;
        stop_poll.object = d;
        stop_poll.start = OSGetSystemTime();
        stop_poll.polls = 1;
        stop_poll.reported = false;
        stop_poll.handle = peek(m,d,12,2);
    } else if ((++stop_poll.polls & 63u) == 0) {
        OSTime elapsed = OSGetSystemTime() - stop_poll.start;
        /* Only this blocking caller can retire the stale bit. The
         * DirectSound lock serializes object ownership, not FE state.
         * Leave grouped, busy, reallocated and active voices to the ISR. */
        if (elapsed >= OSMillisecondsToTicks(50) && status==1 &&
            peek(m,d,0x64,1)==1 && peek(m,d,0x12,2)==0x8101) {
            uint32_t h=stop_poll.handle, manager=peek(m,d,8,4);
            uint32_t vp=peek(m,0x300c28,0,4);
            if (h<256 && h==peek(m,d,12,2) && peek(m,manager,0x84,4)==0 &&
                peek(m,manager,0x88+4*h,4)==d && peek(m,vp,128*h+0x54,4)==0) {
                uint8_t *flags=xr_ram_scalar_ptr(m,d+0x12,2,XR_ACCESS_WRITE);
                uint8_t *out=xr_ram_scalar_ptr(m,sp+56,4,XR_ACCESS_WRITE);
                if(flags && out && peek(m,vp,128*h+0x54,4)==0){
                    xr_ram_scalar_write(flags,2,0x0101);
                    xr_ram_scalar_write(out,4,0);
                    stop_poll.polls=0;
                }
            }
        }
        if (stop_poll.polls && !stop_poll.reported && !pending.polls &&
            elapsed > OSMillisecondsToTicks(100)) {
            /* d = *(interface + 4). 002F8644 processes the last member
             * of this object's group when SE2FE_IDLE_VOICE arrives. */
            uint32_t count = peek(m, d, 0x64, 1), manager = peek(m, d, 8, 4);
            StopSample s = {
                .thread = t->kthread, .object = d, .polls = stop_poll.polls,
                .ms = (uint32_t)OSTicksToMilliseconds(elapsed), .status = status,
                .flags = peek(m, d, 0x12, 2), .list = peek(m, d, 0x65, 1),
                .link = peek(m, d, 0x4C, 4), .count = count,
                .handles = {0xffff, 0xffff, 0xffff}, .manager = manager,
                .busy = peek(m, manager, 0x84, 4), .mapped = UINT32_MAX,
                .fmt = UINT32_MAX, .state = UINT32_MAX
            };
            if (count >= 1 && count <= 3) {
                for (unsigned i = 0; i < count; ++i)
                    s.handles[i] = peek(m, d, 0xC + 2*i, 2);
                unsigned h = s.handles[count - 1];
                if (h < 256) {
                    s.mapped = peek(m, manager, 0x88 + 4*h, 4);
                    uint32_t descriptors = peek(m, 0x00300C28, 0, 4);
                    s.fmt = peek(m, descriptors, 128*h + 4, 4);
                    s.state = peek(m, descriptors, 128*h + 0x54, 4);
                }
            }
            pending = s;
            stop_poll.reported = true;
        }
    }
    atomic_flag_clear_explicit(&gate, memory_order_release);
}

void td_stop_report(void) {
    if (atomic_flag_test_and_set_explicit(&gate, memory_order_acquire)) return;
    StopSample s = pending;
    pending.polls = 0;
    atomic_flag_clear_explicit(&gate, memory_order_release);
    if (s.polls)
        xr_telemetry_note("telemetry=td_stop_wait kthread=%08x object=%08x polls=%u ms=%u "
                          "status=%x flags=%04x stop_mask=8000 list=%u link=%08x count=%u handles=%04x,%04x,%04x "
                          "manager=%08x busy=%u mapped=%08x fmt=%08x state=%08x",
                          s.thread, s.object, s.polls, s.ms, s.status, s.flags, s.list,
                          s.link, s.count, s.handles[0], s.handles[1], s.handles[2],
                          s.manager, s.busy, s.mapped, s.fmt, s.state);
}
