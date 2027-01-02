/* Host-only contract. Run from a writable directory with the extracted
   game root as the sole argument. No emulator, GPU or copied game files. */
#include "core/engine.h"
#include "td_assets.h"
#include "physics_ai/attack.h"
#include <stdarg.h>
#include <stdlib.h>
#include <assert.h>
/* Include the drive unit here for the isolated torque test. */
#include "../physics_ai/drive.c"
#if defined(__SSE__)
#include <xmmintrin.h>
static void compare_curve(const Tune *t){
    /* Scalar SSE order at 0012183F and 00121A00. Test both boundaries. */
    float p=t->v[27]*RADIANS,f=t->v[28]*RADIANS,m=t->v[30]*RADIANS;
    float x[]={0,p*.5f,nextafterf(p,0),p,f,nextafterf(f,m),(m+f)*.5f,m};
    for(unsigned i=0;i<8;i++){
        __m128 w=_mm_set_ss(x[i]),peak=_mm_set_ss(p),fall=_mm_set_ss(f),max=_mm_set_ss(m);
        __m128 one=_mm_set_ss(1),ref=one;
        if(_mm_comigt_ss(peak,w)){
            ref=_mm_mul_ss(_mm_add_ss(_mm_div_ss(w,peak),one),_mm_set_ss(.5f));
        }else if(_mm_comigt_ss(w,fall)){
            __m128 d=_mm_div_ss(_mm_sub_ss(max,w),_mm_sub_ss(max,fall));
            ref=_mm_add_ss(_mm_mul_ss(d,_mm_set_ss(.25f)),_mm_set_ss(.75f));
        }
        float actual=torque_factor(x[i],p,f,m),expected=_mm_cvtss_f32(ref);
        assert(!memcmp(&actual,&expected,4));
    }
}
#endif
#ifdef TD_REFERENCE
#include "reference.inc"
#endif
atomic_bool musicHeld;
atomic_uint rpm,hitSerial;
static const char *root;
FILE *disc(const char *name){
    char path[1024];
    int n=snprintf(path,sizeof path,"%s/%s",root,name);
    return n>0&&(size_t)n<sizeof path?fopen(path,"rb"):NULL;
}
void td_cache_init(void){}
FILE *td_cache_open(const char *path){return NULL;}
uint32_t td_crc32(const uint8_t *data,unsigned length){return 0;}
void xr_telemetry_note(const char *fmt,...){
    va_list args;va_start(args,fmt);vprintf(fmt,args);puts("");fflush(stdout);va_end(args);
}
extern struct WheelHit original_probe(V,float);
extern unsigned indexed_faces(void);
static void compare_probes(void){
    assert(indexed_faces());
    unsigned checked=0;
    for(unsigned j=0;j<assets.count;j++){
        Node at=sample(assets.distance[j],0);
        for(unsigned car=0;car<assets.playable;car++){
            for(unsigned w=0;w<4;w++){
                V m=assets.fleet[car].mount[w];
                V p={at.center.x+m.x*at.z+m.z*at.x,0,at.center.z-m.x*at.x+m.z*at.z};
                float expected=sample(wrap(assets.distance[j]+m.z),m.x).center.y;
                struct WheelHit old=original_probe(p,expected),now=road_hit(p,expected);
                assert(old.hit==now.hit&&!memcmp(&old.height,&now.height,sizeof(float)));
                assert(!memcmp(&old.normal,&now.normal,sizeof(V)));
                checked++;
            }
        }
    }
    printf("PASS %u exact wheel queries across %u indexed face entries\n",checked,indexed_faces());
}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    root=argv[1];
    load_assets();
    assert(assets.slam.valid&&assets.slam.burning==15);
    const uint32_t expected[2][4]={{50,20,30,15},{80,30,30,30}};
    assert(!memcmp(assets.slam.types,expected,sizeof expected));
    assert(assets.scoreTiming&&assets.noSlamWait==1.f&&assets.noSlamMin==.1f);
    assert(assets.count==1013&&assets.sectors==36&&assets.playable==67&&assets.models==107);
    for(unsigned i=0;i<assets.sectors;i++){
        Sector *s=&assets.sector[i];
        for(unsigned j=0;j<s->mesh.nv;j++){
            V p=s->mesh.points[j].p;
            assert(p.x>=s->lo.x&&p.x<=s->hi.x&&p.z>=s->lo.z&&p.z<=s->hi.z);
        }
    }
    const Image road=assets.materials[111];
    assert(road.rgba&&road.width==256&&road.height==256);
    for(unsigned i=0;i<road.width*road.height;i++)assert(road.rgba[i*4+3]==255);
    compare_probes();
    unsigned measured=0,walls=0;
    for(unsigned j=0;j<assets.count;j++){
        Node n=assets.path[j],at=sample(assets.distance[j],0);
        assert(fabsf(n.center.x-at.center.x)<.001f&&fabsf(n.center.z-at.center.z)<.001f);
        /* Two offsets distinguish a surface hit from returning the input. */
        struct WheelHit hit=road_hit(n.center,n.center.y);
        V m=hit.normal;
        assert(hit.hit&&m.y>0&&fabsf(m.x*m.x+m.y*m.y+m.z*m.z-1)<1e-5f);
        float y=hit.height;
        float y2=ground(n.center,n.center.y+.01f);
        if(fabsf(y-y2)<.001f)measured++;
        for(int side=-1;side<=1;side+=2){
            float boundary=n.outer[side>0];
            float d=barrier(n,side,.4f);
            assert(isfinite(d)&&d>=0&&d<=boundary);
            if(d<boundary)walls++;
        }
    }
    printf("Surface hits %u/%u, barriers inside shoulders %u/%u\n",measured,assets.count,walls,2*assets.count);
    assert(measured>assets.count/2&&walls>0);
    assert(assets.hitCount>0&&assets.drivable>0&&assets.materialCount>100);
    assert(assets.fleet[0].tune.v[0]==800&&assets.fleet[0].tune.gears==6);
    for(unsigned i=0;i<assets.playable;i++){
        const Vehicle *v=assets.fleet+i;
#if defined(__SSE__)
        compare_curve(&v->tune);
#ifdef TD_REFERENCE
        reference_check(v->tune.v);
#endif
#endif
        Car a={.s=100,.gear=1},b=a;
        assert(contact(v,&a,v,&b));
        b.lane=3*v->hull.halfWidth;
        assert(!contact(v,&a,v,&b));
        assert(v->weighted&&v->hull.count&&v->tune.fields==59);
        for(unsigned j=0;j<8;j++){
            Car c={.gear=1,.speed=j*8,.boost=1};
            Pad control={.gas=1,.x=.2f,.boost=j&1,.brake=j==7,.pressure=j==7};
            if(j==7&&c.speed*MPH>=v->tune.v[DRIFT_SPEED]){
                float target=lane_slide(&c,v->tune.v,control);
                assert(target>=v->tune.v[SLIDE_MIN]&&target<=v->tune.v[SLIDE_MAX]);
            }
            for(int k=0;k<30;k++)dynamics(&c,v,control,DT,false,true);
            for(unsigned w=0;w<4;w++){
                assert(isfinite(c.wheel[w].height+c.travel[w]+c.vertical[w]));
                if(c.wheel[w].hit)assert(c.wheel[w].normal.y>0);
            }
            assert(isfinite(c.speed+c.ride+c.roll+c.pitch+c.omega+c.dx)&&c.gear>=1&&
                   c.gear<=(int)v->tune.gears);
        }
    }
#ifdef TD_REFERENCE
    check_follow_attack();
    puts("PASS 64 camera pitch and 192 attack records, 64 contact timers, 128 Slam flags, 16 Slam BP values, 256 type branches");
    puts("PASS 536 steering, 536 drift, 536 lane projections, 2144 strut motion and 2144 force comparisons");
    puts("PASS 67 x 8 x 4 generated sub_00121560 blocks");
#endif
    puts("PASS projected hull overlap and separation on 67 models");
#if defined(__SSE__)
    puts("PASS 536 bit comparisons against the scalar SSE torque curve");
#endif
    State s={.mode=ROUTE};
    Pad p[2]={{.accept=true,.gas=1}};
    advance(&s,p);
    unsigned hits=0;
    for(unsigned tick=0;tick<9100&&s.mode!=RESULTS;tick++){
        Car *a=s.cars;
        p[0].boost=s.runTicks>70;
        p[0].x=limit(-a->lane*.45f-a->dx*.08f,-.8f,.8f);
        advance(&s,p);
        hits+=s.mode==IMPACT;
        assert(atomic_load(&musicHeld)==(s.mode==IMPACT));
        for(int i=0;i<CAR_COUNT;i++){
            Car c=s.cars[i];
            assert(isfinite(c.speed+c.lane+c.s+c.roll+c.ride+c.pitch+c.followDegrees));
        }
    }
    assert(s.mode==RESULTS&&hits>0&&s.crashes);
    bool recorded=false;
    for(unsigned j=1;j<5;j++)recorded|=s.attacks[j][0].stamp>0;
    assert(recorded);
    assert(contact_time(.25f,1,2,1,0,false)==.25f);
    assert(contact_time(.25f,1,nextafterf(2,3),1,0,false)==0);
    uint32_t points=999;
    assert(!slam_points(&assets.slam,4,false,true,&points)&&points==999);
    printf("PASS 67 x 8 finite-state cases, %u impacts, %u impact ticks\n",s.crashes,hits);
    release_assets();
}
