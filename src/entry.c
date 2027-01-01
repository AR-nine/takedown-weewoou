#include "xr_default_main.h"
#include "td_assets.h"

extern bool wiiu_register_all_recomp_functions(XrIcallTable *);

static bool register_port(const XrXbeImage *image, XrIcallTable *calls) {
    (void)image;
    td_cache_init();
    td_install_textures();
    return wiiu_register_all_recomp_functions(calls);
}

static HalMode display_mode(void *unused) {
    (void)unused;
    return (HalMode)0;
}

const XrDefaultProgram xr_default_program = {
    .app_relative = "wiiu/apps/takedown_weewoou",
    .xbe_path = "D:\\default.xbe",
    .function_capacity = 24576,
    .viewport_width = 1280,
    .viewport_height = 720,
    .register_functions = register_port,
    .mode = display_mode
};
