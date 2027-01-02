#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdatomic.h>
#include <hal/scene3d.h>
#define CAR_COUNT 20
#define NODES 1024
#define FLEET 107
#define MATERIALS 169
#define MAX_GROUPS 83
bool sd_option(const char *);
#define PI 3.14159265f
#define DT (1.f/60)
typedef SceneVec V;
typedef struct { V center; float x,z,width,bank,outer[2]; } Node;
typedef struct {
    float v[59];
    unsigned fields,gears;
} Tune;
typedef struct {
    V points[22];
    uint8_t faces[40][3];
    unsigned count,triangles;
    float halfWidth,front,back;
} Hull;
typedef struct { V p; float u,v; unsigned color,normal; } Point;
typedef struct { Point *points; uint16_t *indices; unsigned nv,ni; } Model;
typedef struct { unsigned first,count,material; } Surface;
typedef struct {
    Model mesh; V center,lo,hi;
    Surface draws[MAX_GROUPS];
    unsigned groups;
} Sector;
typedef struct { unsigned width,height; uint8_t *rgba; } Image;
typedef struct {
    uint8_t *weights; unsigned weighted;
    Model model;
    Hull hull;
    Tune tune;
    V mount[4];
    unsigned rimCount;
    float radius;
    uint8_t *paint;
    char name[20];
} Vehicle;
typedef struct {
    Node path[NODES]; unsigned count;
    float distance[NODES+1];
    unsigned traffic[FLEET],drivable;
    Sector sector[80]; unsigned sectors;
    Vehicle fleet[FLEET];
    unsigned models,playable;
    Image materials[MATERIALS],clouds,reflection;
    bool decal[MATERIALS];
    unsigned materialCount;
    bool mapped;
    uint8_t *shadow,*smoke;

    int16_t hit[32768]; unsigned hitCount;
    float noSlamWait,noSlamMin;
    bool scoreTiming;
    struct SlamTable { uint32_t types[2][4],burning; bool valid; } slam;
    bool raceData,gameData;
} Assets;
extern Assets assets;
typedef enum { INTRO,MENU,GARAGE,ROUTE,RACE,IMPACT,PAUSE,RESULTS } Mode;
typedef struct {
    float s,lane,dx,speed,boost,roll,ride,spring,damage,spin,slip;
    float omega,shift,upHold,downHold,steer,stick,pitch,vertical[4],travel[4],kick;
    struct WheelHit { V normal; float height; bool hit; } wheel[4];
    float lastLength[4];
    bool touching[4];
    float followDegrees;
    float crushX,crushZ;
    unsigned seed[2];
    int gear,invulnerable;
    bool boosting;
} Car;
typedef struct { float s,lane,height,x,y,z,life; } Debris;
typedef struct {
    Mode mode,previous;
    unsigned age,tick,playerModel,course,crashes,runTicks;
    unsigned struck;
    bool dual,crashMode,pilot,reverse,capture;
    Car cars[CAR_COUNT];
    /* Five race entrants in this grid. Civilian traffic has no race slot. */
    float raceClock;
    struct ContactRecord { float duration,last; } pairs[5][5];
    struct AttackRecord { float stamp; uint8_t cleared,event; } attacks[5][5];
    Debris debris[40];
} State;
typedef struct { bool ok,accept,pause,back,change,boost,look; float x,gas,brake,pressure; } Pad;
extern atomic_bool musicHeld;
bool contact(const Vehicle *,const Car *,const Vehicle *,const Car *);
bool prepare_contacts(void);
void free_contacts(void);
struct WheelHit road_hit(V at,float expected);
float ground(V at,float expected);
float barrier(Node n,float side,float height);
void follow_step(Car *,float);
void dynamics(Car *,const Vehicle *,Pad,float,bool,bool);
static inline unsigned vehicle_id(const State *s,unsigned j){
    if(!j)return s->playerModel;
    if(j<5||!assets.drivable)return (s->playerModel+j)%assets.playable;
    return assets.traffic[(j-5+7*s->course)%assets.drivable];
}
void read_input(State *,Pad p[2]);
void advance(State *,Pad p[2]);
void load_assets(void);
void release_assets(void);
FILE *disc(const char *name);
void xr_telemetry_note(const char *fmt,...) __attribute__((format(printf,1,2)));
void begin_log(void);
void end_log(void);
bool video_next(uint32_t *pixels);
void video_close(void);
bool graphics_init(void);
bool present(const State *);
void graphics_free(void);
int stream_thread(int,void *);
extern atomic_bool quitting,loaded;
extern atomic_uint rpm,hitSerial;
static inline float limit(float f,float lo,float hi){return f<lo?lo:f>hi?hi:f;}
static inline float lap(void){return assets.distance[assets.count];}
static inline float wrap(float x){return x<0?x+lap():x>=lap()?x-lap():x;}
static inline float gap(float a,float b){float d=a-b;return d>lap()*.5f?d-lap():d<-.5f*lap()?d+lap():d;}
static inline Node sample(float s,float lane){
    float u=wrap(s);
    unsigned i=0,hi=assets.count;
    while(i+1<hi){
        unsigned mid=(i+hi)/2;
        if(assets.distance[mid]<=u)i=mid;else hi=mid;
    }
    Node a=assets.path[i],b=assets.path[hi%assets.count];
    float f=(u-assets.distance[i])/(assets.distance[hi]-assets.distance[i]);
    a.x+=(b.x-a.x)*f; a.z+=(b.z-a.z)*f;
    float inv=1.f/sqrtf(a.x*a.x+a.z*a.z);
    a.x*=inv;a.z*=inv;
    a.width+=(b.width-a.width)*f;
    for(int side=0;side<2;side++)a.outer[side]+=(b.outer[side]-a.outer[side])*f;
    a.bank+=(b.bank-a.bank)*f;
    a.center.x+=(b.center.x-a.center.x)*f+a.z*lane;
    a.center.z+=(b.center.z-a.center.z)*f-a.x*lane;
    a.center.y+=(b.center.y-a.center.y)*f+lane*a.bank;
    return a;
}
