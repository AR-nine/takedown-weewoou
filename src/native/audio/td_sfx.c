/* Static Xbox IMA SFX. Called synchronously by the core's VP mixer, including
 * its controlled catch-up when a guest changes a voice. No allocation, guest
 * stores, locks or AX calls belong in this callback. */
#include "xr_apu_port.h"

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
