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
#define PI 3.14159265f
#define DT (1.f/60)
typedef SceneVec V;
typedef struct { V center; float x,z; } Node;
typedef struct { V p; float u,v; unsigned color; } Point;
typedef struct { Point *points; uint16_t *indices; unsigned nv,ni; } Model;
typedef struct { Model mesh; V center; } Sector;
typedef struct {
    Node path[NODES]; unsigned count;
    Sector sector[80]; unsigned sectors;
    Model car[2]; uint8_t *paint[2]; V wheel[2][4];
    uint8_t *shadow,*smoke;
    uint8_t *texture; unsigned tw,th;
    int16_t hit[32768]; unsigned hitCount;
    bool raceData,gameData;
} Assets;
extern Assets assets;
typedef enum { INTRO,MENU,GARAGE,ROUTE,RACE,IMPACT,PAUSE,RESULTS } Mode;
typedef struct {
    float s,lane,dx,speed,boost,roll,ride,spring,damage,spin,slip;
    int gear,invulnerable;
} Car;
typedef struct { float s,lane,height,x,y,z,life; } Debris;
typedef struct {
    Mode mode,previous;
    unsigned age,tick,playerModel,course,crashes,runTicks;
    bool dual,crashMode,pilot,reverse;
    Car cars[CAR_COUNT];
    Debris debris[40];
} State;
typedef struct { bool ok,accept,pause,back,change,boost,look; float x,gas,brake; } Pad;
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
static inline float lap(void){return assets.count*8.f;}
static inline float wrap(float x){return x<0?x+lap():x>=lap()?x-lap():x;}
static inline float gap(float a,float b){float d=a-b;return d>lap()*.5f?d-lap():d<-.5f*lap()?d+lap():d;}
static inline Node sample(float s,float lane){
    float u=wrap(s)*.125f;
    unsigned i=(unsigned)u%assets.count;
    Node a=assets.path[i],b=assets.path[(i+1)%assets.count];
    float f=u-floorf(u);
    a.x+=(b.x-a.x)*f; a.z+=(b.z-a.z)*f;
    a.center.x+=(b.center.x-a.center.x)*f+a.z*lane;
    a.center.z+=(b.center.z-a.center.z)*f-a.x*lane;
    a.center.y+=(b.center.y-a.center.y)*f;
    return a;
}
