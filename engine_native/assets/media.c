#include "core/engine.h"
#include "td_assets.h"
#include "td_h264.h"
#include <hal/audio_ax.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/core.h>

static FILE *video,*indexFile;
static uint8_t au[2097152],y[640*480],u[320*240],v[320*240];
static unsigned frames;
void video_close(void){
    td_h264_close();
    if(video)fclose(video);
    if(indexFile)fclose(indexFile);
    video=indexFile=NULL;frames=0;
}
bool video_next(uint32_t *out){
    static bool tried;
    if(!tried){
        tried=true;
        indexFile=td_cache_open("video/f44bc161.idx");
        video=td_cache_open("video/f44bc161.264");
        uint32_t h[4];
        if(!indexFile||!video||!fread(h,16,1,indexFile)||h[0]!=0x54445631||
            h[1]!=640||h[2]!=480||!td_h264_begin(640,480))goto fail;
        frames=h[3];
    }
    if(!frames)return false;
    uint32_t pic[4];
    uint8_t *planes[]={y,u,v};
    if(!fread(pic,16,1,indexFile))goto fail;
    /* Zero AU length repeats the last decoded picture at the same PTS cadence. */
    if(!pic[2]){frames--;return false;}
    if(pic[2]>sizeof au||
       !fread(au,pic[2],1,video)||td_crc32(au,pic[2])!=pic[3]||
       !td_h264_frame(au,pic[2],planes))goto fail;
    for(unsigned i=0;i<480;i++)for(unsigned j=0;j<640;j++){
        unsigned a=i*640+j,b=(i>>1)*320+(j>>1);
        int l=298*(y[a]-16)+128,cb=u[b]-128,cr=v[b]-128;
        int r=(l+409*cr)>>8,g=(l-100*cb-208*cr)>>8,blue=(l+516*cb)>>8;
        out[a]=(unsigned)limit(r,0,255)<<24|(unsigned)limit(g,0,255)<<16|
               (unsigned)limit(blue,0,255)<<8|255;
    }
    frames--;
    return true;
fail:
    video_close();
    xr_telemetry_note("telemetry=native_video fallback=title");
    return false;
}
atomic_bool musicHeld;
static int16_t pcm[32768*2],mix[1024*2];
int stream_thread(int argc,void *argv){
    (void)argc;(void)argv;
    load_assets();
    FILE *music=td_cache_open("audio/0833f181.pcm");
    bool ax=hal_audio_ax_init(44100);
    xr_telemetry_note("telemetry=native_audio ax=%u pcm=%u core=%u",ax,music!=NULL,OSGetCoreId());
    atomic_store(&loaded,true);
    unsigned pos=0,len=0,serial=0,hit=assets.hitCount;
    float phase=0;unsigned fraction=0;
    while(ax&&!atomic_load(&quitting)){
        hal_audio_ax_pump();
        if(hal_audio_ax_queued_samples()>6144){OSSleepTicks(OSMillisecondsToTicks(3));continue;}
        unsigned event=atomic_load(&hitSerial);
        if(event!=serial){hit=fraction=0;serial=event;}
        bool play=music&&!atomic_load(&musicHeld);
        unsigned engine=atomic_load(&rpm);
        for(unsigned i=0;i<1024;i++){
            if(play&&pos==len){
                pos=0;len=fread(pcm,4,32768,music);
                if(!len){rewind(music);len=fread(pcm,4,32768,music);}
                if(!len){fclose(music);music=NULL;play=false;}
            }
            phase+=engine/1323000.f;if(phase>=1)phase-=1;
            int s=engine?(int)(2100*(phase-.5f)):0;
            if(hit<assets.hitCount){
                s+=assets.hit[hit]/2;
                fraction+=24000;
                if(fraction>=44100){fraction-=44100;hit++;}
            }
            for(unsigned ch=0;ch<2;ch++){
                int track=play?(int16_t)__builtin_bswap16(pcm[2*pos+ch]):0;
                mix[2*i+ch]=limit(track/2+s,-32768,32767);
            }
            if(play)pos++;
        }
        if(!hal_audio_ax_submit_samples(mix,1024))break;
    }
    if(music)fclose(music);
    if(ax)hal_audio_ax_shutdown();
    return 0;
}
