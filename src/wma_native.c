/* One decoder per stream. The guest retains ASF demux, file ownership,
 * stream scheduling and SSL callbacks. All lengths here count stereo frames. */
#include "wma_native.h"
#include "td_assets.h"
#include "td_pcm_ahead.h"
#include "xr_telemetry.h"
#include <coreinit/time.h>
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
#include <libavutil/intreadwrite.h>
#include <libavutil/mem.h>
#include <string.h>
#include <stdbool.h>

enum { FIFO = 65536, HISTORY = 3, MUSIC_BLOCK = 7431 };
typedef struct { uint32_t magic,track,hz,count; PcmRecord record[]; } PcmIndex;
struct TDWma {
    AVCodecContext *ctx;
    AVPacket *packet;
    AVFrame *frame;
    unsigned read, count, packets;
    uint64_t ticks, frames;
    FILE *cache;
    TdPcmAhead *ahead;
    const uint8_t *pinned;
    PcmIndex *index;
    uint8_t history[HISTORY][MUSIC_BLOCK];
    uint8_t scratch[15*2048*4];
    uint8_t pcm[FIFO * 4];
};

static void close_pcm(TDWma *w) {
    /* The worker borrows both objects until the OS confirms exit. */
    if(td_pcm_stop(w->ahead)) {
        if(w->cache)fclose(w->cache);
        av_free(w->index);
    } else xr_telemetry_note("telemetry=td_pcm_join_failed");
    w->cache=NULL;
    w->index=NULL;
    w->ahead=NULL;
    w->pinned=NULL;
}

void td_wma_close(TDWma *w) {
    if (!w) return;
    close_pcm(w);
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

static int decode_block(TDWma *w,const uint8_t *data,unsigned length,bool discard) {
    if (data) {
        if (av_packet_make_writable(w->packet)<0) return -1;
        memcpy(w->packet->data,data,length);
        memset(w->packet->data+length,0,AV_INPUT_BUFFER_PADDING_SIZE);
    }
    int rc=avcodec_send_packet(w->ctx,data?w->packet:NULL);
    if (rc<0) return rc;
    AVFrame *f=w->frame;
    while ((rc=avcodec_receive_frame(w->ctx,f))==0) {
        if(discard){av_frame_unref(f);continue;}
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
    return 0;
}

static void try_pcm(TDWma *w,uint32_t key) {
    char path[56];
    snprintf(path,sizeof path,"audio/%08x.idx",key);
    FILE *f=td_cache_open(path);
    if(!f)return;
    PcmIndex header,*idx=NULL;
    uint32_t check;
    if(fread(&header,sizeof header,1,f)==1&&header.magic==0x54444131&&
       header.track<44&&header.hz==44100&&header.count&&header.count<=4096){
        unsigned n=sizeof header+(header.count+1)*sizeof(PcmRecord);
        idx=av_malloc(n);
        if(idx){
            *idx=header;
            if(fread(idx->record,sizeof(PcmRecord),idx->count+1,f)!=idx->count+1||
               fread(&check,4,1,f)!=1||td_crc32((const uint8_t *)idx,n)!=check)
                av_freep(&idx);
        }
    }
    fclose(f);
    if(!idx)return;
    snprintf(path,sizeof path,"audio/%08x.pcm",key);
    w->cache=td_cache_open(path);
    if(!w->cache){av_free(idx);return;}
    w->index=idx;
    w->ahead=td_pcm_start(w->cache,idx->record,idx->count+1);
    xr_telemetry_note("telemetry=td_pcm_prefetch track=%u enabled=%u",idx->track,!!w->ahead);
}

static bool read_pcm(TDWma *w,const uint8_t *data,uint32_t hash){
    if(w->packets>w->index->count ||
       (data!=NULL)!=(w->packets<w->index->count))return false;
    PcmRecord rec=w->index->record[w->packets];
    unsigned n=rec.frames;
    int units=data?(int)(data[0]&15)-(w->packets?0:3):1;
    if(rec.source!=hash||units<0||n!=(unsigned)units*2048||n>FIFO-w->count)return false;
    /* Validate before publishing a new write position. Partial reads may
     * modify only spare FIFO space and are safe to overwrite on fallback. */
    unsigned at=(w->read+w->count)&(FIFO-1);
    unsigned head=n<FIFO-at?n:FIFO-at;
    if(w->ahead) {
        /* The production adapter feeds only when empty. The producer
         * cannot reuse this block until the final guest read. */
        if(n && !w->count) {
            w->pinned=td_pcm_peek(w->ahead,w->packets);
            if(!w->pinned)return false;
        } else if(!td_pcm_take(w->ahead,w->packets,w->pcm+4*at,4*head,w->pcm))return false;
        if(!(w->packets%128)||!data) {
            TdPcmStats q=td_pcm_stats(w->ahead);
            xr_telemetry_note("telemetry=td_pcm_queue track=%u packet=%u blocks=%u ready=%u waits=%u slots=%u core=%u",
                              w->index->track,w->packets,q.blocks,q.ready,q.waits,q.slots,q.core);
        }
    } else {
        uint8_t *dst=head<n?w->scratch:w->pcm+4*at;
        if(fread(dst,4,n,w->cache)!=n||td_crc32(dst,4*n)!=rec.output)return false;
        if(head<n){
            memcpy(w->pcm+4*at,dst,4*head);
            memcpy(w->pcm,dst+4*head,4*(n-head));
        }
    }
    if(data)memcpy(w->history[w->packets%HISTORY],data,MUSIC_BLOCK);
    w->frames+=n;
    w->count+=n;
    if(!w->packets||!(w->packets%128)||!data)
        xr_telemetry_note("telemetry=td_pcm_cache track=%u packet=%u frames=%u eof=%u",
            w->index->track,w->packets,n,!data);
    return true;
}

int td_wma_feed(TDWma *w,const uint8_t *data,unsigned length) {
    if (!w || (data?length!=(unsigned)w->ctx->block_align:length!=0)) return -1;
    uint64_t start=OSGetSystemTime();
    /* Comparison builds and early drain may feed ahead of the consumer.
     * Preserve their unread tail before advancing or closing the cache. */
    if(w->pinned) {
        memcpy(w->pcm,w->pinned,4*w->count);
        w->read=0;
        w->pinned=NULL;
        td_pcm_release(w->ahead);
    }
    uint32_t hash=0;
    if(length==MUSIC_BLOCK && (!w->packets||w->cache)){
        hash=td_crc32(data,length);
        if(!w->packets)try_pcm(w,hash);
    }
    if(!w->cache||!read_pcm(w,data,hash)){
        if(w->cache){
            xr_telemetry_note("telemetry=td_pcm_fallback track=%u packet=%u",w->index->track,w->packets);
            close_pcm(w);
            /* Warm the WMAv2 bit reservoir and synthesis overlap without
             * duplicating PCM or guest notifications. The queued tail
             * belongs to SSL and must remain untouched. */
            unsigned first=w->packets>HISTORY?w->packets-HISTORY:0;
            for(unsigned i=first;i<w->packets;i++){
                int result=decode_block(w,w->history[i%HISTORY],MUSIC_BLOCK,true);
                if(result<0)return result;
            }
        }
        int result=decode_block(w,data,length,false);
        if(result<0)return result;
    }
    w->ticks+=OSGetSystemTime()-start;
    if (++w->packets<=3 || !(w->packets&63))
        xr_telemetry_note(w->cache?"telemetry=pcm_read packets=%u frames=%llu read_us=%llu buffered=%u":
            "telemetry=wma_native packets=%u frames=%llu decode_us=%llu buffered=%u",
            w->packets,(unsigned long long)w->frames,(unsigned long long)OSTicksToMicroseconds(w->ticks),w->count);
    return 0;
}

unsigned td_wma_available(TDWma *w) { return w?w->count:0; }

unsigned td_wma_read(TDWma *w,uint8_t *le,unsigned frames) {
    if (!w || !le) return 0;
    unsigned n=frames<w->count?frames:w->count;
    if(w->pinned) {
        memcpy(le,w->pinned,4*n);
        w->count-=n;
        if(w->count)w->pinned+=4*n;
        else {
            w->pinned=NULL;
            td_pcm_release(w->ahead);
        }
        return n;
    }
    unsigned head=n<FIFO-w->read?n:FIFO-w->read;
    memcpy(le,w->pcm+w->read*4,head*4);
    if (head<n) memcpy(le+head*4,w->pcm,(n-head)*4);
    w->read=(w->read+n)&(FIFO-1);
    w->count-=n;
    return n;
}
