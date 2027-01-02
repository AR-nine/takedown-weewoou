/* Include inside the existing native synthetic-RAM fixture. */
extern bool td_dispatch_case(unsigned,bool);
enum { DIRTY=0x75935c, DISPATCH_SPAN=0x150000 };
static void setup_dispatch(unsigned va,unsigned k) {
    memset(mem.ram+BASE,0,DISPATCH_SPAN);
    thread.frame.esp=SP;
    put(SP,0xdeadbeef);
    put(0x62000,0);
    put(DIRTY,DIRTY); put(DIRTY+4,DIRTY);
    if(va==0x11510||va==0x114e0){
        static const unsigned ids[]={0,1,1,0x80000000u,0xffffffffu,0x7fffffffu,23,0};
        put(SP+4,ids[k]);put(SP+8,ids[(k+1)&7]);
        return;
    }
    switch(va){
    case 0x13C10:
    case 0x38BC0:
    case 0x3B060:
    case 0x13BD0:
    case 0x328B0:
    case 0x328F0:
    case 0x40AE0:
    case 0x3FE10:
    case 0x13D10:
    case 0x19FB0:
    case 0x48680:
    case 0x11000:
    {
        thread.frame.eax=0x68000;thread.ecx=0x68400;thread.frame.edx=0x68800;
        put(SP+4,0x68800);
        for(unsigned i=0;i<96;i++){
            unsigned bits=((i+k)&1?0xbe800000u:0x3f000000u)+(i+5*k)*51321;
            put(0x68000+i*4,k==0?0:bits);
            put(0x68400+i*4,bits+4519);
            put(0x68800+i*4,bits^0x80000000u);
        }
        put(0x3b191c,k&1?0x41800000:0x3c000000);
        put(0x3a34b8,0x3fb504f3);put(0x3b168c,0x3f800000);
        put(0x384208,0x3f800000);
        cpu.xmm[0].f[0]=((float)k-4)*.5f;
        if(va==0x48680)put(SP+4,0x3d000000+k*0x00800000);
        if(va==0x11000){put(SP+8,8+4*k);put(SP+12,k);put(SP+16,0x21000);}
        if((va==0x13bd0||va==0x328b0)&&k>=5)thread.frame.eax=thread.ecx+4*(k-5);
        if(va==0x3fe10&&k==7)thread.frame.eax=thread.frame.edx+4;
        return;
    }
    }
    switch(va){
    case 0xFF030:
    case 0xFF090:
    case 0x106630:
    case 0x106600:
    case 0x104840:
    case 0x109E40:
    case 0x111AC0:
    case 0x121B50:
    case 0x10E610:
    case 0x102B80:
    {
        thread.frame.eax=0x68000;thread.ecx=0x69000;thread.frame.edx=0x6a000;
        for(unsigned i=0;i<0x3000;i+=4)
            put(0x68000+i,((i/4+k)&1?0xbe800000u:0x3f000000u)+(i+k*100)*273);
        put(SP+4,0x69000);
        put(0x68204,0x6a000);put(0x69204,0x6a000);put(0x6acc4,0x6b000);
        put(0x60ea20,0xbf000000+k*987);
        put(0x6c014,(k<<16)|(k<<8)|(k%3));
        if(va==0x111ac0){
            thread.ecx=k;
            put(0x68000+0x1cb74,k*2);
            memset(mem.ram+0x68000+0xe5f0,0xca,0x9900);
        }
        if(va==0x121b50){
            put(SP+4,0x3f400000+k*789);
            put(0x69084,k);put(0x69020,0x3f400000);
            put(0x69028,k&1?0x40000000:0xc0000000);put(0x3b17b8,0x3f800000);
            cpu.xmm[2].f[0]=(float)k*.25f;
        }
        if(va==0xff090&&k==0){put(0x69000,0x80000000);put(0x69004,0xffc12345);}
        return;
    }
    }
    switch(va){
    case 0x243450:
    case 0x2434C0:
    {
        const unsigned sizes[]={0,1,2,8,9,17,64,255};
        unsigned size=va==0x243450?k+1:k<8?sizes[k]:9+((k*787u)%1500);
        unsigned seed=0x614c624du^k;
        for(unsigned j=0;j<size;j++){
            seed=seed*1664525u+1013904223u;
            unsigned rank=k==6?j%4:k==5?size-j:((j*31+k)%53);
            if(k>=8){
                switch(k%5){
                case 0:rank=j;break;
                case 1:rank=size-j;break;
                case 2:rank=1;break;
                case 3:rank=(seed>>16)%3;break;
                default:rank=(seed>>16)%201;break;
                }
            }
            put(0x68000+8*j,rank==42?0x7fc00000:0x3f000000+rank*45521);
            put(0x68004+8*j,0x01000000u*(j+1)+j);
        }
        put(SP+4,0x68000);
        if(va==0x243450){thread.frame.eax=0x68000+(size-1)*8;put(SP+8,8);put(SP+12,0x110ad0);}
        else{put(SP+8,size);put(SP+12,8);put(SP+16,0x110ad0);}
        return;
    }
    }
    switch(va){
    case 0xFAD30:
    case 0xF9C00:
    case 0xFB810:
    case 0x1E0950:
    {
        put(SP+4,0x61000);
        if(va==0x1e0950){
            put(0x61004,k?0x61000:0);
            put(0x61008,k&1?0x61008:0x61040+16*k);
            put(0x6100c,k&2?0x61008:0x61140+16*k);
            return;
        }
        thread.ecx=0x61080;thread.frame.edx=0x61090;thread.esi=0x610a0;
        cpu.xmm[1].f[0]=k*3.25f-.5f;
        put(0x3b168c,0x3f800000);put(0x409884,0x42000401+995*k);
        put(SP+8,0x80000000u+k);put(SP+12,0x3e000000+11213*k);put(SP+16,0x610b0);
        for(unsigned j=0;j<16;j++){
            put(0x61080+4*j,((k+j)&1?0xc1200000u:0x3fa00000u)+56549*k+j*173);
            if(j<4)put(0x557990+4*j,0x40101010+j+k*301);
        }
        return;
    }
    }
    if(va==0x121C00){
        thread.frame.eax=0x68000;thread.ecx=0x68100;
        for(unsigned j=0;j<4;j++){
            put(0x68000+4*j,0x3e800000+((k+j)*153117u));
            put(0x68100+4*j,((j+k)&1?0xbf400000:0x3f000000)+(k*j*4111u));
        }
        thread.ebx=0x68200;
        return;
    }
    if(va==0xFF0E0){
        thread.frame.eax=0x68000;thread.ecx=0x68100;
        for(unsigned j=0;j<4;j++){
            put(0x68000+4*j,0x3e800000+((k+j)*153117u));
            put(0x68100+4*j,((j+k)&1?0xbf400000:0x3f000000)+(k*j*4111u));
        }
        put(0x3b168c,0x3f800000);put(0x3b16c0,0xbf800000);
        if(k>=5)for(unsigned j=0;j<3;j++){
            put(0x68000+4*j,k==5?0xc0000000:0x40000000);
            put(0x68100+4*j,k==7?0:0x3f800000);
        }
        return;
    }
    if(va==0x10ABC0){
        thread.frame.eax=0x68040;
        put(0x3b1d9c,0x40800000);
        for(unsigned j=0;j<4;j++){
            put(0x680a0+4*j,j==0?0x3f000000+k*0x400000:0x3f800000);
            put(0x68190+4*j,j==0?0:0x3f800000);
        }
        return;
    }
    if(va==0x10A9D0){
        thread.frame.edx=0x68000;thread.ecx=0x69000;
        put(SP+4,0x6a000);put(SP+8,0x8020+k);
        put(0x3b1d9c,0x40800000);
        for(unsigned i=0;i<2;i++){
            unsigned body=0x68000+i*4096;
            put(body+0x204,body+0x300);put(body+0x208,k+i);
            for(unsigned j=0;j<16;j++){
                put(body+0x70+4*j,(k+j+i)*0x1111);
                put(body+0x300+4*j,(i&&j==12)?0x3f000000+k*0x400000:0);
            }
        }
        return;
    }
    if(va==0x1A75A0){
        thread.ecx=0x68000;put(0x649b97,k&1);
        for(unsigned j=0;j<=k;j++){
            unsigned base=0x68000+512*j;
            put(base+0x110,j==k?0:base+512);
            put(base+0x174,j==1?3:1);put(base+0x17a,0x82);
        }
        return;
    }
    if(va==0x11610){
        thread.frame.eax=0x68000;thread.ecx=0x68100;
        for(unsigned j=0;j<4;j++){
            put(0x68000+4*j,0x3e800000+((k+j)*153117u));
            put(0x68100+4*j,((j+k)&1?0xbf400000:0x3f000000)+(k*j*4111u));
        }
        thread.frame.edx=0x68100;
        cpu.xmm[0].f[0]=((float)k-3)*.375f;
        if(k==7)thread.frame.eax=thread.frame.edx;
        return;
    }
    if(va==0xFF160){
        thread.frame.eax=0x68000;thread.ecx=0x68100;
        for(unsigned j=0;j<4;j++){
            put(0x68000+4*j,0x3e800000+((k+j)*153117u));
            put(0x68100+4*j,((j+k)&1?0xbf400000:0x3f000000)+(k*j*4111u));
        }
        put(0x3b168c,0x3f800000);put(0x3b16c0,0xbf800000);
        put(0x39a25c,0x3fc90fdb);put(0x395d78,0x42652ee1);
        return;
    }
    if(va==0x115C0){
        thread.frame.eax=0x68000;thread.ecx=0x68100;
        for(unsigned j=0;j<4;j++){
            put(0x68000+4*j,0x3e800000+((k+j)*153117u));
            put(0x68100+4*j,((j+k)&1?0xbf400000:0x3f000000)+(k*j*4111u));
        }
        cpu.xmm[0].f[0]=((float)k-3)*.625f;
        if(k>=5)thread.frame.eax=thread.ecx+4*(k-5);
        return;
    }
    if(va==0x108F90){
        thread.frame.eax=0x68000;
        for(unsigned j=0;j<12;j++)
            put(0x68000+4*j,((j+k)&1?0xbf400000:0x3f000000)+((k+1)*j*4111u));
        return;
    }
    if(va==0x109040){
        thread.frame.eax=k==7?0x68000:0x68200;thread.frame.edx=0x68100;
        put(SP+4,0x68000);
        for(unsigned j=0;j<12;j++){
            put(0x68000+j*4,0x3ef00000+j*(k+1)*3571);
            put(0x68100+j*4,((j+k)&1?0xbf100000:0x3f200000)+k*j*4391);
        }
        return;
    }
    if(va==0x1A6860){
        thread.esi=0x68000;thread.edi=0x69000;
        thread.frame.eax=3;thread.ecx=0xaabb0001;put(SP+4,k&1);
        unsigned item=(k&1)?2:4;
        put(0x68020+item*4,0x6a000);
        put(0x6a010,k==0?0:k==1?~0u:3);
        mem.ram[0x6810c+item]=k==7?255:k;
        return;
    }
    if(va==0x1A4150){
        thread.frame.eax=0x68113;
        mem.ram[0x9e4cc]=k!=0;put(SP+4,k&1);put(SP+8,k);
        mem.ram[0x498d80+(k>>2)]=0x55;
        return;
    }
    if(va==0x1A6610){
        thread.frame.edx=0x68000;thread.ecx=k==0?5:k==1?0:2;
        put(0x68040,0x68100);put(0x68100,0x68200);put(0x68204,0);
        put(0x60ec2c,0x68300);put(0x60ec30,k*4);put(0x68310,5);
        mem.ram[0x68114]=1;mem.ram[0x649b99]=k>2;
        mem.ram[0x498d80+k]=0x10;put(SP+4,1);put(SP+8,k&1);
        return;
    }
    if(va==0x110AD0){
        const unsigned values[]={0,0x80000000,0x3f800000,0xbf800000,
            0x7f800000,0xff800000,0x7fc00000,0x40000000};
        put(SP+4,0x68000);put(SP+8,0x68100);
        put(0x68000,values[k]);put(0x68100,values[(k+1)&7]);
        return;
    }
    if(va==0x116e0||va==0x1295b0){
        thread.frame.eax=0x68000;
        thread.ecx=va==0x116e0?0x68000:0x68100;
        put(SP+4,k==6?0x68000:k==7?0x68200:0x68300);
        put(SP+8,0x68200);
        for(unsigned i=0;i<16;i++){
            put(0x68000+4*i,0x3f000000+((k+i)*123411u));
            put(0x68200+4*i,0xbf800000-((k+2*i)*21787u));
            if(i<4)put(0x68100+4*i,0x40000000+(i+k)*10013u);
        }
    }
    if(va==0x17a530){
        thread.esi=0x68000;put(0x4d5370,0);
        put(0x68034,0x40000000);put(0x68038,0x3f400000);
        put(0x6803c,0x41200000);put(0x68048,0x3f000000);
        put(0x6804c,0x3f800000);put(SP+4,k<4?0x3e000000+k*0x800000:0xbe000000+(k-4)*0x800000);
    }
    if(va==0x192d20){
        thread.frame.eax=0x68000;cpu.xmm[0].f[0]=(float)k-.5f;
        put(0x68018,0x68100);put(0x6810c,k+30);put(0x6800c,0x68200);
        mem.ram[0x68011]=k==7?3:255;mem.ram[0x68013]=k==0?0:4;
        for(unsigned i=0;i<4;i++)put(0x68200+4*i,0x3f800000+i*0x800000);
    }
    if(va==0x1a20f0){
        enum { T=0x68000, VIEW=0x69000, META=0x6a000, VT=0x6c000, REC=0x6f000 };
        thread.ebx=T;
        put(0x73a19c,k%2);put(0x73a1a8,VIEW);
        put(0x64b38c,REC);put(VIEW,VT);put(VIEW+0x50,META);
        put(VIEW+0x1920,k==5);put(0x752d80,k==7);
        put(0x73a1d0,VT);put(0x73c9b0,VT);
        put(0x73a1d0+0x1358,0x3f800000);put(0x73c9b0+0x1358,0x40000000);
        put(VT+24,k+2);put(VT+20,0x4000+k);
        put(T+0x36370,REC);put(T+0x36374,REC);
        put(T+0x36378,k%2+1);
        mem.ram[T+0x363bb]=k!=0;
        mem.ram[T+0x363b9]=k%2;
        mem.ram[T+0x363bd]=k==6;
        mem.ram[T+0x363ad]=2;
        mem.ram[T+0x363af]=1;
        mem.ram[T+0x363b0]=k&1;
        mem.ram[T+0x363b8]=k>4;
        mem.ram[T+0x363ab]=k==3?255:64;
        put(T+0x362e0,(1u<<k)|0x80000000u);
        put(T+0x362fc,0xc0000000u);
        put(T+0x36300,(1u<<k)|1u);
        put(T+0x3631c,0xc0000000u);
        put(T+0x127d0+k*0x180+0x10c,1);
        mem.ram[T+0x2a4d0+75]=1;
    }
    if(va==0x111cd0){
        enum { HIT=0x68000, LEFT=0x68100, RIGHT=0x68200, A_CAR=0x70000, B_CAR=0x74000 };
        static const unsigned char types[8][2]={{8,1},{3,1},{6,3},{0,1},{1,5},{5,4},{1,1},{2,0}};
        thread.frame.eax=HIT;put(SP+4,HIT+0x800);
        put(HIT+36,LEFT);put(HIT+40,RIGHT);
        put(LEFT,types[k][0]);put(RIGHT,types[k][1]);
        put(LEFT+12,A_CAR);put(RIGHT+12,B_CAR);
        put(LEFT+4,0x68400);put(RIGHT+4,0x68500);
        put(0x68430,0x3f800000);put(0x68530,0x3ee11111);
        put(A_CAR+0x210,k>=6);put(B_CAR+0x210,k>=6);
        put(A_CAR+0xcc4,0x7a000);put(B_CAR+0xcc4,0x7b000);
        put(A_CAR+0x13f4,0x7c000);put(B_CAR+0x13f4,0x80000);
        put(0x62c80,k>=6);
    }
    if(va==0x1aa720){
        enum { W=0x68000, CAR=0x70000, VTABLE=0x69000 };
        put(SP+4,W);put(W+28,0x3d088889);
        put(0x4d537c,k==4?~0u:0); put(0x73a19c,0);
        put(W+0x144330,k==1?1:(k==2?256:0));
        put(W+0x12b790,k!=0);put(W+0x12b79c,k%3+1);put(W+0x12359c,k%2);
        put(CAR,VTABLE);put(VTABLE+4,0xcafe1111);
        for(unsigned i=0;i<3;i++){
            put(W+0x12b7a8+i*4,CAR);put(W+0x3c98c+i*48,CAR);
        }
    }
    if(va==0x110af0 || va==0x114e60){
        enum { WORLD=0x68000, SLOT=0x69000, PLAYER=0x6a000, NEAR=0x6c000 };
        thread.esi=WORLD;
        put(SP+4,WORLD); put(SP+8,0x3d088889);
        put(0x73a19c,1);
        put(0x3b1904,k==0?0:0x42800000u);
        put(WORLD+0x74,SLOT+0x80);put(WORLD+0x7c,PLAYER);
        put(PLAYER,SLOT);put(PLAYER+0xcc4,SLOT+0x300);
        put(NEAR,SLOT);put(NEAR+0x204,SLOT+0x100);
        put(SLOT,0xbeef0000);put(SLOT+16,0xbeef0010);
        put(WORLD+0xe6c8c,k%3+1);
        for(unsigned i=0;i<3;i++){
            put(WORLD+0xe6b80+i*4,NEAR);
            put(SLOT+0xb0+i*4,0x3f800000u+i*0x20202u);
            put(SLOT+0x130+i*4,0x3c800000u+k*0x801032u);
        }
        put(WORLD+0x1cb70,2);
        put(WORLD+0x1cb74,4);
        for(unsigned i=0;i<2;i++){
            unsigned obj=WORLD+0x70+48*i;
            put(obj+12,i?NEAR:PLAYER);
            put(obj+0x24,0x40000000u);
            put(obj+0x28,k&1?0x40800000u:0);
            mem.ram[obj]=i?5:k;
            put(WORLD+0xe5f4+i*8,0x10000u+i);
            put(WORLD+0xe604+i*8,(k+i)&1);
        }
        put(WORLD+0xe6c80,k&1);put(WORLD+0x1cb80,SLOT);
        put(WORLD+0xe6c84,(k>>1)&1);put(WORLD+0x26120,SLOT);
        put(WORLD+0xe6c88,(k>>2)&1);put(WORLD+0x2cca0,SLOT);
        put(WORLD+0xe9ca0,1u<<k);put(WORLD+0xc4380+k*0x780,SLOT);
        put(WORLD+0xe9c9c,1u<<k);put(WORLD+0xd3380+(32+k)*0x4e0,SLOT);
    }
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
    static unsigned char seed[DISPATCH_SPAN], result[DISPATCH_SPAN];
    unsigned cases=va==0x2434c0?48:8;
    for(unsigned k=0;k<cases;k++){
        unsigned bytes=(va==0x243450||va==0x2434c0)?0xc000:
                       va>=0x1e0650?AREA:DISPATCH_SPAN;
        setup_dispatch(va,k);
        XrGuestThread initial=thread;
        CPUContext regs=cpu;
        unsigned first=get(DIRTY),last=get(DIRTY+4);
        memcpy(seed,mem.ram+BASE,bytes);
        bool oracle=td_dispatch_case(va,false);
        XrGuestThread expected=thread;
        CPUContext target=cpu;
        unsigned after=get(DIRTY),end=get(DIRTY+4);
        memcpy(result,mem.ram+BASE,bytes);
        memcpy(mem.ram+BASE,seed,bytes);
        put(DIRTY,first);put(DIRTY+4,last);thread=initial;cpu=regs;
        bool ran=td_dispatch_case(va,true);
        bool ok=oracle&&ran&&!memcmp(result,mem.ram+BASE,bytes)&&
                !memcmp(&thread,&expected,sizeof thread)&&!memcmp(&cpu,&target,sizeof cpu)&&
                after==get(DIRTY)&&end==get(DIRTY+4);
        if(!ok&&!mismatched)mismatched=va;
        check(ok);
    }
}

static void dispatch_suite(void) {
    dispatch_cases(0xFAD30);
    dispatch_cases(0xF9C00);
    dispatch_cases(0xFB810);
    dispatch_cases(0x1E0950);

    dispatch_cases(0x243450);
    dispatch_cases(0x2434C0);

    dispatch_cases(0xFF030);
    dispatch_cases(0xFF090);
    dispatch_cases(0x106630);
    dispatch_cases(0x106600);
    dispatch_cases(0x104840);
    dispatch_cases(0x109E40);
    dispatch_cases(0x111AC0);
    dispatch_cases(0x121B50);
    dispatch_cases(0x10E610);
    dispatch_cases(0x102B80);

    dispatch_cases(0x13C10);
    dispatch_cases(0x38BC0);
    dispatch_cases(0x3B060);
    dispatch_cases(0x13BD0);
    dispatch_cases(0x328B0);
    dispatch_cases(0x328F0);
    dispatch_cases(0x40AE0);
    dispatch_cases(0x3FE10);
    dispatch_cases(0x13D10);
    dispatch_cases(0x19FB0);
    dispatch_cases(0x48680);
    dispatch_cases(0x11000);

    dispatch_cases(0x110AD0);
    dispatch_cases(0x1A6610);
    dispatch_cases(0x1A4150);
    dispatch_cases(0x1A6860);
    dispatch_cases(0x109040);
    dispatch_cases(0x108F90);
    dispatch_cases(0x115C0);
    dispatch_cases(0xFF160);
    dispatch_cases(0x11610);
    dispatch_cases(0x1A75A0);
    dispatch_cases(0x10A9D0);
    dispatch_cases(0x10ABC0);
    dispatch_cases(0xFF0E0);
    dispatch_cases(0x121C00);
    dispatch_cases(0x0017A530);
    dispatch_cases(0x00192D20);
    dispatch_cases(0x000116E0);
    dispatch_cases(0x001295B0);
    dispatch_cases(0x1e0650); dispatch_cases(0x1e1450);
    dispatch_cases(0x1e14d0); dispatch_cases(0x1e1530);
    dispatch_cases(0x1e15e0); dispatch_cases(0x1e1630);
    dispatch_cases(0x1e1690);
    dispatch_cases(0x1a20f0);
    dispatch_cases(0x111cd0); dispatch_cases(0x1aa720);
    dispatch_cases(0x11510);dispatch_cases(0x114e0);
    dispatch_cases(0x110af0); dispatch_cases(0x114e60);
}
