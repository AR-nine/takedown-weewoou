#pragma once
#include "core/engine.h"
#include <hal/gx2_material.h>
#include <gx2/draw.h>
#include <gx2/registers.h>
#include <gx2/mem.h>
#include <coreinit/cache.h>
typedef struct {float x,y,z,w,u,v,r,g,b,a;} Vertex;
typedef struct {Vertex *v;uint16_t *idx;void *list;unsigned nv,ni,nbytes;} Mesh;
extern HalGX2Texture white,asphalt,movie,shadow,smoke;
static inline Vertex vertex(V p,unsigned c,float u,float v){
    return (Vertex){p.x,p.y,p.z,1,u,v,(c>>16&255)/255.f,(c>>8&255)/255.f,(c&255)/255.f,1};
}
static inline void publish(void *data,unsigned bytes){
    DCFlushRange(data,bytes);GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER,data,bytes);
}
bool allocate(Mesh *,unsigned,unsigned);
void seal(Mesh *);
void release(Mesh *);
void matrix(const float *);
void emit(const Mesh *);
bool prepare(void);
void destroy(void);
void scene(const State *,HalView);
void overlay(const State *,HalView,bool);
