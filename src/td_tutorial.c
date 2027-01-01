/* Enable the game's own skip handler for the English driving tutorial.
 * The front end passes (movie, allow_skip, time) to the movie player.
 * The normal input, movie close, sound stop and loading paths stay intact. */
#include "xr_cafe_recomp_types.h"
#include "xr_telemetry.h"

enum { MOVIE_PLAYER = 0x55CB88, DRIVING_TUTORIAL = 0x13, TUTORIAL_RETURN = 0x6BFA8 };

void __real_sub_00086F70(void);
void __wrap_sub_00086F70(void) {
    XrGuestThread *t = xr_recomp_current()->thread;
    uint32_t sp = t->frame.esp;
    if (t->ecx == MOVIE_PLAYER && sp >= 4096 && sp <= XR_RAM_BYTES - 16) {
        XrMemory *m = t->memory;
        const uint8_t *caller = xr_ram_scalar_ptr(m, sp, 4, XR_ACCESS_READ);
        const uint8_t *movie = xr_ram_scalar_ptr(m, sp + 4, 4, XR_ACCESS_READ);
        uint8_t *allow = xr_ram_scalar_ptr(m, sp + 8, 1, XR_ACCESS_READ | XR_ACCESS_WRITE);
        if (caller && movie && allow && !*allow &&
            xr_ram_scalar_read(caller, 4) == TUTORIAL_RETURN &&
            xr_ram_scalar_read(movie, 4) == DRIVING_TUTORIAL) {
            *allow = 1;
            xr_telemetry_note("telemetry=td_tutorial movie=TrD_ENG.xmv skippable=1");
        }
    }
    __real_sub_00086F70();
}
