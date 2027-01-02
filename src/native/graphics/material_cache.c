/* 001D7040 is the material barrier used by every geometry wrapper.
 * Fuse the no-change case. A dirty setter can issue DMA, change the
 * guest stack or invalidate an earlier texture, so defer it as a unit. */
bool td_material_ready(CPUContext *cpu){
    XrGuestThread *t=cpu->thread;
    uint32_t sp=t->frame.esp;
    if(sp<4116)return false;
    /* The dirty queues and desired bindings share one mapped page.
     * Equality is endian-independent. Avoid swapping every stage just
     * to check the common clean path. */
    const uint8_t *units=xr_vector_span(cpu,0x75d940,0x240,XR_ACCESS_READ);
    if(!units)return false;
    const uint8_t *s=units+0x220;
    /* Render and stage queues must all be empty. Dirty draws should
     * reach the setter without even mapping the bound-texture table. */
    if(get32(s)||get32(units)||get32(units+4)||get32(units+8)||get32(units+12))return false;
    const uint8_t *bound=xr_vector_span(cpu,0x41aa34,16,XR_ACCESS_READ);
    if(!bound)return false;
    uint32_t dirty=0;
#pragma GCC unroll 4
    for(unsigned i=0;i<16;i+=4){
        uint32_t want,current;
        memcpy(&want,s+16+i,4);memcpy(&current,bound+i,4);
        dirty|=want^current;
    }
    if(dirty)return false;
    uint8_t *stack=xr_vector_span(cpu,sp-20,20,XR_ACCESS_WRITE);
    if(!stack)return false;
    uintptr_t off=stack-t->memory->ram;
    if((off<0x75de40&&off+20>0x75d2a0)||(off<0x41aa44&&off+20>0x41aa34))return false;
    xr_ram_scalar_write(stack,4,t->edi);
    xr_ram_scalar_write(stack+4,4,t->esi);
    xr_ram_scalar_write(stack+8,4,cpu->seh_ebp);
    xr_ram_scalar_write(stack+12,4,t->ebx);
    xr_ram_scalar_write(stack+16,4,t->ecx);
    t->frame.eax=xr_ram_scalar_read(s+28,4);
    t->frame.esp=sp+4;
    return true;
}
