/* Include inside the existing native synthetic-RAM fixture. */
extern bool td_dispatch_case(unsigned,bool);
enum { DIRTY=0x75935c };
static void setup_dispatch(unsigned va,unsigned k) {
    memset(mem.ram+BASE,0,AREA);
    thread.frame.esp=SP;
    put(SP,0xdeadbeef);
    put(0x62d00,0);
    put(DIRTY,DIRTY); put(DIRTY+4,DIRTY);
    if(va>=0x1e0650 && va<=0x1e1690){
        enum { ROOT=BASE+0x400, A=ROOT+0x100, B=A+0x100, C=B+0x100 };
        /* Two siblings, grandchild and a mixture of parent and local flags. */
        for(unsigned i=0;i<4;i++){
            uint32_t node=ROOT+i*0x100;
            mem.ram[node+3]=0xa0u|((k+i)&7u)|8u;
            put(node+4,i==3?A:ROOT);
            for(unsigned j=0;j<32;j++){
                unsigned bits=0x3d000009u+(j*0x001203fbu)^(k*0x2619u+i*0x573u);
                if((k+i+j)&1u)bits|=0x80000000u;
                put(node+16+4*j,bits);
            }
            put(node+0x90,node+0x90);
            if((k+i)&1u){
                put(node+0x90,node+0xb0);
                put(node+0xb0,node+0x90);
                put(node+0xb8,0xcafe0000u+i);
            }
        }
        put(ROOT+0x98,A);put(A+0x9c,B);put(A+0x98,C);
        put(ROOT+8,DIRTY);put(DIRTY,ROOT+8);put(DIRTY+4,ROOT+8);
        put(SP+4,(va==0x1e1530||va==0x1e1690)?ROOT:A);
        put(SP+8,k&4);
        if(va==0x1e0650){
            put(SP+4,(k&1)?A+16:A+80);
            put(SP+8,A+16);put(SP+12,ROOT+80);
        }
    }
}

static void dispatch_cases(unsigned va){
    static unsigned char seed[AREA], result[AREA];
    for(unsigned k=0;k<8;k++){
        setup_dispatch(va,k);
        XrGuestThread initial=thread;
        CPUContext regs=cpu;
        unsigned first=get(DIRTY),last=get(DIRTY+4);
        memcpy(seed,mem.ram+BASE,AREA);
        bool oracle=td_dispatch_case(va,false);
        XrGuestThread expected=thread;
        CPUContext target=cpu;
        unsigned after=get(DIRTY),end=get(DIRTY+4);
        memcpy(result,mem.ram+BASE,AREA);
        memcpy(mem.ram+BASE,seed,AREA);
        put(DIRTY,first);put(DIRTY+4,last);thread=initial;cpu=regs;
        bool ran=td_dispatch_case(va,true);
        bool ok=oracle&&ran&&!memcmp(result,mem.ram+BASE,AREA)&&
                !memcmp(&thread,&expected,sizeof thread)&&!memcmp(&cpu,&target,sizeof cpu)&&
                after==get(DIRTY)&&end==get(DIRTY+4);
        if(!ok&&!mismatched)mismatched=va;
        check(ok);
    }
}

static void dispatch_suite(void) {
    dispatch_cases(0x1e0650); dispatch_cases(0x1e1450);
    dispatch_cases(0x1e14d0); dispatch_cases(0x1e1530);
    dispatch_cases(0x1e15e0); dispatch_cases(0x1e1630);
    dispatch_cases(0x1e1690);
}
