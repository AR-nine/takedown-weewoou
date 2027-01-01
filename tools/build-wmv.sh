#!/usr/bin/env bash
# Run in devkitPro MSYS2 with a pristine, local FFmpeg n6.1.2 source tree.
set -euo pipefail
src=$(cd "${1:?FFmpeg source tree}" && pwd)
dest=${2:?new build directory}
test -f "$src/libavcodec/wmv2dec.c"
test -f "$src/libavcodec/wmadec.c"
test -f "$src/libavutil/tx_template.c"
mkdir "$dest"
cd "$dest"
export PATH="${DEVKITPPC:?}/bin:$PATH"
mkdir libavcodec libavutil compat
cp "$src/compat/va_copy.h" compat/
mkdir libavutil/x86
cp "$src/libavutil/x86/asm.h" libavutil/x86/
cp -R "$src"/libavcodec/*.h libavcodec/
cp -R "$src"/libavutil/*.h libavutil/
cp "$src"/libavcodec/*_template.c libavcodec/
cp "$src"/libavutil/tx_template.c libavutil/
cp "$src/COPYING.LGPLv2.1" .
# The WMA exponent VLC uses aactab's shared scalefactor codes.
for file in aactab sinewin wma wma_common wma_freqs wmadec; do
    cp "$src/libavcodec/$file.c" libavcodec/
done
for file in tx tx_float tx_double tx_int32; do
    cp "$src/libavutil/$file.c" libavutil/
done
for file in allcodecs avcodec avpacket bitstream_filters blockdsp bsf codec_desc codec_par decode encode error_resilience get_buffer h263 h263data h263dec h263dsp h264chroma hpeldsp idctdsp imgconvert intrax8 intrax8dsp ituh263dec jrevdct mathtables me_cmp mpeg12data mpeg4video mpeg4videodec mpeg4videodsp mpeg_er mpegpicture mpegutils mpegvideo mpegvideo_dec mpegvideo_motion mpegvideodata msmpeg4 msmpeg4_vc1_data msmpeg4data msmpeg4dec options profiles qpeldsp refstruct rl simple_idct to_upper4 utils videodsp vlc wmv2 wmv2data wmv2dec wmv2dsp; do
    cp "$src/libavcodec/$file.c" libavcodec/
done
for file in avsscanf avstring bprint buffer channel_layout cpu crc dict display error eval file_open film_grain_params float_dsp frame hwcontext imgutils integer intmath lfg log mathematics md5 mem opt parseutils pixdesc random_seed rational reverse samplefmt sha stereo3d time timecode utils version video_enc_params; do
    cp "$src/libavutil/$file.c" libavutil/
done
cat > config.h <<'EOF'
#pragma once
#define FFMPEG_CONFIGURATION "native WMV2 and WMAV2"
#define FFMPEG_LICENSE "LGPL version 2.1 or later"
#define FFMPEG_DATADIR ""
#define AVCONV_DATADIR ""
#define SWS_MAX_FILTER_SIZE 256
#define EXTERN_PREFIX ""
#define EXTERN_ASM
#define BUILDSUF ""
#define SLIBSUF ".so"
#define CC_IDENT "devkitPPC"
#define av_restrict restrict
#define ASSERT_LEVEL 0
#define ARCH_AARCH64 0
#define ARCH_ALPHA 0
#define ARCH_ARM 0
#define ARCH_AVR32 0
#define ARCH_IA64 0
#define ARCH_LOONGARCH 0
#define ARCH_LOONGARCH64 0
#define ARCH_MIPS 0
#define ARCH_PPC 0
#define ARCH_RISCV 0
#define ARCH_SH4 0
#define ARCH_X86 0
#define ARCH_X86_32 0
#define ARCH_X86_64 0
#define CONFIG_AVCODEC 1
#define CONFIG_AVUTIL 1
#define CONFIG_BLOCKDSP 1
#define CONFIG_CUDA 0
#define CONFIG_D3D11VA 0
#define CONFIG_DECODERS 1
#define CONFIG_DIRAC_DECODER 0
#define CONFIG_DWT 0
#define CONFIG_DXVA2 0
#define CONFIG_ERROR_RESILIENCE 1
#define CONFIG_FAANDCT 0
#define CONFIG_FAANIDCT 0
#define CONFIG_FLV_DECODER 0
#define CONFIG_FRAME_THREAD_ENCODER 0
#define CONFIG_GCRYPT 0
#define CONFIG_GPL 0
#define CONFIG_GRAY 1
#define CONFIG_H261_DECODER 0
#define CONFIG_H261_ENCODER 0
#define CONFIG_H263DSP 1
#define CONFIG_H263I_DECODER 0
#define CONFIG_H263_VAAPI_HWACCEL 0
#define CONFIG_H263_VIDEOTOOLBOX_HWACCEL 0
#define CONFIG_H264CHROMA 1
#define CONFIG_HARDCODED_TABLES 0
#define CONFIG_HPELDSP 1
#define CONFIG_ICONV 0
#define CONFIG_IDCTDSP 1
#define CONFIG_INTRAX8 1
#define CONFIG_LCMS2 0
#define CONFIG_LIBDRM 0
#define CONFIG_LIBX264_ENCODER 0
#define CONFIG_LINUX_PERF 0
#define CONFIG_MACOS_KPERF 0
#define CONFIG_MEDIACODEC 0
#define CONFIG_MEMORY_POISONING 0
#define CONFIG_MPEG4VIDEODSP 1
#define CONFIG_MPEG4_DECODER 0
#define CONFIG_MPEG4_NVDEC_HWACCEL 0
#define CONFIG_MPEG4_VAAPI_HWACCEL 0
#define CONFIG_MPEG4_VDPAU_HWACCEL 0
#define CONFIG_MPEG4_VIDEOTOOLBOX_HWACCEL 0
#define CONFIG_MPEGVIDEO 1
#define CONFIG_MPEGVIDEODEC 1
#define CONFIG_MPEGVIDEODSP 1
#define CONFIG_MSMPEG4DEC 1
#define CONFIG_MSMPEG4V3_DECODER 1
#define CONFIG_NULL_BSF 0
#define CONFIG_OPENCL 0
#define CONFIG_OPENSSL 0
#define CONFIG_OSSFUZZ 0
#define CONFIG_QPELDSP 1
#define CONFIG_QSV 0
#define CONFIG_RV10_DECODER 0
#define CONFIG_SAFE_BITSTREAM_READER 0
#define CONFIG_SHARED 0
#define CONFIG_SMALL 1
#define CONFIG_SNOW_DECODER 0
#define CONFIG_SNOW_ENCODER 0
#define CONFIG_VAAPI 0
#define CONFIG_VALGRIND_BACKTRACE 0
#define CONFIG_VDPAU 0
#define CONFIG_VIDEODSP 1
#define CONFIG_VIDEOTOOLBOX 0
#define CONFIG_VULKAN 0
#define CONFIG_WMV1_DECODER 1
#define CONFIG_WMAV1_DECODER 0
#define CONFIG_WMAV2_DECODER 1
#define CONFIG_WMV2DSP 1
#define CONFIG_WMV2_DECODER 1
#define CONFIG_WMV2_ENCODER 0
#define HAVE_7REGS 0
#define HAVE_ALIGNED_MALLOC 0
#define HAVE_ALIGNED_STACK 1
#define HAVE_ARC4RANDOM_BUF 0
#define HAVE_ATAN2F 1
#define HAVE_ATANF 1
#define HAVE_AVX 0
#define HAVE_AVX512 0
#define HAVE_AV_CONFIG_H 1
#define HAVE_BCRYPT 0
#define HAVE_BIGENDIAN 1
#define HAVE_CABS 1
#define HAVE_CBRT 1
#define HAVE_CBRTF 1
#define HAVE_CEILF 1
#define HAVE_CLOCK_GETTIME 0
#define HAVE_COPYSIGN 1
#define HAVE_COSF 1
#define HAVE_DOS_PATHS 0
#define HAVE_EBX_AVAILABLE 0
#define HAVE_ERF 1
#define HAVE_EXP2 1
#define HAVE_EXP2F 1
#define HAVE_EXPF 1
#define HAVE_FAST_64BIT 0
#define HAVE_FAST_CLZ 1
#define HAVE_FAST_UNALIGNED 0
#define HAVE_FCNTL 0
#define HAVE_FLOORF 1
#define HAVE_FMA 1
#define HAVE_FMAF 1
#define HAVE_GETHRTIME 0
#define HAVE_GETPROCESSAFFINITYMASK 0
#define HAVE_GETSTDHANDLE 0
#define HAVE_GETSYSTEMTIMEASFILETIME 0
#define HAVE_GETTIMEOFDAY 1
#define HAVE_GMTIME_R 0
#define HAVE_HYPOT 1
#define HAVE_INLINE_ASM 0
#define HAVE_INTRINSICS_NEON 0
#define HAVE_IO_H 0
#define HAVE_ISATTY 1
#define HAVE_ISFINITE 1
#define HAVE_ISINF 1
#define HAVE_ISNAN 1
#define HAVE_LDEXPF 1
#define HAVE_LIBC_MSVCRT 0
#define HAVE_LLRINT 1
#define HAVE_LLRINTF 1
#define HAVE_LOCALTIME_R 1
#define HAVE_LOCAL_ALIGNED 0
#define HAVE_LOG10F 1
#define HAVE_LOG2 1
#define HAVE_LOG2F 1
#define HAVE_LRINT 1
#define HAVE_LRINTF 1
#define HAVE_MACH_ABSOLUTE_TIME 0
#define HAVE_MALLOC_H 1
#define HAVE_MEMALIGN 1
#define HAVE_MIPSFPU 0
#define HAVE_MKSTEMP 0
#define HAVE_MMX 0
#define HAVE_MMX2 0
#define HAVE_MMXEXT 0
#define HAVE_MMX_EXTERNAL 0
#define HAVE_MMX_INLINE 0
#define HAVE_MM_EMPTY 0
#define HAVE_NANOSLEEP 1
#define HAVE_NEON 0
#define HAVE_OS2THREADS 0
#define HAVE_POSIX_MEMALIGN 0
#define HAVE_POWF 1
#define HAVE_PRAGMA_DEPRECATED 0
#define HAVE_PRCTL 0
#define HAVE_PTHREADS 0
#define HAVE_PTHREAD_NP_H 0
#define HAVE_PTHREAD_SETNAME_NP 0
#define HAVE_PTHREAD_SET_NAME_NP 0
#define HAVE_RINT 1
#define HAVE_ROUND 1
#define HAVE_ROUNDF 1
#define HAVE_SCHED_GETAFFINITY 0
#define HAVE_SETCONSOLETEXTATTRIBUTE 0
#define HAVE_SIMD_ALIGN_16 0
#define HAVE_SIMD_ALIGN_32 0
#define HAVE_SIMD_ALIGN_64 0
#define HAVE_SINF 1
#define HAVE_SLEEP 0
#define HAVE_SQRTF 1
#define HAVE_STDINT_H 1
#define HAVE_STRERROR_R 1
#define HAVE_STRUCT_TIMEVAL 1
#define HAVE_SYSCONF 0
#define HAVE_SYSCTL 0
#define HAVE_SYS_PARAM_H 0
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_THREADS 0
#define HAVE_TRUNC 1
#define HAVE_TRUNCF 1
#define HAVE_UNISTD_H 1
#define HAVE_USLEEP 0
#define HAVE_VALGRIND_VALGRIND_H 0
#define HAVE_W32THREADS 0
#define HAVE_WINDOWS_H 0
#define HAVE_WINRT 0
EOF
cat > config_components.h <<'EOF'
#include "config.h"
EOF
cat > libavutil/avconfig.h <<'EOF'
#define AV_HAVE_BIGENDIAN 1
#define AV_HAVE_FAST_UNALIGNED 0
EOF
cat > libavutil/ffversion.h <<'EOF'
#define FFMPEG_VERSION "6.1.2"
EOF
cat > libavcodec/codec_list.c <<'EOF'
static const FFCodec * const codec_list[] = { &ff_wmv2_decoder, &ff_wmav2_decoder, NULL };
EOF
cat > libavcodec/bsf_list.c <<'EOF'
static const FFBitStreamFilter * const bitstream_filters[] = { NULL };
EOF
cat > Makefile <<'EOF'
CC=powerpc-eabi-gcc
CFLAGS=-mcpu=750 -mtune=750 -ffast-math -meabi -mhard-float -I. -DHAVE_AV_CONFIG_H -std=gnu11 -O3 -ffunction-sections -fdata-sections -fno-strict-aliasing -fwrapv
SRC=$(filter-out libavcodec/%_list.c libavcodec/%_template.c libavutil/%_template.c libavcodec/mpeg4video_parser.c libavcodec/h263_parser.c libavcodec/mpeg12.c libavcodec/fdctdsp.c ,$(wildcard libavcodec/*.c libavutil/*.c))
OBJ=$(SRC:.c=.o)
# Keep audio transforms and windowing in the reference FP order.
$(filter libavcodec/wma%.o libavcodec/sinewin.o libavutil/tx%.o libavutil/float_dsp.o,$(OBJ)): CFLAGS += -fno-fast-math -ffp-contract=off
all: libwmv.a
libwmv.a: $(OBJ)
	powerpc-eabi-ar rcs $@ $^
%.o: %.c config.h
	$(CC) $(CFLAGS) -c $< -o $@
EOF
make -j "${TD_JOBS:-4}"
