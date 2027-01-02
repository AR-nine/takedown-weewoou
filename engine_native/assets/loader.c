#include "core/engine.h"
#include "td_assets.h"
#include <whb/sdcard.h>
#include <stdlib.h>
#include <hal/texture_bytes.h>
Assets assets;
FILE *disc(const char *name){
    char path[384];const char *sd=WHBGetSdCardMountPath();
    if(!sd)return NULL;
    int n=snprintf(path,sizeof path,"%s/wiiu/apps/takedown_weewoou/game/%s",sd,name);
    return n>0&&(size_t)n<sizeof path?fopen(path,"rb"):NULL;
}
static unsigned word(const uint8_t *p){
    uint32_t v;memcpy(&v,p,4);return __builtin_bswap32(v);
}
static unsigned half(const uint8_t *p){return p[0]|p[1]<<8;}
static float fp(const uint8_t *p){
    unsigned x=word(p);float f;memcpy(&f,&x,4);
    return isfinite(f)&&fabsf(f)<50000?f:0;
}
static V xyz(const uint8_t *p){return (V){fp(p),fp(p+4),fp(p+8)};}
static bool reserve(Model *m,unsigned n,unsigned indices){
    if(n<3||n>65535||indices>512000)return false;
    m->points=calloc(n,sizeof(Point));m->indices=calloc(indices,2);
    m->nv=n;
    return m->points&&m->indices;
}
static void strip(Model *m,const uint8_t *data,unsigned n,unsigned cap){
    unsigned a=0,b=0;
    for(unsigned i=0;i<n&&m->ni+3<=cap;i++){
        unsigned c=half(data+i*2);
        if(i>=2&&a<m->nv&&b<m->nv&&c<m->nv&&a!=b&&a!=c&&b!=c){
            m->indices[m->ni++]=i&1?b:a;m->indices[m->ni++]=i&1?a:b;m->indices[m->ni++]=c;
        }
        a=b;b=c;
    }
}
static void vehicle(unsigned id){
    FILE *f=disc(id?"pveh/COMP/Car2.bgv":"pveh/COMP/Car1.bgv");
    if(!f)return;
    uint8_t *d=malloc(1024*1024);
    unsigned len=d?fread(d,1,1024*1024,f):0;
    fclose(f);
    if(len<1024||word(d)!=23)goto done;
    /* P8 car paint carries one 512x256 Morton image and per-livery
       256-entry BGRA palettes. Decode the first livery at load time. */
    unsigned tex=word(d+96);
    if(len>=0x204c0&&tex<=len-0x204c0&&word(d+tex+52)==11&&
       word(d+tex+56)==512&&word(d+tex+60)==256&&word(d+tex+20)==0x20080){
        uint8_t *paint=assets.paint[id]=malloc(512*256*4);
        const uint8_t *image=d+tex+128,*palette=image+512*256+64;
        if(paint)for(unsigned y=0;y<256;y++)for(unsigned x=0;x<512;x++){
            unsigned key=(x&256)<<8;
            for(unsigned i=0;i<8;i++)key|=(((x>>i)&1)|(((y>>i)&1)<<1))<<(2*i);
            const uint8_t *pixel=palette+image[key]*4;
            *paint++=pixel[2];*paint++=pixel[1];*paint++=pixel[0];*paint++=255;
        }
    }
    unsigned base=word(d+80);
    if(base>len-512)goto done;
    uint8_t *part=d+base;len-=base;
    unsigned verts=word(part+76),end=word(part+88),mesh=word(part);
    if(end>len||verts>=end||mesh>len-16||(end-verts)%24)goto done;
    Model *m=&assets.car[id];
    if(!reserve(m,(end-verts)/24,64000))goto done;
    for(unsigned j=0;j<m->nv;j++){
        const uint8_t *p=part+verts+j*24;
        unsigned packed=word(p+12);
        int ny=(int32_t)(packed<<10)>>21;
        float light=.66f+.32f*limit(ny/1023.f,0,1);
        unsigned cr=(id?38:251)*light,cg=(id?186:78)*light,cb=(id?235:27)*light;
        if(assets.paint[id])cr=cg=cb=145+110*light;
        V v=xyz(p);
        m->points[j]=(Point){v,fp(p+16),fp(p+20),(cr<<16)|(cg<<8)|cb};
    }
    /* Strip offsets are relative to the material entry. Retain body,
       underbody and window groups, with separate glass shading. */
    unsigned groups=part[mesh];
    for(unsigned g=0;g<groups&&g<16;g++){
        unsigned r=mesh+16+28*g;
        if(r>len-28)break;
        unsigned off=word(part+r+12),n=word(part+r+16);
        if(off>len-r||n>(len-r-off)/2)continue;
        unsigned first=m->ni;
        strip(m,part+r+off,n,64000);
        if(g==groups-1)for(unsigned i=first;i<m->ni;i++){
            Point *v=&m->points[m->indices[i]];
            v->color=v->p.y>.75f?0x86bcd4:0x193448;
        }
    }
    for(unsigned i=0;i<4;i++){
        V mount=xyz(d+(unsigned[]){0xe0,0x120,0x1a0,0x1e0}[i]);
        assets.wheel[id][i]=(V){copysignf(.82f,mount.x),.32f,copysignf(1.29f,mount.z)};
    }
done:
    free(d);
}
static void sector(const uint8_t *p,unsigned size){
    unsigned groups=word(p+96),base=word(p+92);
    if(!groups||groups>256||base>size||groups*144+80>size-base)return;
    unsigned start=base+groups*144+80;
    if(start!=word(p+84)+80||word(p+base+208)!=6)return;
    unsigned offs=word(p+base+216);
    if(offs>size-base-80)return;
    unsigned end=base+80+offs;
    if(end<=start||(end-start)%28||assets.sectors==80)return;
    Sector *s=assets.sector+assets.sectors++;
    s->center=xyz(p+48);
    unsigned cap=3*((size-end)/2);
    Model *m=&s->mesh;
    if(!reserve(m,(end-start)/28,cap))return;
    for(unsigned i=0;i<m->nv;i++){
        const uint8_t *v=p+start+i*28;
        unsigned rgb=word(v+16)&0xffffff;
        m->points[i]=(Point){xyz(v),fp(v+20),fp(v+24),((rgb&0xfefefe)>>1)+0x575d66};
    }
    for(unsigned i=0;i<groups;i++){
        unsigned rec=base+80+144*i;
        unsigned n=word(p+rec+132),off=word(p+rec+136);
        if(word(p+rec+128)!=6||off>size-rec||n>(size-rec-off)/2)continue;
        strip(m,p+rec+off,n,cap);
    }
}
static void circuit(void){
    FILE *f=disc("Tracks/US/C3_V1/streamed.dat");
    uint8_t *p=malloc(512*1024);
    V controls[80];unsigned used=0;
    while(f&&p&&used<80&&fread(p,1,112,f)==112){
        unsigned bytes=word(p+8);
        if(bytes<112||bytes>512*1024||fread(p+112,1,bytes-112,f)!=bytes-112)break;
        if(word(p)!=1||word(p+4)!=used)continue;
        V a=xyz(p+16),b=xyz(p+48);
        controls[used++]=(V){(a.x+b.x)*.5f,a.y+21,(a.z+b.z)*.5f};
        sector(p,bytes);
    }
    if(f)fclose(f);
    free(p);
    if(used<6){
        used=24;
        for(unsigned i=0;i<used;i++)controls[i]=(V){180*sinf(i*2*PI/used),0,260*cosf(i*2*PI/used)};
    }
    /* Uniform arc-length samples from a closed Catmull-Rom centreline
       fitted to the sector bounds. Both controllers share this surface. */
    V prev=controls[0];float remain=0;
    for(unsigned i=0;i<used;i++)for(unsigned j=1;j<=64;j++){
        float t=j/64.f,t2=t*t,t3=t2*t;
        float w[]={t2-.5f*(t3+t),1-2.5f*t2+1.5f*t3,.5f*t+2*t2-1.5f*t3,.5f*(t3-t2)};
        V next={0};
        for(unsigned k=0;k<4;k++){
            V c=controls[(i+k+used-1)%used];
            next.x+=w[k]*c.x;next.y+=w[k]*c.y;next.z+=w[k]*c.z;
        }
        float x=next.x-prev.x,z=next.z-prev.z,len=hypotf(x,z);
        while(remain<len&&assets.count<NODES){
            float t=remain/len;
            assets.path[assets.count++]=(Node){{prev.x+x*t,prev.y+(next.y-prev.y)*t,prev.z+z*t},x/len,z/len};
            remain+=8;
        }
        remain-=len;prev=next;
    }
    if(assets.count>4&&remain>5)assets.count--;
}
/* Validate the prepared record against the original BC3 payload.
   A missing cache never changes the requested material. */
static uint8_t *effect(const char *name,unsigned dim){
    FILE *txd=disc("Data/Global.txd");
    uint8_t h[128],*src=NULL,*dst=NULL;
    unsigned bytes=dim*dim;
    if(!txd||!fread(h,16,1,txd)||word(h)!=0x543c0000||word(h+4)!=0xbcdeed81||word(h+12)!=16)goto done;
    unsigned entries=word(h+8);
    for(unsigned i=0;i<entries&&i<4096;i++){
        if(fseek(txd,16+16*i,SEEK_SET)||!fread(h,16,1,txd))goto done;
        unsigned start=word(h+8);
        if(start>0x7fffffff-128||fseek(txd,start,SEEK_SET)||!fread(h,128,1,txd))goto done;
        if(word(h)!=0x40001||word(h+4)!=128||word(h+52)!=15||
           word(h+56)!=dim||word(h+60)!=dim||strncmp((char *)h+72,name,32))continue;
        src=malloc(bytes);if(!src||!fread(src,bytes,1,txd))goto done;
        dst=malloc(4*bytes);if(!dst)goto done;
        FILE *idx=td_cache_open("textures/textures.idx");
        FILE *raw=td_cache_open("textures/textures.rgba");
        bool cached=false;
        unsigned hash=td_crc32(src,bytes);
        uint32_t a[4],r[8];
        if(idx&&raw&&fread(a,16,1,idx)&&a[0]==0x54445431&&a[1]<=65536){
            for(unsigned j=0;j<a[1]&&fread(r,32,1,idx);j++){
                if(hash!=r[0]||r[1]!=15||r[2]!=dim||r[3]!=dim||r[4]!=bytes)continue;
                if(r[5]<=0x7fffffff-bytes&&r[6]<=0x7fffffff-4*bytes&&
                   !fseek(raw,r[5],SEEK_SET)&&fread(dst,bytes,1,raw)&&!memcmp(dst,src,bytes)&&
                   !fseek(raw,r[6],SEEK_SET)&&fread(dst,4*bytes,1,raw)&&td_crc32(dst,4*bytes)==r[7]){
                    cached=true;break;
                }
            }
        }
        if(idx)fclose(idx);
        if(raw)fclose(raw);
        HalTexImage im={HAL_TEX_BC3,dim,dim,src,bytes,0};
        if(!cached&&!hal_tex_expand_bc(&im,dst,4*bytes,4*dim)){free(dst);dst=NULL;}
        xr_telemetry_note("telemetry=effect tex=%s cached=%u valid=%u",name,cached,dst!=NULL);
        break;
    }
done:
    free(src);if(txd)fclose(txd);
    return dst;
}
static void road_texture(void){
    FILE *idx=td_cache_open("textures/textures.idx");
    FILE *raw=td_cache_open("textures/textures.rgba");
    uint32_t header[4],r[8];
    if(idx&&raw&&fread(header,16,1,idx)&&header[0]==0x54445431&&header[1]<=65536){
        for(unsigned i=0;i<header[1]&&fread(r,32,1,idx);i++){
            if(r[2]!=128||r[3]!=128||r[6]>0x7fffffff-65536)continue;
            uint8_t *pixels=malloc(65536);
            if(!pixels)break;
            if(!fseek(raw,r[6],SEEK_SET)&&fread(pixels,65536,1,raw)&&td_crc32(pixels,65536)==r[7]){
                for(unsigned j=0;j<65536;j+=4){
                    unsigned l=205+(pixels[j]+pixels[j+1]+pixels[j+2])/16;
                    pixels[j]=pixels[j+1]=pixels[j+2]=l;pixels[j+3]=255;
                }
                assets.tw=assets.th=128;assets.texture=pixels;break;
            }
            free(pixels);
        }
    }
    if(idx)fclose(idx);
    if(raw)fclose(raw);
}
void load_assets(void){
    td_cache_init();
    uint8_t header[112];
    FILE *f=disc("Tracks/US/C3_V1/CRASH1.RWS");
    assets.raceData=f&&fread(header,112,1,f)&&word(header)==0x80d&&word(header+12)==0x80e;
    if(f)fclose(f);
    f=disc("Tracks/US/C3_V1/Gamedata.bgd");
    assets.gameData=f&&fread(header,112,1,f)&&word(header)==9;
    if(f)fclose(f);
    f=disc("Tracks/US/C3_V1/SOUND.AWD");
    if(f&&fread(header,112,1,f)&&word(header)==0x809&&word(header+8)==4096&&
       !fseek(f,4096,SEEK_SET)){
        assets.hitCount=fread(assets.hit,2,24000,f);
        for(unsigned i=0;i<assets.hitCount;i++)assets.hit[i]=__builtin_bswap16(assets.hit[i]);
    }
    if(f)fclose(f);
    vehicle(0);vehicle(1);circuit();road_texture();
    assets.shadow=effect("blobbyshadow",128);
    assets.smoke=effect("fxsmoke",64);
    xr_telemetry_note("telemetry=native_assets crash1_rws=%u bgd=%u sectors=%u samples=%u car_indices=%u,%u texture=%u hit=%u",
        assets.raceData,assets.gameData,assets.sectors,assets.count,assets.car[0].ni,assets.car[1].ni,assets.tw,assets.hitCount);
}
static void discard(Model *m){free(m->points);free(m->indices);}
void release_assets(void){
    for(unsigned i=0;i<assets.sectors;i++)discard(&assets.sector[i].mesh);
    free(assets.paint[0]);free(assets.paint[1]);
    free(assets.smoke);free(assets.shadow);
    discard(assets.car);discard(assets.car+1);free(assets.texture);
}
