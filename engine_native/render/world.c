#include "device.h"
#include "native/graphics/culling_ps.c"
static HalGX2Texture paint[2];
static Mesh road[64],world[80],cars[2],wheel,unit,shade,cloud;
static float vp[16];
static unsigned sections;
static void quad(Mesh *m,V a,V b,V c,V d,unsigned paint){
    unsigned at=m->nv;
    m->v[m->nv++]=vertex(a,paint,0,0);m->v[m->nv++]=vertex(b,paint,1,0);
    m->v[m->nv++]=vertex(c,paint,1,1);m->v[m->nv++]=vertex(d,paint,0,1);
    const unsigned q[]={0,1,2,0,2,3};
    for(int i=0;i<6;i++)m->idx[m->ni++]=at+q[i];
}
static V spot(Node n,float lateral,float height){
    V a=n.center;
    a.x+=lateral*n.z;a.y+=height;a.z-=lateral*n.x;return a;
}
static void ribbon(Mesh *m,Node a,Node b,float left,float right,float y,float z,unsigned col){
    quad(m,spot(a,left,y),spot(a,right,z),spot(b,right,z),spot(b,left,y),col);
}
static bool course(void){
    sections=(assets.count+15)/16;
    for(unsigned j=0;j<sections;j++){
        Mesh *m=road+j;
        if(!allocate(m,1024,1536))return false;
        for(unsigned i=j*16;i<j*16+16&&i<assets.count;i++){
            Node a=assets.path[i],b=assets.path[(i+1)%assets.count];
            ribbon(m,a,b,-8,8,0,0,0x414858);
            for(int side=-1;side<=1;side+=2){
                float x=side*8.f;
                ribbon(m,a,b,x,x*3,-.03f,-2,0x558467);
                ribbon(m,a,b,x,x,0,.68f,i%3?0xedefdf:0xfa4929);
                ribbon(m,a,b,x,x+side*.45f,.68f,.65f,0xcad0d8);
                ribbon(m,a,b,x*.91f,x*.94f,.033f,.033f,0xfff1bb);
                if(i&1)ribbon(m,a,b,side*3.4f,side*3.5f,.035f,.035f,0xe3eef0);
            }
            ribbon(m,a,b,-.1f,.1f,.032f,.032f,0xffbe32);
        }
        seal(m);
    }
    return true;
}
static bool convert(Mesh *m,const Model *src,bool env){
    if(!src->ni){
        if(env)return true;
        if(!allocate(m,24,36))return false;
        /* Missing user car file: an untextured test chassis. */
        for(int i=0;i<6;i++){
            V corners[4];
            for(int j=0;j<4;j++){
                float v[3];v[i/2]=i%2?1:-1;v[(i/2+1)%3]=j==1||j==2?1:-1;v[(i/2+2)%3]=j<2?-1:1;
                corners[j]=(V){v[0]*.87f,v[1]*.42f+.28f,v[2]*1.9f};
            }
            quad(m,corners[0],corners[1],corners[2],corners[3],i==3?0xffb542:0xde4221);
        }
        seal(m);
        return true;
    }
    if(!allocate(m,src->nv,src->ni))return false;
    for(unsigned i=0;i<src->nv;i++){
        Point p=src->points[i];
        m->v[i]=vertex(p.p,p.color,p.u,p.v);
    }
    m->nv=src->nv;
    for(unsigned j=0;j<src->ni;j+=3){
        if(env){
            V p=src->points[src->indices[j]].p;
            bool clear=true;
            for(unsigned k=0;k<assets.count;k+=2){
                V b=assets.path[k].center;
                float dx=p.x-b.x,dz=p.z-b.z;
                if(dx*dx+dz*dz<420){clear=false;break;}
            }
            if(!clear)continue;
        }
        memcpy(m->idx+m->ni,src->indices+j,6);m->ni+=3;
    }
    if(m->ni)seal(m);
    return true;
}
bool prepare(void){
    if(!course())return false;
    for(unsigned i=0;i<assets.sectors;i++)if(!convert(world+i,&assets.sector[i].mesh,true))return false;
    for(unsigned i=0;i<2;i++){
        if(!convert(cars+i,&assets.car[i],false))return false;
        if(assets.paint[i]){
            HalTexImage src={HAL_TEX_RGBA8,512,256,assets.paint[i],512*256*4,512*4};
            if(!hal_gx2_texture_create(&paint[i],&src,true))return false;
        }
    }
    if(!allocate(&wheel,256,384)||!allocate(&unit,24,36))return false;
    for(unsigned i=0;i<16;i++){
        float a=2*PI*i/16,b=2*PI*(i+1)/16;
        V c={-.135f,.335f*cosf(a),.335f*sinf(a)},d={-.135f,.335f*cosf(b),.335f*sinf(b)};
        V e=c,f=d;e.x=f.x=.135f;
        quad(&wheel,c,d,f,e,0x101923);
        quad(&wheel,c,d,(V){-.135f,0,0},c,i%3?0x444958:0xb0b9bc);
        quad(&wheel,e,f,(V){.135f,0,0},e,i%3?0x444958:0xb0b9bc);
    }
    seal(&wheel);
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
    for(unsigned i=0;i<sections;i++)release(road+i);
    for(unsigned i=0;i<assets.sectors;i++)release(world+i);
    for(unsigned i=0;i<2;i++)hal_gx2_texture_destroy(&paint[i]);
    release(cars);release(cars+1);release(&wheel);release(&unit);release(&shade);release(&cloud);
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
static void car(unsigned id,V p,float yaw,const Car *a){
    V body=p;body.y+=.44f+a->ride;
    if(paint[id].valid)hal_gx2_texture_bind(paint+id,0);
    object(cars+id,body,yaw,0,a->roll,1,1-a->damage*.28f);
    hal_gx2_texture_bind(&white,0);
    for(unsigned j=0;j<4;j++){
        V w=assets.wheel[id][j];
        V q={p.x+cosf(yaw)*w.x+sinf(yaw)*w.z,p.y+w.y,p.z-sinf(yaw)*w.x+cosf(yaw)*w.z};
        object(&wheel,q,yaw,a->spin,0,1,1);
    }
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
    float yaw=atan2f(focus.x,focus.z)+(rear?PI:0);
    if(!rear&&s->mode==IMPACT)yaw+=1.3f*sinf(s->age*PI/111.f);
    float back=rear?-1.9f:7.7f;
    SceneCamera camera={{focus.center.x-back*sinf(yaw),focus.center.y+(rear?1.9f:3.1f),
        focus.center.z-back*cosf(yaw)},yaw,rear?-.115f:-.195f,1.f};
    hal_mvp_camera(vp,camera,16.f/9);
    /* Extend the HAL projection to the distant scenery. */
    for(unsigned i=0;i<4;i++)vp[i*4+2]=(vp[i*4+3]-(i==3?.25f:0))*420.f/419.75f;
    matrix(vp);
    for(unsigned j=0;j<assets.sectors;j++){
        V p=assets.sector[j].center;
        float dx=p.x-camera.pos.x,dz=p.z-camera.pos.z;
        if(dx*dx+dz*dz<680*680)emit(world+j);
    }
    if(asphalt.valid)hal_gx2_texture_bind(&asphalt,0);
    for(unsigned j=0;j<sections;j++)if(fabsf(gap(j*128.f,a->s))<550)emit(road+j);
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
        car(j?((j+s->playerModel)&1):s->playerModel,n.center,atan2f(n.x,n.z)+b->dx*.027f,b);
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
