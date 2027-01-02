static uint32_t packed_inline(CPUContext *cpu,uint32_t frame,uint32_t cursor,
                              uint32_t ready) {
    if(cpu->df || frame<4096+60 || frame>UINT32_MAX-24)return 0;
    uint8_t *stack=xr_vector_span(cpu,frame-60,84,XR_ACCESS_READ|XR_ACCESS_WRITE);
    if(!stack)return 0;
    uint8_t *fp=stack+60;
    unsigned device=ready?ready:get32(fp-20),caller=get32(fp+4),prim=get32(fp+8),n=get32(fp+12);
    if((!ready && device!=cpu->thread->esi) || device>UINT32_MAX-0xc58 ||
       (caller!=0x001d7d6e && caller!=0x001e6292) || !drawable(prim,n))return 0;
    const uint8_t *layout=xr_vector_span(cpu,device+0xbc8,16,XR_ACCESS_READ);
    const uint8_t *runs=xr_vector_span(cpu,device+0xc54,4,XR_ACCESS_READ);
    uint8_t *gap=xr_vector_span(cpu,device+0xbd8,4,XR_ACCESS_WRITE);
    if(!layout || !runs || !gap || get32(runs)!=1 ||
       get32(layout+8)+get32(fp+20)!=0)return 0;
    unsigned stride=get32(layout),source=get32(fp+16)+get32(layout+4);
    if(!stride || stride>64 || get32(layout+12)!=stride ||
       n*stride>2047 || source<4096 || (source&3) ||
       source<get32(fp+16) || source>UINT32_MAX-4*n*stride)return 0;
    unsigned words=n*stride,size=words*4,bytes=size+20;
    XrMemory *mem=cpu->thread->memory;
    const uint8_t *src=xr_ram_read_span(mem,source,size);
    uint8_t *dev,*out=live_span(cpu,device,cursor,bytes,&dev);
    if(!out || !src || src+size>mem->ram+XR_KERNEL_DATA_BASE ||
       intersects(src,size,out,bytes) || intersects(dev,0xc58,src,size) ||
       intersects(dev,0xc58,stack,84) || intersects(stack,84,out,bytes) ||
       intersects(stack,84,src,size) || intersects(stack,84,mem->ram+0x35fb48,12) ||
       intersects(out,bytes,mem->ram+0x35fb48,12))return 0;
    unsigned meta=xr_mesh_meta(4+words,prim,n);
    put32(out,XR_NATIVE_INLINE_TAG);
    put32(out+4,meta);
    put32(out+8,stride);
    /* Common XYZRHW, color and UV sprites fit one 32-word copy. */
    if(words==64)memcpy(out+12,src,256);
    else if(words==56)memcpy(out+12,src,224);
    else if(words==32)memcpy(out+12,src,128);
    else if(words==28)memcpy(out+12,src,112);
    else if(words==24)memcpy(out+12,src,96);
    else if(words==16)memcpy(out+12,src,64);
    else memcpy(out+12,src,size);
    put32(out+12+size,0);
    put32(out+16+size,~meta);
    /* Preserve the per-call layout fixup and stack/ECX on entry to
     * 0034FEED. Its original epilogue owns the flag clear and PUT. */
    put32(gap,0);
    put32(dev+8,get32(dev+8)|0x800);
    put32(fp-16,device+0xbd4);
    put32(fp-12,0);
    put32(fp-8,n);
    put32(fp-4,1);
    put32(fp+8,source+size);
    put32(fp+12,0);
    put32(fp+20,n<=16?16:2047/stride);
    XrGuestThread *t=cpu->thread;
    if(ready) {
        put32(fp,t->ebp);
        put32(fp-20,device);
        put32(fp-24,t->ebx);
        put32(fp-28,t->esi);
        put32(fp-32,t->edi);
        put32(fp-36,0x34fd97);
        t->ebp=cpu->seh_ebp=frame;
    }
    if(words>=128) {
        /* 0034FCF0 aligns to 32 bytes then moves 16 dwords per MMX
         * burst. Its live register image excludes the scalar tail. */
        unsigned prefix=(0u-(cursor+12))&31u;
        unsigned end=prefix+((size-prefix)&~63u);
        memcpy(cpu->mm,src+end-64,64);
        put32(fp+16,cursor+12);
        put32(fp-36,n*stride);
        put32(fp-40,source);
        put32(fp-44,cursor+12);
        put32(fp-48,0x34fea6);
        put32(fp-52,frame);
        put32(fp-56,device);
        put32(fp-60,n*stride);
        t->ebp=cpu->seh_ebp=frame-52;
        t->ecx=size;
    } else {
        put32(fp+16,cursor+bytes-8);
        t->ecx=0;
    }
    if(ready) {
        put32(dev,cursor+bytes);
        t->frame.eax=get32(dev+8);
        t->frame.edx=t->frame.eax&~0x1800u;
        put32(dev+8,t->frame.edx);
        t->frame.esp=frame+24;
    }
    return cursor+bytes-8;
}

uint32_t td_inline(CPUContext *cpu,uint32_t frame,uint32_t cursor) {
    return packed_inline(cpu,frame,cursor,0);
}

/* Check the two actual dirty masks in 003591F0 before committing.
 * The CPU1 reader sees a self-contained record, never a guest pointer. */
bool td_inline_ready(CPUContext *cpu) {
    const uint8_t *global=xr_vector_span(cpu,0x35fb48,12,XR_ACCESS_READ);
    if(!global || (get32(global+8)&0x3fffffafu))return false;
    uint32_t device=get32(global),sp=cpu->thread->frame.esp;
    if(device<4096 || sp<4)return false;
    const uint8_t *dev=xr_vector_span(cpu,device,12,XR_ACCESS_READ);
    if(!dev || get32(dev)>=get32(dev+4))return false;
    return packed_inline(cpu,sp-4,get32(dev),device)!=0;
}
