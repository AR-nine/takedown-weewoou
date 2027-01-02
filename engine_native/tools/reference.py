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


h = """
typedef struct {float f[4];} Reg;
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
for address in (0x38994c, 0x3b1684, 0x3b1730, 0x3a55f8):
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
    }
}
"""
args.out.write_text(h,encoding="utf8")
