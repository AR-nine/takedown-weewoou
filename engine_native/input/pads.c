#include "core/engine.h"
#include <hal/input_wiiu.h>
#include <stdlib.h>
extern void hal_input_xid_rumble(unsigned,uint16_t,uint16_t);
void read_input(State *s,Pad p[2]){
    static unsigned last[2],vibration[2];
    hal_input_split(s->dual);
    for(unsigned i=0;i<2;i++){
        uint8_t b[20]={0};
        bool ok=hal_input_xid_report(i?(void*)1:NULL,b);
        unsigned keys=b[2]|(!!b[4]<<8)|(!!b[5]<<9)|(!!b[6]<<10)|(!!b[7]<<11);
        unsigned edge=keys&~last[i];last[i]=keys;
        float x=(int16_t)(b[12]|(b[13]<<8))/32768.f;
        if(fabsf(x)<.10f)x=0;
        if(keys&12)x=keys&4?-1:1;
        if(ok&&s->pilot){
            bool active=keys||b[8]||b[9]||b[10]||b[11]||x;
            for(int k=12;k<20;k+=2)active|=abs((int16_t)(b[k]|b[k+1]<<8))>3300;
            if(active){s->pilot=false;xr_telemetry_note("telemetry=manual pad=%u",i);}
        }
        p[i]=(Pad){ok,edge&256,edge&16,edge&(512|32),edge&(15|2048),keys&256,keys&1024,x,b[11]/255.f,b[10]/255.f,b[5]/255.f};
        Car *c=s->cars+i;
        unsigned power=(i&&!s->dual)?0:s->mode==IMPACT&&s->age<18?52000:
            s->mode==RACE&&(fabsf(c->slip)>.4f||p[i].boost)?14500:0;
        if(power!=vibration[i]||(power&&s->tick%10==0)){
            vibration[i]=power;hal_input_xid_rumble(i,power,power);
        }
    }
#ifdef NATIVE_LAN
    if(s->pilot){
        p[0].accept=s->age>=(s->capture&&s->mode==MENU?1500u:100u)&&s->mode<=ROUTE;
        p[0].gas=1;
        p[0].boost=s->runTicks>70;
        /* Capture-only controller inputs. Leave normal LAN driving unchanged. */
        if(s->capture&&s->mode==RACE&&s->runTicks>=350&&s->runTicks<380){
            p[0].x=.65f;p[0].brake=1;p[0].boost=false;
            if(s->runTicks==350)xr_telemetry_note("telemetry=native_inputs brake=1 steer=65");
            return;
        }
        p[0].x=limit(-s->cars[0].lane*.45f-s->cars[0].dx*.08f,-.8f,.8f);
    }
#endif
}
