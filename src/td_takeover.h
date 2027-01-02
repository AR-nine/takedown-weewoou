#pragma once
#include <padscore/kpad.h>
#include <stdbool.h>
#include <stdint.h>

/* First deliberate input owns XID 0 for the rest of this LAN run.
 * All callers hold the HAL input mutex. */
static bool manual;
static int owner=-1;
static void td_take(int pad,uint32_t buttons,float x,float y,float u,float v) {
    if(manual)return;
    if (buttons || x*x+y*y>0.01f || u*u+v*v>0.01f) {
        manual=true;
        owner=pad;
    }
}
#define TD_CAPTURE(p,s) td_take(p,(s).trigger|(s).hold,(s).leftStick.x,(s).leftStick.y,(s).rightStick.x,(s).rightStick.y)


static inline void td_kpad_take(int channel,const KPADStatus *s,uint32_t edges){
    if(manual)return;
    switch(s->extensionType){
    case WPAD_EXT_PRO_CONTROLLER:
        TD_CAPTURE(channel,s->pro);
        break;
    case WPAD_EXT_CLASSIC:
        td_take(channel,edges||s->classic.leftTrigger>.1f||s->classic.rightTrigger>.1f,
            s->classic.leftStick.x,s->classic.leftStick.y,
            s->classic.rightStick.x,s->classic.rightStick.y);
        break;
    case WPAD_EXT_NUNCHUK:
        td_take(channel,edges,s->nunchuk.stick.x,s->nunchuk.stick.y,0,0);
        break;
    case WPAD_EXT_CORE:
        td_take(channel,edges,s->acc.y,0,0,0);
        break;
    }
}
