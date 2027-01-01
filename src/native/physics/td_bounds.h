/* Collision broad phase. Project both box corners onto each world
 * axis. Select low/high contributions before summing Z, Y and X.
 * MINPS/MAXPS operand order matters for equal zeros and unordered lanes. */
#ifdef TD_BOUNDS_RECORD
static void record_00114270(TdTape *tape) {
#else
static void fast_00114270(void) {
#endif
    XR_RECOMP_CONTEXT();
    PUSH32(g_esp,g_ebp);
    uint32_t frame=g_esp;
    g_ebp=g_seh_ebp=frame;
    g_esp=(frame&~15u)-216;
    PUSH32(g_esp,g_esi);
    PUSH32(g_esp,g_edi);
    TdPage matrix={0},shape={0},span_t_esp={0};
#define TD_BOX_R(offset) TD_STREAM_READ32(span_t_esp,g_esp+(offset))
#define TD_BOX_W(offset,value) TD_STREAM_WRITE32(span_t_esp,g_esp+(offset),value)
#define TD_BOX_F(offset) TD_STREAM_READF(span_t_esp,g_esp+(offset))
    g_ecx=MEM_READ32(g_eax+4);
    float x=TD_STREAM_READF(matrix,g_ecx);
    uint32_t corners=MEM_READ32(g_eax+8);
    RecompXmm lo=TD_VECTOR_LOAD(shape,corners);
    RecompXmm hi=TD_VECTOR_LOAD(shape,corners+16);
    /* The guest leaves the W lane of each axis untouched. */
    static const uint8_t axes[3]={0x90,0x10,0x80};
    for(unsigned i=0;i<3;i++){
        for(unsigned j=0;j<3;j++){
            if(i||j)x=TD_STREAM_READF(matrix,g_ecx+4*i+16*j);
            TD_STREAM_WRITEF(span_t_esp,g_esp+axes[i]+4*j,x);
        }
    }
    RecompXmm axis=TD_STACK_LOAD(g_esp+0x90);
    TD_STACK_STORE(g_esp+0x40,td_dot_product_lanes(axis,lo));
    RecompXmm next=TD_STACK_LOAD(g_esp+0x10);
    TD_STACK_STORE(g_esp+0x50,td_dot_product_lanes(axis,hi));
    TD_STACK_STORE(g_esp+0x70,td_dot_product_lanes(next,lo));
    axis=TD_STACK_LOAD(g_esp+0x80);
    TD_STACK_STORE(g_esp+0x30,td_dot_product_lanes(next,hi));
    TD_BOX_W(12,g_esp+0x40);
    g_xmm3=td_dot_product_lanes(axis,hi);
    g_xmm2=td_dot_product_lanes(axis,lo);
    TD_STACK_STORE(g_esp+0x20,g_xmm3);
    TD_STACK_STORE(g_esp+0x60,g_xmm2);

    static const uint8_t lhs[3]={0x50,0x30,0x20},rhs[3]={0x40,0x70,0x60};
    static const uint8_t slot[6]={0xC0,0xA0,0xB0,0xD0,0x80,0x90};
    for(unsigned side=0;side<6;side++){
        uint32_t first,second;
        if(!side){
            TD_BOX_W(8,g_esp+lhs[0]);
            first=TD_BOX_R(8);
            second=TD_BOX_R(12);
        }else{
            TD_BOX_W(8,g_esp+rhs[side/2]);
            TD_BOX_W(12,g_esp+lhs[side/2]);
            first=TD_BOX_R(12);
            second=TD_BOX_R(8);
        }
        RecompXmm a=TD_STACK_LOAD(first);
        RecompXmm b=TD_STACK_LOAD(second);
        RecompXmm v=(side&1)?XMM_MAX(a,b):XMM_MIN(a,b);
        if(side==5){
            TD_STACK_STORE(g_esp+slot[5],v);
        }else{
            TD_STACK_STORE(g_esp+16,v);
#pragma GCC unroll 4
            for(unsigned j=0;j<16;j+=4){
                uint32_t word=TD_BOX_R(16+j);
                TD_BOX_W(slot[side]+j,word);
            }
        }
    }

    uint32_t carry=0;
    for(unsigned side=0;side<6;side++){
        unsigned offset=side==5?16:slot[side];
        float sum=TD_BOX_F(offset+8);
        sum+=TD_BOX_F(offset+4);
        sum+=TD_BOX_F(offset);
        if(!side)carry=TD_BOX_R(0x90);
        if(side==4){
            TD_BOX_W(16,carry);
            carry=TD_BOX_R(0x94);
        }
        if(side==5)g_edx=TD_BOX_R(0x9C);
        MEM_WRITEF(g_eax+16+(side&1)*16+(side/2)*4,sum);
        if(side==4){
            TD_BOX_W(20,carry);
            carry=TD_BOX_R(0x98);
            TD_BOX_W(24,carry);
        }
    }
    g_xmm0=TD_VECTOR_LOAD(matrix,g_ecx+48);
    g_xmm1=td_vec_ADD(XMM_MEM(g_eax+16),g_xmm0);
    XMM_STORE(g_eax+16,g_xmm1);
    g_xmm0=TD_VECTOR_LOAD(matrix,g_ecx+48);
    g_xmm1=XMM_MEM(g_eax+32);
    POP32(g_esp,g_edi);
    g_xmm1=td_vec_ADD(g_xmm1,g_xmm0);
    TD_BOX_W(24,g_edx);
    XMM_STORE(g_eax+32,g_xmm1);
    POP32(g_esp,g_esi);
    g_esp=frame;
    POP32(g_esp,frame);
    g_esp+=4;
#undef TD_BOX_F
#undef TD_BOX_W
#undef TD_BOX_R
}
