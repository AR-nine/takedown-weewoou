/* Cemu contract for the LAN probe. Link the user's actual GetStatus
 * implementation, with synthetic stack, object and descriptor data. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <whb/proc.h>
#include <whb/sdcard.h>
#include "xr_cafe_recomp_types.h"
#include "xr_telemetry.h"

static XrMemory memory;
static XrGuestThread thread;
static CPUContext cpu;
static unsigned reports, fail, checks;
static char message[480];

void td_stop_report(void);
void sub_002FC090(void);
CPUContext *__wrap_xr_recomp_current(void) { return &cpu; }

void __wrap_xr_telemetry_note(const char *format, ...) {
    if (!strstr(format, "telemetry=td_stop_wait")) return;
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof message, format, args);
    va_end(args);
    ++reports;
}

#define VERIFY(x) do { ++checks; if (!(x)) ++fail; } while (0)
enum { SP=0x0079dce4, OBJECT=0x20000, MANAGER=0x23000, VP=0x50000 };

static void store(unsigned address, unsigned width, uint32_t value) {
    xr_ram_scalar_write(memory.ram + address, width, value);
}

static bool poll_status(unsigned count, uint32_t expected) {
    for (unsigned i=0; i<count; ++i) {
        thread.frame.esp = SP;
        thread.ecx = OBJECT;
        thread.frame.eax = 77;
        sub_002FC090();
        if (thread.frame.esp != SP+8 || thread.frame.eax ||
            xr_ram_scalar_read(memory.ram + SP+56, 4) != expected) return false;
    }
    return true;
}

int main(void) {
    WHBProcInit();
    if (!xr_memory_init(&memory)) return 1;
    thread.memory = &memory;
    thread.kthread = 0x7a0800;
    cpu.thread = &thread;
    /* This fixture wraps xr_recomp_current instead of attaching a guest. */
    cpu.scalar_ram = memory.ram;
    cpu.scalar_rights = memory.page_protect;
    store(SP,4,0x2F4B40);
    store(SP+4,4,SP+56);
    store(SP+16,4,0x2F570D);
    store(SP+28,4,0x20B5EA);
    store(OBJECT+8,4,MANAGER);
    store(OBJECT+12,2,0x4c);
    store(OBJECT+14,2,0x44);
    store(OBJECT+0x12,2,0x8001);
    store(OBJECT+0x64,1,2);
    store(OBJECT+0x65,1,2);
    store(MANAGER+0x84,4,1);
    store(MANAGER+0x88+4*0x44,4,OBJECT);
    store(0x300c28,4,VP);
    store(VP+0x44*128+4,4,0x5000e0c3);
    store(VP+0x44*128+0x54,4,0x22000000);

    VERIFY(poll_status(2,1));
    td_stop_report();
    VERIFY(reports==0);
    xr_sleep_ns(120000000);
    VERIFY(poll_status(256,1));
    VERIFY(reports==0); /* No output from inside the DirectSound lock. */
    td_stop_report();
    VERIFY(reports==1);
    VERIFY(strstr(message,"flags=8001") && strstr(message,"handles=004c,0044,ffff") &&
           strstr(message,"busy=1") && strstr(message,"state=22000000"));
    VERIFY(poll_status(512,1));
    td_stop_report();
    VERIFY(reports==1);
    VERIFY(xr_ram_scalar_read(memory.ram + OBJECT+0x12,2)==0x8001);
    store(OBJECT+0x12,2,1);
    VERIFY(poll_status(1,0));

    /* A regular playback query must never be treated as a stuck stop. */
    store(SP+28,4,0);
    store(OBJECT+0x12,2,0x8001);
    VERIFY(poll_status(256,1));
    xr_sleep_ns(120000000);
    VERIFY(poll_status(512,1));
    td_stop_report();
    VERIFY(reports==1);

    store(SP+28,4,0x20b5ea);
    store(OBJECT+0x64,1,1);store(OBJECT+12,2,0x68);
    store(MANAGER+0x84,4,0);store(MANAGER+0x88+4*0x68,4,OBJECT);
    store(OBJECT+0x12,2,0x8101);
    store(VP+128*0x68+0x54,4,0x200000);
    VERIFY(poll_status(64,1));
    xr_sleep_ns(60000000);
    VERIFY(poll_status(64,1));
    store(VP+128*0x68+0x54,4,0);
    store(MANAGER+0x88+4*0x68,4,OBJECT+4);
    VERIFY(poll_status(64,1));
    store(MANAGER+0x88+4*0x68,4,OBJECT);
    VERIFY(poll_status(63,1));
    VERIFY(poll_status(2,0));
    VERIFY(xr_ram_scalar_read(memory.ram+OBJECT+0x12,2)==0x101);

    if (WHBMountSdCard()) {
        char path[256];
        snprintf(path,sizeof path,"%s/td-stop-probe.txt",WHBGetSdCardMountPath());
        FILE *file = fopen(path,"w");
        if (file) {
            fprintf(file,"%s\nchecks=%u\nfail=%u\n",message,checks,fail);
            fclose(file);
        }
        WHBUnmountSdCard();
    }
    WHBProcShutdown();
    return fail != 0;
}
