#pragma once
#include <stdbool.h>
#include <stdatomic.h>

/* One writer (the game radio update), one consumer (audio worker).
 * The consumer only sees an immutable source generation. */
typedef struct {
    unsigned source, track;
    atomic_uint pending;
} TdImpact;

static inline void td_camera_enter(TdImpact *h,unsigned source,unsigned track){
    atomic_store(&h->pending,0);
    h->source=source;
    h->track=track;
}

static inline bool td_camera_exit(TdImpact *h,unsigned source,unsigned track,
                                  bool held,bool runnable){
    bool match=source&&source==h->source&&track==h->track&&!held&&runnable;
    h->source=0;
    atomic_store(&h->pending,match?source:0);
    return match;
}

static inline bool td_camera_take(TdImpact *h,unsigned source,bool paused,
                                  bool locked,bool ready){
    unsigned token=atomic_load_explicit(&h->pending,memory_order_acquire);
    if(!token)return false;
    bool live=source==token&&paused;
    if(live&&(locked||!ready))return false;
    return atomic_compare_exchange_strong(&h->pending,&token,0)&&live;
}

static inline bool td_camera_contract(void){
    TdImpact h={0};
    td_camera_enter(&h,12,7);
    if(td_camera_take(&h,12,true,false,true)||
       td_camera_exit(&h,12,7,true,true))return false;
    td_camera_enter(&h,12,7);
    if(!td_camera_exit(&h,12,7,false,true)||
       td_camera_take(&h,12,true,true,true)||td_camera_take(&h,12,true,false,false)||
       !td_camera_take(&h,12,true,false,true)||td_camera_take(&h,12,true,false,true))return false;
    td_camera_enter(&h,12,7);
    if(td_camera_exit(&h,12,7,false,false))return false;
    td_camera_enter(&h,12,7);
    if(td_camera_exit(&h,13,7,false,true))return false;
    td_camera_enter(&h,13,7);
    return td_camera_exit(&h,13,7,false,true)&&!td_camera_take(&h,14,true,false,true)&&
           !td_camera_take(&h,13,true,false,true);
}
