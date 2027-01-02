/* Include only in the isolated synthetic contract. Observe object callbacks
 * without entering the game. Every probe writes to synthetic RAM, which is
 * restored before running its counterpart. */
#pragma once
static void td_probe_callback(CPUContext *_xr_cpu,unsigned va,unsigned site) {
    uint32_t slot=0x62d00u;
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
}
