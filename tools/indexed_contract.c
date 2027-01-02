/* Exhaust every supported count and 32-byte alignment, including the
 * odd U16 tail and spans crossing page boundaries. No title data. */
#include "recomp_types.h"
#include "xr_indexed_draw.h"
#include "../src/video_native.h"
#include "../src/td_takeover.h"
#include "../src/td_pilot_phase.h"
#include "../src/native/td_particles.h"
#include <whb/proc.h>
#include <whb/sdcard.h>
#include <stdio.h>
#include <string.h>

extern uint32_t td_indexed(CPUContext *,uint32_t,uint32_t);
static XrMemory mem;
static CPUContext cpu;
static XrGuestThread thread;
static unsigned checks,failed;
enum { FRAME=0x30100, DEVICE=0x32000, SOURCE=0x34ffe, RING=0x37fe0 };
static void put(uint32_t a,unsigned x){xr_ram_scalar_write(mem.ram+a,4,x);}
static unsigned get(uint32_t a){return xr_ram_scalar_read(mem.ram+a,4);}
static void check(bool ok){checks++;if(!ok)failed++;}

static void setup(unsigned cursor,unsigned count){
    put(FRAME+4,0);put(DEVICE+8,0);
    put(FRAME-8,DEVICE);put(FRAME+8,6);put(FRAME+12,count);put(FRAME+16,SOURCE);
    put(DEVICE,cursor);put(DEVICE+4,cursor+0x4000);put(0x35fb48,DEVICE);
}
static bool verify(unsigned start,unsigned n){
    setup(start,n);
    memset(mem.ram+start-4,0xa5,2112);
    memset(cpu.mm,0x27,64);
    unsigned end=td_indexed(&cpu,FRAME,start);
    if(end<=start||end>start+2068||get(end)!=0xa5a5a5a5||
       get(start-4)!=0xa5a5a5a5||get(start)!=0x417fc||get(FRAME-20)!=thread.edi)return false;
    put(end,0x417fc);put(end+4,0);
    XrIndexedDraw draw;
    if(!xr_indexed_view(mem.ram+start+4,(end-start)/4+1,&draw)||
       draw.primitive!=6||draw.indices!=n||draw.words!=(end-start)/4+1)return false;
    unsigned off=0;
    for(unsigned j=0;j<draw.runs;j++){
        unsigned bytes=4*draw.lengths[j];
        if(memcmp(draw.pairs[j],mem.ram+SOURCE+off,bytes))return false;
        off+=bytes;
    }
    if((n&1)&&draw.odd!=xr_ram_scalar_read(mem.ram+SOURCE+off,2))return false;
    unsigned source=get(FRAME+16);
    if(source<SOURCE||source>SOURCE+off||source+4*get(FRAME+12)!=SOURCE+off)return false;
    if(get(FRAME+8)+4+get(FRAME+12)*4+8*(n&1)!=end)return false;
    if(source!=SOURCE){
        if(source-SOURCE<64||get(FRAME-4)!=511||memcmp(cpu.mm,mem.ram+source-64,64))return false;
    }else for(unsigned i=0;i<64;i++)if(((const uint8_t *)cpu.mm)[i]!=0x27)return false;
    uint8_t mm[64], stack[40];
    memcpy(mm,cpu.mm,64);memcpy(stack,mem.ram+FRAME-20,40);
    setup(start,n);put(FRAME+4,0x001d7d29);put(DEVICE+8,0x800);
    memset(cpu.mm,0x27,64);
    unsigned direct=td_indexed(&cpu,FRAME,start);
    if(direct!=(end|1u)||get(start)!=XR_NATIVE_MESH_TAG||
       get(start-4)!=0xa5a5a5a5||get(end+8)!=0xa5a5a5a5)return false;
    put(FRAME+4,0);
    if(memcmp(mm,cpu.mm,64)||memcmp(stack,mem.ram+FRAME-20,40))return false;
    unsigned limit=(end-start)/4+1;
    if(xr_native_view(mem.ram+start+4,limit-1,&draw)||
       !xr_native_view(mem.ram+start+4,limit,&draw)||
       draw.indices!=n||draw.words!=limit||draw.runs!=1||draw.primitive!=6||
       memcmp(draw.pairs[0],mem.ram+SOURCE,n*2))return false;
    if((n&1)&&draw.odd!=get(SOURCE+off)%65536u)return false;
    setup(start,n);put(FRAME+4,0x001d7d29);put(DEVICE+8,0x804);
    return td_indexed(&cpu,FRAME,start)==end&&get(start)==0x417fc;
}

extern bool td_indexed_ready(CPUContext *);
extern bool td_inline_ready(CPUContext *);



extern bool td_material_ready(CPUContext*);
extern bool td_arrays_ready(CPUContext*);
extern bool td_arrays(CPUContext*,uint32_t,uint32_t);
extern uint32_t td_inline(CPUContext*,uint32_t,uint32_t);
extern uint8_t *td_points_begin(CPUContext*,uint32_t);
extern uint32_t td_points_end(uint8_t*,uint32_t,uint32_t,unsigned);

#ifdef TD_NATIVE_FIXTURE
extern bool td_fixture(unsigned,bool);
enum { BASE=0x60000, P=BASE+0x800, M=BASE+0x1000, V=BASE+0x1100,
       D=BASE+0x1200, SP=BASE+0x3000, AREA=0x4000 };
static unsigned mismatched;
#include "dispatch_cases.h"
static void native_cases(unsigned va){
    static unsigned char seed[AREA], result[AREA];
    for(unsigned k=0;k<8;k++){
        thread.frame.esp=SP;thread.frame.eax=D;
        for(unsigned j=0;j<AREA;j+=4){
            float f=((int)((j*13+k*67)%101)-50)*.03125f;
            unsigned u;memcpy(&u,&f,4);put(BASE+j,u);
        }
        put(SP,0xabcdef00);put(SP+4,M);put(SP+8,V);
        switch(va){
            case 0x0002c0d0:
                put(0x386194,0x3f800000);
                break;
            case 0x001a9170:
                thread.frame.eax=P;put(SP+4,M);put(SP+8,k%4+1);
                put(0x60ea20,0x41200000);put(P+0x164,k==0?0x42000000:0);
                put(P+0x114,P+0x200);put(P+0xc4,k==1?0:0x41000000);
                put(P+0x174,0);put(0x3b1688,0x3f800000);put(0x3b168c,0);
                put(0x3b17e8,0x40800000);put(0x3b16e8,0x3f800000);put(0x3a5600,0x40000000);
                for(unsigned j=0;j<4;j++){
                    put(0x647c34+4*0xfe*j,0x3f800000);
                    put(P+0x90+j*4,0x3f800000);
                    for(unsigned i=0;i<4;i++)
                        put(M+0x40+0x70*j+4*i,(j+k)%2?0xbf800000:0x3f800000);
                }
                break;
            case 0x00114270:
                thread.frame.eax=P;put(P+4,M);put(P+8,V);
                break;
            case 0x00106500:
                thread.frame.eax=P;thread.ecx=V;put(SP+4,D);put(P+0x204,M);
                if(k==0)put(SP+4,M+0x30);
                break;
            case 0x001066a0:
                thread.ecx=P;put(P+0x204,M);put(SP+4,V);
                if(k==1)thread.frame.eax=V;
                break;
            case 0x00106590:
                thread.frame.eax=P;put(P+0x204,M);
                put(SP+4,k?D:V);put(SP+8,V);put(SP+12,V+16);
                break;
            case 0x00011570:
                if(k==0)put(M,0x80000000);
                if(k==1)put(M+4,0x7fc01234);
                if(k==2)thread.frame.eax=M;
                break;
            case 0x00031330:
                if(k==0)thread.frame.eax=V;
                if(k==1)thread.frame.eax=M;
                break;
        }
        XrGuestThread initial=thread;
        CPUContext regs=cpu;
        memcpy(seed,mem.ram+BASE,AREA);
        bool oracle=td_fixture(va,false);
        XrGuestThread expected=thread;
        CPUContext target=cpu;
        memcpy(result,mem.ram+BASE,AREA);
        memcpy(mem.ram+BASE,seed,AREA);
        thread=initial;cpu=regs;
        bool ran=td_fixture(va,true);
        bool ok=oracle&&ran&&!memcmp(result,mem.ram+BASE,AREA)&&
                !memcmp(&thread,&expected,sizeof thread)&&!memcmp(&cpu,&target,sizeof cpu);
        if(!ok&&!mismatched)mismatched=va;
        check(ok);
    }
}
#endif
int main(void){
    WHBProcInit();
    if(!xr_memory_init(&mem))return 1;
    thread.memory=&mem;thread.edi=0xdeadbeef;cpu.thread=&thread;
    const unsigned char rights[]={0,1,2,4,0x10,0x20,0x40};
    for(unsigned i=0;i<sizeof rights;i++){
        mem.page_protect[DEVICE>>12]=rights[i];
        TdPage binding=td_page(&cpu,DEVICE+8);
        check(!!binding.ptr==(i==0||i==3||i==6));
    }
    mem.page_protect[DEVICE>>12]=4;
    {
        KPADStatus pad={.extensionType=WPAD_EXT_CORE};
        unsigned stage=td_next_phase(CAR,"crash1.rws");
        check(stage==LOAD);
        stage=td_next_phase(stage,"ident1.awd");
        check(stage==DRIVE);
        check(td_next_phase(stage,"CRASH1.RWS")==DRIVE);
        check(td_next_phase(stage,"_FEMain.rws")==MENU);
        pad.acc.y=.06f;td_kpad_take(0,&pad,0);check(!manual);
        pad.acc.y=-.5f;td_kpad_take(0,&pad,0);check(manual&&owner==0);
        td_take(-1,1,0,0,0,0);check(manual&&owner==0);
        manual=false;
        pad=(KPADStatus){.extensionType=WPAD_EXT_NUNCHUK};
        pad.nunchuk.stick.x=.3f;td_kpad_take(1,&pad,0);check(manual&&owner==1);
        manual=false;td_kpad_take(1,&pad,WPAD_BUTTON_Z);check(manual);
        manual=false;
        pad=(KPADStatus){.extensionType=WPAD_EXT_CLASSIC};
        pad.classic.rightTrigger=.25f;td_kpad_take(2,&pad,0);check(manual&&owner==2);
        manual=false;pad.classic.rightTrigger=0;
        td_kpad_take(2,&pad,WPAD_CLASSIC_BUTTON_A);check(manual);
        manual=false;
        pad=(KPADStatus){.extensionType=WPAD_EXT_PRO_CONTROLLER};
        pad.pro.rightStick.y=.75f;td_kpad_take(3,&pad,0);check(manual&&owner==3);
        manual=false;td_take(-1,1,0,0,0,0);check(manual&&owner==-1);
    }
    /* At t=10 and life=2, the open interval (8,10) is live.
     * Vary the first live lane and confirm the exact quartet boundary. */
    enum { EMITTER=0x40000, PARAM=0x51000, STACK=0x52000 };
    put(EMITTER+0xe110,PARAM);
    put(PARAM+12,0x40000000);
    put(STACK+60,0x41200000);
    TdParticleRange particles=td_particle_range(&cpu,EMITTER,STACK,RING);
    for(unsigned i=0;i<100;i++) {
        unsigned group=EMITTER+16+144*i;
        put(group,0x41000000);
        put(group+4,0x41200000);
        for(unsigned lane=0;lane<4;lane++) {
            unsigned old=get(group+4*lane);
            put(group+4*lane,0x41100000);
            check(td_skip_particles(&particles,EMITTER+16,100)==i);
            put(group+4*lane,old);
        }
    }
    check(td_skip_particles(&particles,EMITTER+16,100)==99);
    check(!td_skip_particles(&particles,EMITTER+16,1));
    check(!td_skip_particles(&particles,EMITTER+16,101));
    check(!td_particle_range(&cpu,EMITTER,STACK,EMITTER+16).groups);
    check(!td_particle_range(&cpu,EMITTER,EMITTER+16,RING).groups);
    for(unsigned i=0;i<2*XR_INDEX_LIMIT;i++)mem.ram[SOURCE+i]=(uint8_t)(i*37u+i/83);
    for(unsigned align=0;align<8;align++)
        for(unsigned n=3;n<=XR_INDEX_LIMIT;n++)check(verify(RING+align*4,n));

    /* A decline must leave both the ring and stack arguments untouched. */
    for(unsigned i=0;i<9;i++){
        setup(RING,128);put(RING,0x55aa55aa);
        switch(i){
        case 0:put(FRAME+16,RING|0x80000000u);break;
        case 1:put(FRAME+12,1023);break;
        case 2:put(FRAME+8,5);break;
        case 3:put(FRAME+8,8);break;
        case 4:put(DEVICE+4,0xfffffffe);break;
        case 5:put(DEVICE+4,RING+64);break;
        case 6:cpu.df=1;break;
        case 7:mem.page_protect[(RING+32)>>12]=2;break;
        case 8:mem.page_protect[(SOURCE+4)>>12]=1;break;
        }
        uint8_t save[40];memcpy(save,mem.ram+FRAME-20,sizeof save);
        check(!td_indexed(&cpu,FRAME,RING)&&get(RING)==0x55aa55aa&&
              !memcmp(save,mem.ram+FRAME-20,sizeof save));
        cpu.df=0;
        mem.page_protect[(RING+32)>>12]=mem.page_protect[(SOURCE+4)>>12]=4;
    }
    extern void td_rear_pose(CPUContext *);
    extern uint32_t hal_xr_rear_heading(void);
    put(0x64b38c,DEVICE);put(DEVICE+0x204,FRAME);
    extern bool td_rear_include(CPUContext *,unsigned,unsigned);
    extern void td_rear_end(CPUContext *);
    extern void hal_xr_rear_position(float *);
    put(FRAME+32,0);put(FRAME+40,0x3f800000);
    put(FRAME+48,0);put(FRAME+52,0x40000000);put(FRAME+56,0);
    put(0x4d53bc,1);put(0x4a4b90,0);
    td_rear_pose(&cpu);check(!hal_xr_rear_heading());
    put(0x4a4b90,1);
    td_rear_pose(&cpu);
    check(hal_xr_rear_heading()==0x8001&&hal_xr_rear_heading()==0);
    float position[3]={0};
    hal_xr_rear_position(position);
    check(position[0]==0.f && position[1]==2.f && position[2]==0.f);
    extern int td_cone_oracle(unsigned);
    for(unsigned k=0;k<8;k++)check(td_cone_oracle(k));
    enum { BOX=0x5b000 };
    for(unsigned k=0;k<8;k++){
        for(unsigned j=0;j<8;j++){
            put(BOX+16*j,0);
            put(BOX+16*j+8,k==j?0xc1200000:0x41200000);
        }
        check(td_rear_include(&cpu,BOX,8));
    }
    put(BOX+8,0xc1200000);put(BOX+120,0x7fc00000);
    check(!td_rear_include(&cpu,BOX,8));
    for(unsigned i=0;i<8;i++){
        put(BOX+16*i,(i&1)?0x3f800000:0xbf800000);
        put(BOX+16*i+8,(i&2)?0xc1200000:0xc1a00000);
    }
    check(td_rear_include(&cpu,BOX,8)&&td_rear_include(&cpu,BOX-16,4));
    check(td_rear_include(&cpu,BOX,1));
    put(BOX+8,0x41200000);check(!td_rear_include(&cpu,BOX,1));
    put(BOX+8,0xc2ca0000);check(!td_rear_include(&cpu,BOX,1));
    put(BOX+8,0xbf800000);put(BOX,0x41a00000);
    check(!td_rear_include(&cpu,BOX,1));
    put(BOX,0);put(BOX+8,0xc2c80000);check(td_rear_include(&cpu,BOX,1));
    put(BOX+8,0x7fc00000);check(!td_rear_include(&cpu,BOX,1));
    put(BOX+8,0xc1200000);
    td_rear_end(&cpu);check(!td_rear_include(&cpu,BOX,1));
    extern bool hal_xr_rear_repeat(void);
    td_rear_pose(&cpu);
    check(hal_xr_rear_heading()==0x8001&&hal_xr_rear_repeat());
    check(!td_rear_include(&cpu,BOX,8));
    td_rear_pose(&cpu);
    check(hal_xr_rear_heading()==0x8001&&!hal_xr_rear_repeat());
    check(td_rear_include(&cpu,BOX,8));
    td_rear_end(&cpu);
    put(FRAME+32,0x7fc00000);
    td_rear_pose(&cpu);check(!hal_xr_rear_heading());
    put(0x64b38c,0);td_rear_pose(&cpu);check(!hal_xr_rear_heading());
    /* Clean device: the sector shortcut must publish a self-contained
     * record, preserve the direct-call ABI and reject side effects. */
    for(unsigned test=0;test<14;test++){
        unsigned start=RING+4*(test&7), n=129+test;
        setup(start,n);
        thread.frame.esp=FRAME+4;
        put(FRAME+4,0x001d7d29);put(FRAME+20,0x001ad0e7);
        put(DEVICE+0x20,0);put(DEVICE+0x1c,0);put(0x35fb50,0);
        put(start,0xabadbeef);
        switch(test){
            case 8:put(DEVICE+8,4);break;
            case 9:put(DEVICE+8,0x1000);break;
            case 10:put(0x35fb50,1);break;
            case 11:put(DEVICE+0x20,42);break;
            case 12:put(FRAME+16,start);break;
            case 13:put(DEVICE+4,start+32);break;
        }
        bool ready=td_indexed_ready(&cpu);
        if(test>=8){
            check(!ready&&get(start)==0xabadbeef&&get(DEVICE)==start&&thread.frame.esp==FRAME+4);
            continue;
        }
        XrIndexedDraw record;
        check(ready&&thread.frame.esp==FRAME+20&&thread.frame.eax==0x800&&
              thread.ecx==DEVICE&&!thread.frame.edx&&get(start)==XR_NATIVE_MESH_TAG&&
              get(DEVICE)>start+4&&xr_native_view(mem.ram+start+4,(get(DEVICE)-start-4)/4,&record)&&
              record.indices==n&&record.primitive==6&&!memcmp(record.pairs[0],mem.ram+SOURCE,n*2));
    }
    for(unsigned j=0;j<8;j++){
        setup(RING+4*j,123);
        thread.frame.esp=FRAME+4;
        put(FRAME+4,0x001d7d29);put(FRAME+20,0x001ad324);
        put(DEVICE+0x20,42);put(DEVICE+0x1c,13);put(0x35fb50,0x40000020);
        check(td_indexed_ready(&cpu)&&get(RING+4*j)==XR_NATIVE_MESH_TAG&&
              get(DEVICE+0x20)==42&&get(0x35fb50)==0x40000020);
    }
    put(DEVICE+0x20,0);put(DEVICE+0x1c,0);put(0x35fb50,0);
    static const unsigned route[]={0x31d19,0x31e00,0x3b02e,0x1ebe1f,0x327f0,0x1e66ff,0x1f55e9};
    for(unsigned j=0;j<sizeof route/sizeof *route;j++){
        setup(RING,123);
        thread.frame.esp=FRAME+4;
        put(FRAME+4,j>=5?route[j]:0x001d7d29);
        put(FRAME+20,j>=5?0:route[j]);
        put(DEVICE+8,0x20);
        put(0x35fb50,j&1?0x40000050u:0x10u);
        check(td_indexed_ready(&cpu)&&thread.frame.eax==0x820&&thread.frame.edx==0x20&&
              get(RING)==XR_NATIVE_MESH_TAG&&!memcmp(mem.ram+RING+8,mem.ram+SOURCE,246));
        check(get(0x35fb50)==(j&1?0x40000000u:0u));
        put(0x35fb50,0);
        setup(RING,123);
        thread.frame.esp=FRAME+4;
        put(FRAME+4,j>=5?route[j]:0x001d7d29);put(DEVICE+8,4);
        check(!td_indexed_ready(&cpu)&&get(DEVICE)==RING);
    }
    XrNativeBatch packet;
    for(unsigned groups=1;groups<=4;groups++){
        setup(RING,0);put(DEVICE+4,RING+0x10000);
        uint8_t *dst=td_points_begin(&cpu,RING);
        unsigned count=400*groups,past=RING+12+count*16;
        put(past+4*(groups+1),0xcafefeed);
        unsigned end=td_points_end(dst,RING,past,groups);
        unsigned span=4+count*4+groups-1;
        check(dst&&end==RING+4*(span+1)&&get(end)==0xcafefeed&&
              xr_native_batch(get(RING),mem.ram+RING+4,span,&packet)&&
              packet.arg==4&&packet.count==count&&packet.prim==1);
        check(!xr_native_batch(get(RING),mem.ram+RING+4,span-1,&packet));
        put(end-4,0);check(!xr_native_batch(get(RING),mem.ram+RING+4,span,&packet));
    }
    for(unsigned k=0;k<8;k++){
        setup(RING,0);thread.frame.esp=FRAME+12;thread.ebx=0xab;
        put(0x35fb50,0);put(DEVICE+28,1);put(DEVICE+32,1);
        put(FRAME+12,0x001d7d49);put(FRAME+16,6);put(FRAME+20,2);put(FRAME+24,4+256*k);
        check(td_arrays_ready(&cpu)&&get(RING)==XR_NATIVE_ARRAY_TAG&&
              thread.frame.esp==FRAME+28&&thread.ebx==0xab&&get(FRAME+8)==0xab);
        thread.frame.esp=FRAME+12;put(0x35fb50,1);
        check(!td_arrays_ready(&cpu)&&thread.frame.esp==FRAME+12);
        put(0x35fb50,0);
    }
    extern bool td_renderer_args(CPUContext *);
    for(unsigned i=0;i<8;i++){
        unsigned sp=FRAME+64+i*32;
        thread.frame.esp=sp;
        put(sp+4,5);put(sp+8,3*i);put(sp+12,SOURCE+2*i);
        check(td_renderer_args(&cpu)&&thread.frame.esp==sp-16&&
              get(sp-16)==0x001d7d29&&get(sp-12)==5&&get(sp-8)==3*i&&
              get(sp-4)==SOURCE+2*i&&thread.frame.eax==SOURCE+2*i&&
              thread.ecx==3*i&&thread.frame.edx==5);
    }
    thread.frame.esp=0x2004;
    check(!td_renderer_args(&cpu)&&thread.frame.esp==0x2004);
    put(0x75db60,0);
    for(unsigned i=0;i<4;i++){put(0x75d940+4*i,0);put(0x75db70+i*4,i+1);put(0x41aa34+4*i,i+1);}
    for(unsigned i=0;i<4;i++){
        thread.frame.esp=FRAME;thread.ecx=i+10;
        put(0x75d940+4*i,1);
        check(!td_material_ready(&cpu)&&thread.frame.esp==FRAME);
        put(0x75d940+4*i,0);put(0x41aa34+4*i,0);
        check(!td_material_ready(&cpu)&&thread.frame.esp==FRAME);
        put(0x41aa34+4*i,i+1);
        check(td_material_ready(&cpu)&&thread.frame.esp==FRAME+4&&thread.frame.eax==4&&get(FRAME-4)==i+10);
    }
    for(unsigned n=256;n<4096;n+=257){
        setup(RING,0);thread.ebx=DEVICE;
        put(FRAME+12,0x001d7d49);put(FRAME+16,6);put(FRAME+20,65536-n);put(FRAME+24,n);
        check(td_arrays(&cpu,FRAME,RING)&&get(RING)==XR_NATIVE_ARRAY_TAG&&
              xr_native_batch(get(RING),mem.ram+RING+4,(get(DEVICE)-RING-4)/4,&packet)&&
              packet.arg==65536-n&&packet.count==n);
        put(DEVICE,RING);put(FRAME+20,65537-n);
        check(!td_arrays(&cpu,FRAME,RING)&&get(DEVICE)==RING);
    }
    setup(RING,4);thread.esi=DEVICE;
    put(FRAME-20,DEVICE);put(FRAME+4,0x001d7d6e);put(FRAME+8,8);
    put(FRAME+16,SOURCE+2);put(FRAME+20,24);
    put(DEVICE+0xbc8,6);put(DEVICE+0xbcc,0);put(DEVICE+0xbd0,-24u);
    put(DEVICE+0xbd4,6);put(DEVICE+0xc54,1);
    check(td_inline(&cpu,FRAME,RING)==RING+108&&get(RING)==XR_NATIVE_INLINE_TAG&&
          xr_native_batch(get(RING),mem.ram+RING+4,28,&packet)&&packet.prim==8&&
          packet.arg==6&&!memcmp(mem.ram+RING+12,mem.ram+SOURCE+2,96));
    for(unsigned j=0;j<8;j++){
        unsigned start=RING+4*j,words=24*6,size=4*words;
        setup(start,24);
        thread.frame.esp=FRAME+4;
        thread.esi=0xdead0000;thread.ebp=0xabcd;
        put(FRAME+4,0x1d7d6e);put(FRAME+8,8);
        put(FRAME+16,SOURCE+2);put(FRAME+20,24);
        put(0x35fb50,0x20);
        check(!td_inline_ready(&cpu)&&get(DEVICE)==start&&thread.frame.esp==FRAME+4);
        put(0x35fb50,0x50);
        for(unsigned i=0;i<size;i++)mem.ram[SOURCE+2+i]=(uint8_t)(j+i*11);
        unsigned past=size-((start+12+size-((start+12+31)&~31u))%64);
        check(td_inline_ready(&cpu)&&get(DEVICE)==start+20+size&&get(DEVICE+8)==0&&
              thread.frame.esp==FRAME+24&&thread.frame.eax==0x800&&thread.frame.edx==0&&
              thread.esi==0xdead0000&&thread.ecx==size&&thread.ebp==FRAME-52&&
              get(FRAME)==0xabcd&&get(FRAME-48)==0x34fea6&&get(FRAME+16)==start+12&&
              get(start)==XR_NATIVE_INLINE_TAG&&
              xr_native_batch(get(start),mem.ram+start+4,words+4,&packet)&&
              packet.prim==8&&packet.count==24&&packet.arg==6&&
              !memcmp(mem.ram+start+12,mem.ram+SOURCE+2,size)&&
              !memcmp(cpu.mm,mem.ram+SOURCE+2+past-64,64));
    }
#ifdef TD_NATIVE_FIXTURE
    XrGuestPages *pages=xr_pages_create(&mem,0x200000,0x200000);
    XrMounts mounts={".",".",".","."};
    XrNt *nt=xr_nt_create(&mounts);
    XrImports imports={&mem,nt,pages};
    memset(&thread,0,sizeof thread);
    if(pages&&nt&&xr_thread_guest_init(&thread,&mem,pages,65536,0,0,0)&&
       xr_recomp_attach(&cpu,&thread,&imports,NULL)){
        dispatch_suite();
        native_cases(0x00011570);native_cases(0x00031330);
        native_cases(0x001066A0);native_cases(0x00106590);
        native_cases(0x00114270);native_cases(0x00106500);
        native_cases(0x001A9170);native_cases(0x0002C0D0);
        check(xr_recomp_detach(&cpu));
    }else check(false);
    if(nt)xr_nt_destroy(nt);
    if(pages)xr_pages_destroy(pages);
#endif
    if(WHBMountSdCard()){
        char path[256];
        snprintf(path,sizeof path,"%s/td-indexed.txt",WHBGetSdCardMountPath());
        FILE *out=fopen(path,"w");
        if(out){fprintf(out,"checks=%u\nfail=%u\n",checks,failed);
#ifdef TD_NATIVE_FIXTURE
            fprintf(out,"first_mismatch=%08x\n",mismatched);
#endif
            fclose(out);}
        WHBUnmountSdCard();
    }
    WHBProcShutdown();
    return failed!=0;
}
