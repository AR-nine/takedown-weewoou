#include "device.h"
/* A private stream per layer and target. HAL retires both views before
   returning control to the CPU for the next frame. */
static Vertex stream[4][12000] __attribute__((aligned(256)));
static Vertex *batch;
static unsigned count;
static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./:";
static const uint16_t bits[]={
    0x2bed,0x6bae,0x3923,0x6b6e,0x79a7,0x79a4,0x396b,0x5bed,0x7497,
    0x124a,0x5bad,0x4927,0x5fed,0x5ffd,0x2b6a,0x6ba4,0x2b7b,0x6bad,
    0x38ae,0x7492,0x5b6f,0x5b6a,0x5bfd,0x5aad,0x5a92,0x72a7,
    0x7b6f,0x3497,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf,
    0x01c0,0x0002,0x12a4,0x0410
};
static void fill(float x,float y,float w,float h,unsigned top,unsigned bottom){
    if(count+6>12000)return;
    for(int k=0;k<6;k++){
        int i=(int[]){0,1,2,0,2,3}[k];
        float u=i==1||i==2,v=i>1;
        batch[count++]=vertex((V){(x+u*w)/640-1,1-(y+v*h)/360,.5f},v?bottom:top,u,v);
    }
}
static void rect(float x,float y,float w,float h,unsigned c){fill(x,y,w,h,c,c);}
static void text(int x,int y,int size,const char *s,unsigned color){
    for(;*s;s++,x+=size*4){
        const char *p=strchr(alphabet,*s);
        if(!p)continue;
        if(*s=='W'){
            for(int i=0;i<5;i++){
                rect(x,y+i*size,size,size,color);
                rect(x+4*size,y+i*size,size,size,color);
            }
            rect(x+2*size,y+2*size,size,size,color);
            rect(x+size,y+3*size,size,size,color);
            rect(x+3*size,y+3*size,size,size,color);
            x+=size*2;
            continue;
        }
        unsigned b=bits[p-alphabet];
        for(int i=0;i<15;i++)if(b&(1<<(14-i)))rect(x+(i%3)*size,y+(i/3)*size,size,size,color);
    }
}
void overlay(const State *s,HalView view,bool background){
    batch=stream[(view!=HAL_VIEW_PRIMARY)*2+background];count=0;
    char str[64];
    const unsigned whiteInk=0xf5f7ff,orange=0xff6130,ice=0x64e5da,ink=0x10182a;
    bool race=s->mode==RACE||s->mode==IMPACT||s->mode==PAUSE;
    bool video=movie.valid&&s->mode==INTRO&&background;
    GX2SetDepthOnlyControl(FALSE,FALSE,GX2_COMPARE_FUNC_ALWAYS);
    hal_gx2_texture_bind(video?&movie:&white,0);
    if(background){
        if(video)rect(160,0,960,720,0xffffff);
        else if(race){
            fill(0,0,1280,310,0x2365ad,0xf1dbaa);
            if(sky.valid){
                float id[16];hal_mvp_identity(id);matrix(id);
                publish(batch,count*sizeof(Vertex));
                GX2SetAttribBuffer(0,count*sizeof(Vertex),sizeof(Vertex),batch);
                GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES,count,0,1);
                batch+=count;count=0;
                hal_gx2_texture_bind(&sky,0);hal_gx2_blend(true);
                rect(0,0,1280,346,0xfff8ec);
                Node n=sample(s->cars[view==HAL_VIEW_SECOND_PLAYER].s,0);
                float pan=atan2f(n.x,n.z)/(2*PI)+(view==HAL_VIEW_AUXILIARY?.5f:0.f);
                for(unsigned i=0;i<count;i++){batch[i].u=pan+.33f*batch[i].u;batch[i].a=.75f;}
                publish(batch,count*sizeof(Vertex));
                GX2SetAttribBuffer(0,count*sizeof(Vertex),sizeof(Vertex),batch);
                GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES,count,0,1);
                batch+=count;count=0;
                hal_gx2_blend(false);hal_gx2_texture_bind(&white,0);
            }
            fill(0,310,1280,410,0x68839b,0x353b4e);
        }else{
            fill(0,0,1280,445,ink,0x325576);fill(0,445,1280,275,0x18243a,ink);
            rect(0,445,1280,5,ice);
        }
    }else if(!race){
        if(s->mode!=INTRO||!movie.valid){
            rect(76,88,112,9,orange);
            text(76,122,6,"NATIVE  /  WII U",ice);
            const char *label=s->mode==INTRO?"IGNITION":s->mode==MENU?"DRIVE":
                s->mode==GARAGE?"GARAGE":s->mode==RESULTS?"FINISH":"CIRCUIT";
            text(72,190,19,label,whiteInk);
            const char *sel=s->mode==MENU?(s->crashMode?"CRASH MODE":"ROAD RACE"):
                s->mode==GARAGE?assets.fleet[s->playerModel].name:
                s->mode==ROUTE?(s->course?"C3 / SOUTH":"C3 / NORTH"):s->mode==RESULTS?"RUN COMPLETE":"INITIALIZING";
            text(76,342,9,sel,orange);
            if(s->mode==RESULTS){
                snprintf(str,sizeof str,"IMPACTS  %u",s->crashes);text(76,510,8,str,whiteInk);
            }else if(s->mode!=INTRO){
                text(76,514,6,"LEFT / RIGHT    SELECT",whiteInk);
                text(76,574,6,"A    CONTINUE",ice);
                text(76,634,5,s->mode==MENU?(s->dual?"2 PLAYERS":"P2   PRESS START TO JOIN"):"B    BACK",whiteInk);
            }
        }
    }else if(view==HAL_VIEW_AUXILIARY){
        rect(38,34,168,40,ink);text(52,42,5,"REAR 01",ice);
    }else{
        const Car *a=s->cars+(view==HAL_VIEW_SECOND_PLAYER);
        rect(932,566,306,120,ink);rect(950,662,265*a->boost,7,orange);
        snprintf(str,sizeof str,"%03u",(unsigned)(a->speed*3.6f));
        text(950,584,13,str,whiteInk);text(1123,610,5,"KM/H",ice);
        rect(38,38,224,57,ink);snprintf(str,sizeof str,"GEAR %d",a->gear);text(54,51,6,str,whiteInk);
        rect(46,502,174,180,ink);
        for(unsigned j=0;j<assets.count;j+=3){
            V p=assets.path[j].center;
            float x=132+(p.x-5000)*.062f,y=590-(p.z-2200)*.059f;
            if(x>49&&x<211&&y>504&&y<678)rect(x,y,4,4,ice);
        }
        V p=sample(a->s,0).center;
        rect(128+(p.x-5000)*.062f,586-(p.z-2200)*.059f,11,11,orange);
        if(s->mode==IMPACT){rect(375,90,530,84,ink);text(403,104,11,"IMPACT TIME",orange);}
        if(s->mode==PAUSE){rect(382,290,516,150,ink);text(464,314,15,"PAUSED",whiteInk);text(466,404,5,"START TO RESUME",ice);}
    }
    if(!count)return;
    float id[16];hal_mvp_identity(id);matrix(id);
    publish(batch,count*sizeof(Vertex));
    GX2SetAttribBuffer(0,count*sizeof(Vertex),sizeof(Vertex),batch);
    GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES,count,0,1);
}
