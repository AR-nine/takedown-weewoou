/* Static Xbox IMA SFX. Called synchronously by the core's VP mixer, including
 * its controlled catch-up when a guest changes a voice. No allocation, guest
 * stores, locks or AX calls belong in this callback. */
#include "xr_apu_port.h"
#include <string.h>

/* Use exact, separately truncated shifts from the MCPX predictor. The
 * largest unsigned magnitude fits 16 bits. There is one row per step index. */
#define ROW(s) { (s)/8, (s)/8+(s)/4, (s)/8+(s)/2, (s)/8+(s)/2+(s)/4, \
                 (s)/8+(s), (s)/8+(s)+(s)/4, (s)/8+(s)+(s)/2, (s)/8+(s)+(s)/2+(s)/4 }
static const uint16_t magnitude[][8] __attribute__((aligned(32)))={
    ROW(7),ROW(8),ROW(9),ROW(10),ROW(11),ROW(12),ROW(13),ROW(14),
    ROW(16),ROW(17),ROW(19),ROW(21),ROW(23),ROW(25),ROW(28),ROW(31),
    ROW(34),ROW(37),ROW(41),ROW(45),ROW(50),ROW(55),ROW(60),ROW(66),
    ROW(73),ROW(80),ROW(88),ROW(97),ROW(107),ROW(118),ROW(130),ROW(143),
    ROW(157),ROW(173),ROW(190),ROW(209),ROW(230),ROW(253),ROW(279),ROW(307),
    ROW(337),ROW(371),ROW(408),ROW(449),ROW(494),ROW(544),ROW(598),ROW(658),
    ROW(724),ROW(796),ROW(876),ROW(963),ROW(1060),ROW(1166),ROW(1282),ROW(1411),
    ROW(1552),ROW(1707),ROW(1878),ROW(2066),ROW(2272),ROW(2499),ROW(2749),ROW(3024),
    ROW(3327),ROW(3660),ROW(4026),ROW(4428),ROW(4871),ROW(5358),ROW(5894),ROW(6484),
    ROW(7132),ROW(7845),ROW(8630),ROW(9493),ROW(10442),ROW(11487),ROW(12635),ROW(13899),
    ROW(15289),ROW(16818),ROW(18500),ROW(20350),ROW(22385),ROW(24623),ROW(27086),ROW(29794),
    ROW(32767),
};
#undef ROW
_Static_assert(sizeof magnitude/sizeof magnitude[0]==89,"IMA step index span");

static inline int expand(int predictor,unsigned code,int *index){
    static const int8_t adjustment[8]={-1,-1,-1,-1,2,4,6,8};
    unsigned m=code&7;
    int d=magnitude[*index][m];
    predictor+=(code&8)?-d:d;
    int next=*index+adjustment[m];
    *index=next<0?0:(next>88?88:next);
    return predictor< -32768?-32768:(predictor>32767?32767:predictor);
}

bool xr_port_decode_adpcm(const uint8_t *block,size_t bytes,unsigned ch,
                          int16_t *out,size_t capacity){
    if(!block||!out||(ch!=1&&ch!=2)||bytes!=36*ch||capacity<XR_ADPCM_FRAMES*ch)
        return false;

    for(unsigned c=0;c<ch;c++){
        const uint8_t *p=block+4*c;
        int predictor=(int16_t)(p[0]|((unsigned)p[1]<<8));
        int index=(int8_t)p[2]; /* header byte 3 is reserved */
        index=index<0?0:(index>88?88:index);
        unsigned k=c;
        out[k]=(int16_t)predictor;
        /* Four bytes per channel in each group, low nibble first.
         * The last high nibble is padding, not a 65th frame. */
        for(unsigned g=0;g<8;g++){
            p+=4*ch;
            for(unsigned j=0;j<4;j++){
                unsigned b=p[j];
                predictor=expand(predictor,b,&index);
                out[k+=ch]=(int16_t)predictor;
                if(g==7&&j==3)break;
                predictor=expand(predictor,b>>4,&index);
                out[k+=ch]=(int16_t)predictor;
            }
        }
    }
    return true;
}

/* CPU0's audio worker writes directly into the pending AX stereo periods.
 * A synchronous guest lock/seek still uses the core fallback. Never queue
 * guest pointers beyond this call; the owner can remap a page at unlock. */
static inline int read_s16(const uint8_t *p){
    return (int16_t)((unsigned)p[0]|((unsigned)p[1]<<8));
}

/* Each run is bounded by one page (PCM) or one decoded IMA block. Keep the
 * original Q21 nearest-sample rule and signed Q15 truncation. */
static inline void mix_span(int32_t *dst,const uint8_t *src,const int16_t *ima,
                            unsigned n,unsigned ch,uint32_t phase,uint32_t step,
                            int gl,int gr){
    /* Unit-rate SFX already have one source frame per AX sample.
     * The caller clips n at the loop, block and page boundaries. */
    if(step==(1u<<21)){
        for(unsigned i=0;i<n;i++){
            unsigned k=i*ch;
            int left=ima?ima[k]:read_s16(src+2*k);
            int right=ch==1?left:(ima?ima[k+1]:read_s16(src+2*k+2));
            dst[2*i]+=left*gl/32768;
            dst[2*i+1]+=right*gr/32768;
        }
        return;
    }
    if(ch==1&&gl==gr){
        for(unsigned i=0;i<n;i++,phase+=step){
            unsigned k=phase>>21;
            int x=ima ? ima[k] : read_s16(src+2*k);
            int v=x*gl/32768;
            dst[2*i]+=v;
            dst[2*i+1]+=v;
        }
        return;
    }
    for(unsigned i=0;i<n;i++,phase+=step){
        unsigned k=(phase>>21)<<(ch-1);
        int l=ima ? ima[k] : read_s16(src+2*k);
        int r=ch==1 ? l : (ima ? ima[k+1] : read_s16(src+2*k+2));
        dst[2*i]+=l*gl/32768;
        dst[2*i+1]+=r*gr/32768;
    }
}

bool xr_port_mix_sfx(const XrSfxRun *r,XrSfxPeriod *ring,unsigned capacity,
                     uint64_t first,unsigned count){
    if(!r||!ring||!r->map||!capacity||(capacity&(capacity-1))||count>capacity||
       (r->channels!=1&&r->channels!=2)||r->position>=r->end||r->end>0x1000000u||
       (r->loop&&r->loop_start>=r->end)||r->base>=XR_RAM_BYTES||
       r->phase_q21>=1u<<21||!r->step_q21||r->step_q21>(UINT32_MAX-0x1fffffu)/32||
       r->left_q15>32768||r->right_q15>32768)return false;
    unsigned ch=r->channels;
    bool ima=r->format==XR_APU_XBOX_ADPCM;
    if(!ima&&(r->format!=XR_APU_PCM16||(r->base&(2*ch-1))))return false;
    unsigned pos=r->position,phase=r->phase_q21,step=r->step_q21;
    int gl=(int)r->left_q15,gr=(int)r->right_q15;
    unsigned loaded=UINT32_MAX,mapped=UINT32_MAX;
    const uint8_t *page=NULL;
    int16_t decoded[128];
    for(unsigned i=0;i<count;i++){
        uint64_t tag=first+i;
        XrSfxPeriod *period=&ring[(unsigned)tag&(capacity-1)];
        for(unsigned j=0;j<32;){
            if(pos>=r->end){
                if(!r->loop)return true;
                pos=pos==r->end?r->loop_start:
                    r->loop_start+(pos-r->end)%(r->end-r->loop_start);
            }
            unsigned block=pos>>6;
            uint32_t address=r->base+(ima ? block*36*ch : pos<<ch);
            uint32_t base=address&~4095u,offset=address&4095;
            if(base!=mapped){
                if(base>=XR_RAM_BYTES||!(page=r->map(r->context,base)))return true;
                mapped=base;
            }
            /* One or two S16 channels give a 2- or 4-byte frame. */
            unsigned span=(4096-offset)>>ch;
            if(ima){
                if(loaded!=block){
                    const uint8_t *src=page+offset;
                    unsigned bytes=36*ch,remain=4096-offset;
                    uint8_t split[72];
                    if(bytes>remain){
                        if(base>=XR_RAM_BYTES-4096)return true;
                        const uint8_t *next=r->map(r->context,base+4096);
                        if(!next)return true;
                        memcpy(split,src,remain);
                        memcpy(split+remain,next,bytes-remain);
                        src=split;
                    }
                    if(!xr_port_decode_adpcm(src,bytes,ch,decoded,128))return true;
                    loaded=block;
                }
                span=64-(pos&63);
            }
            if(span>r->end-pos)span=r->end-pos;
            unsigned n=32-j;
            if(((phase+(n-1)*step)>>21)>=span)
                n=1+(((span-1)<<21)+0x1fffffu-phase)/step;
            if(period->period!=tag){
                memset(period->pcm,0,sizeof period->pcm);
                period->period=tag;
            }
            int32_t *dst=period->pcm+2*j;
            if(ima)mix_span(dst,NULL,decoded+(pos&63)*ch,n,ch,phase,step,gl,gr);
            else mix_span(dst,page+offset,NULL,n,ch,phase,step,gl,gr);
            phase+=n*step;
            pos+=phase>>21;
            phase&=0x1fffffu;
            j+=n;
        }
    }
    return true;
}
