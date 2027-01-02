#include "device.h"
#include <coreinit/memdefaultheap.h>
#include <gx2/displaylist.h>
#include <gx2/display.h>
#include <gx2/swap.h>
#include <gx2/state.h>
#include <gx2/utils.h>
#include <whb/gfx.h>
#include <gfd.h>
#include "xr_matrix_shaders.h"
static WHBGfxShaderGroup group;
HalGX2Texture white,movie,shadow,smoke;
static uint32_t image[640*480] __attribute__((aligned(256)));
static bool hasFrame;
/* Select the HAL draw attachments and the scan source together. Keep WHB's
   original scan allocation and both contexts alive across mode changes. */
static HalGX2Offscreen raceTV;
static bool reduced;
static const void *rearImage;
static unsigned soloFrames,rearDraws;
static bool trackRear;
GX2ColorBuffer *__real_WHBGfxGetTVColourBuffer(void);
GX2DepthBuffer *__real_WHBGfxGetTVDepthBuffer(void);
void __real_WHBGfxFinishRenderTV(void);
GX2ColorBuffer *__wrap_WHBGfxGetTVColourBuffer(void){
    return reduced?&raceTV.color:__real_WHBGfxGetTVColourBuffer();
}
GX2DepthBuffer *__wrap_WHBGfxGetTVDepthBuffer(void){
    return reduced?&raceTV.depth:__real_WHBGfxGetTVDepthBuffer();
}
void __wrap_WHBGfxFinishRenderTV(void){
    if(reduced)GX2CopyColorBufferToScanBuffer(&raceTV.color,GX2_SCAN_TARGET_TV);
    else __real_WHBGfxFinishRenderTV();
}
static void *memory(unsigned bytes){
    return MEMAllocFromDefaultHeapEx((bytes+255u)&~255u,256);
}
static void drop(void *p){if(p)MEMFreeToDefaultHeap(p);}
static void shader_publish(void *p,unsigned bytes){
    DCFlushRange(p,bytes);GX2Invalidate(GX2_INVALIDATE_MODE_SHADER,p,bytes);
}
static bool shaders(void){
    const uint8_t *g=scene_matrix_data;
    GX2VertexShader *vs=group.vertexShader=memory(GFDGetVertexShaderHeaderSize(0,g));
    GX2PixelShader *ps=group.pixelShader=memory(GFDGetPixelShaderHeaderSize(0,g));
    unsigned vb=hal_gx2_program_capacity(GFDGetVertexShaderProgramSize(0,g));
    unsigned pb=hal_gx2_program_capacity(GFDGetPixelShaderProgramSize(0,g));
    void *vp=memory(vb),*pp=memory(pb);
    if(!vs||!ps||!vp||!pp)return false;
    memset(vp,0,vb);memset(pp,0,pb);
    if(!GFDGetVertexShader(vs,vp,0,g)||!GFDGetPixelShader(ps,pp,0,g))return false;
    vs->program=vp;ps->program=pp;
    hal_gx2_fix_vertex_semantics(vs);
    shader_publish(vp,vb);shader_publish(pp,pb);
    hal_gx2_matrix_swap_shader(vs);
    if(!WHBGfxInitShaderAttribute(&group,"aPosition",0,0,GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32)||
       !WHBGfxInitShaderAttribute(&group,"aUV",0,offsetof(Vertex,u),GX2_ATTRIB_FORMAT_FLOAT_32_32)||
       !WHBGfxInitShaderAttribute(&group,"aColor",0,offsetof(Vertex,r),GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32))return false;
    for(unsigned i=0;i<3;i++)group.attributes[i].endianSwap=GX2_ENDIAN_SWAP_8_IN_32;
    GX2FetchShaderType t=GX2_FETCH_SHADER_TESSELLATION_NONE;
    GX2TessellationMode m=GX2_TESSELLATION_MODE_DISCRETE;
    unsigned bytes=hal_gx2_program_capacity(GX2CalcFetchShaderSizeEx(3,t,m));
    void *code=group.fetchShaderProgram=memory(bytes);
    if(!code)return false;
    memset(code,0,bytes);
    GX2InitFetchShaderEx(&group.fetchShader,code,3,group.attributes,t,m);
    shader_publish(code,bytes);
    return group.fetchShader.program==code;
}
bool allocate(Mesh *m,unsigned n,unsigned ni){
    if(!n||n>65535||!ni||ni>524288)return false;
    m->v=memory(n*sizeof(Vertex));m->idx=memory(ni*2);
    m->list=memory(512);
    return m->v&&m->idx&&m->list;
}
void seal(Mesh *m){
    publish(m->v,m->nv*sizeof(Vertex));publish(m->idx,m->ni*2);
    GX2BeginDisplayListEx(m->list,512,FALSE);
    GX2SetAttribBuffer(0,m->nv*sizeof(Vertex),sizeof(Vertex),m->v);
    GX2DrawIndexedEx(GX2_PRIMITIVE_MODE_TRIANGLES,m->ni,GX2_INDEX_TYPE_U16,m->idx,0,1);
    unsigned bytes=GX2EndDisplayList(m->list);
    if(bytes&&bytes<=512){DCFlushRange(m->list,bytes);m->nbytes=bytes;}
}
void release(Mesh *m){drop(m->idx);drop(m->v);drop(m->list);*m=(Mesh){0};}
void emit(const Mesh *m){
    if(m->nbytes)GX2CallDisplayList(m->list,m->nbytes);
    else if(m->ni){
        GX2SetAttribBuffer(0,m->nv*sizeof(Vertex),sizeof(Vertex),m->v);
        GX2DrawIndexedEx(GX2_PRIMITIVE_MODE_TRIANGLES,m->ni,GX2_INDEX_TYPE_U16,m->idx,0,1);
    }
}
void matrix(const float *m){hal_gx2_mvp_bind(group.vertexShader,"uModelViewProj",m);}
static bool texture(HalGX2Texture *t,const void *p,unsigned w,unsigned h){
    HalTexImage src={HAL_TEX_RGBA8,w,h,p,w*h*4,w*4};
    return hal_gx2_texture_create(t,&src,true);
}
bool graphics_init(void){
    uint32_t pixel=~0u;
    if(!shaders()||!texture(&white,&pixel,1,1))return false;
    if(assets.shadow&&!texture(&shadow,assets.shadow,128,128))return false;
    if(assets.smoke&&!texture(&smoke,assets.smoke,64,64))return false;
    if(!prepare())return false;
    if(__real_WHBGfxGetTVColourBuffer()->surface.width>1280 &&
       !hal_gx2_offscreen_create(&raceTV,1280,720,GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8))
        xr_telemetry_note("telemetry=native_target fallback=scan");
    return true;
}
static void draw(HalView view,void *ctx){
    const State *s=ctx;
    if(trackRear&&view==HAL_VIEW_AUXILIARY)rearDraws++;
    unsigned w=0,h=0;hal_gx2_target_size(&w,&h);
    GX2SetShaderMode(group.vertexShader->mode);
    GX2SetFetchShader(&group.fetchShader);GX2SetVertexShader(group.vertexShader);GX2SetPixelShader(group.pixelShader);
    GX2SetColorControl(GX2_LOGIC_OP_COPY,0,FALSE,TRUE);
    GX2SetTargetChannelMasks(GX2_CHANNEL_MASK_RGBA,0,0,0,0,0,0,0);
    GX2SetCullOnlyControl(GX2_FRONT_FACE_CCW,FALSE,FALSE);
    GX2SetAlphaTest(FALSE,GX2_COMPARE_FUNC_ALWAYS,0);
    hal_gx2_reset_texture_bindings();hal_gx2_texture_bind(&white,0);
    overlay(s,view,true);
    GX2SetDepthOnlyControl(TRUE,TRUE,GX2_COMPARE_FUNC_LEQUAL);
    scene(s,view);
    overlay(s,view,false);
    if(s->age>=30){
        static unsigned seen[2];
        if(!(seen[view!=0]&(1u<<s->mode))){
            seen[view!=0]|=1u<<s->mode;
            HalGX2Probe p={0};bool ok=hal_gx2_probe(&p);
            xr_telemetry_note("telemetry=native_view view=%u mode=%u size=%ux%u ok=%u pixels=%u varied=%u hash=%08x",
                view,s->mode,w,h,ok,p.nonblack,p.nonuniform,p.hash);
        }
    }
}
bool present(const State *s){
    static unsigned picture;
    if(s->mode==INTRO){
        if(s->age/2>=picture){
            picture=s->age/2+1;
            if(video_next(image)){
                if(movie.valid)hasFrame=hal_gx2_refresh_linear(&movie,image,sizeof image);
                else hasFrame=texture(&movie,image,640,480);
                if(picture==1)xr_telemetry_note("telemetry=native_video first_texture=%u",hasFrame);
            }
        }
    }else if(hasFrame){video_close();hasFrame=false;}
    HalDisplayState ds=hal_display_init();
    if(s->dual)hal_display_mode(&ds,HAL_TWO_PLAYER);
    reduced=raceTV.valid&&!s->dual&&(s->mode==RACE||s->mode==IMPACT||s->mode==PAUSE);
    trackRear=!s->dual&&(s->mode==RACE||s->mode==IMPACT);
    if(!trackRear){rearImage=NULL;soloFrames=rearDraws=0;}
    /* The HAL verifies image identity after WHB starts its DRC pass.
       Only retain a successfully completed auxiliary image. */
    bool ok=hal_gx2_frame_retain(hal_display_plan(&ds),draw,NULL,(void*)s,rearImage);
    if(ok&&trackRear){
        soloFrames++;
        rearImage=soloFrames&1?WHBGfxGetDRCColourBuffer()->surface.image:NULL;
        if(soloFrames==2||!(soloFrames%120))
            xr_telemetry_note("telemetry=native_rear tv=%u drc=%u",soloFrames,rearDraws);
    }
    reduced=false;
    return ok;
}
void graphics_free(void){
    video_close();
    if(!hal_gx2_sync())return;
    if(raceTV.valid)hal_gx2_offscreen_destroy(&raceTV);
    destroy();
    hal_gx2_texture_destroy(&movie);hal_gx2_texture_destroy(&white);
    hal_gx2_texture_destroy(&shadow);hal_gx2_texture_destroy(&smoke);
    drop(group.fetchShaderProgram);
    drop(group.vertexShader->program);drop(group.vertexShader);
    drop(group.pixelShader->program);drop(group.pixelShader);
}
