#include "core/engine.h"
#include "native/graphics/culling_ps.c"
#include <stdlib.h>

/* 8 m tiles share immutable render indices. Keep overlapping decks separate
   at query time by testing the ray against the BGD elevation. */
enum { BUCKETS=32768, MAX_LINKS=1048576 };
typedef struct { unsigned next; const Point *p; const uint16_t *tri; } Link;
static unsigned heads[BUCKETS],used;
static Link *links;
static unsigned key(int x,int z){
    return ((unsigned)x*0x9e3779b1u^(unsigned)z*0x85ebca77u)&(BUCKETS-1);
}
static int tile(float x){return (int)floorf(x*.125f);}
static bool index_sector(const Sector *s,bool fill){
    for(unsigned g=0;g<s->groups;g++){
        Surface group=s->draws[g];
        if(group.material>=MATERIALS||assets.decal[group.material])continue;
        for(unsigned j=0;j+2<group.count;j+=3){
            const uint16_t *t=s->mesh.indices+group.first+j;
            const Point *p=s->mesh.points;
            V a=p[t[0]].p,b=p[t[1]].p,c=p[t[2]].p;
            int l=tile(fminf(a.x,fminf(b.x,c.x))),r=tile(fmaxf(a.x,fmaxf(b.x,c.x)));
            int f=tile(fminf(a.z,fminf(b.z,c.z))),e=tile(fmaxf(a.z,fmaxf(b.z,c.z)));
            for(int x=l;x<=r;x++)for(int z=f;z<=e;z++){
                if(++used>MAX_LINKS)return false;
                if(fill){
                    unsigned k=key(x,z);
                    links[used]=(Link){heads[k],p,t};heads[k]=used;
                }
            }
        }
    }
    return true;
}
bool prepare_contacts(void){
    for(unsigned pass=0;pass<2;pass++){
        used=0;
        for(unsigned i=0;i<assets.sectors;i++)
            if(!index_sector(assets.sector+i,pass!=0))return false;
        if(!pass){
            links=malloc((used+1)*sizeof *links);
            if(!links)return false;
        }
    }
    xr_telemetry_note("telemetry=native_surface links=%u stations=%u meters=%u",used,assets.count,(unsigned)lap());
    return used>0;
}
void free_contacts(void){
    free(links);links=NULL;memset(heads,0,sizeof heads);
}
static V sub(V a,V b){return (V){a.x-b.x,a.y-b.y,a.z-b.z};}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static V cross(V a,V b){return (V){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static float ray(unsigned k,V origin,V direction,float best,bool down,V *normal){
    for(unsigned i=heads[k];i;i=links[i].next){
        Link l=links[i];const uint16_t *t=l.tri;
        V a=l.p[t[0]].p,b=sub(l.p[t[1]].p,a),c=sub(l.p[t[2]].p,a);
        V n=cross(b,c);
        if((n.y*n.y>.5f*dot(n,n))!=down)continue;
        V q=cross(direction,c);
        float det=dot(b,q);
        if(fabsf(det)<1e-6f)continue;
        V h=sub(origin,a);
        float u=dot(h,q)/det;
        if(u<0||u>1)continue;
        V w=cross(h,b);
        float v=dot(direction,w)/det;
        if(v<0||u+v>1)continue;
        float hit=dot(c,w)/det;
        if(hit>=0&&hit<best){
            best=hit;
            if(normal)*normal=n;
        }
    }
    return best;
}
/* Keep the winning triangle normal with the height. No mesh normal is
   assigned to the path elevation fallback, including on stacked decks. */
struct WheelHit road_hit(V p,float expected){
    V n={0};
    p.y=expected+1;
    float d=ray(key(tile(p.x),tile(p.z)),p,(V){0,-1,0},2,true,&n);
    if(d>=2)return (struct WheelHit){.height=expected};
    float k=copysignf(1.f/sqrtf(dot(n,n)),n.y);
    return (struct WheelHit){{n.x*k,n.y*k,n.z*k},p.y-d,true};
}
float ground(V p,float expected){
    return road_hit(p,expected).height;
}
float barrier(Node n,float side,float height){
    V origin=n.center,dir={side*n.z,0,-side*n.x};
    origin.y+=height;
    float d=n.outer[side>0];
    int a=tile(origin.x),b=tile(origin.z);
    int x=tile(origin.x+dir.x*d),z=tile(origin.z+dir.z*d);
    for(int i=a;;i+=x>a?1:-1){
        for(int j=b;;j+=z>b?1:-1){
            d=ray(key(i,j),origin,dir,d,false,NULL);
            if(j==z)break;
        }
        if(i==x)break;
    }
    return d;
}

/* Convex projected hulls. Test every edge of every supplied face from
   both models, including when one body is oblique to the road. */
typedef struct { V p[22];float low,high; } Body;
static void orient(Body *out,const Vehicle *v,const Car *a){
    Node n=sample(a->s,a->lane);
    float yaw=atan2f(n.x,n.z)+a->steer;
    float dx=sinf(yaw),dz=cosf(yaw);
    out->low=INFINITY;out->high=-INFINITY;
    for(unsigned i=0;i<v->hull.count;i++){
        V p=v->hull.points[i];
        float y=n.center.y+v->radius+a->ride+p.y;
        out->low=fminf(out->low,y);out->high=fmaxf(out->high,y);
        out->p[i]=(V){n.center.x+p.x*dz+p.z*dx,y,n.center.z-p.x*dx+p.z*dz};
    }
}
static bool edges(const Hull *h,const Body *a,const Hull *k,const Body *b){
    for(unsigned f=0;f<h->triangles;f++)for(int j=0;j<3;j++){
        V p=a->p[h->faces[f][j]],q=a->p[h->faces[f][(j+1)%3]];
        float x=q.z-p.z,z=p.x-q.x;
        if(x*x+z*z<1e-9f)continue;
        float amin=INFINITY,amax=-INFINITY,bmin=INFINITY,bmax=-INFINITY;
        for(unsigned i=0;i<h->count;i++){
            float d=(a->p[i].x-p.x)*x+(a->p[i].z-p.z)*z;
            amin=fminf(amin,d);amax=fmaxf(amax,d);
        }
        for(unsigned i=0;i<k->count;i++){
            float d=(b->p[i].x-p.x)*x+(b->p[i].z-p.z)*z;
            bmin=fminf(bmin,d);bmax=fmaxf(bmax,d);
        }
        if(amax<bmin||bmax<amin)return false;
    }
    return true;
}
bool contact(const Vehicle *v,const Car *a,const Vehicle *w,const Car *b){
    Body m,n;
    orient(&m,v,a);orient(&n,w,b);
    return m.high>=n.low&&n.high>=m.low&&edges(&v->hull,&m,&w->hull,&n)&&edges(&w->hull,&n,&v->hull,&m);
}
