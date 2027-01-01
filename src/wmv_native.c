#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <libavcodec/avcodec.h>
#include "xr_telemetry.h"
#include "wmv_native.h"
#include "td_video_cache.h"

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

void td_wmv_reset(void){ close_movie(&movie); }

bool td_wmv_frame(uint32_t stream,unsigned w,unsigned h,unsigned config,
                       const uint8_t *data,unsigned bytes,uint8_t *dst[3]){
    Movie *m=&movie;
    int rc;
    if(!m->ctx||m->stream!=stream||m->width!=w||m->height!=h||m->config!=config){
        rc=open_movie(m,stream,w,h,config);
        if(rc<0)goto failed;
        xr_telemetry_note("telemetry=wmv2_open width=%u height=%u flags=%04x",w,h,config);
    }
    /* WMV2 may retain the old AVBufferRef. Recycle only an exclusive
     * allocation and restore the bit reader's zero padding after shrinking. */
    AVPacket *pkt=m->packet;
    if(!bytes||(bytes&3)||bytes>0x80000u){rc=-5;goto failed;}
    if(!pkt->buf||pkt->data!=pkt->buf->data||
       pkt->buf->size<bytes+AV_INPUT_BUFFER_PADDING_SIZE||!av_buffer_is_writable(pkt->buf)){
        av_packet_unref(pkt);
        rc=av_new_packet(pkt,(bytes+4095u)&~4095u);
        if(rc<0)goto failed;
    }
    pkt->size=(int)bytes;
    memset(pkt->data+bytes,0,AV_INPUT_BUFFER_PADDING_SIZE);
    /* XMV stores the bitstream as little-endian words. The PowerPC
     * reader and writer are both big-endian. Swap each word exactly once. */
    #pragma GCC unroll 4
    for(unsigned i=0;i<bytes;i+=4){
        uint32_t word;
        memcpy(&word,data+i,4);
        word=__builtin_bswap32(word);
        memcpy(pkt->data+i,&word,4);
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

/* Q15 BT.601 results are in [-282, 534] after the shift. Bias into
 * one small clipping table so saturated pixels need no conditional branches.
 * The byte order here is guest BGRA on big-endian Espresso. */
#if defined(ESPRESSO) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define RAMP16(n) n,n+1,n+2,n+3,n+4,n+5,n+6,n+7,n+8,n+9,n+10,n+11,n+12,n+13,n+14,n+15
static const uint8_t clip[832] = {
    [288]=RAMP16(0),RAMP16(16),RAMP16(32),RAMP16(48),
    RAMP16(64),RAMP16(80),RAMP16(96),RAMP16(112),
    RAMP16(128),RAMP16(144),RAMP16(160),RAMP16(176),
    RAMP16(192),RAMP16(208),RAMP16(224),RAMP16(240),
    [544 ... 831]=255
};
#undef RAMP16
static inline uint32_t rgb_word(int y,int blue,int green,int red){
    const uint8_t *sat=clip+288;
    int l=(y-16)*38139;
    return ((uint32_t)sat[(l+blue)>>15]<<24)|((uint32_t)sat[(l+green)>>15]<<16)|
           ((uint32_t)sat[(l+red)>>15]<<8)|255u;
}
static void rgb_lines(const RGBSlice *s){
    for(unsigned row=0;row<s->rows;row+=2){
        uint8_t *dst=s->out+row*s->pitch;
        const uint8_t *y=s->y+row*s->width;
        for(unsigned x=0;x<s->width;x+=8){
            /* Complete cache lines only. Both rows belong to this worker. */
            __asm__ volatile("dcbz 0,%0" :: "r"(dst+4*x) : "memory");
            __asm__ volatile("dcbz 0,%0" :: "r"(dst+s->pitch+4*x) : "memory");
            for(unsigned k=x;k<x+8;k+=2){
                unsigned i=row/2*(s->width/2)+k/2;
                int u=s->u[i]-128,v=s->v[i]-128;
                int blue=66126*u,green=-26640*v-12812*u,red=52298*v;
                #pragma GCC unroll 2
                for(unsigned j=0;j<2;j++){
                    const uint8_t *src=y+j*s->width+k;
                    uint32_t pair[2]={rgb_word(src[0],blue,green,red),rgb_word(src[1],blue,green,red)};
                    memcpy(__builtin_assume_aligned(dst+j*s->pitch+4*k,4),pair,8);
                }
            }
        }
    }
}
#endif

static int convert_slice(int unused,void *arg){
    (void)unused;
    const RGBSlice *s=arg;
#if defined(ESPRESSO) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    if(!(s->width&7u)&&!(((uintptr_t)s->out|s->pitch)&31u)){
        rgb_lines(s);
        return 0;
    }
#endif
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
