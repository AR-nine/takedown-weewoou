#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <libavcodec/avcodec.h>
#include "xr_telemetry.h"
#include "wmv_native.h"

/* FFmpeg's public AVCodec is the first member of its decoder descriptor.
 * A normal FFmpeg installation uses avcodec_find_decoder instead. */
#ifdef TD_SINGLE_CODEC
extern const AVCodec ff_wmv2_decoder;
#define WMV_CODEC (&ff_wmv2_decoder)
#else
#define WMV_CODEC avcodec_find_decoder(AV_CODEC_ID_WMV2)
#endif

typedef struct {
    AVCodecContext *ctx;
    AVFrame *frame, *last;
    AVPacket *packet;
    uint32_t stream, config, width, height;
} Movie;

static Movie movie;
static unsigned messages;

static void close_movie(Movie *m) {
    avcodec_free_context(&m->ctx);
    av_frame_free(&m->frame);
    av_frame_free(&m->last);
    av_packet_free(&m->packet);
    memset(m,0,sizeof *m);
}

static int open_movie(Movie *m,uint32_t stream,unsigned w,unsigned h,unsigned config){
    close_movie(m);
    const AVCodec *codec=WMV_CODEC;
    if(!codec)return -1;
    m->ctx=avcodec_alloc_context3(codec);
    m->frame=av_frame_alloc();
    m->last=av_frame_alloc();
    m->packet=av_packet_alloc();
    if(!m->ctx||!m->frame||!m->last||!m->packet)return -2;
    m->ctx->width=w;
    m->ctx->height=h;
    m->ctx->thread_count=1;
    m->ctx->extradata=av_mallocz(4+AV_INPUT_BUFFER_PADDING_SIZE);
    if(!m->ctx->extradata)return -3;
    m->ctx->extradata_size=4;
    m->ctx->extradata[2]=config>>8;
    m->ctx->extradata[3]=config;
    int ret=avcodec_open2(m->ctx,codec,NULL);
    if(ret<0)return ret;
    m->stream=stream;
    m->width=w;
    m->height=h;
    m->config=config;
    return 0;
}

bool td_decode_picture(uint32_t stream,unsigned w,unsigned h,unsigned config,
                       const uint8_t *data,unsigned bytes,uint8_t *dst[3]){
    Movie *m=&movie;
    int rc;
    if(!m->ctx||m->stream!=stream||m->width!=w||m->height!=h||m->config!=config){
        rc=open_movie(m,stream,w,h,config);
        if(rc<0)goto failed;
        xr_telemetry_note("telemetry=wmv2_open width=%u height=%u flags=%04x",w,h,config);
    }
    av_packet_unref(m->packet);
    rc=av_new_packet(m->packet,bytes);
    if(rc<0)goto failed;
    /* XMV stores the bitstream as little-endian words. The PowerPC
     * reader and writer are both big-endian. Swap each word exactly once. */
    for(unsigned i=0;i<bytes;i+=4){
        uint32_t word;
        memcpy(&word,data+i,4);
        word=__builtin_bswap32(word);
        memcpy(m->packet->data+i,&word,4);
    }
    rc=avcodec_send_packet(m->ctx,m->packet);
    if(rc<0)goto failed;
    rc=avcodec_receive_frame(m->ctx,m->frame);
    // WMV2 all-skipped P pictures consume a packet but produce no frame.
    // Keep the last picture alive across a run of repeats. The XMV player
    // swaps guest output buffers even on a repeated frame.
    if(rc==AVERROR(EAGAIN) && (data[3]&0x80) && m->last->data[0]){
        av_frame_move_ref(m->frame,m->last);
    }else if(rc<0)goto failed;
    if(m->frame->format!=AV_PIX_FMT_YUV420P||m->frame->width!=(int)w||
       m->frame->height!=(int)h){rc=-4;goto failed;}
    for(unsigned i=0;i<3;i++){
        unsigned width=i?w/2:w, height=i?h/2:h;
        for(unsigned j=0;j<height;j++)
            memcpy(dst[i]+j*width,m->frame->data[i]+(ptrdiff_t)j*m->frame->linesize[i],width);
    }
    av_frame_unref(m->last);
    av_frame_move_ref(m->last,m->frame);
    return true;
failed:
    if(messages++<8)xr_telemetry_note("telemetry=wmv2_error rc=%d bytes=%u",rc,bytes);
    close_movie(m);
    return false;
}

#include <coreinit/thread.h>
#include <stdatomic.h>
#include "xr_yuv420.h"

/* A bounded, joinable helper has no dependency on the guest lock, GX2,
 * FFmpeg or the audio callback. No worker survives a movie or guest exit. */
typedef struct {
    const uint8_t *y,*u,*v;
    unsigned width,rows,pitch;
    uint8_t *out;
} RGBSlice;

static int convert_slice(int unused,void *arg){
    (void)unused;
    const RGBSlice *s=arg;
    xr_yuv420_argb(s->y,s->u,s->v,s->width,s->rows,s->width,s->width/2,s->out,s->pitch);
    return 0;
}

bool td_movie_rgb(const uint8_t *const planes[3],unsigned w,unsigned h,uint8_t *out,unsigned pitch){
    static atomic_flag busy=ATOMIC_FLAG_INIT;
    static OSThread helper __attribute__((aligned(64)));
    static uint8_t stack[32768] __attribute__((aligned(64)));
    RGBSlice top={planes[0],planes[1],planes[2],w,h,pitch,out};
    if(h>=128 && !(h&3) && !atomic_flag_test_and_set(&busy)){
        unsigned half=h/2, pixels=half*w;
        RGBSlice bottom={planes[0]+pixels,planes[1]+pixels/4,planes[2]+pixels/4,
                         w,half,pitch,out+half*pitch};
        if(OSCreateThread(&helper,convert_slice,0,&bottom,stack+sizeof stack,sizeof stack,
                          OSGetThreadPriority(OSGetCurrentThread()),OS_THREAD_ATTRIB_AFFINITY_ANY)){
            top.rows=half;
            OSResumeThread(&helper);
            convert_slice(0,&top);
            int result;
            OSJoinThread(&helper,&result);
            atomic_flag_clear(&busy);
            return true;
        }
        atomic_flag_clear(&busy);
    }
    convert_slice(0,&top);
    return false;
}
