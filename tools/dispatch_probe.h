/* Include only in the isolated synthetic contract. Observe object callbacks
 * without entering the game. Every probe writes to synthetic RAM, which is
 * restored before running its counterpart. */
#pragma once
static void td_probe_callback(CPUContext *_xr_cpu,unsigned va,unsigned site) {
    uint32_t slot=0x62000u;
    unsigned count=MEM_READ32(slot);
    MEM_WRITE32(slot,count+1);
    if(count<32){
        slot+=4u+count*16u;
        MEM_WRITE32(slot,va);
        MEM_WRITE32(slot+4,site);
        MEM_WRITE32(slot+8,MEM_READ32(esp));
        MEM_WRITE32(slot+12,MEM_READ32(esp+4));
    }
    eax=va;
    esp+=4;
    if(site==0x1a2424){eax=0x6d000;esp+=4;}
    if(site>=0x110ee7u && site<=0x111011u)esp+=4;
}

static void td_probe_direct(CPUContext *_xr_cpu,unsigned va) {
    uint32_t source=eax;
    td_probe_callback(_xr_cpu,va,0);
    switch(va){
    case 0x114270: eax=source;break;
    case 0x114610: eax=1;break;
    case 0x11510: case 0x114e0:{
        int32_t a=MEM_READ32(esp),b=MEM_READ32(esp+4);
        eax=(va==0x11510)?(a>b?a:b):(a<b?a:b);
        break;
    }
    case 0x1a3970: esp+=4;break;
    case 0x111cd0: esp+=4;break;
    case 0x10d1c0: esp+=8;break;
    case 0x12fa40: esp+=44;break;
    case 0x112e70: case 0x1135e0: case 0x113890: case 0x113960:
        MEM_WRITE8(esi+44,MEM_READ8(0x62c80));esp+=8;break;
    case 0x1121f0: case 0x11570: case 0x10e690: esp+=4;break;
    case 0x112170: esp+=8;break;
    case 0x17dd20: esp+=12;break;
    case 0x17310: eax=0;break;
    case 0x10fb20: case 0x10fb50:eax=1;break;
    case 0x10c550:eax=0;break;
    case 0x188d70: case 0x19b1e0: case 0x18e890: case 0x1803c0:
    case 0x1839e0: case 0x164fb0:esp+=4;break;
    case 0x17bb0:
        for(unsigned j=0;j<4;j++)MEM_WRITE32(edi+4*j,j==0?0x68000:0);
        break;
    case 0x1a3ae0: case 0x1a6b40: case 0x19b890: esp+=8;break;
    case 0x13e50: eax=0x6d000;esp+=4;break;
    case 0x19f560: case 0x1a3110: esp+=12;break;
    case 0x19f1c0: case 0x19e6d0: esp+=4;break;
    case 0x1a5880: esp+=16;break;
    default: break;
    }
}
