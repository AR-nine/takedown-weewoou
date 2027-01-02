cmake_minimum_required(VERSION 3.20)
project(takedown_port LANGUAGES C)
set(CMAKE_C_STANDARD 11)
set(XR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../xboxrecomp-wiiu" CACHE PATH "External Wii U runtime")
set(GUEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../game_recomp/gen" CACHE PATH "Private generated CafeOS C")
set(LAN_HOST "" CACHE STRING "Optional receiver IPv4 fallback")
if(NOT EXISTS "${GUEST_DIR}/recomp_dispatch.c" OR NOT EXISTS "${XR_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Set GUEST_DIR and XR_ROOT to local external sources")
endif()
set(GAME_RECOMP_DIR "" CACHE PATH "" FORCE)
add_subdirectory("${XR_ROOT}" runtime EXCLUDE_FROM_ALL)
add_library(xr_default_entry STATIC "${XBOXRECOMP_WIIU_CORE_DIR}/src/xr_default_main.c")
target_include_directories(xr_default_entry PRIVATE "${XBOXRECOMP_DIR}/src/apu")
set(runtime_libs xboxrecomp_wiiu_core xboxrecomp_wiiu_adapters xboxrecomp_nv2a_portable wiiu_hal_lab)
target_link_libraries(xr_default_entry PUBLIC ${runtime_libs})

file(GLOB chunks CONFIGURE_DEPENDS "${GUEST_DIR}/recomp_[0-9]*.c")
option(TD_DRC_REAR "Project the live vehicle environment to the GamePad" ON)
option(TD_HLE "Use verified native game hooks" ON)
if(TD_HLE)
    foreach(chunk 0000 0002 0003 0009 0010 0011 0012 0014 0015 0016 0017 0018 0019 0020 0027 0086 0089 0094)
        list(REMOVE_ITEM chunks "${GUEST_DIR}/recomp_${chunk}.c")
        list(APPEND chunks "${CMAKE_CURRENT_BINARY_DIR}/native/recomp_${chunk}.c")
    endforeach()
    set_source_files_properties(src/game_hle_hooks.c PROPERTIES
        INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/native;${GUEST_DIR};${CMAKE_CURRENT_SOURCE_DIR}/src"
        COMPILE_DEFINITIONS TD_HLE=1 COMPILE_OPTIONS "-O3;-ffp-contract=off")
endif()
add_library(port_guest OBJECT ${chunks} "${GUEST_DIR}/recomp_dispatch.c" "${GUEST_DIR}/recomp_stubs_unresolved.c")
if(TD_HLE)
    foreach(i RANGE 0 3)
        target_sources(port_guest PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/native/td_video_${i}.c")
        set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/native/td_video_${i}.c"
            PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/src" COMPILE_OPTIONS "-ffp-contract=off;-fno-strict-aliasing")
    endforeach()

endif()
if(TD_HLE)
    target_sources(port_guest PRIVATE src/td_wma_guest.c)
endif()
option(TD_WMA_CHECK "Compare WMAv2 against the guest without replacing PCM" OFF)
set(TD_FFMPEG_DIR "${CMAKE_CURRENT_BINARY_DIR}/ff6" CACHE PATH "PowerPC FFmpeg WMV2 and WMAV2 subset")
if(TD_HLE AND EXISTS "${TD_FFMPEG_DIR}/libwmv.a")
    target_sources(port_guest PRIVATE src/wmv_native.c src/td_h264.c src/td_video_cache.c)
    set_property(SOURCE src/game_hle_hooks.c APPEND PROPERTY COMPILE_DEFINITIONS TD_NATIVE_WMV=1)
    set_source_files_properties(src/wmv_native.c PROPERTIES INCLUDE_DIRECTORIES "${TD_FFMPEG_DIR}" COMPILE_DEFINITIONS TD_SINGLE_CODEC=1)
    if(EXISTS "${TD_FFMPEG_DIR}/config.h")
        file(STRINGS "${TD_FFMPEG_DIR}/config.h" wma REGEX "^#define CONFIG_WMAV2_DECODER 1$")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${TD_FFMPEG_DIR}/config.h")
    endif()
    if(wma)
        target_sources(port_guest PRIVATE src/wma_native.c src/td_pcm_ahead.c)
        set_source_files_properties(src/wma_native.c PROPERTIES
            INCLUDE_DIRECTORIES "${TD_FFMPEG_DIR}"
            COMPILE_OPTIONS "-O3;-mtune=750;-fno-fast-math;-ffp-contract=off")
        set_source_files_properties(src/td_wma_guest.c PROPERTIES
            COMPILE_DEFINITIONS TD_NATIVE_WMA=1 COMPILE_OPTIONS "-O3;-ffp-contract=off")
        if(TD_WMA_CHECK)
            set_property(SOURCE src/td_wma_guest.c APPEND PROPERTY COMPILE_DEFINITIONS TD_WMA_CHECK=1)
        endif()
    else()
        message(STATUS "Video-only FFmpeg detected. Rebuild with tools/build-wmv.sh to enable WMAv2.")
    endif()
    list(APPEND runtime_libs "${TD_FFMPEG_DIR}/libwmv.a")
endif()
if(TD_WMA_CHECK AND NOT wma)
    message(FATAL_ERROR "TD_WMA_CHECK requires HLE and FFmpeg with WMAV2")
endif()
target_include_directories(port_guest PRIVATE "${GUEST_DIR}" "${XBOXRECOMP_DIR}/src/apu")
target_link_libraries(port_guest PRIVATE ${runtime_libs})
# Generated comparisons rely on unordered NaNs, negative zero and the
# original SSE rounding points. Fast math is confined to the video library.
# Keep the generated guest compact for the Wii U loader. Native hooks
# and the codec libraries keep their own optimization settings.
set_property(SOURCE ${chunks} APPEND PROPERTY COMPILE_OPTIONS
    -Os -mcpu=750 -mtune=750 -fomit-frame-pointer -fno-fast-math -ffp-contract=off
    "$<$<CONFIG:Release>:-g0>")
set_property(SOURCE src/game_hle_hooks.c APPEND PROPERTY COMPILE_OPTIONS
    -mcpu=750 -mtune=750 -fomit-frame-pointer -fno-fast-math -ffp-contract=off
    "$<$<CONFIG:Release>:-g0>")

# Large RPX files need nearby CRT sections for the PowerPC branch range.
set(wut_share "$ENV{DEVKITPRO}/wut/share")
file(READ "${wut_share}/wut.ld" layout)
file(READ "${wut_share}/wut.specs" specs)
string(REPLACE "      KEEP (*(SORT_NONE(.fini)))" "" layout "${layout}")
string(REPLACE "      KEEP (*(SORT_NONE(.init)))"
    "      KEEP (*(SORT_NONE(.init)))\n      KEEP (*(SORT_NONE(.fini)))\n      *crtbegin*.o(.text .text.*)\n      *crtend*.o(.text .text.*)" layout "${layout}")
string(REPLACE "-T %:getenv(DEVKITPRO /wut/share/wut.ld)" "" specs "${specs}")
file(CONFIGURE OUTPUT td.ld CONTENT "${layout}" @ONLY)
file(CONFIGURE OUTPUT td.specs CONTENT "${specs}" @ONLY)
string(REPLACE "-specs=${wut_share}/wut.specs" "-specs=${CMAKE_BINARY_DIR}/td.specs -Wl,-T,${CMAKE_BINARY_DIR}/td.ld"
    CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS}")

foreach(app takedown_weewoou takedown_lan)
    add_executable(${app} src/entry.c src/td_assets.c src/td_tutorial.c src/td_textures.c src/game_hle_hooks.c $<TARGET_OBJECTS:port_guest>)
    target_link_options(${app} PRIVATE "-Wl,-u,main" -Wl,--wrap=xr_telemetry_vfs -Wl,--wrap=sub_00086F70)
    target_link_libraries(${app} PRIVATE "-Wl,--start-group" xr_default_entry ${runtime_libs} "-Wl,--end-group")
    wut_create_rpx(${app})
    wut_create_wuhb(${app} NAME "Takedown WeeWooU" SHORTNAME "WeeWooU" AUTHOR "Port contributors")
endforeach()
if(TD_HLE)
    foreach(app takedown_weewoou takedown_lan)
        if(TD_DRC_REAR)
            target_compile_definitions(${app} PRIVATE TD_DRC_REAR=1)
        endif()
        target_sources(${app} PRIVATE src/td_ssl_state.c src/td_indexed.c src/native/graphics/gx2_renderer.c
            src/native/audio/td_sfx.c)
        target_include_directories(${app} PRIVATE "${XBOXRECOMP_DIR}/src/apu" "${XBOXRECOMP_DIR}/src/kernel" "${XBOXRECOMP_WIIU_CORE_DIR}/src")
    endforeach()
    target_compile_definitions(takedown_lan PRIVATE TD_LAN_STREAM=1)
    option(TD_RACE_CHECK "Replay native race kernels on their first eight LAN calls" OFF)
    if(TD_RACE_CHECK)
        target_compile_definitions(takedown_lan PRIVATE TD_RACE_CHECK=1)
    endif()
endif()
if(LAN_HOST)
    if(NOT LAN_HOST MATCHES "^[0-9]+[.][0-9]+[.][0-9]+[.][0-9]+$")
        message(FATAL_ERROR "Expected IPv4 LAN_HOST")
    endif()
    # Only the private build tree receives this variant. SD config wins.
    set(lan_source "${XBOXRECOMP_WIIU_CORE_DIR}/src/xr_lan.c")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${lan_source}")
    file(READ "${lan_source}" lan)
    string(REPLACE "FILE *f=fopen(path,\"r\");if(!f)return;" "FILE *f=fopen(path,\"r\");" lan "${lan}")
    string(REPLACE "char ip[32]={0};int ok=fgets(ip,sizeof ip,f)!=NULL;fclose(f);"
        "char ip[32]=\"${LAN_HOST}\";int ok=1;if(f){ok=fgets(ip,sizeof ip,f)!=NULL;fclose(f);}" lan "${lan}")
    string(FIND "${lan}" "${LAN_HOST}" match)
    if(match LESS 0 OR lan MATCHES "if[(]!f[)]return;")
        message(FATAL_ERROR "Check external LAN source compatibility")
    endif()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/lan_local.c" CONTENT "${lan}" @ONLY)
    target_include_directories(takedown_lan PRIVATE "${XBOXRECOMP_WIIU_CORE_DIR}/src")
    target_sources(takedown_lan PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/lan_local.c")
endif()
add_custom_target(packages DEPENDS takedown_weewoou_wuhb takedown_lan_wuhb)

include(tools/pilot.cmake)
target_include_directories(takedown_lan PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_sources(takedown_lan PRIVATE src/td_pilot.c src/td_stop_probe.c)
target_sources(takedown_weewoou PRIVATE src/td_stop_probe.c)
target_link_options(takedown_weewoou PRIVATE -Wl,--wrap=sub_002FC090)
target_link_options(takedown_lan PRIVATE -Wl,--wrap=xr_telemetry_heartbeat
    -Wl,--wrap=sub_002FC090)

# Optional private Cemu fixture. Only the status function from the user's
# generated translation unit survives section garbage collection.
add_executable(td_stop_contract EXCLUDE_FROM_ALL tools/stop_contract.c
    src/td_stop_probe.c "${GUEST_DIR}/recomp_0088.c")
target_include_directories(td_stop_contract PRIVATE "${GUEST_DIR}" "${XBOXRECOMP_DIR}/src/apu")
target_link_libraries(td_stop_contract PRIVATE xboxrecomp_wiiu_core)
target_compile_options(td_stop_contract PRIVATE -O2 -g0 -ffunction-sections -fdata-sections)
target_link_options(td_stop_contract PRIVATE -Wl,--gc-sections
    -Wl,--wrap=xr_recomp_current -Wl,--wrap=xr_telemetry_note -Wl,--wrap=sub_002FC090)
wut_create_rpx(td_stop_contract)

# Intercept the dynamically resolved calls in a separate RPX. The packages
# retain their normal module lookup and have no test dependencies.
add_executable(td_h264_contract EXCLUDE_FROM_ALL tools/h264_contract.c src/td_h264.c)
target_include_directories(td_h264_contract PRIVATE src)
target_link_libraries(td_h264_contract PRIVATE xboxrecomp_wiiu_core)
target_link_options(td_h264_contract PRIVATE -Wl,--wrap=OSDynLoad_FindExport -Wl,--wrap=xr_telemetry_note)
wut_create_rpx(td_h264_contract)

add_executable(td_pcm_contract EXCLUDE_FROM_ALL tools/pcm_contract.c src/td_pcm_ahead.c src/td_assets.c
    src/native/audio/td_sfx.c)
target_include_directories(td_pcm_contract PRIVATE src "${XR_ROOT}/wiiu-hal/tests")
target_link_libraries(td_pcm_contract PRIVATE "-Wl,--start-group" xboxrecomp_wiiu_core wiiu_hal_lab "-Wl,--end-group")
wut_create_rpx(td_pcm_contract)

add_executable(td_tutorial_contract EXCLUDE_FROM_ALL tools/tutorial_contract.c src/td_tutorial.c)
target_link_libraries(td_tutorial_contract PRIVATE xboxrecomp_wiiu_core)
target_link_options(td_tutorial_contract PRIVATE -Wl,--wrap=xr_recomp_current -Wl,--wrap=xr_telemetry_note)
wut_create_rpx(td_tutorial_contract)

# Indexed command producer and CPU1 wire reader, with synthetic RAM only.
add_executable(td_indexed_contract EXCLUDE_FROM_ALL tools/indexed_contract.c src/td_indexed.c src/native/graphics/gx2_renderer.c)
target_compile_definitions(td_indexed_contract PRIVATE TD_SYNTHETIC=1)
target_link_libraries(td_indexed_contract PRIVATE xboxrecomp_wiiu_core)
if(TD_HLE)
    target_sources(td_indexed_contract PRIVATE tools/native_contract.c)
    target_include_directories(td_indexed_contract PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}/native" "${GUEST_DIR}")
    target_compile_definitions(td_indexed_contract PRIVATE TD_NATIVE_FIXTURE=1)
    set_source_files_properties(tools/native_contract.c PROPERTIES COMPILE_OPTIONS "-O3;-fno-fast-math;-ffp-contract=off;-ffunction-sections;-fdata-sections")
    target_link_options(td_indexed_contract PRIVATE -Wl,--gc-sections)
endif()
wut_create_rpx(td_indexed_contract)
