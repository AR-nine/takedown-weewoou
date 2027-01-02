#include "device.h"
#include <gx2/event.h>
#include "native/graphics/culling_ps.c"
static HalGX2Texture paint[FLEET],tile[MATERIALS],reflection;
HalGX2Texture sky;
static Mesh rims[FLEET],gloss[FLEET],crumpled[FLEET];
static Mesh world[80],cars[FLEET],unit,shade,cloud;
static float vp[16];
static void quad(Mesh *m,V a,V b,V c,V d,unsigned paint){
    unsigned at=m->nv;
    m->v[m->nv++]=vertex(a,paint,0,0);m->v[m->nv++]=vertex(b,paint,1,0);
    m->v[m->nv++]=vertex(c,paint,1,1);m->v[m->nv++]=vertex(d,paint,0,1);
    const unsigned q[]={0,1,2,0,2,3};
    for(int i=0;i<6;i++)m->idx[m->ni++]=at+q[i];
}
static bool convert(Mesh *m,const Model *src,bool env){
    if(!src->ni)return false;
    if(!allocate(m,src->nv,src->ni))return false;
    for(unsigned i=0;i<src->nv;i++){
        Point p=src->points[i];
        unsigned tag=p.color>>24;
        unsigned rgb=env?p.color:tag==1?0x3f596b:tag==4?0xffefdc:p.color;
        m->v[i]=vertex(p.p,rgb,p.u,p.v);
        if(!env&&tag==4){m->v[i].r=2.0f;m->v[i].g=1.85f;m->v[i].b=1.5f;}
    }
    m->nv=src->nv;
    if(env&&assets.mapped){
        memcpy(m->idx,src->indices,src->ni*2);
        m->ni=src->ni;
        publish(m->v,m->nv*sizeof(Vertex));publish(m->idx,m->ni*2);
        return true;
    }
    for(unsigned j=0;j<src->ni;j+=3){
        memcpy(m->idx+m->ni,src->indices+j,6);m->ni+=3;
    }
    if(m->ni){
        seal(m);
    }
    return true;
}
static bool upload(HalGX2Texture *dst,Image image){
    if(!image.rgba)return true;
    HalTexImage src={HAL_TEX_RGBA8,image.width,image.height,image.rgba,
        image.width*image.height*4,image.width*4};
    return hal_gx2_texture_create(dst,&src,true);
}

static bool coachwork(unsigned id){
    const Model *src=&assets.fleet[id].model;
    if(!convert(cars+id,src,false))return false;
    if(!src->ni)return true;
    if(!upload(&paint[id],(Image){512,256,assets.fleet[id].paint}))return false;
    Vehicle *vehicle=assets.fleet+id;
    if(vehicle->rimCount){
        Model rim=*src;
        rim.indices+=rim.ni;rim.ni=vehicle->rimCount;
        if(!convert(rims+id,&rim,false))return false;
    }
    Mesh *dent=crumpled+id,*env=gloss+id;
    if(!allocate(dent,src->nv,src->ni)||!allocate(env,src->nv,src->ni))return false;
    dent->nv=env->nv=src->nv;
    dent->ni=src->ni;
    memcpy(dent->idx,src->indices,src->ni*2);
    for(unsigned i=0;i<src->nv;i++){
        Point p=src->points[i];
        unsigned kind=p.color>>24;
        Vertex v=cars[id].v[i];
        dent->v[i]=v;
        unsigned bits=p.normal;
        float nx=-((int32_t)(bits<<21)>>21)/1023.f;
        float ny=((int32_t)(bits<<10)>>21)/1023.f;
        float nz=((int32_t)bits>>22)/511.f;
        Vertex r=vertex(p.p,kind==1?0xb5dbff:0xf8faff,
            .5f+atan2f(nx,nz)/(2*PI),limit(.62f-.45f*ny,.02f,.98f));
        r.a=kind==1?.85f:.09f+.12f*(1-fabsf(ny));
        env->v[i]=r;
    }
    for(unsigned i=0;i+2<src->ni;i+=3){
        unsigned kind=src->points[src->indices[i]].color>>24;
        if(kind==1||kind==2){
            memcpy(env->idx+env->ni,src->indices+i,6);
            env->ni+=3;
        }
    }
    seal(dent);if(env->ni)seal(env);
    return true;
}

static void scenery_pass(const SceneCamera *camera,bool decals){
    /* A shared immutable stream per sector, with the original per-material
       strip boundaries retained as triangle index ranges. */
    for(unsigned j=0;j<assets.sectors;j++){
        const Sector *s=assets.sector+j;
        const Mesh *m=world+j;
        if(!m->ni)continue;
        /* Some C3 sectors extend more than 990 m from the archive origin.
           Cull only if the entire vertex bounds are outside the draw range. */
        float dx=limit(camera->pos.x,s->lo.x,s->hi.x)-camera->pos.x;
        float dz=limit(camera->pos.z,s->lo.z,s->hi.z)-camera->pos.z;
        if(dx*dx+dz*dz>840*840)continue;
        GX2SetAttribBuffer(0,m->nv*sizeof(Vertex),sizeof(Vertex),m->v);
        for(unsigned k=0;k<s->groups;k++){
            Surface range=s->draws[k];
            unsigned slot=range.material;
            if((slot<MATERIALS&&assets.decal[slot])!=decals)continue;
            hal_gx2_texture_bind(slot<MATERIALS&&tile[slot].valid?tile+slot:&white,0);
            GX2DrawIndexedEx(GX2_PRIMITIVE_MODE_TRIANGLES,range.count,
                GX2_INDEX_TYPE_U16,m->idx+range.first,0,1);
        }
    }
}
static void scenery(const SceneCamera *camera){
    GX2SetAlphaTest(TRUE,GX2_COMPARE_FUNC_GREATER,.35f);
    scenery_pass(camera,false);
    GX2SetAlphaTest(FALSE,GX2_COMPARE_FUNC_ALWAYS,0);
    if(assets.mapped){
        hal_gx2_blend(true);
        GX2SetDepthOnlyControl(TRUE,FALSE,GX2_COMPARE_FUNC_LEQUAL);
        scenery_pass(camera,true);
        GX2SetDepthOnlyControl(TRUE,TRUE,GX2_COMPARE_FUNC_LEQUAL);
        hal_gx2_blend(false);
    }
    hal_gx2_texture_bind(&white,0);
}

bool prepare(void){
    for(unsigned i=0;i<assets.sectors;i++)if(!convert(world+i,&assets.sector[i].mesh,true))return false;
    for(unsigned i=0;i<MATERIALS;i++)if(!upload(tile+i,assets.materials[i]))return false;
    if(!upload(&sky,assets.clouds)||!upload(&reflection,assets.reflection))return false;
    for(unsigned i=0;i<(assets.models?assets.models:1u);i++)if(!coachwork(i))return false;
    if(!allocate(&unit,24,36))return false;
    for(unsigned i=0;i<6;i++){
        V vs[4];
        for(int j=0;j<4;j++){
            float v[3];v[i/2]=i%2?1:-1;v[(i/2+1)%3]=j==1||j==2?1:-1;v[(i/2+2)%3]=j<2?-1:1;
            vs[j]=(V){v[0],v[1],v[2]};
        }
        quad(&unit,vs[0],vs[1],vs[2],vs[3],i&1?0xffcd45:0xff5b18);
    }
    seal(&unit);
    if(!allocate(&shade,4,6)||!allocate(&cloud,4,6))return false;
    quad(&shade,(V){-1.45f,0,-2.8f},(V){1.45f,0,-2.8f},(V){1.45f,0,2.8f},(V){-1.45f,0,2.8f},0x0d1220);
    quad(&cloud,(V){-1,1,0},(V){1,1,0},(V){1,-1,0},(V){-1,-1,0},0xe2e7ec);
    for(unsigned i=0;i<4;i++)cloud.v[i].a=.52f;
    seal(&shade);seal(&cloud);
    return true;
}
void destroy(void){
    for(unsigned i=0;i<assets.sectors;i++)release(world+i);
    for(unsigned i=0;i<MATERIALS;i++)hal_gx2_texture_destroy(tile+i);
    hal_gx2_texture_destroy(&sky);hal_gx2_texture_destroy(&reflection);
    for(unsigned i=0;i<FLEET;i++){
        hal_gx2_texture_destroy(paint+i);
        release(cars+i);release(rims+i);release(gloss+i);release(crumpled+i);
    }
    release(&unit);release(&shade);release(&cloud);
}
static void object(Mesh *mesh,V p,float yaw,float pitch,float roll,float scale,float length){
    float x=sinf(yaw),z=cosf(yaw),a=cosf(pitch),b=sinf(pitch),c=cosf(roll),d=sinf(roll);
    float model[]={z*c,d,-x*c,0,x*b-z*d*a,c*a,z*b+x*d*a,0,x*a+z*d*b,-b*c,z*a-x*d*b,0,p.x,p.y,p.z,1};
    float out[16];
    for(unsigned j=0;j<4;j++)for(unsigned i=0;i<4;i++){
        float v=0;
        for(unsigned k=0;k<4;k++)v+=vp[k*4+i]*model[j*4+k];
        out[j*4+i]=v*(j==3?1:scale*(j==2?length:1));
    }
    matrix(out);emit(mesh);
}
/* Rest-space centroids of the eight BGV palette entries localize a
   contact. Always rebuild from the undamaged mesh, never from last frame. */
static void deform(unsigned id,const Car *a){
    static V prior[FLEET];
    V key={a->crushX,a->damage,a->crushZ};
    if(!memcmp(&prior[id],&key,sizeof key))return;
    const Vehicle *car=assets.fleet+id;
    const Vertex *base=cars[id].v;
    float extent[8]={0},total[8]={0};
    float front=key.z>=0?car->hull.front:car->hull.back;
    for(unsigned i=0;i<car->weighted;i++){
        const uint8_t *w=car->weights+8*i;
        float projection=key.x*base[i].x/car->hull.halfWidth+key.z*base[i].z/fmaxf(.001f,front);
        for(unsigned j=0;j<4;j++){
            unsigned zone=w[j]/3;
            if(zone>=8)continue;
            extent[zone]+=projection*w[4+j];total[zone]+=w[4+j];
        }
    }
    for(unsigned i=0;i<8;i++)extent[i]=limit(extent[i]/fmaxf(1,total[i]),0,1);
    /* Both views reference this persistent buffer. Only wait on a new hit. */
    if(prior[id].y&&!GX2DrawDone())return;
    Vertex *p=crumpled[id].v;
    for(unsigned i=0;i<car->weighted;i++){
        const uint8_t *w=car->weights+8*i;
        float weight=0,sum=0;
        for(unsigned j=0;j<4;j++){
            unsigned zone=w[j]/3;
            if(zone>=8)continue;
            weight+=extent[zone]*w[4+j];sum+=w[4+j];
        }
        float depth=key.y*car->radius*weight/fmaxf(1,sum);
        p[i]=base[i];p[i].x-=depth*key.x;p[i].z-=depth*key.z;
    }
    publish(p,car->weighted*sizeof *p);
    prior[id]=key;
}
static void car(unsigned id,V p,float yaw,const Car *a){
    const Vehicle *v=assets.fleet+id;
    float radius=v->radius;
    V body=p;body.y+=radius+a->ride;
    if(paint[id].valid)hal_gx2_texture_bind(paint+id,0);
    bool bent=a->damage>0&&v->weighted;
    if(bent)deform(id,a);
    float length=1;
    object(bent?crumpled+id:cars+id,body,yaw,a->pitch,a->roll,1,length);
    if(!bent&&gloss[id].ni&&reflection.valid){
        hal_gx2_texture_bind(&reflection,0);
        hal_gx2_blend(true);
        GX2SetDepthOnlyControl(TRUE,FALSE,GX2_COMPARE_FUNC_LEQUAL);
        object(gloss+id,body,yaw,a->pitch,a->roll,1,length);
        hal_gx2_blend(false);
        GX2SetDepthOnlyControl(TRUE,TRUE,GX2_COMPARE_FUNC_LEQUAL);
    }
    hal_gx2_texture_bind(rims[id].ni&&paint[id].valid?paint+id:&white,0);
    for(unsigned j=0;j<4;j++){
        V w=assets.fleet[id].mount[j];
        V q={p.x+cosf(yaw)*w.x+sinf(yaw)*w.z,p.y+w.y+radius+a->travel[j],p.z+cosf(yaw)*w.z-sinf(yaw)*w.x};
        object(rims+id,q,yaw+(j<2?a->steer:0)+(j&1?PI:0),j&1?-a->spin:a->spin,0,1,1);
    }
    hal_gx2_texture_bind(&white,0);
}
void scene(const State *s,HalView view){
    if(s->mode< RACE||s->mode==RESULTS){
        if(s->mode==INTRO)return;
        SceneCamera camera={{0,2.3f,-6},0,-.245f,.82f};
        hal_mvp_camera(vp,camera,16.f/9);
        car(s->playerModel,(V){1.3f,0,0},s->tick*.012f,&(Car){0});return;
    }
    unsigned player=view==HAL_VIEW_SECOND_PLAYER;
    bool rear=view==HAL_VIEW_AUXILIARY||(view==HAL_VIEW_PRIMARY&&s->reverse);
    const Car *a=&s->cars[player];
    Node focus=sample(a->s,a->lane);
    Node ahead=sample(a->s+12,a->lane),behind=sample(a->s-12,a->lane);
    float yaw=atan2f(ahead.center.x-behind.center.x,ahead.center.z-behind.center.z)+(rear?PI:0);
    /* Orbit on the road side of the struck car. A wide orbit runs
       behind the guardrail or through bridge trusses on narrow roads. */
    float swing=!rear&&s->mode==IMPACT?sinf(s->age*PI/111.f):0;
    yaw+=copysignf(.71f*swing,a->lane);
    float back=rear?-1.9f:7.7f-1.6f*swing;
    SceneCamera camera={{focus.center.x-back*sinf(yaw),focus.center.y+(rear?1.9f:3.1f),
        focus.center.z-back*cosf(yaw)},yaw,(rear?-.115f:-.195f)+
        (rear?-1.f:1.f)*atan2f(ahead.center.y-behind.center.y,24),1.f};
    /* Only replace the primary drive pitch input. The orbit and rear
       cameras retain their separate road-relative transforms. */
    if(!rear&&s->mode==RACE)camera.pitch=-.195f+a->followDegrees*.01745329238474369f;
    hal_mvp_camera(vp,camera,16.f/9);
    /* Extend the HAL projection to the distant scenery. */
    for(unsigned i=0;i<4;i++)vp[i*4+2]=(vp[i*4+3]-(i==3?.25f:0))*420.f/419.75f;
    matrix(vp);
    scenery(&camera);
    hal_gx2_texture_bind(&white,0);
    if(shadow.valid){
        hal_gx2_blend(true);hal_gx2_texture_bind(&shadow,0);
        GX2SetDepthOnlyControl(TRUE,FALSE,GX2_COMPARE_FUNC_LEQUAL);
        for(unsigned j=0;j<CAR_COUNT;j++){
            const Car *b=s->cars+j;
            if((rear&&j==player)||fabsf(gap(a->s,b->s))>130)continue;
            Node n=sample(b->s,b->lane);n.center.y+=.045f;
            object(&shade,n.center,atan2f(n.x,n.z),0,0,1,1);
        }
        hal_gx2_blend(false);hal_gx2_texture_bind(&white,0);
        GX2SetDepthOnlyControl(TRUE,TRUE,GX2_COMPARE_FUNC_LEQUAL);
    }
    for(unsigned j=0;j<CAR_COUNT;j++){
        if(rear&&j==player)continue;
        const Car *b=&s->cars[j];
        Node n=sample(b->s,b->lane);
        float depth,side;
        td_cone(n.center.x-camera.pos.x,n.center.z-camera.pos.z,sinf(yaw),cosf(yaw),&depth,&side);
        if(depth< -4||depth>260||fabsf(side)>depth+6)continue;
        car(vehicle_id(s,j),n.center,atan2f(n.x,n.z)+b->steer,b);
    }
    if(smoke.valid&&s->debris[0].life>0){
        hal_gx2_blend(true);hal_gx2_texture_bind(&smoke,0);
        GX2SetDepthOnlyControl(TRUE,FALSE,GX2_COMPARE_FUNC_LEQUAL);
        for(int j=0;j<5;j++){
            const Debris *d=&s->debris[j];
            V p=sample(d->s,d->lane).center;p.y+=d->height;
            object(&cloud,p,yaw,0,0,.35f+(1.6f-d->life),1);
        }
        hal_gx2_blend(false);hal_gx2_texture_bind(&white,0);
        GX2SetDepthOnlyControl(TRUE,TRUE,GX2_COMPARE_FUNC_LEQUAL);
    }
    for(unsigned j=0;j<40;j++){
        const Debris *d=&s->debris[j];
        if(d->life>0){
            V p=sample(d->s,d->lane).center;p.y+=d->height;
            object(&unit,p,d->life*7,d->life*4,0,j%9?.034f:.11f,2);
        }
    }
}
