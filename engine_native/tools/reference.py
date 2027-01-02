"""Create a local host-only oracle from the user's generated C and XBE."""
from pathlib import Path
import argparse
import struct

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("generated", type=Path)
p.add_argument("xbe", type=Path)
p.add_argument("out", type=Path)
args = p.parse_args()
text = args.generated.read_text(encoding="utf8").split("void sub_00121560(")[1].split("void sub_")[0]
image = args.xbe.read_bytes()
count, table = struct.unpack_from("<II", image, 0x11c)
regions = [struct.unpack_from("<IIII", image, table-65536+i*56+4) for i in range(count)]


def block(start, end):
    i = text.index("loc_0012" + start + ":")
    return text[i:text.index(end, i)]


def constant(addr):
    for va, _, offset, size in regions:
        if va <= addr <= va + size - 4:
            return struct.unpack_from("<f", image, offset+addr-va)[0].hex() + "f"
    raise ValueError(hex(addr))


steering = (args.generated.parent / "recomp_0010.c").read_text(encoding="utf8").split(
    "void sub_0011ECF0(")[1].split("void sub_")[0]
strut = args.generated.read_text(encoding="utf8").split("void sub_00124080(")[1].split("void sub_")[0]
force = strut.split("loc_0012427E:")[1].split("XMM_STORE(edi + -32, xmm0);")[1]
force = force[force.index("xmm0 = XMM_SCALAR"):force.index("xmm1 = XMM_MEM(edi)")]
mapping = args.generated.read_text(encoding="utf8").split("void sub_00134710(")[1].split("void sub_")[0]
angle = mapping[mapping.index("xmm1 = XMM_SCALAR(MEM_READF(ecx + 0x1A0))"):mapping.index("edx = MEM_READ32(ecx + 0x1A4)")]
h = """
typedef struct {float f[4];} Reg;
static Reg reference_load(const void *p){Reg r;memcpy(&r,p,sizeof r);return r;}
static Reg reference_mul(Reg a,Reg b){for(int k=0;k<4;k++)a.f[k]*=b.f[k];return a;}
static Reg reference_shuffle(Reg a,Reg b,unsigned m){
    return (Reg){{a.f[m&3],a.f[(m>>2)&3],b.f[(m>>4)&3],b.f[m>>6]}};
}
#define XMM_MEM(a) reference_load(&ram[(a)/4])
#define XMM_MUL reference_mul
#define XMM_SHUFFLE reference_shuffle
#define fp_push(v) (top=(v))
#define fp_top() top
#define fp_pop() ((void)0)
#define recomp_x87_fcos(p,cc) (*(p)=cos(*(p)))
#define XMM_SCALAR(a) ((Reg){{a}})
#define MEM_READ32(a) ram[(a)/4].u
#define MEM_WRITE32(a,v) (MEM_READ32(a)=(v))
#define MEM_READ8(a) ((unsigned char*)ram)[a]
#define MEM_READF(a) ram[(a)/4].f
#define MEM_WRITEF(a,v) (MEM_READF(a)=(v))
#define SET_LO8(r,v) ((r)=(v))
#define LO8(r) ((uint8_t)(r))
#define CMP_EQ(a,b) ((a)==(b))
#define POP32(s,r) ((s)+=4)
static void same(float a,float b){assert(!memcmp(&a,&b,4));}
static void reference_check(const float *v){
    static union {unsigned u; float f;} ram[0x400000/4];
"""
for address in (0x3a1248, 0x3925a4, 0x38994c, 0x3b1684, 0x3b1730, 0x3a55f8):
    h += f"    MEM_WRITEF({address},{constant(address)});\n"
h += """
    for(unsigned i=0;i<8;i++){
        unsigned esi=256,esp=512,eax=0,ecx=0,edi=i!=0,edx,_fa,_fb;
        int _fas,_fbs;
        float _fca,_fcb;
        float p=v[27]*RADIANS,f=v[28]*RADIANS,m=v[30]*RADIANS;
        float inputs[]={0,p*.5f,nextafterf(p,0),p,f,nextafterf(f,m),(m+f)*.5f,m};
        float w=inputs[i];
        Reg xmm0=XMM_SCALAR(w),xmm1=XMM_SCALAR(45),xmm2=XMM_SCALAR(8),xmm4=XMM_SCALAR(m);
        MEM_WRITEF(esi+0x54,p);
""" + block("1912","loc_0012193D:") + """
loc_0012193D:
        same(engine_slew(p,w,45,8),MEM_READF(esi+0x54));
        MEM_WRITEF(esi+0x44,p);
        MEM_WRITEF(esi+0x48,f);
        MEM_WRITEF(esi+0x54,w);
        xmm1=XMM_SCALAR(1);
""" + block("183F","loc_00121870:") + block("1A00","loc_00121A38:") + """
loc_00121A38:
        same(torque_factor(w,p,f,m),MEM_READF(esp+0x10));
        float speed=i==6?1000:20,now=v[43],start=i==7?0:i*now/8;
        MEM_WRITE32(esi+0x90,1024);
        MEM_WRITEF(1024+0xbc,speed);
        MEM_WRITEF(1024+0x13d4,v[23]);
        MEM_WRITE32(1024+0x13f4,8192);
        MEM_READ8(8192+0x11f1)=i==1;
        MEM_WRITEF(8192+0x10dc,now);
        MEM_WRITEF(8192+0x11c0,start);
        MEM_WRITEF(esi+0x4c,v[42]);
        MEM_WRITEF(esi+0x50,v[43]);
""" + block("1A69","loc_00121AEA:") + """
loc_00121AEA:
        same(boost_factor(torque_factor(w,p,f,m),edi,speed,v[23],now,start,i==1,v[42],v[43]),
             MEM_READF(esp+0x10));
        unsigned seeds[]={i*0x89abcd12u,i*0xff0011u};
        MEM_WRITE32(esi+0x68,seeds[0]);
        MEM_WRITE32(esi+0x6c,seeds[1]);
""" + block("1AEA","    fp_push").split(":",1)[1] + text.split("loc_00121AEA:")[1].split("/* fild */")[1].split("    eax = MEM_READ32")[0] + """
        torque_seed(seeds);
        assert(seeds[0]==MEM_READ32(esi+0x68)&&seeds[1]==MEM_READ32(esi+0x6c));
        unsigned ebx=16384;
        float history=i&1?-.25f:.25f, request=(float)i*.25f-1.f;
        speed=i*12.f;
        for(unsigned k=0;k<5;k++)MEM_WRITEF(ebx+0x1378+4*k,v[44+k]);
        MEM_WRITEF(ebx+0x1408,request);
        MEM_WRITEF(ebx+0x1424,history);
        MEM_WRITEF(esp+0x10,speed);
        xmm4=XMM_SCALAR(0);
""" + steering[steering.index("loc_0011F26A:"):steering.index("loc_0011F309:")] + """
loc_0011F309:
""" + steering[steering.index("loc_0011F33B:"):steering.index("esi = ebx + 0x1448;")] + """
        same(steering_deg(v,speed,request,&history),MEM_READF(ebx+0x1164));
        same(history,MEM_READF(ebx+0x1408));
        /* Check both the synthetic scalar cases and the runtime lane
           projection against the generated three-component SSE sequence. */
        for(unsigned lane=0;lane<2;lane++){
        double top;
        Reg xmm7;
        Car car={.speed=1.f+speed,.dx=request,.steer=history};
        Pad pad={.brake=i*.03125f,.pressure=i*.125f};
        float dot_abs=fabsf(request),scale=.75f,pedal=pad.brake,pressure=pad.pressure;
        if(lane){
            ecx=32768;eax=ebx;
            MEM_WRITEF(ecx+0x1a0,v[58]);
            xmm0=XMM_SCALAR(MEM_READF(0x3a1248));
""" + angle + """
            scale=MEM_READF(ebx+0x13d0);
            float norm=hypotf(car.dx,car.speed);
            MEM_WRITE32(ebx+0x204,65536);
            MEM_WRITEF(65536,cosf(car.steer));
            MEM_WRITEF(65536+8,-sinf(car.steer));
            MEM_WRITEF(ebx+0xc0,car.dx/norm);
            MEM_WRITEF(ebx+0xc8,car.speed/norm);
""" + steering[steering.index("loc_0011F54C:"):steering.index("fp_pop();",steering.index("loc_0011F54C:"))+9] + """
            dot_abs=MEM_READF(esp+0x10);
        }
        MEM_WRITEF(esp+0x10,dot_abs);
        MEM_WRITEF(ebx+0x13d0,scale);
        MEM_WRITEF(ebx+0x1390,v[50]);
        MEM_WRITEF(ebx+0x1394,v[51]);
        MEM_WRITEF(ebx+0x1404,pedal);
        MEM_WRITEF(ebx+0x1414,pressure);
        xmm1=XMM_SCALAR(1);
""" + steering[steering.index("xmm0 = XMM_SCALAR",steering.index("fp_pop();",steering.index("loc_0011F54C:"))):steering.index("loc_0011F638:")] + """
        same(slide_target(v,dot_abs,scale,1,pedal,pressure),MEM_READF(ebx+0x1440));
        if(lane)same(lane_slide(&car,v,pad),MEM_READF(ebx+0x1440));
        }
        for(unsigned wheel=0;wheel<4;wheel++){
            unsigned j=wheel<2?1:5;
            float rest=v[j+1], length=rest*(request+1.f), prior=rest*.875f;
            float rate, extension=strut_motion(length,rest,prior,DT,&rate);
            unsigned ebp=8192;
            edi=4096;
            MEM_WRITEF(edi+0x44,0.f);
            MEM_WRITEF(edi+0x40,-prior);
            MEM_WRITEF(ebp+12,DT);
            Reg xmm3;
            xmm1=XMM_SCALAR(length);
            xmm2=XMM_SCALAR(rest);
""" + strut[strut.index("loc_00124140:"):strut.index("    xmm0 = XMM_SCALAR(MEM_READF(ebx + 0xBC)",strut.index("loc_00124162:"))].replace("goto loc_001241E7;", "goto motion_valid;") + """
motion_valid:
            xmm3=XMM_SCALAR(MEM_READF(esp+0x30));
""" + strut[strut.index("    xmm0 = XMM_SCALAR(MEM_READF(edi + 0x44)",strut.index("loc_0012420A:")):strut.index("    if (CMP_EQ",strut.index("loc_0012420A:"))] + strut[strut.index("loc_0012423D:"):strut.index("loc_00124242:")] + """
            same(extension,MEM_READF(esp+0x9c));
            same(rate,xmm0.f[0]);
            edi=i!=0;
            float ext=v[j+1]*request, velocity=(float)wheel-request;
            MEM_WRITEF(esp+0xa4,ext);
            MEM_WRITEF(esp+0x74,v[j+2]);
            MEM_WRITEF(esp+0x88,velocity);
            MEM_WRITEF(esp+0x8c,v[j+3]);
            xmm1=XMM_SCALAR(0);
""" + force + """
            same(strut_force(ext,velocity,v[j+2],v[j+3]),MEM_READF(esp+0xa0));
        }
    }
}
"""
def function(addr):
    for source in args.generated.parent.glob("recomp_*.c"):
        parts = source.read_text(encoding="utf8").split("void sub_" + addr + "(")
        if len(parts) > 1:
            return parts[1].split("void sub_")[0]
    raise ValueError(addr)


camera = function("0015E550")
attack = function("00197430")
history = function("00194A80")
slam = function("001989A0")
kind = function("00197F90")
def arithmetic(va):
    body = function(va)
    return body[body.index("    xmm1 = XMM_MEM(eax)"):body.rindex("    esp = ebp;")]
angle_math = arithmetic("000FF160")
dot_math = arithmetic("000FF0E0")
unit_math = arithmetic("00011640")
# Isolate the return path. Skip the feedback call for type 1.
# Run the original comparison and SIMD blocks with prepared helper outputs.
def path_slice(start,end):
    a=kind.index("loc_0019"+start+":")
    return kind[a:kind.index(end,a)]

# Only use the ordinary clock branch. The x87 FPATAN stack is separate
# from the one-register shortcut used by reference_check above.
h += """
#include "physics_ai/attack.h"
#undef fp_push
#undef fp_pop
#undef fp_top
#define fp_push(x) (stack[++sp]=(x))
#define fp_pop() (--sp)
#define fp_top() stack[sp]
#define fp_st1() stack[sp-1]
#define CMP_NE(a,b) ((a)!=(b))
#define CMP_GE(a,b) ((a)>=(b))
#define CMP_L(a,b) ((a)<(b))
#define HI8(x) (((x)>>8)&255u)
#define RECOMP_PARITY8(x) (!__builtin_parity((unsigned char)(x)))
#define MEM_WRITE8(a,v) (MEM_READ8(a)=(v))
#define MEM_READS8(a) ((int8_t)MEM_READ8(a))
#define XMM_ZERO() XMM_SCALAR(0)
#define XMM_SUB(a,b) reference_sub(a,b)
static Reg reference_sub(Reg a,Reg b){for(int k=0;k<4;k++)a.f[k]-=b.f[k];return a;}
#define XMM_STORE(a,r) memcpy(&ram[(a)/4],&(r),sizeof(Reg))
static float oracle_angle(V a,V b){
    union {unsigned u;float f;} ram[128]={0};
    Reg xmm0,xmm1,xmm2,xmm3,xmm4;
    unsigned eax=128,ecx=160,edx,esp=256;
    double stack[3];int sp=0;
    memcpy(&ram[eax/4],&a,sizeof a);
    memcpy(&ram[ecx/4],&b,sizeof b);
""" + angle_math[:angle_math.index("    g_ebp")] + """
    esp-=32;
    MEM_WRITEF(0,"""+constant(0x3B168C)+""");
    MEM_WRITEF(4,"""+constant(0x3B16C0)+""");
""" + dot_math.replace("0x3B168C","0").replace("0x3B16C0","4") + """
    esp+=32;
""" + angle_math[angle_math.index("loc_000FF204:"):].replace("MEM_READF(0x39A25C)",constant(0x39A25C)).replace("MEM_READF(0x395D78)",constant(0x395D78)) + """
    return xmm0.f[0];
}
static V oracle_unit(V v){
    union {unsigned u;float f;} ram[128]={0};
    Reg xmm0,xmm1,xmm2,xmm3;
    unsigned eax=128,ecx,esp=256;
    memcpy(&ram[eax/4],&v,sizeof v);
    MEM_WRITEF(0,"""+constant(0x3832AC)+""");
""" + unit_math.replace("0x3832AC","0") + """
    memcpy(&v,&ram[eax/4],sizeof v);
    return v;
}
static void check_follow_attack(void){
    static union {unsigned u;float f;} ram[0x740000/4];
    unsigned _fa,_fb,_cf,esp=4096,eax=0,ebx=8192,ecx,edx,edi=16384,esi;
    int _fas,_fbs;
    double _fca,_fcb;
    Reg xmm0,xmm1,xmm2,xmm3;
"""
for addr in (0x38994c,0x3b1a08,0x395d78,0x3b1944,0x387c04,0x3b1698,0x3a2938,0x3b16e0,0x3b1770,0x3a7964,0x3b1da4,0x3b168c,0x39a25c,0x41a798,0x3b1a04):
    h += f"    MEM_WRITEF({addr},{constant(addr)});\n"
h += """
    for(unsigned k=0;k<64;k++){
        double stack[3];int sp=0;
        float y=(int)(k%9)*.25f-1.f,speed=(k%8)*6.f,prior=(float)k-30;
        esi=k/4;ecx=32768;
        MEM_WRITEF(ecx+0xbc,speed);
        MEM_WRITEF(edi+0x20,MEM_READF(0x387c04));
        MEM_WRITEF(edi+0x24,.1f);
        MEM_WRITEF(ebx+0x1c,prior);
        MEM_WRITEF(esp+0xf4,y);
        xmm2=XMM_SCALAR(1);
""" + camera[camera.index("xmm1 = XMM_SCALAR(MEM_READF(ecx + 0xBC))"):camera.index("    PUSH32(esp, esi);",camera.index("xmm1 = XMM_SCALAR(MEM_READF(ecx + 0xBC))"))] + """
        if(_fca>_fcb)xmm1=xmm2;
""" + camera[camera.index("    xmm0 = xmm2;",camera.index("edi = MEM_READ32(ebx + 8)")):camera.index("    if (CMP_EQ(_fa, _fb)) goto loc_0015E698")] + camera[camera.index("loc_0015E698:"):camera.index("    if (CMP_EQ(_fa, _fb)) goto loc_0015E7A5")] + camera[camera.index("    xmm0 = XMM_SCALAR(MEM_READF(esp + 0xF4))"):camera.index("    PUSH32(esp, ecx);",camera.index("    xmm0 = XMM_SCALAR(MEM_READF(esp + 0xF4))"))] + """
        same(xmm1.f[0],follow_pitch(prior,y,speed,k/4,.06f));
    }
    for(unsigned k=0;k<192;k++){
        AttackPair p={.source={0,2,0},.other={159.f+k%3,2,0},
          .duration=k&4?.2f:.1f,.minimum=.1f,.sourceIndex=1,
          .otherOwner=k&8?1:2,.mode=k&16?3:0,.eventFlag=!!(k&32),.excluded=!!(k&64)};
        struct AttackRecord expected={-1,9,8};
        bool selected=record_attack(&expected,p,(float)k);
        MEM_WRITEF(32768+0x10dc,(float)k);
        MEM_WRITEF(32768+0x15ac,-1);
        MEM_WRITE8(32768+0x15c1,9);
        MEM_WRITE8(32768+0x15c7,8);
        esi=8192;edi=0;ebx=0;
        MEM_WRITE32(esp+8,esi+0x528);
        MEM_WRITEF(esi+0x528,p.duration);
        MEM_WRITEF(0x3F740C,p.minimum);
        MEM_WRITE32(0x73A1A8,32768);
        MEM_WRITE32(esi+0xc8,16384);
        MEM_READ8(esi+0x5b8)=p.eventFlag;
        MEM_READ8(16384+0x19bc)=p.sourceIndex;
        MEM_WRITE32(32768+0x1684,p.otherOwner);
        MEM_WRITE32(32768+0x134c,p.mode);
        MEM_WRITE32(32768+0x1198,65536);
        MEM_READ8(65536+0x18fa)=p.excluded;
        memcpy(&MEM_READF(16384+0x40),&p.source,sizeof(V));
        memcpy(&MEM_READF(32768+0x40),&p.other,sizeof(V));
        xmm2=XMM_SCALAR(MEM_READF(0x3B1944));
""" + attack[attack.index("loc_00197470:"):attack.index("loc_0019752C:")] + """
loc_0019752C:
        same(expected.stamp,MEM_READF(32768+0x15ac));
        assert(expected.cleared==MEM_READ8(32768+0x15c1));
        assert(expected.event==MEM_READ8(32768+0x15c7));
        assert(selected==(expected.stamp>=0));
    }
    for(unsigned k=0;k<64;k++){
        esi=8192;edi=esi+0x528;
        float last=2,now=2+(k%8)*.25f,duration=(k&8)?.125f:0;
        float dt=(k&16)?1.f/60:1.f/30;
        MEM_WRITEF(edi,duration);
        MEM_WRITEF(edi-24,last);
        MEM_WRITEF(esi+12,now);
        MEM_WRITEF(0x3F7408,1);
        MEM_WRITEF(0x4AE1FC,dt);
        if(k&32)goto loc_00194C61;
""" + history[history.index("loc_00194C37:"):history.index("    _fca",history.index("loc_00194C37:"))] + """
        goto loc_00194C8C;
""" + history[history.index("loc_00194C61:"):history.index("loc_00194C8C:")] + """
loc_00194C8C:
        same(MEM_READF(edi),contact_time(duration,last,now,1,dt,!(k&32)));
    }
    for(unsigned k=0;k<128;k++){
        float speed=(k%8)*10,now=2+((k>>3)%8)*.25f;
        esi=8192;ebx=16384;
        MEM_WRITE32(ebx+0x13F4,32768);
        MEM_WRITE8(32768+0x18FB,!!(k&64));
        MEM_WRITEF(esi+0x340,0);
        MEM_WRITEF(esi+12,now);
        MEM_WRITEF(ebx+0xBC,speed);
""" + slam[slam.index("loc_00198ABF:"):slam.index("loc_00198B1A:")] + """
loc_00198B1A:
        assert(MEM_READ8(esp+0x12)==slam_flag(!!(k&64),0,now,speed));
    }
    assert(assets.slam.valid);
    for(unsigned k=0;k<16;k++){
        uint32_t points=0;
        assert(slam_points(&assets.slam,k%4,k&4,k&8,&points));
        MEM_WRITE32(0x3F7444,assets.slam.burning);
        for(unsigned i=0;i<4;i++){
            MEM_WRITE32(0x3F7448+4*i,assets.slam.types[0][i]);
            MEM_WRITE32(0x3F7458+4*i,assets.slam.types[1][i]);
        }
        eax=k%4;
        MEM_WRITE8(esp+0x13,!!(k&8));
        if(!(k&4))goto loc_00198B6C;
""" + slam[slam.index("loc_00198B63:"):slam.index("loc_00198B81:")] + """
loc_00198B81:
        assert(points==eax);
    }
    unsigned seen=0;
    for(unsigned k=0;k<256;k++){
        double stack[3];int sp=0;
        float yaw=(k%32)*.19634954f;
        AttackFrame a={{1,0,0},{0,0,1},{0,0,0}};
        AttackFrame b={{cosf(yaw),0,-sinf(yaw)},{sinf(yaw),0,cosf(yaw)},
                       {(k&32)?1:-1,(k&128)?.5f:0,(k&64)?4:-4}};
        V diff={-b.pos.x,-b.pos.y,-b.pos.z};
        unsigned result=attack_type(a,b);
        esi=16384;edi=32768;
        memcpy(&MEM_READF(esi),&a.right,sizeof(V));
        memcpy(&MEM_READF(esi+32),&a.forward,sizeof(V));
        memcpy(&MEM_READF(edi),&b.right,sizeof(V));
        V n=oracle_unit(b.pos);
        same(attack_angle(b.forward,a.forward),oracle_angle(b.forward,a.forward));
        same(attack_angle(diff,b.forward),oracle_angle(diff,b.forward));
        memcpy(&MEM_READF(esp+32),&n,sizeof n);
        xmm0=XMM_SCALAR(oracle_angle(b.forward,a.forward));
""" + path_slice("7FB6","loc_00197FC3:") + """
        xmm0=XMM_SCALAR(oracle_angle(diff,b.forward));
""" + path_slice("7FEB","loc_00197FFC:") + """
        eax=1;goto compare_type;
""" + path_slice("8014","loc_00198025:") + path_slice("804A","loc_00198169:") + """
        eax=3;goto compare_type;
loc_00198174: eax=2;goto compare_type;
loc_0019817F: eax=0;
compare_type:
        assert(result==eax);
        seen|=1u<<result;
    }
    assert(seen==15);
}
"""


def check_score_registration():
    """Check the score registration against the same extracted game if present."""
    database = args.xbe.parent / "Data" / "vdb.xml"
    if not database.exists():
        return
    raw = database.read_bytes()
    version, size = struct.unpack_from("<II", raw)
    if version != 2 or size > (len(raw)-20)//8:
        raise ValueError("Unexpected ValueDB header")
    entries = {key: value for value, key in struct.iter_unpack("<fI", raw[20:20+size*8])}
    for file in args.generated.parent.glob("recomp_*.c"):
        parts = file.read_text(encoding="utf8").split("void sub_00190430(")
        if len(parts) > 1:
            registration = parts[1].split("void sub_")[0]
            break
    else:
        raise ValueError("Missing sub_00190430")
    for address in (0x3B0C30, 0x3B0C04, 0x3B0BC8):
        if f"0x{address:X}" not in registration:
            raise ValueError("Unknown score registration")
        for va, _, offset, count in regions:
            if va <= address < va+count:
                start = offset+address-va
                name = image[start:start+96].split(bytes(1))[0]
                break
        else:
            raise ValueError("Missing score label")
        # Signed SAR and uncomplemented key used by sub_001AF250.
        h32 = -1
        for byte in name + b"Score/Boost/Takedowns/../Export/ValueDB/Score.cfg":
            crc = (h32 ^ byte) & 255
            for _ in range(8):
                crc = (crc >> 1) ^ (0xedb88320 if crc & 1 else 0)
            h32 = ((h32 >> 8) ^ crc) & 0xffffffff
            if h32 >= 0x80000000:
                h32 -= 0x100000000
        key = h32 & 0xffffffff
        print(f"sub_00190430 {key:08X} {name.decode('ascii')} = {entries[key]:g}")


check_score_registration()
args.out.write_text(h,encoding="utf8")
