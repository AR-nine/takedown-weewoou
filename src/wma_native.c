/* One decoder per stream. The guest retains ASF demux, file ownership,
 * stream scheduling and SSL callbacks. All lengths here count stereo frames. */
#include "wma_native.h"
#include "xr_telemetry.h"
#include <coreinit/time.h>
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libavutil/intreadwrite.h>
#include <libavutil/mem.h>
#include <string.h>
#include <stdbool.h>

enum { FIFO = 65536 };
struct TDWma {
    AVCodecContext *ctx;
    AVPacket *packet;
    AVFrame *frame;
    unsigned read, count, packets;
    uint64_t ticks, frames;
    uint8_t pcm[FIFO * 4];
};

void td_wma_close(TDWma *w) {
    if (!w) return;
    av_packet_free(&w->packet);
    av_frame_free(&w->frame);
    avcodec_free_context(&w->ctx);
    av_free(w);
}

TDWma *td_wma_open(uint32_t rate,uint32_t avg_bytes,uint32_t align,uint32_t channels,
                   uint32_t samples,uint32_t flags) {
    /* EA Trax and the short DJ introductions use different ASF block sizes. */
    bool track=rate==44100 && avg_bytes==20002 && align==7431;
    bool intro=rate==48000 && avg_bytes==20001 && align==6827;
    if ((!track && !intro) || channels!=2 || samples!=34816 || flags!=15) return NULL;
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_WMAV2);
    if (!codec) return NULL;
    TDWma *w=av_mallocz(sizeof *w);
    if (!w) return NULL;
    AVCodecContext *ctx=w->ctx=avcodec_alloc_context3(codec);
    w->packet=av_packet_alloc();
    w->frame=av_frame_alloc();
    if (!ctx || !w->packet || !w->frame) goto fail;
    av_channel_layout_default(&ctx->ch_layout,channels);
    ctx->sample_rate=rate;
    ctx->bit_rate=8*avg_bytes;
    ctx->block_align=align;
    ctx->bits_per_coded_sample=16;
    ctx->thread_count=1;
    /* Let libavcodec trim the two-frame WMAv2 synthesis delay. */
    ctx->extradata_size=10;
    ctx->extradata=av_mallocz(10+AV_INPUT_BUFFER_PADDING_SIZE);
    if (!ctx->extradata) goto fail;
    AV_WL32(ctx->extradata,samples);
    AV_WL16(ctx->extradata+4,flags);
    AV_WL32(ctx->extradata+6,4*align+1);
    if (avcodec_open2(ctx,codec,NULL)<0 || av_new_packet(w->packet,align)<0) goto fail;
    return w;
fail:
    td_wma_close(w);
    return NULL;
}

static inline uint16_t pcm16(float x) {
    float v=x*32768.f;
    if (!(v>-32768.f)) return 0x8000;
    if (v>=32767.f) return 0x7fff;
    /* At 1.5 * 2^23, binary32 spacing is one across the entire
     * S16 range. Round once (nearest-even) without a PPC int64
     * conversion. The low 16 bits already contain the signed result. */
    float biased=v+0x1.8p23f;
    uint32_t bits;
    memcpy(&bits,&biased,sizeof bits);
    return (uint16_t)bits;
}

int td_wma_feed(TDWma *w,const uint8_t *data,unsigned length) {
    if (!w || (data?length!=(unsigned)w->ctx->block_align:length!=0)) return -1;
    uint64_t start=OSGetSystemTime();
    if (data) {
        if (av_packet_make_writable(w->packet)<0) return -1;
        memcpy(w->packet->data,data,length);
        memset(w->packet->data+length,0,AV_INPUT_BUFFER_PADDING_SIZE);
    }
    int rc=avcodec_send_packet(w->ctx,data?w->packet:NULL);
    if (rc<0) return rc;
    AVFrame *f=w->frame;
    while ((rc=avcodec_receive_frame(w->ctx,f))==0) {
        unsigned n=f->nb_samples;
        if (f->format!=AV_SAMPLE_FMT_FLTP || f->ch_layout.nb_channels!=2 ||
            n>FIFO-w->count || !f->data[0] || !f->data[1]) {
            av_frame_unref(f);
            return -1;
        }
        const float *l=(const float *)f->data[0], *r=(const float *)f->data[1];
        unsigned base=w->read+w->count;
        for (unsigned i=0;i<n;i++) {
            uint32_t pair=pcm16(l[i])|((uint32_t)pcm16(r[i])<<16);
            AV_WL32(w->pcm+4*((base+i)&(FIFO-1)),pair);
        }
        w->frames+=n;
        w->count+=n;
        av_frame_unref(f);
    }
    if (rc!=AVERROR_EOF && rc!=AVERROR(EAGAIN)) return rc;
    w->ticks+=OSGetSystemTime()-start;
    if (++w->packets<=3 || !(w->packets&63))
        xr_telemetry_note("telemetry=wma_native packets=%u frames=%llu decode_us=%llu buffered=%u",
            w->packets,(unsigned long long)w->frames,(unsigned long long)OSTicksToMicroseconds(w->ticks),w->count);
    return 0;
}

unsigned td_wma_available(TDWma *w) { return w?w->count:0; }

unsigned td_wma_read(TDWma *w,uint8_t *le,unsigned frames) {
    if (!w || !le) return 0;
    unsigned n=frames<w->count?frames:w->count;
    unsigned head=n<FIFO-w->read?n:FIFO-w->read;
    memcpy(le,w->pcm+w->read*4,head*4);
    if (head<n) memcpy(le+head*4,w->pcm,(n-head)*4);
    w->read=(w->read+n)&(FIFO-1);
    w->count-=n;
    return n;
}
