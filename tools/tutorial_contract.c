/* Synthetic player entry. Inspect the arguments exactly when the original
 * movie constructor gets control, with no game files or controller input. */
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>
#include "xr_cafe_recomp_types.h"

static XrMemory memory;
static XrGuestThread thread;
static CPUContext cpu;
static unsigned checks, failed, calls, notes;
static uint8_t observed[16];

CPUContext *__wrap_xr_recomp_current(void) { return &cpu; }
void __wrap_xr_telemetry_note(const char *format, ...) { (void)format; ++notes; }
void __real_sub_00086F70(void) {
    ++calls;
    memcpy(observed, memory.ram + thread.frame.esp, sizeof observed);
}
void __wrap_sub_00086F70(void);

static void probe(unsigned sp, unsigned player, unsigned caller, unsigned id,
                  uint8_t allowed, bool writable, bool change) {
    thread.frame.esp = sp;
    thread.ecx = player;
    uint8_t *args = memory.ram + sp;
    uint8_t expected[16];
    memset(args, 0x55, sizeof expected);
    xr_ram_scalar_write(args, 4, caller);
    xr_ram_scalar_write(args + 4, 4, id);
    args[8] = allowed;
    memcpy(expected, args, sizeof expected);
    if (change) expected[8] = 1;
    memory.page_protect[(sp + 8) >> 12] = writable ? 4 : 2;
    unsigned before = calls, log = notes;
    __wrap_sub_00086F70();
    memory.page_protect[(sp + 8) >> 12] = 4;
    ++checks;
    if (calls != before + 1 || notes != log + change ||
        memcmp(observed, expected, sizeof expected) ||
        thread.ecx != player || thread.frame.esp != sp) ++failed;
}

int main(void) {
    WHBProcInit();
    if (!xr_memory_init(&memory)) return 1;
    thread.memory = &memory;
    cpu.thread = &thread;
    enum { SP = 0x79dce4, PLAYER = 0x55cb88, CALLER = 0x6bfa8, MOVIE = 19 };
    probe(SP, PLAYER, CALLER, MOVIE, 0, true, true);
    probe(0x79dff8, PLAYER, CALLER, MOVIE, 0, true, true);
    probe(0x79dff8, PLAYER, CALLER, MOVIE, 0, false, false);
    probe(SP, PLAYER, CALLER, MOVIE, 1, true, false);
    probe(SP, PLAYER, CALLER, MOVIE, 2, true, false);
    probe(SP, PLAYER, 0x69d0a, MOVIE, 0, true, false);
    probe(SP, PLAYER + 4, CALLER, MOVIE, 0, true, false);
    for (unsigned id = 0; id < 128; ++id)
        if (id != MOVIE) probe(SP, PLAYER, CALLER, id, 0, true, false);
    if (WHBMountSdCard()) {
        char path[256];
        snprintf(path, sizeof path, "%s/td-tutorial.txt", WHBGetSdCardMountPath());
        FILE *f = fopen(path, "w");
        if (f) {
            fprintf(f, "checks=%u\nfail=%u\n", checks, failed);
            fclose(f);
        }
        WHBUnmountSdCard();
    }
    WHBProcShutdown();
    return failed != 0;
}
