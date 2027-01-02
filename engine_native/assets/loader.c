#include "core/engine.h"
#include "td_assets.h"
#ifndef TD_HOST
#include <whb/sdcard.h>
#endif
#include <stdlib.h>
#include <hal/texture_bytes.h>
Assets assets;
#ifndef TD_HOST
FILE *disc(const char *name){
    char path[384];const char *sd=WHBGetSdCardMountPath();
    if(!sd)return NULL;
    int n=snprintf(path,sizeof path,"%s/wiiu/apps/takedown_weewoou/game/%s",sd,name);
    return n>0&&(size_t)n<sizeof path?fopen(path,"rb"):NULL;
}
#endif
static unsigned word(const uint8_t *p){
    return (unsigned)p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;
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
/* VehiclePhysics registration order in sub_00132D10. Values remain on disc. */
static const struct {const char *label,*group;} property[]={
#include "values.inc"
};
static uint8_t *database;
static unsigned entries;
static uint32_t crc[256];
static bool database_open(void){
    FILE *f=disc("Data/vdb.xml");
    if(!f)return false;
    uint8_t header[20];
    bool ok=fread(header,20,1,f)&&word(header)==2;
    entries=ok?word(header+4):0;
    if(entries&&entries<=65536)database=malloc(entries*8);
    ok=database&&fread(database,8,entries,f)==entries;
    /* sub_00190430: 003F7448/58 have four DWORDs each. Their values
       in the VDB index are file offsets. 003F7444 is an inline DWORD. */
    assets.slam=(struct SlamTable){0};
    unsigned loaded=0;
    for(unsigned i=0;ok&&i<entries;i++){
        unsigned key=word(database+8*i+4),value=word(database+8*i);
        if(key==0x415AAE79u){assets.slam.burning=value;loaded|=4;}
        if(key!=0x94CC99C6u&&key!=0x2D5067ADu)continue;
        unsigned table=key==0x2D5067ADu;
        uint8_t data[16];
        if(value<20+8*entries||value>word(header+16)||word(header+16)-value<16||
           fseek(f,(long)value,SEEK_SET)||fread(data,1,16,f)!=16)continue;
        for(unsigned j=0;j<4;j++)assets.slam.types[table][j]=word(data+4*j);
        loaded|=1u<<table;
    }
    assets.slam.valid=loaded==7;
    fclose(f);
    if(!ok)return false;
    for(unsigned i=1;i<entries;i++)
        if((int32_t)word(database+8*i+4)<(int32_t)word(database+8*i-4))return false;
    for(unsigned i=0;i<256;i++){
        unsigned x=i;
        for(int j=0;j<8;j++)x=(x>>1)^((x&1)?0xedb88320u:0);
        crc[i]=x;
    }
    return true;
}
static void parameters(Tune *t,const char *folder,unsigned n,bool traffic){
    for(unsigned i=0;i<(traffic?9:59);i++){
        char key[180];
        int len=snprintf(key,sizeof key,"%s%s/../Export/ValueDB/VehiclePhysics/%sCAR%u.cfg",
            property[i].label,property[i].group,folder,n);
        if(len<0||(unsigned)len>=sizeof key)return;
        /* sub_001AF250 uses SAR, signed keys, and no final complement. */
        int32_t hash=-1;
        for(int j=0;j<len;j++)hash=(hash>>8)^crc[(hash^key[j])&255];
        unsigned lo=0,hi=entries;
        while(lo<hi){
            unsigned mid=(lo+hi)/2;
            if((int32_t)word(database+8*mid+4)<hash)lo=mid+1;else hi=mid;
        }
        if(lo==entries||word(database+8*lo+4)!=(unsigned)hash)return;
        unsigned bits=word(database+8*lo);
        memcpy(t->v+i,&bits,4);
        if(!isfinite(t->v[i]))return;
        t->fields++;
    }
    while(t->gears<6&&t->v[35+t->gears]>0)t->gears++;
}
static bool hull(Hull *h,const uint8_t *p){
    if(word(p)!=28||word(p+8)!=800)return false;
    h->count=p[24];h->triangles=p[25];
    if(h->count<4||h->count>22||!h->triangles||h->triangles>40)return false;
    for(unsigned i=0;i<h->count;i++){
        V v=xyz(p+800+16*i);v.x=-v.x;
        h->points[i]=v;
        h->halfWidth=fmaxf(h->halfWidth,fabsf(v.x));
        h->front=fmaxf(h->front,v.z);
        h->back=fmaxf(h->back,-v.z);
    }
    for(unsigned i=0;i<h->triangles;i++)for(unsigned j=0;j<3;j++){
        unsigned k=p[28+3*i+j];
        if(k>=h->count)return false;
        h->faces[i][j]=k;
    }
    return h->halfWidth>0&&h->front+h->back>0;
}
static void vehicle(const char *folder,unsigned number,bool traffic){
    if(assets.models>=FLEET)return;
    char name[80];
    snprintf(name,sizeof name,"pveh/%s/Car%u.%s",folder,number,traffic?"btv":"bgv");
    FILE *f=disc(name);
    if(!f)return;
    Vehicle *car=assets.fleet+assets.models;
    uint8_t *d=malloc(1024*1024);
    unsigned len=d?fread(d,1,1024*1024,f):0;
    fclose(f);
    if(len<0x1560||word(d)!=23||!hull(&car->hull,d+0x1060))goto done;
    parameters(&car->tune,folder,number,traffic);
    unsigned tex=word(d+96);
    if(len>=0x204c0&&tex<=len-0x204c0&&word(d+tex+52)==11&&
       word(d+tex+56)==512&&word(d+tex+60)==256&&word(d+tex+20)==0x20080){
        uint8_t *paint=car->paint=malloc(512*256*4);
        const uint8_t *image=d+tex+128,*palette=image+512*256+64;
        static unsigned morton[256];
        if(!morton[1])for(unsigned i=0;i<256;i++)
            for(unsigned j=0;j<8;j++)morton[i]|=((i>>j)&1)<<(2*j);
        if(paint)for(unsigned y=0;y<256;y++)for(unsigned x=0;x<512;x++){
            unsigned key=((x&256)<<8)|morton[x&255]|(morton[y]<<1);
            const uint8_t *pixel=palette+image[key]*4;
            *paint++=pixel[2];*paint++=pixel[1];*paint++=pixel[0];*paint++=255;
        }
    }
    unsigned base=word(d+80);
    if(base>len-512)goto done;
    uint8_t *part=d+base;len-=base;
    unsigned verts=word(part+76),end=word(part+88);
    if(end>len||verts>=end||(end-verts)%24)goto done;
    Model *m=&car->model;
    unsigned count=(end-verts)/24,cap=count*12;
    if(count>8000||!reserve(m,count,cap))goto done;
    for(unsigned j=0;j<count;j++){
        const uint8_t *p=part+verts+j*24;
        unsigned packed=word(p+12);
        int ny=(int32_t)(packed<<10)>>21;
        unsigned light=186+69*limit(ny/1023.f,0,1);
        m->points[j]=(Point){xyz(p),fp(p+16),fp(p+20),light*0x10101,packed};
    }
    /* Local door, bumper, bonnet and hatch vertices share the body's
       index space. Apply each rest transform once, even across strips. */
    for(unsigned sub=0;sub<=6;sub++){
        unsigned mesh=word(part+4*sub);
        if(!mesh||mesh>verts||verts-mesh<16)continue;
        unsigned groups=part[mesh];
        if(groups>32||groups>(verts-mesh-16)/28)continue;
        for(unsigned g=0;g<groups;g++){
            unsigned r=mesh+16+28*g;
            unsigned off=word(part+r+12),n=word(part+r+16);
            if(off>verts-r||n>(verts-r-off)/2)continue;
            unsigned first=m->ni;
            strip(m,part+r+off,n,cap);
            unsigned kind=word(part+r+24);
            for(unsigned i=first;i<m->ni;i++){
                Point *pt=m->points+m->indices[i];
                if(pt->color>>24)continue;
                if(sub){
                    const uint8_t *matrix=d+0xd00+64*(sub-1);
                    V p=pt->p,a=xyz(matrix),b=xyz(matrix+16),c=xyz(matrix+32),o=xyz(matrix+48);
                    pt->p=(V){o.x+p.x*a.x+p.y*b.x+p.z*c.x,o.y+p.x*a.y+p.y*b.y+p.z*c.y,
                              o.z+p.x*a.z+p.y*b.z+p.z*c.z};
                }
                pt->color|=(kind==0x20100?1u:kind==1?2u:kind==0x10002?4u:3u)<<24;
            }
        }
    }
    if(!m->ni)goto done;
    /* Wheel indices follow the body range, sharing the same vertex space. */
    unsigned rim=word(part+28),body=m->ni;
    if(rim&&rim<verts&&verts-rim>=16){
        unsigned groups=part[rim];
        if(groups<16&&groups<=(verts-rim-16)/28)for(unsigned g=0;g<groups;g++){
            unsigned r=rim+16+28*g,off=word(part+r+12),n=word(part+r+16);
            if(off<=verts-r&&n<=(verts-r-off)/2)strip(m,part+r+off,n,cap);
        }
        car->rimCount=m->ni-body;
        for(unsigned j=body;j<m->ni;j++){
            V pt=m->points[m->indices[j]].p;
            car->radius=fmaxf(car->radius,hypotf(pt.y,pt.z));
        }
        m->ni=body;
    }
    if(car->radius<.18f||car->radius>1.2f){car->radius=0;car->rimCount=0;}
    for(unsigned i=0;i<4;i++){
        V q=xyz(d+0xbb0+64*i);
        q.x=-q.x;
        car->mount[i]=q;
    }
    /* Four offsets in units of three registers and four byte weights
       per skinned vertex. Some meshes have a rigid suffix. */
    unsigned stop=word(part+100);
    if(stop>end&&stop<=len&&!( (stop-end)%8 )&&(stop-end)/8<=count){
        car->weights=malloc(stop-end);
        if(car->weights){
            memcpy(car->weights,part+end,stop-end);
            car->weighted=(stop-end)/8;
        }
    }
    /* Convert the source handedness after assembling local parts. Keep
       the paint UVs unchanged, including lettering on the rear glass. */
    for(unsigned j=0;j<m->nv;j++)m->points[j].p.x=-m->points[j].p.x;
    snprintf(car->name,sizeof car->name,"%s %02u",folder,number);
    if(traffic&&car->tune.fields==9&&car->tune.v[0]>0&&car->rimCount&&car->radius>0)
        assets.traffic[assets.drivable++]=assets.models;
    assets.models++;
done:
    if(!car->model.ni){
        free(car->paint);free(car->model.points);free(car->model.indices);
        *car=(Vehicle){0};
    }
    free(d);
}
static void fleet(void){
    static const struct {const char *name;unsigned first,last;} sets[]={
        {"COMP",1,10},{"CUPE",1,10},{"MSCL",1,10},{"SPRT",1,10},{"SUPR",1,10},
        {"HEVY",1,10},{"HEVY",36,36},{"HSPC",20,25},
        {"COMP",11,19},{"HEVY",11,35},{"TSPC",1,6}
    };
    for(unsigned i=0;i<sizeof sets/sizeof sets[0];i++){
        for(unsigned n=sets[i].first;n<=sets[i].last;n++)
            vehicle(sets[i].name,n,i>=8);
        if(i==7)assets.playable=assets.models;
    }
}
static void sector(const uint8_t *p,unsigned size){
    unsigned groups=word(p+96),base=word(p+92);
    if(size<0x12d+MAX_GROUPS||!groups||groups>MAX_GROUPS||base>size||groups*144+80>size-base)return;
    unsigned start=base+groups*144+80;
    if(start!=word(p+84)+80||word(p+base+208)!=6)return;
    unsigned offs=word(p+base+216);
    if(offs>size-base-80)return;
    unsigned end=base+80+offs;
    if(end<=start||(end-start)%28||assets.sectors==80)return;
    Sector *s=assets.sector+assets.sectors;
    s->center=xyz(p+48);
    s->center.x=10000.f-s->center.x;
    unsigned cap=3*((size-end)/2)+16*groups;
    Model *m=&s->mesh;
    if(!reserve(m,(end-start)/28,cap)){free(m->points);free(m->indices);*m=(Model){0};return;}
    for(unsigned i=0;i<m->nv;i++){
        const uint8_t *v=p+start+i*28;
        unsigned rgb=word(v+16)&0xffffff;
        V pos=xyz(v);
        pos.x=10000.f-pos.x;
        if(!i)s->lo=s->hi=pos;
        s->lo.x=fminf(s->lo.x,pos.x);s->lo.z=fminf(s->lo.z,pos.z);
        s->hi.x=fmaxf(s->hi.x,pos.x);s->hi.z=fmaxf(s->hi.z,pos.z);
        m->points[i]=(Point){pos,fp(v+20),fp(v+24),((rgb&0xfefefe)>>1)+0x807870,word(v+12)};
    }
    /* PVS remap is keyed by shared material slot, with 0xff for absent groups. */
    unsigned ids[MAX_GROUPS];
    for(unsigned i=0;i<MAX_GROUPS;i++)ids[i]=MATERIALS;
    for(unsigned i=0;i<MAX_GROUPS;i++){
        unsigned group=p[0x12d+i];
        if(group<groups)ids[group]=half(p+132+2*i);
    }
    for(unsigned i=0;i<groups;i++){
        unsigned rec=base+80+144*i;
        unsigned n=word(p+rec+132),off=word(p+rec+136);
        if(word(p+rec+128)!=6||off>size-rec||n>(size-rec-off)/2)continue;
        /* Keep the start of every draw on a cache line. */
        unsigned first=(m->ni+15u)&~15u;
        if(first>=cap)break;
        m->ni=first;
        strip(m,p+rec+off,n,cap);
        if(m->ni>first)s->draws[s->groups++]=(Surface){first,m->ni-first,ids[i]};
    }
    if(s->groups)assets.sectors++;
    else{
        free(m->points);free(m->indices);*s=(Sector){0};
    }
}
/* C3_V1 descriptor 5 indexes both edges of the carriageway. Each
   descriptor is relative to its own address, indices are pairs of u16.
   Traverse in race direction, keeping the C3 seam at station 96. */
static bool route(void){
    FILE *f=disc("Tracks/US/C3_V1/Gamedata.bgd");
    if(!f)return false;
    enum { bytes=0x3bca0 };
    uint8_t *p=malloc(bytes);
    bool ok=p&&!fseek(f,0xb1000,SEEK_SET)&&fread(p,bytes,1,f);
    fclose(f);
    if(!ok||word(p)!=3||word(p+4)!=8||word(p+8)!=1013||
       word(p+20)!=0x1b720||word(p+32)!=0xb0){free(p);return false;}
    unsigned record=word(p+20)+5*16,n=word(p+8);
    unsigned rel=word(p+record);
    if(half(p+record+12)!=n||rel>bytes-record-4*n){free(p);return false;}
    const uint8_t *pairs=p+record+rel;
    const uint8_t *shoulder[2];
    for(unsigned side=0;side<2;side++){
        unsigned r=record+(side? -16:16);
        if(half(p+r+12)!=n||word(p+r)>bytes-r-4*n){free(p);return false;}
        shoulder[side]=p+r+word(p+r);
    }
    for(unsigned i=0;i<n;i++){
        const uint8_t *pair=pairs+4*((96+n-i)%n);
        unsigned ia=half(pair),ib=half(pair+2);
        if(ia>=7015||ib>=7015){free(p);return false;}
        V a=xyz(p+176+16*ia),b=xyz(p+176+16*ib);
        float w=hypotf(b.x-a.x,b.z-a.z);
        if(w<1||w>50){free(p);return false;}
        assets.path[i]=(Node){.center={10000-(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f},
            .width=w*.5f,.bank=(a.y-b.y)/w};
        /* A divided road may have a median instead of a shared edge.
           Never extend across it into the oncoming carriageway. */
        for(unsigned side=0;side<2;side++){
            const uint8_t *row=shoulder[side]+(pair-pairs);
            unsigned outer=half(row+(side?0:2)),inner=half(row+(side?2:0));
            if(outer>=7015){free(p);return false;}
            float extra=0;
            if(inner==(side?ia:ib)){
                V edge=side?a:b,q=xyz(p+176+16*outer);
                extra=((q.x-edge.x)*(a.x-b.x)+(q.z-edge.z)*(a.z-b.z))*(side?1:-1)/w;
            }
            assets.path[i].outer[side]=w*.5f+fmaxf(0,extra);
        }
    }
    free(p);
    for(unsigned i=0;i<n;i++){
        Node *node=assets.path+i;
        V a=assets.path[(i+n-1)%n].center,b=assets.path[(i+1)%n].center;
        float len=hypotf(b.x-node->center.x,b.z-node->center.z);
        float chord=hypotf(b.x-a.x,b.z-a.z);
        if(len<1||len>24||chord<1)return false;
        assets.distance[i+1]=assets.distance[i]+len;
        node->x=(b.x-a.x)/chord;node->z=(b.z-a.z)/chord;
    }
    assets.count=n;
    return true;
}
static void circuit(void){
    FILE *f=disc("Tracks/US/C3_V1/streamed.dat");
    uint8_t *p=malloc(512*1024);
    unsigned used=0;
    while(f&&p&&used<80&&fread(p,1,112,f)==112){
        unsigned bytes=word(p+8);
        if(bytes<112||bytes>512*1024||fread(p+112,1,bytes-112,f)!=bytes-112)break;
        if(word(p)!=1||word(p+4)!=used)continue;
        used++;
        sector(p,bytes);
    }
    if(f)fclose(f);
    free(p);
    assets.mapped=assets.sectors==36&&assets.gameData&&route();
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
/* Native Xbox BC images follow a 128-byte header. Expand once per material
   at load time. No game textures or decoded pixels are stored in Git. */
static bool decode_image(Image *out,const uint8_t *data,unsigned bytes,unsigned offset){
    if(offset>bytes||bytes-offset<128)return false;
    const uint8_t *p=data+offset;
    unsigned fmt=word(p+52),w=word(p+56),h=word(p+60);
    if(word(p)!=0x40001||word(p+4)!=128||!w||!h||w>1024||h>1024||(w|h)&3)return false;
    unsigned size=w*h/(fmt==12?2:1);
    if((fmt!=12&&fmt!=14&&fmt!=15)||size>bytes-offset-128)return false;
    HalTexImage src={fmt==12?HAL_TEX_BC1:fmt==14?HAL_TEX_BC2:HAL_TEX_BC3,w,h,p+128,size,0};
    uint8_t *pixels=malloc(w*h*4);
    if(!pixels)return false;
    if(!hal_tex_expand_bc(&src,pixels,w*h*4,w*4)){free(pixels);return false;}
    *out=(Image){w,h,pixels};return true;
}
static void materials(void){
    FILE *f=disc("Tracks/US/C3_V1/static.dat");
    unsigned cap=8*1024*1024;
    uint8_t *data=malloc(cap);
    unsigned len=f&&data?fread(data,1,cap,f):0;
    if(f)fclose(f);
    if(len>=96&&word(data)==39&&word(data+4)==len){
        unsigned base=word(data+8);
        for(unsigned k=0;k<MATERIALS&&base<=len&&len-base>=40*(k+1);k++){
            unsigned b=base+k*40,rel=word(data+b+12);
            if(!rel||rel>len-b-4)continue;
            /* Texture entries are signed offsets from the material. */
            int64_t tex=(int64_t)b+(int32_t)word(data+b+rel);
            Image *image=assets.materials+k;
            if(tex>=0&&tex<len&&decode_image(image,data,len,(unsigned)tex)){
                /* Glossy pavement stores a reflection mask in alpha. It
                   is opaque even at pixels with zero reflectivity. */
                /* C3_V1 also has unlit BC3 asphalt (slot 111). Its mask
                   survives even when the reflection pass is disabled.
                   Restrict this to the verified material and format. */
                bool asphalt=k==111 && !word(data+b) && !word(data+b+36) &&
                    word(data+tex+52)==15 && image->width==256 && image->height==256;
                if(asphalt||(word(data+b)==1 && (word(data+b+36)&0x40)))
                    for(unsigned j=0;j<image->width*image->height;j++)
                        image->rgba[4*j+3]=255;
                /* Projected shade and painted road markings overlay the
                   opaque road. Alpha is coverage here, not a cutout. */
                unsigned flags=word(data+b+36);
                if(word(data+b)==6 && (flags==0x40f||flags==0x40b)){
                    assets.decal[k]=true;
                    float amount=limit(fp(data+b+32),.15f,1.f);
                    for(unsigned j=0;j<image->width*image->height;j++)
                        image->rgba[4*j+3]=(uint8_t)(image->rgba[4*j+3]*amount);
                }
                assets.materialCount++;
            }
        }
    }
    f=disc("Tracks/US/C3_V1/enviro.dat");
    len=f&&data?fread(data,1,cap,f):0;
    if(f)fclose(f);
    decode_image(&assets.clouds,data,len,0x100);
    decode_image(&assets.reflection,data,len,0x20180);
    free(data);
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
    f=disc("sound/g_crsh04.awd");
    /* AWD record is referenced from the name. Payload offsets are relative
       to the end of the TOC, lengths are in bytes. Mono S16LE. */
    uint8_t toc[6144];
    if(f&&fread(toc,sizeof toc,1,f)&&word(toc)==0x809&&word(toc+8)==sizeof toc){
        for(unsigned i=0;i+104<=sizeof toc;i+=4){
            unsigned name=word(toc+i);
            if(name>sizeof toc-13||memcmp(toc+name,"impactfata16",13))continue;
            unsigned size=word(toc+i+20),offset=word(toc+i+72);
            if(word(toc+i+12)!=24000||word(toc+i+16)!=1||word(toc+i+24)!=0x110||
               !size||size>sizeof assets.hit||offset>0x7fffffff-sizeof toc)continue;
            if(!fseek(f,sizeof toc+offset,SEEK_SET)&&fread(assets.hit,size,1,f)){
                assets.hitCount=size/2;
                for(unsigned j=0;j<assets.hitCount;j++)assets.hit[j]=(int16_t)half((uint8_t *)(assets.hit+j));
            }
            break;
        }
    }
    if(f)fclose(f);
    circuit();
    assets.scoreTiming=false;
    if(database_open()){
        /* sub_00190430 registers 003F7408 and 003F740C in Score.cfg. */
        unsigned found=0;
        for(unsigned i=0;i<entries;i++){
            unsigned key=word(database+8*i+4);
            if(key!=0xEE6A2EEEu&&key!=0x640EA714u)continue;
            unsigned bits=word(database+8*i);
            float seconds;
            memcpy(&seconds,&bits,4);
            if(!isfinite(seconds)||seconds<0)continue;
            if(key==0xEE6A2EEEu){assets.noSlamWait=seconds;found|=1;}
            else {assets.noSlamMin=seconds;found|=2;}
        }
        assets.scoreTiming=found==3;
        fleet();
    }
    free(database);database=NULL;
    unsigned ready=0;
    for(unsigned i=0;i<assets.playable;i++){
        const Vehicle *v=assets.fleet+i;
        if(v->tune.fields==59&&v->tune.v[0]>0&&v->tune.gears&&v->rimCount&&v->radius>0&&v->mount[0].z!=v->mount[2].z)ready++;
    }
    xr_telemetry_note("telemetry=native_vdb entries=%u tuned=%u traffic=%u hulls=%u mass0=%u gears0=%u",
        entries,ready,assets.drivable,assets.models,(unsigned)assets.fleet[0].tune.v[0],assets.fleet[0].tune.gears);
    if(assets.mapped)materials();
    if(!assets.mapped||!assets.playable||ready!=assets.playable||!prepare_contacts()){
        assets.count=0;return;
    }
    xr_telemetry_note("telemetry=native_map route=%u playable=%u traffic=%u materials=%u sky=%u env=%u",
        assets.mapped,assets.playable,assets.models-assets.playable,assets.materialCount,
        assets.clouds.width,assets.reflection.width);
    assets.shadow=effect("blobbyshadow",128);
    assets.smoke=effect("fxsmoke",64);
    xr_telemetry_note("telemetry=native_assets crash1_rws=%u bgd=%u sectors=%u samples=%u car_indices=%u,%u texture=%u hit=%u",
        assets.raceData,assets.gameData,assets.sectors,assets.count,assets.fleet[0].model.ni,assets.fleet[1].model.ni,assets.materialCount,assets.hitCount);
}
static void discard(Model *m){free(m->points);free(m->indices);}
void release_assets(void){
    for(unsigned i=0;i<assets.sectors;i++)discard(&assets.sector[i].mesh);
    for(unsigned i=0;i<assets.models;i++){discard(&assets.fleet[i].model);free(assets.fleet[i].paint);free(assets.fleet[i].weights);}
    for(unsigned i=0;i<MATERIALS;i++)free(assets.materials[i].rgba);
    free(assets.clouds.rgba);free(assets.reflection.rgba);
    free(assets.smoke);free(assets.shadow);
    free_contacts();
}
